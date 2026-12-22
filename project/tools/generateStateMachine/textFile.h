/*
 * File: textFile.h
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

#ifndef TEXT_FILE_H
#define TEXT_FILE_H

#include <stdbool.h>
#include <stddef.h>

/* A header or a source of the user: what it contains, and what it will contain. */
typedef struct TextFile {
    const char* m_path;
    char* m_text; /* the content, never NULL once read; empty when the file does not exist */
    size_t m_size;
    size_t m_oldSize; /* the size that was read, which m_text starts with: a guard is given to an empty header */
    bool m_exists;
    char* m_newText; /* what to write, or NULL to leave the file as it is */
    size_t m_newSize;
    char* m_temporaryPath; /* the new content, until it takes the place of the file */
    char* m_backupPath;    /* the old content, until every file is replaced */
    bool m_isReplaced;
} TextFile;

/**
 * Read a file of the user. A file that does not exist is not an error.
 * @param file The file, with its path only.
 * @return Whether the file can be used; if not, a message was printed.
 */
bool readTextFile(TextFile* file);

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
bool writeTextFiles(TextFile* files, size_t count);

/**
 * Free the contents of a file.
 * @param file The file.
 */
void freeTextFile(TextFile* file);

#endif /* TEXT_FILE_H */
