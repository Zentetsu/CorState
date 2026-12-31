/*
 * File: test_scanner.c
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

#include <string.h>

#include "scanner.h"
#include "unity.h"

static cs_scan_t scan;

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Free the scan after each test.
 */
void tearDown(void) { csg_scanner_free_scan(&scan); }

/**
 * Scan a text, which must be readable, in the place of the last one.
 * @param text The text.
 */
static void read(const char* text) {
    csg_scanner_free_scan(&scan);
    scan = csg_scanner_scan_text(text);
    TEST_ASSERT_NULL_MESSAGE(scan.problem, text);
}

/**
 * Find a function in the scan.
 * @param name The name.
 * @return The function, or NULL.
 */
static const cs_scanned_function_t* find(const char* name) {
    for (size_t i = 0; i < scan.function_count; i++) {
        if (strcmp(scan.functions[i].name, name) == 0) {
            return &scan.functions[i];
        }
    }

    return NULL;
}

/**
 * Check that a text declares f, without defining it.
 * @param text The text.
 */
static void assert_declared(const char* text) {
    read(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(find("f"), text);
    TEST_ASSERT_FALSE_MESSAGE(find("f")->is_defined, text);
}

/**
 * Check that a text defines f.
 * @param text The text.
 */
static void assert_defined(const char* text) {
    read(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(find("f"), text);
    TEST_ASSERT_TRUE_MESSAGE(find("f")->is_defined, text);
}

/**
 * Check that a text has no function f.
 * @param text The text.
 */
static void assert_absent(const char* text) {
    read(text);
    TEST_ASSERT_NULL_MESSAGE(find("f"), text);
}

/**
 * Check that nothing can be added to a text.
 * @param line The line of the problem.
 * @param text The text.
 */
static void assert_problem(size_t line, const char* text) {
    csg_scanner_free_scan(&scan);
    scan = csg_scanner_scan_text(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(scan.problem, text);
    TEST_ASSERT_EQUAL_size_t(line, scan.problem_line);
}

/**
 * Every way to declare a function is recognised.
 */
static void test_declarations(void) {
    assert_declared("void f();");
    assert_declared("void f(void);");
    assert_declared("void\nf\n(\nvoid\n)\n;");
    assert_declared("void f() asm(\"f\");");
    assert_declared("int f(void) __asm__(\"f\");");
    assert_declared("extern \"C\" void f();");
    assert_declared("extern void f(void);");
    assert_declared("CS_API __attribute__((visibility(\"default\"))) int f(void) __attribute__((cold));");
    assert_declared("[[nodiscard]] int f() noexcept;");
    assert_declared("std::string f();");
    assert_declared("std::map<int, int> f();");
    assert_declared("const char* f(void);");
    assert_declared("decltype(g()) f();");
    assert_declared("struct A { int a; } f();");
    assert_declared("int a = 1, f();");
    assert_declared("int g(), f();");
    assert_declared("auto f() -> int;");
    assert_declared("void /* f */ f(/* nothing */);");
    assert_declared("Q_OBJECT\nvoid f();");
    assert_declared("MACRO(x)\nvoid f();");
    assert_declared("API MACRO(x)\nvoid f();");
}

/**
 * Every way to define a function is recognised, with its brace on any line, whatever comes before it.
 */
static void test_definitions(void) {
    assert_defined("void f() {}");
    assert_defined("void f(void)\n{\n}\n");
    assert_defined("int f() { if (1) { return 0; } return 1; }");
    assert_defined("extern \"C\" int f() { return 0; }");
    assert_defined("auto f() -> int { return 0; }");
    assert_defined("int f() noexcept(true) { return 0; }");
    assert_defined("TEST(a, b) { g(); }\nvoid f() {}");
    assert_defined("template <typename T = int> void g(T) {}\nvoid f() {}");
    assert_defined("template <int N, bool B = (N > 2)> void g() {}\nvoid f() {}");
    assert_defined("A& A::operator=(const A& a) { return *this; }\nvoid f() {}");
    assert_defined("A::A() : a{1}, b(2) {}\nvoid f() {}");
    assert_defined("int a[] = {1, 2};\nvoid f() {}");
    assert_defined("auto a = [](int b) { return b; };\nvoid f() {}");
    assert_defined("class A { void g() {} };\nvoid f() {}");
    assert_defined("enum class A : int { B };\nvoid f() {}");
    assert_defined("std::vector<int> a({1, 2});\nvoid f() {}");
    assert_defined("int a = 1'000'000;\nchar b = '\\'';\nvoid f() {}");
}

/**
 * A name in a comment, in a string, in a longer name or in a call is not a function.
 */
static void test_not_functions(void) {
    assert_absent("// void f();\n");
    assert_absent("// a \\\nvoid f();\n");
    assert_absent("/* void f();\n void f() {} */");
    assert_absent("const char* a = \"void f();\";");
    assert_absent("const char* a = \"\\\"; void f();\";");
    assert_absent("const char* a = R\"x( \" void f(); )\" )x\";");
    assert_absent("void ff(); void f1(); void _f(); void gf();");
    assert_absent("void g() { f(); }");
    assert_absent("void g() { void f(); }");
    assert_absent("int a = f();");
    assert_absent("int a = 1 + f(2), b = f();");
    assert_absent("void (*f)(void);");
    assert_absent("typedef void f(void);");
    assert_absent("using f = void();");
    assert_absent("void g(int f(int));");
    assert_absent("int f;");
    assert_absent("struct A { void f(); };");
    assert_absent("void A::f() {}");
    assert_absent("#define f() g()\n");
    assert_absent("#define g() \\\n void f();\n");
    assert_absent("#if 0\nvoid f();\nit's not code\n#endif\n");
    assert_absent("#if 0\n#if 1\n#else\nvoid f();\n#endif\n#endif\n");
}

/**
 * The other branch of #if 0 is read, and both branches of any other condition.
 */
static void test_conditions(void) {
    assert_declared("#if 0\n#else\nvoid f();\n#endif\n");
    assert_declared("#ifdef A\nvoid f();\n#endif\n");
    assert_declared("#ifdef A\n#else\nvoid f();\n#endif\n");
}

/**
 * The scanner knows what decides of the symbol of a function.
 */
static void test_plain_names(void) {
    read("void f(); extern \"C\" void g(); void h() asm(\"h\"); static void i(); inline void j() {}");
    TEST_ASSERT_FALSE(find("f")->is_extern_c || find("f")->label != NULL || find("f")->is_static || find("f")->is_inline);
    TEST_ASSERT_TRUE(find("g")->is_extern_c);
    TEST_ASSERT_EQUAL_STRING("h", find("h")->label);
    TEST_ASSERT_TRUE(find("i")->is_static);
    TEST_ASSERT_TRUE(find("j")->is_inline);

    read("#ifdef __cplusplus\nextern \"C\" {\n#endif\nvoid f();\nvoid g() {}\n#ifdef __cplusplus\n}\n#endif\nvoid h();");
    TEST_ASSERT_TRUE(find("f")->is_extern_c);
    TEST_ASSERT_TRUE(find("g")->is_extern_c && find("g")->is_defined);
    TEST_ASSERT_FALSE(find("h")->is_extern_c);

    read("extern \"C\" { extern \"C++\" { void f(); } }");
    TEST_ASSERT_FALSE(find("f")->is_extern_c);
}

/**
 * A word that may be a macro makes a function unsure, since it can hide extern "C" or a label.
 */
static void test_unsure(void) {
    read("void f(); static inline int g(void) { return 0; } int h() noexcept;");
    TEST_ASSERT_FALSE(find("f")->is_unsure || find("g")->is_unsure || find("h")->is_unsure);

    read("EXPORT void f(); void g() NAMED; void h();");
    TEST_ASSERT_TRUE(find("f")->is_unsure);
    TEST_ASSERT_TRUE(find("g")->is_unsure);
    TEST_ASSERT_FALSE(find("h")->is_unsure);

    read("void f();\nBEGIN_DECLS\nvoid g();\nvoid h();\n");
    TEST_ASSERT_FALSE(find("f")->is_unsure);
    TEST_ASSERT_TRUE(find("g")->is_unsure);
    TEST_ASSERT_TRUE(find("h")->is_unsure);
}

/**
 * A label is noted next to the name, which may be another one.
 */
static void test_other_label(void) {
    read("void startCamera() asm(\"cs_action_f\");");
    TEST_ASSERT_NULL(find("cs_action_f"));
    TEST_ASSERT_EQUAL_STRING("cs_action_f", find("startCamera")->label);
}

/**
 * The texts of a label are joined, each name keeps its place, and a label belongs to its own function only. What a call or a condition holds may be there
 * or not, except in #if 0.
 */
static void test_split_label(void) {
    read("void f() asm(UNDERSCORE \"a\"); void g() asm(\"_\" /* two */\n\"b\"); void h() asm(\"c\"); void i() asm(\"d\" END), j() asm(CS_ACTION_PREFIX \"e\");");
    TEST_ASSERT_EQUAL_STRING("\nUNDERSCORE\na", find("f")->label);
    TEST_ASSERT_EQUAL_STRING("_b", find("g")->label);
    TEST_ASSERT_EQUAL_STRING("c", find("h")->label);
    TEST_ASSERT_EQUAL_STRING("d\nEND\n", find("i")->label);
    TEST_ASSERT_EQUAL_STRING("cs_action_e", find("j")->label);

    read("void f() asm(\"\" TEXT(\"x\", y) \"a\"); void g() asm(LABEL); void h() asm(\"\" \"\"); void i(); void j() asm(\"a\" TEXT()); void k() asm(TEXT(a));");
    TEST_ASSERT_EQUAL_STRING(
        "\nTEXT\n\x01x\x02\x01\ny\n\x02"
        "a",
        find("f")->label);
    TEST_ASSERT_EQUAL_STRING("\nLABEL\n", find("g")->label);
    TEST_ASSERT_NULL(find("h")->label);
    TEST_ASSERT_NULL(find("i")->label);
    TEST_ASSERT_EQUAL_STRING("a\nTEXT\n\x01\x02", find("j")->label);
    TEST_ASSERT_EQUAL_STRING("\nTEXT\n\x01\na\n\x02", find("k")->label);

    read("void f() asm(\n#ifdef A\n\"a\"\n#else\n\"b\"\n#endif\n\"c\");\nvoid g() asm(\n#if 0\n\"a\"\n#else\n\"b\"\n#endif\n#pragma x\n\"c\" + 0);\nvoid h();\n");
    TEST_ASSERT_EQUAL_STRING(
        "\x01"
        "a\x02\x01"
        "b\x02"
        "c",
        find("f")->label);
    TEST_ASSERT_EQUAL_STRING(
        "\x01\x02\x01"
        "b\x02"
        "c",
        find("g")->label);
    TEST_ASSERT_NULL(find("h")->label);

    read("void f()\n#ifdef A\nasm(\"a\")\n#else\nasm(\"b\")\n#endif\n;\nvoid g()\n#ifdef A\n__attribute__((cold))\n#endif\n;\nvoid h() asm(\"a\x01z\\x02\");\nvoid i() asm(\"a\x01\");\n");
    TEST_ASSERT_EQUAL_STRING(
        "\x01"
        "a\x02\x01"
        "b\x02",
        find("f")->label);
    TEST_ASSERT_NULL(find("g")->label);
    TEST_ASSERT_EQUAL_STRING("\n\\\n", find("h")->label);
    TEST_ASSERT_EQUAL_STRING("a ", find("i")->label);
}

/**
 * The macros of the library declare and define a function, with what surrounds them.
 */
static void test_macros(void) {
    assert_declared("CS_ACTION(f);");
    TEST_ASSERT_EQUAL_INT(MACRO_ACTION, find("f")->macro);
    TEST_ASSERT_FALSE(find("f")->is_unsure);
    assert_declared("CS_EVALUATION( f ) ;");
    TEST_ASSERT_EQUAL_INT(MACRO_EVALUATION, find("f")->macro);
    assert_declared("extern \"C\" {\nCS_ACTION(f);\n}");
    TEST_ASSERT_TRUE(find("f")->is_extern_c);
    assert_declared("namespace a { CS_ACTION(f); }");
    assert_declared("static CS_ACTION(f);");
    TEST_ASSERT_TRUE(find("f")->is_static);
    assert_declared("CS_ACTION(g);\nvoid f();");
    TEST_ASSERT_EQUAL_INT(MACRO_NONE, find("f")->macro);

    assert_defined("CS_ACTION(f) {}");
    assert_defined("CS_EVALUATION(f)\n{\n    return g();\n}\n");
    assert_defined("CS_ACTION(g) {} CS_ACTION(/* the last */ f) {}");
    TEST_ASSERT_TRUE(find("g")->is_defined);

    assert_absent("void g() { CS_ACTION(f); }");
    assert_absent("#define CS_ACTION(f) void f(void)\nCS_ACTION();");
    assert_absent("OTHER_ACTION(f);");
}

/**
 * The place of each declaration is known, from its first word to the sign that ends it.
 */
static void test_places(void) {
    const char* text = "int a;\n/* c */ extern \"C\" void f() ;\nvoid g()\n{\n}\n";

    read(text);
    TEST_ASSERT_EQUAL_size_t((size_t)(strstr(text, "extern") - text), find("f")->start);
    TEST_ASSERT_EQUAL_size_t((size_t)(strstr(text, ";\nvoid") - text), find("f")->end);
    TEST_ASSERT_EQUAL_size_t((size_t)(strstr(text, "void g") - text), find("g")->start);
    TEST_ASSERT_EQUAL_size_t((size_t)(strchr(text, '{') - text), find("g")->end);
}

/**
 * A function of a namespace is another one, unless it has a plain name.
 */
static void test_namespaces(void) {
    assert_absent("namespace a { void f(); void f() {} }");
    assert_absent("namespace { void f() {} }");
    assert_declared("namespace a { namespace b { void f() asm(\"f\"); } }");
    TEST_ASSERT_TRUE(find("f")->is_in_namespace);
    assert_declared("namespace a { extern \"C\" { void f(); } }");
    assert_declared("using namespace std;\nvoid f();");
    TEST_ASSERT_FALSE(find("f")->is_in_namespace);
}

/**
 * A text whose braces or conditions do not agree is not completed, and the line is given.
 */
static void test_problems(void) {
    assert_problem(1, "void f() {");
    assert_problem(2, "\n}\n");
    assert_problem(2, "\nvoid f());\n");
    assert_problem(1, "void f(;");
    assert_problem(2, "\n/* f\n\n");
    assert_problem(1, "char* a = \"b;\n");
    assert_problem(2, "\n#endif\n");
    assert_problem(3, "#ifdef A\n\n");
    assert_problem(1, "// f \\");
}

/**
 * Lines are free outside of any declaration, comment, body, class and namespace, but free in extern "C".
 */
static void test_free_lines(void) {
    const char* text = "int a;\nint\nb;\n/* c\n */\nvoid f() {\n}\nnamespace d {\n}\nextern \"C\" {\nint e;\n}\n";
    const size_t lines[] = {1, 2, 4, 6, 8, 10, 11, 12, 13};
    size_t line = 1;
    size_t found = 0;

    read(text);

    for (size_t offset = 0; offset <= strlen(text); offset++) {
        if (found < scan.free_line_count && scan.free_lines[found].offset == offset) {
            TEST_ASSERT_TRUE(found < sizeof(lines) / sizeof(lines[0]));
            TEST_ASSERT_EQUAL_size_t(lines[found], line);
            while (found < scan.free_line_count && scan.free_lines[found].offset == offset) {
                found++;
            }
        }
        line += text[offset] == '\n';
    }

    TEST_ASSERT_EQUAL_size_t(scan.free_line_count, found);
}

/**
 * The comments that start a section are found, but not those that only mention it.
 */
static void test_markers(void) {
    read("/* STATE DEFINITION */\n// ---- TRANSITION DEFINITION ----\n/* the STATE DEFINITION */\n/**\n * VARIABLE DEFINITION\n */\n");
    TEST_ASSERT_EQUAL_size_t(3, scan.marker_count);
    TEST_ASSERT_EQUAL_INT(SECTION_STATE, scan.markers[0].section);
    TEST_ASSERT_EQUAL_INT(SECTION_TRANSITION, scan.markers[1].section);
    TEST_ASSERT_EQUAL_INT(SECTION_VARIABLE, scan.markers[2].section);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_declarations);
    RUN_TEST(test_definitions);
    RUN_TEST(test_not_functions);
    RUN_TEST(test_conditions);
    RUN_TEST(test_plain_names);
    RUN_TEST(test_unsure);
    RUN_TEST(test_other_label);
    RUN_TEST(test_split_label);
    RUN_TEST(test_macros);
    RUN_TEST(test_places);
    RUN_TEST(test_namespaces);
    RUN_TEST(test_problems);
    RUN_TEST(test_free_lines);
    RUN_TEST(test_markers);

    return UNITY_END();
}
