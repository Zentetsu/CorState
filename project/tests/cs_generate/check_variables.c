/*
 * File: check_variables.c
 * Created Date: Wednesday, December 23rd 2026, 10:05:00 am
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

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* The variables with the types of the table. The header that the command wrote is included before this file by the compiler
 * (project/tests/CMakeLists.txt), so another type does not compile. */
extern bool enabled, disabled;
extern int one, hundred, minusZero, maximum, minimum;
extern double half, tenth, sum, beyond, light;
extern const char* text;

static const char* const* const texts[] = {&text};
static const bool* const flags[] = {&enabled, &disabled};
static const int* const integers[] = {&one, &hundred, &minusZero, &maximum, &minimum};
static const double* const reals[] = {&half, &tenth, &sum, &beyond, &light};

/**
 * Compare the variables that cs_generate wrote, once compiled, with the values of the machine file.
 * @return The number of wrong values.
 */
int main(void) {
    const int wanted_integers[] = {1, 100, 0, 2147483647, -2147483647 - 1};
    const double wanted_reals[] = {0.5, -0.1, 0.30000000000000004, 2147483646.5, 1.5e-300};
    int wrong_count = !*flags[0] + *flags[1];

    for (int i = 0; i < 5; i++) {
        wrong_count += *integers[i] != wanted_integers[i];
        wrong_count += memcmp(reals[i], &wanted_reals[i], sizeof(double)) != 0;
    }

    wrong_count += strcmp(*texts[0], "caf\303\251 \"1\"") != 0;
    printf("%d wrong values\n", wrong_count);

    return wrong_count;
}
