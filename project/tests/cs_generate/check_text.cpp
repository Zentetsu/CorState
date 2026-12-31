/*
 * File: checkText.cpp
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

#include <cstdio>
#include <string>

/* Defined by the source that the command wrote. */
extern std::string tricky;

/* The bytes of the variable tricky of generated_cpp.json: quotes, backslashes, trigraphs, control characters followed by a
 * digit, characters of several bytes. They are numbers, so that no rule about strings applies to them here. */
static const unsigned char expected[] = {0x22, 0x71, 0x75, 0x6F, 0x74, 0x65, 0x73, 0x22, 0x20, 0x27, 0x61, 0x6E, 0x64, 0x27, 0x20, 0x5C, 0x20, 0x62, 0x61, 0x63, 0x6B, 0x5C, 0x73, 0x6C, 0x61,
                                         0x73, 0x68, 0x20, 0x5C, 0x6E, 0x20, 0x3F, 0x3F, 0x2F, 0x20, 0x3F, 0x3F, 0x3D, 0x20, 0x3F, 0x3F, 0x29, 0x20, 0x25, 0x73, 0x20, 0x24, 0x28, 0x74, 0x6F,
                                         0x75, 0x63, 0x68, 0x20, 0x70, 0x77, 0x6E, 0x65, 0x64, 0x29, 0x20, 0x60, 0x69, 0x64, 0x60, 0x0A, 0x09, 0x0D, 0x01, 0x01, 0x37, 0x1F, 0x7F, 0x7F, 0x30,
                                         0x20, 0xC3, 0xA9, 0x20, 0xE2, 0x98, 0x83, 0x20, 0xF0, 0x9F, 0xA4, 0x96, 0x20, 0x2A, 0x2F, 0x20, 0x2F, 0x2F, 0x20, 0x65, 0x6E, 0x64};

/**
 * Compare a text of a machine file, once written by generateStateMachine and compiled, with the bytes it had.
 * @return 0 when they are the same.
 */
int main(void) {
    std::string wanted(expected, expected + sizeof(expected));

    std::printf("%zu bytes for %zu: %s\n", tricky.size(), wanted.size(), tricky.c_str());

    return tricky == wanted ? 0 : 1;
}
