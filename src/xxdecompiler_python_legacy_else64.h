/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_LEGACY_ELSE64_H
#define XXDECOMPILER_PYTHON_LEGACY_ELSE64_H
#include "xxdecompiler_python_compose.h"
/* Original 3.6-3.9 typed-handler restores and normal edges delimit the
 * success-only suite. Returns its exclusive end, or zero without permission. */
uint32_t py_legacy_else64(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
#endif
