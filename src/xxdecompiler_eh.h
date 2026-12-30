/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_EH_INTERNAL_H
#define XXDECOMPILER_EH_INTERNAL_H
#include "xxdecompiler/xxdecompiler_eh.h"
#include "xxdecompiler/xxdecompiler_source.h"

#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
/* The edges of a bounded indirect jump, used both to infer EH states and to
 * make a private copy of the dispatch for each flattened handler. */
typedef struct xdc_eh_dispatch {
    xdc_x86_switch table;
    uint64_t targets[1024];
} xdc_eh_dispatch;
bool xdc_eh_switch(const xxdecompiler_eh_code *, uint64_t at, uint64_t low, uint64_t end, xdc_x86_met, const void *, xdc_eh_dispatch *);
#endif

/* The text: why C cannot say it (one line, cut to `size`), and the comment
 * that stands above a partial result (malloc'ed, NULL without memory). */
void xdc_eh_reason(const xxdecompiler_eh_function *, char *text, size_t size);
char *xdc_eh_note(const xxdecompiler_eh_function *);
#endif
