/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K85_H
#define XDC_PYTHON_K85_H
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_compose.h"
/* K85: jumps aimed at a loop header or a loop latch (see docs/PYTHON_K85.md). */
bool py_k85_review(py_source *s, py_code *c);
/* K85 successor check of if statement arms: 1 refused (reason set), 0 fine, -1 work limit. */
int py_k85_successors(py_source *s, py_code *c);
#endif
