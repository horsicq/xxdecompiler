/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_HISTORY_H
#define XDC_PYTHON_LEGACY_HISTORY_H
#include "xxdecompiler_python_releases.h"
#define PY_LEGACY_DEAD 16384u
#define PY_LEGACY_RECOVERED 32768u
/* Origins and branch operands remain intact. Only proven inaccessible compiler
 * machinery receives this flag; stores and arbitrary dead expressions do not. */
bool py_legacy_dead_blocks(py_source *, py_code *, const py_cfg *);
bool py_legacy_literal_history(py_source *, py_code *);
bool py_legacy_terminal_history(py_source *, py_code *);
bool py_legacy_iterator_prefix(const xxbyte_python_code_view *, const py_norm *, const py_value *, size_t);
bool py_legacy_loop_boundary(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, uint32_t *);
/* Type-strict scalar equality for separately marshalled peephole operands. */
bool py_legacy_constant_match(py_source *, xxbyte_python_object, xxbyte_python_object);
/* Withholds the recovered histories that py_legacy_history_preflight still
 * names. K40: a detached body is published like an attached one; it is
 * compared as its own code object and needs no enclosing creation site. */
void py_legacy_publication(py_source *, bool);
bool py_legacy_history_preflight(py_source *, py_code *);
bool py_legacy_tuple_order(py_source *, py_code *, xxbyte_python_object, const uint8_t *, uint32_t *);
#endif
