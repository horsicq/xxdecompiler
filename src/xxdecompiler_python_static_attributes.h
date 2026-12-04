/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_STATIC_ATTRIBUTES_H
#define XDC_PYTHON_STATIC_ATTRIBUTES_H
#include "xxdecompiler_python_source.h"
/* A print transaction records only stores that survive in the emitted body.
 * Nested classes own separate sets; declined method bodies roll theirs back. */
typedef struct py_static_checkpoint
{
    struct py_static_attributes *previous;
    size_t used;
    bool owner;
} py_static_checkpoint;
bool py_static_begin(py_source *, py_code *, py_static_checkpoint *);
bool py_static_end(py_source *, py_code *, const py_static_checkpoint *, bool);
bool py_static_target(py_source *, const py_expr *, unsigned);
bool py_static_fallback(py_source *, const char *);
/* The same lexical attribute spelling is used for printing and set admission. */
const char *py_attribute_spelling(py_source *, const char *);
#endif
