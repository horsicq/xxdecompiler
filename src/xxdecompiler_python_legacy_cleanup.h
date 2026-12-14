/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_CLEANUP_H
#define XDC_PYTHON_LEGACY_CLEANUP_H
#include "xxdecompiler_python_source.h"
typedef struct py_legacy_cleanup
{
    uint32_t first, body_end, dispatch, end;
    bool with, binding, terminal;
    uint32_t unwind_slots;
    struct py_legacy_cleanup *next;
    uint32_t return_tail; /* 3.8 async with normal return copy RETURN */
    bool async_return;
} py_legacy_cleanup;
/* Per-code facts live after the heap origin map. Keep py_norm compact: it
 * is embedded in the recursive recovery frames, including modern probes. */
typedef struct py_legacy_cleanup_facts
{
    py_legacy_cleanup *regions;
    struct py_legacy_exit56 *exits56; /* Original boundary and recovered source ownership. */
    uint8_t *roles;
    uint8_t *history55_defaults; /* Located folded defaults behind optional payloads. */
    bool extended, erased;
    const void *history55_refs; /* Private, view-keyed literal identity proof. */
    bool history55_lines; /* Newly admitted literals require source-line proof. */
    uint8_t *provenance63; /* K63: per operation, an unreachable epilogue candidate awaiting its source owner. */
    struct py_k74_facts *k74; /* K74: original loop scope and replayed runtime unwinds of 3.6/3.7 loop exits. */
    uint32_t *k87_owners; /* K87: source owners of finally suite instructions the cleanup planner claimed. */
    uint8_t *k87_marks, *k87_source; /* K87: line markers; unreachable instructions recovered as source. */
} py_legacy_cleanup_facts;
py_legacy_cleanup_facts *py_legacy_cleanup_facts_at(const py_norm *);
bool py_legacy_cleanup_erased(const py_norm *);
bool py_legacy_cleanup_extended(const py_norm *);
void py_legacy_cleanup_note_erased(py_norm *);
void py_legacy_cleanup_note_extended(py_norm *);
const py_legacy_cleanup *py_legacy_cleanup_regions(const py_norm *);
/* Hidden why/exception/exit slots are contracted only after the complete
 * release-local shared-suite protocol and its incoming edges are proved. */
bool py_legacy_cleanup_plan(py_source *, py_code *);
const py_legacy_cleanup *py_legacy_cleanup_setup(const py_norm *, uint32_t);
const py_legacy_cleanup *py_legacy_cleanup_target(const py_norm *, uint32_t);
bool py_legacy_cleanup_effect(const py_norm *, uint32_t, xxbyte_python_stack_info *);
bool py_legacy_cleanup_return(const xxbyte_python_code_view *, const py_norm *, uint32_t, const py_value *, size_t);
bool py_legacy_cleanup_stacksize(const xxbyte_python_code_view *, const py_norm *, xdc_arena *);
bool py_legacy_cleanup_prepare(py_source *, py_code *);
bool py_legacy_cleanup_binding(const py_code *, uint32_t, uint32_t, const py_expr *);
#endif
