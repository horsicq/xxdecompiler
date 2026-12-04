/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_REVIEW_LEGACY_H
#define XXDECOMPILER_PYTHON_REVIEW_LEGACY_H
#include "xxdecompiler_python_source.h"
/* Original-input refusal checks for the additional R2 counterexamples. */
bool py_review_legacy_input(py_source *, py_code *);
/* Refuse incompatible lexical flag interfaces before any unit publication. */
bool py_review_legacy_interfaces(py_source *);
#endif
