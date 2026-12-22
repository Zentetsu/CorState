/*
 * File: test_dictionary.c
 * Created Date: Sunday, December 22nd 2024, 2:11:57 pm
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

#include "container/dictionary.h"
#include "unity.h"

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * A new dictionary is empty.
 */
static void testCreateDict(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    TEST_ASSERT_NOT_NULL(dict);
    TEST_ASSERT_NULL(dict->m_head);
    TEST_ASSERT_NULL(dict->m_tail);
    TEST_ASSERT_EQUAL_INT(0, dict->m_size);
    TEST_ASSERT_NOT_NULL(dict->m_keys);

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The size follows the entries added.
 */
static void testGetDictSize(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    TEST_ASSERT_EQUAL_INT(0, getDictSize(dict));

    addToDict(dict, "Hello", "1");
    TEST_ASSERT_EQUAL_INT(1, getDictSize(dict));

    addToDict(dict, "World", "2");
    TEST_ASSERT_EQUAL_INT(2, getDictSize(dict));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * An entry is added at the end, with its key.
 */
static void testAddToDict(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    TEST_ASSERT_EQUAL_STRING("Hello", dict->m_head->m_data);
    TEST_ASSERT_EQUAL_STRING("1", dict->m_head->m_key);
    TEST_ASSERT_EQUAL_STRING("1", getFromList(dict->m_keys, 0));

    addToDict(dict, "World", "2");
    TEST_ASSERT_EQUAL_STRING("World", dict->m_head->m_next->m_data);
    TEST_ASSERT_EQUAL_STRING("2", dict->m_head->m_next->m_key);
    TEST_ASSERT_EQUAL_STRING("2", getFromList(dict->m_keys, 1));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The entry at the index is removed, with its key.
 */
static void testRemoveFromDictIndex(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");

    removeFromDictIndex(dict, 0);
    TEST_ASSERT_EQUAL_STRING("World", dict->m_head->m_data);
    TEST_ASSERT_EQUAL_STRING("2", dict->m_head->m_key);
    TEST_ASSERT_EQUAL_STRING("2", getFromList(dict->m_keys, 0));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The entry with the key is removed, with its key.
 */
static void testRemoveFromDictKey(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");

    removeFromDictKey(dict, "1");
    TEST_ASSERT_EQUAL_STRING("World", dict->m_head->m_data);
    TEST_ASSERT_EQUAL_STRING("2", dict->m_head->m_key);
    TEST_ASSERT_EQUAL_STRING("2", getFromList(dict->m_keys, 0));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Data is found by its index.
 */
static void testGetFromDictIndex(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");

    TEST_ASSERT_EQUAL_STRING("Hello", getFromDictIndex(dict, 0));
    TEST_ASSERT_EQUAL_STRING("World", getFromDictIndex(dict, 1));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Data is found by its key.
 */
static void testGetFromDictKey(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");

    TEST_ASSERT_EQUAL_STRING("Hello", getFromDictKey(dict, "1"));
    TEST_ASSERT_EQUAL_STRING("World", getFromDictKey(dict, "2"));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The keys are listed in the order they are added.
 */
static void testGetKeys(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");

    TEST_ASSERT_EQUAL_STRING("1", getFromList(dict->m_keys, 0));
    TEST_ASSERT_EQUAL_STRING("2", getFromList(dict->m_keys, 1));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Freeing a dictionary clears its pointer.
 */
static void testFreeDict(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of integers is printed.
 */
static void testPrintDictInt(void) {
    Dict* dict = createDict(T_INT, T_STRING);

    int i1 = 10;
    int i2 = 20;
    int i3 = 30;
    addToDict(dict, &i1, "1");
    addToDict(dict, &i2, "2");
    addToDict(dict, &i3, "3");

    printDict(dict, '\n');

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of floats is printed.
 */
static void testPrintDictFloat(void) {
    Dict* dict = createDict(T_FLOAT, T_STRING);

    float f1 = 10.5;
    float f2 = 20.5;
    float f3 = 30.5;
    addToDict(dict, &f1, "1");
    addToDict(dict, &f2, "2");
    addToDict(dict, &f3, "3");

    printDict(dict, '\n');

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of doubles is printed.
 */
static void testPrintDictDouble(void) {
    Dict* dict = createDict(T_DOUBLE, T_STRING);

    double d1 = 10.5;
    double d2 = 20.5;
    double d3 = 30.5;
    addToDict(dict, &d1, "1");
    addToDict(dict, &d2, "2");
    addToDict(dict, &d3, "3");

    printDict(dict, '\n');

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of strings is printed.
 */
static void testPrintDictString(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");
    addToDict(dict, "Zentetsu", "3");

    printDict(dict, '\n');

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of characters is printed.
 */
static void testPrintDictChar(void) {
    Dict* dict = createDict(T_CHAR, T_STRING);

    char c1 = 'a';
    char c2 = 'b';
    char c3 = 'c';
    addToDict(dict, &c1, "1");
    addToDict(dict, &c2, "2");
    addToDict(dict, &c3, "3");

    printDict(dict, '\n');

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of lists is printed.
 */
static void testPrintDictList(void) {
    Dict* dict = createDict(T_LIST, T_STRING);

    List* list1 = createList(T_STRING);
    List* list2 = createList(T_STRING);
    List* list3 = createList(T_STRING);

    addToList(list1, "Hello");
    addToList(list1, "World");
    addToList(list2, "Zentetsu");
    addToList(list2, "Toto");
    addToList(list3, "Titi");
    addToList(list3, "Tata");

    addToDict(dict, list1, "1");
    addToDict(dict, list2, "2");
    addToDict(dict, list3, "3");

    printDict(dict, '\n');

    freeDict(&dict);
    list1 = NULL;
    list2 = NULL;
    list3 = NULL;

    TEST_ASSERT_NULL(dict);
    TEST_ASSERT_NULL(list1);
    TEST_ASSERT_NULL(list2);
    TEST_ASSERT_NULL(list3);
}

/**
 * A dictionary of dictionaries is printed.
 */
static void testPrintDictDict(void) {
    Dict* dict = createDict(T_DICT, T_STRING);

    Dict* dict1 = createDict(T_STRING, T_STRING);
    Dict* dict2 = createDict(T_STRING, T_STRING);
    Dict* dict3 = createDict(T_STRING, T_STRING);

    addToDict(dict1, "Hello", "1");
    addToDict(dict1, "World", "2");
    addToDict(dict2, "Zentetsu", "3");
    addToDict(dict2, "Toto", "4");
    addToDict(dict3, "Titi", "5");
    addToDict(dict3, "Tata", "6");

    addToDict(dict, dict1, "1");
    addToDict(dict, dict2, "2");
    addToDict(dict, dict3, "3");

    printDict(dict, '\n');

    freeDict(&dict);
    dict1 = NULL;
    dict2 = NULL;
    dict3 = NULL;

    TEST_ASSERT_NULL(dict);
    TEST_ASSERT_NULL(dict1);
    TEST_ASSERT_NULL(dict2);
    TEST_ASSERT_NULL(dict3);
}

/**
 * Data is found by an integer key.
 */
static void testDictKeyAsInt(void) {
    Dict* dict = createDict(T_STRING, T_INT);

    int key1 = 1;
    int key2 = 2;
    addToDict(dict, "Hello", &key1);
    addToDict(dict, "World", &key2);

    TEST_ASSERT_EQUAL_STRING("Hello", getFromDictKey(dict, &key1));
    TEST_ASSERT_EQUAL_STRING("World", getFromDictKey(dict, &key2));

    freeDict(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Integer keys are compared as integers: 0 and 256 differ only after their first byte, and the largest ID has no byte
 * equal to 0.
 */
static void testDictIntegerKeys(void) {
    Dict* dict = createDict(T_STRING, T_INT);
    int keys[] = {0, 256, 2147483646};
    int same[] = {2147483646, 256, 0};
    int unknown = 512;

    addToDict(dict, "zero", &keys[0]);
    addToDict(dict, "two hundred and fifty-six", &keys[1]);
    addToDict(dict, "largest", &keys[2]);

    TEST_ASSERT_EQUAL_STRING("largest", getFromDictKey(dict, &same[0]));
    TEST_ASSERT_EQUAL_STRING("two hundred and fifty-six", getFromDictKey(dict, &same[1]));
    TEST_ASSERT_EQUAL_STRING("zero", getFromDictKey(dict, &same[2]));
    TEST_ASSERT_NULL(getFromDictKey(dict, &unknown));

    removeFromDictKey(dict, &same[1]);
    TEST_ASSERT_EQUAL_INT(2, getDictSize(dict));
    TEST_ASSERT_EQUAL_STRING("zero", getFromDictKey(dict, &same[2]));

    freeDict(&dict);
}

/**
 * Data added after the last entry was removed comes right after the others, and the keys follow.
 */
static void testAddAfterRemovingLastEntry(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    addToDict(dict, "Hello", "1");
    addToDict(dict, "World", "2");
    removeFromDictKey(dict, "2");
    TEST_ASSERT_EQUAL_PTR(dict->m_head, dict->m_tail);
    TEST_ASSERT_EQUAL_INT(1, getListSize(dict->m_keys));

    addToDict(dict, "Zentetsu", "3");
    TEST_ASSERT_EQUAL_INT(2, getDictSize(dict));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", getFromDictIndex(dict, 1));
    TEST_ASSERT_EQUAL_STRING("3", getFromList(dict->m_keys, 1));

    freeDict(&dict);
}

/**
 * An index outside the dictionary changes nothing and gives nothing.
 */
static void testIndexOutsideDict(void) {
    Dict* dict = createDict(T_STRING, T_STRING);

    TEST_ASSERT_NULL(getFromDictIndex(dict, 0));
    removeFromDictIndex(dict, 0);

    addToDict(dict, "Hello", "1");
    TEST_ASSERT_NULL(getFromDictIndex(dict, 1));
    TEST_ASSERT_NULL(getFromDictIndex(dict, -1));
    removeFromDictIndex(dict, 1);
    removeFromDictIndex(dict, -1);
    TEST_ASSERT_EQUAL_INT(1, getDictSize(dict));

    freeDict(&dict);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testCreateDict);
    RUN_TEST(testGetDictSize);
    RUN_TEST(testAddToDict);
    RUN_TEST(testRemoveFromDictIndex);
    RUN_TEST(testRemoveFromDictKey);
    RUN_TEST(testGetFromDictIndex);
    RUN_TEST(testGetFromDictKey);
    RUN_TEST(testGetKeys);
    RUN_TEST(testFreeDict);
    RUN_TEST(testPrintDictInt);
    RUN_TEST(testPrintDictFloat);
    RUN_TEST(testPrintDictDouble);
    RUN_TEST(testPrintDictString);
    RUN_TEST(testPrintDictChar);
    RUN_TEST(testPrintDictList);
    RUN_TEST(testPrintDictDict);
    RUN_TEST(testDictKeyAsInt);
    RUN_TEST(testDictIntegerKeys);
    RUN_TEST(testAddAfterRemovingLastEntry);
    RUN_TEST(testIndexOutsideDict);

    return UNITY_END();
}
