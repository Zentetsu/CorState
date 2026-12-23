/*
 * File: test_textFile.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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

/* For mkdtemp and nftw. */
#define _XOPEN_SOURCE 700

#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "textFile.h"
#include "unity.h"

/* This program is compiled with rename replaced by testRename (project/tests/CMakeLists.txt), so stdio.h declares the latter.
 * testRename itself needs the real one. */
#undef rename
extern int rename(const char* from, const char* to);

static char folder[1024];
static TextFile files[3];
static int renameCount = 0;
static int firstFailure = 0; /* the first call to rename that fails */
static int lastFailure = 0;

/**
 * Take the place of rename, and fail when the test wants it.
 * @param from The file to move.
 * @param to Its new path.
 * @return 0, or -1.
 */
int testRename(const char* from, const char* to) {
    renameCount++;

    if (renameCount >= firstFailure && renameCount <= lastFailure) {
        errno = EPERM;
        return -1;
    }

    return rename(from, to);
}

/**
 * Create a folder before each test.
 */
void setUp(void) {
    snprintf(folder, sizeof(folder), "%s/text_XXXXXX", CS_TEST_OUTPUT_DIR);
    TEST_ASSERT_NOT_NULL(mkdtemp(folder));
    TEST_ASSERT_EQUAL_INT(0, chdir(folder));
    memset(files, 0, sizeof(files));
    files[0].m_path = "robot.h";
    files[1].m_path = "robot.c";
    files[2].m_path = "camera.c";
    renameCount = 0;
}

/**
 * Remove a file or an empty folder, for nftw.
 * @param path The path.
 * @param status Not used.
 * @param type Not used.
 * @param place Not used.
 * @return 0 to go on.
 */
static int removeEntry(const char* path, const struct stat* status, int type, struct FTW* place) { return remove(path); }

/**
 * Remove the folder after each test.
 */
void tearDown(void) {
    freeTextFile(&files[0]);
    freeTextFile(&files[1]);
    freeTextFile(&files[2]);
    TEST_ASSERT_EQUAL_INT(0, chdir(".."));
    nftw(folder, removeEntry, 8, FTW_DEPTH | FTW_PHYS);
}

/**
 * Write a file with its permissions.
 * @param path The path.
 * @param text The content.
 * @param mode The permissions.
 */
static void putText(const char* path, const char* text, mode_t mode) {
    FILE* stream = fopen(path, "w");

    TEST_ASSERT_NOT_NULL(stream);
    fputs(text, stream);
    fclose(stream);
    chmod(path, mode);
}

/**
 * Check the content and the permissions of a file.
 * @param path The path.
 * @param text The content expected.
 * @param mode The permissions expected.
 */
static void assertText(const char* path, const char* text, mode_t mode) {
    char content[256] = "";
    struct stat status;
    FILE* stream = fopen(path, "r");

    TEST_ASSERT_NOT_NULL_MESSAGE(stream, path);
    content[fread(content, 1, sizeof(content) - 1, stream)] = '\0';
    fclose(stream);
    TEST_ASSERT_EQUAL_STRING(text, content);
    TEST_ASSERT_EQUAL_INT(0, stat(path, &status));
    TEST_ASSERT_EQUAL_HEX(mode, status.st_mode & 07777);
}

/**
 * Count the files of the folder.
 * @return Their number, hidden ones included.
 */
static int countFiles(void) {
    FILE* list = popen("ls -A | wc -l", "r");
    int count = -1;

    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_EQUAL_INT(1, fscanf(list, "%d", &count));
    pclose(list);

    return count;
}

/**
 * Read the first files, and write new contents while some calls to rename fail.
 * @param count The number of files.
 * @param first The first call that fails, or 0.
 * @param last The last one.
 * @return Whether they were written.
 */
static bool writeFiles(int count, int first, int last) {
    firstFailure = first;
    lastFailure = last;

    for (int i = 0; i < count; i++) {
        TEST_ASSERT_TRUE(readTextFile(&files[i]));
        files[i].m_newText = strdup(i == 0 ? "new header" : "new source");
        files[i].m_newSize = strlen(files[i].m_newText);
    }

    return writeTextFiles(files, (size_t)count);
}

/**
 * Both files are replaced, with their permissions, and no temporary file is left.
 */
static void testBothReplaced(void) {
    putText("robot.h", "old header", 0640);
    putText("robot.c", "old source", 0604);
    TEST_ASSERT_TRUE(writeFiles(2, 0, 0));
    assertText("robot.h", "new header", 0640);
    assertText("robot.c", "new source", 0604);
    TEST_ASSERT_EQUAL_INT(2, countFiles());
}

/**
 * When the source cannot be replaced, the header that was already replaced gets its old content back.
 */
static void testSecondFails(void) {
    putText("robot.h", "old header", 0640);
    putText("robot.c", "old source", 0604);
    TEST_ASSERT_FALSE(writeFiles(2, 2, 2));
    TEST_ASSERT_EQUAL_INT(3, renameCount);
    assertText("robot.h", "old header", 0640);
    assertText("robot.c", "old source", 0604);
    TEST_ASSERT_EQUAL_INT(2, countFiles());
}

/**
 * When the last file cannot be replaced, all those before it get their old content back.
 */
static void testThirdFails(void) {
    putText("robot.h", "old header", 0640);
    putText("robot.c", "old source", 0604);
    putText("camera.c", "old camera", 0600);
    TEST_ASSERT_FALSE(writeFiles(3, 3, 3));
    TEST_ASSERT_EQUAL_INT(5, renameCount);
    assertText("robot.h", "old header", 0640);
    assertText("robot.c", "old source", 0604);
    assertText("camera.c", "old camera", 0600);
    TEST_ASSERT_EQUAL_INT(3, countFiles());
}

/**
 * A header that did not exist is removed when the source cannot be replaced, and one that was empty is empty again.
 */
static void testSecondFailsAfterNew(void) {
    putText("robot.c", "old source", 0604);
    TEST_ASSERT_FALSE(writeFiles(2, 2, 2));
    TEST_ASSERT_NOT_EQUAL(0, access("robot.h", F_OK));
    TEST_ASSERT_EQUAL_INT(1, countFiles());

    tearDown();
    setUp();
    putText("robot.h", "", 0640);
    TEST_ASSERT_FALSE(writeFiles(2, 2, 2));
    assertText("robot.h", "", 0640);
    TEST_ASSERT_EQUAL_INT(1, countFiles());
}

/**
 * When nothing works any more, the old content is kept in a file of its own, which the message names.
 */
static void testRestoreFails(void) {
    putText("robot.h", "old header", 0640);
    putText("robot.c", "old source", 0604);
    TEST_ASSERT_FALSE(writeFiles(2, 2, 3));
    assertText("robot.h", "new header", 0640);
    assertText("robot.c", "old source", 0604);
    TEST_ASSERT_EQUAL_INT(3, countFiles());
    TEST_ASSERT_EQUAL_INT(0, system("grep -q '^old header' .robot.h.*"));
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testBothReplaced);
    RUN_TEST(testSecondFails);
    RUN_TEST(testThirdFails);
    RUN_TEST(testSecondFailsAfterNew);
    RUN_TEST(testRestoreFails);

    return UNITY_END();
}
