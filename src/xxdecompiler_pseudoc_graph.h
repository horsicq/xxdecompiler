/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_GRAPH_H
#define XXDECOMPILER_PSEUDOC_GRAPH_H
#include "xxdecompiler_pseudoc_ir.h"
#include <stddef.h>

/* Architecture-neutral SSA graph. Physical storage is supplied by the lifter;
 * identifiers here never alias an architecture's register enumeration. */
typedef uint32_t xdc_ir_id;
#define XDC_IR_NONE UINT32_MAX
/* SEGMENT_BASE.immediate for the 16-bit value of DS on entry. */
#define XDC_SEGMENT_DS16 6u
/* STORE.immediate of an x87 control word put into a local: its value is undefined, which is no error by itself. */
#define XDC_IR_STORE_CONTROL_WORD UINT64_C(1)
typedef enum xdc_ir_type_class {
    XDC_IR_INTEGER,
    XDC_IR_FLOAT,
    XDC_IR_POINTER,
    XDC_IR_MEMORY
} xdc_ir_type_class;
typedef struct xdc_ir_type {
    unsigned bits;
    xdc_ir_type_class kind;
    bool is_signed;
    unsigned pointee_bits;
    bool pointee_signed;
    bool numeric; /* DISPLAY view only: a byte integer (int1/uint1), never a character. */
} xdc_ir_type;
typedef struct xdc_ir_origin {
    uint64_t address;
    uint32_t sequence;
    uint16_t operand;
} xdc_ir_origin;
typedef enum xdc_ir_op {
    XDC_IR_UNDEFINED,
    XDC_IR_PARAMETER,
    XDC_IR_CONSTANT,
    XDC_IR_PHI,
    XDC_IR_COPY,
    XDC_IR_TRUNC,
    XDC_IR_ZEXT,
    XDC_IR_SEXT,
    XDC_IR_ADD,
    XDC_IR_SUB,
    XDC_IR_MUL,
    XDC_IR_AND,
    XDC_IR_OR,
    XDC_IR_XOR,
    XDC_IR_SHL,
    XDC_IR_LSHR,
    XDC_IR_ASHR,
    XDC_IR_EQ,
    XDC_IR_NE,
    XDC_IR_ULT,
    XDC_IR_ULE,
    XDC_IR_SLT,
    XDC_IR_SLE,
    XDC_IR_ADD_CARRY,
    XDC_IR_ADD_OVERFLOW,
    XDC_IR_SUB_BORROW,
    XDC_IR_SUB_OVERFLOW,
    XDC_IR_SELECT,
    XDC_IR_EXTRACT,
    XDC_IR_INSERT,
    XDC_IR_STACK_ADDRESS,
    XDC_IR_MEMORY_ENTRY,
    XDC_IR_LOAD,
    XDC_IR_STORE,
    XDC_IR_CALL,
    XDC_IR_MEMORY_CLOBBER,
    /* IEEE values carry raw encoding bits. FP operations consume a distinct
     * opaque environment chain, represented at width zero but never accepted
     * as guest memory. Dynamic operations may round, set flags, or trap. */
    XDC_IR_BITCAST,
    XDC_IR_FP_STATE_ENTRY,
    XDC_IR_FP_I_TO_F,
    XDC_IR_FP_MUL,
    XDC_IR_FP_STATE_AFTER,
    XDC_IR_FP_STATE_CLOBBER,
    XDC_IR_FP_ADD,
    XDC_IR_FP_U_TO_F,
    XDC_IR_FP_F_TO_F,
    XDC_IR_FP_SUB,
    XDC_IR_FP_COMPARE,
    XDC_IR_SDIV,
    XDC_IR_BYTE_JOIN,
    XDC_IR_FP_DIV,
    /* [FP state, FLOAT32/64 (also FLOAT80 for SQRT)] to the same format (DISPLAY). */
    XDC_IR_FP_SQRT,
    XDC_IR_FP_FLOOR,
    /* x87 C math (DISPLAY), [FP state, FLOAT80] or [FP state, y, x] for atan2. */
    XDC_IR_FP_SIN,
    XDC_IR_FP_COS,
    XDC_IR_FP_TAN,
    XDC_IR_FP_ATAN2,
    /* Truncating legacy SSE float-to-signed-integer conversion. Inputs are
     * [FP state, FLOAT32/64], result INTEGER32/64 signed, immediate=1 (CVTT).
     * The value exists after normal completion; MXCSR flags/traps stay ordered.
     * Immediate 2 is ARM FCVTZU (DISPLAY): FLOAT32/64 to unsigned INTEGER32/64,
     * saturating with NaN mapped to zero. */
    XDC_IR_FP_F_TO_I,
    /* Number of set bits in one integer, with the same width as the input. */
    XDC_IR_POPCOUNT,
    /* Opaque incoming value: thread segment base (0=FS, 1=GS),
     * a variadic argument area or the real-mode data segment word. */
    XDC_IR_SEGMENT_BASE,
    /* The return PC read from the x86 incoming stack (C display only). */
    XDC_IR_RETURN_ADDRESS,
    /* Unsigned quotient of equal-width operands. SDIV with immediate 1 and
     * UDIV come from a machine divide, which raises on a zero divisor and on
     * an overflowing quotient: a value exists only after normal completion,
     * and C leaves the same inputs undefined. */
    XDC_IR_UDIV,
    /* Count high zero bits in one unsigned word. The count of zero is its width. */
    XDC_IR_CLZ,
    XDC_IR_RBIT, /* Reverse the bits within an unsigned word. */
    /* [state,a,b,c] -> a * b + c rounded once, one FLOAT32/64 format. */
    XDC_IR_FP_FUSED,
    XDC_IR_UMULH, /* High qword of the full product of two unsigned qwords. */
    XDC_IR_UREM128 /* lo,hi,lo,hi -> qword 0 or 1 (immediate) of the unsigned remainder. */
} xdc_ir_op;
enum {
    XDC_IR_EFFECT_READ = 1u,
    XDC_IR_EFFECT_WRITE = 2u,
    XDC_IR_EFFECT_UNKNOWN = 4u,
    XDC_IR_EFFECT_VOLATILE = 8u,
    XDC_IR_EFFECT_FP_STATE = 16u
};
typedef struct xdc_ir_node {
    xdc_ir_op op;
    xdc_ir_type type;
    xdc_ir_origin origin;
    uint32_t block; /* NONE for entry values and constants. */
    xdc_ir_id *inputs;
    size_t input_count;
    uint64_t immediate; /* Constant bits; extract/insert bit offset; call target. */
    char *name;         /* Owned optional parameter/callee/display name. */
    unsigned effects;
    bool does_not_return; /* Explicit CALL contract; never inferred from a later unreachable edge. */
    bool indirect_call;   /* CALL through a computed target: its last input is the target address. */
    unsigned char intrinsic; /* CALL of a compiler's own function (xdc_intrinsic), or 0. */
    xdc_pc_bitvector facts;
    bool facts_reached;
    bool table_target; /* The original control use before a proven table became equality tests. */
    xdc_ir_id replacement; /* NONE, or a proven identical value. */
} xdc_ir_node;
typedef enum xdc_ir_terminator {
    XDC_IR_OPEN,
    XDC_IR_JUMP,
    XDC_IR_BRANCH,
    XDC_IR_RETURN,
    XDC_IR_NORETURN
} xdc_ir_terminator;
typedef struct xdc_ir_block {
    uint64_t address;
    xdc_ir_id *entry, *output;
    uint32_t *predecessors;
    size_t predecessor_count;
    uint32_t successors[2];
    unsigned successor_count;
    xdc_ir_terminator terminator;
    xdc_ir_id condition, result; /* NONE for no condition / void return. */
    bool started, reachable;
    bool trap; /* NORETURN by an instruction that stops the program. */
    uint32_t immediate_dominator;
    uint32_t synthetic_parent; /* NONE, or physical parent of a pure control block. */
    bool instruction_step;     /* A synthetic block that is part of a repeated instruction and may change storage. */
    unsigned assumed_cases; /* Nonzero for a C display switch whose index range is assumed. */
} xdc_ir_block;
/* Checked call memory contracts. Writes occur in array order at the call,
 * after argument evaluation. They are proof metadata, never extra emitted
 * stores. Values/addresses must be scalar SSA expressions available before
 * the call. Factory validation checks shape/dominance, not body semantics;
 * producers must supply an independently proved or explicit contract. */
typedef struct xdc_ir_call_write {
    xdc_ir_id address, value;
    unsigned bits;
} xdc_ir_call_write;
typedef struct xdc_ir_call_summary {
    xdc_ir_id call;
    bool preserves_other_memory, noncapturing, reads_memory;
    xdc_ir_call_write *writes;
    size_t write_count;
} xdc_ir_call_summary;
typedef struct xdc_ir_object {
    xdc_ir_id base; /* STACK_ADDRESS root. */
    uint64_t offset, size;
} xdc_ir_object;
typedef struct xdc_ir_graph {
    xdc_ir_node *nodes;
    size_t node_count, node_capacity, node_limit;
    xdc_ir_block *blocks;
    size_t block_count, block_capacity, block_limit;
    bool block_limit_hit;
    unsigned *variable_bits;
    xdc_ir_id *initial;
    size_t variable_count;
    uint32_t current_block;
    uint64_t *dominators;
    size_t dominator_words;
    xdc_ir_call_summary *call_summaries;
    size_t call_summary_count;
    bool finalized;
    /* Real mode: an address is a 16-bit offset in the data segment. Set by
     * the lifter; elsewhere an address is 32 or 64 bits wide. */
    size_t stack_joins; /* Real mode: stack-pointer joins xdc_stack_fold_phis could not fold. */
    bool address16;
    /* An 8-bit processor whose 64 KB of data are held at a multiple of 65536,
     * this frame among them: a frame address (32 bits) and its low 16 bits
     * name the same byte, so a number of 16 bits, or its bytes, carries one. */
    bool window16;
    /* Explicit C object model: an address not derived from this activation's
     * STACK_ADDRESS root designates storage that existed before entry. It
     * therefore never names this frame or the return continuation. */
    bool external_objects;
    /* Bit v: variable v holds a declared argument on entry. Storing one into
     * storage a callee can reach is the program's own store, not a save. */
    uint64_t argument_variables[2];
    bool placed_by_bytes; /* C compiler modes: an address that escapes without a known place may be that of any argument's store; memory proofs may take longer. */
    bool big_endian; /* The first byte in memory is a value's highest. */
    /* Nonzero: variable index + 1 of a stack pointer whose joins resolve to
     * proven displacements from its incoming value on every analysis. */
    unsigned fold_stack;
    /* Borrowed declared local objects (explicit source declarations) inside
     * the proven frame. Passing exactly an object's base address to a call
     * exposes only that object's bytes instead of the whole frame. */
    const struct xdc_ir_object *objects;
    size_t object_count;
    const char *error; /* Static diagnostic; first error is retained. */
} xdc_ir_graph;
/* The widths an address value may have in this graph. */
static inline bool xdc_ir_address_bits(const xdc_ir_graph *g, unsigned bits)
{
    return bits == 32 || bits == 64 || (bits == 16 && g->address16);
}

/* The frame address a 16-bit number names in such a graph, or the value itself. */
static inline xdc_ir_id xdc_ir_window_address(const xdc_ir_graph *g, xdc_ir_id id)
{
    for (unsigned i = 0; id < g->node_count && g->nodes[id].replacement != XDC_IR_NONE && i < 64; i++) id = g->nodes[id].replacement;
    const xdc_ir_node *n = id < g->node_count ? g->nodes + id : NULL;
    return n && g->window16 && n->op == XDC_IR_TRUNC && n->type.bits == 16 && n->input_count == 1 && g->nodes[n->inputs[0]].type.bits == 32 ? n->inputs[0] : id;
}

/* An address that is such a number in the program's 64 KB: the 64 KB's start and 16 bits, whatever those were made of. It is
 * no arithmetic on a frame address but a pointer of the program, which may lead to any object there, this frame's too. */
static inline bool xdc_ir_window_pointer(const xdc_ir_graph *g, xdc_ir_id id)
{
    if (!g->window16) return false;
    for (unsigned i = 0; id < g->node_count && g->nodes[id].replacement != XDC_IR_NONE && i < 64; i++) id = g->nodes[id].replacement;
    const xdc_ir_node *n = id < g->node_count ? g->nodes + id : NULL;
    if (!n || n->op != XDC_IR_ADD || n->type.bits != 32 || n->input_count != 2) return false;
    for (unsigned k = 0; k < 2; k++) {
        xdc_ir_id in[2] = {n->inputs[k], n->inputs[k ^ 1]};
        for (unsigned j = 0; j < 2; j++)
            for (unsigned i = 0; in[j] < g->node_count && g->nodes[in[j]].replacement != XDC_IR_NONE && i < 64; i++) in[j] = g->nodes[in[j]].replacement;
        if (in[0] >= g->node_count || in[1] >= g->node_count) return false;
        const xdc_ir_node *base = g->nodes + in[0], *number = g->nodes + in[1];
        if (base->op == XDC_IR_CONSTANT && !(base->immediate & 0xffff) && number->op == XDC_IR_ZEXT && number->input_count == 1 && g->nodes[number->inputs[0]].type.bits == 16) return true;
    }
    return false;
}
/* width 0 is an opaque version variable; scalar storage uses 1..64 bits.
 * Replace a dedicated FP variable's default entry with FP_STATE_ENTRY.
 * FP_I_TO_F: [state,signed integer32/64] -> FLOAT32/64.
 * FP_DIV is x86 scalar SSE division: [state,numerator,denominator]. Its
 * numeric facts may prove a result conditional on normal completion, but
 * the operation/state-after and all trap/status effects always remain.
 * FP_MUL/FP_ADD/FP_SUB/FP_DIV: [state,float,float] -> same FLOAT32/64 format.
 * FP_F_TO_F: [state,float32/64] -> other FLOAT64/32 format.
 * FP_COMPARE: [state,float,float] -> INTEGER8, CF bit0, PF bit1, ZF bit2,
 * remaining bits zero. Immediate0=COMI (all NaNs invalid),1=UCOMI (SNaN
 * invalid). Input formats must agree. Ordered less/equal/greater/unordered
 * produce 1/4/0/7. Exception traps happen before any result is available.
 * FP_U_TO_F: [state,unsigned integer64] -> FLOAT32/64; exact target
 * unsigned conversion, including the signed split/double exception behavior.
 * FP_STATE_AFTER: [state,FP operation] -> state after that operation.
 * FP_STATE_CLOBBER: [state,CALL] -> unknown state after that call.
 * IEEE state includes rounding, exception masks/status, denormal handling,
 * and synchronous traps. Every dynamic FP operation must execute once at its
 * origin even when its result is dead. Scalar facts never remove the event.
 * BITCAST changes INTEGER/FLOAT interpretation without changing any bits. */
/* SDIV is a partial pure signed quotient: equal integer widths1..64, truncate
 * toward zero. Divide-by-zero and signed MIN/-1 produce undefined facts. An
 * architecture lifter must prove a dynamic divide cannot fault before using
 * this operation to represent an instruction with observable fault behavior. */
/* BYTE_JOIN is a pure little-endian INTEGER8/16/32/64 assembly. Exactly
 * bits/8 scalar INTEGER/POINTER inputs contribute one output byte each. The
 * immediate packs one 3-bit source-byte index per input; other bits are zero.
 * Source bits can be undefined; joining never strengthens their definedness.
 * Used for checked in-place LOAD replacement, preserving its ID and origin. */
/* Dynamic FP operations all execute once and thread the FP-state token. */
bool xdc_ir_is_fp_operation(xdc_ir_op);
/* Same floating operand value: identical, or bit casts of one value. */
bool xdc_ir_same_fp_operand(const xdc_ir_graph *, xdc_ir_id, xdc_ir_id);
bool xdc_ir_graph_init(xdc_ir_graph *, const unsigned *widths, size_t variables, size_t node_limit, size_t block_limit);
void xdc_ir_graph_free(xdc_ir_graph *);
uint32_t xdc_ir_add_block(xdc_ir_graph *, uint64_t address);
/* Pure synthetic control at the same physical PC as its non-synthetic parent.
 * Finalization requires parent dominance, only parent/sibling predecessors,
 * unchanged variable outputs, and scalar effect-free nodes with parent origin.
 * Ordinary add_block still rejects duplicate physical addresses. */
uint32_t xdc_ir_add_control_block(xdc_ir_graph *, uint32_t physical_parent);
bool xdc_ir_begin_block(xdc_ir_graph *, uint32_t block);
bool xdc_ir_set_initial(xdc_ir_graph *, unsigned variable, xdc_ir_id value);
xdc_ir_id xdc_ir_read(const xdc_ir_graph *, unsigned variable);
bool xdc_ir_write(xdc_ir_graph *, unsigned variable, xdc_ir_id value);
/* UNDEFINED optionally accepts one same-width scalar provenance dependency.
 * Its bits remain undefined; the dependency only records a prior ABI identity.
 * With a dependency it belongs to its construction block (or entry context). */
xdc_ir_id xdc_ir_make(xdc_ir_graph *, xdc_ir_op, xdc_ir_type, const xdc_ir_id *inputs, size_t input_count, uint64_t immediate, xdc_ir_origin);
xdc_ir_id xdc_ir_constant(xdc_ir_graph *, unsigned bits, uint64_t value);
xdc_ir_id xdc_ir_parameter(xdc_ir_graph *, xdc_ir_type, const char *name);
bool xdc_ir_name(xdc_ir_graph *, xdc_ir_id, const char *name);
bool xdc_ir_jump(xdc_ir_graph *, uint32_t target);
bool xdc_ir_branch(xdc_ir_graph *, xdc_ir_id condition, uint32_t yes, uint32_t no);
bool xdc_ir_return(xdc_ir_graph *, xdc_ir_id value); /* NONE means void. */
bool xdc_ir_noreturn(xdc_ir_graph *);
bool xdc_ir_trap(xdc_ir_graph *);
/* Wire phi operands, mark reachability, validate dominance and compute idoms. */
bool xdc_ir_finalize(xdc_ir_graph *);
/* Copies a contract into an unfinalized graph. Duplicate call contracts fail.
 * Finalization validates dependencies dominate the call; analysis preserves
 * their scalar facts without adding arguments to the emitted signature. */
bool xdc_ir_set_call_summary(xdc_ir_graph *, xdc_ir_id call, bool preserves_other_memory, bool noncapturing, bool reads_memory, const xdc_ir_call_write *, size_t);
const xdc_ir_call_summary *xdc_ir_get_call_summary(const xdc_ir_graph *, xdc_ir_id call);
bool xdc_ir_dominates(const xdc_ir_graph *, uint32_t dominator, uint32_t block);
/* Monotone scalar propagation; exhaustion fails instead of returning partial facts. */
bool xdc_ir_analyze(xdc_ir_graph *, size_t iteration_limit);
/* Rewire phi operands from unchanged CFG/output tables after a checked node
 * rewrite, validate dominance again, discard all old facts/replacements, and
 * analyze afresh. This cannot change block topology or the variable layout. */
bool xdc_ir_refresh(xdc_ir_graph *);
/* Replace each LOAD by a COPY of an earlier equivalent LOAD: the same
 * resolved memory version and address, the same type, neither volatile, and
 * the earlier one dominating. No write can intervene between them. Refreshes
 * facts when anything changed; merged may be NULL. */
bool xdc_ir_merge_loads(xdc_ir_graph *, size_t *merged);
/* The value that stands for this one; here because it is asked for everywhere. */
static inline xdc_ir_id xdc_ir_resolve(const xdc_ir_graph *g, xdc_ir_id id)
{
    if (!g || id >= g->node_count) return XDC_IR_NONE;
    for (size_t limit = 0; limit < g->node_count; limit++) {
        xdc_ir_id next = g->nodes[id].replacement;
        if (next == XDC_IR_NONE) return id;
        if (next >= g->node_count) return XDC_IR_NONE;
        id = next;
    }
    return XDC_IR_NONE;
}

#endif
