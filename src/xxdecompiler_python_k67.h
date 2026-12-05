/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K67_H
#define XDC_PYTHON_K67_H
#include "xxdecompiler_python_source.h"
/* Cheap selection precedes the existing cloned-decision matcher. Admission
 * and the protection contract run before recovering any matched operand. */
bool py_k67_while_candidate(const py_code *);
bool py_k67_while_protection(py_source *, py_code *, uint32_t first,
    uint32_t body, uint32_t tail, uint32_t latch);
/* A positive disjunction with a separate false latch and terminal true suite. */
int py_k67_terminal_or(py_source *, py_code *, size_t, uint32_t, uint32_t,
    py_expr *, py_loop *, unsigned);
/* Acyclic ordinary paths through separately recovered protected statements
 * must all meet the same forward join. No terminal or loop exit is inferred. */
bool py_k67_forward_join(py_source *, py_code *, uint32_t first, uint32_t end, uint32_t join);
bool py_k67_decision(py_source *, py_code *, uint32_t first, uint32_t end);
bool py_k67_pair(const py_code *, uint32_t, const py_expr *);
/* Function-tail try: else suite with falling handlers respelled as returning
 * handlers and a following continuation, accepted only by the table proof. */
bool py_k67_handler_returns(py_source *, py_code *);
#endif
