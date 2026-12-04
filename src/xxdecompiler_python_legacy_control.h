/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_LEGACY_CONTROL_H
#define XXDECOMPILER_PYTHON_LEGACY_CONTROL_H
#include "xxdecompiler_python_source.h"
/* Private, admitted 3.6-3.9 bodies without protected or suspension state. */
bool py_legacy_control_ready(const py_code *);
/* A legacy lambda's two terminal expression arms are one conditional return. */
int py_legacy_control_tail(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
/* A branch join may contain natural loops, each with a dominating header. */
bool py_legacy_control_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
/* Jump-context negated chain with one shared POP_TOP and a forward failure stub. */
int py_legacy_control_chain(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr **, size_t *, py_expr **, uint32_t *, uint32_t *, py_loop *, unsigned);
#endif
