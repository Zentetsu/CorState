/*
 * File: text_file.h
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

#ifndef CS_TEXT_FILE_H
#define CS_TEXT_FILE_H

#include <stdbool.h>
#include <stddef.h>

/* A header or a source of the user: what it contains, and what it will contain. */
typedef struct {
    const char* path;
    char* text; /* the content, never NULL once read; empty when the file does not exist */
    size_t size;
    size_t old_size; /* the size that was read, which text starts with: a guard is given to an empty header */
    bool exists;
    char* new_text; /* what to write, or NULL to leave the file as it is */
    size_t new_size;
    char* temporary_path; /* the new content, until it takes the place of the file */
    char* backup_path;    /* the old content, until every file is replaced */
    bool is_replaced;
} cs_text_file_t;

/**
 * Read a file of the user. A file that does not exist is not an error.
 * @param file The file, with its path only.
 * @return Whether the file can be used; if not, a message was printed.
 */
bool csg_text_file_read(cs_text_file_t* file);

/**
 * Write the new content of several files. Each is first written next to its file, and takes its place only once all of them
 * are complete. When one cannot be replaced, those already replaced get their old content back. So a failure leaves every file as
 * it was, unless a message says that one could not be put back.
 * A link stays a link. The permissions are kept, and also the owner and the group if the user may give them. The other names of
 * a file that has several (hard links) keep the old content, and its access lists are lost.
 * @param files The files.
 * @param count The number of files.
 * @return Whether they were written; if not, a message was printed.
 */
bool csg_text_file_write_files(cs_text_file_t* files, size_t count);

/**
 * Free the contents of a file.
 * @param file The file.
 */
void csg_text_file_free(cs_text_file_t* file);

#endif /* CS_TEXT_FILE_H */
