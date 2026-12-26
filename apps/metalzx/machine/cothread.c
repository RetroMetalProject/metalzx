// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
// machine/cothread.h's set-up: a new side starts in cothread_start (cothread_switch.S) on its own stack
#include <string.h>
#include "cothread.h"

extern void cothread_start(void);

void cothread_init(cothread_t *co, void *stack, size_t size, void (*entry)(void *), void *arg)
{
    memset(co, 0, sizeof *co);
    co->regs[0] = (uint64_t)(uintptr_t)entry;                       // x19
    co->regs[1] = (uint64_t)(uintptr_t)arg;                         // x20
    co->regs[11] = (uint64_t)(uintptr_t)cothread_start;             // x30
    co->regs[12] = ((uint64_t)(uintptr_t)stack + size) & ~(uint64_t)15;   // sp, 16-byte aligned
}
