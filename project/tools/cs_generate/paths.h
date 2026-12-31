/*
 * File: paths.h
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

#ifndef CS_PATHS_H
#define CS_PATHS_H

#include <stdbool.h>

/**
 * Check whether a path ends as a C or C++ header or source does. Nothing else is ever read or written.
 * @param path The path.
 * @param is_header Whether to accept a header, or a source.
 * @return Whether it does.
 */
bool csg_paths_has_code_extension(const char* path, bool is_header);

/**
 * Check whether a path ends as a C++ header or source does.
 * @param path The path.
 * @return Whether it is C++.
 */
bool csg_paths_is_cpp_path(const char* path);

/**
 * Check whether a path stays in the current folder or below it, once its parts ".." and its links are followed. An absolute
 * path never does. The file does not have to exist.
 * @param path The path.
 * @return Whether it does.
 */
bool csg_paths_is_in_current_folder(const char* path);

/**
 * Check whether two paths lead to the same file: written in two ways, through a link, or by two names of one file.
 * @param first The first path.
 * @param second The second path.
 * @return Whether they do.
 */
bool csg_paths_is_same_file(const char* first, const char* second);

#endif /* CS_PATHS_H */
