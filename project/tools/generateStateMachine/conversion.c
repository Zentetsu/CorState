/*
 * File: conversion.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#include "conversion.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "completion.h"
#include "diff.h"
#include "sources.h"
#include "tokenizer.h"

/* The new text of a file, as far as it is known. */
typedef struct Conversion {
    char* m_text;
    size_t m_copied; /* what was already copied from the old text */
    char* m_names;   /* the functions converted, for the user */
} Conversion;

/* A place in a declaration that is read word by word. */
typedef struct Cursor {
    const char* m_text;
    size_t m_position;    /* the end of the token */
    size_t m_previousEnd; /* the end of the one before */
    Token m_token;
} Cursor;

/**
 * Move to the next token of a declaration, whatever the newlines.
 * @param cursor The cursor.
 */
static void advance(Cursor* cursor) {
    cursor->m_previousEnd = cursor->m_position;

    do {
        cursor->m_token = readToken(cursor->m_text, &cursor->m_position);
    } while (cursor->m_token.m_type == TOKEN_NEWLINE);
}

/**
 * Move to the next token if this one is a word or a sign.
 * @param cursor The cursor.
 * @param word The word or the sign.
 * @return Whether it was.
 */
static bool take(Cursor* cursor, const char* word) {
    bool isTaken = isToken(&cursor->m_token, word);

    if (isTaken) {
        advance(cursor);
    }

    return isTaken;
}

/**
 * Tell that a declaration cannot be converted.
 * @param file The file.
 * @param token What prevents it.
 * @param function The function.
 */
static void refuse(const TextFile* file, const Token* token, const FunctionName* function) {
    size_t line = 1;

    for (const char* character = file->m_text; character < token->m_start; character++) {
        line += *character == '\n';
    }

    printMessage("%s:%zu: %s cannot be converted, because of \"%.*s\": only \"%s %s(void)\" alone, with or without extern \"C\" or its label, can be written %s(%s)", file->m_path, line,
                 function->m_name, (int)token->m_length, token->m_start, function->m_isAction ? "void" : "int", function->m_name, function->m_isAction ? "CS_ACTION" : "CS_EVALUATION",
                 function->m_name);
}

/**
 * Read the declarator of an old function: its type, its name, no parameter, and its label if there is one.
 * @param sources The sources.
 * @param text The text of the file.
 * @param scanned The function.
 * @param function The name that the machine gives.
 * @param start Receives the position of the type.
 * @param wrong Receives the first token that is not expected, when there is one.
 * @return The position of the end of the declarator, or 0 when a macro cannot stand for it.
 */
static size_t readDeclarator(const Sources* sources, const char* text, const ScannedFunction* scanned, const FunctionName* function, size_t* start, Token* wrong) {
    Cursor cursor = {text, scanned->m_start, 0, {TOKEN_END, text, 0, NULL}};
    char* label = formatText("\"%s\"", function->m_name);
    char* underscored = formatText("\"_%s\"", function->m_name);

    advance(&cursor);
    while (cursor.m_token.m_type == TOKEN_COMMENT || isTokenIn(&cursor.m_token, " extern \"C\" ")) {
        advance(&cursor);
    }

    *start = (size_t)(cursor.m_token.m_start - text);
    bool isRight = take(&cursor, function->m_isAction ? "void" : "int") && take(&cursor, function->m_name) && take(&cursor, "(");
    isRight = isRight && (take(&cursor, ")") || (take(&cursor, "void") && take(&cursor, ")")));
    size_t end = cursor.m_previousEnd;

    if (isRight && (take(&cursor, "asm") || take(&cursor, "__asm__") || take(&cursor, "__asm"))) {
        isRight = take(&cursor, "(") && (take(&cursor, label) || (sources->m_system == SYSTEM_MACOS && take(&cursor, underscored))) && take(&cursor, ")");
        end = cursor.m_previousEnd;
    }
    while (isRight && cursor.m_token.m_type == TOKEN_COMMENT) {
        advance(&cursor);
    }

    free(label);
    free(underscored);
    *wrong = cursor.m_token;

    isRight = isRight && isTokenIn(&cursor.m_token, " ; { ") && (size_t)(cursor.m_token.m_start - text) == scanned->m_end;

    return isRight ? end : 0;
}

/**
 * Convert one declaration or definition.
 * @param sources The sources.
 * @param file The file.
 * @param conversion The new text, completed.
 * @param scanned The declaration.
 * @param function The function.
 * @return Whether it was converted; if not, a message was printed.
 */
static bool convertOne(const Sources* sources, const TextFile* file, Conversion* conversion, const ScannedFunction* scanned, const FunctionName* function) {
    size_t start = 0;
    Token wrong;
    size_t end = readDeclarator(sources, file->m_text, scanned, function, &start, &wrong);

    if (end == 0) {
        refuse(file, &wrong, function);
        return false;
    }

    char* text = formatText("%s%.*s%s(%s)", conversion->m_text != NULL ? conversion->m_text : "", (int)(start - conversion->m_copied), file->m_text + conversion->m_copied,
                            function->m_isAction ? "CS_ACTION" : "CS_EVALUATION", function->m_name);
    char* names = conversion->m_names != NULL ? formatText("%s, %s", conversion->m_names, function->m_name) : formatText("%s", function->m_name);

    free(conversion->m_text);
    free(conversion->m_names);
    conversion->m_text = text;
    conversion->m_names = names;
    conversion->m_copied = end;

    return true;
}

/**
 * Find the function of the machine that a declaration writes in the old way: under its plain name, without another symbol. A
 * static function of a file is another one when the machine already finds its own. A function that has the label of the other system is left alone.
 * @param sources The sources.
 * @param file The place of the file.
 * @param scanned The declaration.
 * @return The function, or NULL when there is nothing to convert.
 */
static const FunctionName* findOldFunction(const Sources* sources, size_t file, const ScannedFunction* scanned) {
    const MachineFile* machine = sources->m_machine;

    for (size_t i = 0; i < machine->m_functionCount; i++) {
        const FunctionName* function = &machine->m_functions[i];
        bool isNamed = strcmp(scanned->m_name, function->m_name) == 0 || hasOldLabel(sources, scanned, function);

        if (!isNamed || scanned->m_macro != MACRO_NONE || hasSymbol(sources, file, scanned, function)) {
            continue;
        }

        FunctionState state = getState(sources, function);
        bool isOther = scanned->m_isStatic && getReason(sources, &state) == NULL;

        if (!isOther && !isForOtherSystem(sources, function)) {
            return function;
        }
    }

    return NULL;
}

/**
 * Convert the functions of one file.
 * @param sources The sources.
 * @param file The place of the file.
 * @param conversion Receives the new text and the names, or NULL when there is nothing to convert.
 * @return Whether everything could be converted; if not, a message was printed for each problem.
 */
static bool convertFile(const Sources* sources, size_t file, Conversion* conversion) {
    const Scan* scan = &sources->m_scans[file];
    const TextFile* text = &sources->m_files[file];
    bool isRight = true;

    for (size_t i = 0; i < scan->m_functionCount; i++) {
        const FunctionName* function = findOldFunction(sources, file, &scan->m_functions[i]);
        isRight = (function == NULL || convertOne(sources, text, conversion, &scan->m_functions[i], function)) && isRight;
    }

    if (conversion->m_text != NULL) {
        char* complete = formatText("%s%s", conversion->m_text, text->m_text + conversion->m_copied);
        free(conversion->m_text);
        conversion->m_text = complete;
    }

    return isRight;
}

/**
 * Work out what the files will be: converted, and with the #include they need.
 * @param sources The sources.
 * @param conversions The converted texts.
 * @param result Receives the files as they will be. To free, whatever is returned.
 * @return Whether they are right; if not, a message was printed.
 */
static bool planResult(const Sources* sources, const Conversion* conversions, Sources* result) {
    bool isRight = true;

    openSources(result, sources->m_machine, sources->m_system);

    for (size_t file = 0; file < result->m_fileCount; file++) {
        const char* text = conversions[file].m_text != NULL ? conversions[file].m_text : sources->m_files[file].m_text;
        result->m_uses[file].m_isUsing = conversions[file].m_text != NULL;
        result->m_files[file].m_text = copyText(text, strlen(text));
        result->m_files[file].m_size = strlen(text);
        isRight = scanSource(result, file) && isRight;
    }

    findMissingIncludes(result);

    for (size_t file = 0; file < result->m_fileCount && isRight; file++) {
        Additions additions = {{NULL}, result->m_uses[file].m_isIncludeAdded ? formatText("#include <corstate/corstate.h>\n") : NULL};
        isRight = completeFile(&result->m_files[file], &result->m_scans[file], &additions);
        freeAdditions(&additions);
    }

    return isRight && refreshSources(result);
}

/**
 * Write the converted files, or print the changes.
 * @param sources The sources, which receive the new texts.
 * @param conversions The converted texts.
 * @param result The files as they will be.
 * @param isDryRun Whether to print the changes only.
 * @return Whether it was done; if not, a message was printed.
 */
static bool finish(Sources* sources, const Conversion* conversions, const Sources* result, bool isDryRun) {
    bool isChanged = false;

    for (size_t file = 0; file < sources->m_fileCount; file++) {
        if (conversions[file].m_text != NULL) {
            isChanged = true;
            sources->m_files[file].m_newText = copyText(result->m_files[file].m_text, result->m_files[file].m_size);
            sources->m_files[file].m_newSize = result->m_files[file].m_size;
        }
    }

    if (!isDryRun && !writeTextFiles(sources->m_files, sources->m_fileCount)) {
        return false;
    }

    for (size_t file = 0; file < sources->m_fileCount; file++) {
        if (conversions[file].m_text != NULL && isDryRun) {
            printDiff(sources->m_files[file].m_path, sources->m_files[file].m_text, sources->m_files[file].m_newText);
        } else if (conversions[file].m_text != NULL) {
            printf("converted %s: %s\n", sources->m_files[file].m_path, conversions[file].m_names);
        }
    }

    if (!isChanged && !isDryRun) {
        puts("nothing to convert");
    }

    return true;
}

ExitCode convertFunctions(const MachineFile* machine, System system, bool isDryRun) {
    Sources sources;
    Sources result;
    Conversion* conversions = NULL;
    ExitCode code = EXIT_BAD_SOURCE;

    memset(&result, 0, sizeof(result));
    bool isReadable = readSources(&sources, machine, system);
    bool isRight = isReadable;

    for (size_t file = 0; file < sources.m_fileCount; file++) {
        conversions = (Conversion*)growArray(conversions, file, sizeof(Conversion));
        memset(&conversions[file], 0, sizeof(Conversion));
    }

    for (size_t file = 0; file < sources.m_fileCount && isReadable; file++) {
        isRight = convertFile(&sources, file, &conversions[file]) && isRight;
    }

    if (isRight && planResult(&sources, conversions, &result) && finish(&sources, conversions, &result, isDryRun)) {
        code = reportRemaining(&result);
    }

    for (size_t file = 0; file < sources.m_fileCount; file++) {
        free(conversions[file].m_text);
        free(conversions[file].m_names);
    }

    free(conversions);
    freeSources(&sources);
    freeSources(&result);

    return code;
}
