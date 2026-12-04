/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_FP_UNSIGNED_H
#define XXDECOMPILER_PSEUDOC_FP_UNSIGNED_H
#include "xxdecompiler_pseudoc_graph.h"
/* Recover a proven unsigned64 conversion from a two-arm scalar SSA diamond.
 * The low arm converts signed u; the high arm converts (u>>1)|(u&1) then
 * doubles it. Only the sign-bit partition and exact operand identities grant
 * this rewrite. The target precision must leave at least three source bits
 * beyond its significand. No memory/call/other FP effects may occur in either
 * arm, and the half-sized intermediate may not have another observable use.
 *
 * FP_U_TO_F executes the original signed split/doubling under guest MXCSR,
 * including precision traps. No node IDs/count or CFG edges change; integer
 * register/flag expressions remain intact. Run after private-memory folding;
 * discard previous graph proof objects afterward. Refusal to recognize is a
 * successful no-op. Allocation, work exhaustion or invalid graph fails and
 * the caller must discard the whole output (a prior match may be rewritten). */
bool xdc_fp_unsigned_canonicalize(xdc_ir_graph *, unsigned fp_state_variable, size_t work_limit, size_t *match_count, const char **error);
#endif
