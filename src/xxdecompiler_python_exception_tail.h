/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_EXCEPTION_TAIL_H
#define XDC_PYTHON_EXCEPTION_TAIL_H
#include "xxdecompiler_python_compose.h"
/* Conservative overlap with validated cleanup bodies, handlers and copies. */
bool py_tail_cleanup_overlap(py_source *, const py_code *, uint32_t, uint32_t);
/* Bare handlers reuse the typed-handler loop protocol only for proven exits. */
bool py_tail_bare_loop(py_source *, const py_code *, const py_try_region *, const exception_handler *);
uint32_t py_tail_legacy_handler_bound(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
/* Equal, unprotected expression-return copies are factored after the try. */
bool py_tail_legacy_copies(py_source *, py_code *, py_try_region *);
bool py_tail_handler_copies(py_source *, py_code *, py_try_region *, exception_handler *);
bool py_tail_cloned_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
bool py_tail_nop_prologue(py_source *, py_code *, uint32_t, uint32_t);
bool py_tail_cleanup_suite(py_source *, py_code *, size_t, uint32_t, uint32_t, py_loop *, unsigned);
bool py_tail_branch_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
bool py_tail_bare_cleanup_body(py_source *, const py_code *, const py_try_region *, uint32_t);
#endif


