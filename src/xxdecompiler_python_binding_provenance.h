/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_BINDING_PROVENANCE_H
#define XDC_PYTHON_BINDING_PROVENANCE_H
#include "xxdecompiler_python_source.h"
/* Compiler symbol facts for an explicitly opaque parent. No runtime binding
 * or import value is inferred. All scans consume the bounded print budget. */
bool py_binding_import_symbol(py_source *, const char *);
bool py_binding_import_history(py_source *, py_code *);
bool py_binding_shared_history(py_source *, py_code *);
bool py_binding_import_prelude(py_source *, xdc_writer *);
/* A reference-free freevar can come from a nonlocal directive. Validate with
 * a NULL writer; emit only the directive with a writer. */
bool py_binding_metadata_nonlocals(py_source *, py_code *, xdc_writer *);
#endif
