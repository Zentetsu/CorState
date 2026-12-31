/*
 * File: scanner.c
 * Created Date: Tuesday, December 22nd 2026, 4:42:40 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Thu Dec 31 2026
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
typedef enum {
    SCOPE_C,         /* extern "C" { } */
    SCOPE_CPP,       /* extern "C++" { } */
    SCOPE_NAMESPACE, /* namespace { } */
    SCOPE_BODY,      /* a function body, after which the declaration is over */
    SCOPE_OTHER      /* a class, an enumeration, a list of values: the declaration goes on after it */
} scope_type_t;

/* What the next pair of parentheses is, from the word before it. */
typedef enum { GROUP_PARAMETERS, GROUP_ATTRIBUTE, GROUP_LABEL, GROUP_TYPE, GROUP_MACRO } group_type_t;

/* The declaration being read, up to its semicolon or its body. */
typedef struct {
    size_t token_count;
    size_t start;            /* the first word */
    cs_token_t word;         /* the last word */
    bool is_after_type;      /* the last token can end a type */
    bool is_word_after_type; /* the last word follows a type, as the name of a function does */
    bool is_word_last;       /* nothing follows the last word yet */
    bool has_parameters;     /* a pair of parentheses was seen */
    bool is_assigned;        /* what follows is a value */
    bool is_typedef;
    bool is_namespace;
    bool is_operator; /* defines an operator, whose name may contain = */
    bool is_static;
    bool is_inline;
    bool is_extern;
    bool is_word_unknown; /* the last word is not of the language */
    bool is_unsure;       /* another one was not */
    bool has_attribute;
    bool is_extern_c;
    bool is_extern_cpp;
    group_type_t group;
    cs_function_macro_t macro;
    cs_token_t function; /* the function found, of length 0 when there is none */
} declaration_t;

typedef struct {
    const char* text;
    cs_scan_t* scan;
    scope_type_t* scopes;
    size_t scope_count;
    size_t parentheses;
    size_t brackets;
    size_t angles;            /* of the parameters of a template */
    size_t angle_parentheses; /* open between these angles, where < and > compare */
    size_t conditions;
    size_t skipped; /* the number of #if open when #if 0 was met, or 0 */
    bool is_line_start;
    bool is_unsure; /* a word alone on its line may be a macro that opens extern "C" */
    bool is_in_directive;
    cs_directive_t directive;
    size_t argument_start;
    declaration_t declaration;
    char* label; /* of the function of the declaration, or NULL when there is none */
    size_t label_length;
} scanner_t;

/**
 * Note why the text cannot be completed. Only the first reason is kept.
 * @param scanner The scanner.
 * @param position Where it is.
 * @param problem The reason.
 */
static void set_problem(scanner_t* scanner, const char* position, const char* problem) {
    if (scanner->scan->problem != NULL) {
        return;
    }

    scanner->scan->problem = problem;
    scanner->scan->problem_line = 1;

    for (const char* character = scanner->text; character < position; character++) {
        scanner->scan->problem_line += *character == '\n';
    }
}

/**
 * Check whether the scanner is in a scope of some type, at any level.
 * @param scanner The scanner.
 * @param type The type.
 * @return Whether it is.
 */
static bool is_in_scope(const scanner_t* scanner, scope_type_t type) {
    for (size_t i = 0; i < scanner->scope_count; i++) {
        if (scanner->scopes[i] == type) {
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
static bool is_reading(const scanner_t* scanner) { return !is_in_scope(scanner, SCOPE_BODY) && !is_in_scope(scanner, SCOPE_OTHER); }

/**
 * Check whether the current declaration is in a block extern "C". The innermost block decides.
 * @param scanner The scanner.
 * @return Whether it is.
 */
static bool is_in_extern_c(const scanner_t* scanner) {
    for (size_t i = scanner->scope_count; i > 0; i--) {
        if (scanner->scopes[i - 1] == SCOPE_C || scanner->scopes[i - 1] == SCOPE_CPP) {
            return scanner->scopes[i - 1] == SCOPE_C;
        }
    }

    return false;
}

/**
 * Forget the current declaration.
 * @param scanner The scanner.
 */
static void reset_declaration(scanner_t* scanner) {
    memset(&scanner->declaration, 0, sizeof(declaration_t));
    free(scanner->label);
    scanner->label = NULL;
}

/**
 * Read a part of a label, or of the value of a macro. A string with a backslash is a name that nothing defines, as it is not worked out.
 * @param token The part.
 * @return Its text, or its name between two CS_SCANNER_PART_NAME, to free, or NULL when it is neither a string nor a name.
 */
static char* read_part(const cs_token_t* token) {
    if (csg_tokenizer_is_token(token, "CS_ACTION_PREFIX")) {
        return csg_util_format_text("%s", CS_ACTION_PREFIX);
    }
    if (csg_tokenizer_is_token(token, "CS_EVALUATION_PREFIX")) {
        return csg_util_format_text("%s", CS_EVALUATION_PREFIX);
    }
    if (token->type == TOKEN_STRING && memchr(token->start, '\\', token->length) != NULL) {
        return csg_util_format_text("%c%c%c", CS_SCANNER_PART_NAME, CS_SCANNER_PART_ESCAPED, CS_SCANNER_PART_NAME);
    }
    if (token->type == TOKEN_STRING && token->length >= 2) {
        char* text = csg_util_copy_text(token->start + 1, token->length - 2);
        for (char* character = text; *character != '\0'; character++) {
            *character = *character == CS_SCANNER_PART_OPEN || *character == CS_SCANNER_PART_CLOSE ? ' ' : *character;
        }
        return text;
    }

    return token->type == TOKEN_WORD ? csg_util_format_text("%c%.*s%c", CS_SCANNER_PART_NAME, (int)token->length, token->start, CS_SCANNER_PART_NAME) : NULL;
}

/**
 * Check whether the scanner is between the parentheses of a label.
 * @param scanner The scanner.
 * @return Whether it is.
 */
static bool is_in_label(const scanner_t* scanner) { return scanner->parentheses > 0 && scanner->declaration.group == GROUP_LABEL && is_reading(scanner); }

/**
 * Add a text to the label being read.
 * @param scanner The scanner.
 * @param text The text.
 */
static void extend_label(scanner_t* scanner, const char* text) {
    size_t length = strlen(text);

    scanner->label_length = scanner->label != NULL ? scanner->label_length : 0;

    for (size_t i = 0; i <= length; i++) {
        scanner->label = (char*)csg_util_grow_array(scanner->label, scanner->label_length + i, sizeof(char));
        scanner->label[scanner->label_length + i] = text[i];
    }

    scanner->label_length += length;
}

/**
 * Close and open what may be there or not in the label being read.
 * @param scanner The scanner.
 * @param is_closing Whether to close it.
 * @param is_opening Whether to open another one, after that.
 */
static void group_label(scanner_t* scanner, bool is_closing, bool is_opening) {
    const char close[] = {CS_SCANNER_PART_CLOSE, '\0'};
    const char open[] = {CS_SCANNER_PART_OPEN, '\0'};

    extend_label(scanner, is_closing ? close : "");
    extend_label(scanner, is_opening ? open : "");
}

/**
 * Read a token of a label, which is not a parenthesis. A comma separates the arguments of a call. The other signs and the numbers have no text.
 * @param scanner The scanner.
 * @param token The token.
 */
static void read_label(scanner_t* scanner, const cs_token_t* token) {
    char* part = read_part(token);

    if (part != NULL) {
        extend_label(scanner, part);
    } else if (csg_tokenizer_is_token(token, ",")) {
        group_label(scanner, true, true);
    }

    free(part);
}

/**
 * Add to the scan the function that the current declaration contains, if there is one.
 * @param scanner The scanner.
 * @param token The sign that ends the function.
 */
static void end_function(scanner_t* scanner, const cs_token_t* token) {
    declaration_t* declaration = &scanner->declaration;
    cs_scan_t* scan = scanner->scan;
    const char marks[] = {CS_SCANNER_PART_OPEN, CS_SCANNER_PART_CLOSE, '\0'};
    bool is_labelled = scanner->label != NULL && scanner->label[strspn(scanner->label, marks)] != '\0';
    char* label = is_labelled ? csg_util_copy_text(scanner->label, scanner->label_length) : NULL;
    bool is_extern_c = declaration->is_extern_c || (!declaration->is_extern_cpp && is_in_extern_c(scanner));
    bool is_in_namespace = is_in_scope(scanner, SCOPE_NAMESPACE);
    bool is_named = declaration->function.length > 0;

    if (is_named && (!is_in_namespace || is_extern_c || label != NULL || declaration->macro != MACRO_NONE)) {
        cs_scanned_function_t function = {
            .name = csg_util_copy_text(declaration->function.start, declaration->function.length),
            .label = label,
            .macro = declaration->macro,
            .start = declaration->start,
            .end = (size_t)(token->start - scanner->text),
            .is_defined = csg_tokenizer_is_token(token, "{"),
            .is_static = declaration->is_static,
            .is_inline = declaration->is_inline,
            .is_extern = declaration->is_extern,
            .is_extern_c = is_extern_c,
            .is_unsure = scanner->is_unsure || declaration->is_unsure || declaration->is_word_unknown,
            .has_attribute = declaration->has_attribute,
            .depth = scanner->conditions,
            .is_in_namespace = is_in_namespace,
        };
        scan->functions = (cs_scanned_function_t*)csg_util_grow_array(scan->functions, scan->function_count, sizeof(cs_scanned_function_t));
        scan->functions[scan->function_count] = function;
        scan->function_count++;
    } else {
        free(label);
        if (is_named && csg_tokenizer_is_token(token, "{")) {
            scan->hidden_names = (char**)csg_util_grow_array(scan->hidden_names, scan->hidden_count, sizeof(char*));
            scan->hidden_names[scan->hidden_count] = csg_util_copy_text(declaration->function.start, declaration->function.length);
            scan->hidden_count++;
        }
    }

    declaration->macro = MACRO_NONE;
    declaration->function.length = 0;
    free(scanner->label);
    scanner->label = NULL;
}

/**
 * End the current declaration.
 * @param scanner The scanner.
 * @param token Its last token.
 */
static void end_declaration(scanner_t* scanner, const cs_token_t* token) {
    cs_scan_t* scan = scanner->scan;

    scan->item_ends = (size_t*)csg_util_grow_array(scan->item_ends, scan->item_count, sizeof(size_t));
    scan->item_ends[scan->item_count] = (size_t)(token->start - scanner->text) + token->length;
    scan->item_count++;
    reset_declaration(scanner);
}

/**
 * Read a word of a declaration.
 * @param scanner The scanner.
 * @param token The word.
 */
static void read_word(scanner_t* scanner, const cs_token_t* token) {
    declaration_t* declaration = &scanner->declaration;
    cs_scan_t* scan = scanner->scan;

    if (csg_tokenizer_is_token_in(token, " __attribute__ __attribute __declspec alignas _Alignas noexcept throw ")) {
        declaration->has_attribute = declaration->has_attribute || !csg_tokenizer_is_token_in(token, " alignas _Alignas noexcept throw ");
        declaration->group = GROUP_ATTRIBUTE;
        return;
    }
    if (csg_tokenizer_is_token_in(token, " asm __asm__ __asm ")) {
        declaration->group = GROUP_LABEL;
        return;
    }

    scan->names = (char**)csg_util_grow_array(scan->names, scan->name_count, sizeof(char*));
    scan->names[scan->name_count] = csg_util_copy_text(token->start, token->length);
    scan->name_count++;

    declaration->group = csg_tokenizer_is_token_in(token, " decltype typeof __typeof__ __typeof _Atomic ") ? GROUP_TYPE : GROUP_PARAMETERS;
    declaration->is_typedef = declaration->is_typedef || csg_tokenizer_is_token(token, "typedef") || csg_tokenizer_is_token(token, "using");
    declaration->is_namespace = declaration->is_namespace || csg_tokenizer_is_token(token, "namespace");
    declaration->is_operator = declaration->is_operator || csg_tokenizer_is_token(token, "operator");
    declaration->is_static = declaration->is_static || csg_tokenizer_is_token(token, "static");
    declaration->is_inline = declaration->is_inline || csg_tokenizer_is_token_in(token, " inline __inline __inline__ constexpr consteval ");
    declaration->is_extern = declaration->is_extern || csg_tokenizer_is_token(token, "extern");
    declaration->is_unsure = declaration->is_unsure || declaration->is_word_unknown;
    declaration->is_word_unknown = !csg_tokenizer_is_token_in(
        token,
        " CS_ACTION CS_EVALUATION static inline __inline __inline__ constexpr consteval extern void int bool _Bool char short long signed unsigned float double auto const volatile "
        "override final try ");
    declaration->is_word_after_type = declaration->is_after_type;
    declaration->word = *token;
    declaration->is_word_last = true;
    declaration->is_after_type = true;
}

/**
 * Read a string of a declaration: the language of extern, or something without interest.
 * @param scanner The scanner.
 * @param token The string.
 */
static void read_string(scanner_t* scanner, const cs_token_t* token) {
    declaration_t* declaration = &scanner->declaration;

    if (declaration->is_word_last && csg_tokenizer_is_token(&declaration->word, "extern")) {
        declaration->is_extern_c = csg_tokenizer_is_token(token, "\"C\"");
        declaration->is_extern_cpp = csg_tokenizer_is_token(token, "\"C++\"");
    }
}

/**
 * Open a parenthesis. When it follows a name that follows a type, it starts the parameters of a function. When it follows a
 * macro of corstate.h, it contains the name of a function.
 * @param scanner The scanner.
 * @param token The parenthesis.
 */
static void open_parenthesis(scanner_t* scanner, const cs_token_t* token) {
    declaration_t* declaration = &scanner->declaration;

    if (is_in_label(scanner)) {
        group_label(scanner, false, true);
    }

    scanner->parentheses++;

    if (scanner->parentheses > 1 || declaration->group != GROUP_PARAMETERS) {
        return;
    }

    if (declaration->is_word_last && csg_tokenizer_is_token_in(&declaration->word, " CS_ACTION CS_EVALUATION ")) {
        declaration->macro = csg_tokenizer_is_token(&declaration->word, "CS_ACTION") ? MACRO_ACTION : MACRO_EVALUATION;
        declaration->group = GROUP_MACRO;
    } else if (declaration->is_word_last && declaration->is_word_after_type && !declaration->is_assigned && !declaration->is_typedef) {
        end_function(scanner, token);
        declaration->function = declaration->word;
        declaration->is_word_unknown = false;
    }

    declaration->has_parameters = true;
    declaration->is_after_type = false;
    declaration->is_word_last = false;
}

/**
 * Close a parenthesis.
 * @param scanner The scanner.
 * @param token The parenthesis.
 */
static void close_parenthesis(scanner_t* scanner, const cs_token_t* token) {
    if (scanner->parentheses == 0) {
        set_problem(scanner, token->start, "a parenthesis is closed but was not opened");
        return;
    }

    scanner->parentheses--;

    if (is_in_label(scanner)) {
        group_label(scanner, true, false);
    }

    if (scanner->parentheses == 0) {
        scanner->declaration.group = GROUP_PARAMETERS;
    }
}

/**
 * Open a brace, and decide what it contains from the declaration before it.
 * @param scanner The scanner.
 * @param token The brace.
 */
static void open_brace(scanner_t* scanner, const cs_token_t* token) {
    const declaration_t* declaration = &scanner->declaration;
    scope_type_t type = SCOPE_OTHER;

    if (is_reading(scanner) && scanner->parentheses == 0 && !declaration->is_assigned) {
        if (declaration->token_count == 2 && (declaration->is_extern_c || declaration->is_extern_cpp)) {
            type = declaration->is_extern_c ? SCOPE_C : SCOPE_CPP;
        } else if (declaration->is_namespace) {
            type = SCOPE_NAMESPACE;
        } else if (declaration->has_parameters || declaration->token_count == 0) {
            type = SCOPE_BODY;
            end_function(scanner, token);
        }
    }

    scanner->scopes = (scope_type_t*)csg_util_grow_array(scanner->scopes, scanner->scope_count, sizeof(scope_type_t));
    scanner->scopes[scanner->scope_count] = type;
    scanner->scope_count++;

    if (type != SCOPE_OTHER) {
        reset_declaration(scanner);
    }
}

/**
 * Close a brace.
 * @param scanner The scanner.
 * @param token The brace.
 */
static void close_brace(scanner_t* scanner, const cs_token_t* token) {
    if (scanner->scope_count == 0) {
        set_problem(scanner, token->start, "a brace is closed but was not opened");
        return;
    }

    scanner->scope_count--;

    if (!is_reading(scanner)) {
        return;
    }

    if (scanner->scopes[scanner->scope_count] == SCOPE_BODY) {
        end_declaration(scanner, token);
    } else if (scanner->scopes[scanner->scope_count] == SCOPE_OTHER) {
        scanner->declaration.is_after_type = true;
        scanner->declaration.is_word_last = false;
    } else {
        reset_declaration(scanner);
    }
}

/**
 * Read a sign of a declaration, outside of any parenthesis.
 * @param scanner The scanner.
 * @param token The sign, neither a brace nor a parenthesis.
 */
static void read_sign(scanner_t* scanner, const cs_token_t* token) {
    declaration_t* declaration = &scanner->declaration;

    if (*token->start == ';') {
        end_function(scanner, token);
        end_declaration(scanner, token);
        return;
    }

    if (*token->start == ',') {
        end_function(scanner, token);
        declaration->is_assigned = false;
    } else if (*token->start == '=' && !declaration->is_operator) {
        end_function(scanner, token);
        declaration->is_assigned = true;
    }

    declaration->is_after_type = strchr("*&>,", *token->start) != NULL;
    declaration->is_word_last = false;
}

/**
 * Read a token of the parameters of a template, which may contain anything.
 * @param scanner The scanner.
 * @param token The token.
 * @return Whether the token was one of these.
 */
static bool read_template(scanner_t* scanner, const cs_token_t* token) {
    const declaration_t* declaration = &scanner->declaration;
    bool is_opening = csg_tokenizer_is_token(token, "<");

    if (scanner->angles == 0 && !(is_opening && declaration->is_word_last && csg_tokenizer_is_token(&declaration->word, "template"))) {
        return false;
    }

    scanner->angle_parentheses += csg_tokenizer_is_token(token, "(");
    scanner->angle_parentheses -= scanner->angle_parentheses > 0 && csg_tokenizer_is_token(token, ")");

    if (scanner->angle_parentheses == 0) {
        scanner->angles += is_opening;
        scanner->angles -= csg_tokenizer_is_token(token, ">");
    }

    return true;
}

/**
 * Read a token between square brackets, or a bracket. An array or an attribute changes nothing to the declaration.
 * @param scanner The scanner.
 * @param token The token.
 * @return Whether the token was one of these.
 */
static bool read_bracket(scanner_t* scanner, const cs_token_t* token) {
    bool is_sign = token->type == TOKEN_SIGN;

    if (is_sign && *token->start == '[') {
        scanner->declaration.has_attribute = true;
        scanner->brackets++;
        return true;
    }

    if (scanner->brackets > 0) {
        scanner->brackets -= is_sign && *token->start == ']';
        return true;
    }

    return false;
}

/**
 * Read a token of the program itself.
 * @param scanner The scanner.
 * @param token The token.
 */
static void read_code(scanner_t* scanner, const cs_token_t* token) {
    cs_scan_t* scan = scanner->scan;
    char sign = token->type == TOKEN_SIGN ? *token->start : '\0';
    size_t offset = (size_t)(token->start - scanner->text);

    scan->first_code = scan->last_code == 0 ? offset : scan->first_code;
    scan->last_code = offset + token->length;

    if (sign == '{') {
        open_brace(scanner, token);
        return;
    }
    if (sign == '}') {
        close_brace(scanner, token);
        return;
    }
    if (!is_reading(scanner)) {
        return;
    }

    scanner->declaration.start = scanner->declaration.token_count == 0 ? offset : scanner->declaration.start;
    scanner->declaration.token_count++;

    if (read_template(scanner, token) || read_bracket(scanner, token)) {
        return;
    }

    if (sign == '(') {
        open_parenthesis(scanner, token);
    } else if (sign == ')') {
        close_parenthesis(scanner, token);
    } else if (is_in_label(scanner)) {
        read_label(scanner, token);
    } else if (scanner->parentheses > 0) {
        if (token->type == TOKEN_WORD && scanner->declaration.group == GROUP_MACRO) {
            scanner->declaration.function = *token;
        }
    } else if (token->type == TOKEN_WORD) {
        read_word(scanner, token);
    } else if (token->type == TOKEN_STRING) {
        read_string(scanner, token);
    } else if (token->type == TOKEN_SIGN) {
        read_sign(scanner, token);
    }
}

/**
 * Start a line of the preprocessor.
 * @param scanner The scanner.
 * @param token The sign #.
 */
static void start_directive(scanner_t* scanner, const cs_token_t* token) {
    scanner->is_in_directive = true;
    scanner->directive.keyword = NULL;
    scanner->argument_start = 0;
    scanner->directive.start = (size_t)(token->start - scanner->text);
    scanner->directive.end = scanner->directive.start + 1;
}

/**
 * Read a token of a line of the preprocessor. The argument is the text from its first token to its last one.
 * @param scanner The scanner.
 * @param token The token.
 */
static void read_directive(scanner_t* scanner, const cs_token_t* token) {
    cs_directive_t* directive = &scanner->directive;
    size_t end = (size_t)(token->start - scanner->text) + token->length;

    if (directive->keyword == NULL) {
        directive->keyword = csg_util_copy_text(token->start, token->length);
    } else {
        scanner->argument_start = scanner->argument_start > 0 ? scanner->argument_start : (size_t)(token->start - scanner->text);
    }

    directive->end = end;
}

/**
 * End a line of the preprocessor, and follow the conditions. After the name of a function, each branch may have its own label.
 * @param scanner The scanner.
 */
static void end_directive(scanner_t* scanner) {
    cs_directive_t* directive = &scanner->directive;
    cs_scan_t* scan = scanner->scan;

    scanner->is_in_directive = false;
    directive->keyword = directive->keyword != NULL ? directive->keyword : csg_util_copy_text("", 0);
    directive->argument = scanner->argument_start > 0 ? csg_util_copy_text(scanner->text + scanner->argument_start, directive->end - scanner->argument_start) : csg_util_copy_text("", 0);

    if (strncmp(directive->keyword, "if", 2) == 0) {
        scanner->conditions++;
        if (scanner->skipped == 0 && strcmp(directive->keyword, "if") == 0 && strcmp(directive->argument, "0") == 0) {
            scanner->skipped = scanner->conditions;
        }
    } else if (strncmp(directive->keyword, "el", 2) == 0 && scanner->skipped == scanner->conditions) {
        scanner->skipped = 0;
    } else if (strcmp(directive->keyword, "endif") == 0) {
        scanner->skipped = scanner->skipped == scanner->conditions ? 0 : scanner->skipped;
        if (scanner->conditions == 0) {
            set_problem(scanner, scanner->text + directive->start, "#endif without #if");
        } else {
            scanner->conditions--;
        }
    }

    bool is_condition = strncmp(directive->keyword, "if", 2) == 0 || strncmp(directive->keyword, "el", 2) == 0 || strcmp(directive->keyword, "endif") == 0;
    bool is_after_function = scanner->parentheses == 0 && scanner->declaration.function.length > 0 && is_reading(scanner);

    if (is_condition && (is_in_label(scanner) || is_after_function)) {
        group_label(scanner, *directive->keyword == 'e', strcmp(directive->keyword, "endif") != 0);
    }

    directive->depth = scanner->conditions;
    directive->is_skipped = scanner->skipped > 0;
    scan->directives = (cs_directive_t*)csg_util_grow_array(scan->directives, scan->directive_count, sizeof(cs_directive_t));
    scan->directives[scan->directive_count] = *directive;
    scan->directive_count++;
}

/**
 * Note that something can be added at the start of a line, if it is the case.
 * @param scanner The scanner.
 * @param offset The start of the line.
 */
static void add_free_line(scanner_t* scanner, size_t offset) {
    cs_scan_t* scan = scanner->scan;
    bool is_free = scanner->declaration.token_count == 0 && scanner->skipped == 0;

    if (!is_free || !is_reading(scanner) || is_in_scope(scanner, SCOPE_NAMESPACE)) {
        return;
    }

    scan->free_lines = (cs_free_line_t*)csg_util_grow_array(scan->free_lines, scan->free_line_count, sizeof(cs_free_line_t));
    scan->free_lines[scan->free_line_count].offset = offset;
    scan->free_lines[scan->free_line_count].depth = scanner->conditions;
    scan->free_line_count++;
}

/**
 * Note a comment that starts a section. Its text is exact, apart from what surrounds it.
 * @param scanner The scanner.
 * @param token The comment.
 */
static void read_marker(scanner_t* scanner, const cs_token_t* token) {
    static const char* const titles[SECTION_COUNT] = {"VARIABLE DEFINITION", "STATE DEFINITION", "TRANSITION DEFINITION"};
    static const char* const around = "/* \t\r\n-=";
    cs_scan_t* scan = scanner->scan;
    size_t length = token->length;
    size_t start = 0;

    while (start < length && strchr(around, token->start[start]) != NULL) {
        start++;
    }
    while (length > start && strchr(around, token->start[length - 1]) != NULL) {
        length--;
    }

    for (int section = 0; section < SECTION_COUNT; section++) {
        if (length - start == strlen(titles[section]) && strncmp(token->start + start, titles[section], length - start) == 0) {
            size_t offset = (size_t)(token->start - scanner->text);
            cs_marker_t marker = {(cs_section_t)section, offset, offset + token->length};
            scan->markers = (cs_marker_t*)csg_util_grow_array(scan->markers, scan->marker_count, sizeof(cs_marker_t));
            scan->markers[scan->marker_count] = marker;
            scan->marker_count++;
        }
    }
}

/**
 * Read one token, whatever it belongs to.
 * @param scanner The scanner.
 * @param token The token.
 */
static void read_any_token(scanner_t* scanner, const cs_token_t* token) {
    if (token->type == TOKEN_NEWLINE || token->type == TOKEN_END) {
        if (scanner->is_in_directive) {
            end_directive(scanner);
        }

        scanner->is_unsure = scanner->is_unsure || (scanner->declaration.token_count == 1 && scanner->declaration.is_word_unknown);

        scanner->is_line_start = true;
        add_free_line(scanner, (size_t)(token->start - scanner->text) + token->length);
        return;
    }

    if (token->problem != NULL && (token->type == TOKEN_COMMENT || (!scanner->is_in_directive && scanner->skipped == 0))) {
        set_problem(scanner, token->start, token->problem);
    }

    if (token->type == TOKEN_COMMENT) {
        if (!scanner->is_in_directive && scanner->skipped == 0 && is_reading(scanner)) {
            read_marker(scanner, token);
        }
        return;
    }

    if (scanner->is_in_directive) {
        read_directive(scanner, token);
    } else if (scanner->is_line_start && csg_tokenizer_is_token(token, "#")) {
        start_directive(scanner, token);
    } else if (scanner->skipped == 0) {
        read_code(scanner, token);
    }

    scanner->is_line_start = false;
}

char* csg_scanner_join_parts(const char* text) {
    char* parts = csg_util_copy_text("", 0);
    size_t position = 0;

    for (cs_token_t token = csg_tokenizer_read_token(text, &position); token.type != TOKEN_END; token = csg_tokenizer_read_token(text, &position)) {
        if (token.type == TOKEN_COMMENT || token.type == TOKEN_NEWLINE) {
            continue;
        }

        char* part = read_part(&token);
        char* longer = part != NULL ? csg_util_format_text("%s%s", parts, part) : NULL;

        free(part);
        free(parts);
        parts = longer;

        if (parts == NULL) {
            return NULL;
        }
    }

    return parts;
}

cs_scan_t csg_scanner_scan_text(const char* text) {
    cs_scan_t scan;
    scanner_t scanner;
    cs_token_t token = {TOKEN_NEWLINE, text, 0, NULL};
    size_t position = strncmp(text, "\xEF\xBB\xBF", 3) == 0 ? 3 : 0;

    memset(&scan, 0, sizeof(scan));
    memset(&scanner, 0, sizeof(scanner));
    scanner.text = text;
    scanner.scan = &scan;
    scanner.is_line_start = true;
    add_free_line(&scanner, position);

    while (token.type != TOKEN_END) {
        token = csg_tokenizer_read_token(text, &position);
        read_any_token(&scanner, &token);
    }

    if (scanner.scope_count > 0 || scanner.parentheses > 0 || scanner.brackets > 0 || scanner.angles > 0) {
        set_problem(&scanner, token.start, "a brace, a parenthesis or a bracket is not closed");
    }
    if (token.start > text && token.start[-1] == '\\') {
        set_problem(&scanner, token.start, "the last line ends with a backslash");
    }
    if (scanner.conditions > 0) {
        set_problem(&scanner, token.start, "#if without #endif");
    }
    if (scan.last_code == 0) {
        scan.first_code = strlen(text);
    }

    free(scanner.scopes);
    free(scanner.label);

    return scan;
}

void csg_scanner_free_scan(cs_scan_t* scan) {
    for (size_t i = 0; i < scan->function_count; i++) {
        free(scan->functions[i].name);
        free(scan->functions[i].label);
    }
    for (size_t i = 0; i < scan->hidden_count; i++) {
        free(scan->hidden_names[i]);
    }
    for (size_t i = 0; i < scan->name_count; i++) {
        free(scan->names[i]);
    }
    for (size_t i = 0; i < scan->directive_count; i++) {
        free(scan->directives[i].keyword);
        free(scan->directives[i].argument);
    }

    free(scan->functions);
    free(scan->hidden_names);
    free(scan->names);
    free(scan->item_ends);
    free(scan->markers);
    free(scan->directives);
    free(scan->free_lines);
    memset(scan, 0, sizeof(*scan));
}
