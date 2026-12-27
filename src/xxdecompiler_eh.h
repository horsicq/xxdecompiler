/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_EH_INTERNAL_H
#define XXDECOMPILER_EH_INTERNAL_H
#include "xxdecompiler/xxdecompiler_eh.h"
#include "xxdecompiler/xxdecompiler_source.h"


/* The text: why C cannot say it (one line, cut to `size`), and the comment
 * that stands above a partial result (malloc'ed, NULL without memory). */
void xdc_eh_reason(const xxdecompiler_eh_function *, char *text, size_t size);
char *xdc_eh_note(const xxdecompiler_eh_function *);
#endif
