/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_HISTORY55_H
#define XDC_PYTHON_HISTORY55_H
#include "xxdecompiler_python_source.h"
/* Inert, fully owned saved-state slots at a pre-3.8 loop boundary. The
 * original instruction admission and block-state solver must already pass. */
bool py_history55_prefix(const xxbyte_python_code_view *, const py_norm *, const py_cfg *,
    uint32_t, const py_value *, size_t, uint64_t *);
/* Nested scalar tuple displays in protected 3.6/3.7 code. */
bool py_history55_slots(py_source *, py_code *, const uint32_t *);
bool py_history55_tuple(py_source *, py_code *, uint32_t, xxbyte_python_object);

/* The original entry point retains its independently bounded replay; new
 * larger proofs also pay the actual walk against the enclosing unit. */
bool py_history55_stacksize(const xxbyte_python_code_view *, const py_norm *, xdc_arena *, size_t *);
bool py_history55_literal_lines(const py_code *);
uint32_t py_history55_extra(py_source *, const py_code *, uint32_t);
bool py_history55_genlines(py_source *, const py_code *);
int py_history55_genbreak(py_source *, size_t);
bool py_history55_defaults(py_source *, py_code *);
bool py_history55_filters(py_source *, py_code *);
/* AST-folded nonempty membership sets, only in the 3.7 comparison context. */
bool py_history55_frozen(py_source *, py_code *, uint32_t, xxbyte_python_object);
bool py_history55_line_admission(py_source *, py_code *);
#endif
