/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LOOPS314_H
#define XDC_PYTHON_LOOPS314_H
#include "xxdecompiler_python_source.h"
bool py314_explicit_annotate(py_source *, py_code *);
bool py314_interfaces(py_source *);
bool py314_test_input(const py_code *, uint32_t);
int py314_plain_while(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr *, py_loop *, unsigned, uint32_t *);
int py314_for_positive(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *, py_loop *, unsigned);
bool py314_signature_published(const py_source *, const py_code *);
bool py314_position_name_safe(py_source *, const py_code *, const char *);
bool py314_opaque_position(py_source *, xdc_writer *, size_t);
#endif
