/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LOADABLE_H
#define XDC_PYTHON_LOADABLE_H
#include <stdbool.h>
#include <stddef.h>
#include <xxbyte/xxbyte_python.h>
/* True when CPython's marshal loader would accept every object of the file:
 * text floats parse, long digits are in range and normalized, strings are
 * UTF-8 (surrogates allowed), containers hold no NULL, set items and dict
 * keys are hashable, no slice before 3.14. Bounded work. On false, reason
 * (may be NULL) receives "input is not loadable by CPython: ...". Structured
 * SOURCE needs this; raw and disassembly output do not. */
bool xdc_python_loadable(const xxbyte_python_file *file, char *reason, size_t cap);
/* Code-header facts every CPython 3.6 to 3.13 compiler keeps (module and
 * class bodies take no arguments and lack CO_OPTIMIZED/CO_NEWLOCALS,
 * functions have both, comprehensions take one positional argument). On
 * false, reason receives "input is not compiler output: ...". */
bool xdc_python_compiler_headers(const xxbyte_python_file *file, char *reason, size_t cap);
#endif
