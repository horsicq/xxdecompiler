/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_EXITS56_H
#define XDC_PYTHON_LEGACY_EXITS56_H
#include "xxdecompiler_python_source.h"
/* Original graphs prove inaccessible boundaries; the recovered tree must
 * independently supply the corresponding try-else or for-break owner. */
bool py_legacy_exits56_dead(py_source *, py_code *, const py_cfg *);
uint32_t py_legacy_exits56_else(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
bool py_legacy_exits56_finish(py_source *, const py_code *);
bool py_legacy_exits56_effect(const py_norm *, uint32_t, xxbyte_python_stack_info *);
/* A pre-3.8 break may leave a loop containing handlers only after every
 * protected body and handler has ended. No protected unwind is invented. */
bool py_legacy_exits56_break(const py_norm *, const uint32_t *, const uint32_t *, uint32_t, uint32_t, size_t *);
#endif
