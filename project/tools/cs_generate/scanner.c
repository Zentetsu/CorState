/*
 * File: scanner.c
 * Created Date: Tuesday, December 22nd 2026, 4:42:40 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Fri Dec 25 2026
 * Modified By: Zentetsu
 *
 * ----
 *
 * Project: CorState
 * Copyright (c) 2026 Zentetsu
 *
 * ----
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * ----
 * HISTORY:
 * Date      	By	Comments
 * ----------	---	---------------------------------------------------------
 */

#include "scanner.h"

#include <stdlib.h>
#include <string.h>

#include "corstate/corstate.h"
#include "tokenizer.h"
#include "util.h"

/* What a pair of braces contains. */
typedef enum ScopeType {
    SCOPE_C,         /* extern "C" { } */
    SCOPE_CPP,       /* extern "C++" { } */
    SCOPE_NAMESPACE, /* namespace { } */
    SCOPE_BODY,      /* a function body, after which the declaration is over */
    SCOPE_OTHER      /* a class, an enumeration, a list of values: the declaration goes on after it */
} ScopeType;

/* What the next pair of parentheses is, from the word before it. */
typedef enum GroupType { GROUP_PARAMETERS, GROUP_ATTRIBUTE, GROUP_LABEL, GROUP_TYPE, GROUP_MACRO } GroupType;

/* The declaration being read, up to its semicolon or its body. */
typedef struct Declaration {
    size_t m_tokenCount;
    size_t m_start;         /* the first word */
    Token m_word;           /* the last word */
    bool m_isAfterType;     /* the last token can end a type */
    bool m_isWordAfterType; /* the last word follows a type, as the name of a function does */
    bool m_isWordLast;      /* nothing follows the last word yet */
    bool m_hasParameters;   /* a pair of parentheses was seen */
    bool m_isAssigned;      /* what follows is a value */
    bool m_isTypedef;
    bool m_isNamespace;
    bool m_isOperator; /* defines an operator, whose name may contain = */
    bool m_isStatic;
    bool m_isInline;
    bool m_isExtern;
    bool m_isWordUnknown; /* the last word is not of the language */
    bool m_isUnsure;      /* another one was not */
    bool m_hasAttribute;
    bool m_isExternC;
    bool m_isExternCpp;
    GroupType m_group;
    FunctionMacro m_macro;
    Token m_function; /* the function found, of length 0 when there is none */
} Declaration;

typedef struct Scanner {
    const char* m_text;
    Scan* m_scan;
    ScopeType* m_scopes;
    size_t m_scopeCount;
    size_t m_parentheses;
    size_t m_brackets;
    size_t m_angles;           /* of the parameters of a template */
    size_t m_angleParentheses; /* open between these angles, where < and > compare */
    size_t m_conditions;
    size_t m_skipped; /* the number of #if open when #if 0 was met, or 0 */
    bool m_isLineStart;
    bool m_isUnsure; /* a word alone on its line may be a macro that opens extern "C" */
    bool m_isInDirective;
    Directive m_directive;
    size_t m_argumentStart;
    Declaration m_declaration;
    char* m_label; /* of the function of the declaration, or NULL when there is none */
    size_t m_labelLength;
} Scanner;

/**
 * Note why the text cannot be completed. Only the first reason is kept.
 * @param scanner The scanner.
 * @param position Where it is.
 * @param problem The reason.
 */
static void setProblem(Scanner* scanner, const char* position, const char* problem) {
    if (scanner->m_scan->m_problem != NULL) {
        return;
    }

    scanner->m_scan->m_problem = problem;
    scanner->m_scan->m_problemLine = 1;

    for (const char* character = scanner->m_text; character < position; character++) {
        scanner->m_scan->m_problemLine += *character == '\n';
    }
}

/**
 * Check whether the scanner is in a scope of some type, at any level.
 * @param scanner The scanner.
 * @param type The type.
 * @return Whether it is.
 */
static bool isInScope(const Scanner* scanner, ScopeType type) {
    for (size_t i = 0; i < scanner->m_scopeCount; i++) {
        if (scanner->m_scopes[i] == type) {
            return true;
        }
    }

    return false;
}

/**
 * Check whether declarations are read, or skipped because they are in a class or in a body.
 * @param scanner The scanner.
 * @return Whether they are read.
 */
static bool isReading(const Scanner* scanner) { return !isInScope(scanner, SCOPE_BODY) && !isInScope(scanner, SCOPE_OTHER); }

/**
 * Check whether the current declaration is in a block extern "C". The innermost block decides.
 * @param scanner The scanner.
 * @return Whether it is.
 */
static bool isInExternC(const Scanner* scanner) {
    for (size_t i = scanner->m_scopeCount; i > 0; i--) {
        if (scanner->m_scopes[i - 1] == SCOPE_C || scanner->m_scopes[i - 1] == SCOPE_CPP) {
            return scanner->m_scopes[i - 1] == SCOPE_C;
        }
    }

    return false;
}

/**
 * Forget the current declaration.
 * @param scanner The scanner.
 */
static void resetDeclaration(Scanner* scanner) {
    memset(&scanner->m_declaration, 0, sizeof(Declaration));
    free(scanner->m_label);
    scanner->m_label = NULL;
}

/**
 * Read a part of a label, or of the value of a macro. A string with a backslash is a name that nothing defines, as it is not worked out.
 * @param token The part.
 * @return Its text, or its name between two PART_NAME, to free, or NULL when it is neither a string nor a name.
 */
static char* readPart(const Token* token) {
    if (isToken(token, "CS_ACTION_PREFIX")) {
        return formatText("%s", CS_ACTION_PREFIX);
    }
    if (isToken(token, "CS_EVALUATION_PREFIX")) {
        return formatText("%s", CS_EVALUATION_PREFIX);
    }
    if (token->m_type == TOKEN_STRING && memchr(token->m_start, '\\', token->m_length) != NULL) {
        return formatText("%c%c%c", PART_NAME, PART_ESCAPED, PART_NAME);
    }
    if (token->m_type == TOKEN_STRING && token->m_length >= 2) {
        char* text = copyText(token->m_start + 1, token->m_length - 2);
        for (char* character = text; *character != '\0'; character++) {
            *character = *character == PART_OPEN || *character == PART_CLOSE ? ' ' : *character;
        }
        return text;
    }

    return token->m_type == TOKEN_WORD ? formatText("%c%.*s%c", PART_NAME, (int)token->m_length, token->m_start, PART_NAME) : NULL;
}

/**
 * Check whether the scanner is between the parentheses of a label.
 * @param scanner The scanner.
 * @return Whether it is.
 */
static bool isInLabel(const Scanner* scanner) { return scanner->m_parentheses > 0 && scanner->m_declaration.m_group == GROUP_LABEL && isReading(scanner); }

/**
 * Add a text to the label being read.
 * @param scanner The scanner.
 * @param text The text.
 */
static void extendLabel(Scanner* scanner, const char* text) {
    size_t length = strlen(text);

    scanner->m_labelLength = scanner->m_label != NULL ? scanner->m_labelLength : 0;

    for (size_t i = 0; i <= length; i++) {
        scanner->m_label = (char*)growArray(scanner->m_label, scanner->m_labelLength + i, sizeof(char));
        scanner->m_label[scanner->m_labelLength + i] = text[i];
    }

    scanner->m_labelLength += length;
}

/**
 * Close and open what may be there or not in the label being read.
 * @param scanner The scanner.
 * @param isClosing Whether to close it.
 * @param isOpening Whether to open another one, after that.
 */
static void groupLabel(Scanner* scanner, bool isClosing, bool isOpening) {
    const char close[] = {PART_CLOSE, '\0'};
    const char open[] = {PART_OPEN, '\0'};

    extendLabel(scanner, isClosing ? close : "");
    extendLabel(scanner, isOpening ? open : "");
}

/**
 * Read a token of a label, which is not a parenthesis. A comma separates the arguments of a call. The other signs and the numbers have no text.
 * @param scanner The scanner.
 * @param token The token.
 */
static void readLabel(Scanner* scanner, const Token* token) {
    char* part = readPart(token);

    if (part != NULL) {
        extendLabel(scanner, part);
    } else if (isToken(token, ",")) {
        groupLabel(scanner, true, true);
    }

    free(part);
}

/**
 * Add to the scan the function that the current declaration contains, if there is one.
 * @param scanner The scanner.
 * @param token The sign that ends the function.
 */
static void endFunction(Scanner* scanner, const Token* token) {
    Declaration* declaration = &scanner->m_declaration;
    Scan* scan = scanner->m_scan;
    const char marks[] = {PART_OPEN, PART_CLOSE, '\0'};
    bool isLabelled = scanner->m_label != NULL && scanner->m_label[strspn(scanner->m_label, marks)] != '\0';
    char* label = isLabelled ? copyText(scanner->m_label, scanner->m_labelLength) : NULL;
    bool isExternC = declaration->m_isExternC || (!declaration->m_isExternCpp && isInExternC(scanner));
    bool isInNamespace = isInScope(scanner, SCOPE_NAMESPACE);
    bool isNamed = declaration->m_function.m_length > 0;

    if (isNamed && (!isInNamespace || isExternC || label != NULL || declaration->m_macro != MACRO_NONE)) {
        ScannedFunction function = {
            .m_name = copyText(declaration->m_function.m_start, declaration->m_function.m_length),
            .m_label = label,
            .m_macro = declaration->m_macro,
            .m_start = declaration->m_start,
            .m_end = (size_t)(token->m_start - scanner->m_text),
            .m_isDefined = isToken(token, "{"),
            .m_isStatic = declaration->m_isStatic,
            .m_isInline = declaration->m_isInline,
            .m_isExtern = declaration->m_isExtern,
            .m_isExternC = isExternC,
            .m_isUnsure = scanner->m_isUnsure || declaration->m_isUnsure || declaration->m_isWordUnknown,
            .m_hasAttribute = declaration->m_hasAttribute,
            .m_depth = scanner->m_conditions,
            .m_isInNamespace = isInNamespace,
        };
        scan->m_functions = (ScannedFunction*)growArray(scan->m_functions, scan->m_functionCount, sizeof(ScannedFunction));
        scan->m_functions[scan->m_functionCount] = function;
        scan->m_functionCount++;
    } else {
        free(label);
        if (isNamed && isToken(token, "{")) {
            scan->m_hiddenNames = (char**)growArray(scan->m_hiddenNames, scan->m_hiddenCount, sizeof(char*));
            scan->m_hiddenNames[scan->m_hiddenCount] = copyText(declaration->m_function.m_start, declaration->m_function.m_length);
            scan->m_hiddenCount++;
        }
    }

    declaration->m_macro = MACRO_NONE;
    declaration->m_function.m_length = 0;
    free(scanner->m_label);
    scanner->m_label = NULL;
}

/**
 * End the current declaration.
 * @param scanner The scanner.
 * @param token Its last token.
 */
static void endDeclaration(Scanner* scanner, const Token* token) {
    Scan* scan = scanner->m_scan;

    scan->m_itemEnds = (size_t*)growArray(scan->m_itemEnds, scan->m_itemCount, sizeof(size_t));
    scan->m_itemEnds[scan->m_itemCount] = (size_t)(token->m_start - scanner->m_text) + token->m_length;
    scan->m_itemCount++;
    resetDeclaration(scanner);
}

/**
 * Read a word of a declaration.
 * @param scanner The scanner.
 * @param token The word.
 */
static void readWord(Scanner* scanner, const Token* token) {
    Declaration* declaration = &scanner->m_declaration;
    Scan* scan = scanner->m_scan;

    if (isTokenIn(token, " __attribute__ __attribute __declspec alignas _Alignas noexcept throw ")) {
        declaration->m_hasAttribute = declaration->m_hasAttribute || !isTokenIn(token, " alignas _Alignas noexcept throw ");
        declaration->m_group = GROUP_ATTRIBUTE;
        return;
    }
    if (isTokenIn(token, " asm __asm__ __asm ")) {
        declaration->m_group = GROUP_LABEL;
        return;
    }

    scan->m_names = (char**)growArray(scan->m_names, scan->m_nameCount, sizeof(char*));
    scan->m_names[scan->m_nameCount] = copyText(token->m_start, token->m_length);
    scan->m_nameCount++;

    declaration->m_group = isTokenIn(token, " decltype typeof __typeof__ __typeof _Atomic ") ? GROUP_TYPE : GROUP_PARAMETERS;
    declaration->m_isTypedef = declaration->m_isTypedef || isToken(token, "typedef") || isToken(token, "using");
    declaration->m_isNamespace = declaration->m_isNamespace || isToken(token, "namespace");
    declaration->m_isOperator = declaration->m_isOperator || isToken(token, "operator");
    declaration->m_isStatic = declaration->m_isStatic || isToken(token, "static");
    declaration->m_isInline = declaration->m_isInline || isTokenIn(token, " inline __inline __inline__ constexpr consteval ");
    declaration->m_isExtern = declaration->m_isExtern || isToken(token, "extern");
    declaration->m_isUnsure = declaration->m_isUnsure || declaration->m_isWordUnknown;
    declaration->m_isWordUnknown =
        !isTokenIn(token,
                   " CS_ACTION CS_EVALUATION static inline __inline __inline__ constexpr consteval extern void int bool _Bool char short long signed unsigned float double auto const volatile "
                   "override final try ");
    declaration->m_isWordAfterType = declaration->m_isAfterType;
    declaration->m_word = *token;
    declaration->m_isWordLast = true;
    declaration->m_isAfterType = true;
}

/**
 * Read a string of a declaration: the language of extern, or something without interest.
 * @param scanner The scanner.
 * @param token The string.
 */
static void readString(Scanner* scanner, const Token* token) {
    Declaration* declaration = &scanner->m_declaration;

    if (declaration->m_isWordLast && isToken(&declaration->m_word, "extern")) {
        declaration->m_isExternC = isToken(token, "\"C\"");
        declaration->m_isExternCpp = isToken(token, "\"C++\"");
    }
}

/**
 * Open a parenthesis. When it follows a name that follows a type, it starts the parameters of a function. When it follows a
 * macro of corstate.h, it contains the name of a function.
 * @param scanner The scanner.
 * @param token The parenthesis.
 */
static void openParenthesis(Scanner* scanner, const Token* token) {
    Declaration* declaration = &scanner->m_declaration;

    if (isInLabel(scanner)) {
        groupLabel(scanner, false, true);
    }

    scanner->m_parentheses++;

    if (scanner->m_parentheses > 1 || declaration->m_group != GROUP_PARAMETERS) {
        return;
    }

    if (declaration->m_isWordLast && isTokenIn(&declaration->m_word, " CS_ACTION CS_EVALUATION ")) {
        declaration->m_macro = isToken(&declaration->m_word, "CS_ACTION") ? MACRO_ACTION : MACRO_EVALUATION;
        declaration->m_group = GROUP_MACRO;
    } else if (declaration->m_isWordLast && declaration->m_isWordAfterType && !declaration->m_isAssigned && !declaration->m_isTypedef) {
        endFunction(scanner, token);
        declaration->m_function = declaration->m_word;
        declaration->m_isWordUnknown = false;
    }

    declaration->m_hasParameters = true;
    declaration->m_isAfterType = false;
    declaration->m_isWordLast = false;
}

/**
 * Close a parenthesis.
 * @param scanner The scanner.
 * @param token The parenthesis.
 */
static void closeParenthesis(Scanner* scanner, const Token* token) {
    if (scanner->m_parentheses == 0) {
        setProblem(scanner, token->m_start, "a parenthesis is closed but was not opened");
        return;
    }

    scanner->m_parentheses--;

    if (isInLabel(scanner)) {
        groupLabel(scanner, true, false);
    }

    if (scanner->m_parentheses == 0) {
        scanner->m_declaration.m_group = GROUP_PARAMETERS;
    }
}

/**
 * Open a brace, and decide what it contains from the declaration before it.
 * @param scanner The scanner.
 * @param token The brace.
 */
static void openBrace(Scanner* scanner, const Token* token) {
    const Declaration* declaration = &scanner->m_declaration;
    ScopeType type = SCOPE_OTHER;

    if (isReading(scanner) && scanner->m_parentheses == 0 && !declaration->m_isAssigned) {
        if (declaration->m_tokenCount == 2 && (declaration->m_isExternC || declaration->m_isExternCpp)) {
            type = declaration->m_isExternC ? SCOPE_C : SCOPE_CPP;
        } else if (declaration->m_isNamespace) {
            type = SCOPE_NAMESPACE;
        } else if (declaration->m_hasParameters || declaration->m_tokenCount == 0) {
            type = SCOPE_BODY;
            endFunction(scanner, token);
        }
    }

    scanner->m_scopes = (ScopeType*)growArray(scanner->m_scopes, scanner->m_scopeCount, sizeof(ScopeType));
    scanner->m_scopes[scanner->m_scopeCount] = type;
    scanner->m_scopeCount++;

    if (type != SCOPE_OTHER) {
        resetDeclaration(scanner);
    }
}

/**
 * Close a brace.
 * @param scanner The scanner.
 * @param token The brace.
 */
static void closeBrace(Scanner* scanner, const Token* token) {
    if (scanner->m_scopeCount == 0) {
        setProblem(scanner, token->m_start, "a brace is closed but was not opened");
        return;
    }

    scanner->m_scopeCount--;

    if (!isReading(scanner)) {
        return;
    }

    if (scanner->m_scopes[scanner->m_scopeCount] == SCOPE_BODY) {
        endDeclaration(scanner, token);
    } else if (scanner->m_scopes[scanner->m_scopeCount] == SCOPE_OTHER) {
        scanner->m_declaration.m_isAfterType = true;
        scanner->m_declaration.m_isWordLast = false;
    } else {
        resetDeclaration(scanner);
    }
}

/**
 * Read a sign of a declaration, outside of any parenthesis.
 * @param scanner The scanner.
 * @param token The sign, neither a brace nor a parenthesis.
 */
static void readSign(Scanner* scanner, const Token* token) {
    Declaration* declaration = &scanner->m_declaration;

    if (*token->m_start == ';') {
        endFunction(scanner, token);
        endDeclaration(scanner, token);
        return;
    }

    if (*token->m_start == ',') {
        endFunction(scanner, token);
        declaration->m_isAssigned = false;
    } else if (*token->m_start == '=' && !declaration->m_isOperator) {
        endFunction(scanner, token);
        declaration->m_isAssigned = true;
    }

    declaration->m_isAfterType = strchr("*&>,", *token->m_start) != NULL;
    declaration->m_isWordLast = false;
}

/**
 * Read a token of the parameters of a template, which may contain anything.
 * @param scanner The scanner.
 * @param token The token.
 * @return Whether the token was one of these.
 */
static bool readTemplate(Scanner* scanner, const Token* token) {
    const Declaration* declaration = &scanner->m_declaration;
    bool isOpening = isToken(token, "<");

    if (scanner->m_angles == 0 && !(isOpening && declaration->m_isWordLast && isToken(&declaration->m_word, "template"))) {
        return false;
    }

    scanner->m_angleParentheses += isToken(token, "(");
    scanner->m_angleParentheses -= scanner->m_angleParentheses > 0 && isToken(token, ")");

    if (scanner->m_angleParentheses == 0) {
        scanner->m_angles += isOpening;
        scanner->m_angles -= isToken(token, ">");
    }

    return true;
}

/**
 * Read a token between square brackets, or a bracket. An array or an attribute changes nothing to the declaration.
 * @param scanner The scanner.
 * @param token The token.
 * @return Whether the token was one of these.
 */
static bool readBracket(Scanner* scanner, const Token* token) {
    bool isSign = token->m_type == TOKEN_SIGN;

    if (isSign && *token->m_start == '[') {
        scanner->m_declaration.m_hasAttribute = true;
        scanner->m_brackets++;
        return true;
    }

    if (scanner->m_brackets > 0) {
        scanner->m_brackets -= isSign && *token->m_start == ']';
        return true;
    }

    return false;
}

/**
 * Read a token of the program itself.
 * @param scanner The scanner.
 * @param token The token.
 */
static void readCode(Scanner* scanner, const Token* token) {
    Scan* scan = scanner->m_scan;
    char sign = token->m_type == TOKEN_SIGN ? *token->m_start : '\0';
    size_t offset = (size_t)(token->m_start - scanner->m_text);

    scan->m_firstCode = scan->m_lastCode == 0 ? offset : scan->m_firstCode;
    scan->m_lastCode = offset + token->m_length;

    if (sign == '{') {
        openBrace(scanner, token);
        return;
    }
    if (sign == '}') {
        closeBrace(scanner, token);
        return;
    }
    if (!isReading(scanner)) {
        return;
    }

    scanner->m_declaration.m_start = scanner->m_declaration.m_tokenCount == 0 ? offset : scanner->m_declaration.m_start;
    scanner->m_declaration.m_tokenCount++;

    if (readTemplate(scanner, token) || readBracket(scanner, token)) {
        return;
    }

    if (sign == '(') {
        openParenthesis(scanner, token);
    } else if (sign == ')') {
        closeParenthesis(scanner, token);
    } else if (isInLabel(scanner)) {
        readLabel(scanner, token);
    } else if (scanner->m_parentheses > 0) {
        if (token->m_type == TOKEN_WORD && scanner->m_declaration.m_group == GROUP_MACRO) {
            scanner->m_declaration.m_function = *token;
        }
    } else if (token->m_type == TOKEN_WORD) {
        readWord(scanner, token);
    } else if (token->m_type == TOKEN_STRING) {
        readString(scanner, token);
    } else if (token->m_type == TOKEN_SIGN) {
        readSign(scanner, token);
    }
}

/**
 * Start a line of the preprocessor.
 * @param scanner The scanner.
 * @param token The sign #.
 */
static void startDirective(Scanner* scanner, const Token* token) {
    scanner->m_isInDirective = true;
    scanner->m_directive.m_keyword = NULL;
    scanner->m_argumentStart = 0;
    scanner->m_directive.m_start = (size_t)(token->m_start - scanner->m_text);
    scanner->m_directive.m_end = scanner->m_directive.m_start + 1;
}

/**
 * Read a token of a line of the preprocessor. The argument is the text from its first token to its last one.
 * @param scanner The scanner.
 * @param token The token.
 */
static void readDirective(Scanner* scanner, const Token* token) {
    Directive* directive = &scanner->m_directive;
    size_t end = (size_t)(token->m_start - scanner->m_text) + token->m_length;

    if (directive->m_keyword == NULL) {
        directive->m_keyword = copyText(token->m_start, token->m_length);
    } else {
        scanner->m_argumentStart = scanner->m_argumentStart > 0 ? scanner->m_argumentStart : (size_t)(token->m_start - scanner->m_text);
    }

    directive->m_end = end;
}

/**
 * End a line of the preprocessor, and follow the conditions. After the name of a function, each branch may have its own label.
 * @param scanner The scanner.
 */
static void endDirective(Scanner* scanner) {
    Directive* directive = &scanner->m_directive;
    Scan* scan = scanner->m_scan;

    scanner->m_isInDirective = false;
    directive->m_keyword = directive->m_keyword != NULL ? directive->m_keyword : copyText("", 0);
    directive->m_argument = scanner->m_argumentStart > 0 ? copyText(scanner->m_text + scanner->m_argumentStart, directive->m_end - scanner->m_argumentStart) : copyText("", 0);

    if (strncmp(directive->m_keyword, "if", 2) == 0) {
        scanner->m_conditions++;
        if (scanner->m_skipped == 0 && strcmp(directive->m_keyword, "if") == 0 && strcmp(directive->m_argument, "0") == 0) {
            scanner->m_skipped = scanner->m_conditions;
        }
    } else if (strncmp(directive->m_keyword, "el", 2) == 0 && scanner->m_skipped == scanner->m_conditions) {
        scanner->m_skipped = 0;
    } else if (strcmp(directive->m_keyword, "endif") == 0) {
        scanner->m_skipped = scanner->m_skipped == scanner->m_conditions ? 0 : scanner->m_skipped;
        if (scanner->m_conditions == 0) {
            setProblem(scanner, scanner->m_text + directive->m_start, "#endif without #if");
        } else {
            scanner->m_conditions--;
        }
    }

    bool isCondition = strncmp(directive->m_keyword, "if", 2) == 0 || strncmp(directive->m_keyword, "el", 2) == 0 || strcmp(directive->m_keyword, "endif") == 0;
    bool isAfterFunction = scanner->m_parentheses == 0 && scanner->m_declaration.m_function.m_length > 0 && isReading(scanner);

    if (isCondition && (isInLabel(scanner) || isAfterFunction)) {
        groupLabel(scanner, *directive->m_keyword == 'e', strcmp(directive->m_keyword, "endif") != 0);
    }

    directive->m_depth = scanner->m_conditions;
    directive->m_isSkipped = scanner->m_skipped > 0;
    scan->m_directives = (Directive*)growArray(scan->m_directives, scan->m_directiveCount, sizeof(Directive));
    scan->m_directives[scan->m_directiveCount] = *directive;
    scan->m_directiveCount++;
}

/**
 * Note that something can be added at the start of a line, if it is the case.
 * @param scanner The scanner.
 * @param offset The start of the line.
 */
static void addFreeLine(Scanner* scanner, size_t offset) {
    Scan* scan = scanner->m_scan;
    bool isFree = scanner->m_declaration.m_tokenCount == 0 && scanner->m_skipped == 0;

    if (!isFree || !isReading(scanner) || isInScope(scanner, SCOPE_NAMESPACE)) {
        return;
    }

    scan->m_freeLines = (FreeLine*)growArray(scan->m_freeLines, scan->m_freeLineCount, sizeof(FreeLine));
    scan->m_freeLines[scan->m_freeLineCount].m_offset = offset;
    scan->m_freeLines[scan->m_freeLineCount].m_depth = scanner->m_conditions;
    scan->m_freeLineCount++;
}

/**
 * Note a comment that starts a section. Its text is exact, apart from what surrounds it.
 * @param scanner The scanner.
 * @param token The comment.
 */
static void readMarker(Scanner* scanner, const Token* token) {
    static const char* const titles[SECTION_COUNT] = {"VARIABLE DEFINITION", "STATE DEFINITION", "TRANSITION DEFINITION"};
    static const char* const around = "/* \t\r\n-=";
    Scan* scan = scanner->m_scan;
    size_t length = token->m_length;
    size_t start = 0;

    while (start < length && strchr(around, token->m_start[start]) != NULL) {
        start++;
    }
    while (length > start && strchr(around, token->m_start[length - 1]) != NULL) {
        length--;
    }

    for (int section = 0; section < SECTION_COUNT; section++) {
        if (length - start == strlen(titles[section]) && strncmp(token->m_start + start, titles[section], length - start) == 0) {
            size_t offset = (size_t)(token->m_start - scanner->m_text);
            Marker marker = {(Section)section, offset, offset + token->m_length};
            scan->m_markers = (Marker*)growArray(scan->m_markers, scan->m_markerCount, sizeof(Marker));
            scan->m_markers[scan->m_markerCount] = marker;
            scan->m_markerCount++;
        }
    }
}

/**
 * Read one token, whatever it belongs to.
 * @param scanner The scanner.
 * @param token The token.
 */
static void readAnyToken(Scanner* scanner, const Token* token) {
    if (token->m_type == TOKEN_NEWLINE || token->m_type == TOKEN_END) {
        if (scanner->m_isInDirective) {
            endDirective(scanner);
        }

        scanner->m_isUnsure = scanner->m_isUnsure || (scanner->m_declaration.m_tokenCount == 1 && scanner->m_declaration.m_isWordUnknown);

        scanner->m_isLineStart = true;
        addFreeLine(scanner, (size_t)(token->m_start - scanner->m_text) + token->m_length);
        return;
    }

    if (token->m_problem != NULL && (token->m_type == TOKEN_COMMENT || (!scanner->m_isInDirective && scanner->m_skipped == 0))) {
        setProblem(scanner, token->m_start, token->m_problem);
    }

    if (token->m_type == TOKEN_COMMENT) {
        if (!scanner->m_isInDirective && scanner->m_skipped == 0 && isReading(scanner)) {
            readMarker(scanner, token);
        }
        return;
    }

    if (scanner->m_isInDirective) {
        readDirective(scanner, token);
    } else if (scanner->m_isLineStart && isToken(token, "#")) {
        startDirective(scanner, token);
    } else if (scanner->m_skipped == 0) {
        readCode(scanner, token);
    }

    scanner->m_isLineStart = false;
}

char* joinParts(const char* text) {
    char* parts = copyText("", 0);
    size_t position = 0;

    for (Token token = readToken(text, &position); token.m_type != TOKEN_END; token = readToken(text, &position)) {
        if (token.m_type == TOKEN_COMMENT || token.m_type == TOKEN_NEWLINE) {
            continue;
        }

        char* part = readPart(&token);
        char* longer = part != NULL ? formatText("%s%s", parts, part) : NULL;

        free(part);
        free(parts);
        parts = longer;

        if (parts == NULL) {
            return NULL;
        }
    }

    return parts;
}

Scan scanText(const char* text) {
    Scan scan;
    Scanner scanner;
    Token token = {TOKEN_NEWLINE, text, 0, NULL};
    size_t position = strncmp(text, "\xEF\xBB\xBF", 3) == 0 ? 3 : 0;

    memset(&scan, 0, sizeof(scan));
    memset(&scanner, 0, sizeof(scanner));
    scanner.m_text = text;
    scanner.m_scan = &scan;
    scanner.m_isLineStart = true;
    addFreeLine(&scanner, position);

    while (token.m_type != TOKEN_END) {
        token = readToken(text, &position);
        readAnyToken(&scanner, &token);
    }

    if (scanner.m_scopeCount > 0 || scanner.m_parentheses > 0 || scanner.m_brackets > 0 || scanner.m_angles > 0) {
        setProblem(&scanner, token.m_start, "a brace, a parenthesis or a bracket is not closed");
    }
    if (token.m_start > text && token.m_start[-1] == '\\') {
        setProblem(&scanner, token.m_start, "the last line ends with a backslash");
    }
    if (scanner.m_conditions > 0) {
        setProblem(&scanner, token.m_start, "#if without #endif");
    }
    if (scan.m_lastCode == 0) {
        scan.m_firstCode = strlen(text);
    }

    free(scanner.m_scopes);
    free(scanner.m_label);

    return scan;
}

void freeScan(Scan* scan) {
    for (size_t i = 0; i < scan->m_functionCount; i++) {
        free(scan->m_functions[i].m_name);
        free(scan->m_functions[i].m_label);
    }
    for (size_t i = 0; i < scan->m_hiddenCount; i++) {
        free(scan->m_hiddenNames[i]);
    }
    for (size_t i = 0; i < scan->m_nameCount; i++) {
        free(scan->m_names[i]);
    }
    for (size_t i = 0; i < scan->m_directiveCount; i++) {
        free(scan->m_directives[i].m_keyword);
        free(scan->m_directives[i].m_argument);
    }

    free(scan->m_functions);
    free(scan->m_hiddenNames);
    free(scan->m_names);
    free(scan->m_itemEnds);
    free(scan->m_markers);
    free(scan->m_directives);
    free(scan->m_freeLines);
    memset(scan, 0, sizeof(*scan));
}
