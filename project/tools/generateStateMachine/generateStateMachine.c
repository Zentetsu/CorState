/*
 * File: generateStateMachine.c
 * Created Date: Wednesday, December 18th 2024, 8:22:16 pm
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

#include "generateStateMachine.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int checkJSONIntegrity(cJSON* parsedJson) {
    cJSON* val;
    cJSON* smMain;
    if ((smMain = cJSON_GetObjectItemCaseSensitive(parsedJson, "SM")) == NULL) {
        perror("StateMachine JSON file is not well formatted.\n");

        return 1;
    }

    cJSON* smPath;
    cJSON* smDetails;
    if (((smPath = cJSON_GetObjectItemCaseSensitive(smMain, "path")) == NULL) || ((smDetails = cJSON_GetObjectItemCaseSensitive(smMain, "StateMachine")) == NULL)) {
        perror("path and/or StateMachine are not in JSON file.\n");

        return 1;
    }

    if (!cJSON_IsArray(smPath)) {
        perror("Path is not an array in JSON file.\n");

        return 1;
    }

    int arrayLen = cJSON_GetArraySize(smPath);
    if (arrayLen != 2 || !cJSON_IsString(cJSON_GetArrayItem(smPath, 0)) || !cJSON_IsString(cJSON_GetArrayItem(smPath, 1))) {
        perror("Path are not correctly defined.\n");

        return 1;
    }

    cJSON* smStates;
    cJSON* smTransitions;
    if (!cJSON_HasObjectItem(smDetails, "Variable") || ((smStates = cJSON_GetObjectItemCaseSensitive(smDetails, "State")) == NULL) ||
        ((smTransitions = cJSON_GetObjectItemCaseSensitive(smDetails, "Transition")) == NULL)) {
        perror("Variable, State and/or Transition are not in JSON file.\n");

        return 1;
    }

    {
        cJSON_ArrayForEach(val, smStates) {
            if (!cJSON_HasObjectItem(val, "id") || !cJSON_IsString(cJSON_GetObjectItemCaseSensitive(val, "action"))) {
                perror("id and/or action are not in JSON file.\n");

                return 1;
            }
        }
    }

    {
        int check = 0;
        cJSON_ArrayForEach(val, smTransitions) {
            if (strcmp(val->string, "in") == 0 || strcmp(val->string, "out") == 0) {
                check++;
            }

            if (!cJSON_HasObjectItem(val, "id_in") || !cJSON_HasObjectItem(val, "id_out") || !cJSON_IsString(cJSON_GetObjectItemCaseSensitive(val, "evaluation"))) {
                perror("id_in, id_out and/or evaluation are not in JSON file.\n");

                return 1;
            }
        }

        if (check != 2) {
            perror("in and/or out values of Transition are not in JSON file.\n");

            return 1;
        }
    }

    return 0;
}

int generateStateMachineStructure(cJSON* parsedJson) {
    cJSON* smMain = cJSON_GetObjectItemCaseSensitive(parsedJson, "SM");
    cJSON* smPath = cJSON_GetObjectItemCaseSensitive(smMain, "path");
    cJSON* smDetails = cJSON_GetObjectItemCaseSensitive(smMain, "StateMachine");

    cJSON* pathHeader = cJSON_GetArrayItem(smPath, 0);
    cJSON* pathSource = cJSON_GetArrayItem(smPath, 1);

    if (createFile(pathHeader->valuestring, smDetails, 0)) {
        return 1;
    }

    if (createFile(pathSource->valuestring, smDetails, 1)) {
        return 1;
    }

    return 0;
}

int createFile(char* filename, cJSON* smDetails, int type) {
    FILE* file = fopen(filename, "r");
    if (file == NULL) {
        file = fopen(filename, "w+");
        if (file == NULL) {
            perror("Error creating file.\n");

            return 1;
        }
    } else {
        file = freopen(filename, "r+", file);
        if (file == NULL) {
            perror("Error opening file.\n");

            return 1;
        }
    }

    cJSON* smStates = cJSON_GetObjectItemCaseSensitive(smDetails, "State");
    cJSON* smTransitions = cJSON_GetObjectItemCaseSensitive(smDetails, "Transition");
    cJSON* val;
    char* end = (type == 0) ? ";" : " {}";

    char* name = (char*)malloc(sizeof(char) * strlen(filename));
    getName(name, filename);

    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (fileSize == 0) {
        if (type == 0) {
            fprintf(file, "#ifndef %s\n", name);
            fprintf(file, "#define %s\n\n", name);
        } else {
            fprintf(file, "#include <PATH_TO_HEADER>\n\n");
        }

        {
            fprintf(file, "/* STATE DEFINITION */\n");
            cJSON_ArrayForEach(val, smStates) {
                char* stateName = cJSON_GetObjectItemCaseSensitive(val, "action")->valuestring;
                fprintf(file, "void %s()%s\n\n", stateName, end);
            }
        }

        {
            fprintf(file, "/* TRANSITION DEFINITION */\n");
            cJSON_ArrayForEach(val, smTransitions) {
                char* transitionName = cJSON_GetObjectItemCaseSensitive(val, "evaluation")->valuestring;
                fprintf(file, "int %s()%s\n\n", transitionName, end);
            }
        }

        if (type == 0) {
            fprintf(file, "#endif\n");
        }
        fclose(file);
    } else {
        FILE* tempFile = fopen("TEMP_GSM", "w+");

        if (tempFile == NULL) {
            perror("Error creating file.\n");

            return 1;
        }
        if (checkIn(file, tempFile, smStates, "action", type)) {
            return 1;
        }
        if (checkIn(file, tempFile, smTransitions, "evaluation", type)) {
            return 1;
        }

        fclose(tempFile);
        fclose(file);

        remove(filename);
        rename("TEMP_GSM", filename);
    }

    return 0;
}

int checkIn(FILE* file, FILE* tempFile, cJSON* smParts, const char* subKey, int type) {
    cJSON* val;
    char line[256];

    char writing = 0;
    char check = 0;
    char error = (type == 0) ? 3 : 0;

    cJSON_ArrayForEach(val, smParts) {
        char* partName = cJSON_GetObjectItemCaseSensitive(val, subKey)->valuestring;

        fseek(file, 0, SEEK_SET);
        char found = 0;
        while (fgets(line, sizeof(line), file)) {
            if (strstr(line, "/* TRANSITION DEFINITION */") && (writing != 2)) {
                writing = 1;
            }

            if (strstr(line, "#endif") && (type == 0) && (check == 0)) {
                writing = 2;
                error--;
            }
            if (strstr(line, "#ifndef") && (type == 0) && (check == 0)) {
                error--;
            }
            if (strstr(line, "#define") && (type == 0) && (check == 0)) {
                error--;
            }

            if (strstr(line, partName)) {
                found = 1;
            }

            if (((writing == 0) && (strcmp(subKey, "action") == 0)) || ((writing == 1) && (strcmp(subKey, "evaluation") == 0))) {
                fprintf(tempFile, "%s", line);
            }
        }

        if (error != 0) {
            perror("Error writing file.\n");

            return 1;
        }

        check = 1;

        writing = 2;

        if (found == 0) {
            fprintf(tempFile, "%s %s()%s\n", (strcmp(subKey, "action") == 0) ? "void" : "int", partName, type == 0 ? ";" : " {}");
        }
    }

    if ((type == 0) && (strcmp(subKey, "evaluation") == 0)) {
        fprintf(tempFile, "#endif\n");
    }

    return 0;
}

void getName(char* name, const char* path) {
    const char* p = path + strlen(path);

    while (p >= path && *p != '\\' && *p != '/') {
        p--;
    }

    strcpy(name, p + 1);

    for (char* c = name; *c; ++c) {
        if (*c == '.') {
            *c = '_';
        } else if (islower(*c)) {
            *c = toupper(*c);
        }
    }
}

int loadJSONFile(const void* filename) {
    FILE* file = fopen(filename, "r");

    fseek(file, 0, SEEK_END);
    long filesize = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* content = (char*)malloc(filesize + 1);
    fread(content, 1, filesize, file);
    content[filesize] = '\0';

    fclose(file);

    cJSON* parsedJson = cJSON_Parse(content);
    free(content);

    if (parsedJson == NULL) {
        printf("Error parsing JSON\n");

        return 1;
    }

    if (checkJSONIntegrity(parsedJson)) {
        return 1;
    }

    if (generateStateMachineStructure(parsedJson)) {
        return 1;
    }

    cJSON_Delete(parsedJson);

    return 0;
}
