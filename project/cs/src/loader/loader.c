/*
 * File: loader.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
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

#include "loader/loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "corstate/corstate.h"
#include "loader/content.h"
#include "loader/lookup.h"
#include "report/report.h"

#define NAME_FORMAT "\"%s\" is not a function name: use ASCII letters, digits and _, and do not start with a digit"

cs_err_t cs_load_json_file(cs_state_machine_t* sm, const char* filename, bool strict) {
    const cs_function_finder_t finder = {cs_lookup_find_action, cs_lookup_find_evaluation};

    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_load_json_file"))) {
        return CS_ERR_NESTED_CALL;
    }

    return cs_loader_load_machine(sm, filename, strict, &finder);
}

cs_err_t cs_loader_load_machine(cs_state_machine_t* sm, const char* filename, bool strict, const cs_function_finder_t* finder) {
    cs_report_clear_error(sm);

    if (filename == NULL) {
        return cs_report_set_fixed_error(sm, CS_ERR_INVALID_ARGUMENT, "no file name");
    }

    if (cs_dictionary_get_size(sm->states) > 0 || cs_dictionary_get_size(sm->transitions) > 0) {
        return cs_report_set_fixed_error(sm, CS_ERR_NOT_EMPTY, "a file is loaded into an empty machine only");
    }

    cs_state_machine_empty(sm);
    cs_err_t error = cs_loader_read_json_file(sm, filename);

    if (error == CS_ERR_OK) {
        error = cs_loader_init_sm_by_tff(sm, finder);
    }
    if (error == CS_ERR_OK) {
        error = cs_check_state_machine_integrity(sm, strict);
    }
    if (error != CS_ERR_OK) {
        cs_state_machine_empty(sm);
    }

    return error;
}

/**
 * Read the text of a file as JSON, with the rules of "File format" about any key and any text.
 * @param sm The state machine, which receives the content.
 * @param filename The path to the file, for the messages.
 * @param text The text.
 * @param size The size of the text.
 * @return The error code.
 */
static cs_err_t parse_machine(cs_state_machine_t* sm, const char* filename, const char* text, size_t size) {
    cs_text_problem_t problem = cs_content_find_text_problem(text, size);
    const char* key = NULL;

    if (problem.text != NULL) {
        return cs_report_set_error(sm, CS_ERR_INVALID_JSON, CS_NO_ID, "%s is not strict JSON, line %zu, column %zu: %s", filename, problem.line, problem.column, problem.text);
    }

    sm->data = cs_content_parse_text(text);

    if (sm->data == NULL) {
        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to read the file");
    }

    if (!cs_content_find_repeated_key(sm->data, &key)) {
        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to read the file");
    }

    return key == NULL ? CS_ERR_OK : cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, "%s has the key \"%s\" twice in the same object", filename, key);
}

cs_err_t cs_loader_read_json_file(cs_state_machine_t* sm, const char* filename) {
    FILE* file = fopen(filename, "r");

    if (file == NULL) {
        return cs_report_set_error(sm, CS_ERR_FILE_NOT_READ, CS_NO_ID, "%s cannot be opened", filename);
    }

    char* text = NULL;
    size_t size = 0;
    bool has_memory = cs_content_read(file, &text, &size);
    bool is_read = !ferror(file);
    cs_err_t error = CS_ERR_OK;

    fclose(file);

    if (!has_memory) {
        error = cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to read the file");
    } else if (!is_read) {
        error = cs_report_set_error(sm, CS_ERR_FILE_NOT_READ, CS_NO_ID, "%s cannot be read", filename);
    } else {
        error = parse_machine(sm, filename, text, size);
    }

    free(text);

    return error;
}

/**
 * Get an object inside another one.
 * @param parent The object that contains it, or NULL.
 * @param key The key.
 * @return The object, or NULL when it is missing or is something else.
 */
static const cJSON* get_object(const cJSON* parent, const char* key) {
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
static bool read_number(const cJSON* item, int minimum, int* number) {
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
static bool read_end(const cJSON* item, int infinity, int* end) {
    if (cJSON_IsString(item) && strcmp(item->valuestring, "inf") == 0) {
        *end = infinity;

        return true;
    }

    return read_number(item, -CS_MAX_ID, end);
}

/**
 * Read an optional key that is true or false.
 * @param parent The object that contains it.
 * @param key The key.
 * @param value The value, false when the key is absent.
 * @return Whether the key is absent, true or false.
 */
static bool read_flag(const cJSON* parent, const char* key, bool* value) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(parent, key);

    *value = cJSON_IsTrue(item);

    return item == NULL || cJSON_IsBool(item);
}

/**
 * Go on after a function was searched. One that was not found is noted, once even if several states or transitions name it, and
 * is not an error yet.
 * @param sm The state machine, which receives the errors.
 * @param result What the search gave.
 * @param missing The names already noted.
 * @param name The name.
 * @return The error code.
 */
static cs_err_t end_search(cs_state_machine_t* sm, cs_err_t result, cs_list_t* missing, char* name) {
    if (result == CS_ERR_OK || (result == CS_ERR_MISSING_FUNCTION && cs_generic_list_contains(missing, name))) {
        return CS_ERR_OK;
    }

    if (result != CS_ERR_MISSING_FUNCTION || !cs_generic_list_add(missing, name)) {
        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    return CS_ERR_OK;
}

cs_err_t cs_loader_init_st_by_tff(cs_state_machine_t* sm, cs_state_t* state, const cJSON* parsed_state, cs_list_t* missing, const cs_function_finder_t* finder) {
    const char* name = parsed_state->string;
    const cJSON* action = cJSON_GetObjectItemCaseSensitive(parsed_state, "action");
    const cJSON* parent = cJSON_GetObjectItemCaseSensitive(parsed_state, "parent");
    void (*fct)(void) = NULL;
    bool is_encapsulating = false;

    cs_set_st_name(state, name);

    if (!read_number(cJSON_GetObjectItemCaseSensitive(parsed_state, "id"), 0, &state->id)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the ID of state %s is not a whole number from 0 to %d", name, CS_MAX_ID);
    }

    if (parent != NULL && !read_number(parent, 0, &state->parent_id)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_PARENT, state->id, "the parent of state %d (%s) is not the ID of a state", state->id, name);
    }

    if (!read_flag(parsed_state, "encapsulation", &is_encapsulating)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, state->id, "the encapsulation of state %d (%s) is neither true nor false", state->id, name);
    }

    if (!cJSON_IsString(action)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, state->id, "state %d (%s) has no action name", state->id, name);
    }

    if (!cs_content_is_function_name(action->valuestring)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, state->id, NAME_FORMAT, action->valuestring);
    }

    cs_set_st_encapsulated_module(state, is_encapsulating);

    cs_err_t result = finder->find_action(action->valuestring, &fct);
    cs_set_st_action(state, fct);

    return end_search(sm, result, missing, action->valuestring);
}

cs_err_t cs_loader_init_tr_by_tff(cs_state_machine_t* sm, cs_transition_t* transition, const cJSON* parsed_transition, cs_list_t* missing, const cs_function_finder_t* finder) {
    const char* name = parsed_transition->string;
    const cJSON* evaluation = cJSON_GetObjectItemCaseSensitive(parsed_transition, "evaluation");
    int (*fct)(void) = NULL;

    if (!read_number(cJSON_GetObjectItemCaseSensitive(parsed_transition, "id"), 0, &transition->id)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the ID of transition %s is not a whole number from 0 to %d", name, CS_MAX_ID);
    }

    if (!read_end(cJSON_GetObjectItemCaseSensitive(parsed_transition, "id_in"), CS_INITIAL, &transition->id_in)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the id_in of transition %s is neither the ID of a state nor \"inf\"", name);
    }

    if (!read_end(cJSON_GetObjectItemCaseSensitive(parsed_transition, "id_out"), CS_FINAL, &transition->id_out)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_ID, CS_NO_ID, "the id_out of transition %s is neither the ID of a state nor \"inf\"", name);
    }

    if (!read_flag(parsed_transition, "interrupt", &transition->interrupt)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, "the interrupt of transition %s is neither true nor false", name);
    }

    if (!cJSON_IsString(evaluation)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, "transition %s has no evaluation name", name);
    }

    if (!cs_content_is_function_name(evaluation->valuestring)) {
        return cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, NAME_FORMAT, evaluation->valuestring);
    }

    cs_err_t result = finder->find_evaluation(evaluation->valuestring, &fct);
    cs_set_evaluation(transition, fct);

    return end_search(sm, result, missing, evaluation->valuestring);
}

/**
 * Create a state from its description, and add it to a machine.
 * @param sm The state machine.
 * @param parsed_state The description of the state.
 * @param missing The names of the functions that were not found.
 * @param finder How to find the functions.
 * @return The error code.
 */
static cs_err_t load_state(cs_state_machine_t* sm, const cJSON* parsed_state, cs_list_t* missing, const cs_function_finder_t* finder) {
    cs_state_t* state = cs_create_state(CS_NO_ID);

    if (state == NULL || cs_add_state(sm, state) != CS_ERR_OK) {
        cs_free_state(&state);

        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    return cs_loader_init_st_by_tff(sm, state, parsed_state, missing, finder);
}

/**
 * Create a transition from its description, and add it to a machine.
 * @param sm The state machine.
 * @param parsed_transition The description of the transition.
 * @param missing The names of the functions that were not found.
 * @param finder How to find the functions.
 * @return The error code.
 */
static cs_err_t load_transition(cs_state_machine_t* sm, const cJSON* parsed_transition, cs_list_t* missing, const cs_function_finder_t* finder) {
    cs_transition_t* transition = cs_create_transition(CS_NO_ID);

    if (transition == NULL || cs_add_transition(sm, transition) != CS_ERR_OK) {
        cs_free_transition(&transition);

        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    return cs_loader_init_tr_by_tff(sm, transition, parsed_transition, missing, finder);
}

/**
 * Load every state, then every transition, up to the first error. A missing function is not one yet.
 * @param sm The state machine.
 * @param states The description of the states.
 * @param transitions The description of the transitions.
 * @param actions The names of the actions that were not found, completed.
 * @param evaluations The names of the evaluations that were not found, completed.
 * @param finder How to find the functions.
 * @return The error code.
 */
static cs_err_t load_parts(cs_state_machine_t* sm, const cJSON* states, const cJSON* transitions, cs_list_t* actions, cs_list_t* evaluations, const cs_function_finder_t* finder) {
    cs_err_t error = CS_ERR_OK;

    for (const cJSON* item = states->child; item != NULL && error == CS_ERR_OK; item = item->next) {
        error = load_state(sm, item, actions, finder);
    }

    for (const cJSON* item = transitions->child; item != NULL && error == CS_ERR_OK; item = item->next) {
        error = load_transition(sm, item, evaluations, finder);
    }

    return error;
}

/**
 * Write the names of functions that were not found, each with the symbol that was looked for.
 * @param stream Where to write them.
 * @param missing The names.
 * @param prefix The start of their symbols.
 * @param separator What to write before the first one.
 */
static void write_missing(FILE* stream, const cs_list_t* missing, const char* prefix, const char* separator) {
    for (const cs_node_list_t* node = missing->head; node != NULL; node = node->next) {
        const char* name = (const char*)node->data;
        fprintf(stream, "%s%s (%s%s)", node == missing->head ? separator : ", ", name, prefix, name);
    }
}

/**
 * Set the error that lists the functions that were not found.
 * @param sm The state machine.
 * @param actions The names of the actions.
 * @param evaluations The names of the evaluations.
 * @return The error code.
 */
static cs_err_t set_missing_error(cs_state_machine_t* sm, cs_list_t* actions, cs_list_t* evaluations) {
    char* text = NULL;
    size_t size = 0;
    FILE* stream = open_memstream(&text, &size);

    if (stream == NULL) {
        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to list the missing functions");
    }

    write_missing(stream, actions, CS_ACTION_PREFIX, "");
    write_missing(stream, evaluations, CS_EVALUATION_PREFIX, cs_generic_list_get_size(actions) > 0 ? ", " : "");

    cs_err_t error = CS_ERR_OK;

    if (fclose(stream) != 0) {
        error = cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to list the missing functions");
    } else {
        error = cs_report_set_error(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID,
                                    "functions not found: %s; write an action with CS_ACTION(name), an evaluation with CS_EVALUATION(name), not static, and link the program with -rdynamic", text);
    }

    free(text);

    return error;
}

cs_err_t cs_loader_init_sm_by_tff(cs_state_machine_t* sm, const cs_function_finder_t* finder) {
    const cJSON* details = get_object(get_object(sm->data, "SM"), "StateMachine");
    const cJSON* states = get_object(details, "State");
    const cJSON* transitions = get_object(details, "Transition");

    if (states == NULL || transitions == NULL) {
        return cs_report_set_fixed_error(sm, CS_ERR_INVALID_FORMAT, "the file has no SM.StateMachine with State and Transition");
    }

    const char* shared_name = NULL;
    cs_list_t* actions = cs_generic_list_create(CS_DATA_TYPE_T_STRING);
    cs_list_t* evaluations = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    if (actions == NULL || evaluations == NULL || !cs_content_find_shared_name(states, transitions, &shared_name)) {
        cs_generic_list_free(&actions);
        cs_generic_list_free(&evaluations);

        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to load the machine");
    }

    cs_err_t error = load_parts(sm, states, transitions, actions, evaluations, finder);

    if (shared_name != NULL && error == CS_ERR_OK) {
        error = cs_report_set_error(sm, CS_ERR_INVALID_FORMAT, CS_NO_ID, "%s is used both as an action and as an evaluation", shared_name);
    }
    if (error == CS_ERR_OK && (cs_generic_list_get_size(actions) > 0 || cs_generic_list_get_size(evaluations) > 0)) {
        error = set_missing_error(sm, actions, evaluations);
    }

    cs_generic_list_free(&actions);
    cs_generic_list_free(&evaluations);

    return error;
}
