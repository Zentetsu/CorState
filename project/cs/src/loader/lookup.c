/*
 * File: lookup.c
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

#include "loader/lookup.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "corstate/corstate.h"

/**
 * Find an exported symbol of the program or of its libraries.
 * @param prefix The start of the symbol.
 * @param name The rest of the symbol.
 * @param address Receives the address, unchanged when nothing has this symbol.
 * @return CS_ERR_OK, CS_ERR_MISSING_FUNCTION or CS_ERR_NO_MEMORY.
 */
static cs_err_t find_symbol(const char* prefix, const char* name, void** address) {
    size_t size = strlen(prefix) + strlen(name) + 1;
    char* symbol = (char*)malloc(size);

    if (symbol == NULL) {
        return CS_ERR_NO_MEMORY;
    }

    snprintf(symbol, size, "%s%s", prefix, name);

    void* program = dlopen(NULL, RTLD_LAZY);
    void* found = program != NULL ? dlsym(program, symbol) : NULL;

    if (program != NULL) {
        dlclose(program);
    }
    free(symbol);

    if (found == NULL) {
        return CS_ERR_MISSING_FUNCTION;
    }

    *address = found;

    return CS_ERR_OK;
}

cs_err_t cs_lookup_find_action(const char* name, void (**action)(void)) {
    void* address = NULL;
    cs_err_t error = find_symbol(CS_ACTION_PREFIX, name, &address);

    if (error == CS_ERR_OK) {
        memcpy(action, &address, sizeof(address));
    }

    return error;
}

cs_err_t cs_lookup_find_evaluation(const char* name, int (**evaluation)(void)) {
    void* address = NULL;
    cs_err_t error = find_symbol(CS_EVALUATION_PREFIX, name, &address);

    if (error == CS_ERR_OK) {
        memcpy(evaluation, &address, sizeof(address));
    }

    return error;
}
