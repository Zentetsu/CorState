/*
 * File: generateStateMachine.h
 * Created Date: Thursday, December 26th 2024, 6:19:44 pm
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
 * Copyright (c) 2024 Zentetsu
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

#ifndef GENERATE_STATE_MACHINE_H
#define GENERATE_STATE_MACHINE_H

#include <stdio.h>

#include "vendor/cjson/cJSON.h"

/**
 * Check that a JSON file holds everything the generation needs.
 * @param parsedJson The content of the file.
 * @return 0, or 1 when something is missing.
 */
int checkJSONIntegrity(cJSON* parsedJson);

/**
 * Write the missing functions of a machine into its header and into its source.
 * @param parsedJson The content of the JSON file, already checked.
 * @return 0, or 1 when a file cannot be written.
 */
int generateStateMachineStructure(cJSON* parsedJson);

/**
 * Create a header or a source with the functions of a machine, or complete it when it exists.
 * @param filename The path to the file to write.
 * @param smDetails The description of the machine.
 * @param type 0 for the header, 1 for the source.
 * @return 0, or 1 when the file cannot be written.
 */
int createFile(char* filename, cJSON* smDetails, int type);

/**
 * Get the include guard of a header: its file name in capitals.
 * @param name The guard.
 * @param path The path to the header.
 */
void getName(char* name, const char* path);

/**
 * Copy one part of an existing file, and add the functions it does not have.
 * @param file The existing file.
 * @param tempFile The copy.
 * @param smParts The states or the transitions of the machine.
 * @param subKey The key that holds the name of the function: "action" or "evaluation".
 * @param type 0 for the header, 1 for the source.
 * @return 0, or 1 when the existing file does not have the expected structure.
 */
int checkIn(FILE* file, FILE* tempFile, cJSON* smParts, const char* subKey, int type);

/**
 * Generate the missing functions of the machine described in a JSON file.
 * @param filename The path to the JSON file.
 * @return 0, or 1 on an error.
 */
int loadJSONFile(const void* filename);

#endif /* GENERATE_STATE_MACHINE_H */
