/*
 * File: test_scanner.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Fri Dec 25 2026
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

static Scan scan;

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Free the scan after each test.
 */
void tearDown(void) { freeScan(&scan); }

/**
 * Scan a text, which must be readable, in the place of the last one.
 * @param text The text.
 */
static void read(const char* text) {
    freeScan(&scan);
    scan = scanText(text);
    TEST_ASSERT_NULL_MESSAGE(scan.m_problem, text);
}

/**
 * Find a function in the scan.
 * @param name The name.
 * @return The function, or NULL.
 */
static const ScannedFunction* find(const char* name) {
    for (size_t i = 0; i < scan.m_functionCount; i++) {
        if (strcmp(scan.m_functions[i].m_name, name) == 0) {
            return &scan.m_functions[i];
        }
    }

    return NULL;
}

/**
 * Check that a text declares f, without defining it.
 * @param text The text.
 */
static void assertDeclared(const char* text) {
    read(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(find("f"), text);
    TEST_ASSERT_FALSE_MESSAGE(find("f")->m_isDefined, text);
}

/**
 * Check that a text defines f.
 * @param text The text.
 */
static void assertDefined(const char* text) {
    read(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(find("f"), text);
    TEST_ASSERT_TRUE_MESSAGE(find("f")->m_isDefined, text);
}

/**
 * Check that a text has no function f.
 * @param text The text.
 */
static void assertAbsent(const char* text) {
    read(text);
    TEST_ASSERT_NULL_MESSAGE(find("f"), text);
}

/**
 * Check that nothing can be added to a text.
 * @param line The line of the problem.
 * @param text The text.
 */
static void assertProblem(size_t line, const char* text) {
    freeScan(&scan);
    scan = scanText(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(scan.m_problem, text);
    TEST_ASSERT_EQUAL_size_t(line, scan.m_problemLine);
}

/**
 * Every way to declare a function is recognised.
 */
static void testDeclarations(void) {
    assertDeclared("void f();");
    assertDeclared("void f(void);");
    assertDeclared("void\nf\n(\nvoid\n)\n;");
    assertDeclared("void f() asm(\"f\");");
    assertDeclared("int f(void) __asm__(\"f\");");
    assertDeclared("extern \"C\" void f();");
    assertDeclared("extern void f(void);");
    assertDeclared("CS_API __attribute__((visibility(\"default\"))) int f(void) __attribute__((cold));");
    assertDeclared("[[nodiscard]] int f() noexcept;");
    assertDeclared("std::string f();");
    assertDeclared("std::map<int, int> f();");
    assertDeclared("const char* f(void);");
    assertDeclared("decltype(g()) f();");
    assertDeclared("struct A { int a; } f();");
    assertDeclared("int a = 1, f();");
    assertDeclared("int g(), f();");
    assertDeclared("auto f() -> int;");
    assertDeclared("void /* f */ f(/* nothing */);");
    assertDeclared("Q_OBJECT\nvoid f();");
    assertDeclared("MACRO(x)\nvoid f();");
    assertDeclared("API MACRO(x)\nvoid f();");
}

/**
 * Every way to define a function is recognised, with its brace on any line, whatever comes before it.
 */
static void testDefinitions(void) {
    assertDefined("void f() {}");
    assertDefined("void f(void)\n{\n}\n");
    assertDefined("int f() { if (1) { return 0; } return 1; }");
    assertDefined("extern \"C\" int f() { return 0; }");
    assertDefined("auto f() -> int { return 0; }");
    assertDefined("int f() noexcept(true) { return 0; }");
    assertDefined("TEST(a, b) { g(); }\nvoid f() {}");
    assertDefined("template <typename T = int> void g(T) {}\nvoid f() {}");
    assertDefined("template <int N, bool B = (N > 2)> void g() {}\nvoid f() {}");
    assertDefined("A& A::operator=(const A& a) { return *this; }\nvoid f() {}");
    assertDefined("A::A() : a{1}, b(2) {}\nvoid f() {}");
    assertDefined("int a[] = {1, 2};\nvoid f() {}");
    assertDefined("auto a = [](int b) { return b; };\nvoid f() {}");
    assertDefined("class A { void g() {} };\nvoid f() {}");
    assertDefined("enum class A : int { B };\nvoid f() {}");
    assertDefined("std::vector<int> a({1, 2});\nvoid f() {}");
    assertDefined("int a = 1'000'000;\nchar b = '\\'';\nvoid f() {}");
}

/**
 * A name in a comment, in a string, in a longer name or in a call is not a function.
 */
static void testNotFunctions(void) {
    assertAbsent("// void f();\n");
    assertAbsent("// a \\\nvoid f();\n");
    assertAbsent("/* void f();\n void f() {} */");
    assertAbsent("const char* a = \"void f();\";");
    assertAbsent("const char* a = \"\\\"; void f();\";");
    assertAbsent("const char* a = R\"x( \" void f(); )\" )x\";");
    assertAbsent("void ff(); void f1(); void _f(); void gf();");
    assertAbsent("void g() { f(); }");
    assertAbsent("void g() { void f(); }");
    assertAbsent("int a = f();");
    assertAbsent("int a = 1 + f(2), b = f();");
    assertAbsent("void (*f)(void);");
    assertAbsent("typedef void f(void);");
    assertAbsent("using f = void();");
    assertAbsent("void g(int f(int));");
    assertAbsent("int f;");
    assertAbsent("struct A { void f(); };");
    assertAbsent("void A::f() {}");
    assertAbsent("#define f() g()\n");
    assertAbsent("#define g() \\\n void f();\n");
    assertAbsent("#if 0\nvoid f();\nit's not code\n#endif\n");
    assertAbsent("#if 0\n#if 1\n#else\nvoid f();\n#endif\n#endif\n");
}

/**
 * The other branch of #if 0 is read, and both branches of any other condition.
 */
static void testConditions(void) {
    assertDeclared("#if 0\n#else\nvoid f();\n#endif\n");
    assertDeclared("#ifdef A\nvoid f();\n#endif\n");
    assertDeclared("#ifdef A\n#else\nvoid f();\n#endif\n");
}

/**
 * The scanner knows what decides of the symbol of a function.
 */
static void testPlainNames(void) {
    read("void f(); extern \"C\" void g(); void h() asm(\"h\"); static void i(); inline void j() {}");
    TEST_ASSERT_FALSE(find("f")->m_isExternC || find("f")->m_label != NULL || find("f")->m_isStatic || find("f")->m_isInline);
    TEST_ASSERT_TRUE(find("g")->m_isExternC);
    TEST_ASSERT_EQUAL_STRING("h", find("h")->m_label);
    TEST_ASSERT_TRUE(find("i")->m_isStatic);
    TEST_ASSERT_TRUE(find("j")->m_isInline);

    read("#ifdef __cplusplus\nextern \"C\" {\n#endif\nvoid f();\nvoid g() {}\n#ifdef __cplusplus\n}\n#endif\nvoid h();");
    TEST_ASSERT_TRUE(find("f")->m_isExternC);
    TEST_ASSERT_TRUE(find("g")->m_isExternC && find("g")->m_isDefined);
    TEST_ASSERT_FALSE(find("h")->m_isExternC);

    read("extern \"C\" { extern \"C++\" { void f(); } }");
    TEST_ASSERT_FALSE(find("f")->m_isExternC);
}

/**
 * A word that may be a macro makes a function unsure, since it can hide extern "C" or a label.
 */
static void testUnsure(void) {
    read("void f(); static inline int g(void) { return 0; } int h() noexcept;");
    TEST_ASSERT_FALSE(find("f")->m_isUnsure || find("g")->m_isUnsure || find("h")->m_isUnsure);

    read("EXPORT void f(); void g() NAMED; void h();");
    TEST_ASSERT_TRUE(find("f")->m_isUnsure);
    TEST_ASSERT_TRUE(find("g")->m_isUnsure);
    TEST_ASSERT_FALSE(find("h")->m_isUnsure);

    read("void f();\nBEGIN_DECLS\nvoid g();\nvoid h();\n");
    TEST_ASSERT_FALSE(find("f")->m_isUnsure);
    TEST_ASSERT_TRUE(find("g")->m_isUnsure);
    TEST_ASSERT_TRUE(find("h")->m_isUnsure);
}

/**
 * A label is noted next to the name, which may be another one.
 */
static void testOtherLabel(void) {
    read("void startCamera() asm(\"csAction_f\");");
    TEST_ASSERT_NULL(find("csAction_f"));
    TEST_ASSERT_EQUAL_STRING("csAction_f", find("startCamera")->m_label);
}

/**
 * The texts of a label are joined, each name keeps its place, and a label belongs to its own function only. What a call or a condition holds may be there
 * or not, except in #if 0.
 */
static void testSplitLabel(void) {
    read("void f() asm(UNDERSCORE \"a\"); void g() asm(\"_\" /* two */\n\"b\"); void h() asm(\"c\"); void i() asm(\"d\" END), j() asm(CS_ACTION_PREFIX \"e\");");
    TEST_ASSERT_EQUAL_STRING("\nUNDERSCORE\na", find("f")->m_label);
    TEST_ASSERT_EQUAL_STRING("_b", find("g")->m_label);
    TEST_ASSERT_EQUAL_STRING("c", find("h")->m_label);
    TEST_ASSERT_EQUAL_STRING("d\nEND\n", find("i")->m_label);
    TEST_ASSERT_EQUAL_STRING("csAction_e", find("j")->m_label);

    read("void f() asm(\"\" TEXT(\"x\", y) \"a\"); void g() asm(LABEL); void h() asm(\"\" \"\"); void i(); void j() asm(\"a\" TEXT()); void k() asm(TEXT(a));");
    TEST_ASSERT_EQUAL_STRING(
        "\nTEXT\n\x01x\x02\x01\ny\n\x02"
        "a",
        find("f")->m_label);
    TEST_ASSERT_EQUAL_STRING("\nLABEL\n", find("g")->m_label);
    TEST_ASSERT_NULL(find("h")->m_label);
    TEST_ASSERT_NULL(find("i")->m_label);
    TEST_ASSERT_EQUAL_STRING("a\nTEXT\n\x01\x02", find("j")->m_label);
    TEST_ASSERT_EQUAL_STRING("\nTEXT\n\x01\na\n\x02", find("k")->m_label);

    read("void f() asm(\n#ifdef A\n\"a\"\n#else\n\"b\"\n#endif\n\"c\");\nvoid g() asm(\n#if 0\n\"a\"\n#else\n\"b\"\n#endif\n#pragma x\n\"c\" + 0);\nvoid h();\n");
    TEST_ASSERT_EQUAL_STRING(
        "\x01"
        "a\x02\x01"
        "b\x02"
        "c",
        find("f")->m_label);
    TEST_ASSERT_EQUAL_STRING(
        "\x01\x02\x01"
        "b\x02"
        "c",
        find("g")->m_label);
    TEST_ASSERT_NULL(find("h")->m_label);

    read("void f()\n#ifdef A\nasm(\"a\")\n#else\nasm(\"b\")\n#endif\n;\nvoid g()\n#ifdef A\n__attribute__((cold))\n#endif\n;\nvoid h() asm(\"a\x01z\\x02\");\nvoid i() asm(\"a\x01\");\n");
    TEST_ASSERT_EQUAL_STRING(
        "\x01"
        "a\x02\x01"
        "b\x02",
        find("f")->m_label);
    TEST_ASSERT_NULL(find("g")->m_label);
    TEST_ASSERT_EQUAL_STRING("\n\\\n", find("h")->m_label);
    TEST_ASSERT_EQUAL_STRING("a ", find("i")->m_label);
}

/**
 * The macros of the library declare and define a function, with what surrounds them.
 */
static void testMacros(void) {
    assertDeclared("CS_ACTION(f);");
    TEST_ASSERT_EQUAL_INT(MACRO_ACTION, find("f")->m_macro);
    TEST_ASSERT_FALSE(find("f")->m_isUnsure);
    assertDeclared("CS_EVALUATION( f ) ;");
    TEST_ASSERT_EQUAL_INT(MACRO_EVALUATION, find("f")->m_macro);
    assertDeclared("extern \"C\" {\nCS_ACTION(f);\n}");
    TEST_ASSERT_TRUE(find("f")->m_isExternC);
    assertDeclared("namespace a { CS_ACTION(f); }");
    assertDeclared("static CS_ACTION(f);");
    TEST_ASSERT_TRUE(find("f")->m_isStatic);
    assertDeclared("CS_ACTION(g);\nvoid f();");
    TEST_ASSERT_EQUAL_INT(MACRO_NONE, find("f")->m_macro);

    assertDefined("CS_ACTION(f) {}");
    assertDefined("CS_EVALUATION(f)\n{\n    return g();\n}\n");
    assertDefined("CS_ACTION(g) {} CS_ACTION(/* the last */ f) {}");
    TEST_ASSERT_TRUE(find("g")->m_isDefined);

    assertAbsent("void g() { CS_ACTION(f); }");
    assertAbsent("#define CS_ACTION(f) void f(void)\nCS_ACTION();");
    assertAbsent("OTHER_ACTION(f);");
}

/**
 * The place of each declaration is known, from its first word to the sign that ends it.
 */
static void testPlaces(void) {
    const char* text = "int a;\n/* c */ extern \"C\" void f() ;\nvoid g()\n{\n}\n";

    read(text);
    TEST_ASSERT_EQUAL_size_t((size_t)(strstr(text, "extern") - text), find("f")->m_start);
    TEST_ASSERT_EQUAL_size_t((size_t)(strstr(text, ";\nvoid") - text), find("f")->m_end);
    TEST_ASSERT_EQUAL_size_t((size_t)(strstr(text, "void g") - text), find("g")->m_start);
    TEST_ASSERT_EQUAL_size_t((size_t)(strchr(text, '{') - text), find("g")->m_end);
}

/**
 * A function of a namespace is another one, unless it has a plain name.
 */
static void testNamespaces(void) {
    assertAbsent("namespace a { void f(); void f() {} }");
    assertAbsent("namespace { void f() {} }");
    assertDeclared("namespace a { namespace b { void f() asm(\"f\"); } }");
    TEST_ASSERT_TRUE(find("f")->m_isInNamespace);
    assertDeclared("namespace a { extern \"C\" { void f(); } }");
    assertDeclared("using namespace std;\nvoid f();");
    TEST_ASSERT_FALSE(find("f")->m_isInNamespace);
}

/**
 * A text whose braces or conditions do not agree is not completed, and the line is given.
 */
static void testProblems(void) {
    assertProblem(1, "void f() {");
    assertProblem(2, "\n}\n");
    assertProblem(2, "\nvoid f());\n");
    assertProblem(1, "void f(;");
    assertProblem(2, "\n/* f\n\n");
    assertProblem(1, "char* a = \"b;\n");
    assertProblem(2, "\n#endif\n");
    assertProblem(3, "#ifdef A\n\n");
    assertProblem(1, "// f \\");
}

/**
 * Lines are free outside of any declaration, comment, body, class and namespace, but free in extern "C".
 */
static void testFreeLines(void) {
    const char* text = "int a;\nint\nb;\n/* c\n */\nvoid f() {\n}\nnamespace d {\n}\nextern \"C\" {\nint e;\n}\n";
    const size_t lines[] = {1, 2, 4, 6, 8, 10, 11, 12, 13};
    size_t line = 1;
    size_t found = 0;

    read(text);

    for (size_t offset = 0; offset <= strlen(text); offset++) {
        if (found < scan.m_freeLineCount && scan.m_freeLines[found].m_offset == offset) {
            TEST_ASSERT_TRUE(found < sizeof(lines) / sizeof(lines[0]));
            TEST_ASSERT_EQUAL_size_t(lines[found], line);
            while (found < scan.m_freeLineCount && scan.m_freeLines[found].m_offset == offset) {
                found++;
            }
        }
        line += text[offset] == '\n';
    }

    TEST_ASSERT_EQUAL_size_t(scan.m_freeLineCount, found);
}

/**
 * The comments that start a section are found, but not those that only mention it.
 */
static void testMarkers(void) {
    read("/* STATE DEFINITION */\n// ---- TRANSITION DEFINITION ----\n/* the STATE DEFINITION */\n/**\n * VARIABLE DEFINITION\n */\n");
    TEST_ASSERT_EQUAL_size_t(3, scan.m_markerCount);
    TEST_ASSERT_EQUAL_INT(SECTION_STATE, scan.m_markers[0].m_section);
    TEST_ASSERT_EQUAL_INT(SECTION_TRANSITION, scan.m_markers[1].m_section);
    TEST_ASSERT_EQUAL_INT(SECTION_VARIABLE, scan.m_markers[2].m_section);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testDeclarations);
    RUN_TEST(testDefinitions);
    RUN_TEST(testNotFunctions);
    RUN_TEST(testConditions);
    RUN_TEST(testPlainNames);
    RUN_TEST(testUnsure);
    RUN_TEST(testOtherLabel);
    RUN_TEST(testSplitLabel);
    RUN_TEST(testMacros);
    RUN_TEST(testPlaces);
    RUN_TEST(testNamespaces);
    RUN_TEST(testProblems);
    RUN_TEST(testFreeLines);
    RUN_TEST(testMarkers);

    return UNITY_END();
}
