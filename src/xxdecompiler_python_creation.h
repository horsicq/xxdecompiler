/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_CREATION_H
#define XDC_PYTHON_CREATION_H
#include "xxdecompiler_python_source.h"
/* Compiler binding scaffolds belong only to an explicitly opaque scope.
 * They never give its instructions or creation facts structured credit. */
bool py_creation_prelude(py_source *, xdc_writer *, size_t);
bool py_creation_imported(py_source *, py_code *, const py_expr *);
bool py_creation_cell(py_source *, const py_code *, uint32_t);
bool py_creation_siblings(py_source *, size_t);
bool py_creation_prepare(py_source *);
/* After a module print: marks recovered non-root bodies that declined only
 * while printing and still own an unpublished implicit child. True when
 * py_creation_prepare and one reprint can publish such a child. */
bool py_creation_declined(py_source *);
bool py_creation_implicit(py_source *, xdc_writer *, size_t, unsigned);
bool py_creation_opaque_implicit(py_source *, xdc_writer *, size_t);
#endif
