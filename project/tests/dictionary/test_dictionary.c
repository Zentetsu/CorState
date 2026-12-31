/*
 * File: test_dictionary.c
 * Created Date: Sunday, December 22nd 2024, 2:11:57 pm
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
static void test_create_dict(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_NOT_NULL(dict);
    TEST_ASSERT_NULL(dict->head);
    TEST_ASSERT_NULL(dict->tail);
    TEST_ASSERT_EQUAL_INT(0, dict->size);
    TEST_ASSERT_NOT_NULL(dict->keys);

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The size follows the entries added.
 */
static void test_get_dict_size(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_EQUAL_INT(0, cs_dictionary_get_size(dict));

    cs_dictionary_add(dict, "Hello", "1");
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(dict));

    cs_dictionary_add(dict, "World", "2");
    TEST_ASSERT_EQUAL_INT(2, cs_dictionary_get_size(dict));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * An entry is added at the end, with its key.
 */
static void test_add_to_dict(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    TEST_ASSERT_EQUAL_STRING("Hello", dict->head->data);
    TEST_ASSERT_EQUAL_STRING("1", dict->head->key);
    TEST_ASSERT_EQUAL_STRING("1", cs_generic_list_get(dict->keys, 0));

    cs_dictionary_add(dict, "World", "2");
    TEST_ASSERT_EQUAL_STRING("World", dict->head->next->data);
    TEST_ASSERT_EQUAL_STRING("2", dict->head->next->key);
    TEST_ASSERT_EQUAL_STRING("2", cs_generic_list_get(dict->keys, 1));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The entry at the index is removed, with its key.
 */
static void test_remove_from_dict_index(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");

    cs_dictionary_remove_by_index(dict, 0);
    TEST_ASSERT_EQUAL_STRING("World", dict->head->data);
    TEST_ASSERT_EQUAL_STRING("2", dict->head->key);
    TEST_ASSERT_EQUAL_STRING("2", cs_generic_list_get(dict->keys, 0));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The entry with the key is removed, with its key.
 */
static void test_remove_from_dict_key(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");

    cs_dictionary_remove_by_key(dict, "1");
    TEST_ASSERT_EQUAL_STRING("World", dict->head->data);
    TEST_ASSERT_EQUAL_STRING("2", dict->head->key);
    TEST_ASSERT_EQUAL_STRING("2", cs_generic_list_get(dict->keys, 0));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Data is found by its index.
 */
static void test_get_from_dict_index(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");

    TEST_ASSERT_EQUAL_STRING("Hello", cs_dictionary_get_by_index(dict, 0));
    TEST_ASSERT_EQUAL_STRING("World", cs_dictionary_get_by_index(dict, 1));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Data is found by its key.
 */
static void test_get_from_dict_key(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");

    TEST_ASSERT_EQUAL_STRING("Hello", cs_dictionary_get_by_key(dict, "1"));
    TEST_ASSERT_EQUAL_STRING("World", cs_dictionary_get_by_key(dict, "2"));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * The keys are listed in the order they are added.
 */
static void test_get_keys(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");

    TEST_ASSERT_EQUAL_STRING("1", cs_generic_list_get(dict->keys, 0));
    TEST_ASSERT_EQUAL_STRING("2", cs_generic_list_get(dict->keys, 1));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Freeing a dictionary clears its pointer.
 */
static void test_free_dict(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of integers is printed.
 */
static void test_print_dict_int(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_INT, CS_DATA_TYPE_T_STRING);

    int i1 = 10;
    int i2 = 20;
    int i3 = 30;
    cs_dictionary_add(dict, &i1, "1");
    cs_dictionary_add(dict, &i2, "2");
    cs_dictionary_add(dict, &i3, "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of floats is printed.
 */
static void test_print_dict_float(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_FLOAT, CS_DATA_TYPE_T_STRING);

    float f1 = 10.5;
    float f2 = 20.5;
    float f3 = 30.5;
    cs_dictionary_add(dict, &f1, "1");
    cs_dictionary_add(dict, &f2, "2");
    cs_dictionary_add(dict, &f3, "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of doubles is printed.
 */
static void test_print_dict_double(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_DOUBLE, CS_DATA_TYPE_T_STRING);

    double d1 = 10.5;
    double d2 = 20.5;
    double d3 = 30.5;
    cs_dictionary_add(dict, &d1, "1");
    cs_dictionary_add(dict, &d2, "2");
    cs_dictionary_add(dict, &d3, "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of strings is printed.
 */
static void test_print_dict_string(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");
    cs_dictionary_add(dict, "Zentetsu", "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of characters is printed.
 */
static void test_print_dict_char(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_CHAR, CS_DATA_TYPE_T_STRING);

    char c1 = 'a';
    char c2 = 'b';
    char c3 = 'c';
    cs_dictionary_add(dict, &c1, "1");
    cs_dictionary_add(dict, &c2, "2");
    cs_dictionary_add(dict, &c3, "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * A dictionary of lists is printed.
 */
static void test_print_dict_list(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_LIST, CS_DATA_TYPE_T_STRING);

    cs_list_t* list1 = cs_generic_list_create(CS_DATA_TYPE_T_STRING);
    cs_list_t* list2 = cs_generic_list_create(CS_DATA_TYPE_T_STRING);
    cs_list_t* list3 = cs_generic_list_create(CS_DATA_TYPE_T_STRING);

    cs_generic_list_add(list1, "Hello");
    cs_generic_list_add(list1, "World");
    cs_generic_list_add(list2, "Zentetsu");
    cs_generic_list_add(list2, "Toto");
    cs_generic_list_add(list3, "Titi");
    cs_generic_list_add(list3, "Tata");

    cs_dictionary_add(dict, list1, "1");
    cs_dictionary_add(dict, list2, "2");
    cs_dictionary_add(dict, list3, "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);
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
static void test_print_dict_dict(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_DICT, CS_DATA_TYPE_T_STRING);

    cs_dict_t* dict1 = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);
    cs_dict_t* dict2 = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);
    cs_dict_t* dict3 = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict1, "Hello", "1");
    cs_dictionary_add(dict1, "World", "2");
    cs_dictionary_add(dict2, "Zentetsu", "3");
    cs_dictionary_add(dict2, "Toto", "4");
    cs_dictionary_add(dict3, "Titi", "5");
    cs_dictionary_add(dict3, "Tata", "6");

    cs_dictionary_add(dict, dict1, "1");
    cs_dictionary_add(dict, dict2, "2");
    cs_dictionary_add(dict, dict3, "3");

    cs_dictionary_print(dict, '\n');

    cs_dictionary_free(&dict);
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
static void test_dict_key_as_int(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_INT);

    int key1 = 1;
    int key2 = 2;
    cs_dictionary_add(dict, "Hello", &key1);
    cs_dictionary_add(dict, "World", &key2);

    TEST_ASSERT_EQUAL_STRING("Hello", cs_dictionary_get_by_key(dict, &key1));
    TEST_ASSERT_EQUAL_STRING("World", cs_dictionary_get_by_key(dict, &key2));

    cs_dictionary_free(&dict);

    TEST_ASSERT_NULL(dict);
}

/**
 * Integer keys are compared as integers: 0 and 256 differ only after their first byte, and the largest ID has no byte
 * equal to 0.
 */
static void test_dict_integer_keys(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_INT);
    int keys[] = {0, 256, 2147483646};
    int same[] = {2147483646, 256, 0};
    int unknown = 512;

    cs_dictionary_add(dict, "zero", &keys[0]);
    cs_dictionary_add(dict, "two hundred and fifty-six", &keys[1]);
    cs_dictionary_add(dict, "largest", &keys[2]);

    TEST_ASSERT_EQUAL_STRING("largest", cs_dictionary_get_by_key(dict, &same[0]));
    TEST_ASSERT_EQUAL_STRING("two hundred and fifty-six", cs_dictionary_get_by_key(dict, &same[1]));
    TEST_ASSERT_EQUAL_STRING("zero", cs_dictionary_get_by_key(dict, &same[2]));
    TEST_ASSERT_NULL(cs_dictionary_get_by_key(dict, &unknown));

    cs_dictionary_remove_by_key(dict, &same[1]);
    TEST_ASSERT_EQUAL_INT(2, cs_dictionary_get_size(dict));
    TEST_ASSERT_EQUAL_STRING("zero", cs_dictionary_get_by_key(dict, &same[2]));

    cs_dictionary_free(&dict);
}

/**
 * Data added after the last entry was removed comes right after the others, and the keys follow.
 */
static void test_add_after_removing_last_entry(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    cs_dictionary_add(dict, "Hello", "1");
    cs_dictionary_add(dict, "World", "2");
    cs_dictionary_remove_by_key(dict, "2");
    TEST_ASSERT_EQUAL_PTR(dict->head, dict->tail);
    TEST_ASSERT_EQUAL_INT(1, cs_generic_list_get_size(dict->keys));

    cs_dictionary_add(dict, "Zentetsu", "3");
    TEST_ASSERT_EQUAL_INT(2, cs_dictionary_get_size(dict));
    TEST_ASSERT_EQUAL_STRING("Zentetsu", cs_dictionary_get_by_index(dict, 1));
    TEST_ASSERT_EQUAL_STRING("3", cs_generic_list_get(dict->keys, 1));

    cs_dictionary_free(&dict);
}

/**
 * An index outside the dictionary changes nothing and gives nothing.
 */
static void test_index_outside_dict(void) {
    cs_dict_t* dict = cs_dictionary_create(CS_DATA_TYPE_T_STRING, CS_DATA_TYPE_T_STRING);

    TEST_ASSERT_NULL(cs_dictionary_get_by_index(dict, 0));
    cs_dictionary_remove_by_index(dict, 0);

    cs_dictionary_add(dict, "Hello", "1");
    TEST_ASSERT_NULL(cs_dictionary_get_by_index(dict, 1));
    TEST_ASSERT_NULL(cs_dictionary_get_by_index(dict, -1));
    cs_dictionary_remove_by_index(dict, 1);
    cs_dictionary_remove_by_index(dict, -1);
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(dict));

    cs_dictionary_free(&dict);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_dict);
    RUN_TEST(test_get_dict_size);
    RUN_TEST(test_add_to_dict);
    RUN_TEST(test_remove_from_dict_index);
    RUN_TEST(test_remove_from_dict_key);
    RUN_TEST(test_get_from_dict_index);
    RUN_TEST(test_get_from_dict_key);
    RUN_TEST(test_get_keys);
    RUN_TEST(test_free_dict);
    RUN_TEST(test_print_dict_int);
    RUN_TEST(test_print_dict_float);
    RUN_TEST(test_print_dict_double);
    RUN_TEST(test_print_dict_string);
    RUN_TEST(test_print_dict_char);
    RUN_TEST(test_print_dict_list);
    RUN_TEST(test_print_dict_dict);
    RUN_TEST(test_dict_key_as_int);
    RUN_TEST(test_dict_integer_keys);
    RUN_TEST(test_add_after_removing_last_entry);
    RUN_TEST(test_index_outside_dict);

    return UNITY_END();
}
