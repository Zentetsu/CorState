/*
 * File: label.c
 * Created Date: Friday, December 25th 2026, 1:04:27 pm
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

#include "label.h"

#include <stdlib.h>
#include <string.h>

#include "util.h"

/* What a piece of a label is, as its text gives it. */
typedef enum { PART_IS_TEXT, PART_IS_NAME, PART_IS_OPEN, PART_IS_CLOSE } part_type_t;

/* A piece of a label, inside its text. */
typedef struct {
    part_type_t type;
    const char* start;
    size_t length;
} part_t;

/* A name that a label uses, directly or by another one. */
typedef struct {
    const char* name; /* inside a label or a value, not ended by a NUL character */
    size_t length;
    char** values; /* the parts of each definition that only has strings and names */
    size_t value_count;
    bool is_text;   /* one definition at least is a text */
    bool is_unsure; /* one is not, or there is none */
    bool** reached; /* for each position in the symbol, those where this name can end when it starts there, or NULL when nothing starts there */
} macro_t;

/* A name that starts at a position in the symbol. */
typedef struct {
    size_t macro;
    size_t start;
} row_t;

/* The names that a label uses, each once. */
typedef struct {
    macro_t* macros;
    size_t count;
    row_t* rows; /* the positions where the names start */
    size_t row_count;
    size_t solved_count; /* the first rows, which are complete */
} macros_t;

bool csg_label_is_defining(const cs_directive_t* directive, const char* name) {
    size_t length = strlen(name);

    return strcmp(directive->keyword, "define") == 0 && strcspn(directive->argument, " \t(/") == length && strncmp(directive->argument, name, length) == 0;
}

/**
 * Take the first part of a label.
 * @param parts The label, moved after this part.
 * @param part Receives the part.
 * @return Whether there was one.
 */
static bool take_part(const char** parts, part_t* part) {
    const char signs[] = {CS_SCANNER_PART_NAME, CS_SCANNER_PART_OPEN, CS_SCANNER_PART_CLOSE, '\0'};
    char first = **parts;

    if (first == '\0') {
        return false;
    }

    part->type = first == CS_SCANNER_PART_NAME ? PART_IS_NAME : (first == CS_SCANNER_PART_OPEN ? PART_IS_OPEN : (first == CS_SCANNER_PART_CLOSE ? PART_IS_CLOSE : PART_IS_TEXT));
    part->start = *parts + (part->type == PART_IS_TEXT ? 0 : 1);
    part->length = part->type == PART_IS_OPEN || part->type == PART_IS_CLOSE ? 0 : strcspn(part->start, signs);
    *parts = part->start + part->length;
    *parts += part->type == PART_IS_NAME && **parts == CS_SCANNER_PART_NAME ? 1 : 0;

    return true;
}

/**
 * Find a name among those that a label uses.
 * @param macros The names.
 * @param part The name.
 * @return Its place, or their number when it is not among them.
 */
static size_t find_macro(const macros_t* macros, const part_t* part) {
    size_t place = 0;

    while (place < macros->count && (macros->macros[place].length != part->length || strncmp(macros->macros[place].name, part->start, part->length) != 0)) {
        place++;
    }

    return place;
}

/**
 * Add the names of a label or of a value, except those already there.
 * @param macros The names, completed.
 * @param parts The label or the value, which must live as long as they do.
 */
static void add_names(macros_t* macros, const char* parts) {
    part_t part;

    while (take_part(&parts, &part)) {
        if (part.type == PART_IS_NAME && find_macro(macros, &part) == macros->count) {
            macro_t macro = {part.start, part.length, NULL, 0, false, false, NULL};
            macros->macros = (macro_t*)csg_util_grow_array(macros->macros, macros->count, sizeof(macro_t));
            macros->macros[macros->count] = macro;
            macros->count++;
        }
    }
}

/**
 * Read the definitions of a name.
 * @param scans The files.
 * @param count Their number.
 * @param macro The name, completed.
 */
static void read_values(const cs_scan_t* scans, size_t count, macro_t* macro) {
    char* name = csg_util_copy_text(macro->name, macro->length);

    for (size_t file = 0; file < count; file++) {
        for (size_t i = 0; i < scans[file].directive_count; i++) {
            const cs_directive_t* directive = &scans[file].directives[i];

            if (directive->is_skipped || !csg_label_is_defining(directive, name)) {
                continue;
            }

            const char* text = directive->argument + macro->length;
            char* value = *text != '(' ? csg_scanner_join_parts(text) : NULL;

            if (value != NULL) {
                macro->values = (char**)csg_util_grow_array(macro->values, macro->value_count, sizeof(char*));
                macro->values[macro->value_count] = value;
                macro->value_count++;
            }

            macro->is_unsure = macro->is_unsure || value == NULL;
        }
    }

    free(name);
}

/**
 * Check whether a value is a text: all its names are known as texts.
 * @param macros The names.
 * @param value The value.
 * @return Whether it is.
 */
static bool is_text(const macros_t* macros, const char* value) {
    part_t part;
    bool is_right = true;

    while (is_right && take_part(&value, &part)) {
        is_right = part.type != PART_IS_NAME || macros->macros[find_macro(macros, &part)].is_text;
    }

    return is_right;
}

/**
 * Read the names that a label uses, with those that their definitions use. The ones that are only defined by one another are not texts.
 * @param scans The files.
 * @param count Their number.
 * @param label The label.
 * @return The names, to free with free_macros.
 */
static macros_t read_macros(const cs_scan_t* scans, size_t count, const char* label) {
    macros_t macros = {NULL, 0, NULL, 0, 0};
    bool is_changed = true;

    add_names(&macros, label);

    for (size_t i = 0; i < macros.count; i++) {
        read_values(scans, count, &macros.macros[i]);
        for (size_t value = 0; value < macros.macros[i].value_count; value++) {
            add_names(&macros, macros.macros[i].values[value]);
        }
    }

    for (size_t pass = 0; is_changed; pass++) {
        is_changed = false;

        for (size_t i = 0; i < macros.count; i++) {
            macro_t* macro = &macros.macros[pass % 2 == 0 ? macros.count - 1 - i : i];
            for (size_t value = 0; value < macro->value_count && !macro->is_text; value++) {
                macro->is_text = is_text(&macros, macro->values[value]);
                is_changed = is_changed || macro->is_text;
            }
        }
    }

    for (size_t i = 0; i < macros.count; i++) {
        macro_t* macro = &macros.macros[i];
        macro->is_unsure = macro->is_unsure || !macro->is_text;
        for (size_t value = 0; value < macro->value_count; value++) {
            macro->is_unsure = macro->is_unsure || !is_text(&macros, macro->values[value]);
        }
    }

    return macros;
}

/**
 * Free the names that a label uses.
 * @param macros The names.
 */
static void free_macros(macros_t* macros) {
    for (size_t i = 0; i < macros->row_count; i++) {
        free(macros->macros[macros->rows[i].macro].reached[macros->rows[i].start]);
    }
    for (size_t i = 0; i < macros->count; i++) {
        for (size_t value = 0; value < macros->macros[i].value_count; value++) {
            free(macros->macros[i].values[value]);
        }
        free(macros->macros[i].values);
        free(macros->macros[i].reached);
    }

    free(macros->macros);
    free(macros->rows);
}

/**
 * Create positions in a symbol, none of which is reached.
 * @param count Their number.
 * @return The positions, to free.
 */
static bool* create_positions(size_t count) {
    bool* positions = (bool*)csg_util_grow_array(NULL, 0, count * sizeof(bool));

    memset(positions, 0, count * sizeof(bool));

    return positions;
}

/**
 * Add positions to others.
 * @param all The positions, completed.
 * @param more The positions to add.
 * @param size Their number.
 * @return Whether one of them is new.
 */
static bool add_positions(bool* all, const bool* more, size_t size) {
    bool is_new = false;

    for (size_t i = 0; i < size; i++) {
        is_new = is_new || (more[i] && !all[i]);
        all[i] = all[i] || more[i];
    }

    return is_new;
}

/**
 * Get what a name reaches from a position in a symbol, as far as it is known. The first time, the row is added to those to solve.
 * @param macros The names, completed.
 * @param symbol The symbol.
 * @param place The place of the name.
 * @param start The position.
 * @return The positions where it can end.
 */
static bool* ask_row(macros_t* macros, const char* symbol, size_t place, size_t start) {
    macro_t* macro = &macros->macros[place];
    size_t size = strlen(symbol) + 1;

    if (macro->reached == NULL) {
        macro->reached = (bool**)csg_util_grow_array(NULL, 0, size * sizeof(bool*));
        for (size_t i = 0; i < size; i++) {
            macro->reached[i] = NULL;
        }
    }

    if (macro->reached[start] == NULL) {
        row_t row = {place, start};
        macro->reached[start] = create_positions(size);
        macro->reached[start][start] = macro->is_unsure;
        if (macro->is_unsure && symbol[start] == '_') {
            macro->reached[start][start + 1] = true;
        }
        macros->rows = (row_t*)csg_util_grow_array(macros->rows, macros->row_count, sizeof(row_t));
        macros->rows[macros->row_count] = row;
        macros->row_count++;
    }

    return macro->reached[start];
}

/**
 * Follow a text or a name from the positions reached in a symbol.
 * @param macros The names, with what each one reaches.
 * @param symbol The symbol.
 * @param part The text or the name.
 * @param reached The positions, replaced by those after it.
 */
static void follow_part(macros_t* macros, const char* symbol, const part_t* part, bool* reached) {
    size_t size = strlen(symbol) + 1;
    size_t place = part->type == PART_IS_NAME ? find_macro(macros, part) : 0;
    bool* after = create_positions(size);

    for (size_t start = 0; start < size; start++) {
        if (reached[start] && part->type == PART_IS_NAME) {
            add_positions(after, ask_row(macros, symbol, place, start), size);
        } else if (reached[start] && strncmp(symbol + start, part->start, part->length) == 0) {
            after[start + part->length] = true;
        }
    }

    memcpy(reached, after, size * sizeof(bool));
    free(after);
}

/**
 * Complete a row with the values of its name.
 * @param macros The names, with what each one reaches.
 * @param symbol The symbol.
 * @param row The row.
 * @return Whether it has a new position.
 */
static bool extend_row(macros_t* macros, const char* symbol, row_t row) {
    const macro_t* macro = &macros->macros[row.macro];
    size_t size = strlen(symbol) + 1;
    bool is_new = false;

    for (size_t value = 0; value < macro->value_count; value++) {
        const char* parts = macro->values[value];
        bool* reached = create_positions(size);
        part_t part;

        reached[row.start] = is_text(macros, parts);
        while (take_part(&parts, &part)) {
            follow_part(macros, symbol, &part, reached);
        }
        is_new = add_positions(macro->reached[row.start], reached, size) || is_new;
        free(reached);
    }

    return is_new;
}

/**
 * Complete the rows asked, with those that they ask in turn. They are read in one order then in the other, as each may wait for another one.
 * @param macros The names, completed.
 * @param symbol The symbol.
 */
static void solve_rows(macros_t* macros, const char* symbol) {
    bool is_changed = true;

    while (is_changed) {
        is_changed = false;

        for (size_t i = macros->solved_count; i < macros->row_count; i++) {
            is_changed = extend_row(macros, symbol, macros->rows[i]) || is_changed;
        }

        for (size_t i = macros->row_count; i > macros->solved_count; i--) {
            is_changed = extend_row(macros, symbol, macros->rows[i - 1]) || is_changed;
        }
    }

    macros->solved_count = macros->row_count;
}

/**
 * Check whether a symbol has all the texts that a label always gives, wherever they are. Most labels are told apart without reading any macro.
 * @param label The label.
 * @param symbol The symbol.
 * @return Whether it has.
 */
static bool has_texts(const char* label, const char* symbol) {
    size_t length = strlen(symbol);
    size_t depth = 0;
    bool is_right = true;
    part_t part;

    while (is_right && take_part(&label, &part)) {
        size_t start = 0;

        depth += part.type == PART_IS_OPEN ? 1 : 0;
        depth -= part.type == PART_IS_CLOSE && depth > 0 ? 1 : 0;

        while (part.type == PART_IS_TEXT && depth == 0 && start <= length && strncmp(symbol + start, part.start, part.length) != 0) {
            start++;
        }

        is_right = start <= length;
    }

    return is_right;
}

/**
 * Follow a whole label from the start of a symbol. What may be there or not keeps the positions reached before it.
 * @param macros The names of the label.
 * @param label The label.
 * @param symbol The symbol.
 * @return Whether its end is reached.
 */
static bool follow_label(macros_t* macros, const char* label, const char* symbol) {
    size_t size = strlen(symbol) + 1;
    bool* reached = create_positions(size);
    bool** outside = NULL;
    size_t depth = 0;
    bool is_part = true;

    reached[0] = true;

    while (is_part || depth > 0) {
        part_t part = {PART_IS_CLOSE, NULL, 0};
        is_part = is_part && take_part(&label, &part);

        if (part.type == PART_IS_OPEN) {
            outside = (bool**)csg_util_grow_array(outside, depth, sizeof(bool*));
            outside[depth] = create_positions(size);
            memcpy(outside[depth], reached, size * sizeof(bool));
            depth++;
        } else if (part.type == PART_IS_CLOSE && depth > 0) {
            depth--;
            add_positions(reached, outside[depth], size);
            free(outside[depth]);
        } else if (part.type == PART_IS_NAME) {
            size_t place = find_macro(macros, &part);
            for (size_t start = 0; start < size; start++) {
                if (reached[start]) {
                    ask_row(macros, symbol, place, start);
                }
            }
            solve_rows(macros, symbol);
            follow_part(macros, symbol, &part, reached);
        } else if (part.type == PART_IS_TEXT) {
            follow_part(macros, symbol, &part, reached);
        }
    }

    bool is_end = reached[size - 1];
    free(outside);
    free(reached);

    return is_end;
}

bool csg_label_can_be_symbol(const cs_scan_t* scans, size_t count, const char* label, const char* symbol) {
    if (!has_texts(label, symbol)) {
        return false;
    }

    macros_t macros = read_macros(scans, count, label);
    bool is_symbol = follow_label(&macros, label, symbol);

    free_macros(&macros);

    return is_symbol;
}

/**
 * Check whether one of the definitions that a label uses has a text which is not empty.
 * @param macros The names of the label.
 * @return Whether it has.
 */
static bool has_defined_text(const macros_t* macros) {
    bool is_found = false;

    for (size_t i = 0; i < macros->count; i++) {
        for (size_t value = 0; value < macros->macros[i].value_count; value++) {
            const char* parts = macros->macros[i].values[value];
            part_t part;

            while (!is_found && take_part(&parts, &part)) {
                is_found = part.type == PART_IS_TEXT;
            }
        }
    }

    return is_found;
}

bool csg_label_is_unknown(const cs_scan_t* scans, size_t count, const char* label) {
    macros_t macros = read_macros(scans, count, label);
    bool is_empty = !has_defined_text(&macros);
    part_t part;
    bool is_unknown = true;

    while (is_unknown && take_part(&label, &part)) {
        bool is_name = part.type == PART_IS_NAME;
        is_unknown = part.type != PART_IS_TEXT && (!is_name || (*part.start != CS_SCANNER_PART_ESCAPED && (is_empty || !macros.macros[find_macro(&macros, &part)].is_text)));
    }

    free_macros(&macros);

    return is_unknown;
}
