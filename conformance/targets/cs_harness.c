/*
 * File: csHarness.c
 * Created Date: Tuesday, December 22nd 2026, 3:41:28 pm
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

/*
 * Runs one machine on the C library of this repository, through its public functions.
 *
 * Arguments: <JSON file> <strict> <number of starts> <steps for each start, or 0 to run until the end>
 *            <function that requests a stop: A<n>, E<n> or -> [<trace file> <size of the trace> <grouped>]
 *
 * The file names the functions csAction<n> and csEvaluation<n>, numbered from 0. Standard input, one line per
 * evaluation, in that order:
 *   <number of answers> <answers...>
 *
 * Standard output, one line per event, written at once so that a crash keeps them:
 *   E <n>            evaluation n called
 *   A <n>            action n run
 *   step             a step is over
 *   (start-again)    the machine is started again
 *   refused | finished | error | running | endless
 *   blocked <id>     the state named by the error, -1 for none
 *   code <number>    the code of the error, 0 for none
 *   message          followed by the text of the error, up to the end
 */

#include <stdio.h>
#include <stdlib.h>

#include "corstate/corstate.h"

#define MAX 32
#define MAX_ANSWERS 32
#define MAX_STEPS 1000

static int answers[MAX][MAX_ANSWERS];
static int answerCount[MAX];
static int nextAnswer[MAX];
static StateMachine* sm = NULL;
static char stopLetter = '-';
static int stopNumber = -1;

/**
 * Request a stop, if the function that is running is the one that must do it.
 * @param letter A for an action, E for an evaluation.
 * @param n The number of the function.
 */
static void stopIfAsked(char letter, int n) {
    if (letter == stopLetter && n == stopNumber) {
        csStop(sm);
    }
}

/**
 * Report the call of an action.
 * @param n The number of the action.
 */
static void logAction(int n) {
    printf("A %d\n", n);
    stopIfAsked('A', n);
}

/**
 * Report the call of an evaluation, and give its next answer. The last answer repeats.
 * @param n The number of the evaluation.
 * @return The answer.
 */
static int logEvaluation(int n) {
    printf("E %d\n", n);
    int answer = answers[n][nextAnswer[n]];
    if (nextAnswer[n] < answerCount[n] - 1) {
        nextAnswer[n]++;
    }
    stopIfAsked('E', n);
    return answer;
}

/* The library finds functions without arguments by their names: one pair per number is needed. */
#define PAIR(n)                              \
    CS_ACTION(csAction##n) { logAction(n); } \
    CS_EVALUATION(csEvaluation##n) { return logEvaluation(n); }
PAIR(0)
PAIR(1)
PAIR(2)
PAIR(3)
PAIR(4)
PAIR(5)
PAIR(6)
PAIR(7)
PAIR(8)
PAIR(9)
PAIR(10)
PAIR(11)
PAIR(12)
PAIR(13)
PAIR(14)
PAIR(15)
PAIR(16)
PAIR(17)
PAIR(18)
PAIR(19)
PAIR(20)
PAIR(21)
PAIR(22)
PAIR(23)
PAIR(24)
PAIR(25)
PAIR(26)
PAIR(27)
PAIR(28)
PAIR(29)
PAIR(30)
PAIR(31)

/**
 * Read the answers of the evaluations from the standard input.
 * @return Whether the input was right.
 */
static bool readAnswers(void) {
    int count = 0;

    for (int n = 0; scanf("%d", &count) == 1; n++) {
        if (n == MAX || count < 1 || count > MAX_ANSWERS) {
            return false;
        }

        answerCount[n] = count;
        for (int i = 0; i < count; i++) {
            if (scanf("%d", &answers[n][i]) != 1) {
                return false;
            }
        }
    }

    return true;
}

/**
 * Run a machine step by step, from where it is.
 * @param steps The number of steps, or 0 to run until the end.
 * @return The word for the result.
 */
static const char* runSteps(int steps) {
    const char* words[] = {"running", "finished", "error"};
    CsStatus status = CS_STATUS_RUNNING;

    for (int i = 0; i < (steps > 0 ? steps : MAX_STEPS); i++) {
        status = csStep(sm);
        puts("step");
        if (steps == 0 && status != CS_STATUS_RUNNING) {
            break;
        }
    }

    return steps == 0 && status == CS_STATUS_RUNNING ? "endless" : words[status];
}

/**
 * Load the machine and run it as many times as asked.
 * @param argc The number of arguments.
 * @param argv The arguments described at the top of this file.
 * @return 0, 2 when the arguments or the input are wrong, or 3 when the trace cannot be recorded or saved.
 */
int main(int argc, char* argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);
    bool isTraced = argc == 9;
    if ((argc != 6 && !isTraced) || !readAnswers()) {
        fputs("csHarness: bad input\n", stderr);
        return 2;
    }

    stopLetter = argv[5][0];
    stopNumber = atoi(argv[5] + 1);
    sm = csCreateStateMachine("conformance");
    CsError error = csLoadJSONFile(sm, argv[1], atoi(argv[2]) != 0);

    if (error != CS_ERR_OK) {
        puts("refused");
    } else {
        const char* result = "";
        if (isTraced && csStartTrace(sm, atoi(argv[7]), atoi(argv[8]) != 0) != CS_ERR_OK) {
            return 3;
        }
        for (int i = 0; i < atoi(argv[3]); i++) {
            if (i > 0) {
                puts("(start-again)");
                csRestart(sm);
            }
            result = runSteps(atoi(argv[4]));
        }
        puts(result);
        if (isTraced && csSaveTrace(sm, argv[6]) != CS_ERR_OK) {
            return 3;
        }
    }

    printf("blocked %d\ncode %d\nmessage\n%s", csGetError(sm)->m_stateId, csGetError(sm)->m_code, csGetError(sm)->m_message);
    csFreeStateMachine(&sm);

    return 0;
}
