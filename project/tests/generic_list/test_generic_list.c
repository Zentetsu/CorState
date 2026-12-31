/*
 * File: test_generic_list.c
 * Created Date: Sunday, December 22nd 2024, 2:11:25 pm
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

#include "container/generic_list.h"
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
static void test_create_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_NULL(list->head);
    TEST_ASSERT_NULL(list->tail);
    TEST_ASSERT_EQUAL(0, list->size);

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * The size follows the data added.
 */
static void test_get_list_size(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_EQUAL(0, cs_generic_list_get_size(list));

    cs_generic_list_add(list, "Hello");
    TEST_ASSERT_EQUAL(1, cs_generic_list_get_size(list));

    cs_generic_list_add(list, "World");
    TEST_ASSERT_EQUAL(2, cs_generic_list_get_size(list));

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Data is added at the end.
 */
static void test_add_to_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    TEST_ASSERT_EQUAL_STRING("Hello", list->head->data);

    cs_generic_list_add(list, "World");
    TEST_ASSERT_EQUAL_STRING("World", list->head->next->data);

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Data is inserted at the index, also at the start.
 */
static void test_insert_to_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");

    cs_generic_list_insert(list, "Zentetsu", 1);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->head->next->data);

    cs_generic_list_insert(list, "Toto", 0);
    TEST_ASSERT_EQUAL_STRING("Toto", list->head->data);

    cs_generic_list_insert(list, "Tata", 0);
    TEST_ASSERT_EQUAL_STRING("Tata", list->head->data);

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * The data at the index is removed, also the first.
 */
static void test_remove_from_list_index(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_add(list, "Zentetsu");

    cs_generic_list_remove_by_index(list, 1);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->head->next->data);

    cs_generic_list_remove_by_index(list, 0);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->head->data);

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * The data equal to the value is removed, also the first.
 */
static void test_remove_from_list_data(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_add(list, "Zentetsu");

    cs_generic_list_remove_by_data(list, "World", CS_DATA_TYPE_T_STRING);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->head->next->data);

    cs_generic_list_remove_by_data(list, "Hello", CS_DATA_TYPE_T_STRING);
    TEST_ASSERT_EQUAL_STRING("Zentetsu", list->head->data);

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Data is found by its index.
 */
static void test_get_from_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_add(list, "Zentetsu");

    TEST_ASSERT_EQUAL_STRING("Hello", cs_generic_list_get(list, 0));
    TEST_ASSERT_EQUAL_STRING("World", cs_generic_list_get(list, 1));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", cs_generic_list_get(list, 2));

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A value is found only when the list contains it.
 */
static void test_in_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_add(list, "Zentetsu");

    TEST_ASSERT_EQUAL(1, cs_generic_list_contains(list, "Hello"));
    TEST_ASSERT_EQUAL(1, cs_generic_list_contains(list, "World"));
    TEST_ASSERT_EQUAL(1, cs_generic_list_contains(list, "Zentetsu"));
    TEST_ASSERT_EQUAL(0, cs_generic_list_contains(list, "Toto"));

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * Freeing a list clears its pointer.
 */
static void test_free_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_add(list, "Zentetsu");

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of integers is printed.
 */
static void test_print_list_int(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_INT);

    int i1 = 10;
    int i2 = 20;
    int i3 = 30;
    cs_generic_list_add(list, &i1);
    cs_generic_list_add(list, &i2);
    cs_generic_list_add(list, &i3);

    cs_generic_list_print(list, '\n');

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of floats is printed.
 */
static void test_print_list_float(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_FLOAT);

    float f1 = 10.5;
    float f2 = 20.5;
    float f3 = 30.5;
    cs_generic_list_add(list, &f1);
    cs_generic_list_add(list, &f2);
    cs_generic_list_add(list, &f3);

    cs_generic_list_print(list, '\n');

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of doubles is printed.
 */
static void test_print_list_double(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_DOUBLE);

    double d1 = 10.5;
    double d2 = 20.5;
    double d3 = 30.5;
    cs_generic_list_add(list, &d1);
    cs_generic_list_add(list, &d2);
    cs_generic_list_add(list, &d3);

    cs_generic_list_print(list, '\n');

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of strings is printed.
 */
static void test_print_list_string(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_add(list, "Zentetsu");

    cs_generic_list_print(list, '\n');

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of characters is printed.
 */
static void test_print_list_char(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_CHAR);

    char c1 = 'a';
    char c2 = 'b';
    char c3 = 'c';
    cs_generic_list_add(list, &c1);
    cs_generic_list_add(list, &c2);
    cs_generic_list_add(list, &c3);

    cs_generic_list_print(list, '\n');

    cs_generic_list_free(&list);

    TEST_ASSERT_NULL(list);
}

/**
 * A list of lists is freed with what it contains.
 */
static void test_print_list_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_LIST);
    cs_list_t* list1 = cs_generic_list_create(CS_DATA_TYPE_T_STRING);
    cs_list_t* list2 = cs_generic_list_create(CS_DATA_TYPE_T_STRING);
    cs_list_t* list3 = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list1, "Hello");
    cs_generic_list_add(list1, "World");
    cs_generic_list_add(list1, "Zentetsu");

    cs_generic_list_add(list2, "Hello");
    cs_generic_list_add(list2, "World");
    cs_generic_list_add(list2, "Toto");

    cs_generic_list_add(list3, "Hello");
    cs_generic_list_add(list3, "World");
    cs_generic_list_add(list3, "Tata");

    cs_generic_list_add(list, list1);
    cs_generic_list_add(list, list2);
    cs_generic_list_add(list, list3);

    cs_generic_list_free(&list);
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
static void test_remove_last_data(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");

    cs_generic_list_remove_by_data(list, "Toto", CS_DATA_TYPE_T_STRING);
    TEST_ASSERT_EQUAL_INT(2, cs_generic_list_get_size(list));

    cs_generic_list_remove_by_data(list, "World", CS_DATA_TYPE_T_STRING);
    TEST_ASSERT_EQUAL_INT(1, cs_generic_list_get_size(list));
    TEST_ASSERT_EQUAL_STRING("Hello", cs_generic_list_get(list, 0));

    cs_generic_list_free(&list);
}

/**
 * Removing a value from an empty list, or with a type that has no comparison, changes nothing.
 */
static void test_remove_data_from_nothing(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_remove_by_data(list, "Hello", CS_DATA_TYPE_T_STRING);
    TEST_ASSERT_EQUAL_INT(0, cs_generic_list_get_size(list));

    cs_generic_list_add(list, "Hello");
    cs_generic_list_remove_by_data(list, "Hello", CS_DATA_TYPE_NO_TYPE);
    TEST_ASSERT_EQUAL_INT(1, cs_generic_list_get_size(list));

    cs_generic_list_free(&list);
}

/**
 * Data added after the last one was removed by its index comes right after the others.
 */
static void test_add_after_removing_last_index(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");
    cs_generic_list_remove_by_index(list, 1);
    TEST_ASSERT_EQUAL_PTR(list->head, list->tail);

    cs_generic_list_add(list, "Zentetsu");
    TEST_ASSERT_EQUAL_INT(2, cs_generic_list_get_size(list));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", cs_generic_list_get(list, 1));

    cs_generic_list_free(&list);
}

/**
 * Data added after an insertion at the end, or into an empty list, comes after the data inserted.
 */
static void test_add_after_inserting_last(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_TRUE(cs_generic_list_insert(list, "Hello", 0));
    TEST_ASSERT_EQUAL_PTR(list->head, list->tail);

    TEST_ASSERT_TRUE(cs_generic_list_insert(list, "World", 1));
    cs_generic_list_add(list, "Zentetsu");
    TEST_ASSERT_EQUAL_INT(3, cs_generic_list_get_size(list));
    TEST_ASSERT_EQUAL_STRING("World", cs_generic_list_get(list, 1));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", cs_generic_list_get(list, 2));

    cs_generic_list_free(&list);
}

/**
 * An index outside the list changes nothing and gives nothing.
 */
static void test_index_outside_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");

    TEST_ASSERT_FALSE(cs_generic_list_insert(list, "World", 2));
    TEST_ASSERT_FALSE(cs_generic_list_insert(list, "World", -1));
    cs_generic_list_remove_by_index(list, 1);
    cs_generic_list_remove_by_index(list, -1);
    TEST_ASSERT_NULL(cs_generic_list_get(list, 1));
    TEST_ASSERT_NULL(cs_generic_list_get(list, -1));
    TEST_ASSERT_EQUAL_INT(1, cs_generic_list_get_size(list));

    cs_generic_list_free(&list);
}

/**
 * The last data comes out first, until the list is empty, and the list can be used again.
 */
static void test_pop_last_from_list(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list, "Hello");
    cs_generic_list_add(list, "World");

    TEST_ASSERT_EQUAL_STRING("World", cs_generic_list_pop_last(list));
    TEST_ASSERT_EQUAL_STRING("Hello", cs_generic_list_pop_last(list));
    TEST_ASSERT_NULL(cs_generic_list_pop_last(list));

    cs_generic_list_add(list, "Zentetsu");
    TEST_ASSERT_EQUAL_STRING("Zentetsu", cs_generic_list_get(list, 0));

    cs_generic_list_free(&list);
}

/**
 * Nodes go from one list to the other and back, the same ones, and a push without spare node is refused.
 */
static void test_spare_nodes(void) {
    cs_list_t* list = cs_generic_list_create(CS_DATA_TYPE_T_STRING);
    cs_list_t* spare = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_FALSE(cs_generic_list_push_from_spare(list, spare, "Hello"));

    cs_generic_list_add(spare, NULL);
    cs_generic_list_add(spare, NULL);
    cs_node_list_t* node = spare->head;

    TEST_ASSERT_TRUE(cs_generic_list_push_from_spare(list, spare, "Hello"));
    TEST_ASSERT_TRUE(cs_generic_list_push_from_spare(list, spare, "World"));
    TEST_ASSERT_FALSE(cs_generic_list_push_from_spare(list, spare, "Toto"));
    TEST_ASSERT_EQUAL_PTR(node, list->head);
    TEST_ASSERT_EQUAL_STRING("World", list->tail->data);

    cs_generic_list_pop_last_to_spare(list, spare);
    TEST_ASSERT_EQUAL_STRING("Hello", list->tail->data);
    cs_generic_list_pop_last_to_spare(list, spare);
    cs_generic_list_pop_last_to_spare(list, spare);
    TEST_ASSERT_EQUAL_INT(0, cs_generic_list_get_size(list));
    TEST_ASSERT_EQUAL_INT(2, cs_generic_list_get_size(spare));

    cs_generic_list_free(&list);
    cs_generic_list_free(&spare);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_list);
    RUN_TEST(test_get_list_size);
    RUN_TEST(test_add_to_list);
    RUN_TEST(test_insert_to_list);
    RUN_TEST(test_remove_from_list_index);
    RUN_TEST(test_remove_from_list_data);
    RUN_TEST(test_get_from_list);
    RUN_TEST(test_in_list);
    RUN_TEST(test_free_list);
    RUN_TEST(test_print_list_int);
    RUN_TEST(test_print_list_float);
    RUN_TEST(test_print_list_double);
    RUN_TEST(test_print_list_string);
    RUN_TEST(test_print_list_char);
    RUN_TEST(test_print_list_list);
    RUN_TEST(test_remove_last_data);
    RUN_TEST(test_remove_data_from_nothing);
    RUN_TEST(test_add_after_removing_last_index);
    RUN_TEST(test_add_after_inserting_last);
    RUN_TEST(test_index_outside_list);
    RUN_TEST(test_pop_last_from_list);
    RUN_TEST(test_spare_nodes);

    return UNITY_END();
}
