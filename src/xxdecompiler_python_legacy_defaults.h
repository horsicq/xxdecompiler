/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_DEFAULTS_H
#define XDC_PYTHON_LEGACY_DEFAULTS_H
#include "xxdecompiler_python_source.h"
/* Stack history of folded default-argument tuples in CPython 3.7-3.9 (K40).
 *
 * The code generator builds positional defaults with one load per value and a
 * BUILD_TUPLE; it measures the stack size on that form. The peephole pass then
 * folds an all-constant tuple into one LOAD_CONST, which needs one slot only.
 * A constant tuple in the defaults position of MAKE_FUNCTION can have no other
 * origin (the AST folder never sees the defaults as a tuple display), so the
 * load is credited with one stack slot per element, exactly like the 3.6
 * tuple-display history. The typed dataflow adds that peak; the recorded
 * co_stacksize must still equal the result, and printing the defaults in a
 * def header reproduces the same build. Returns false only at a limit. */
bool py_legacy_default_peaks(py_source *, py_code *);
#endif
