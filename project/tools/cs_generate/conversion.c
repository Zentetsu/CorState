/*
 * File: conversion.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#include "conversion.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "completion.h"
#include "diff.h"
#include "sources.h"
#include "tokenizer.h"

/* The new text of a file, as far as it is known. */
typedef struct {
    char* text;
    size_t copied; /* what was already copied from the old text */
    char* names;   /* the functions converted, for the user */
} conversion_t;

/* A place in a declaration that is read word by word. */
typedef struct {
    const char* text;
    size_t position;     /* the end of the token */
    size_t previous_end; /* the end of the one before */
    cs_token_t token;
} cursor_t;

/**
 * Move to the next token of a declaration, whatever the newlines.
 * @param cursor The cursor.
 */
static void advance(cursor_t* cursor) {
    cursor->previous_end = cursor->position;

    do {
        cursor->token = csg_tokenizer_read_token(cursor->text, &cursor->position);
    } while (cursor->token.type == TOKEN_NEWLINE);
}

/**
 * Move to the next token if this one is a word or a sign.
 * @param cursor The cursor.
 * @param word The word or the sign.
 * @return Whether it was.
 */
static bool take(cursor_t* cursor, const char* word) {
    bool is_taken = csg_tokenizer_is_token(&cursor->token, word);

    if (is_taken) {
        advance(cursor);
    }

    return is_taken;
}

/**
 * Tell that a declaration cannot be converted.
 * @param file The file.
 * @param token What prevents it.
 * @param function The function.
 */
static void refuse(const cs_text_file_t* file, const cs_token_t* token, const cs_function_name_t* function) {
    size_t line = 1;

    for (const char* character = file->text; character < token->start; character++) {
        line += *character == '\n';
    }

    csg_util_print_message("%s:%zu: %s cannot be converted, because of \"%.*s\": only \"%s %s(void)\" alone, with or without extern \"C\" or its label, can be written %s(%s)", file->path, line,
                           function->name, (int)token->length, token->start, function->is_action ? "void" : "int", function->name, function->is_action ? "CS_ACTION" : "CS_EVALUATION", function->name);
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
static size_t read_declarator(const cs_sources_t* sources, const char* text, const cs_scanned_function_t* scanned, const cs_function_name_t* function, size_t* start, cs_token_t* wrong) {
    cursor_t cursor = {text, scanned->start, 0, {TOKEN_END, text, 0, NULL}};
    char* label = csg_util_format_text("\"%s\"", function->name);
    char* underscored = csg_util_format_text("\"_%s\"", function->name);

    advance(&cursor);
    while (cursor.token.type == TOKEN_COMMENT || csg_tokenizer_is_token_in(&cursor.token, " extern \"C\" ")) {
        advance(&cursor);
    }

    *start = (size_t)(cursor.token.start - text);
    bool is_right = take(&cursor, function->is_action ? "void" : "int") && take(&cursor, function->name) && take(&cursor, "(");
    is_right = is_right && (take(&cursor, ")") || (take(&cursor, "void") && take(&cursor, ")")));
    size_t end = cursor.previous_end;

    if (is_right && (take(&cursor, "asm") || take(&cursor, "__asm__") || take(&cursor, "__asm"))) {
        is_right = take(&cursor, "(") && (take(&cursor, label) || (sources->system == SYSTEM_MACOS && take(&cursor, underscored))) && take(&cursor, ")");
        end = cursor.previous_end;
    }
    while (is_right && cursor.token.type == TOKEN_COMMENT) {
        advance(&cursor);
    }

    free(label);
    free(underscored);
    *wrong = cursor.token;

    is_right = is_right && csg_tokenizer_is_token_in(&cursor.token, " ; { ") && (size_t)(cursor.token.start - text) == scanned->end;

    return is_right ? end : 0;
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
static bool convert_one(const cs_sources_t* sources, const cs_text_file_t* file, conversion_t* conversion, const cs_scanned_function_t* scanned, const cs_function_name_t* function) {
    size_t start = 0;
    cs_token_t wrong;
    size_t end = read_declarator(sources, file->text, scanned, function, &start, &wrong);

    if (end == 0) {
        refuse(file, &wrong, function);
        return false;
    }

    char* text = csg_util_format_text("%s%.*s%s(%s)", conversion->text != NULL ? conversion->text : "", (int)(start - conversion->copied), file->text + conversion->copied,
                                      function->is_action ? "CS_ACTION" : "CS_EVALUATION", function->name);
    char* names = conversion->names != NULL ? csg_util_format_text("%s, %s", conversion->names, function->name) : csg_util_format_text("%s", function->name);

    free(conversion->text);
    free(conversion->names);
    conversion->text = text;
    conversion->names = names;
    conversion->copied = end;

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
static const cs_function_name_t* find_old_function(const cs_sources_t* sources, size_t file, const cs_scanned_function_t* scanned) {
    const cs_machine_file_t* machine = sources->machine;

    for (size_t i = 0; i < machine->function_count; i++) {
        const cs_function_name_t* function = &machine->functions[i];
        bool is_named = strcmp(scanned->name, function->name) == 0 || csg_sources_has_old_label(sources, scanned, function);

        if (!is_named || scanned->macro != MACRO_NONE || csg_sources_has_symbol(sources, file, scanned, function)) {
            continue;
        }

        cs_function_state_t state = csg_sources_get_state(sources, function);
        bool is_other = scanned->is_static && csg_sources_get_reason(sources, &state) == NULL;

        if (!is_other && !csg_sources_is_for_other_system(sources, function)) {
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
static bool convert_file(const cs_sources_t* sources, size_t file, conversion_t* conversion) {
    const cs_scan_t* scan = &sources->scans[file];
    const cs_text_file_t* text = &sources->files[file];
    bool is_right = true;

    for (size_t i = 0; i < scan->function_count; i++) {
        const cs_function_name_t* function = find_old_function(sources, file, &scan->functions[i]);
        is_right = (function == NULL || convert_one(sources, text, conversion, &scan->functions[i], function)) && is_right;
    }

    if (conversion->text != NULL) {
        char* complete = csg_util_format_text("%s%s", conversion->text, text->text + conversion->copied);
        free(conversion->text);
        conversion->text = complete;
    }

    return is_right;
}

/**
 * Work out what the files will be: converted, and with the #include they need.
 * @param sources The sources.
 * @param conversions The converted texts.
 * @param result Receives the files as they will be. To free, whatever is returned.
 * @return Whether they are right; if not, a message was printed.
 */
static bool plan_result(const cs_sources_t* sources, const conversion_t* conversions, cs_sources_t* result) {
    bool is_right = true;

    csg_sources_open(result, sources->machine, sources->system);

    for (size_t file = 0; file < result->file_count; file++) {
        const char* text = conversions[file].text != NULL ? conversions[file].text : sources->files[file].text;
        result->uses[file].is_using = conversions[file].text != NULL;
        result->files[file].text = csg_util_copy_text(text, strlen(text));
        result->files[file].size = strlen(text);
        is_right = csg_sources_scan_source(result, file) && is_right;
    }

    csg_sources_find_missing_includes(result);

    for (size_t file = 0; file < result->file_count && is_right; file++) {
        cs_additions_t additions = {{NULL}, result->uses[file].is_include_added ? csg_util_format_text("#include <corstate/corstate.h>\n") : NULL};
        is_right = csg_completion_complete_file(&result->files[file], &result->scans[file], &additions);
        csg_completion_free_additions(&additions);
    }

    return is_right && csg_sources_refresh(result);
}

/**
 * Write the converted files, or print the changes.
 * @param sources The sources, which receive the new texts.
 * @param conversions The converted texts.
 * @param result The files as they will be.
 * @param is_dry_run Whether to print the changes only.
 * @return Whether it was done; if not, a message was printed.
 */
static bool finish(cs_sources_t* sources, const conversion_t* conversions, const cs_sources_t* result, bool is_dry_run) {
    bool is_changed = false;

    for (size_t file = 0; file < sources->file_count; file++) {
        if (conversions[file].text != NULL) {
            is_changed = true;
            sources->files[file].new_text = csg_util_copy_text(result->files[file].text, result->files[file].size);
            sources->files[file].new_size = result->files[file].size;
        }
    }

    if (!is_dry_run && !csg_text_file_write_files(sources->files, sources->file_count)) {
        return false;
    }

    for (size_t file = 0; file < sources->file_count; file++) {
        if (conversions[file].text != NULL && is_dry_run) {
            csg_diff_print(sources->files[file].path, sources->files[file].text, sources->files[file].new_text);
        } else if (conversions[file].text != NULL) {
            printf("converted %s: %s\n", sources->files[file].path, conversions[file].names);
        }
    }

    if (!is_changed && !is_dry_run) {
        puts("nothing to convert");
    }

    return true;
}

cs_exit_code_t csg_conversion_convert_functions(const cs_machine_file_t* machine, cs_system_t system, bool is_dry_run) {
    cs_sources_t sources;
    cs_sources_t result;
    conversion_t* conversions = NULL;
    cs_exit_code_t code = EXIT_BAD_SOURCE;

    memset(&result, 0, sizeof(result));
    bool is_readable = csg_sources_read(&sources, machine, system);
    bool is_right = is_readable;

    for (size_t file = 0; file < sources.file_count; file++) {
        conversions = (conversion_t*)csg_util_grow_array(conversions, file, sizeof(conversion_t));
        memset(&conversions[file], 0, sizeof(conversion_t));
    }

    for (size_t file = 0; file < sources.file_count && is_readable; file++) {
        is_right = convert_file(&sources, file, &conversions[file]) && is_right;
    }

    if (is_right && plan_result(&sources, conversions, &result) && finish(&sources, conversions, &result, is_dry_run)) {
        code = csg_sources_report_remaining(&result);
    }

    for (size_t file = 0; file < sources.file_count; file++) {
        free(conversions[file].text);
        free(conversions[file].names);
    }

    free(conversions);
    csg_sources_free(&sources);
    csg_sources_free(&result);

    return code;
}
