// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
/*
 * Two stacks on one core, switched by hand (AArch64): VICE's main loop never returns, so it runs on a stack of
 * its own and hands the core back once a frame (machine/c64.c). Only the registers a call must keep are saved
 * (x19-x30, sp, d8-d15): a switch is a function call to both sides.
 */
#ifndef RASPMETAL_COTHREAD_H
#define RASPMETAL_COTHREAD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { uint64_t regs[21]; } cothread_t;   // x19-x30, sp, d8-d15

// Saves the running side in from and resumes to
void cothread_switch(cothread_t *from, cothread_t *to);
// Makes co ready to run entry(arg) on the stack [stack, stack + size); entry must never return
void cothread_init(cothread_t *co, void *stack, size_t size, void (*entry)(void *), void *arg);

#ifdef __cplusplus
}
#endif

#endif
