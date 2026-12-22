/*
 * File: textFile.c
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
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

#include "textFile.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "util.h"

/**
 * Read everything that is left in an open file.
 * @param file The file, which receives the content.
 * @param stream The open file.
 * @return Whether it could be read.
 */
static bool readStream(TextFile* file, FILE* stream) {
    char block[4096];
    size_t length = 0;
    FILE* memory = open_memstream(&file->m_text, &file->m_size);

    if (memory == NULL) {
        return false;
    }

    while ((length = fread(block, 1, sizeof(block), stream)) > 0) {
        fwrite(block, 1, length, memory);
    }

    return fclose(memory) == 0 && !ferror(stream);
}

bool readTextFile(TextFile* file) {
    struct stat status;

    if (stat(file->m_path, &status) != 0) {
        if (errno != ENOENT) {
            printMessage("%s cannot be read: %s", file->m_path, strerror(errno));
            return false;
        }

        file->m_text = copyText("", 0);
        return true;
    }

    file->m_exists = true;
    FILE* stream = S_ISREG(status.st_mode) ? fopen(file->m_path, "r") : NULL;

    if (stream == NULL) {
        printMessage("%s cannot be read: %s", file->m_path, S_ISREG(status.st_mode) ? strerror(errno) : "it is not a file");
        return false;
    }

    bool isRead = readStream(file, stream);
    fclose(stream);

    if (!isRead) {
        printMessage("%s cannot be read", file->m_path);
    } else if (memchr(file->m_text, '\0', file->m_size) != NULL) {
        printMessage("%s is not a text in ASCII or UTF-8", file->m_path);
        isRead = false;
    }

    return isRead;
}

/**
 * Give a new file the permissions of the one it replaces, or those of any new file.
 * @param descriptor The new file, open.
 * @param path The path to the file it replaces.
 * @return Whether it was done.
 */
static bool setPermissions(int descriptor, const char* path) {
    struct stat status;

    if (stat(path, &status) == 0) {
        return fchmod(descriptor, status.st_mode & 07777) == 0;
    }

    mode_t mask = umask(0);
    umask(mask);

    return fchmod(descriptor, 0666 & ~mask) == 0;
}

/**
 * Write the new content of a file in a temporary file of the same folder. A link is followed, and stays a link.
 * @param file The file, which receives the path to the temporary one.
 * @return Whether it was written; if not, a message was printed.
 */
static bool writeTemporaryFile(TextFile* file) {
    char* target = file->m_exists ? realpath(file->m_path, NULL) : copyText(file->m_path, strlen(file->m_path));

    if (target == NULL || (file->m_exists && access(target, W_OK) != 0)) {
        printMessage("%s cannot be written: %s", file->m_path, strerror(errno));
        free(target);
        return false;
    }

    file->m_temporaryPath = formatText("%.*s.%s.XXXXXX", (int)(getFileName(target) - target), target, getFileName(target));
    free(target);

    int descriptor = mkstemp(file->m_temporaryPath);
    FILE* stream = descriptor >= 0 ? fdopen(descriptor, "w") : NULL;

    if (stream == NULL) {
        printMessage("%s cannot be written: %s", file->m_path, strerror(errno));
        free(file->m_temporaryPath);
        file->m_temporaryPath = NULL;
        return false;
    }

    bool isWritten = setPermissions(descriptor, file->m_path) && fwrite(file->m_newText, 1, file->m_newSize, stream) == file->m_newSize;
    isWritten = fflush(stream) == 0 && fsync(descriptor) == 0 && isWritten;
    isWritten = fclose(stream) == 0 && isWritten;

    if (!isWritten) {
        printMessage("%s cannot be written: %s", file->m_path, strerror(errno));
    }

    return isWritten;
}

/**
 * Put the temporary file in the place of the file.
 * @param file The file.
 * @return Whether it was done; if not, a message was printed.
 */
static bool replaceFile(TextFile* file) {
    char* target = file->m_exists ? realpath(file->m_path, NULL) : copyText(file->m_path, strlen(file->m_path));
    bool isReplaced = target != NULL && rename(file->m_temporaryPath, target) == 0;

    if (isReplaced) {
        free(file->m_temporaryPath);
        file->m_temporaryPath = NULL;
    } else {
        printMessage("%s cannot be written: %s", file->m_path, strerror(errno));
    }

    free(target);

    return isReplaced;
}

bool writeTextFiles(TextFile* files, size_t count) {
    bool isWritten = true;

    for (size_t i = 0; i < count && isWritten; i++) {
        isWritten = files[i].m_newText == NULL || writeTemporaryFile(&files[i]);
    }

    for (size_t i = 0; i < count && isWritten; i++) {
        isWritten = files[i].m_newText == NULL || replaceFile(&files[i]);
    }

    for (size_t i = 0; i < count; i++) {
        if (files[i].m_temporaryPath != NULL) {
            unlink(files[i].m_temporaryPath);
        }
    }

    return isWritten;
}

void freeTextFile(TextFile* file) {
    free(file->m_text);
    free(file->m_newText);
    free(file->m_temporaryPath);
    file->m_text = NULL;
    file->m_newText = NULL;
    file->m_temporaryPath = NULL;
}
