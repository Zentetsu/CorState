/*
 * File: test_text_file.c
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

/* For mkdtemp and nftw. */
#define _XOPEN_SOURCE 700

#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "text_file.h"
#include "unity.h"

/* This program is compiled with rename replaced by test_rename (project/tests/CMakeLists.txt), so stdio.h declares the latter.
 * test_rename itself needs the real one. */
#undef rename
extern int rename(const char* from, const char* to);

static char folder[1024];
static cs_text_file_t files[3];
static int rename_count = 0;
static int first_failure = 0; /* the first call to rename that fails */
static int last_failure = 0;

/**
 * Take the place of rename, and fail when the test wants it.
 * @param from The file to move.
 * @param to Its new path.
 * @return 0, or -1.
 */
int test_rename(const char* from, const char* to) {
    rename_count++;

    if (rename_count >= first_failure && rename_count <= last_failure) {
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
    files[0].path = "robot.h";
    files[1].path = "robot.c";
    files[2].path = "camera.c";
    rename_count = 0;
}

/**
 * Remove a file or an empty folder, for nftw.
 * @param path The path.
 * @param status Not used.
 * @param type Not used.
 * @param place Not used.
 * @return 0 to go on.
 */
static int remove_entry(const char* path, const struct stat* status, int type, struct FTW* place) { return remove(path); }

/**
 * Remove the folder after each test.
 */
void tearDown(void) {
    csg_text_file_free(&files[0]);
    csg_text_file_free(&files[1]);
    csg_text_file_free(&files[2]);
    TEST_ASSERT_EQUAL_INT(0, chdir(".."));
    nftw(folder, remove_entry, 8, FTW_DEPTH | FTW_PHYS);
}

/**
 * Write a file with its permissions.
 * @param path The path.
 * @param text The content.
 * @param mode The permissions.
 */
static void put_text(const char* path, const char* text, mode_t mode) {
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
static void assert_text(const char* path, const char* text, mode_t mode) {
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
static int count_files(void) {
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
static bool write_files(int count, int first, int last) {
    first_failure = first;
    last_failure = last;

    for (int i = 0; i < count; i++) {
        TEST_ASSERT_TRUE(csg_text_file_read(&files[i]));
        files[i].new_text = strdup(i == 0 ? "new header" : "new source");
        files[i].new_size = strlen(files[i].new_text);
    }

    return csg_text_file_write_files(files, (size_t)count);
}

/**
 * Both files are replaced, with their permissions, and no temporary file is left.
 */
static void test_both_replaced(void) {
    put_text("robot.h", "old header", 0640);
    put_text("robot.c", "old source", 0604);
    TEST_ASSERT_TRUE(write_files(2, 0, 0));
    assert_text("robot.h", "new header", 0640);
    assert_text("robot.c", "new source", 0604);
    TEST_ASSERT_EQUAL_INT(2, count_files());
}

/**
 * When the source cannot be replaced, the header that was already replaced gets its old content back.
 */
static void test_second_fails(void) {
    put_text("robot.h", "old header", 0640);
    put_text("robot.c", "old source", 0604);
    TEST_ASSERT_FALSE(write_files(2, 2, 2));
    TEST_ASSERT_EQUAL_INT(3, rename_count);
    assert_text("robot.h", "old header", 0640);
    assert_text("robot.c", "old source", 0604);
    TEST_ASSERT_EQUAL_INT(2, count_files());
}

/**
 * When the last file cannot be replaced, all those before it get their old content back.
 */
static void test_third_fails(void) {
    put_text("robot.h", "old header", 0640);
    put_text("robot.c", "old source", 0604);
    put_text("camera.c", "old camera", 0600);
    TEST_ASSERT_FALSE(write_files(3, 3, 3));
    TEST_ASSERT_EQUAL_INT(5, rename_count);
    assert_text("robot.h", "old header", 0640);
    assert_text("robot.c", "old source", 0604);
    assert_text("camera.c", "old camera", 0600);
    TEST_ASSERT_EQUAL_INT(3, count_files());
}

/**
 * A header that did not exist is removed when the source cannot be replaced, and one that was empty is empty again.
 */
static void test_second_fails_after_new(void) {
    put_text("robot.c", "old source", 0604);
    TEST_ASSERT_FALSE(write_files(2, 2, 2));
    TEST_ASSERT_NOT_EQUAL(0, access("robot.h", F_OK));
    TEST_ASSERT_EQUAL_INT(1, count_files());

    tearDown();
    setUp();
    put_text("robot.h", "", 0640);
    TEST_ASSERT_FALSE(write_files(2, 2, 2));
    assert_text("robot.h", "", 0640);
    TEST_ASSERT_EQUAL_INT(1, count_files());
}

/**
 * When nothing works any more, the old content is kept in a file of its own, which the message names.
 */
static void test_restore_fails(void) {
    put_text("robot.h", "old header", 0640);
    put_text("robot.c", "old source", 0604);
    TEST_ASSERT_FALSE(write_files(2, 2, 3));
    assert_text("robot.h", "new header", 0640);
    assert_text("robot.c", "old source", 0604);
    TEST_ASSERT_EQUAL_INT(3, count_files());
    TEST_ASSERT_EQUAL_INT(0, system("grep -q '^old header' .robot.h.*"));
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_both_replaced);
    RUN_TEST(test_second_fails);
    RUN_TEST(test_third_fails);
    RUN_TEST(test_second_fails_after_new);
    RUN_TEST(test_restore_fails);

    return UNITY_END();
}
