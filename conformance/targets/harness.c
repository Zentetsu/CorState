/*
 * File: harness.c
 * Created Date: Tuesday, December 22nd 2026, 2:14:03 pm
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

/*
 * Runs one machine on today's C version, through its public functions.
 *
 * Standard input:
 *   <call limit> <number of starts>
 *   S <id> <encapsulation> <has an action>
 *   F <exists> <number of answers> <answers...>       an evaluation function
 *   T <id> <idIn> <idOut> <number of its evaluation function>
 * with I for "inf". States and functions are numbered from 0 in that order.
 *
 * Standard output, one line per event, written at once so that a crash keeps them:
 *   E <n>            evaluation function n called
 *   A <n>            action of state n run
 *   (start-again)    the machine is started again
 *   refused | finished | error | limit
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "CorState.h"

#define MAX 32
#define MAX_ANSWERS 32

static int limit;
static int calls = 0;
static int answers[MAX][MAX_ANSWERS];
static int answerCount[MAX];
static int exists[MAX];
static int nextAnswer[MAX];

/**
 * Count a call, and stop the program when the limit is passed.
 */
static void count(void) {
    if (calls++ >= limit) {
        puts("limit");
        exit(0);
    }
}

/**
 * Report the call of an action.
 * @param n The number of the action.
 */
static void runAction(int n) {
    count();
    printf("A %d\n", n);
}

/**
 * Report the call of an evaluation, and give its next answer.
 * @param n The number of the evaluation.
 * @return The answer.
 */
static int runEvaluation(int n) {
    count();
    printf("E %d\n", n);
    int answer = answers[n][nextAnswer[n]];
    if (nextAnswer[n] < answerCount[n] - 1) nextAnswer[n]++;
    return answer;
}

/* The library calls functions without arguments: one pair per number is needed. */
#define PAIR(n)                                   \
    static void action##n(void) { runAction(n); } \
    static int evaluation##n(void) { return runEvaluation(n); }
#define ALL(X) X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) X(16) X(17) X(18) X(19) X(20) X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29) X(30) X(31)
ALL(PAIR)

#define ACTION(n) action##n,
#define EVALUATION(n) evaluation##n,
static void (*actions[MAX])(void) = {ALL(ACTION)};
static int (*evaluations[MAX])(void) = {ALL(EVALUATION)};

/**
 * Stop the program because of its input.
 * @param message The reason.
 */
static void fail(const char* message) {
    fprintf(stderr, "harness: %s\n", message);
    exit(2);
}

/**
 * Read an end of a transition.
 * @param infinity The value of the end "inf".
 * @return The value of the end.
 */
static int readEnd(int infinity) {
    char word[16];
    if (scanf("%15s", word) != 1) fail("bad input");
    return strcmp(word, "I") == 0 ? infinity : atoi(word);
}

/**
 * Build the machine of the standard input and run it. A missing action stays NULL, as loadJSONFile leaves it. The
 * integrity is checked before each start, because start gives the same code for a refused machine and for a blocked one.
 * @return 0, or 2 when the input is wrong.
 */
int main(void) {
    int starts, id, encapsulation, known;
    int stateCount = 0, functionCount = 0;
    char kind[4];

    setvbuf(stdout, NULL, _IONBF, 0);
    if (scanf("%d %d", &limit, &starts) != 2) fail("bad input");

    StateMachine* sm = createStateMachine("conformance");

    while (scanf("%3s", kind) == 1) {
        if (stateCount == MAX || functionCount == MAX) fail("machine too large");
        if (kind[0] == 'S') {
            if (scanf("%d %d %d", &id, &encapsulation, &known) != 3) fail("bad input");
            State* state = createState();
            state->id = id;
            setStEncapsulatedModule(state, encapsulation);
            if (known) setStAction(state, actions[stateCount]);
            addState(sm, state, 0);
            stateCount++;
        } else if (kind[0] == 'F') {
            int n = functionCount++;
            if (scanf("%d %d", &exists[n], &answerCount[n]) != 2) fail("bad input");
            if (answerCount[n] < 1 || answerCount[n] > MAX_ANSWERS) fail("too many answers");
            for (int i = 0; i < answerCount[n]; i++) {
                if (scanf("%d", &answers[n][i]) != 1) fail("bad input");
            }
        } else {
            int n;
            if (scanf("%d", &id) != 1) fail("bad input");
            int idIn = readEnd(INT_INFINITY);
            int idOut = readEnd(-INT_INFINITY);
            if (scanf("%d", &n) != 1) fail("bad input");
            Transition* transition = createTransition();
            transition->id = id;
            setTrInOutID(transition, idIn, idOut);
            if (exists[n]) setEvaluation(transition, evaluations[n]);
            addTransition(sm, transition, 0);
        }
    }

    int status = 0;
    for (int i = 0; i < starts; i++) {
        if (i > 0) puts("(start-again)");
        if (!checkStateMachineIntegrity(sm)) {
            puts("refused");
            return 0;
        }
        status = start(sm);
    }
    puts(status == 0 ? "finished" : "error");
    return 0;
}
