/*
 * File: label.h
 * Created Date: Friday, December 25th 2026, 1:04:27 pm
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

#ifndef CS_LABEL_H
#define CS_LABEL_H

#include <stdbool.h>
#include <stddef.h>

#include "scanner.h"

/**
 * Check whether a line of the preprocessor defines a macro.
 * @param directive The line.
 * @param name The name of the macro.
 * @return Whether it does.
 */
bool csg_label_is_defining(const cs_directive_t* directive, const char* name);

/**
 * Check whether a label can be a symbol. A name in it has each of the texts that the files define for it. One that they do not define, or
 * not always as a text, also stands for nothing or for the underscore of macOS. A call does too, and each of its arguments may follow it or not.
 * @param scans The files.
 * @param count Their number.
 * @param label The label, as csg_scanner_scan_text gives it.
 * @param symbol The symbol.
 * @return Whether it can.
 */
bool csg_label_can_be_symbol(const cs_scan_t* scans, size_t count, const char* label, const char* symbol);

/**
 * Check whether a label only has names that the files do not define as a text, or only as empty ones, so that it gives no symbol that is known.
 * @param scans The files.
 * @param count Their number.
 * @param label The label, as csg_scanner_scan_text gives it.
 * @return Whether it does.
 */
bool csg_label_is_unknown(const cs_scan_t* scans, size_t count, const char* label);

#endif /* CS_LABEL_H */
