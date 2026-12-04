/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_JUMPTABLE_H
#define XXDECOMPILER_PSEUDOC_JUMPTABLE_H
#include "xxdecompiler_pseudoc_ast.h"
#include <xxdecompiler/xxdecompiler.h>
#define XDC_JUMPTABLE_MAX_CASES 256
typedef struct xdc_jumptable_proof {
    xdc_ir_id selector, load;
    uint32_t guard, default_block; /* Both NONE for a proven global intrinsic bound. */
    uint64_t table_base, target_base;
    unsigned element_bits, count;
    uint64_t values[XDC_JUMPTABLE_MAX_CASES], targets[XDC_JUMPTABLE_MAX_CASES];
    const char *error;
} xdc_jumptable_proof;
/* Recognize a readonly indexed64 absolute or signed32 relative target. An
 * unsigned upper-bound edge must dominate dispatch, or a global unsigned AST
 * interval must bound every possible index. Both forms use the exact same SSA
 * selector and a fully mapped, nonwrapping table interval. Intrinsic proofs
 * have no invented guard or default; every table entry is a possible target.
 * A partial CFG may
 * use this only to discover candidates: the lifter must repeat every proof
 * after all decoded targets/backedges have been added. Target instruction
 * boundaries and code availability remain the architecture lifter's duty.
 * No graph mutation; failure clears the entire proposed table. */
bool xdc_jumptable_recover(const xdc_ir_graph *, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *, size_t, size_t work_limit,
                           xdc_jumptable_proof *);
/* Discovery only for an unbound ABI signature probe. Retains the exact SSA
 * selector, guarding edge dominance, immutable bytes and target checks, but
 * does not assert that selector inputs are source-defined. Never authorize
 * source emission with this result: infer demands from the expanded graph,
 * then relift with explicit bindings and call the strict recovery above. */
bool xdc_jumptable_recover_probe(const xdc_ir_graph *, uint32_t dispatch, xdc_ir_id target, const xxdecompiler_pseudoc_readonly *, size_t, size_t work_limit,
                                 xdc_jumptable_proof *);
#endif
