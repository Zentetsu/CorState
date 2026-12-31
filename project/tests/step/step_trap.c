/*
 * File: step_trap.c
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

/* For the names of the system calls, and for the memory functions that are not in C11. */
#define _GNU_SOURCE

#include "step/step_trap.h"

#include <errno.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

enum { CODE_NOTHING = 0, CODE_MEMORY = 1, CODE_UNAVAILABLE = 2 };

/* The functions of the C library that do the work of those below. */
extern void* system_malloc(size_t size) __asm__("__libc_malloc");
extern void* system_calloc(size_t count, size_t size) __asm__("__libc_calloc");
extern void* system_realloc(void* memory, size_t size) __asm__("__libc_realloc");
extern void* system_memalign(size_t alignment, size_t size) __asm__("__libc_memalign");
extern void system_free(void* memory) __asm__("__libc_free");

static bool is_trap_set = false;
static int memory_count = 0;

/* The functions below take the place of those of the C library in the whole process: the dynamic loader gives them to the
 * C library too, for open_memstream, strdup or fopen. */

/**
 * Count a call to malloc.
 * @param size The size.
 * @return The memory.
 */
void* malloc(size_t size) {
    memory_count += is_trap_set;

    return system_malloc(size);
}

/**
 * Count a call to calloc.
 * @param count The number of elements.
 * @param size The size of an element.
 * @return The memory.
 */
void* calloc(size_t count, size_t size) {
    memory_count += is_trap_set;

    return system_calloc(count, size);
}

/**
 * Count a call to realloc.
 * @param memory The memory to change, or NULL.
 * @param size The size.
 * @return The memory.
 */
void* realloc(void* memory, size_t size) {
    memory_count += is_trap_set;

    return system_realloc(memory, size);
}

/**
 * Count a call to free.
 * @param memory The memory, or NULL.
 */
void free(void* memory) {
    memory_count += is_trap_set;
    system_free(memory);
}

/**
 * Count a call to memalign.
 * @param alignment The alignment.
 * @param size The size.
 * @return The memory.
 */
void* memalign(size_t alignment, size_t size) {
    memory_count += is_trap_set;

    return system_memalign(alignment, size);
}

/**
 * Count a call to aligned_alloc.
 * @param alignment The alignment.
 * @param size The size.
 * @return The memory.
 */
void* aligned_alloc(size_t alignment, size_t size) { return memalign(alignment, size); }

/**
 * Count a call to posix_memalign.
 * @param memory Receives the memory.
 * @param alignment The alignment.
 * @param size The size.
 * @return 0, or ENOMEM.
 */
int posix_memalign(void** memory, size_t alignment, size_t size) {
    *memory = memalign(alignment, size);

    return *memory != NULL ? 0 : ENOMEM;
}

/**
 * Forbid every system call to this process, except the one that ends it, and the one that reads the clock: the C library reads it
 * without any, but not on every system.
 * @return Whether it was done.
 */
static bool forbid_system_calls(void) {
    struct sock_filter instructions[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_exit_group, 1, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_clock_gettime, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
    };
    struct sock_fprog program = {sizeof(instructions) / sizeof(instructions[0]), instructions};

    return prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0 && prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program) == 0;
}

/**
 * Run a function in this process, then end it. Nothing is buffered any more, so that printing is a system call at once.
 * @param run The function.
 */
static void run_in_child(void (*run)(void)) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    if (!forbid_system_calls()) {
        _exit(CODE_UNAVAILABLE);
    }

    is_trap_set = true;
    run();
    is_trap_set = false;
    _exit(memory_count > 0 ? CODE_MEMORY : CODE_NOTHING);
}

cs_trap_result_t cs_step_trap_run(void (*run)(void)) {
    int status = 0;

    fflush(NULL);
    pid_t child = fork();

    if (child == 0) {
        run_in_child(run);
    }

    if (child < 0 || waitpid(child, &status, 0) != child) {
        return TRAP_UNAVAILABLE;
    }

    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGSYS) {
        return TRAP_SYSTEM;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) == CODE_UNAVAILABLE) {
        return TRAP_UNAVAILABLE;
    }

    return WEXITSTATUS(status) == CODE_MEMORY ? TRAP_MEMORY : TRAP_NOTHING;
}
