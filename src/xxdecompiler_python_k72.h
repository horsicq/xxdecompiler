/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K72_H
#define XXDECOMPILER_PYTHON_K72_H
#include "xxdecompiler_python_source.h"

/* Admit an original 3.14 top-tested loop inside one protected transfer.
 * Normal entry/latch/exit proofs remain with the loop reducer; the final
 * recovered tree must still pass K61's exact exception-table proof. */
bool py_k72_protected_loop(py_source *s, py_code *c, uint32_t first, uint32_t latch);
/* Cheap original-layout bounds before considering a protected loop. */
bool py_k72_loop_candidate(const py_code *c);
/* Account for the compiler's single-incoming try-end marker after a newly
 * recovered while. Never erase a separate source pass or a protected NOP. */
bool py_k72_markers(py_source *s, py_code *c);
#endif
