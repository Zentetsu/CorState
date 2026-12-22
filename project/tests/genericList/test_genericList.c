/*
 * File: test_genericList.c
 * Created Date: Sunday, December 22nd 2024, 2:11:25 pm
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

#include "container/genericList.h"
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
 * A new list is empty.
 */
static void testCreateList(void) {
    List* list = createList(T_STRING);

    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_NULL(list->m_head);
    TEST_ASSERT_NULL(list->m_tail);
    TEST_ASSERT_EQUAL(0, list->m_size);

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * The size follows the data added.
 */
static void testGetListSize(void) {
    List* list = createList(T_STRING);

    TEST_ASSERT_EQUAL(0, getListSize(list));

    addToList(list, "Hello");
    TEST_ASSERT_EQUAL(1, getListSize(list));

    addToList(list, "World");
    TEST_ASSERT_EQUAL(2, getListSize(list));

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Data is added at the end.
 */
static void testAddToList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    TEST_ASSERT_EQUAL_STRING("Hello", list->m_head->m_data);

    addToList(list, "World");
    TEST_ASSERT_EQUAL_STRING("World", list->m_head->m_next->m_data);

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Data is inserted at the index, also at the start.
 */
static void testInsertToList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");

    insertToList(list, "Zentetsu", 1);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->m_head->m_next->m_data);

    insertToList(list, "Toto", 0);
    TEST_ASSERT_EQUAL_STRING("Toto", list->m_head->m_data);

    insertToList(list, "Tata", 0);
    TEST_ASSERT_EQUAL_STRING("Tata", list->m_head->m_data);

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * The data at the index is removed, also the first.
 */
static void testRemoveFromListIndex(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    addToList(list, "Zentetsu");

    removeFromListIndex(list, 1);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->m_head->m_next->m_data);

    removeFromListIndex(list, 0);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->m_head->m_data);

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * The data equal to the value is removed, also the first.
 */
static void testRemoveFromListData(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    addToList(list, "Zentetsu");

    removeFromListData(list, "World", T_STRING);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->m_head->m_next->m_data);

    removeFromListData(list, "Hello", T_STRING);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->m_head->m_data);

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Data is found by its index.
 */
static void testGetFromList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    addToList(list, "Zentetsu");

    TEST_ASSERT_EQUAL_STRING("Hello", getFromList(list, 0));
    TEST_ASSERT_EQUAL_STRING("World", getFromList(list, 1));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", getFromList(list, 2));

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A value is found only when the list contains it.
 */
static void testInList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    addToList(list, "Zentetsu");

    TEST_ASSERT_EQUAL(1, inList(list, "Hello"));
    TEST_ASSERT_EQUAL(1, inList(list, "World"));
    TEST_ASSERT_EQUAL(1, inList(list, "Zentetsu"));
    TEST_ASSERT_EQUAL(0, inList(list, "Toto"));

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Freeing a list clears its pointer.
 */
static void testFreeList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    addToList(list, "Zentetsu");

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of integers is printed.
 */
static void testPrintListInt(void) {
    List* list = createList(T_INT);

    int i1 = 10;
    int i2 = 20;
    int i3 = 30;
    addToList(list, &i1);
    addToList(list, &i2);
    addToList(list, &i3);

    printList(list, '\n');

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of floats is printed.
 */
static void testPrintListFloat(void) {
    List* list = createList(T_FLOAT);

    float f1 = 10.5;
    float f2 = 20.5;
    float f3 = 30.5;
    addToList(list, &f1);
    addToList(list, &f2);
    addToList(list, &f3);

    printList(list, '\n');

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of doubles is printed.
 */
static void testPrintListDouble(void) {
    List* list = createList(T_DOUBLE);

    double d1 = 10.5;
    double d2 = 20.5;
    double d3 = 30.5;
    addToList(list, &d1);
    addToList(list, &d2);
    addToList(list, &d3);

    printList(list, '\n');

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of strings is printed.
 */
static void testPrintListString(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    addToList(list, "Zentetsu");

    printList(list, '\n');

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of characters is printed.
 */
static void testPrintListChar(void) {
    List* list = createList(T_CHAR);

    char c1 = 'a';
    char c2 = 'b';
    char c3 = 'c';
    addToList(list, &c1);
    addToList(list, &c2);
    addToList(list, &c3);

    printList(list, '\n');

    freeList(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of lists is freed with what it contains.
 */
static void testPrintListList(void) {
    List* list = createList(T_LIST);
    List* list1 = createList(T_STRING);
    List* list2 = createList(T_STRING);
    List* list3 = createList(T_STRING);

    addToList(list1, "Hello");
    addToList(list1, "World");
    addToList(list1, "Zentetsu");

    addToList(list2, "Hello");
    addToList(list2, "World");
    addToList(list2, "Toto");

    addToList(list3, "Hello");
    addToList(list3, "World");
    addToList(list3, "Tata");

    addToList(list, list1);
    addToList(list, list2);
    addToList(list, list3);

    freeList(&list);
    list1 = NULL;
    list2 = NULL;
    list3 = NULL;

    TEST_ASSERT_NULL(list);
    TEST_ASSERT_NULL(list1);
    TEST_ASSERT_NULL(list2);
    TEST_ASSERT_NULL(list3);
}

/**
 * The last data is removed too, and a value that is not there changes nothing.
 */
static void testRemoveLastData(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");

    removeFromListData(list, "Toto", T_STRING);
    TEST_ASSERT_EQUAL_INT(2, getListSize(list));

    removeFromListData(list, "World", T_STRING);
    TEST_ASSERT_EQUAL_INT(1, getListSize(list));
    TEST_ASSERT_EQUAL_STRING("Hello", getFromList(list, 0));

    freeList(&list);
}

/**
 * Removing a value from an empty list, or with a type that has no comparison, changes nothing.
 */
static void testRemoveDataFromNothing(void) {
    List* list = createList(T_STRING);

    removeFromListData(list, "Hello", T_STRING);
    TEST_ASSERT_EQUAL_INT(0, getListSize(list));

    addToList(list, "Hello");
    removeFromListData(list, "Hello", NO_TYPE);
    TEST_ASSERT_EQUAL_INT(1, getListSize(list));

    freeList(&list);
}

/**
 * Data added after the last one was removed by its index comes right after the others.
 */
static void testAddAfterRemovingLastIndex(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");
    removeFromListIndex(list, 1);
    TEST_ASSERT_EQUAL_PTR(list->m_head, list->m_tail);

    addToList(list, "Zentetsu");
    TEST_ASSERT_EQUAL_INT(2, getListSize(list));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", getFromList(list, 1));

    freeList(&list);
}

/**
 * Data added after an insertion at the end, or into an empty list, comes after the data inserted.
 */
static void testAddAfterInsertingLast(void) {
    List* list = createList(T_STRING);

    TEST_ASSERT_TRUE(insertToList(list, "Hello", 0));
    TEST_ASSERT_EQUAL_PTR(list->m_head, list->m_tail);

    TEST_ASSERT_TRUE(insertToList(list, "World", 1));
    addToList(list, "Zentetsu");
    TEST_ASSERT_EQUAL_INT(3, getListSize(list));
    TEST_ASSERT_EQUAL_STRING("World", getFromList(list, 1));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", getFromList(list, 2));

    freeList(&list);
}

/**
 * An index outside the list changes nothing and gives nothing.
 */
static void testIndexOutsideList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");

    TEST_ASSERT_FALSE(insertToList(list, "World", 2));
    TEST_ASSERT_FALSE(insertToList(list, "World", -1));
    removeFromListIndex(list, 1);
    removeFromListIndex(list, -1);
    TEST_ASSERT_NULL(getFromList(list, 1));
    TEST_ASSERT_NULL(getFromList(list, -1));
    TEST_ASSERT_EQUAL_INT(1, getListSize(list));

    freeList(&list);
}

/**
 * The last data comes out first, until the list is empty, and the list can be used again.
 */
static void testPopLastFromList(void) {
    List* list = createList(T_STRING);

    addToList(list, "Hello");
    addToList(list, "World");

    TEST_ASSERT_EQUAL_STRING("World", popLastFromList(list));
    TEST_ASSERT_EQUAL_STRING("Hello", popLastFromList(list));
    TEST_ASSERT_NULL(popLastFromList(list));

    addToList(list, "Zentetsu");
    TEST_ASSERT_EQUAL_STRING("Zentetsu", getFromList(list, 0));

    freeList(&list);
}

/**
 * Nodes go from one list to the other and back, the same ones, and a push without spare node is refused.
 */
static void testSpareNodes(void) {
    List* list = createList(T_STRING);
    List* spare = createList(T_STRING);

    TEST_ASSERT_FALSE(pushFromSpare(list, spare, "Hello"));

    addToList(spare, NULL);
    addToList(spare, NULL);
    NodeList* node = spare->m_head;

    TEST_ASSERT_TRUE(pushFromSpare(list, spare, "Hello"));
    TEST_ASSERT_TRUE(pushFromSpare(list, spare, "World"));
    TEST_ASSERT_FALSE(pushFromSpare(list, spare, "Toto"));
    TEST_ASSERT_EQUAL_PTR(node, list->m_head);
    TEST_ASSERT_EQUAL_STRING("World", list->m_tail->m_data);

    popLastToSpare(list, spare);
    TEST_ASSERT_EQUAL_STRING("Hello", list->m_tail->m_data);
    popLastToSpare(list, spare);
    popLastToSpare(list, spare);
    TEST_ASSERT_EQUAL_INT(0, getListSize(list));
    TEST_ASSERT_EQUAL_INT(2, getListSize(spare));

    freeList(&list);
    freeList(&spare);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testCreateList);
    RUN_TEST(testGetListSize);
    RUN_TEST(testAddToList);
    RUN_TEST(testInsertToList);
    RUN_TEST(testRemoveFromListIndex);
    RUN_TEST(testRemoveFromListData);
    RUN_TEST(testGetFromList);
    RUN_TEST(testInList);
    RUN_TEST(testFreeList);
    RUN_TEST(testPrintListInt);
    RUN_TEST(testPrintListFloat);
    RUN_TEST(testPrintListDouble);
    RUN_TEST(testPrintListString);
    RUN_TEST(testPrintListChar);
    RUN_TEST(testPrintListList);
    RUN_TEST(testRemoveLastData);
    RUN_TEST(testRemoveDataFromNothing);
    RUN_TEST(testAddAfterRemovingLastIndex);
    RUN_TEST(testAddAfterInsertingLast);
    RUN_TEST(testIndexOutsideList);
    RUN_TEST(testPopLastFromList);
    RUN_TEST(testSpareNodes);

    return UNITY_END();
}
