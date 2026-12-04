/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_HISTORY62_H
#define XXDECOMPILER_PYTHON_HISTORY62_H
#include "xxdecompiler_python_source.h"
/* Bounded 3.6 membership-set compiler history. No input is changed. */
bool py_history62_frozen_prepare(py_source *, py_code *, uint32_t *);
bool py_history62_frozen(py_source *, py_code *, uint32_t, xxbyte_python_object);
bool py_history62_frozen_active(py_source *, const py_code *, xxbyte_python_object);
xxbyte_python_object py_history62_frozen_item(py_source *, const py_code *, xxbyte_python_object, uint32_t);
uint32_t py_history62_frozen_extra(py_source *, const py_code *, uint32_t);
#endif
