/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_LEGACY_CREATION_H
#define XXDECOMPILER_PYTHON_LEGACY_CREATION_H
#include "xxdecompiler_python_source.h"
/* Lexical cells of an opaque legacy parent, proven by the original closure
 * tuple and creation site. No parent value or execution is reconstructed. */
bool py_legacy_creation_cell(py_source *, const py_code *, uint32_t);
bool py_legacy_creation_closure(py_source *, const py_code *, const py_code *);
bool py_legacy_creation_prelude(py_source *, xdc_writer *, size_t);
bool py_legacy_creation_prepare(py_source *);
bool py_legacy_creation_context(py_source *, const py_code *);
#endif
