/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_ALLOCATION_H
#define XDC_PYTHON_ALLOCATION_H
#include "xxdecompiler_python_source.h"
#define PY_ALLOCATION_RETURN UINT32_C(0x40000000)
/* Mark exactly the terminal None returns omitted by the existing printer.
 * Their literal is allocated at compiler falloff, after the source suite. */
/* Typed immutable pool keys are unique. Repeated values or fingerprint collisions decline. */
bool py_allocation_constants(py_source *, py_code *);
bool py_allocation_order(py_source *, py_code *, bool (*)(py_source *, py_code *, bool, bool));
#endif
