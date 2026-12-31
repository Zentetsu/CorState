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

        if (lstat(file->m_path, &status) == 0) {
            printMessage("%s is a link to a file that does not exist", file->m_path);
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
    file->m_oldSize = file->m_size;

    if (!isRead) {
        printMessage("%s cannot be read", file->m_path);
    } else if (memchr(file->m_text, '\0', file->m_size) != NULL) {
        printMessage("%s is not a text in ASCII or UTF-8", file->m_path);
        isRead = false;
    }

    return isRead;
}

/**
 * Give a new file the owner, the group and the permissions of the one it replaces, or those of any new file. Only root can give
 * a file to somebody else: otherwise the new file belongs to the user, and is no more run as its old owner.
 * @param descriptor The new file, open.
 * @param path The path to the file it replaces.
 * @return Whether it was done.
 */
static bool setPermissions(int descriptor, const char* path) {
    struct stat status;

    if (stat(path, &status) == 0) {
        bool isOwnerKept = fchown(descriptor, status.st_uid, status.st_gid) == 0;
        return fchmod(descriptor, status.st_mode & (isOwnerKept ? 07777 : 0777)) == 0;
    }

    mode_t mask = umask(0);
    umask(mask);

    return fchmod(descriptor, 0666 & ~mask) == 0;
}

/**
 * Get the path where a file is really written: a link is followed, so that it stays a link.
 * @param file The file.
 * @return The path, to free, or NULL.
 */
static char* getTarget(const TextFile* file) { return file->m_exists ? realpath(file->m_path, NULL) : copyText(file->m_path, strlen(file->m_path)); }

/**
 * Write a content in a temporary file, in the folder of a file and with its permissions.
 * @param file The file.
 * @param text The content.
 * @param size The size of the content.
 * @return The path to the temporary file, to free, or NULL after a message.
 */
static char* writeTemporaryFile(const TextFile* file, const char* text, size_t size) {
    char* target = getTarget(file);

    if (target == NULL || (file->m_exists && access(target, W_OK) != 0)) {
        printMessage("%s cannot be written: %s", file->m_path, strerror(errno));
        free(target);
        return NULL;
    }

    char* path = formatText("%.*s.%s.XXXXXX", (int)(getFileName(target) - target), target, getFileName(target));
    int descriptor = mkstemp(path);
    FILE* stream = descriptor >= 0 ? fdopen(descriptor, "w") : NULL;
    bool isWritten = stream != NULL;

    free(target);

    if (isWritten) {
        isWritten = setPermissions(descriptor, file->m_path) && fwrite(text, 1, size, stream) == size;
        isWritten = fflush(stream) == 0 && fsync(descriptor) == 0 && isWritten;
        isWritten = fclose(stream) == 0 && isWritten;
    }

    if (isWritten) {
        return path;
    }

    printMessage("%s cannot be written: %s", file->m_path, strerror(errno));

    if (descriptor >= 0) {
        unlink(path);
    }

    free(path);

    return NULL;
}

/**
 * Write the new content of a file in a temporary one, and its old content in another one if it has to be put back later.
 * @param file The file, which receives the paths.
 * @param isBackupNeeded Whether another file is replaced after this one.
 * @return Whether they were written; if not, a message was printed.
 */
static bool prepareFile(TextFile* file, bool isBackupNeeded) {
    file->m_temporaryPath = writeTemporaryFile(file, file->m_newText, file->m_newSize);

    if (file->m_temporaryPath != NULL && file->m_exists && isBackupNeeded) {
        file->m_backupPath = writeTemporaryFile(file, file->m_text, file->m_oldSize);
        return file->m_backupPath != NULL;
    }

    return file->m_temporaryPath != NULL;
}

/**
 * Put the temporary file in the place of the file.
 * @param file The file.
 * @return Whether it was done; if not, a message was printed.
 */
static bool replaceFile(TextFile* file) {
    char* target = getTarget(file);
    file->m_isReplaced = target != NULL && rename(file->m_temporaryPath, target) == 0;

    if (file->m_isReplaced) {
        free(file->m_temporaryPath);
        file->m_temporaryPath = NULL;
    } else {
        printMessage("%s cannot be written: %s", file->m_path, strerror(errno));
    }

    free(target);

    return file->m_isReplaced;
}

/**
 * Put back the old content of a file that was replaced, or remove it when it did not exist.
 * @param file The file.
 */
static void restoreFile(TextFile* file) {
    char* target = getTarget(file);
    bool isRestored = target != NULL && (file->m_exists ? rename(file->m_backupPath, target) : unlink(target)) == 0;

    if (!isRestored && file->m_exists) {
        printMessage("%s has already changed, and cannot be put back: %s. Its old content is in %s", file->m_path, strerror(errno), file->m_backupPath);
    } else if (!isRestored) {
        printMessage("%s was already created, and cannot be removed: %s", file->m_path, strerror(errno));
    }

    free(file->m_backupPath);
    file->m_backupPath = NULL;
    free(target);
}

bool writeTextFiles(TextFile* files, size_t count) {
    bool isWritten = true;

    for (size_t i = 0; i < count && isWritten; i++) {
        isWritten = files[i].m_newText == NULL || prepareFile(&files[i], i + 1 < count);
    }

    for (size_t i = 0; i < count && isWritten; i++) {
        isWritten = files[i].m_newText == NULL || replaceFile(&files[i]);
    }

    for (size_t i = 0; i < count; i++) {
        if (files[i].m_isReplaced && !isWritten) {
            restoreFile(&files[i]);
        }
        if (files[i].m_temporaryPath != NULL) {
            unlink(files[i].m_temporaryPath);
        }
        if (files[i].m_backupPath != NULL) {
            unlink(files[i].m_backupPath);
        }
    }

    return isWritten;
}

void freeTextFile(TextFile* file) {
    free(file->m_text);
    free(file->m_newText);
    free(file->m_temporaryPath);
    free(file->m_backupPath);
    file->m_text = NULL;
    file->m_newText = NULL;
    file->m_temporaryPath = NULL;
    file->m_backupPath = NULL;
}
