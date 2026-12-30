/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_AST_H
#define XXDECOMPILER_PSEUDOC_AST_H
#include "xxdecompiler_pseudoc_graph.h"
#include "xxdecompiler_pseudoc_flow.h"

/* Expression DAG constructed from analyzed SSA values. Rewrites use operation
 * identities and bit widths, never emitted strings or fixture expectations. */
typedef uint32_t xdc_ast_id;
enum {
    XDC_AST_LEAF = 256,
    XDC_AST_NOT = 257,
    XDC_AST_F_NEG = 258,
    XDC_AST_F_ABS = 259,
    /* One unique FP_COMPARE leaf input. imm0=left<right, imm1=right<left;
     * ordered relation, false for NaNs. The compare effect stays explicit. */
    XDC_AST_FP_ORDERED_LT = 260,
    /* Pure unsigned raw-bit quotient/remainder, equal storage-width
     * INTEGER operands and a proved nonzero constant divisor. Recovered
     * only from complete-domain identities, not from sampled values. */
    XDC_AST_UDIV = 261,
    XDC_AST_UREM = 262,
    /* One FP_COMPARE leaf input: the operands are unordered (a NaN). */
    XDC_AST_FP_UNORDERED = 263,
    /* One INTEGER16/32 input of the same width with its bytes in the reverse
     * order: a BYTE_JOIN that is exactly that, when byte_swaps is set. */
    XDC_AST_BYTESWAP = 264
};
enum { XDC_AST_MAX_INPUTS = 4 };
typedef struct xdc_ast_expression {
    unsigned op;
    xdc_ir_type type;
    xdc_ast_id inputs[XDC_AST_MAX_INPUTS];
    unsigned input_count;
    uint64_t immediate;
    xdc_ir_id source;
} xdc_ast_expression;
typedef struct xdc_ast {
    const xdc_ir_graph *graph;
    xdc_ast_expression *expressions;
    size_t count, capacity, limit;
    size_t identity_work;   /* Bounded, optional identical-phi proof. */
    size_t select_work;     /* Distinct joins expanded below this root. */
    xdc_ast_id *select_values; /* Completed joins for this immutable graph. */
    unsigned select_depth;
    size_t projection_work; /* Exact bit-range reconstruction budget. */
    xdc_ast_id *values;
    const char *error;
    bool preserve_scalar_phis; /* Display mode keeps ordinary branch assignments. */
    /* Borrowed node_count-byte identity mask. Set before building expressions;
     * keep immutable for this AST. Marked original nodes stay unique leaves
     * even if scalar propagation resolves/folds them to another value. */
    const unsigned char *materialized;
    unsigned char *materialized_dependencies; /* Owned original-input closure. */
    /* Borrowed optional node_count array, set before building expressions:
     * a nonzero-width entry gives a LOAD its recovered equal-width integer
     * view (signedness of the declared object it reads). */
    const xdc_ir_type *load_types;
    /* Borrowed optional node_count array, set before building expressions: a
     * PHI entry other than XDC_IR_NONE names a LOAD whose re-read at the join
     * the caller proved equal to every input (same address, no write between
     * any input read and the join). The PHI builds as that LOAD. */
    const xdc_ir_id *phi_rereads;
    /* Presentation only: (V + c) + d collapses to V + (c + d) for a non-address
     * V (Ghidra's RuleAddMultCollapse). Proof clients keep the written terms. */
    bool collapse_constants;
    /* A whole-value byte reversal stays one XDC_AST_BYTESWAP (big-endian
     * memory of a 68000 program) instead of an OR of shifted bytes. */
    bool byte_swaps;
    /* Owned: value maps of contextual constructions, all XDC_IR_NONE between
     * two of them, and the entries set, those of the innermost one last. */
    xdc_ast_id **maps;
    size_t map_count, map_room, map_free; /* maps[0..map_free) are unused. */
    xdc_ir_id *mapped;
    size_t mapped_count, mapped_room;
} xdc_ast;
bool xdc_ast_init(xdc_ast *, const xdc_ir_graph *, size_t limit);
void xdc_ast_free(xdc_ast *);
xdc_ast_id xdc_ast_value(xdc_ast *, xdc_ir_id);
xdc_ast_id xdc_ast_value_at(xdc_ast *, xdc_flow *, uint32_t block, xdc_ir_id);
/* Fresh contextual construction that bypasses materialization only for this
 * root. Dependencies keep their named identity; global/edge caches are not
 * reused or changed for the bypassed root. */
xdc_ast_id xdc_ast_definition_at(xdc_ast *, xdc_flow *, uint32_t block, xdc_ir_id);
xdc_ast_id xdc_ast_value_on_edge(xdc_ast *, xdc_flow *, uint32_t from, uint32_t to, xdc_ir_id);
/* Build a pure value along one exact connected path. path[0] is the actual
 * arm predecessor; subsequent blocks must be pure JUMPs ending in RETURN.
 * Scalar PHIs there use the input for the immediately preceding path block.
 * Shared-tail alternative predecessors are allowed: the caller must separately
 * prove the union of cloned paths covers their incoming edges. root dominates
 * path[0]; later blocks may have other predecessors (a shared tail), since
 * on-path values are positional. External dependencies must be available at
 * path[0]; effects
 * are refused, and a materialized value available there is read as its
 * variable (a leaf), never re-evaluated. Unknown bits remain
 * unknown, allowing the caller to narrow before checking observable bits.
 * A zero work_limit chooses a bounded default. Structural/dependency/budget
 * refusal returns NONE without setting error; construction/allocation errors
 * retain the ordinary AST error. No graph or global value cache is changed. */
xdc_ast_id xdc_ast_value_on_linear_path(xdc_ast *, xdc_flow *, uint32_t root, const uint32_t *path, size_t path_count, xdc_ir_id value, size_t work_limit);
xdc_ast_id xdc_ast_not(xdc_ast *, xdc_ast_id);
bool xdc_ast_is_boolean(const xdc_ast *, xdc_ast_id);
/* Intrinsic global unsigned interval, independent of CFG edge assumptions.
 * Success does not establish that the original SSA bits are defined. A zero
 * work_limit selects a bounded default; unsupported/budget refusals leave
 * outputs untouched and do not set the AST error. */
bool xdc_ast_unsigned_range(const xdc_ast *, xdc_ast_id, uint64_t *minimum, uint64_t *maximum, size_t work_limit);
xdc_ast_id xdc_ast_narrow(xdc_ast *, xdc_ast_id, unsigned bits);
/* Canonical construction of a binary operation or literal of an exact type. */
xdc_ast_id xdc_ast_binary(xdc_ast *, unsigned op, xdc_ir_type, xdc_ast_id, xdc_ast_id);
xdc_ast_id xdc_ast_literal(xdc_ast *, xdc_ir_type, uint64_t);
/* Exact INTEGER bit range, returned in an unsigned 8/16/32/64-bit container.
 * Reconstructs only demanded bits through pure operations; effect leaves keep
 * their original identity. Intermediate partial slices are explicitly masked
 * in standard-width containers, never represented as implicit C bit widths. */
xdc_ast_id xdc_ast_extract(xdc_ast *, xdc_ast_id, unsigned bit_offset, unsigned bits);
/* Equal-width INTEGER/FLOAT reinterpretation, with no FP effects or rounding. */
xdc_ast_id xdc_ast_reinterpret(xdc_ast *, xdc_ast_id, xdc_ir_type);
/* Collapse Boolean selects and canonicalize bounded integer comparisons after
 * flags and predicates have been recovered across shared conditions. */
xdc_ast_id xdc_ast_condition(xdc_ast *, xdc_ir_id, bool invert);
xdc_ast_id xdc_ast_condition_at(xdc_ast *, xdc_flow *, uint32_t block, xdc_ir_id, bool invert);
#endif
