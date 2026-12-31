/*
 * File: label.c
 * Created Date: Friday, December 25th 2026, 1:04:27 pm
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

#include "label.h"

#include <stdlib.h>
#include <string.h>

#include "util.h"

/* What a piece of a label is, as its text gives it. */
typedef enum PartType { PART_IS_TEXT, PART_IS_NAME, PART_IS_OPEN, PART_IS_CLOSE } PartType;

/* A piece of a label, inside its text. */
typedef struct Part {
    PartType m_type;
    const char* m_start;
    size_t m_length;
} Part;

/* A name that a label uses, directly or by another one. */
typedef struct Macro {
    const char* m_name; /* inside a label or a value, not ended by a NUL character */
    size_t m_length;
    char** m_values; /* the parts of each definition that only has strings and names */
    size_t m_valueCount;
    bool m_isText;    /* one definition at least is a text */
    bool m_isUnsure;  /* one is not, or there is none */
    bool** m_reached; /* for each position in the symbol, those where this name can end when it starts there, or NULL when nothing starts there */
} Macro;

/* A name that starts at a position in the symbol. */
typedef struct Row {
    size_t m_macro;
    size_t m_start;
} Row;

/* The names that a label uses, each once. */
typedef struct Macros {
    Macro* m_macros;
    size_t m_count;
    Row* m_rows; /* the positions where the names start */
    size_t m_rowCount;
    size_t m_solvedCount; /* the first rows, which are complete */
} Macros;

bool isDefining(const Directive* directive, const char* name) {
    size_t length = strlen(name);

    return strcmp(directive->m_keyword, "define") == 0 && strcspn(directive->m_argument, " \t(/") == length && strncmp(directive->m_argument, name, length) == 0;
}

/**
 * Take the first part of a label.
 * @param parts The label, moved after this part.
 * @param part Receives the part.
 * @return Whether there was one.
 */
static bool takePart(const char** parts, Part* part) {
    const char signs[] = {PART_NAME, PART_OPEN, PART_CLOSE, '\0'};
    char first = **parts;

    if (first == '\0') {
        return false;
    }

    part->m_type = first == PART_NAME ? PART_IS_NAME : (first == PART_OPEN ? PART_IS_OPEN : (first == PART_CLOSE ? PART_IS_CLOSE : PART_IS_TEXT));
    part->m_start = *parts + (part->m_type == PART_IS_TEXT ? 0 : 1);
    part->m_length = part->m_type == PART_IS_OPEN || part->m_type == PART_IS_CLOSE ? 0 : strcspn(part->m_start, signs);
    *parts = part->m_start + part->m_length;
    *parts += part->m_type == PART_IS_NAME && **parts == PART_NAME ? 1 : 0;

    return true;
}

/**
 * Find a name among those that a label uses.
 * @param macros The names.
 * @param part The name.
 * @return Its place, or their number when it is not among them.
 */
static size_t findMacro(const Macros* macros, const Part* part) {
    size_t place = 0;

    while (place < macros->m_count && (macros->m_macros[place].m_length != part->m_length || strncmp(macros->m_macros[place].m_name, part->m_start, part->m_length) != 0)) {
        place++;
    }

    return place;
}

/**
 * Add the names of a label or of a value, except those already there.
 * @param macros The names, completed.
 * @param parts The label or the value, which must live as long as they do.
 */
static void addNames(Macros* macros, const char* parts) {
    Part part;

    while (takePart(&parts, &part)) {
        if (part.m_type == PART_IS_NAME && findMacro(macros, &part) == macros->m_count) {
            Macro macro = {part.m_start, part.m_length, NULL, 0, false, false, NULL};
            macros->m_macros = (Macro*)growArray(macros->m_macros, macros->m_count, sizeof(Macro));
            macros->m_macros[macros->m_count] = macro;
            macros->m_count++;
        }
    }
}

/**
 * Read the definitions of a name.
 * @param scans The files.
 * @param count Their number.
 * @param macro The name, completed.
 */
static void readValues(const Scan* scans, size_t count, Macro* macro) {
    char* name = copyText(macro->m_name, macro->m_length);

    for (size_t file = 0; file < count; file++) {
        for (size_t i = 0; i < scans[file].m_directiveCount; i++) {
            const Directive* directive = &scans[file].m_directives[i];

            if (directive->m_isSkipped || !isDefining(directive, name)) {
                continue;
            }

            const char* text = directive->m_argument + macro->m_length;
            char* value = *text != '(' ? joinParts(text) : NULL;

            if (value != NULL) {
                macro->m_values = (char**)growArray(macro->m_values, macro->m_valueCount, sizeof(char*));
                macro->m_values[macro->m_valueCount] = value;
                macro->m_valueCount++;
            }

            macro->m_isUnsure = macro->m_isUnsure || value == NULL;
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
static bool isText(const Macros* macros, const char* value) {
    Part part;
    bool isRight = true;

    while (isRight && takePart(&value, &part)) {
        isRight = part.m_type != PART_IS_NAME || macros->m_macros[findMacro(macros, &part)].m_isText;
    }

    return isRight;
}

/**
 * Read the names that a label uses, with those that their definitions use. The ones that are only defined by one another are not texts.
 * @param scans The files.
 * @param count Their number.
 * @param label The label.
 * @return The names, to free with freeMacros.
 */
static Macros readMacros(const Scan* scans, size_t count, const char* label) {
    Macros macros = {NULL, 0, NULL, 0, 0};
    bool isChanged = true;

    addNames(&macros, label);

    for (size_t i = 0; i < macros.m_count; i++) {
        readValues(scans, count, &macros.m_macros[i]);
        for (size_t value = 0; value < macros.m_macros[i].m_valueCount; value++) {
            addNames(&macros, macros.m_macros[i].m_values[value]);
        }
    }

    for (size_t pass = 0; isChanged; pass++) {
        isChanged = false;

        for (size_t i = 0; i < macros.m_count; i++) {
            Macro* macro = &macros.m_macros[pass % 2 == 0 ? macros.m_count - 1 - i : i];
            for (size_t value = 0; value < macro->m_valueCount && !macro->m_isText; value++) {
                macro->m_isText = isText(&macros, macro->m_values[value]);
                isChanged = isChanged || macro->m_isText;
            }
        }
    }

    for (size_t i = 0; i < macros.m_count; i++) {
        Macro* macro = &macros.m_macros[i];
        macro->m_isUnsure = macro->m_isUnsure || !macro->m_isText;
        for (size_t value = 0; value < macro->m_valueCount; value++) {
            macro->m_isUnsure = macro->m_isUnsure || !isText(&macros, macro->m_values[value]);
        }
    }

    return macros;
}

/**
 * Free the names that a label uses.
 * @param macros The names.
 */
static void freeMacros(Macros* macros) {
    for (size_t i = 0; i < macros->m_rowCount; i++) {
        free(macros->m_macros[macros->m_rows[i].m_macro].m_reached[macros->m_rows[i].m_start]);
    }
    for (size_t i = 0; i < macros->m_count; i++) {
        for (size_t value = 0; value < macros->m_macros[i].m_valueCount; value++) {
            free(macros->m_macros[i].m_values[value]);
        }
        free(macros->m_macros[i].m_values);
        free(macros->m_macros[i].m_reached);
    }

    free(macros->m_macros);
    free(macros->m_rows);
}

/**
 * Create positions in a symbol, none of which is reached.
 * @param count Their number.
 * @return The positions, to free.
 */
static bool* createPositions(size_t count) {
    bool* positions = (bool*)growArray(NULL, 0, count * sizeof(bool));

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
static bool addPositions(bool* all, const bool* more, size_t size) {
    bool isNew = false;

    for (size_t i = 0; i < size; i++) {
        isNew = isNew || (more[i] && !all[i]);
        all[i] = all[i] || more[i];
    }

    return isNew;
}

/**
 * Get what a name reaches from a position in a symbol, as far as it is known. The first time, the row is added to those to solve.
 * @param macros The names, completed.
 * @param symbol The symbol.
 * @param place The place of the name.
 * @param start The position.
 * @return The positions where it can end.
 */
static bool* askRow(Macros* macros, const char* symbol, size_t place, size_t start) {
    Macro* macro = &macros->m_macros[place];
    size_t size = strlen(symbol) + 1;

    if (macro->m_reached == NULL) {
        macro->m_reached = (bool**)growArray(NULL, 0, size * sizeof(bool*));
        for (size_t i = 0; i < size; i++) {
            macro->m_reached[i] = NULL;
        }
    }

    if (macro->m_reached[start] == NULL) {
        Row row = {place, start};
        macro->m_reached[start] = createPositions(size);
        macro->m_reached[start][start] = macro->m_isUnsure;
        if (macro->m_isUnsure && symbol[start] == '_') {
            macro->m_reached[start][start + 1] = true;
        }
        macros->m_rows = (Row*)growArray(macros->m_rows, macros->m_rowCount, sizeof(Row));
        macros->m_rows[macros->m_rowCount] = row;
        macros->m_rowCount++;
    }

    return macro->m_reached[start];
}

/**
 * Follow a text or a name from the positions reached in a symbol.
 * @param macros The names, with what each one reaches.
 * @param symbol The symbol.
 * @param part The text or the name.
 * @param reached The positions, replaced by those after it.
 */
static void followPart(Macros* macros, const char* symbol, const Part* part, bool* reached) {
    size_t size = strlen(symbol) + 1;
    size_t place = part->m_type == PART_IS_NAME ? findMacro(macros, part) : 0;
    bool* after = createPositions(size);

    for (size_t start = 0; start < size; start++) {
        if (reached[start] && part->m_type == PART_IS_NAME) {
            addPositions(after, askRow(macros, symbol, place, start), size);
        } else if (reached[start] && strncmp(symbol + start, part->m_start, part->m_length) == 0) {
            after[start + part->m_length] = true;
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
static bool extendRow(Macros* macros, const char* symbol, Row row) {
    const Macro* macro = &macros->m_macros[row.m_macro];
    size_t size = strlen(symbol) + 1;
    bool isNew = false;

    for (size_t value = 0; value < macro->m_valueCount; value++) {
        const char* parts = macro->m_values[value];
        bool* reached = createPositions(size);
        Part part;

        reached[row.m_start] = isText(macros, parts);
        while (takePart(&parts, &part)) {
            followPart(macros, symbol, &part, reached);
        }
        isNew = addPositions(macro->m_reached[row.m_start], reached, size) || isNew;
        free(reached);
    }

    return isNew;
}

/**
 * Complete the rows asked, with those that they ask in turn. They are read in one order then in the other, as each may wait for another one.
 * @param macros The names, completed.
 * @param symbol The symbol.
 */
static void solveRows(Macros* macros, const char* symbol) {
    bool isChanged = true;

    while (isChanged) {
        isChanged = false;

        for (size_t i = macros->m_solvedCount; i < macros->m_rowCount; i++) {
            isChanged = extendRow(macros, symbol, macros->m_rows[i]) || isChanged;
        }

        for (size_t i = macros->m_rowCount; i > macros->m_solvedCount; i--) {
            isChanged = extendRow(macros, symbol, macros->m_rows[i - 1]) || isChanged;
        }
    }

    macros->m_solvedCount = macros->m_rowCount;
}

/**
 * Check whether a symbol has all the texts that a label always gives, wherever they are. Most labels are told apart without reading any macro.
 * @param label The label.
 * @param symbol The symbol.
 * @return Whether it has.
 */
static bool hasTexts(const char* label, const char* symbol) {
    size_t length = strlen(symbol);
    size_t depth = 0;
    bool isRight = true;
    Part part;

    while (isRight && takePart(&label, &part)) {
        size_t start = 0;

        depth += part.m_type == PART_IS_OPEN ? 1 : 0;
        depth -= part.m_type == PART_IS_CLOSE && depth > 0 ? 1 : 0;

        while (part.m_type == PART_IS_TEXT && depth == 0 && start <= length && strncmp(symbol + start, part.m_start, part.m_length) != 0) {
            start++;
        }

        isRight = start <= length;
    }

    return isRight;
}

/**
 * Follow a whole label from the start of a symbol. What may be there or not keeps the positions reached before it.
 * @param macros The names of the label.
 * @param label The label.
 * @param symbol The symbol.
 * @return Whether its end is reached.
 */
static bool followLabel(Macros* macros, const char* label, const char* symbol) {
    size_t size = strlen(symbol) + 1;
    bool* reached = createPositions(size);
    bool** outside = NULL;
    size_t depth = 0;
    bool isPart = true;

    reached[0] = true;

    while (isPart || depth > 0) {
        Part part = {PART_IS_CLOSE, NULL, 0};
        isPart = isPart && takePart(&label, &part);

        if (part.m_type == PART_IS_OPEN) {
            outside = (bool**)growArray(outside, depth, sizeof(bool*));
            outside[depth] = createPositions(size);
            memcpy(outside[depth], reached, size * sizeof(bool));
            depth++;
        } else if (part.m_type == PART_IS_CLOSE && depth > 0) {
            depth--;
            addPositions(reached, outside[depth], size);
            free(outside[depth]);
        } else if (part.m_type == PART_IS_NAME) {
            size_t place = findMacro(macros, &part);
            for (size_t start = 0; start < size; start++) {
                if (reached[start]) {
                    askRow(macros, symbol, place, start);
                }
            }
            solveRows(macros, symbol);
            followPart(macros, symbol, &part, reached);
        } else if (part.m_type == PART_IS_TEXT) {
            followPart(macros, symbol, &part, reached);
        }
    }

    bool isEnd = reached[size - 1];
    free(outside);
    free(reached);

    return isEnd;
}

bool canBeSymbol(const Scan* scans, size_t count, const char* label, const char* symbol) {
    if (!hasTexts(label, symbol)) {
        return false;
    }

    Macros macros = readMacros(scans, count, label);
    bool isSymbol = followLabel(&macros, label, symbol);

    freeMacros(&macros);

    return isSymbol;
}

/**
 * Check whether one of the definitions that a label uses has a text which is not empty.
 * @param macros The names of the label.
 * @return Whether it has.
 */
static bool hasDefinedText(const Macros* macros) {
    bool isFound = false;

    for (size_t i = 0; i < macros->m_count; i++) {
        for (size_t value = 0; value < macros->m_macros[i].m_valueCount; value++) {
            const char* parts = macros->m_macros[i].m_values[value];
            Part part;

            while (!isFound && takePart(&parts, &part)) {
                isFound = part.m_type == PART_IS_TEXT;
            }
        }
    }

    return isFound;
}

bool isLabelUnknown(const Scan* scans, size_t count, const char* label) {
    Macros macros = readMacros(scans, count, label);
    bool isEmpty = !hasDefinedText(&macros);
    Part part;
    bool isUnknown = true;

    while (isUnknown && takePart(&label, &part)) {
        bool isName = part.m_type == PART_IS_NAME;
        isUnknown = part.m_type != PART_IS_TEXT && (!isName || (*part.m_start != PART_ESCAPED && (isEmpty || !macros.m_macros[findMacro(&macros, &part)].m_isText)));
    }

    freeMacros(&macros);

    return isUnknown;
}
