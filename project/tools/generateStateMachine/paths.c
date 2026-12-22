/*
 * File: paths.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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
static bool hasExtension(const char* path, const char* extensions) {
    const char* extension = strrchr(getFileName(path), '.');
    char* wanted = formatText(" %s ", extension != NULL ? extension : ".");
    bool isFound = strstr(extensions, wanted) != NULL;

    free(wanted);

    return isFound;
}

bool hasCodeExtension(const char* path, bool isHeader) { return hasExtension(path, isHeader ? " .h .hpp .hh .hxx " : " .c .cpp .cc .cxx "); }

bool isCppPath(const char* path) { return hasExtension(path, " .cpp .cc .cxx .hpp .hh .hxx "); }

/**
 * Remove the last part of a path, with the slashes before it.
 * @param path The path, changed: it is "." when nothing is left, and "/" at the root.
 */
static void removeLastPart(char* path) {
    size_t length = (size_t)(getFileName(path) - path);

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
static char* resolvePath(const char* path) {
    char* existing = copyText(path, strlen(path));
    char* missing = copyText("", 0);
    char* folder = realpath(existing, NULL);
    char* resolved = NULL;

    while (folder == NULL && errno == ENOENT && strcmp(getFileName(existing), "..") != 0 && strcmp(existing, ".") != 0) {
        char* longer = formatText("/%s%s", getFileName(existing), missing);
        free(missing);
        missing = longer;
        removeLastPart(existing);
        folder = realpath(existing, NULL);
    }

    if (folder != NULL) {
        resolved = formatText("%s%s", strcmp(folder, "/") == 0 && *missing != '\0' ? "" : folder, missing);
    }

    free(folder);
    free(missing);
    free(existing);

    return resolved;
}

bool isInCurrentFolder(const char* path) {
    char* folder = realpath(".", NULL);
    char* resolved = resolvePath(path);
    bool isInside = *path != '/' && folder != NULL && resolved != NULL;

    if (isInside && strcmp(folder, "/") != 0) {
        size_t length = strlen(folder);
        isInside = strncmp(resolved, folder, length) == 0 && resolved[length] == '/';
    }

    free(folder);
    free(resolved);

    return isInside;
}

bool isSameFile(const char* first, const char* second) {
    struct stat firstStatus;
    struct stat secondStatus;

    if (stat(first, &firstStatus) == 0 && stat(second, &secondStatus) == 0) {
        return firstStatus.st_dev == secondStatus.st_dev && firstStatus.st_ino == secondStatus.st_ino;
    }

    char* firstPath = resolvePath(first);
    char* secondPath = resolvePath(second);
    bool isSame = firstPath != NULL && secondPath != NULL ? strcmp(firstPath, secondPath) == 0 : strcmp(first, second) == 0;

    free(firstPath);
    free(secondPath);

    return isSame;
}
