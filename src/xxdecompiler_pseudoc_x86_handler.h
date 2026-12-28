/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X86_HANDLER_H
#define XXDECOMPILER_PSEUDOC_X86_HANDLER_H

/* 32-bit exception handlers: a function with __try, or one of C++ with objects
 * to destroy, links a record into the list at FS:[0], itself or by a helper
 * of the run-time library (__SEH_prolog4, _EH_prolog3 and their like). */
#define XDC_X86_HANDLES_EXCEPTIONS "the function handles exceptions (__try or C++), which the C text would not show"

#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
bool xdc_x86_stores_handler(const cdisasm_instruction *);
/* A body that returns with the list changed: its caller's handler. */
bool xdc_x86_handler_helper(const xdc_x86_image *, uint64_t address);
/* The function's first straight line, where a handler is linked in. */
bool xdc_x86_installs_handler(const xdc_x86_image *, uint64_t address);
#endif
#endif
