/*
 * File: paths.c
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

/* For realpath. */
#define _XOPEN_SOURCE 700

#include "paths.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "util.h"

/**
 * Check whether a path has one of several extensions.
 * @param path The path.
 * @param extensions The extensions, each between two spaces.
 * @return Whether it does.
 */
static bool has_extension(const char* path, const char* extensions) {
    const char* extension = strrchr(csg_util_get_file_name(path), '.');
    char* wanted = csg_util_format_text(" %s ", extension != NULL ? extension : ".");
    bool is_found = strstr(extensions, wanted) != NULL;

    free(wanted);

    return is_found;
}

bool csg_paths_has_code_extension(const char* path, bool is_header) { return has_extension(path, is_header ? " .h .hpp .hh .hxx " : " .c .cpp .cc .cxx "); }

bool csg_paths_is_cpp_path(const char* path) { return has_extension(path, " .cpp .cc .cxx .hpp .hh .hxx "); }

/**
 * Remove the last part of a path, with the slashes before it.
 * @param path The path, changed: it is "." when nothing is left, and "/" at the root.
 */
static void remove_last_part(char* path) {
    size_t length = (size_t)(csg_util_get_file_name(path) - path);

    while (length > 1 && path[length - 1] == '/') {
        length--;
    }

    if (length == 0) {
        path[length++] = '.';
    }

    path[length] = '\0';
}

/**
 * Get the absolute path to a file, without link nor part "..". The last parts may not exist yet, but ".." cannot be one of
 * them, as nothing tells where it would lead.
 * @param path The path, not empty.
 * @return The path, to free, or NULL when nothing can be told.
 */
static char* resolve_path(const char* path) {
    char* existing = csg_util_copy_text(path, strlen(path));
    char* missing = csg_util_copy_text("", 0);
    char* folder = realpath(existing, NULL);
    char* resolved = NULL;

    while (folder == NULL && errno == ENOENT && strcmp(csg_util_get_file_name(existing), "..") != 0 && strcmp(existing, ".") != 0) {
        char* longer = csg_util_format_text("/%s%s", csg_util_get_file_name(existing), missing);
        free(missing);
        missing = longer;
        remove_last_part(existing);
        folder = realpath(existing, NULL);
    }

    if (folder != NULL) {
        resolved = csg_util_format_text("%s%s", strcmp(folder, "/") == 0 && *missing != '\0' ? "" : folder, missing);
    }

    free(folder);
    free(missing);
    free(existing);

    return resolved;
}

bool csg_paths_is_in_current_folder(const char* path) {
    char* folder = realpath(".", NULL);
    char* resolved = resolve_path(path);
    bool is_inside = *path != '/' && folder != NULL && resolved != NULL;

    if (is_inside && strcmp(folder, "/") != 0) {
        size_t length = strlen(folder);
        is_inside = strncmp(resolved, folder, length) == 0 && resolved[length] == '/';
    }

    free(folder);
    free(resolved);

    return is_inside;
}

bool csg_paths_is_same_file(const char* first, const char* second) {
    struct stat first_status;
    struct stat second_status;

    if (stat(first, &first_status) == 0 && stat(second, &second_status) == 0) {
        return first_status.st_dev == second_status.st_dev && first_status.st_ino == second_status.st_ino;
    }

    char* first_path = resolve_path(first);
    char* second_path = resolve_path(second);
    bool is_same = first_path != NULL && second_path != NULL ? strcmp(first_path, second_path) == 0 : strcmp(first, second) == 0;

    free(first_path);
    free(second_path);

    return is_same;
}
