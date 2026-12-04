/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_REVIEW314_H
#define XXDECOMPILER_PYTHON_REVIEW314_H
#include "xxdecompiler_python_source.h"
/* Original-input checks shared by ordinary recovery and all private probes. */
bool py314_review_input(py_source *, py_code *);
/* Incompatible header flags cannot be represented even by an opaque def. */
bool py314_review_interfaces(py_source *);
/* Future annotation helpers cannot recreate an unused string constant. */
bool py314_review_annotation_constants(py_source *, py_code *);
/* Inline lambdas must not bypass the detached callee spelling checks. */
bool py314_review_lambda(py_source *, py_code *);
#endif
