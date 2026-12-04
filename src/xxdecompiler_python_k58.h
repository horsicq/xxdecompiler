/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K58_H
#define XDC_PYTHON_K58_H
#include "xxdecompiler_python_compose.h"
/* Add ordinary-edge components rooted at admitted except-suite entries to
 * the open-span reach map. 1 is ordinary entry reachability; 2..254 identify
 * distinct handler components. Neither protocol state nor instructions are
 * changed. Existing exception regions and their graph facts remain owners. */
bool py_k58_handler_components(py_source *, const py_code *, uint8_t *, uint32_t *);
/* Original-input unit header admission. Invalid nested/function flags also
 * invalidate creation-site claims in ancestors, including fallback children. */
bool py_k58_input(py_source *, const py_code *);
/* A handler statement run is offered only from its active except suite and
 * under its own lasti cleanup protection at the original stack floor. */
bool py_k58_handler_active(py_source *, const py_code *, uint32_t, uint32_t);
/* Restore a terminal source else when the other arm ends in a protected
 * statement and an exclusive, uncovered implicit None return. Retain the
 * original raw constant-return spelling; generators keep their refusal. */
bool py_k58_none_branch(py_source *, const py_code *, py_stmt *, unsigned, const py_stmt *);
/* Equal normalized constant-return continuations of a manager must retain
 * the same raw return spelling on normal completion and suppression. */
bool py_k58_return_copy(const py_code *, uint32_t, uint32_t);
#endif
