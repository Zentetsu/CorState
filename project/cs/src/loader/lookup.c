/*
 * File: lookup.c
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

#include "loader/lookup.h"

#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

/**
 * Find the address of an exported symbol of the program or of its libraries.
 * @param name The name of the symbol.
 * @return The address, or NULL when it is not found.
 */
static void* findAddress(const char* name) {
    void* handle = dlopen(NULL, RTLD_LAZY);

    if (handle == NULL) {
        return NULL;
    }

    void* address = dlsym(handle, name);
    dlclose(handle);

    return address;
}

bool findAction(const char* name, void (**action)(void)) {
    void* address = findAddress(name);

    if (address == NULL) {
        return false;
    }

    memcpy(action, &address, sizeof(address));

    return true;
}

bool findEvaluation(const char* name, int (**evaluation)(void)) {
    void* address = findAddress(name);

    if (address == NULL) {
        return false;
    }

    memcpy(evaluation, &address, sizeof(address));

    return true;
}
