/*
 * File: tool_runner.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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

#include "cs_generate/tool_runner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define TEXT_COUNT 4
#define TEXT_SIZE 65536

static char folder[1024];
static char texts[TEXT_COUNT][TEXT_SIZE];
static int next_text = 0;

/**
 * Open a file of the folder of the test.
 * @param name The name of the file.
 * @param mode The mode of fopen.
 * @return The file, or NULL.
 */
static FILE* open_file(const char* name, const char* mode) {
    char path[2048];

    snprintf(path, sizeof(path), "%s/%s", folder, name);

    return fopen(path, mode);
}

void cs_tool_runner_open_folder(void) {
    snprintf(folder, sizeof(folder), "%s/tool_XXXXXX", CS_TEST_OUTPUT_DIR);

    if (mkdtemp(folder) == NULL) {
        abort();
    }

    strncat(folder, "/test", sizeof(folder) - strlen(folder) - 1);

    if (mkdir(folder, 0700) != 0) {
        abort();
    }
}

void cs_tool_runner_close_folder(void) {
    if (cs_tool_runner_run_command("chmod -R u+w . && rm -rf \"$(dirname \"$PWD\")\"") != 0) {
        abort();
    }
}

void cs_tool_runner_put_file(const char* name, const char* text) {
    FILE* file = open_file(name, "w");

    if (file == NULL || fputs(text, file) < 0 || fclose(file) != 0) {
        abort();
    }
}

const char* cs_tool_runner_get_file(const char* name) {
    FILE* file = open_file(name, "r");
    char* text = texts[next_text];

    if (file == NULL) {
        return NULL;
    }

    text[fread(text, 1, TEXT_SIZE - 1, file)] = '\0';
    fclose(file);
    next_text = (next_text + 1) % TEXT_COUNT;

    return text;
}

void cs_tool_runner_put_machine(const char* header, const char* source, const char* action, const char* in, const char* out) {
    char text[4096];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"%s\", \"%s\"], \"StateMachine\": {\"Variable\": {}, \"State\": {\"s\": {\"id\": 1, \"action\": \"%s\"}}, \"Transition\": {"
             "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"%s\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"%s\"}}}}}",
             header, source, action, in, out);
    cs_tool_runner_put_file("machine.json", text);
}

int cs_tool_runner_run_command(const char* command) {
    char line[8192];

    snprintf(line, sizeof(line), "cd \"%s\" && { %s; } >output 2>errors", folder, command);
    int status = system(line);

    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int cs_tool_runner_run_tool(const char* arguments) {
    char command[3072];

    snprintf(command, sizeof(command), "\"%s\" %s", CS_TOOL_PATH, arguments);

    return cs_tool_runner_run_command(command);
}
