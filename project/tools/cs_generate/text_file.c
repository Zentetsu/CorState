/*
 * File: text_file.c
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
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

#include "text_file.h"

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
static bool read_stream(cs_text_file_t* file, FILE* stream) {
    char block[4096];
    size_t length = 0;
    FILE* memory = open_memstream(&file->text, &file->size);

    if (memory == NULL) {
        return false;
    }

    while ((length = fread(block, 1, sizeof(block), stream)) > 0) {
        fwrite(block, 1, length, memory);
    }

    return fclose(memory) == 0 && !ferror(stream);
}

bool csg_text_file_read(cs_text_file_t* file) {
    struct stat status;

    if (stat(file->path, &status) != 0) {
        if (errno != ENOENT) {
            csg_util_print_message("%s cannot be read: %s", file->path, strerror(errno));
            return false;
        }

        if (lstat(file->path, &status) == 0) {
            csg_util_print_message("%s is a link to a file that does not exist", file->path);
            return false;
        }

        file->text = csg_util_copy_text("", 0);
        return true;
    }

    file->exists = true;
    FILE* stream = S_ISREG(status.st_mode) ? fopen(file->path, "r") : NULL;

    if (stream == NULL) {
        csg_util_print_message("%s cannot be read: %s", file->path, S_ISREG(status.st_mode) ? strerror(errno) : "it is not a file");
        return false;
    }

    bool is_read = read_stream(file, stream);
    fclose(stream);
    file->old_size = file->size;

    if (!is_read) {
        csg_util_print_message("%s cannot be read", file->path);
    } else if (memchr(file->text, '\0', file->size) != NULL) {
        csg_util_print_message("%s is not a text in ASCII or UTF-8", file->path);
        is_read = false;
    }

    return is_read;
}

/**
 * Give a new file the owner, the group and the permissions of the one it replaces, or those of any new file. Only root can give
 * a file to somebody else: otherwise the new file belongs to the user, and is no more run as its old owner.
 * @param descriptor The new file, open.
 * @param path The path to the file it replaces.
 * @return Whether it was done.
 */
static bool set_permissions(int descriptor, const char* path) {
    struct stat status;

    if (stat(path, &status) == 0) {
        bool is_owner_kept = fchown(descriptor, status.st_uid, status.st_gid) == 0;
        return fchmod(descriptor, status.st_mode & (is_owner_kept ? 07777 : 0777)) == 0;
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
static char* get_target(const cs_text_file_t* file) { return file->exists ? realpath(file->path, NULL) : csg_util_copy_text(file->path, strlen(file->path)); }

/**
 * Write a content in a temporary file, in the folder of a file and with its permissions.
 * @param file The file.
 * @param text The content.
 * @param size The size of the content.
 * @return The path to the temporary file, to free, or NULL after a message.
 */
static char* write_temporary_file(const cs_text_file_t* file, const char* text, size_t size) {
    char* target = get_target(file);

    if (target == NULL || (file->exists && access(target, W_OK) != 0)) {
        csg_util_print_message("%s cannot be written: %s", file->path, strerror(errno));
        free(target);
        return NULL;
    }

    char* path = csg_util_format_text("%.*s.%s.XXXXXX", (int)(csg_util_get_file_name(target) - target), target, csg_util_get_file_name(target));
    int descriptor = mkstemp(path);
    FILE* stream = descriptor >= 0 ? fdopen(descriptor, "w") : NULL;
    bool is_written = stream != NULL;

    free(target);

    if (is_written) {
        is_written = set_permissions(descriptor, file->path) && fwrite(text, 1, size, stream) == size;
        is_written = fflush(stream) == 0 && fsync(descriptor) == 0 && is_written;
        is_written = fclose(stream) == 0 && is_written;
    }

    if (is_written) {
        return path;
    }

    csg_util_print_message("%s cannot be written: %s", file->path, strerror(errno));

    if (descriptor >= 0) {
        unlink(path);
    }

    free(path);

    return NULL;
}

/**
 * Write the new content of a file in a temporary one, and its old content in another one if it has to be put back later.
 * @param file The file, which receives the paths.
 * @param is_backup_needed Whether another file is replaced after this one.
 * @return Whether they were written; if not, a message was printed.
 */
static bool prepare_file(cs_text_file_t* file, bool is_backup_needed) {
    file->temporary_path = write_temporary_file(file, file->new_text, file->new_size);

    if (file->temporary_path != NULL && file->exists && is_backup_needed) {
        file->backup_path = write_temporary_file(file, file->text, file->old_size);
        return file->backup_path != NULL;
    }

    return file->temporary_path != NULL;
}

/**
 * Put the temporary file in the place of the file.
 * @param file The file.
 * @return Whether it was done; if not, a message was printed.
 */
static bool replace_file(cs_text_file_t* file) {
    char* target = get_target(file);
    file->is_replaced = target != NULL && rename(file->temporary_path, target) == 0;

    if (file->is_replaced) {
        free(file->temporary_path);
        file->temporary_path = NULL;
    } else {
        csg_util_print_message("%s cannot be written: %s", file->path, strerror(errno));
    }

    free(target);

    return file->is_replaced;
}

/**
 * Put back the old content of a file that was replaced, or remove it when it did not exist.
 * @param file The file.
 */
static void restore_file(cs_text_file_t* file) {
    char* target = get_target(file);
    bool is_restored = target != NULL && (file->exists ? rename(file->backup_path, target) : unlink(target)) == 0;

    if (!is_restored && file->exists) {
        csg_util_print_message("%s has already changed, and cannot be put back: %s. Its old content is in %s", file->path, strerror(errno), file->backup_path);
    } else if (!is_restored) {
        csg_util_print_message("%s was already created, and cannot be removed: %s", file->path, strerror(errno));
    }

    free(file->backup_path);
    file->backup_path = NULL;
    free(target);
}

bool csg_text_file_write_files(cs_text_file_t* files, size_t count) {
    bool is_written = true;

    for (size_t i = 0; i < count && is_written; i++) {
        is_written = files[i].new_text == NULL || prepare_file(&files[i], i + 1 < count);
    }

    for (size_t i = 0; i < count && is_written; i++) {
        is_written = files[i].new_text == NULL || replace_file(&files[i]);
    }

    for (size_t i = 0; i < count; i++) {
        if (files[i].is_replaced && !is_written) {
            restore_file(&files[i]);
        }
        if (files[i].temporary_path != NULL) {
            unlink(files[i].temporary_path);
        }
        if (files[i].backup_path != NULL) {
            unlink(files[i].backup_path);
        }
    }

    return is_written;
}

void csg_text_file_free(cs_text_file_t* file) {
    free(file->text);
    free(file->new_text);
    free(file->temporary_path);
    free(file->backup_path);
    file->text = NULL;
    file->new_text = NULL;
    file->temporary_path = NULL;
    file->backup_path = NULL;
}
