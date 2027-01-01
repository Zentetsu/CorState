/*
 * File: sources.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Sat Jan 02 2027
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
 * the Free Software Foundation, version 3.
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

#include "sources.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "completion.h"
#include "corstate/corstate.h"
#include "label.h"
#include "paths.h"

#define OLD_FORM "old form"
#define OTHER_SYSTEM "label of another system"
#define OTHER_NAME "label of another name"

/**
 * Get the name of the guard of a header: STATEMACHINE_HPP for StateMachine.hpp.
 * @param path The path to the header.
 * @return The name, to free.
 */
static char* get_guard(const char* path) {
    const char* name = csg_util_get_file_name(path);
    char* guard = csg_util_format_text("%s%s", isdigit((unsigned char)*name) ? "SM_" : "", name);

    for (char* character = guard; *character != '\0'; character++) {
        *character = isalnum((unsigned char)*character) ? (char)toupper((unsigned char)*character) : '_';
    }

    return guard;
}

/**
 * Give a file that does not exist, or that is empty, the text to complete: the guard of a header, or nothing for a source.
 * @param file The file.
 * @param is_header Whether it is the header.
 */
static void start_file(cs_text_file_t* file, bool is_header) {
    if (file->size > 0 || !is_header) {
        return;
    }

    char* guard = get_guard(file->path);

    free(file->text);
    file->text = csg_util_format_text("#ifndef %s\n#define %s\n\n#endif\n", guard, guard);
    file->size = strlen(file->text);
    free(guard);
}

/**
 * Check whether a file is a header.
 * @param sources The sources.
 * @param file The place of the file.
 * @return Whether it is.
 */
static bool is_header_file(const cs_sources_t* sources, size_t file) { return csg_paths_has_code_extension(sources->files[file].path, true); }

/**
 * Check whether a file is compiled as C++. A header .h is compiled as the source of the machine.
 * @param sources The sources.
 * @param file The place of the file.
 * @return Whether it is.
 */
static bool is_compiled_as_cpp(const cs_sources_t* sources, size_t file) {
    bool is_listed_cpp = file >= FILE_COUNT && csg_paths_is_cpp_path(sources->files[file].path);

    return is_listed_cpp || (sources->machine->is_source_cpp && (file < FILE_COUNT || is_header_file(sources, file)));
}

bool csg_sources_scan_source(cs_sources_t* sources, size_t file) {
    const char* path = sources->files[file].path;
    cs_scan_t* scan = &sources->scans[file];

    *scan = csg_scanner_scan_text(sources->files[file].text);

    if (scan->problem != NULL) {
        csg_util_print_message("%s:%zu: %s, so it cannot be read safely", path, scan->problem_line, scan->problem);
    }

    if (file == SOURCE) {
        sources->is_including = csg_sources_has_include(scan, csg_util_get_file_name(sources->files[HEADER].path));
    }

    return scan->problem == NULL;
}

void csg_sources_open(cs_sources_t* sources, const cs_machine_file_t* machine, cs_system_t system) {
    memset(sources, 0, sizeof(*sources));
    sources->system = system;
    sources->machine = machine;

    for (size_t file = 0; file < FILE_COUNT + machine->listed_count; file++) {
        sources->files = (cs_text_file_t*)csg_util_grow_array(sources->files, file, sizeof(cs_text_file_t));
        sources->scans = (cs_scan_t*)csg_util_grow_array(sources->scans, file, sizeof(cs_scan_t));
        sources->uses = (cs_library_use_t*)csg_util_grow_array(sources->uses, file, sizeof(cs_library_use_t));
        memset(&sources->files[file], 0, sizeof(cs_text_file_t));
        memset(&sources->scans[file], 0, sizeof(cs_scan_t));
        memset(&sources->uses[file], 0, sizeof(cs_library_use_t));
        sources->files[file].path = file >= FILE_COUNT ? machine->listed_paths[file - FILE_COUNT] : machine->header_path;
        sources->file_count++;
    }

    sources->files[SOURCE].path = machine->source_path;
}

/**
 * Forget the labels of which nothing is known, once all the files are read, as a macro can be defined in any of them. In a namespace, a function without a
 * label is not noted.
 * @param sources The sources.
 */
static void settle_labels(cs_sources_t* sources) {
    for (size_t file = 0; file < sources->file_count; file++) {
        cs_scan_t* scan = &sources->scans[file];
        size_t count = 0;

        for (size_t i = 0; i < scan->function_count; i++) {
            cs_scanned_function_t function = scan->functions[i];
            bool is_unknown = function.label != NULL && csg_label_is_unknown(sources->scans, sources->file_count, function.label);

            if (is_unknown) {
                free(function.label);
                function.label = NULL;
            }
            if (is_unknown && function.is_in_namespace && !function.is_extern_c && function.macro == MACRO_NONE) {
                free(function.name);
            } else {
                scan->functions[count] = function;
                count++;
            }
        }

        scan->function_count = count;
    }
}

bool csg_sources_read(cs_sources_t* sources, const cs_machine_file_t* machine, cs_system_t system) {
    bool is_right = true;

    csg_sources_open(sources, machine, system);

    for (size_t file = 0; file < sources->file_count; file++) {
        if (!csg_text_file_read(&sources->files[file])) {
            return false;
        }

        if (file < FILE_COUNT) {
            start_file(&sources->files[file], file == HEADER);
        } else if (!sources->files[file].exists) {
            csg_util_print_message("%s does not exist, and SM.sources lists it", sources->files[file].path);
            return false;
        }

        is_right = csg_sources_scan_source(sources, file) && is_right;
    }

    settle_labels(sources);

    return is_right;
}

bool csg_sources_refresh(cs_sources_t* sources) {
    bool is_right = true;

    for (size_t file = 0; file < sources->file_count; file++) {
        cs_text_file_t* text = &sources->files[file];

        if (text->new_text != NULL) {
            free(text->text);
            text->text = text->new_text;
            text->size = text->new_size;
            text->new_text = NULL;
            csg_scanner_free_scan(&sources->scans[file]);
            is_right = csg_sources_scan_source(sources, file) && is_right;
        }
    }

    settle_labels(sources);

    return is_right;
}

void csg_sources_free(cs_sources_t* sources) {
    for (size_t file = 0; file < sources->file_count; file++) {
        csg_text_file_free(&sources->files[file]);
        csg_scanner_free_scan(&sources->scans[file]);
    }

    free(sources->files);
    free(sources->scans);
    free(sources->uses);
    memset(sources, 0, sizeof(*sources));
}

bool csg_sources_has_include(const cs_scan_t* scan, const char* name) {
    size_t length = strlen(name);

    for (size_t i = 0; i < scan->directive_count; i++) {
        const char* argument = scan->directives[i].argument;
        const char* found = strcmp(scan->directives[i].keyword, "include") == 0 ? strstr(argument, name) : NULL;

        if (found != NULL && found > argument && strchr("/<\"", found[-1]) != NULL && found[length] != '\0' && strchr(">\"", found[length]) != NULL) {
            return true;
        }
    }

    return false;
}

bool csg_sources_has_name(const cs_sources_t* sources, const char* name) {
    for (size_t file = 0; file < sources->file_count; file++) {
        const cs_scan_t* scan = &sources->scans[file];

        for (size_t i = 0; i < scan->name_count; i++) {
            if (strcmp(scan->names[i], name) == 0) {
                return true;
            }
        }
        for (size_t i = 0; i < scan->directive_count; i++) {
            if (csg_label_is_defining(&scan->directives[i], name)) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Check whether a file includes another one of those that were read.
 * @param sources The sources.
 * @param file The place of the file.
 * @param other The place of the other one.
 * @return Whether it does.
 */
static bool is_including(const cs_sources_t* sources, size_t file, size_t other) {
    if (file == SOURCE && other == HEADER) {
        return sources->is_including;
    }

    return csg_sources_has_include(&sources->scans[file], csg_util_get_file_name(sources->files[other].path));
}

/**
 * Find the files that have the header of the library because they include one that has it.
 * @param sources The sources, where has_library is completed.
 */
static void spread_library(cs_sources_t* sources) {
    bool is_changed = true;

    while (is_changed) {
        is_changed = false;

        for (size_t file = 0; file < sources->file_count; file++) {
            for (size_t other = 0; other < sources->file_count && !sources->uses[file].has_library; other++) {
                sources->uses[file].has_library = other != file && sources->uses[other].has_library && is_including(sources, file, other);
                is_changed = is_changed || sources->uses[file].has_library;
            }
        }
    }
}

void csg_sources_find_missing_includes(cs_sources_t* sources) {
    for (size_t file = 0; file < sources->file_count; file++) {
        sources->uses[file].has_library = csg_sources_has_include(&sources->scans[file], "corstate.h");
        sources->uses[file].is_include_added = false;
    }

    for (int is_source = 0; is_source <= 1; is_source++) {
        for (size_t file = 0; file < sources->file_count; file++) {
            cs_library_use_t* use = &sources->uses[file];
            spread_library(sources);

            if (use->is_using && !use->has_library && is_header_file(sources, file) == (is_source == 0)) {
                use->is_include_added = true;
                use->has_library = true;
            }
        }
    }
}

/**
 * Check whether a word is the symbol that the library looks for, as the program writes it: without the underscore of macOS.
 * @param word The word.
 * @param function The function that the machine names.
 * @return Whether it is.
 */
static bool is_symbol(const char* word, const cs_function_name_t* function) {
    const char* prefix = function->is_action ? CS_ACTION_PREFIX : CS_EVALUATION_PREFIX;

    return strncmp(word, prefix, strlen(prefix)) == 0 && strcmp(word + strlen(prefix), function->name) == 0;
}

/**
 * Check whether the label of a declaration can be a symbol made from the name of a function.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param underscore What the system adds to the symbols of C.
 * @param prefix What comes before the name.
 * @param name The name.
 * @return Whether it can.
 */
static bool has_label(const cs_sources_t* sources, const cs_scanned_function_t* scanned, const char* underscore, const char* prefix, const char* name) {
    if (scanned->label == NULL) {
        return false;
    }

    char* symbol = csg_util_format_text("%s%s%s", underscore, prefix, name);
    bool is_label = csg_label_can_be_symbol(sources->scans, sources->file_count, scanned->label, symbol);

    free(symbol);

    return is_label;
}

/**
 * Check whether the label of a declaration gives a function its symbol on a system. A label is taken as it is, so on macOS it holds the
 * underscore.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @param system The system.
 * @return Whether it does.
 */
static bool is_label_of(const cs_sources_t* sources, const cs_scanned_function_t* scanned, const cs_function_name_t* function, cs_system_t system) {
    return has_label(sources, scanned, system == SYSTEM_MACOS ? "_" : "", function->is_action ? CS_ACTION_PREFIX : CS_EVALUATION_PREFIX, function->name);
}

/**
 * Get the system that the code is not for.
 * @param sources The sources.
 * @return The other system.
 */
static cs_system_t get_other_system(const cs_sources_t* sources) { return sources->system == SYSTEM_MACOS ? SYSTEM_LINUX : SYSTEM_MACOS; }

/**
 * Find what is wrong with the label of a declaration, when it cannot give a function its symbol on this system.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return FORM_OTHER_SYSTEM when it gives the symbol on the other system, FORM_OTHER_NAME when it gives another symbol to a function that is called as
 * the right one, or FORM_NONE.
 */
static cs_function_form_t find_wrong_label(const cs_sources_t* sources, const cs_scanned_function_t* scanned, const cs_function_name_t* function) {
    if (scanned->label == NULL || is_label_of(sources, scanned, function, sources->system)) {
        return FORM_NONE;
    }

    if (is_label_of(sources, scanned, function, get_other_system(sources))) {
        return FORM_OTHER_SYSTEM;
    }

    return is_symbol(scanned->name, function) ? FORM_OTHER_NAME : FORM_NONE;
}

bool csg_sources_has_old_label(const cs_sources_t* sources, const cs_scanned_function_t* scanned, const cs_function_name_t* function) {
    if (has_label(sources, scanned, "", "", function->name)) {
        return true;
    }

    return sources->system == SYSTEM_MACOS && has_label(sources, scanned, "_", "", function->name) && !has_label(sources, scanned, "", "", scanned->name);
}

/**
 * Check whether a file has what another one contains: it is this file, or it includes it, directly or by others that were read.
 * @param sources The sources.
 * @param file The place of the file.
 * @param other The place of the other one.
 * @return Whether it has.
 */
static bool is_reaching(const cs_sources_t* sources, size_t file, size_t other) {
    bool* reached = (bool*)csg_util_grow_array(NULL, 0, sources->file_count * sizeof(bool));
    bool is_changed = true;

    for (size_t i = 0; i < sources->file_count; i++) {
        reached[i] = i == file;
    }

    while (is_changed && !reached[other]) {
        is_changed = false;

        for (size_t i = 0; i < sources->file_count; i++) {
            for (size_t next = 0; next < sources->file_count && reached[i]; next++) {
                if (!reached[next] && is_including(sources, i, next)) {
                    reached[next] = true;
                    is_changed = true;
                }
            }
        }
    }

    bool is_reached = reached[other];
    free(reached);

    return is_reached;
}

/**
 * Check whether a declaration is about the same function as those of a file: it is in this file, or one of the two files includes the other.
 * @param sources The sources.
 * @param file The place of the file.
 * @param other The place of the file of the declaration.
 * @return Whether it is.
 */
static bool is_seen(const cs_sources_t* sources, size_t file, size_t other) { return is_reaching(sources, file, other) || is_reaching(sources, other, file); }

/**
 * Check whether a function has another symbol than the right one, by the label or the macro of some of its declarations.
 * @param sources The sources.
 * @param file The place of the file that has the function.
 * @param name The name that the program uses for it.
 * @param function The function that the machine names.
 * @return Whether it has some under this name, and none of them is right.
 */
static bool is_renamed(const cs_sources_t* sources, size_t file, const char* name, const cs_function_name_t* function) {
    bool is_labelled = false;

    for (size_t other = 0; other < sources->file_count; other++) {
        for (size_t i = 0; i < sources->scans[other].function_count; i++) {
            const cs_scanned_function_t* scanned = &sources->scans[other].functions[i];
            bool is_named = strcmp(scanned->name, name) == 0 && (scanned->label != NULL || scanned->macro != MACRO_NONE);

            if (is_named && is_seen(sources, file, other)) {
                if (csg_sources_has_symbol(sources, other, scanned, function)) {
                    return false;
                }
                is_labelled = true;
            }
        }
    }

    return is_labelled;
}

/**
 * Check whether a declaration without a label has the symbol as its own name, in C, and no other declaration takes it away.
 * @param sources The sources.
 * @param file The place of the file.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it has.
 */
static bool is_named_as_symbol(const cs_sources_t* sources, size_t file, const cs_scanned_function_t* scanned, const cs_function_name_t* function) {
    return scanned->label == NULL && is_symbol(scanned->name, function) && !is_renamed(sources, file, scanned->name, function);
}

bool csg_sources_has_symbol(const cs_sources_t* sources, size_t file, const cs_scanned_function_t* scanned, const cs_function_name_t* function) {
    if (scanned->macro != MACRO_NONE) {
        return (scanned->macro == MACRO_ACTION) == function->is_action && strcmp(scanned->name, function->name) == 0;
    }

    if (scanned->label != NULL) {
        return is_label_of(sources, scanned, function, sources->system);
    }

    return is_named_as_symbol(sources, file, scanned, function) && (scanned->is_extern_c || !is_compiled_as_cpp(sources, file));
}

/**
 * Find how the files write a function.
 * @param sources The sources.
 * @param function The function.
 * @param name Receives the name that the program uses, unchanged for FORM_NONE.
 * @param place Receives the place of a file that has this form, unchanged for FORM_NONE.
 * @return The form. The right one wins, since the others then have another reason to be there. Then come the macro of the other kind, the label of
 * the other system, and the label of another name. A label wins over the plain name, which is how the definition of the same function can be written.
 */
static cs_function_form_t find_form(const cs_sources_t* sources, const cs_function_name_t* function, const char** name, size_t* place) {
    cs_function_form_t form = FORM_NONE;

    for (size_t file = 0; file < sources->file_count; file++) {
        for (size_t i = 0; i < sources->scans[file].function_count; i++) {
            const cs_scanned_function_t* scanned = &sources->scans[file].functions[i];
            cs_function_form_t wrong = find_wrong_label(sources, scanned, function);
            bool is_named = strcmp(scanned->name, function->name) == 0;

            if (csg_sources_has_symbol(sources, file, scanned, function) || is_named_as_symbol(sources, file, scanned, function)) {
                *name = scanned->name;
                *place = file;
                return FORM_RIGHT;
            }

            if (is_named && scanned->macro != MACRO_NONE && form != FORM_OTHER_KIND) {
                form = FORM_OTHER_KIND;
                *place = file;
            } else if (wrong != FORM_NONE && (form == FORM_NONE || form == FORM_OLD || (form == FORM_OTHER_NAME && wrong == FORM_OTHER_SYSTEM))) {
                form = wrong;
                *place = file;
            } else if (form == FORM_NONE && (is_named || csg_sources_has_old_label(sources, scanned, function))) {
                form = FORM_OLD;
                *place = file;
            }
        }
    }

    return form;
}

/**
 * Find what a file has about a function.
 * @param sources The sources.
 * @param file The place of the file.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @return What it has.
 */
static cs_presence_t find_presence(const cs_sources_t* sources, size_t file, const cs_function_name_t* function, const char* name) {
    const cs_scan_t* scan = &sources->scans[file];
    size_t depth = csg_completion_find_region(scan, sources->files[file].size).depth;
    cs_presence_t presence;

    memset(&presence, 0, sizeof(presence));

    for (size_t i = 0; i < scan->function_count; i++) {
        const cs_scanned_function_t* scanned = &scan->functions[i];

        if (strcmp(scanned->name, name) == 0) {
            cs_function_form_t wrong = find_wrong_label(sources, scanned, function);
            presence.is_present = true;
            presence.is_defined = presence.is_defined || scanned->is_defined;
            presence.has_symbol = presence.has_symbol || csg_sources_has_symbol(sources, file, scanned, function);
            presence.has_other_label = presence.has_other_label || wrong == FORM_OTHER_SYSTEM;
            presence.has_other_name = presence.has_other_name || wrong == FORM_OTHER_NAME;
            presence.is_static = presence.is_static || scanned->is_static;
            presence.is_inline = presence.is_inline || scanned->is_inline;
            presence.is_external = presence.is_external || !scanned->is_inline || scanned->is_extern || scanned->macro != MACRO_NONE;
            presence.is_extern_c = presence.is_extern_c || scanned->is_extern_c;
            presence.is_in_namespace = presence.is_in_namespace || scanned->is_in_namespace;
            presence.is_unsure = presence.is_unsure || scanned->is_unsure || scanned->depth != depth;
            presence.has_attribute = presence.has_attribute || scanned->has_attribute;
        }
    }

    return presence;
}

/**
 * Find what all the headers have about a function.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @param place Receives the place of the first header that has it, unchanged when there is none.
 * @return What they have.
 */
static cs_presence_t find_header_presence(const cs_sources_t* sources, const cs_function_name_t* function, const char* name, size_t* place) {
    cs_presence_t all = find_presence(sources, HEADER, function, name);
    *place = all.is_present ? HEADER : *place;

    for (size_t file = FILE_COUNT; file < sources->file_count; file++) {
        cs_presence_t one = find_presence(sources, file, function, name);

        if (one.is_present && is_header_file(sources, file)) {
            *place = all.is_present ? *place : file;
            all.is_present = true;
            all.is_defined = all.is_defined || one.is_defined;
            all.has_symbol = all.has_symbol || one.has_symbol;
            all.has_other_label = all.has_other_label || one.has_other_label;
            all.has_other_name = all.has_other_name || one.has_other_name;
            all.is_static = all.is_static || one.is_static;
            all.is_inline = all.is_inline || one.is_inline;
            all.is_external = all.is_external || one.is_external;
            all.is_extern_c = all.is_extern_c || one.is_extern_c;
            all.is_in_namespace = all.is_in_namespace || one.is_in_namespace;
            all.is_unsure = all.is_unsure || one.is_unsure;
            all.has_attribute = all.has_attribute || one.has_attribute;
        }
    }

    return all;
}

/**
 * Choose the source that decides for a function: one where it is right, or else one that defines it, or else one that declares it,
 * or else the source of the machine.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @param state What is known of the function, completed.
 */
static void choose_unit(const cs_sources_t* sources, const cs_function_name_t* function, const char* name, cs_function_state_t* state) {
    cs_function_state_t best = *state;
    int best_score = -1;

    for (size_t file = SOURCE; file < sources->file_count; file++) {
        if (is_header_file(sources, file)) {
            continue;
        }

        state->unit = file;
        state->source = find_presence(sources, file, function, name);
        int score = (state->source.is_present ? 1 : 0) + (state->source.is_defined ? 1 : 0);
        score += score == 2 && csg_sources_get_reason(sources, state) == NULL ? 1 : 0;

        if (score > best_score) {
            best = *state;
            best_score = score;
        }
    }

    *state = best;
}

/**
 * Find what the files have about a function under one of the names that the program uses, and what they miss.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @param form How the files write it.
 * @param form_place The place of a file that has this form.
 * @return What is known.
 */
static cs_function_state_t get_named_state(const cs_sources_t* sources, const cs_function_name_t* function, const char* name, cs_function_form_t form, size_t form_place) {
    cs_function_state_t state;

    memset(&state, 0, sizeof(state));
    state.form = form;
    state.is_plain = strcmp(name, function->name) == 0;
    state.place = SOURCE;
    state.header = find_header_presence(sources, function, name, &state.place);
    choose_unit(sources, function, name, &state);

    const cs_presence_t* header = &state.header;
    const cs_presence_t* source = &state.source;
    bool is_local = header->is_static || source->is_static || header->is_inline || source->is_inline;
    bool is_special = is_local || header->is_in_namespace || source->is_in_namespace || !state.is_plain;
    bool is_known = state.form == FORM_OLD || state.form == FORM_OTHER_SYSTEM || state.form == FORM_OTHER_NAME || state.form == FORM_OTHER_KIND;

    state.place = source->is_present ? state.unit : state.place;
    state.place = is_known ? form_place : state.place;
    state.is_declaration_missing = !is_known && !header->is_present && !is_special && !source->is_extern_c && state.unit == SOURCE;
    state.is_definition_missing = !is_known && !source->is_present && !header->is_defined && !is_special;

    return state;
}

/**
 * Check whether a file defines a function in a namespace, without a label there: another declaration gives it.
 * @param sources The sources.
 * @param name The name that the program uses for it.
 * @return Whether one does.
 */
static bool is_defined_in_namespace(const cs_sources_t* sources, const char* name) {
    for (size_t file = 0; file < sources->file_count; file++) {
        for (size_t i = 0; i < sources->scans[file].hidden_count; i++) {
            if (strcmp(sources->scans[file].hidden_names[i], name) == 0) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Look for a function under the other names that the program uses, when the first one is not enough.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The first name.
 * @param first What is known of it.
 * @return What is known of a name that gives the symbol and is defined. Or else, when the function is missing, of one that is defined with the label of
 * the other system, or else with the label of another name. Or else what was known.
 */
static cs_function_state_t search_other_names(const cs_sources_t* sources, const cs_function_name_t* function, const char* name, const cs_function_state_t* first) {
    cs_function_state_t state = *first;

    for (size_t file = 0; file < sources->file_count; file++) {
        for (size_t i = 0; i < sources->scans[file].function_count; i++) {
            const cs_scanned_function_t* scanned = &sources->scans[file].functions[i];
            cs_function_form_t wrong = find_wrong_label(sources, scanned, function);
            bool is_other = wrong != FORM_NONE;

            if (strcmp(scanned->name, name) == 0 || is_renamed(sources, file, scanned->name, function) != is_other || (!is_other && !csg_sources_has_symbol(sources, file, scanned, function))) {
                continue;
            }

            cs_function_state_t other = get_named_state(sources, function, scanned->name, is_other ? wrong : FORM_RIGHT, file);
            bool is_hidden = scanned->label != NULL && scanned->is_in_namespace && is_defined_in_namespace(sources, scanned->name);
            bool is_defined = other.header.is_defined || other.source.is_defined || is_hidden;

            if (is_defined && !is_other && csg_sources_get_reason(sources, &other) == NULL && !is_renamed(sources, other.unit, scanned->name, function)) {
                other.is_declaration_missing = false;
                return other;
            }

            bool is_better = state.is_definition_missing || (state.form == FORM_OTHER_NAME && wrong == FORM_OTHER_SYSTEM);
            state = is_defined && is_other && is_better ? other : state;
        }
    }

    return state;
}

cs_function_state_t csg_sources_get_state(const cs_sources_t* sources, const cs_function_name_t* function) {
    const char* name = function->name;
    size_t form_place = SOURCE;
    cs_function_form_t form = find_form(sources, function, &name, &form_place);
    cs_function_state_t state = get_named_state(sources, function, name, form, form_place);

    return state.form == FORM_RIGHT && csg_sources_get_reason(sources, &state) != NULL ? search_other_names(sources, function, name, &state) : state;
}

/**
 * Check whether a source may include the headers: directly, or by any other header, which is not read.
 * @param sources The sources.
 * @param file The place of the source.
 * @return Whether it contains one #include at least.
 */
static bool may_include_header(const cs_sources_t* sources, size_t file) {
    const cs_scan_t* scan = &sources->scans[file];

    for (size_t i = 0; i < scan->directive_count; i++) {
        if (strncmp(scan->directives[i].keyword, "include", 7) == 0) {
            return true;
        }
    }

    return false;
}

/**
 * Check whether a source includes one of the headers that were read.
 * @param sources The sources.
 * @param file The place of the source.
 * @return Whether it does.
 */
static bool has_header(const cs_sources_t* sources, size_t file) {
    for (size_t other = 0; other < sources->file_count; other++) {
        if (is_header_file(sources, other) && is_including(sources, file, other)) {
            return true;
        }
    }

    return false;
}

const char* csg_sources_get_reason(const cs_sources_t* sources, const cs_function_state_t* state) {
    const cs_presence_t* header = &state->header;
    const cs_presence_t* source = &state->source;
    bool is_sure = !header->is_unsure && !source->is_unsure;
    bool is_inline = (header->is_inline || source->is_inline) && !header->has_attribute && !source->has_attribute;
    bool is_external = !is_compiled_as_cpp(sources, state->unit) && (header->is_external || source->is_external);
    bool is_included = source->has_other_label || source->has_other_name ? has_header(sources, state->unit) : may_include_header(sources, state->unit);
    bool is_found = source->is_defined ? source->has_symbol || (header->has_symbol && is_included) : header->has_symbol;

    if (state->form == FORM_OLD) {
        return OLD_FORM;
    }
    if (state->form == FORM_OTHER_SYSTEM) {
        return OTHER_SYSTEM;
    }
    if (state->form == FORM_OTHER_NAME) {
        return OTHER_NAME;
    }
    if (state->form == FORM_OTHER_KIND) {
        return "wrong macro";
    }
    if (state->is_definition_missing) {
        return "missing";
    }
    if (!header->is_defined && !source->is_defined) {
        return header->is_in_namespace || source->is_in_namespace ? NULL : "declared but not defined";
    }
    if (is_sure && (header->is_static || source->is_static)) {
        return "static";
    }
    if (is_sure && is_inline && !is_external) {
        return "inline";
    }
    if (!is_sure || is_found) {
        return NULL;
    }

    if (header->has_other_label || source->has_other_label) {
        return OTHER_SYSTEM;
    }
    if (header->has_other_name || source->has_other_name) {
        return OTHER_NAME;
    }

    return state->is_plain ? OLD_FORM : "needs extern \"C\" or an asm label";
}

bool csg_sources_has_wrong_label(const cs_sources_t* sources, const cs_function_name_t* function) {
    for (size_t file = 0; file < sources->file_count; file++) {
        for (size_t i = 0; i < sources->scans[file].function_count; i++) {
            if (find_wrong_label(sources, &sources->scans[file].functions[i], function) != FORM_NONE) {
                return true;
            }
        }
    }

    return false;
}

const char* csg_sources_get_listed_place(const cs_sources_t* sources, const cs_function_state_t* state) {
    bool is_listed = state->place >= FILE_COUNT && !state->is_definition_missing;

    return is_listed ? sources->files[state->place].path : NULL;
}

cs_exit_code_t csg_sources_report_remaining(const cs_sources_t* sources) {
    const cs_machine_file_t* machine = sources->machine;
    cs_exit_code_t code = EXIT_DONE;

    for (size_t i = 0; i < machine->function_count; i++) {
        cs_function_state_t state = csg_sources_get_state(sources, &machine->functions[i]);
        const char* reason = csg_sources_get_reason(sources, &state);

        if (reason != NULL) {
            const char* listed = csg_sources_get_listed_place(sources, &state);
            csg_util_print_message("%s is left to you, and the machine will not load: %s%s%s%s", machine->functions[i].name, reason, listed != NULL ? " in " : "", listed != NULL ? listed : "",
                                   strcmp(reason, OLD_FORM) == 0 ? ", see --convert" : "");
            code = EXIT_NOT_FOUND;
        }
    }

    return code;
}
