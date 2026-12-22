/*
 * File: loader.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Tue Dec 22 2026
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

#include "loader/loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "loader/lookup.h"
#include "report/report.h"

CsError csLoadJSONFile(StateMachine* sm, const char* filename, bool strict) {
    const FunctionFinder finder = {findAction, findEvaluation};

    return loadMachine(sm, filename, strict, &finder);
}

CsError loadMachine(StateMachine* sm, const char* filename, bool strict, const FunctionFinder* finder) {
    clearError(sm);

    if (filename == NULL) {
        return setFixedError(sm, CS_ERR_INVALID_ARGUMENT, "no file name");
    }

    if (getDictSize(sm->m_states) > 0 || getDictSize(sm->m_transitions) > 0) {
        return setFixedError(sm, CS_ERR_NOT_EMPTY, "a file is loaded into an empty machine only");
    }

    CsError error = readJSONFile(sm, filename);

    if (error == CS_ERR_OK) {
        error = initSMByTFF(sm, finder);
    }
    if (error == CS_ERR_OK) {
        error = csCheckStateMachineIntegrity(sm, strict);
    }
    if (error != CS_ERR_OK) {
        emptyStateMachine(sm);
    }

    return error;
}

CsError readJSONFile(StateMachine* sm, const char* filename) {
    FILE* file = fopen(filename, "r");

    if (file == NULL) {
        return setError(sm, CS_ERR_FILE_NOT_READ, CS_NO_ID, "%s cannot be opened", filename);
    }

    char* text = NULL;
    size_t size = 0;
    ssize_t length = getdelim(&text, &size, '\0', file);
    bool isRead = length >= 0 || feof(file);

    fclose(file);
    sm->m_data = length > 0 ? cJSON_ParseWithOpts(text, NULL, true) : NULL;
    free(text);

    if (!isRead) {
        return setError(sm, CS_ERR_FILE_NOT_READ, CS_NO_ID, "%s cannot be read", filename);
    }

    return sm->m_data != NULL ? CS_ERR_OK : setError(sm, CS_ERR_INVALID_JSON, CS_NO_ID, "%s is not valid JSON", filename);
}

/**
 * Get an object inside another one.
 * @param parent The object that contains it, or NULL.
 * @param key The key.
 * @return The object, or NULL when it is missing or is something else.
 */
static const cJSON* getObject(const cJSON* parent, const char* key) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(parent, key);

    return cJSON_IsObject(item) ? item : NULL;
}

/**
 * Read a whole number.
 * @param item The value in the file, or NULL.
 * @param minimum The smallest number accepted.
 * @param number The number, unchanged when it is refused.
 * @return Whether the value is a whole number from the minimum to CS_MAX_ID.
 */
static bool readNumber(const cJSON* item, int minimum, int* number) {
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= minimum && item->valuedouble <= CS_MAX_ID)) {
        return false;
    }

    if ((double)(int)item->valuedouble != item->valuedouble) {
        return false;
    }

    *number = (int)item->valuedouble;

    return true;
}

/**
 * Read an end of a transition: a state, the opposite of an encapsulating state, or "inf".
 * @param item The value in the file, or NULL.
 * @param infinity The value of "inf": CS_INITIAL for a start, CS_FINAL for a finish.
 * @param end The end, unchanged when it is refused.
 * @return Whether the value is an end.
 */
static bool readEnd(const cJSON* item, int infinity, int* end) {
    if (cJSON_IsString(item) && strcmp(item->valuestring, "inf") == 0) {
        *end = infinity;

        return true;
    }

    return readNumber(item, -CS_MAX_ID, end);
}

/**
 * Read an optional key that is true or false.
 * @param parent The object that contains it.
 * @param key The key.
 * @param value The value, false when the key is absent.
 * @return Whether the key is absent, true or false.
 */
static bool readFlag(const cJSON* parent, const char* key, bool* value) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(parent, key);

    *value = cJSON_IsTrue(item);

    return item == NULL || cJSON_IsBool(item);
}

/**
 * Note a function that was not found, once even if several states or transitions name it.
 * @param sm The state machine, which receives the errors.
 * @param missing The names already noted.
 * @param name The name.
 * @return The error code.
 */
static CsError addMissing(StateMachine* sm, List* missing, char* name) {
    if (!inList(missing, name) && !addToList(missing, name)) {
        return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    return CS_ERR_OK;
}

CsError initStByTFF(StateMachine* sm, State* state, const cJSON* parsedState, List* missing, const FunctionFinder* finder) {
    const char* name = parsedState->string;
    const cJSON* action = cJSON_GetObjectItemCaseSensitive(parsedState, "action");
    const cJSON* parent = cJSON_GetObjectItemCaseSensitive(parsedState, "parent");
    void (*fct)(void) = NULL;
    bool isEncapsulating = false;

    csSetStName(state, name);

    if (!readNumber(cJSON_GetObjectItemCaseSensitive(parsedState, "id"), 0, &state->m_id)) {
        return setError(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the ID of state %s is not a whole number from 0 to %d", name, CS_MAX_ID);
    }

    if (parent != NULL && !readNumber(parent, 0, &state->m_parentId)) {
        return setError(sm, CS_ERR_INVALID_PARENT, state->m_id, "the parent of state %d (%s) is not the ID of a state", state->m_id, name);
    }

    if (!readFlag(parsedState, "encapsulation", &isEncapsulating)) {
        return setError(sm, CS_ERR_INVALID_FORMAT, state->m_id, "the encapsulation of state %d (%s) is neither true nor false", state->m_id, name);
    }

    if (!cJSON_IsString(action)) {
        return setError(sm, CS_ERR_INVALID_FORMAT, state->m_id, "state %d (%s) has no action name", state->m_id, name);
    }

    csSetStEncapsulatedModule(state, isEncapsulating);

    if (!finder->m_findAction(action->valuestring, &fct)) {
        return addMissing(sm, missing, action->valuestring);
    }

    csSetStAction(state, fct);

    return CS_ERR_OK;
}

CsError initTrByTFF(StateMachine* sm, Transition* transition, const cJSON* parsedTransition, List* missing, const FunctionFinder* finder) {
    const char* name = parsedTransition->string;
    const cJSON* evaluation = cJSON_GetObjectItemCaseSensitive(parsedTransition, "evaluation");
    int (*fct)(void) = NULL;

    if (!readNumber(cJSON_GetObjectItemCaseSensitive(parsedTransition, "id"), 0, &transition->m_id)) {
        return setError(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the ID of transition %s is not a whole number from 0 to %d", name, CS_MAX_ID);
    }

    if (!readEnd(cJSON_GetObjectItemCaseSensitive(parsedTransition, "id_in"), CS_INITIAL, &transition->m_idIn)) {
        return setError(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the id_in of transition %s is neither the ID of a state nor \"inf\"", name);
    }

    if (!readEnd(cJSON_GetObjectItemCaseSensitive(parsedTransition, "id_out"), CS_FINAL, &transition->m_idOut)) {
        return setError(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the id_out of transition %s is neither the ID of a state nor \"inf\"", name);
    }

    if (!readFlag(parsedTransition, "interrupt", &transition->m_interrupt)) {
        return setError(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, "the interrupt of transition %s is neither true nor false", name);
    }

    if (!cJSON_IsString(evaluation)) {
        return setError(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, "transition %s has no evaluation name", name);
    }

    if (!finder->m_findEvaluation(evaluation->valuestring, &fct)) {
        return addMissing(sm, missing, evaluation->valuestring);
    }

    csSetEvaluation(transition, fct);

    return CS_ERR_OK;
}

/**
 * Create a state from its description, and add it to a machine.
 * @param sm The state machine.
 * @param parsedState The description of the state.
 * @param missing The names of the functions that were not found.
 * @param finder How to find the functions.
 * @return The error code.
 */
static CsError loadState(StateMachine* sm, const cJSON* parsedState, List* missing, const FunctionFinder* finder) {
    State* state = csCreateState(CS_NO_ID);

    if (state == NULL || csAddState(sm, state) != CS_ERR_OK) {
        csFreeState(&state);

        return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    return initStByTFF(sm, state, parsedState, missing, finder);
}

/**
 * Create a transition from its description, and add it to a machine.
 * @param sm The state machine.
 * @param parsedTransition The description of the transition.
 * @param missing The names of the functions that were not found.
 * @param finder How to find the functions.
 * @return The error code.
 */
static CsError loadTransition(StateMachine* sm, const cJSON* parsedTransition, List* missing, const FunctionFinder* finder) {
    Transition* transition = csCreateTransition(CS_NO_ID);

    if (transition == NULL || csAddTransition(sm, transition) != CS_ERR_OK) {
        csFreeTransition(&transition);

        return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    return initTrByTFF(sm, transition, parsedTransition, missing, finder);
}

/**
 * Load every state, then every transition, up to the first error. A missing function is not one yet.
 * @param sm The state machine.
 * @param states The description of the states.
 * @param transitions The description of the transitions.
 * @param missing The names of the functions that were not found, completed.
 * @param finder How to find the functions.
 * @return The error code.
 */
static CsError loadParts(StateMachine* sm, const cJSON* states, const cJSON* transitions, List* missing, const FunctionFinder* finder) {
    CsError error = CS_ERR_OK;

    for (const cJSON* item = states->child; item != NULL && error == CS_ERR_OK; item = item->next) {
        error = loadState(sm, item, missing, finder);
    }

    for (const cJSON* item = transitions->child; item != NULL && error == CS_ERR_OK; item = item->next) {
        error = loadTransition(sm, item, missing, finder);
    }

    return error;
}

/**
 * Set the error that lists the functions that were not found.
 * @param sm The state machine.
 * @param missing Their names.
 * @return The error code.
 */
static CsError setMissingError(StateMachine* sm, const List* missing) {
    char* text = NULL;
    size_t size = 0;
    FILE* stream = open_memstream(&text, &size);

    if (stream == NULL) {
        return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to list the missing functions");
    }

    for (const NodeList* node = missing->m_head; node != NULL; node = node->m_next) {
        fprintf(stream, "%s%s", node == missing->m_head ? "" : ", ", (const char*)node->m_data);
    }

    CsError error = CS_ERR_OK;

    if (fclose(stream) != 0) {
        error = setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to list the missing functions");
    } else {
        error = setError(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID,
                         "functions not found: %s; they must not be static, need extern \"C\" or an asm label in C++, and the program must export its symbols (-rdynamic)", text);
    }

    free(text);

    return error;
}

CsError initSMByTFF(StateMachine* sm, const FunctionFinder* finder) {
    const cJSON* details = getObject(getObject(sm->m_data, "SM"), "StateMachine");
    const cJSON* states = getObject(details, "State");
    const cJSON* transitions = getObject(details, "Transition");

    if (states == NULL || transitions == NULL) {
        return setFixedError(sm, CS_ERR_INVALID_FORMAT, "the file has no SM.StateMachine with State and Transition");
    }

    List* missing = createList(T_STRING);

    if (missing == NULL) {
        return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    CsError error = loadParts(sm, states, transitions, missing, finder);

    if (error == CS_ERR_OK && getListSize(missing) > 0) {
        error = setMissingError(sm, missing);
    }

    freeList(&missing);

    return error;
}
