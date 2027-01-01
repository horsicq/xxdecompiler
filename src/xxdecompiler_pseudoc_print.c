/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_print.h"
#include "xxdecompiler_pseudoc_private.h"
#include "xxdecompiler_pseudoc_abi.h"
#include "xxdecompiler_pseudoc_loops.h"
#include "xxdecompiler_pseudoc_jumptable.h"
#include "xxdecompiler_pseudoc_float_literal.h"
#include "xxdecompiler_pseudoc_readonly.h"
#include "xxdecompiler_pseudoc_fp_coalesce.h"
#include "xxdecompiler_pseudoc_parameter_coalesce.h"
#include "xxdecompiler_pseudoc_intrinsic.h"
#include "xxdecompiler_internal.h"
#include <ctype.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct aggregate_argument {
    xdc_ir_id call;
    unsigned input;
    xdc_type_id type;
    char *name;
} aggregate_argument;
/* DISPLAY partial splitting: one wide STORE whose bytes exactly cover
 * consecutive scalar members is rendered as one assignment per member. */
typedef struct split_piece {
    unsigned offset, bits;
    xdc_ir_type type;
} split_piece;
typedef struct split_plan {
    xdc_ir_id store;
    unsigned count;
    split_piece pieces[8];
    xdc_ast_id source;    /* Copy source address, or NONE for a constant value. */
    bool disjoint;        /* Source and destination provably distinct objects: no temporaries. */
    xdc_ir_id inlined;    /* Copy source LOAD, rendered only through this split. */
    xdc_ast_id values[8]; /* Computed value: exact per-member slices, else NONE. */
    char temps[8][32];    /* Copy pieces after the first are read before any write. */
} split_plan;
/* DISPLAY constant character sequence written by consecutive stores. */
typedef struct string_run {
    xdc_ir_id last;     /* Statement position: every member store has executed. */
    xdc_ast_id pointer; /* Character pointer atom (NONE for frame/global objects). */
    unsigned kind;      /* 0 pointer, 1 local object, 2 global object. */
    size_t object;      /* Local or global index. */
    const char *member; /* Character-array member of a record object, or NULL. */
    xdc_ast_id atoms[8];
    int64_t coefs[8];
    unsigned atom_count;
    int64_t start; /* Byte offset of the first character. */
    unsigned length, element;
    unsigned char data[256];
} string_run;
/* Summary of the stores that can feed one local, at one recursion
 * depth, during a single address query. */
typedef struct address_readback {
    size_t slot, found, stores;
    uint64_t part;
    unsigned depth;
    bool valid, other;
} address_readback;
enum { ADDRESS_READBACK_SLOTS = 128 };

typedef struct source_printer {
    const xdc_ir_graph *graph;
    const xdc_source_print_options *options;
    xdc_ast ast;
    xdc_flow flow;
    xdc_loops loops;
    xdc_buffer text;
    char **names;
    char *aggregate_result_name;
    aggregate_argument *aggregate_arguments;
    size_t aggregate_argument_count;
    bool shift_helpers[65], divide_helpers[65];
    char **edge_names;
    uint32_t *reread, reread_walk;
    size_t reread_local; /* The variable the value in question is read from. */
    uint32_t *reader_begin; /* Who reads each value: see next_reader(). */
    xdc_ir_id *readers;
    uint32_t *block_begin; /* The nodes of each block: see next_in_block(). */
    xdc_ir_id *block_nodes;
    bool name_repeated; /* Large repeated expressions get variables. */
    bool member_types, member_types_known;
    uint32_t *marked, mark_walk; /* The walk that last visited a value, */
    xdc_ir_type *marked_type;    /* and the type it asked for. */
    unsigned char *needed, *marking, *inline_load, *inline_fp, *edge_temp_used;
    unsigned char *materialized;
    unsigned char *explicit_value;   /* DISPLAY: a pure value kept as its own variable. */
    xdc_ir_id *phi_rereads;          /* DISPLAY: a PHI of equal reads is one re-read at its join. */
    bool sign_parent;                /* The expression being printed is an operand of a sign-inheriting operation. */
    bool untyped_argument;           /* The expression being printed is a call argument of undefined type. */
    unsigned under_cast;             /* The expression being printed stands right after a cast to this many bits. */
    unsigned char *signed_results;   /* DISPLAY: undefined call results inferred int (arithmetic uses). */
    bool array_leaf;                 /* Printing the base of an array-pointer term itself. */
    xdc_type_id pointer_literal;     /* DISPLAY: declared pointer type a constant operand takes, or NONE. */
    xdc_type_id pointer_destination; /* DISPLAY: declared pointer type the value being stored is converted to, or NONE. */
    bool lvalue_store;               /* The lvalue being printed is a store destination. */
    unsigned char *register_inputs;  /* 1: this undefined register value is a named presentation input. */
    bool register_inputs_ready;
    unsigned *register_input_order; /* Of the values that calls destroyed in one register: 0, 1, 2... */
    int facet;               /* Union facet index+1 applying to the store being printed, or 0. */
    unsigned union_bits[64]; /* Widest access this function makes to each union global. */
    bool facet_hit;          /* That facet selected its field. */
    uint64_t used_facets;
    xdc_ir_id *call_store; /* DISPLAY: the store a call result goes straight to (printed with the call). */
    unsigned char *fused_store;
    unsigned char *cloned_phi; /* PHI storage eliminated by pure terminal-path specialization. */
    xdc_ir_type *locals;
    xdc_ir_id *coalesced;
    xdc_ir_id *phi_group;
    size_t *phi_begin; /* Block-indexed immutable PHI list, including promoted memory joins. */
    xdc_ir_id *phis;
    bool extra_phis;
    xdc_ast_id *hoisted_rhs; /* NONE for a common constant; otherwise exact global RHS identity. */
    uint32_t *hoisted_phi;   /* Scoped branch whose pure arms share a constant copy. */
    uint32_t block, edge_from, edge_to;
    bool on_edge;
    bool byte_addresses;
    bool bitvector_arithmetic;
    bool acyclic, aggregate_parameters;
    unsigned char *emitted;
    /* DISPLAY memory-variable for loops: per loop, the preheader's final
     * store (init) and the latch's final store (update) of one local; both
     * statements render in the for header instead of the body. */
    xdc_ir_id *memory_for_init, *memory_for_step;
    unsigned char *for_skip, *memory_for_used, *memory_for_banned;
    /* Nonzero: the value may be an address of this activation's frame. Valid
     * only while frame_contained holds (no frame address reaches memory, a
     * call or the result), which makes every other value frame-disjoint. */
    unsigned char *frame_value;
    bool frame_contained;
    /* DISPLAY dead-store folding: a store to a scalar local overwritten by the
     * next store, whose only intervening re-read feeds that store, is not
     * rendered; the re-read prints the stored value (iSum = iSum + c + d). */
    xdc_ir_id *load_forward;
    address_readback *readbacks;
    unsigned char *forward_keep; /* Store whose value is forwarded but still written. */
    size_t *load_uses;
    uint32_t *load_use_block;
    xdc_ir_id *load_use_node, current_statement;
    unsigned char *load_conditional;
    bool lazy_expression;
    uint32_t omitted_edge_from, omitted_edge_to;
    uint32_t loop_body_header; /* 1 + header whose loop form is being emitted (0: none). */
    /* DISPLAY gotos for irreducible flow: blocks >= real_blocks are, in pairs,
     * a reachable terminal stub (successor of the goto source) and an
     * unreachable phantom keeping the target's predecessor slot. */
    const xdc_ir_graph *real_graph;
    size_t real_blocks, goto_count;
    /* Set only for the structuring attempt that is allowed to label a block
     * and jump to it; the first attempt runs without it, so a function that
     * structures unaided keeps exactly the text it had. */
    bool label_blocks;
    unsigned char *late;   /* Join variables an earlier round printed without having marked them; 2: found by the name alone. */
    bool late_found;
    uint32_t goto_source[64], goto_target[64];
    xdc_flow join_flow;
    bool shadowed;
    char goto_labels[64][96];
    uint64_t used_labels;
    uint32_t comment_block[64]; /* Block rendering each comment, NONE if absent. */
    unsigned char comment_done[64];
    bool comment_trial;
    xdc_ir_id omitted_phi; /* NONE: omit the whole edge; else only this phi's copy. */
    xdc_ir_id *merged;     /* Latch update assigned in place to its loop phi (DISPLAY), else NONE. */
    const char *error;
    xdc_ir_id failed_value;
    uint64_t used_globals, used_callees, used_values, used_locals;
    const char *data_names[64];
    uint64_t data_addresses[64], direct_data;
    size_t data_sizes[64];
    bool mixed_access;
    bool uses_ds16;
    unsigned raw_types;
    uint64_t used_data, pointer_data;
    xdc_ir_type *load_types;
    unsigned char *untyped_groups;
    uint64_t given_locals; /* Frame objects whose address goes to a call or into memory, by index. */
    bool implicit_signed[64]; /* DISPLAY refinement of implicit frame slots. */
    char implicit_names[64][64];
    /* DISPLAY: an implicit frame slot that is the spill of an otherwise dead
     * parameter carries that parameter's identity (ID+1; 0 for none), and
     * its spill store is not rendered. */
    xdc_ir_id slot_parameter[64], slot_spill[64];
    split_plan *splits;
    size_t split_count;
    string_run *strings;
    size_t string_count;
    xdc_ast_id narrow_operands[2];         /* Operands of a same-width DISPLAY + - * (signed narrowing allowed). */
    bool inline_marked;                    /* A render decided a re-read load: render again. */
    const xdc_type_node *relative_context; /* DISPLAY: value assigned to a relative pointer. */
    unsigned slice_narrow;                 /* Bitfield slicing: storage width for low-bit arithmetic (0: off). */
    bool slice_signed;
    xdc_ast_id slice_load_address; /* Bitfield slicing: loads of this address become field reads. */
    unsigned char *string_store;   /* 1: member of a run, 2: its emitting store. */
} source_printer;
/* The nodes with an input that resolves to each value, ascending and once
 * each: those of value v are readers[reader_begin[v]] up to reader_begin[v + 1].
 * The graph does not change while it is printed. */
static bool index_readers(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    const size_t count = g->node_count;
    size_t inputs = 0;
    for (size_t i = 0; i < count; i++) inputs += g->nodes[i].input_count;
    if (inputs >= UINT32_MAX) return false;
    uint32_t *begin = calloc(count + 2, sizeof(*begin)), *last = malloc((count + 1) * sizeof(*last));
    xdc_ir_id *readers = malloc((inputs + 1) * sizeof(*readers));
    if (!begin || !last || !readers) {
        free(begin);
        free(last);
        free(readers);
        return false;
    }
    for (unsigned fill = 0; fill < 2; fill++) {
        for (size_t i = 0; i < count; i++) last[i] = XDC_IR_NONE;
        for (size_t i = 0; i < count; i++)
            for (size_t k = 0; k < g->nodes[i].input_count; k++) {
                const xdc_ir_id value = xdc_ir_resolve(g, g->nodes[i].inputs[k]);
                if (value >= count || last[value] == i) continue;
                last[value] = (uint32_t)i;
                if (fill) readers[begin[value + 1]++] = (xdc_ir_id)i;
                else begin[value + 2]++;
            }
        /* begin[v + 1] is now where v's readers start, and after the second pass where they end. */
        for (size_t i = 0; !fill && i < count; i++) begin[i + 2] += begin[i + 1];
    }
    free(last);
    p->reader_begin = begin;
    p->readers = readers;
    p->block_begin = begin = calloc(g->block_count + 2, sizeof(*begin));
    p->block_nodes = malloc((count + 1) * sizeof(*p->block_nodes));
    if (!begin || !p->block_nodes) return false;
    for (size_t i = 0; i < count; i++)
        if (g->nodes[i].block < g->block_count) begin[g->nodes[i].block + 2]++;
    for (size_t b = 0; b < g->block_count; b++) begin[b + 2] += begin[b + 1];
    for (size_t i = 0; i < count; i++)
        if (g->nodes[i].block < g->block_count) p->block_nodes[begin[g->nodes[i].block + 1]++] = (xdc_ir_id)i;
    return true;
}
/* The same for the nodes of one block, ascending. */
static inline bool next_in_block(const source_printer *p, uint32_t block, size_t *k, size_t *node)
{
    if (block >= p->graph->block_count || *k >= p->block_begin[block + 1] - p->block_begin[block]) return false;
    *node = p->block_nodes[p->block_begin[block] + (*k)++];
    return true;
}
/* for (size_t node, k = 0; next_reader(p, value, &k, &node);) visits what
 * for (node...) if (some input of node resolves to value) would. */
static inline bool next_reader(const source_printer *p, xdc_ir_id value, size_t *k, size_t *node)
{
    if (value >= p->graph->node_count || *k >= p->reader_begin[value + 1] - p->reader_begin[value]) return false;
    *node = p->readers[p->reader_begin[value] + (*k)++];
    return true;
}
static bool fail(source_printer *p, const char *message, xdc_ir_id id)
{
    if (!p->error) {
        p->error = message;
        p->failed_value = id;
    }
    return false;
}
/* C helpers for intrinsics with no single spelling across the compilers.
 * Guard their definitions when multiple functions share a translation unit. */
static bool bit_helper(xdc_buffer *out, unsigned id)
{
    /* DOS port I/O and interrupt control have no portable header. */
    if (id == XDC_INTRINSIC_IN8) return xdc_append(out, "extern uint8_t inportb(uint16_t);\n");
    if (id == XDC_INTRINSIC_IN16) return xdc_append(out, "extern uint16_t inport(uint16_t);\n");
    if (id == XDC_INTRINSIC_OUT8) return xdc_append(out, "extern void outportb(uint16_t, uint8_t);\n");
    if (id == XDC_INTRINSIC_OUT16) return xdc_append(out, "extern void outport(uint16_t, uint16_t);\n");
    if (id == XDC_INTRINSIC_CLI) return xdc_append(out, "extern void disable(void);\n");
    if (id == XDC_INTRINSIC_STI) return xdc_append(out, "extern void enable(void);\n");
    if (id == XDC_INTRINSIC_CPUID)
        return xdc_append(out,
            "#ifndef XDC_DEFINED_CPUID_REGISTER\n#define XDC_DEFINED_CPUID_REGISTER\n"
            "#ifdef _MSC_VER\n#include <intrin.h>\n#else\n#include <cpuid.h>\n#endif\n"
            "static uint32_t CPUID_REGISTER(uint32_t leaf, uint32_t subleaf, unsigned r)\n{\n"
            "#ifdef _MSC_VER\n    int regs[4];\n    __cpuidex(regs, (int)leaf, (int)subleaf);\n"
            "#else\n    unsigned regs[4];\n    __cpuid_count(leaf, subleaf, regs[0], regs[1], regs[2], regs[3]);\n#endif\n"
            "    return (uint32_t)regs[r & 3];\n}\n#endif\n");
    if (id < XDC_INTRINSIC_HIGHEST_BIT32 || id > XDC_INTRINSIC_LOWEST_BIT64) return true;
    const unsigned bits = id == XDC_INTRINSIC_HIGHEST_BIT64 || id == XDC_INTRINSIC_LOWEST_BIT64 ? 64 : 32;
    const char *name = xdc_intrinsic_name(id);
    return xdc_printf(out, "#ifndef XDC_DEFINED_%s\n#define XDC_DEFINED_%s\n"
                           "static uint32_t %s(uint%u_t x)\n{\n    uint32_t n = 0;\n",
                      name, name, name, bits) &&
           xdc_append(out, id >= XDC_INTRINSIC_LOWEST_BIT32 ?
                      "    while (x && !(x & 1)) { x >>= 1; ++n; }\n" :
                      "    while (x >>= 1) ++n;\n") &&
           xdc_append(out, "    return n;\n}\n#endif\n");
}

static bool display(const source_printer *p)
{
    return p->options->dialect == XDC_SOURCE_DISPLAY;
}
static const char *noreturn_text(const source_printer *p, bool trap)
{
    if (trap) return "__builtin_trap();\n";
    return p->options->msvc_syntax ? "__assume(0);\n" : "__builtin_unreachable();\n";
}

/* After a switch that has a case for every value. The C modes print C that
 * any compiler takes, and Visual C++ has no __builtin_unreachable. */
static const char *unreachable_text(const source_printer *p)
{
    if (p->options->msvc_syntax) return noreturn_text(p, false);
    return p->options->exact_negation ? "/* Not reached: every value has its case. */\n" : "__builtin_unreachable();\n";
}
/* Which undefined register values Ghidra presents as named inputs: a value a
 * call destroyed (extraout_REG), and an entry live-in used only as the target
 * of an indirect call (in_REG). A value that reaches the function's result is
 * never one: an undefined result stays a refusal. */
static void register_inputs_compute(source_printer *p)
{
    if (p->register_inputs_ready) return;
    p->register_inputs_ready = true;
    const xdc_ir_graph *g = p->graph;
    if (!display(p) || !p->options->register_names) return;
    unsigned char *allowed = calloc(g->node_count ? g->node_count : 1, 1);
    unsigned char *returned = calloc(g->node_count ? g->node_count : 1, 1);
    xdc_ir_id *work = malloc((g->node_count ? g->node_count : 1) * sizeof(*work));
    if (!allowed || !returned || !work) {
        free(allowed);
        free(returned);
        free(work);
        return;
    }
    size_t tail = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].result != XDC_IR_NONE) {
                xdc_ir_id v = xdc_ir_resolve(g, g->blocks[b].result);
                if (v < g->node_count && !returned[v]) {
                    returned[v] = 1;
                    work[tail++] = v;
                }
            }
        }
    while (tail) {
        const xdc_ir_node *n = g->nodes + work[--tail];
        for (size_t j = 0; j < n->input_count; j++) {
            xdc_ir_id in = xdc_ir_resolve(g, n->inputs[j]);
            if (in < g->node_count && !returned[in]) {
                returned[in] = 1;
                work[tail++] = in;
            }
        }
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_UNDEFINED || n->type.kind != XDC_IR_INTEGER || returned[i]) continue;
        allowed[i] = 1;
    }
    free(returned);
    free(work);
    p->register_inputs = allowed;
}
static bool register_input(const source_printer *p, xdc_ir_id id, char *name, size_t size)
{
    const xdc_ir_graph *g = p->graph;
    if (!display(p) || !p->options->register_names || id >= g->node_count || g->nodes[id].op != XDC_IR_UNDEFINED || g->nodes[id].type.kind != XDC_IR_INTEGER)
        return false;
    if (!p->register_inputs || !p->register_inputs[id]) return false;
    for (size_t v = 0; v < p->options->register_name_count && v < g->variable_count; v++)
        if (xdc_ir_resolve(g, g->initial[v]) == id && p->options->register_names[v]) {
            if (v < 32 && p->options->argument_registers >> v & 1) return false;
            snprintf(name, size, "in_%s", p->options->register_names[v]);
            return true;
        }
    unsigned reg = g->nodes[id].origin.operand;
    if (reg >= p->options->register_name_count || !p->options->register_names[reg] || g->variable_bits[reg] != g->nodes[id].type.bits) return false;
    for (size_t i = 0; i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_CALL && g->nodes[i].origin.address == g->nodes[id].origin.address) {
            const unsigned order = p->register_input_order ? p->register_input_order[id] : 0;
            if (order) snprintf(name, size, "extraout_%s_%02u", p->options->register_names[reg], order - 1);
            else snprintf(name, size, "extraout_%s", p->options->register_names[reg]);
            return true;
        }
    return false;
}
/* A goto stub of the shadow view (its index into goto_source/goto_target). */
static bool goto_stub(const source_printer *p, uint32_t block, size_t *index)
{
    if (!p->shadowed || block < p->real_blocks || (block - p->real_blocks) % 2) return false;
    size_t k = (block - p->real_blocks) / 2;
    if (k >= p->goto_count) return false;
    if (index) *index = k;
    return true;
}
/* A join variable that only its loop update writes and names, found so by the
 * round before: what it holds on entry, a register that carries nothing, is
 * read nowhere (the leaf of the join itself is refused) and not assigned. */
static bool runs_before(const xdc_ir_graph *, xdc_ir_id, xdc_ir_id);
static bool update_only(const source_printer *p, xdc_ir_id phi, size_t input)
{
    return p->late && p->late[phi] == 2 && p->graph->nodes[xdc_ir_resolve(p->graph, p->graph->nodes[phi].inputs[input])].op == XDC_IR_UNDEFINED;
}
/* A conditional move: DISPLAY names it and assigns it under its predicate,
 * as Ghidra's branching p-code for CMOV renders. */
static bool boolean_value(const xdc_ir_graph *g, xdc_ir_id id, unsigned depth)
{
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 8) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_CONSTANT) return n->immediate <= 1;
    if (n->type.bits == 1) return true;
    if ((n->op == XDC_IR_ZEXT || n->op == XDC_IR_TRUNC || n->op == XDC_IR_COPY) && n->input_count == 1) return boolean_value(g, n->inputs[0], depth + 1);
    return n->op == XDC_IR_SELECT && n->input_count == 3 && boolean_value(g, n->inputs[1], depth + 1) && boolean_value(g, n->inputs[2], depth + 1);
}
/* A comparison, or a choice between small constants, has type int in C
 * whatever width the value has here: shifting it left needs that width. */
static bool printed_as_int(const source_printer *p, xdc_ast_id id, unsigned depth)
{
    if (id >= p->ast.count || depth > 16) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->type.bits == 1) return true;
    switch (e->op) {
        case XDC_IR_CONSTANT: return e->immediate <= INT32_MAX;
        case XDC_IR_ZEXT:
        case XDC_IR_COPY: return e->input_count == 1 && printed_as_int(p, e->inputs[0], depth + 1);
        case XDC_IR_SELECT: return e->input_count == 3 && printed_as_int(p, e->inputs[1], depth + 1) && printed_as_int(p, e->inputs[2], depth + 1);
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR:
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL: return e->input_count == 2 && printed_as_int(p, e->inputs[0], depth + 1) && printed_as_int(p, e->inputs[1], depth + 1);
        default: return false;
    }
}
/* A product with a constant above the signed range is unsigned in C. */
static bool unsigned_factor(const source_printer *p, xdc_ast_id id)
{
    if (id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op != XDC_IR_MUL || e->input_count != 2 || !e->type.bits) return false;
    for (unsigned k = 0; k < 2; k++) {
        const xdc_ast_expression *c = p->ast.expressions + e->inputs[k];
        if (c->op == XDC_IR_CONSTANT && (c->immediate >> (e->type.bits - 1) & 1)) return true;
    }
    return false;
}
static bool conditional_select(const source_printer *p, xdc_ir_id id)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    /* A 0/1 selection stays a predicate expression (for example NAN(x)). */
    return display(p) && n->op == XDC_IR_SELECT && n->origin.operand == 2 && n->input_count == 3 && n->type.kind == XDC_IR_INTEGER && n->type.bits > 1 &&
           n->block != XDC_IR_NONE && !boolean_value(p->graph, id, 0);
}
static bool private_store(const source_printer *p, size_t id)
{
    if (p->graph->nodes[id].op != XDC_IR_STORE) return false;
    for (size_t k = 0; k < p->options->local_count && k < 64; k++)
        if (p->slot_parameter[k] && p->slot_spill[k] == id) return true;
    return p->options->private_stores && p->options->private_stores[id];
}
static bool fp_operation(xdc_ir_op op)
{
    return xdc_ir_is_fp_operation(op);
}
static bool fp_helper(const source_printer *p, const xdc_ir_node *n, char *name, size_t capacity)
{
    if (n->op == XDC_IR_FP_I_TO_F) snprintf(name, capacity, "xdc_x86_cvtsi%u_f%u", p->graph->nodes[n->inputs[1]].type.bits, n->type.bits);
    else if (n->op == XDC_IR_FP_U_TO_F) snprintf(name, capacity, "xdc_x86_cvtui%u_f%u", p->graph->nodes[n->inputs[1]].type.bits, n->type.bits);
    else if (n->op == XDC_IR_FP_F_TO_F) snprintf(name, capacity, "xdc_x86_convert_f%u_f%u", p->graph->nodes[n->inputs[1]].type.bits, n->type.bits);
    else if (n->op == XDC_IR_FP_F_TO_I) snprintf(name, capacity, "xdc_x86_cvtt_f%u_i%u", p->graph->nodes[n->inputs[1]].type.bits, n->type.bits);
    else if (n->op == XDC_IR_FP_COMPARE) snprintf(name, capacity, "xdc_x86_compare_f%u", p->graph->nodes[n->inputs[1]].type.bits);
    else if (n->op == XDC_IR_FP_MUL || n->op == XDC_IR_FP_ADD || n->op == XDC_IR_FP_SUB || n->op == XDC_IR_FP_DIV)
        snprintf(name, capacity, "xdc_x86_%s_f%u",
                 n->op == XDC_IR_FP_MUL   ? "mul"
                 : n->op == XDC_IR_FP_ADD ? "add"
                 : n->op == XDC_IR_FP_DIV ? "div"
                                          : "sub",
                 n->type.bits);
    else return false;
    return true;
}
static bool folded_store(const source_printer *, xdc_ir_id);
/* DISPLAY: an unused integer-to-float conversion of a constant the target
 * format holds exactly raises no FP exception; it has no source effect. */
static bool exact_dead_conversion(const source_printer *p, size_t id)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    /* The unused lanes of an unpacked uint64 conversion subtract an
     * exact binary64 power from that power plus an integer multiple of
     * its unit in the last place. Neither subtraction can raise flags. */
    if (display(p) && !p->needed[id] && n->op == XDC_IR_FP_SUB && n->type.bits == 64) {
        const xdc_ir_node *a = p->graph->nodes + xdc_ir_resolve(p->graph, n->inputs[1]);
        const xdc_ir_node *b = p->graph->nodes + xdc_ir_resolve(p->graph, n->inputs[2]);
        const uint64_t top = UINT64_C(0xffffffff00000000);
        if (xdc_pc_bits_constant(b->facts) && (b->facts.value == UINT64_C(0x4330000000000000) || b->facts.value == UINT64_C(0x4530000000000000)) &&
            (a->facts.known & top) == top && (a->facts.value & top) == b->facts.value) return true;
    }
    /* An unused widening float conversion is exact (a lane nobody reads). */
    if (display(p) && n->op == XDC_IR_FP_F_TO_F && n->input_count == 2 && !p->needed[id] && n->type.bits > p->graph->nodes[n->inputs[1]].type.bits) return true;
    if (!display(p) || n->op != XDC_IR_FP_I_TO_F || n->input_count != 2 || p->needed[id]) return false;
    xdc_ir_id in = xdc_ir_resolve(p->graph, n->inputs[1]);
    if (in >= p->graph->node_count) return false;
    const xdc_ir_node *value_node = p->graph->nodes + in;
    bool constant = value_node->op == XDC_IR_CONSTANT || (value_node->facts_reached && xdc_pc_bits_constant(value_node->facts));
    if (!constant) return false;
    unsigned bits = value_node->type.bits;
    uint64_t v = (value_node->op == XDC_IR_CONSTANT ? value_node->immediate : value_node->facts.value) & xdc_pc_width_mask(bits);
    int64_t value = bits < 64 && (v >> (bits - 1)) ? (int64_t)(v | ~xdc_pc_width_mask(bits)) : (int64_t)v;
    uint64_t magnitude = value < 0 ? (uint64_t)(-(value + 1)) + 1 : (uint64_t)value;
    return magnitude <= (n->type.bits == 32 ? (UINT64_C(1) << 24) : (UINT64_C(1) << 53));
}
static bool source_effect(const source_printer *p, size_t id)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    if (n->op == XDC_IR_STORE && p->load_forward && folded_store(p, (xdc_ir_id)id)) return false; /* Not rendered. */
    if (exact_dead_conversion(p, id)) return false;
    if (n->op == XDC_IR_LOAD && p->load_forward && p->load_forward[id] != XDC_IR_NONE) return false; /* Prints the folded value. */
    return !private_store(p, id) && (p->materialized[id] || n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp_operation(n->op));
}
static bool runtime_name(const source_printer *p, const char *name)
{
    if (display(p))
        return !strcmp(name, "FLOAT4_BITS") || !strcmp(name, "FLOAT8_BITS") || !strcmp(name, "FLOAT4_RAW_BITS") || !strcmp(name, "FLOAT8_RAW_BITS") ||
               !strcmp(name, "FLOAT4_COMPARE") || !strcmp(name, "FLOAT8_COMPARE") || !strcmp(name, "FLOAT10_COMPARE") || !strcmp(name, "FLOAT4_ABS") || !strcmp(name, "FLOAT8_ABS") ||
               !strcmp(name, "ABS") || !strcmp(name, "INFINITY") || !strcmp(name, "NAN");
    if (p->options->local_count && (!strcmp(name, "xdc_frame_base") || !strcmp(name, "xdc_return_value") || !strcmp(name, "xdc_private_stack_allocate") ||
                                    !strcmp(name, "xdc_private_stack_release")))
        return true;
    for (size_t i = 0; i < p->graph->node_count; i++) {
        const xdc_ir_node *n = p->graph->nodes + i;
        char helper[48];
        if (n->op == XDC_IR_LOAD) snprintf(helper, sizeof(helper), "xdc_load_le_%u", n->type.bits);
        else if (n->op == XDC_IR_STORE && !private_store(p, i)) snprintf(helper, sizeof(helper), "xdc_store_le_%u", p->graph->nodes[n->inputs[2]].type.bits);
        else if (n->op == XDC_IR_ASHR) snprintf(helper, sizeof(helper), "xdc_ashr_%u", n->type.bits);
        else if (n->op == XDC_IR_SDIV) snprintf(helper, sizeof(helper), "xdc_sdiv_%u", n->type.bits);
        else if (!fp_helper(p, n, helper, sizeof(helper))) continue;
        if (!strcmp(helper, name)) return true;
    }
    return false;
}
/* Real block for value queries: a goto stub or phantom shares the state at
 * the end of its goto source. */
static uint32_t flow_block(const source_printer *p, uint32_t block)
{
    if (!p->shadowed || block == XDC_IR_NONE || block < p->real_blocks) return block;
    size_t k = (block - p->real_blocks) / 2;
    return k < p->goto_count ? p->goto_source[k] : block;
}
static xdc_ast_id value_ast(source_printer *p, xdc_ir_id id)
{
    return p->on_edge ? xdc_ast_value_on_edge(&p->ast, &p->flow, flow_block(p, p->edge_from), flow_block(p, p->edge_to), id)
                      : xdc_ast_value_at(&p->ast, &p->flow, flow_block(p, p->block), id);
}
static const xdc_private_phi_slot *stack_value(const source_printer *p, xdc_ir_id id)
{
    for (size_t i = 0; i < p->options->stack_value_count; i++)
        if (p->options->stack_values[i].value == id) return p->options->stack_values + i;
    return NULL;
}
/* A named value of an integer type exactly as wide as its value (a scalar lock). */
static bool scalar_named_type(const xdc_type_graph *types, xdc_type_id type, unsigned bits)
{
    const xdc_type_node *n = types ? xdc_type_get(types, xdc_type_unalias(types, type)) : NULL;
    return n && (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_BOOL) && n->sized && n->size * 8 == bits;
}
static const xdc_source_value_binding *named_value(const source_printer *p, xdc_ir_id id, size_t *index)
{
    for (size_t i = 0; i < p->options->value_binding_count; i++)
        if (p->options->value_bindings[i].value == id) {
            if (index) *index = i;
            return p->options->value_bindings + i;
        }
    /* A named PHI variable is its whole PHI group, represented by the group root. */
    for (size_t i = 0; p->phi_group && i < p->options->value_binding_count; i++) {
        xdc_ir_id value = p->options->value_bindings[i].value;
        if (value < p->graph->node_count && p->graph->nodes[value].op == XDC_IR_PHI && id < p->graph->node_count && p->graph->nodes[id].op == XDC_IR_PHI &&
            p->phi_group[value] == id) {
            if (index) *index = i;
            return p->options->value_bindings + i;
        }
    }
    return NULL;
}
static xdc_ast_id named_definition(source_printer *p, xdc_ir_id id)
{
    uint32_t block = p->graph->nodes[id].block;
    return xdc_ast_definition_at(&p->ast, &p->flow, block == XDC_IR_NONE ? 0 : block, id);
}
static xdc_ast_id return_ast(source_printer *p, xdc_ir_id id)
{
    xdc_ast_id value = value_ast(p, id);
    if (value != XDC_IR_NONE && p->options->return_type.bits == 64 && p->options->types && p->options->result_type != XDC_TYPE_NONE) {
        const xdc_type_node *result = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->result_type));
        if (result && result->kind == XDC_TYPE_STRUCT) value = xdc_ast_extract(&p->ast, value, 0, 64);
    }
    if (value == XDC_IR_NONE || p->options->return_type.bits != 1) return value;
    if (!xdc_ast_is_boolean(&p->ast, value)) {
        xdc_pc_bitvector facts;
        if (!xdc_flow_facts(&p->flow, flow_block(p, p->block), id, &facts)) return XDC_IR_NONE;
        uint64_t high = xdc_pc_width_mask(facts.width) & ~UINT64_C(1);
        if ((facts.known & high) != high || (facts.value & high)) {
            fail(p, "Boolean return byte is not proven canonical", id);
            return XDC_IR_NONE;
        }
    }
    return xdc_ast_narrow(&p->ast, value, 1);
}
static unsigned storage_bits(unsigned bits)
{
    return bits <= 8 ? 8 : bits <= 16 ? 16 : bits <= 32 ? 32 : 64;
}
static bool type(source_printer *p, xdc_ir_type t)
{
    if (!t.bits) return xdc_append(&p->text, "void");
    if (t.kind == XDC_IR_MEMORY) return fail(p, "unsupported source type", XDC_IR_NONE);
    bool standard = display(p) && p->options->standard_types;
    if (t.kind == XDC_IR_FLOAT) {
        if (display(p) && t.bits == 80) return xdc_append(&p->text, standard ? "long double" : "float10"); /* x87 extended (Ghidra float10). */
        if (t.bits != 32 && t.bits != 64) return fail(p, "unsupported floating-point format", XDC_IR_NONE);
        if (standard) return xdc_append(&p->text, t.bits == 32 ? "float" : "double");
        return display(p) ? xdc_printf(&p->text, "float%u", t.bits / 8) : xdc_printf(&p->text, "uint%u_t", t.bits);
    }
    if (t.bits == 1) return xdc_append(&p->text, "bool");
    if (display(p) && t.kind == XDC_IR_POINTER) {
        xdc_ir_type target = {t.pointee_bits, XDC_IR_INTEGER, t.pointee_signed, 0, false};
        return type(p, target) && xdc_append(&p->text, " *");
    }
    if (standard) return xdc_printf(&p->text, "%sint%u_t", t.is_signed ? "" : "u", storage_bits(t.bits));
    if (display(p)) {
        if (t.bits == 8 && t.is_signed) return xdc_append(&p->text, "char");
        return xdc_printf(&p->text, "%sint%u", t.is_signed ? "" : "u", storage_bits(t.bits) / 8);
    }
    /* Executable values are guest bit patterns. Signed interpretation belongs
     * to operations, avoiding implementation-defined unsigned-to-signed casts. */
    return xdc_printf(&p->text, "uint%u_t", storage_bits(t.bits));
}
static xdc_ir_type integer_type(unsigned bits, bool sign)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, sign, 0, false};
}
static xdc_ir_type scalar_named_ir(const source_printer *p, xdc_type_id type)
{
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, type));
    return integer_type(n->kind == XDC_TYPE_BOOL ? 1 : n->value_bits, n->is_signed);
}
static const xdc_source_type_binding *type_binding(const source_printer *p, xdc_ir_id value)
{
    for (size_t i = 0; i < p->options->type_binding_count; i++)
        if (p->options->type_bindings[i].value == value) return p->options->type_bindings + i;
    return NULL;
}
static bool source_identity(source_printer *p, const char *identity)
{
    if (!identity) return fail(p, "unnamed source type or member", XDC_IR_NONE);
    char *safe = xdc_identifier(identity, XXDECOMPILER_C);
    bool ok = safe && !strcmp(safe, identity) && xdc_append(&p->text, safe);
    free(safe);
    return ok || fail(p, "type or member spelling is not implemented", XDC_IR_NONE);
}
static bool graph_type(source_printer *p, xdc_type_id id, bool indirect, unsigned depth);
/* Pointers (k levels) to an array: Ghidra spells "T (*name) [n]" and the
 * abstract type "T (*) [n]". Returns 0 when id is not such a type. */
static int array_pointer_type(source_printer *p, xdc_type_id id, const char *name, unsigned depth)
{
    unsigned pointers = 0;
    xdc_type_id at = id;
    for (;;) {
        const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, at));
        if (!n || n->kind != XDC_TYPE_POINTER || n->relative || pointers >= 8) break;
        pointers++;
        at = n->element;
    }
    const xdc_type_node *array = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, at));
    if (!pointers || !array || array->kind != XDC_TYPE_ARRAY) return 0;
    uint64_t extents[16];
    unsigned count = 0;
    for (;;) {
        const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, at));
        if (!n || n->kind != XDC_TYPE_ARRAY) break;
        const xdc_type_node *element = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, n->element));
        if (count == 16 || !element || !element->sized || !element->size || !n->sized) return -1;
        extents[count++] = n->size / element->size;
        at = n->element;
    }
    if (!graph_type(p, at, false, depth + 1) || !xdc_append(&p->text, " (")) return -1;
    for (unsigned i = 0; i < pointers; i++)
        if (!xdc_append(&p->text, "*")) return -1;
    if (name && !source_identity(p, name)) return -1;
    if (!xdc_append(&p->text, ") ")) return -1;
    for (unsigned i = 0; i < count; i++)
        if (!xdc_printf(&p->text, "[%" PRIu64 "]", extents[i])) return -1;
    return 1;
}
/* DISPLAY pointer declarators follow Ghidra: no space after a '*', so a
 * pointer to a pointer is "int4 **", not "int4 * *". */
static bool pointer_declarator(source_printer *p)
{
    if (display(p) && p->text.size && p->text.data[p->text.size - 1] == '*') return xdc_append(&p->text, "*");
    return xdc_append(&p->text, " *");
}
static bool graph_type(source_printer *p, xdc_type_id id, bool indirect, unsigned depth)
{
    const xdc_type_node *n = xdc_type_get(p->options->types, id);
    if (!n || depth > 64) return fail(p, "invalid source type graph binding", XDC_IR_NONE);
    if (indirect) return graph_type(p, id, false, depth + 1) && pointer_declarator(p);
    if (n->kind == XDC_TYPE_POINTER && !n->relative) {
        int array = array_pointer_type(p, id, NULL, depth);
        if (array) return array > 0;
    }
    if (n->kind == XDC_TYPE_POINTER && n->relative && n->name) return source_identity(p, n->name);
    if (n->kind == XDC_TYPE_POINTER) return graph_type(p, n->element, false, depth + 1) && pointer_declarator(p);
    if (n->kind == XDC_TYPE_STRUCT || n->kind == XDC_TYPE_UNION || n->kind == XDC_TYPE_ENUM || n->kind == XDC_TYPE_ALIAS) return source_identity(p, n->name);
    if (n->kind == XDC_TYPE_VOID) return xdc_append(&p->text, "void");
    if (n->kind == XDC_TYPE_BOOL) return xdc_append(&p->text, "bool");
    if (n->kind == XDC_TYPE_INTEGER) return type(p, integer_type(n->value_bits, n->is_signed));
    if (n->kind == XDC_TYPE_FLOAT && ((n->float_format == XDC_FLOAT_BINARY32 && n->value_bits == 32 && n->size == 4) ||
                                      (n->float_format == XDC_FLOAT_BINARY64 && n->value_bits == 64 && n->size == 8)))
        return type(p, (xdc_ir_type){n->value_bits, XDC_IR_FLOAT, false, 0, false});
    if (display(p) && n->kind == XDC_TYPE_FLOAT && n->float_format == XDC_FLOAT_X87_80 && n->value_bits == 80)
        return xdc_append(&p->text, p->options->standard_types ? "long double" : "float10");
    return fail(p, "source type declarator is not implemented", XDC_IR_NONE);
}
/* DISPLAY declarators follow Ghidra: "char *pchar" (no space after '*'). */
static bool declarator_space(source_printer *p)
{
    if (display(p) && p->text.size && p->text.data[p->text.size - 1] == '*') return true;
    return xdc_append(&p->text, " ");
}
/* Object declarator: arrays put their extents after the identity. */
static bool graph_declaration(source_printer *p, xdc_type_id id, const char *name)
{
    int array = array_pointer_type(p, id, name, 0);
    if (array) return array > 0;
    xdc_type_id base = id;
    uint64_t extents[16];
    unsigned count = 0;
    for (;;) {
        const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, base));
        if (!n || n->kind != XDC_TYPE_ARRAY) break;
        const xdc_type_node *element = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, n->element));
        if (count == 16 || !element || !element->sized || !element->size || !n->sized) return fail(p, "source array declarator is not representable", XDC_IR_NONE);
        extents[count++] = n->size / element->size;
        base = n->element;
    }
    if (!graph_type(p, base, false, 0) || !declarator_space(p) || !source_identity(p, name)) return false;
    for (unsigned i = 0; i < count; i++)
        if (!xdc_printf(&p->text, "[%" PRIu64 "]", extents[i])) return false;
    return true;
}
static const char *local_name(const source_printer *p, size_t index)
{
    const xdc_source_local_object *o = p->options->local_objects + index;
    if (index < 64 && p->slot_parameter[index] && p->names && p->names[p->slot_parameter[index] - 1]) return p->names[p->slot_parameter[index] - 1];
    return o->type == XDC_TYPE_NONE && index < 64 && p->implicit_names[index][0] ? p->implicit_names[index] : o->name;
}
static xdc_ir_type local_scalar(const source_printer *p, size_t index)
{
    xdc_ir_type t = p->options->local_objects[index].scalar;
    if (index < 64 && p->implicit_signed[index]) t.is_signed = true;
    return t;
}
static const xdc_source_callee_binding *callee_binding(source_printer *p, uint64_t address, size_t *index);
/* Ghidra's type inference: an undefined call result (no declared result type)
 * used as an operand of integer arithmetic (int-typed operations) is int. */
static bool undefined_signed_result(const source_printer *p, xdc_ir_id id)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + id;
    if (!display(p) || n->op != XDC_IR_CALL || n->intrinsic || n->type.kind != XDC_IR_INTEGER || n->type.is_signed || n->type.bits < 8) return false;
    for (size_t i = 0; i < p->options->callee_count; i++)
        if (p->options->callees[i].address == n->immediate && p->options->callees[i].result_type != XDC_TYPE_NONE) return false;
    xdc_ir_id carriers[8];
    size_t count = 0;
    carriers[count++] = id;
    for (size_t c = 0; c < count; c++)
        for (size_t q, k = 0; next_reader(p, carriers[c], &k, &q);) {
            const xdc_ir_node *u = g->nodes + q;
            if (u->block >= g->block_count || !g->blocks[u->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)q) != q) continue;
            if ((u->op == XDC_IR_ADD || u->op == XDC_IR_SUB || u->op == XDC_IR_MUL) && u->type.bits == n->type.bits) return true;
            if ((u->op == XDC_IR_ZEXT || u->op == XDC_IR_TRUNC || u->op == XDC_IR_INSERT) && count < 8) carriers[count++] = (xdc_ir_id)q;
        }
    return false;
}
static xdc_ir_type node_type(const source_printer *p, xdc_ir_id id)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    if (p->signed_results && p->signed_results[id]) {
        xdc_ir_type t = n->type;
        t.is_signed = true;
        return t;
    }
    if (n->op == XDC_IR_PHI || (p->explicit_value && p->explicit_value[id] && p->locals[id].bits)) return p->locals[id];
    if (n->op == XDC_IR_LOAD && p->load_types && p->load_types[id].bits == n->type.bits && p->load_types[id].kind == n->type.kind) return p->load_types[id];
    return n->type;
}
static bool value_type(source_printer *p, xdc_ir_id id, xdc_ir_type fallback);
/* "TYPE name" for a value, with Ghidra's pointer-to-array declarator. */
static bool value_declaration(source_printer *p, xdc_ir_id id, xdc_ir_type fallback, const char *name)
{
    const xdc_source_value_binding *named = named_value(p, id, NULL);
    const xdc_source_type_binding *binding = type_binding(p, id);
    if (display(p) && (named || (binding && !binding->indirect))) {
        int array = array_pointer_type(p, named ? named->type : binding->type, name, 0);
        if (array) return array > 0;
    }
    return value_type(p, id, fallback) && declarator_space(p) && xdc_append(&p->text, name);
}
static bool value_type(source_printer *p, xdc_ir_id id, xdc_ir_type fallback)
{
    const xdc_source_value_binding *named = named_value(p, id, NULL);
    if (display(p) && named) return graph_type(p, named->type, false, 0);
    const xdc_source_type_binding *binding = type_binding(p, id);
    return display(p) && binding ? graph_type(p, binding->type, binding->indirect, 0) : type(p, fallback);
}
static const xdc_source_callee_binding *callee_binding(source_printer *p, uint64_t address, size_t *index)
{
    for (size_t i = 0; i < p->options->callee_count; i++)
        if (p->options->callees[i].address == address) {
            if (index) *index = i;
            return p->options->callees + i;
        }
    return NULL;
}
/* Aggregate formals describe a use of a raw register carrier. Do not bind
 * the shared SSA value itself: another use can have a different layout or
 * remain scalar. The full interval projection removes only discarded bits. */
static xdc_type_id aggregate_argument_type(source_printer *p, xdc_ir_id call, unsigned input)
{
    if (call >= p->graph->node_count || p->graph->nodes[call].op != XDC_IR_CALL) return XDC_TYPE_NONE;
    const xdc_source_callee_binding *binding = callee_binding(p, p->graph->nodes[call].immediate, NULL);
    if (!binding || !input) return XDC_TYPE_NONE;
    unsigned first = 1 + (binding->indirect_result ? 1 : 0);
    if (input < first || input - first >= binding->parameter_count) return XDC_TYPE_NONE;
    xdc_type_id ref = binding->parameter_types[input - first];
    const xdc_type_node *type = ref == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, ref));
    return type && type->kind == XDC_TYPE_STRUCT ? ref : XDC_TYPE_NONE;
}
static xdc_ast_id call_argument_ast(source_printer *p, xdc_ir_id call, unsigned input)
{
    xdc_ast_id value = value_ast(p, p->graph->nodes[call].inputs[input]);
    return value != XDC_IR_NONE && aggregate_argument_type(p, call, input) != XDC_TYPE_NONE ? xdc_ast_extract(&p->ast, value, 0, 64) : value;
}
static const aggregate_argument *argument_local(const source_printer *p, xdc_ir_id call, unsigned input)
{
    for (size_t i = 0; i < p->aggregate_argument_count; i++)
        if (p->aggregate_arguments[i].call == call && p->aggregate_arguments[i].input == input) return p->aggregate_arguments + i;
    return NULL;
}
static bool equal_source_type(xdc_ir_type a, xdc_ir_type b)
{
    return a.bits == b.bits && a.kind == b.kind && a.is_signed == b.is_signed && a.pointee_bits == b.pointee_bits && a.pointee_signed == b.pointee_signed;
}
static bool callee_scalar_type(source_printer *p, xdc_type_id ref, xdc_ir_type actual)
{
    if (ref == XDC_TYPE_NONE) return true;
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, ref));
    if (n && n->kind == XDC_TYPE_ENUM) n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, n->element));
    if (!n) return false;
    if (n->kind == XDC_TYPE_VOID) return actual.bits == 0 && actual.kind == XDC_IR_MEMORY;
    if (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_BOOL) return actual.kind == XDC_IR_INTEGER && actual.bits == n->value_bits && actual.is_signed == n->is_signed;
    if (n->kind == XDC_TYPE_FLOAT) return actual.kind == XDC_IR_FLOAT && actual.bits == n->value_bits;
    return n->kind == XDC_TYPE_POINTER && actual.kind == XDC_IR_POINTER && actual.bits == 8 * n->size;
}
static bool callee_contract(source_printer *p, xdc_ir_id id, const xdc_source_callee_binding *binding)
{
    if (!binding) return true;
    const xdc_ir_node *n = p->graph->nodes + id;
    size_t hidden = binding->indirect_result ? 1 : 0;
    if (binding->variadic ? n->input_count < 1 + hidden + binding->parameter_count : n->input_count != 1 + hidden + binding->parameter_count)
        return fail(p, "callee source binding argument count differs", id);
    bool result_ok;
    if (hidden)
        result_ok = !n->type.bits && n->type.kind == XDC_IR_MEMORY && p->graph->nodes[n->inputs[1]].type.kind == XDC_IR_POINTER &&
                    p->graph->nodes[n->inputs[1]].type.bits == 8 * p->options->types->target.pointer_bytes;
    else {
        result_ok = callee_scalar_type(p, binding->result_type, n->type);
        const xdc_source_type_binding *value = type_binding(p, id);
        if (value && binding->result_type != XDC_TYPE_NONE && (value->indirect || value->type != binding->result_type))
            return fail(p, "callee result has contradictory type identities", id);
        const xdc_type_node *result =
            binding->result_type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->result_type));
        if (result && result->kind == XDC_TYPE_STRUCT)
            result_ok = result->sized && result->size == 8 && n->type.kind == XDC_IR_INTEGER && n->type.bits == 64 && value && !value->indirect &&
                        value->type == binding->result_type;
    }
    if (!result_ok) return fail(p, "callee source binding result type differs", id);
    for (size_t arg = 0; arg < binding->parameter_count; arg++) {
        xdc_ir_type actual = p->graph->nodes[n->inputs[1 + hidden + arg]].type;
        bool valid = callee_scalar_type(p, binding->parameter_types[arg], actual);
        xdc_type_id record = aggregate_argument_type(p, id, (unsigned)(1 + hidden + arg));
        if (record != XDC_TYPE_NONE) valid = actual.kind == XDC_IR_INTEGER && actual.bits == 64 && xdc_x64_sysv_integer8_result(p->options->types, record);
        if (!valid) return fail(p, "callee source binding parameter type differs", id);
    }
    return true;
}
static bool aggregate_carrier(source_printer *p, xdc_ir_id source, xdc_type_id *result)
{
    const xdc_source_value_binding *named = named_value(p, source, NULL);
    if (named && !scalar_named_type(p->options->types, named->type, p->graph->nodes[source].type.bits)) {
        *result = named->type;
        return true;
    }
    if (named) return false;
    if (source >= p->graph->node_count || (p->graph->nodes[source].op != XDC_IR_CALL && p->graph->nodes[source].op != XDC_IR_PARAMETER) ||
        p->graph->nodes[source].type.bits != 64)
        return false;
    const xdc_source_type_binding *binding = type_binding(p, source);
    if (!binding || binding->indirect) return false;
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    if (!n || (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION) || !n->sized || n->size != 8) return false;
    *result = binding->type;
    return true;
}
typedef struct member_path {
    const char *names[32];
    uint64_t indices[32];
    bool array[32];
    xdc_ast_id dynamic[32]; /* Nonzero AST id+1 for a recovered variable index. */
    unsigned count;
    xdc_ir_type scalar;
    xdc_ir_type want; /* Access interpretation selecting a union member. */
    bool want_set;
    bool pointer_index;        /* First step indexes the base pointer itself: base[i].member. */
    bool union_member[32];     /* Step selects a union member (Ghidra parenthesizes its base). */
    bool facet_set, facet_hit; /* A union facet forces facet_field of facet_type. */
    xdc_type_id facet_type;
    unsigned facet_field;
    unsigned narrowed; /* Access bits, where a wider member was selected. */
} member_path;
/* DISPLAY: the access designates an element of an array *object* -- its last
 * step subscripts an array type, and that subscript is not the one that
 * indexes a base pointer (ptr[i] designates the pointee, not an element of an
 * array object). Ghidra spells a one-byte constant in such a place as a
 * number rather than as a character: `acStack_15[0xc] = 0;`, where the same
 * constant in a char scalar, a char member or through a char pointer is
 * `'\0'` (condconst2 `cVar1 = '\0';`, condexesub `pfVar1->x = '\0';`,
 * condconst2 `cptr[8] != 'a'`, pointercmp `*pchar = 'a';`). */
static bool array_element_access(const member_path *path)
{
    return path->count && path->array[path->count - 1] && !(path->pointer_index && path->count == 1);
}
/* DISPLAY spelling of a one-byte integer constant: numbers rather than a
 * character literal. Ghidra uses numbers for a declared one-byte integer that
 * is not `char` (sbyte `cVar1 == 10`, `cVar1 == -9` over an `int1` member) and
 * for an element of an array object (see array_element_access); a `char`
 * reached any other way keeps the character literal, whether that `char` was
 * declared (condconst2, condexesub) or inferred (pointercmp infers `char *`
 * for a slot the fixture declares `xunknown8`; bitfields2 prints `'\0'` and
 * `(char)` for a value nothing declares as a character at all). */
static bool numeric_byte_member(const xdc_type_node *n, const member_path *path)
{
    if (n->kind != XDC_TYPE_INTEGER || n->size != 1) return false;
    return !(n->name && !strcmp(n->name, "char")) || array_element_access(path);
}
static bool find_member_kind(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bits, member_path *path, bool floating);
static bool find_member(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bits, member_path *path)
{
    return find_member_kind(types, id, offset, bits, path, path->want_set && path->want.kind == XDC_IR_FLOAT);
}
/* Member path of a local object, including a synthesized element array. */
static bool local_member(source_printer *p, const xdc_source_local_object *object, uint64_t delta, unsigned bits, member_path *path)
{
    if (!object->count) return find_member(p->options->types, object->type, delta, bits, path);
    const xdc_type_node *element = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
    if (!element || !element->sized || !element->size || delta / element->size >= object->count || path->count >= 32) return false;
    unsigned step = path->count++;
    path->array[step] = true;
    path->indices[step] = delta / element->size;
    path->dynamic[step] = 0;
    return find_member(p->options->types, object->type, delta % element->size, bits, path);
}
/* With floating, an exact-width IEEE binary32/64 scalar object also matches.
 * Its integer-carried accesses are rendered through explicit raw-bit views. */
static bool find_member_kind(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bits, member_path *path, bool floating)
{
    id = xdc_type_unalias(types, id);
    const xdc_type_node *n = xdc_type_get(types, id);
    if (!n || !n->sized || offset >= n->size || path->count >= 32) return false;
    if (n->kind == XDC_TYPE_ENUM) return find_member_kind(types, n->element, offset, bits, path, floating);
    /* x87 extended: an 80-bit access to a padded float10 object. */
    if (n->kind == XDC_TYPE_FLOAT && bits == 80 && n->value_bits == 80 && n->float_format == XDC_FLOAT_X87_80) {
        if (offset) return false;
        path->scalar = (xdc_ir_type){80, XDC_IR_FLOAT, false, 0, false};
        return true;
    }
    if (floating && n->kind == XDC_TYPE_FLOAT) {
        if (offset || n->size * 8 != bits || n->value_bits != bits || (n->float_format != XDC_FLOAT_BINARY32 && n->float_format != XDC_FLOAT_BINARY64)) return false;
        path->scalar = (xdc_ir_type){bits, XDC_IR_FLOAT, false, 0, false};
        return true;
    }
    /* A byte access can observe noncanonical bool encodings. Until a memory
     * canonicality proof is available, keep that byte access explicit. */
    if (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_POINTER) {
        if (offset || n->size * 8 != bits) return false;
        path->scalar = integer_type(bits, n->is_signed);
        path->scalar.numeric = numeric_byte_member(n, path);
        if (n->kind == XDC_TYPE_POINTER) {
            path->scalar.kind = XDC_IR_POINTER;
            const xdc_type_node *pointee = xdc_type_get(types, xdc_type_unalias(types, n->element));
            if (pointee && pointee->kind == XDC_TYPE_INTEGER) {
                path->scalar.pointee_bits = pointee->value_bits;
                path->scalar.pointee_signed = pointee->is_signed;
            }
        }
        return true;
    }
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (!element || !element->sized || !element->size) return false;
        unsigned step = path->count++;
        path->array[step] = true;
        path->indices[step] = offset / element->size;
        return find_member_kind(types, n->element, offset % element->size, bits, path, floating);
    }
    if (n->kind == XDC_TYPE_UNION) {
        /* Select the member matching the access interpretation: exact scalar
         * kind first (IEEE, pointer, integer), then integer signedness; a
         * nested record member is tried only when no scalar matches. */
        if (!path->want_set) return false;
        int best = -1;
        unsigned best_score = 0;
        if (path->facet_set && xdc_type_unalias(types, id) == path->facet_type && path->facet_field < n->field_count) {
            const xdc_type_field *f = n->fields + path->facet_field;
            const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
            if (!field || !field->sized || !f->name || offset < f->offset || offset - f->offset >= field->size) return false;
            unsigned step = path->count++;
            path->array[step] = false;
            path->names[step] = f->name;
            path->union_member[step] = true;
            if (!find_member_kind(types, f->type, offset - f->offset, bits, path, true)) return false;
            path->facet_hit = true;
            return true;
        }
        for (size_t i = 0; i < n->field_count; i++) {
            const xdc_type_field *f = n->fields + i;
            const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
            if (!field || !field->sized || !f->name || offset < f->offset || offset - f->offset >= field->size) continue;
            member_path trial = *path;
            unsigned step = trial.count++;
            trial.array[step] = false;
            trial.names[step] = f->name;
            if (!find_member_kind(types, f->type, offset - f->offset, bits, &trial, true)) continue;
            unsigned score = 1;
            if (trial.scalar.kind == path->want.kind) score += 4;
            if (trial.scalar.kind == XDC_IR_INTEGER && path->want.kind == XDC_IR_INTEGER && trial.scalar.is_signed == path->want.is_signed) score += 2;
            if (trial.count == path->count + 1) score += 1;
            if (score > best_score) {
                best_score = score;
                best = (int)i;
            }
        }
        if (best < 0) return false;
        const xdc_type_field *f = n->fields + best;
        unsigned step = path->count++;
        path->array[step] = false;
        path->names[step] = f->name;
        path->union_member[step] = true;
        return find_member_kind(types, f->type, offset - f->offset, bits, path, true);
    }
    if (n->kind != XDC_TYPE_STRUCT) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
        if (field && field->sized && offset >= f->offset && offset - f->offset < field->size) {
            unsigned step = path->count++;
            path->array[step] = false;
            path->names[step] = f->name;
            return f->name && find_member_kind(types, f->type, offset - f->offset, bits, path, floating);
        }
    }
    return false;
}
static size_t global_member(source_printer *p, xdc_ast_id address, unsigned bits, member_path *path)
{
    if (address >= p->ast.count || p->ast.expressions[address].op != XDC_IR_CONSTANT) return SIZE_MAX;
    uint64_t absolute = p->ast.expressions[address].immediate;
    for (size_t i = 0; i < p->options->global_count; i++) {
        const xdc_source_global_binding *global = p->options->globals + i;
        /* A union this function also reads more widely is that wider member
         * here too: Ghidra resolves the symbol's member once per function,
         * and a narrower read of it is a cast. A store still selects the
         * member it writes, which is what it assigns. */
        if (display(p) && i < 64 && !p->lvalue_store && p->union_bits[i] > bits && absolute == global->address) {
            member_path wide = *path;
            wide.count = path->count;
            /* The wider access is the one that selects the member; its view
             * keeps the signedness this read asked for. */
            wide.want_set = true;
            wide.want = integer_type(p->union_bits[i], path->want_set ? path->want.is_signed : true);
            if (find_member_kind(p->options->types, global->type, 0, p->union_bits[i], &wide, false)) {
                *path = wide;
                path->narrowed = bits;
                return i;
            }
        }
        if (absolute >= global->address && find_member_kind(p->options->types, global->type, absolute - global->address, bits, path, true)) return i;
        member_path keep = *path;
        memset(path, 0, sizeof(*path));
        path->want = keep.want;
        path->want_set = keep.want_set;
        path->facet_set = keep.facet_set;
        path->facet_type = keep.facet_type;
        path->facet_field = keep.facet_field;
    }
    return SIZE_MAX;
}
/* A constant access wholly inside one declared object, without a scalar
 * member of exactly that width (for example a whole-record copy). */
static size_t global_object(source_printer *p, xdc_ast_id address, unsigned bits, uint64_t *offset)
{
    if (address >= p->ast.count || p->ast.expressions[address].op != XDC_IR_CONSTANT || !bits || bits % 8) return SIZE_MAX;
    uint64_t absolute = p->ast.expressions[address].immediate;
    for (size_t i = 0; i < p->options->global_count; i++) {
        const xdc_source_global_binding *global = p->options->globals + i;
        const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, global->type));
        if (!n || !n->sized || absolute < global->address) continue;
        uint64_t delta = absolute - global->address;
        if (delta < n->size && bits / 8 <= n->size - delta) {
            *offset = delta;
            return i;
        }
    }
    return SIZE_MAX;
}
static bool expression(source_printer *, xdc_ast_id, unsigned, xdc_ir_type, unsigned);
/* Ghidra writes a union member selected inside an enclosing access as
 * (base->field).member: wrap the text from start before each such step. */
static bool print_member_path_at(source_printer *p, const member_path *path, bool pointer, size_t start)
{
    for (unsigned i = 0; i < path->count; i++) {
        if (display(p) && start <= p->text.size && i && path->union_member[i] && !path->array[i] && !path->array[i - 1]) {
            if (!xdc_append(&p->text, ")") || !xdc_append(&p->text, "x")) return false;
            /* Shift the accumulated text right by one and open the parenthesis. */
            size_t end = p->text.size - 1; /* Index of the placeholder. */
            memmove(p->text.data + start + 1, p->text.data + start, end - start);
            p->text.data[start] = '(';
        }
        if (path->array[i] && path->dynamic[i]) {
            xdc_ast_id index = path->dynamic[i] - 1;
            xdc_ir_type view = p->ast.expressions[index].type;
            /* An index widened by sign extension is the int index itself. */
            if (display(p) && p->ast.expressions[index].op == XDC_IR_SEXT && p->ast.expressions[index].input_count == 1) {
                index = p->ast.expressions[index].inputs[0];
                view = p->ast.expressions[index].type;
                view.is_signed = true;
            }
            if (!xdc_append(&p->text, "[") || !expression(p, index, 0, view, 0) || !xdc_append(&p->text, "]")) return false;
        } else if (path->array[i]) {
            /* Ghidra radix: small indices decimal, larger ones hexadecimal. */
            uint64_t index = path->indices[i];
            if (!(index <= 10 ? xdc_printf(&p->text, "[%" PRIu64 "]", index) : xdc_printf(&p->text, "[0x%" PRIx64 "]", index))) return false;
        } else if (!xdc_append(&p->text, !i && pointer ? "->" : ".") || !source_identity(p, path->names[i])) return false;
    }
    return true;
}
static bool print_member_path(source_printer *p, const member_path *path, bool pointer)
{
    return print_member_path_at(p, path, pointer, SIZE_MAX);
}
/* Member path from a record to an object of exactly the wanted type at a
 * byte offset (outermost match first: &glob1.d before &glob1.d.sub1). */
static bool typed_member_at(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, xdc_type_id want, member_path *path, unsigned depth)
{
    id = xdc_type_unalias(types, id);
    want = xdc_type_unalias(types, want);
    const xdc_type_node *n = xdc_type_get(types, id), *w = xdc_type_get(types, want);
    if (!n || !w || depth > 16 || path->count >= 32 || !n->sized) return false;
    if (!offset && id == want) return true;
    if (!offset && n->kind == w->kind && (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_POINTER) && n->size == w->size && n->is_signed == w->is_signed) return true;
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (!element || !element->sized || !element->size || offset >= n->size) return false;
        unsigned step = path->count++;
        path->array[step] = true;
        path->indices[step] = offset / element->size;
        path->dynamic[step] = 0;
        if (typed_member_at(types, n->element, offset % element->size, want, path, depth + 1)) return true;
        path->count = step;
        return false;
    }
    if (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
        if (!f->name || f->bit_width || !field || !field->sized || offset < f->offset || offset - f->offset >= field->size) continue;
        unsigned step = path->count++;
        path->array[step] = false;
        path->names[step] = f->name;
        path->dynamic[step] = 0;
        path->union_member[step] = false;
        if (typed_member_at(types, f->type, offset - f->offset, want, path, depth + 1)) return true;
        path->count = step;
    }
    return false;
}
/* A constant pointer argument into a mapped global object: &glob.member. */
static int global_address_argument(source_printer *p, xdc_ast_id value, xdc_type_id parameter)
{
    if (!display(p) || !p->options->types || parameter == XDC_TYPE_NONE || value >= p->ast.count || p->ast.expressions[value].op != XDC_IR_CONSTANT) return 0;
    const xdc_type_node *pointer = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, parameter));
    if (!pointer || pointer->kind != XDC_TYPE_POINTER) return 0;
    const xdc_type_node *pointee = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, pointer->element));
    if (!pointee || !pointee->sized || pointee->kind == XDC_TYPE_VOID) return 0;
    uint64_t address = p->ast.expressions[value].immediate;
    for (size_t i = 0; i < p->options->global_count; i++) {
        const xdc_source_global_binding *global = p->options->globals + i;
        const xdc_type_node *object = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, global->type));
        if (!object || !object->sized || address < global->address || address - global->address >= object->size) continue;
        /* Character data keeps its string-literal presentation. */
        if (pointee->name && !strcmp(pointee->name, "char")) return 0;
        member_path path = {0};
        if (!typed_member_at(p->options->types, global->type, address - global->address, pointer->element, &path, 0)) return 0;
        if (i < 64) p->used_globals |= UINT64_C(1) << i;
        /* The first element of an array decays: ldarr, not &ldarr[0] (Ghidra). */
        if (path.count && path.array[path.count - 1] && !path.dynamic[path.count - 1] && !path.indices[path.count - 1]) {
            path.count--;
            return source_identity(p, global->name) && print_member_path(p, &path, false) ? 1 : -1;
        }
        return xdc_append(&p->text, "&") && source_identity(p, global->name) && print_member_path(p, &path, false) ? 1 : -1;
    }
    return 0;
}
typedef struct aggregate_bits {
    xdc_ir_id source;
    unsigned width;
    unsigned char bits[64];
} aggregate_bits;
/* Follow exact bit positions through register projections. Indices 0..63
 * identify bits of one immutable call result; 64 is a known zero. This proof
 * never substitutes a member name for arithmetic that changes those bits. */
static bool aggregate_projection(source_printer *p, xdc_ast_id id, aggregate_bits *out, size_t *work, unsigned depth)
{
    if (!*work || depth > 128 || id >= p->ast.count) return false;
    --*work;
    const xdc_ast_expression e = p->ast.expressions[id];
    if (e.type.kind != XDC_IR_INTEGER || !e.type.bits || e.type.bits > 64) return false;
    if (e.op == XDC_AST_LEAF) {
        xdc_type_id record;
        if (!aggregate_carrier(p, e.source, &record)) return false;
        out->source = e.source;
        out->width = e.type.bits;
        for (unsigned i = 0; i < out->width; i++) out->bits[i] = (unsigned char)i;
        return true;
    }
    bool shift = e.op == XDC_IR_SHL || e.op == XDC_IR_LSHR || e.op == XDC_IR_ASHR;
    if (e.op != XDC_IR_COPY && e.op != XDC_IR_TRUNC && e.op != XDC_IR_EXTRACT && e.op != XDC_IR_ZEXT && e.op != XDC_IR_SEXT && !shift) return false;
    if (e.input_count != (shift ? 2u : 1u)) return false;
    aggregate_bits inner;
    if (!aggregate_projection(p, e.inputs[0], &inner, work, depth + 1)) return false;
    uint64_t amount = e.op == XDC_IR_EXTRACT ? e.immediate : 0;
    if (shift) {
        const xdc_ast_expression *n = p->ast.expressions + e.inputs[1];
        if (n->op != XDC_IR_CONSTANT || n->immediate >= inner.width || e.type.bits != inner.width) return false;
        amount = n->immediate;
    }
    if ((e.op == XDC_IR_TRUNC && e.type.bits > inner.width) || (e.op == XDC_IR_EXTRACT && (amount > inner.width || e.type.bits > inner.width - amount)) ||
        ((e.op == XDC_IR_SEXT || e.op == XDC_IR_ZEXT) && e.type.bits < inner.width) || (e.op == XDC_IR_COPY && e.type.bits != inner.width))
        return false;
    out->source = inner.source;
    out->width = e.type.bits;
    for (unsigned i = 0; i < out->width; i++) {
        if (e.op == XDC_IR_SHL) out->bits[i] = i < amount ? 64 : inner.bits[i - (unsigned)amount];
        else if (e.op == XDC_IR_LSHR || e.op == XDC_IR_ASHR)
            out->bits[i] = i + amount < inner.width ? inner.bits[i + (unsigned)amount] : e.op == XDC_IR_ASHR ? inner.bits[inner.width - 1] : 64;
        else if (e.op == XDC_IR_EXTRACT) out->bits[i] = inner.bits[i + (unsigned)amount];
        else out->bits[i] = i < inner.width ? inner.bits[i] : e.op == XDC_IR_SEXT ? inner.bits[inner.width - 1] : 64;
    }
    return true;
}
/* A union parameter has no distinguished active field. Select a unique
 * exact-width member matching the observed scalar interpretation; ambiguous
 * same-kind alternatives remain unsupported instead of guessing an identity. */
static bool parameter_member(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bits, xdc_ir_type_class kind, member_path *path, unsigned depth)
{
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, id));
    if (!n || !n->sized || offset >= n->size || path->count >= 32 || depth > 64) return false;
    if (n->kind == XDC_TYPE_ENUM) return parameter_member(types, n->element, offset, bits, kind, path, depth + 1);
    if (n->kind == XDC_TYPE_POINTER) {
        /* Register-carried pointer member: an integer projection of its bits
         * (or an explicit pointer interpretation of them). */
        if (offset || n->size * 8 != bits || (kind != XDC_IR_INTEGER && kind != XDC_IR_POINTER)) return false;
        path->scalar = (xdc_ir_type){bits, XDC_IR_POINTER, false, 0, false};
        const xdc_type_node *pointee = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (pointee && pointee->kind == XDC_TYPE_INTEGER) {
            path->scalar.pointee_bits = pointee->value_bits;
            path->scalar.pointee_signed = pointee->is_signed;
        }
        return true;
    }
    if (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_FLOAT) {
        bool floating = n->kind == XDC_TYPE_FLOAT;
        if (offset || n->size * 8 != bits || n->value_bits != bits || kind != (floating ? XDC_IR_FLOAT : XDC_IR_INTEGER)) return false;
        if (floating && n->float_format != XDC_FLOAT_BINARY32 && n->float_format != XDC_FLOAT_BINARY64) return false;
        path->scalar = (xdc_ir_type){bits, kind, n->is_signed, 0, false};
        path->scalar.numeric = numeric_byte_member(n, path);
        return true;
    }
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (!element || !element->sized || !element->size) return false;
        unsigned step = path->count++;
        path->array[step] = true;
        path->indices[step] = offset / element->size;
        return parameter_member(types, n->element, offset % element->size, bits, kind, path, depth + 1);
    }
    if (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION) return false;
    member_path selected = {0}, exact = {0};
    unsigned matches = 0, exact_matches = 0;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *field = n->fields + i;
        const xdc_type_node *t = xdc_type_get(types, xdc_type_unalias(types, field->type));
        if (!field->name || !t || !t->sized || offset < field->offset || offset - field->offset >= t->size) continue;
        member_path candidate = *path;
        unsigned step = candidate.count++;
        candidate.array[step] = false;
        candidate.names[step] = field->name;
        if (n->kind == XDC_TYPE_UNION) candidate.union_member[step] = true;
        if (parameter_member(types, field->type, offset - field->offset, bits, kind, &candidate, depth + 1)) {
            matches++;
            selected = candidate;
            if (candidate.scalar.kind == kind) {
                exact_matches++;
                exact = candidate;
            }
        }
    }
    if (matches == 1) {
        *path = selected;
        return true;
    }
    /* A union read as an integer prefers its integer member over a pointer. */
    if (n->kind == XDC_TYPE_UNION && exact_matches == 1) {
        *path = exact;
        return true;
    }
    return false;
}
static bool parameter_projection(source_printer *p, xdc_ast_id id, aggregate_bits *projection, member_path *path)
{
    if (id >= p->ast.count) return false;
    const xdc_ast_expression e = p->ast.expressions[id];
    xdc_ast_id integer = id;
    if (e.type.kind == XDC_IR_FLOAT) {
        if (e.op != XDC_IR_BITCAST || e.input_count != 1 || p->ast.expressions[e.inputs[0]].type.bits != e.type.bits) return false;
        integer = e.inputs[0];
    }
    size_t work = 1000;
    if (!aggregate_projection(p, integer, projection, &work, 0) || projection->source >= p->graph->node_count ||
        p->graph->nodes[projection->source].op != XDC_IR_PARAMETER || projection->bits[0] >= 64 || projection->bits[0] % 8)
        return false;
    for (unsigned i = 0; i < projection->width; i++)
        if (projection->bits[i] != projection->bits[0] + i) return false;
    xdc_type_id record;
    if (!aggregate_carrier(p, projection->source, &record)) return false;
    return parameter_member(p->options->types, record, projection->bits[0] / 8, projection->width, e.type.kind, path, 0) && path->count;
}
static int parameter_member_expression(source_printer *p, xdc_ast_id id)
{
    aggregate_bits projection;
    member_path path = {0};
    if (!parameter_projection(p, id, &projection, &path)) return 0;
    return p->names[projection.source] && xdc_append(&p->text, p->names[projection.source]) && print_member_path(p, &path, false) ? 1 : -1;
}
static int aggregate_member_expression(source_printer *p, xdc_ast_id id, unsigned parent)
{
    aggregate_bits projection;
    size_t work = 1000;
    if (!aggregate_projection(p, id, &projection, &work, 0) || projection.bits[0] >= 64 || projection.bits[0] % 8) return 0;
    xdc_type_id record;
    if (!aggregate_carrier(p, projection.source, &record)) return 0;
    for (unsigned bits = 8; bits <= projection.width; bits *= 2) {
        member_path path = {0};
        if (!find_member(p->options->types, record, projection.bits[0] / 8, bits, &path) || !path.count || path.scalar.kind != XDC_IR_INTEGER) continue;
        bool exact = true, zero = true, sign = path.scalar.is_signed;
        for (unsigned i = 0; i < bits; i++)
            if (projection.bits[i] != projection.bits[0] + i) exact = false;
        if (!exact) continue;
        for (unsigned i = bits; i < projection.width; i++) {
            if (projection.bits[i] != 64) zero = false;
            if (projection.bits[i] != projection.bits[0] + bits - 1) sign = false;
        }
        if (!zero && !sign) continue;
        bool extended = projection.width > bits;
        bool signed_view = extended && sign;
        bool cast = extended || path.scalar.is_signed;
        bool parentheses = cast && parent > 12;
        if (parentheses && !xdc_append(&p->text, "(")) return -1;
        if (cast && (!xdc_append(&p->text, "(") || !type(p, integer_type(projection.width, signed_view)) || !xdc_append(&p->text, ")"))) return -1;
        if (extended && !signed_view && path.scalar.is_signed && (!xdc_append(&p->text, "(") || !type(p, integer_type(bits, false)) || !xdc_append(&p->text, ")")))
            return -1;
        if (!p->names[projection.source] || !xdc_append(&p->text, p->names[projection.source]) || !print_member_path(p, &path, false) ||
            (parentheses && !xdc_append(&p->text, ")")))
            return -1;
        return 1;
    }
    return 0;
}
static bool decimal_coefficient(uint64_t value);
/* 0.1 is not the number 0.1f is, wherever it stands. */
static bool single_suffix(source_printer *p, unsigned bits)
{
    if (bits != 32 || !p->options->exact_negation || !p->text.size || !isdigit((unsigned char)p->text.data[p->text.size - 1])) return true;
    return xdc_append(&p->text, "f");
}
/* DISPLAY spelling of raw IEEE bits: infinities and the default quiet NaN use
 * the C macro names; every other value keeps its exact round-trip spelling. */
static bool float_bits_literal(source_printer *p, uint64_t raw, unsigned bits)
{
    raw &= xdc_pc_width_mask(bits);
    uint64_t abs = raw & xdc_pc_width_mask(bits - 1), sign = raw >> (bits - 1);
    uint64_t infinity = bits == 32 ? UINT64_C(0x7f800000) : UINT64_C(0x7ff0000000000000);
    uint64_t canonical = bits == 32 ? UINT64_C(0x7fc00000) : UINT64_C(0x7ff8000000000000);
    if (abs == infinity || abs == canonical) return xdc_printf(&p->text, "%s%s", sign ? "-" : "", abs == infinity ? "INFINITY" : "NAN");
    char text[96];
    return (xdc_float_literal(raw, bits, text, sizeof(text)) && xdc_append(&p->text, text) && single_suffix(p, bits)) ||
           fail(p, "floating-point literal representation is unavailable", XDC_IR_NONE);
}
static bool literal(source_printer *p, uint64_t value, xdc_ir_type t)
{
    value &= xdc_pc_width_mask(t.bits);
    if (t.kind == XDC_IR_FLOAT && display(p)) {
        char text[96];
        return (xdc_float_literal(value, t.bits, text, sizeof(text)) && xdc_append(&p->text, text) && single_suffix(p, t.bits)) ||
               fail(p, "floating-point literal representation is unavailable", XDC_IR_NONE);
    }
    if (t.bits == 1) return xdc_append(&p->text, value ? "true" : "false");
    if (display(p) && t.bits == 8 && t.is_signed && !t.numeric) {
        if (!value) return xdc_append(&p->text, "'\\0'");
        if (value == '\n') return xdc_append(&p->text, "'\\n'");
        if (value == '\r') return xdc_append(&p->text, "'\\r'");
        if (value == '\t') return xdc_append(&p->text, "'\\t'");
        if (value == '\'' || value == '\\') return xdc_printf(&p->text, "'\\%c'", (char)value);
        if (value >= 32 && value < 127) return xdc_printf(&p->text, "'%c'", (char)value);
        if (value < 32 || value == 127) return xdc_printf(&p->text, "'\\x%02x'", (unsigned)value);
    }
    if (display(p) && t.is_signed && (value & (UINT64_C(1) << (t.bits - 1)))) {
        uint64_t magnitude = (~value + 1) & xdc_pc_width_mask(t.bits);
        /* C has no negative literals: 2147483648 is unsigned to C90 and MSVC,
         * and a comparison with its negation is an unsigned one. */
        if (t.bits >= 32 && magnitude == UINT64_C(1) << (t.bits - 1)) return xdc_printf(&p->text, "(-%" PRIu64 " - 1)", magnitude - 1);
        return xdc_printf(&p->text, "-%" PRIu64, magnitude);
    }
    if (display(p)) return value <= 10 || decimal_coefficient(value) ? xdc_printf(&p->text, "%" PRIu64, value) : xdc_printf(&p->text, "0x%" PRIx64, value);
    return xdc_printf(&p->text, "UINT64_C(0x%" PRIx64 ")", value);
}
static bool expression(source_printer *, xdc_ast_id, unsigned, xdc_ir_type, unsigned);

/* A character constant has no suffix; as an int it already compares alike. */
static bool unsigned_suffix(source_printer *p, unsigned bits)
{
    /* The lowest number of a type is written as a sum, which takes no suffix. */
    static const char *const lowest[2] = {"(-2147483647 - 1)", "(-9223372036854775807 - 1)"};
    for (unsigned i = 0; i < 2; ++i) {
        const size_t size = strlen(lowest[i]);
        if (p->text.size < size || memcmp(p->text.data + p->text.size - size, lowest[i], size)) continue;
        p->text.size -= size;
        p->text.data[p->text.size] = 0;
        return xdc_append(&p->text, i ? "0x8000000000000000U" : "0x80000000U");
    }
    if (bits == 64 && p->options->exact_negation) {
        /* -8U is negated in 32 bits, and its upper half is then zero. */
        size_t at = p->text.size;
        while (at && isalnum((unsigned char)p->text.data[at - 1])) --at;
        if (at && at < p->text.size && (p->text.data[at - 1] == '-' || p->text.data[at - 1] == '~')) return xdc_append(&p->text, "ULL");
    }
    return (p->text.size && p->text.data[p->text.size - 1] == '\'') || xdc_append(&p->text, "U");
}
static bool decimal_coefficient(uint64_t value)
{

    if (value <= 10) return true;
    unsigned decimal = 0, hexadecimal = 0;
    uint64_t rest = value, last = rest % 10;
    if (last == 0 || last == 9)
        while (rest && rest % 10 == last) {
            decimal++;
            rest /= 10;
        }
    if (!decimal || (decimal == 1 && (last == 9 || rest > 1)) || (decimal == 2 && rest > 10) || (decimal >= 3 && decimal <= 4 && rest > 100) ||
        (decimal >= 5 && rest > 1000))
        return false;
    rest = value;
    last = rest & 15;
    if (last == 0 || last == 15)
        while (rest && (rest & 15) == last) {
            hexadecimal++;
            rest >>= 4;
        }
    return decimal > hexadecimal;
}
static bool arithmetic_operand(source_printer *p, xdc_ast_id id, unsigned parent, xdc_ir_type context, unsigned depth)
{
    const xdc_ast_expression *e = p->ast.expressions + id;
    /* Prefer decimal for compact round coefficients (longer trailing runs
     * of zero/nine than hex zero/f), retaining hex for binary-friendly values.
     * Restrict this to C int literals in either radix; masks keep hex and
     * large unsigned constants retain their original literal type. */
    if (display(p) && e->op == XDC_IR_CONSTANT && e->type.kind == XDC_IR_INTEGER && e->type.bits > 1 && !context.is_signed && e->immediate <= INT32_MAX &&
        decimal_coefficient(e->immediate))
        return xdc_printf(&p->text, "%" PRIu64, e->immediate);
    return expression(p, id, parent, context, depth);
}
static bool fp_expression(source_printer *, xdc_ir_id, unsigned, unsigned);
static unsigned precedence(const xdc_ast_expression *e)
{
    switch (e->op) {
        case XDC_IR_SELECT: return 1;
        case XDC_IR_OR: return e->type.bits == 1 ? 2 : 4;
        case XDC_IR_XOR: return 5;
        case XDC_IR_AND: return e->type.bits == 1 ? 3 : 6;
        case XDC_IR_EXTRACT: return 6;
        case XDC_IR_INSERT: return 4;
        case XDC_IR_EQ:
        case XDC_IR_NE: return 7;
        case XDC_IR_ULT:
        case XDC_IR_ULE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
        case XDC_IR_SUB_BORROW:
        case XDC_AST_FP_ORDERED_LT: return 8;
        case XDC_AST_FP_UNORDERED: return 13;
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR: return 9;
        case XDC_IR_ADD:
        case XDC_IR_SUB: return 10;
        case XDC_IR_MUL:
        case XDC_IR_SDIV:
        case XDC_AST_UDIV:
        case XDC_AST_UREM: return 11;
        case XDC_AST_NOT:
        case XDC_AST_F_NEG:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT: return 12;
        default: return 13;
    }
}
/* Recover only a proven parameter-relative byte offset. Arbitrary integer
 * addresses retain an explicit cast/helper instead of acquiring a pointer type. */
static bool pointer_variable(const source_printer *, xdc_ast_id, xdc_ir_type *);
static const xdc_type_node *relative_pointer_of(source_printer *, xdc_ast_id);
static bool pointer_offset(source_printer *p, xdc_ast_id id, xdc_ast_id *base, int64_t *offset, unsigned depth)
{
    if (id >= p->ast.count || depth > 128) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if ((e->op == XDC_AST_LEAF || e->op == XDC_IR_LOAD) && e->type.kind == XDC_IR_POINTER) {
        *base = id;
        *offset = 0;
        return true;
    }
    {
        xdc_ir_type view;
        if (pointer_variable(p, id, &view)) {
            *base = id;
            *offset = 0;
            return true;
        }
    }
    if (display(p) && e->op == XDC_IR_LOAD && relative_pointer_of(p, id)) {
        *base = id;
        *offset = 0;
        return true;
    }
    if ((e->op == XDC_IR_ADD || e->op == XDC_IR_SUB) && p->ast.expressions[e->inputs[1]].op == XDC_IR_CONSTANT) {
        const xdc_ast_expression *c = p->ast.expressions + e->inputs[1];
        uint64_t raw = c->immediate, sign = UINT64_C(1) << (c->type.bits - 1);
        int64_t delta;
        if (c->type.bits == 64) delta = (raw & sign) ? -1 - (int64_t)(~raw) : (int64_t)raw;
        else delta = (int64_t)(raw & (sign - 1)) - (raw & sign ? (int64_t)sign : 0);
        if (e->op == XDC_IR_SUB) {
            if (delta == INT64_MIN) return false;
            delta = -delta;
        }
        if (!pointer_offset(p, e->inputs[0], base, offset, depth + 1)) return false;
        if ((delta > 0 && *offset > INT64_MAX - delta) || (delta < 0 && *offset < INT64_MIN - delta)) return false;
        *offset += delta;
        return true;
    }
    return false;
}
/* Of a number that is the low 16 bits of an address (xdc_ir_graph.window16), the address. */
static xdc_ast_id window_address(const source_printer *p, xdc_ast_id id)
{
    if (!p->graph->window16 || id >= p->ast.count) return id;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if ((e->op == XDC_IR_ZEXT || e->op == XDC_IR_TRUNC) && e->input_count == 1 && p->ast.expressions[e->inputs[0]].type.bits == 16) return window_address(p, e->inputs[0]);
    return e->op == XDC_IR_TRUNC && e->type.bits == 16 && e->input_count == 1 && p->ast.expressions[e->inputs[0]].type.bits == 32 ? e->inputs[0] : id;
}
static size_t local_address(source_printer *p, xdc_ast_id id, uint64_t *delta)
{
    xdc_ast_id base;
    int64_t offset;
    if (!p->options->local_count || !pointer_offset(p, id, &base, &offset, 0)) return SIZE_MAX;
    xdc_ir_id source = p->ast.expressions[base].source;
    if (source >= p->graph->node_count) return SIZE_MAX;
    uint64_t mask = xdc_pc_width_mask(p->graph->nodes[source].type.bits);
    for (size_t i = 0; i < p->options->local_count; i++) {
        const xdc_source_local_object *object = p->options->local_objects + i;
        uint64_t d = ((uint64_t)offset - object->offset) & mask;
        if (xdc_ir_resolve(p->graph, source) == xdc_ir_resolve(p->graph, object->base) && d < object->size) {
            *delta = d;
            return i;
        }
    }
    return SIZE_MAX;
}
/* The same for an address that is handed out, which may also be the end of an array. */
static size_t given_address(source_printer *p, xdc_ast_id id, uint64_t *delta)
{
    xdc_ast_id base;
    int64_t offset;
    const size_t local = local_address(p, id, delta);
    if (local != SIZE_MAX || !p->options->local_count || !pointer_offset(p, id, &base, &offset, 0)) return local;
    const xdc_ir_id source = p->ast.expressions[base].source;
    if (source >= p->graph->node_count) return SIZE_MAX;
    for (size_t i = 0; i < p->options->local_count; i++) {
        const xdc_source_local_object *object = p->options->local_objects + i;
        if (!object->ended || xdc_ir_resolve(p->graph, source) != xdc_ir_resolve(p->graph, object->base) || (((uint64_t)offset - object->offset) & xdc_pc_width_mask(p->graph->nodes[source].type.bits)) != object->size) continue;
        *delta = object->size;
        return i;
    }
    return SIZE_MAX;
}
static bool local_stack_base(const source_printer *p, xdc_ir_id id)
{
    for (size_t i = 0; i < p->options->local_count; i++)
        if (xdc_ir_resolve(p->graph, id) == xdc_ir_resolve(p->graph, p->options->local_objects[i].base)) return true;
    return false;
}
/* A stack address that others are given must be one of a variable, or of the
 * end of one: C puts nothing where the machine code had something else. */
static bool outside_variables(source_printer *p, xdc_ast_id id)
{
    xdc_ast_id base;
    int64_t offset;
    uint64_t delta;
    if (!display(p) || !p->options->exact_negation || !p->options->local_count || id >= p->ast.count || !pointer_offset(p, id, &base, &offset, 0)) return false;
    const xdc_ir_id source = p->ast.expressions[base].source;
    if (source >= p->graph->node_count || !local_stack_base(p, source) || local_address(p, id, &delta) != SIZE_MAX) return false;
    for (size_t i = 0; i < p->options->local_count; i++) {
        const xdc_source_local_object *object = p->options->local_objects + i;
        if (xdc_ir_resolve(p->graph, source) == xdc_ir_resolve(p->graph, object->base) && (((uint64_t)offset - object->offset) & xdc_pc_width_mask(p->graph->nodes[source].type.bits)) == object->size)
            /* One past the end of an array; past a single variable stands another object. */
            return !object->count && object->type == XDC_TYPE_NONE && object->scalar.kind == XDC_IR_INTEGER && object->size <= 4;
    }
    return true;
}
/* Is an element of frame object `index` at `from` bytes or later read here that only a callee can have written? */
static bool callee_filled(source_printer *p, size_t index, uint64_t element, uint64_t from)
{
    uint64_t read = 0, written = 0; /* By element. */
    for (size_t i = 0; i < p->graph->node_count; i++) {
        const xdc_ir_node *n = p->graph->nodes + i;
        uint64_t delta = 0;
        if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !p->graph->blocks[n->block].reachable) continue;
        const xdc_ast_id address = xdc_ast_value(&p->ast, n->inputs[1]);
        if (address == XDC_IR_NONE || local_address(p, address, &delta) != index || delta < from) continue;
        const uint64_t bit = UINT64_C(1) << (delta / element < 63 ? delta / element : 63);
        if (n->op == XDC_IR_LOAD) read |= bit;
        else written |= bit;
    }
    return (read & ~written) != 0;
}
/* `id` hands on the address of a variable. A lone scalar handed on, and right
 * behind it an array of such elements that is handed on as well, both read and
 * filled by callees alone, the array past its first element: that may be one
 * array of which two calls get two places, and the code does not tell. */
static bool split_array(source_printer *p, xdc_ast_id id)
{
    uint64_t delta = 0;
    if (!display(p) || !p->options->exact_negation || id >= p->ast.count) return false;
    const size_t local = local_address(p, id, &delta);
    if (local >= 64 || delta) return false;
    p->given_locals |= UINT64_C(1) << local;
    for (size_t i = 0; i < p->options->local_count && i < 64; i++) {
        const xdc_source_local_object *low = p->options->local_objects + i;
        if (!(p->given_locals >> i & 1) || low->count || low->type != XDC_TYPE_NONE || low->scalar.kind != XDC_IR_INTEGER || low->size < 4) continue;
        for (size_t k = 0; k < p->options->local_count && k < 64; k++) {
            const xdc_source_local_object *high = p->options->local_objects + k;
            if (!(p->given_locals >> k & 1) || high->count < 2 || high->size != high->count * low->size || xdc_ir_resolve(p->graph, low->base) != xdc_ir_resolve(p->graph, high->base)) continue;
            if (((high->offset - low->offset) & xdc_pc_width_mask(p->graph->nodes[low->base].type.bits)) == low->size && callee_filled(p, i, low->size, 0) && callee_filled(p, k, low->size, low->size)) return true;
        }
    }
    return false;
}
/* Byte address as modular linear form: constant + sum coef*atom. Atoms are
 * exact AST identities; extensions consistent with the atom's signedness are
 * value-preserving and keep the narrower index expression. */
typedef struct address_terms {
    xdc_ast_id atom[8];
    int64_t coef[8];
    unsigned count;
    int64_t constant;
} address_terms;
static int64_t signed_immediate(const xdc_ast_expression *e)
{
    uint64_t raw = e->immediate & xdc_pc_width_mask(e->type.bits), sign = UINT64_C(1) << (e->type.bits - 1);
    return (raw & sign) ? (int64_t)(raw | ~xdc_pc_width_mask(e->type.bits)) : (int64_t)raw;
}
static bool address_collect(source_printer *p, xdc_ast_id id, int64_t scale, address_terms *t, unsigned depth)
{
    if (id >= p->ast.count || depth > 32 || !scale) return id < p->ast.count && depth <= 32;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->type.kind != XDC_IR_INTEGER && e->type.kind != XDC_IR_POINTER) return false;
    if (e->op == XDC_IR_CONSTANT) {
        t->constant += scale * signed_immediate(e);
        return true;
    }
    if (e->input_count == 2 && (e->op == XDC_IR_ADD || e->op == XDC_IR_SUB) &&
        (e->type.bits == 64 || (p->options->structure16_bytes && e->type.bits == 16)))
        return address_collect(p, e->inputs[0], scale, t, depth + 1) && address_collect(p, e->inputs[1], e->op == XDC_IR_SUB ? -scale : scale, t, depth + 1);
    if (e->input_count == 2 && (e->op == XDC_IR_MUL || e->op == XDC_IR_SHL) && e->type.bits == 64) {
        const xdc_ast_expression *k = p->ast.expressions + e->inputs[1];
        unsigned side = 1;
        if (e->op == XDC_IR_MUL && k->op != XDC_IR_CONSTANT) {
            k = p->ast.expressions + e->inputs[0];
            side = 0;
        }
        if (k->op == XDC_IR_CONSTANT) {
            int64_t factor = e->op == XDC_IR_MUL ? signed_immediate(k) : k->immediate < 62 ? (int64_t)1 << k->immediate : 0;
            if (factor && factor < (INT64_C(1) << 32) && factor > -(INT64_C(1) << 32)) return address_collect(p, e->inputs[side ^ 1], scale * factor, t, depth + 1);
        }
    }
    xdc_ast_id atom = id;
    if (e->input_count == 1 && (e->op == XDC_IR_SEXT || e->op == XDC_IR_ZEXT)) {
        const xdc_ast_expression *inner = p->ast.expressions + e->inputs[0];
        if (inner->type.kind == XDC_IR_INTEGER && inner->type.is_signed == (e->op == XDC_IR_SEXT)) atom = e->inputs[0];
    }
    for (unsigned i = 0; i < t->count; i++)
        if (t->atom[i] == atom) {
            t->coef[i] += scale;
            return true;
        }
    if (t->count == 8) return false;
    t->atom[t->count] = atom;
    t->coef[t->count++] = scale;
    return true;
}
/* Walk a declared type with variable terms: an array consumes the terms whose
 * coefficients its element size divides; a struct selects a field by the
 * remaining constant offset. Success requires every term to be consumed. */
static bool indexed_member(source_printer *p, xdc_type_id id, address_terms *t, unsigned bits, member_path *path, unsigned depth)
{
    const xdc_type_graph *types = p->options->types;
    id = xdc_type_unalias(types, id);
    const xdc_type_node *n = xdc_type_get(types, id);
    if (!n || !n->sized || path->count >= 32 || depth > 32) return false;
    if (n->kind == XDC_TYPE_ENUM) return indexed_member(p, n->element, t, bits, path, depth + 1);
    bool variable = false;
    for (unsigned i = 0; i < t->count; i++)
        if (t->coef[i]) variable = true;
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (!element || !element->sized || !element->size || element->size > (UINT64_C(1) << 31)) return false;
        int64_t size = (int64_t)element->size, q = t->constant >= 0 ? t->constant / size : -((-t->constant + size - 1) / size);
        xdc_ir_type index_type = {64, XDC_IR_INTEGER, true, 0, false};
        xdc_ast_id index = XDC_IR_NONE;
        for (unsigned i = 0; i < t->count; i++)
            if (t->coef[i] && t->coef[i] % size == 0) {
                int64_t c = t->coef[i] / size;
                xdc_ast_id atom = t->atom[i], term = atom;
                if (c != 1)
                    term = xdc_ast_binary(&p->ast, XDC_IR_MUL, p->ast.expressions[atom].type, atom, xdc_ast_literal(&p->ast, p->ast.expressions[atom].type, (uint64_t)c));
                if (term == XDC_IR_NONE) return false;
                index = index == XDC_IR_NONE ? term : xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, term);
                if (index == XDC_IR_NONE) return false;
                t->coef[i] = 0;
            }
        unsigned step = path->count++;
        path->array[step] = true;
        if (index == XDC_IR_NONE) {
            if (q < 0 || (uint64_t)q >= n->size / element->size) return false;
            path->indices[step] = (uint64_t)q;
            path->dynamic[step] = 0;
        } else {
            if (q)
                index = xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, xdc_ast_literal(&p->ast, p->ast.expressions[index].type, (uint64_t)q));
            if (index == XDC_IR_NONE) return false;
            path->dynamic[step] = index + 1;
            (void)index_type;
        }
        t->constant -= q * size;
        return indexed_member(p, n->element, t, bits, path, depth + 1);
    }
    if (n->kind == XDC_TYPE_UNION && variable) {
        /* A variable index selects the union's array member. */
        address_terms saved = *t;
        unsigned count = path->count;
        for (size_t i = 0; i < n->field_count; i++) {
            const xdc_type_field *f = n->fields + i;
            const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
            if (!field || field->kind != XDC_TYPE_ARRAY || !f->name || f->offset) continue;
            unsigned step = path->count++;
            path->array[step] = false;
            path->names[step] = f->name;
            path->dynamic[step] = 0;
            path->union_member[step] = true;
            if (indexed_member(p, f->type, t, bits, path, depth + 1)) return true;
            *t = saved;
            path->count = count;
        }
        return false;
    }
    if (n->kind == XDC_TYPE_STRUCT) {
        address_terms saved = *t;
        unsigned count = path->count;
        for (size_t i = 0; t->constant >= 0 && i < n->field_count; i++) {
            const xdc_type_field *f = n->fields + i;
            const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
            if (field && field->sized && (uint64_t)t->constant >= f->offset && (uint64_t)t->constant - f->offset < field->size && f->name) {
                unsigned step = path->count++;
                path->array[step] = false;
                path->names[step] = f->name;
                path->dynamic[step] = 0;
                t->constant -= (int64_t)f->offset;
                if (indexed_member(p, f->type, t, bits, path, depth + 1)) return true;
                *t = saved;
                path->count = count;
                break;
            }
        }
        /* A variable index selects an array member even when the constant
         * part falls outside it (Ghidra: array[i + -1] from &s + i*4). */
        for (size_t i = 0; variable && i < n->field_count; i++) {
            const xdc_type_field *f = n->fields + i;
            const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
            if (!field || field->kind != XDC_TYPE_ARRAY || !f->name) continue;
            unsigned step = path->count++;
            path->array[step] = false;
            path->names[step] = f->name;
            path->dynamic[step] = 0;
            t->constant -= (int64_t)f->offset;
            if (indexed_member(p, f->type, t, bits, path, depth + 1)) return true;
            *t = saved;
            path->count = count;
        }
        return false;
    }
    /* No variable terms remain: an ordinary constant member (union by use). */
    if (!variable && t->constant >= 0 && (n->kind == XDC_TYPE_UNION || n->kind == XDC_TYPE_STRUCT)) return find_member(types, id, (uint64_t)t->constant, bits, path);
    if (variable || t->constant) return false;
    if (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_POINTER) {
        if (n->size * 8 != bits) return false;
        path->scalar = integer_type(bits, n->is_signed);
        path->scalar.numeric = numeric_byte_member(n, path);
        if (n->kind == XDC_TYPE_POINTER) path->scalar.kind = XDC_IR_POINTER;
        return true;
    }
    if (n->kind == XDC_TYPE_FLOAT && ((n->size * 8 == bits && n->value_bits == bits) || (bits == 80 && n->value_bits == 80 && n->float_format == XDC_FLOAT_X87_80))) {
        path->scalar = (xdc_ir_type){bits, XDC_IR_FLOAT, false, 0, false};
        return true;
    }
    return false;
}
/* A variable access into a declared global: constant base inside the object. */
static size_t global_indexed(source_printer *p, xdc_ast_id address, unsigned bits, member_path *path)
{
    if (!display(p) || !p->options->global_count) return SIZE_MAX;
    address_terms t = {{0}, {0}, 0, 0};
    if (!address_collect(p, address, 1, &t, 0) || !t.count) return SIZE_MAX;
    bool variable = false;
    for (unsigned i = 0; i < t.count; i++)
        if (t.coef[i]) variable = true;
    if (!variable) return SIZE_MAX;
    for (size_t i = 0; i < p->options->global_count; i++) {
        const xdc_source_global_binding *global = p->options->globals + i;
        const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, global->type));
        if (!n || !n->sized || (uint64_t)t.constant < global->address || (uint64_t)t.constant - global->address >= n->size) continue;
        address_terms local = t;
        local.constant = (int64_t)((uint64_t)t.constant - global->address);
        xdc_ir_type want = path->want;
        bool want_set = path->want_set;
        memset(path, 0, sizeof(*path));
        path->want = want;
        path->want_set = want_set;
        size_t mark = p->ast.count;
        if (indexed_member(p, global->type, &local, bits, path, 0)) return i;
        (void)mark;
    }
    memset(path, 0, sizeof(*path));
    return SIZE_MAX;
}
/* Declared local object addressed by its stack base plus variable terms. */
static xdc_ast_id widened_atom(source_printer *, xdc_ast_id, bool);
static size_t local_indexed(source_printer *p, xdc_ast_id address, unsigned bits, member_path *path)
{
    if (!display(p) || !p->options->local_count) return SIZE_MAX;
    address_terms t = {{0}, {0}, 0, 0};
    if (!address_collect(p, address, 1, &t, 0) || !t.count) return SIZE_MAX;
    unsigned base = UINT_MAX;
    bool variable = false;
    for (unsigned i = 0; i < t.count; i++) {
        const xdc_ast_expression *e = p->ast.expressions + t.atom[i];
        if (!t.coef[i]) continue;
        if (t.coef[i] == 1 && base == UINT_MAX && e->op == XDC_AST_LEAF && e->source < p->graph->node_count && local_stack_base(p, e->source)) base = i;
        else variable = true;
    }
    if (base == UINT_MAX || !variable) return SIZE_MAX;
    xdc_ir_id root = xdc_ir_resolve(p->graph, p->ast.expressions[t.atom[base]].source);
    uint64_t mask = xdc_pc_width_mask(p->graph->nodes[root].type.bits);
    t.coef[base] = 0;
    for (size_t i = 0; i < p->options->local_count; i++) {
        const xdc_source_local_object *object = p->options->local_objects + i;
        if (object->type == XDC_TYPE_NONE || xdc_ir_resolve(p->graph, object->base) != root) continue;
        uint64_t d = ((uint64_t)t.constant - object->offset) & mask, below = (object->offset - (uint64_t)t.constant) & mask;
        /* An element array also takes a base one past its end (a constant
         * index adjustment): aiStack_48[param_1 + 0x10]. */
        bool end = object->count && d == object->size;
        if (d >= object->size && !end && (!below || below >= object->size)) continue;
        address_terms local = t;
        local.constant = d < object->size || end ? (int64_t)d : -(int64_t)below;
        xdc_ir_type want = path->want;
        bool want_set = path->want_set;
        memset(path, 0, sizeof(*path));
        path->want = want;
        path->want_set = want_set;
        if (object->count) {
            /* Synthesized element array: consume divisible variable terms. */
            const xdc_type_node *element = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
            if (!element || !element->sized || !element->size) continue;
            int64_t size = (int64_t)element->size, q = local.constant >= 0 ? local.constant / size : -((-local.constant + size - 1) / size);
            xdc_ast_id index = XDC_IR_NONE;
            for (unsigned k = 0; k < local.count; k++)
                if (local.coef[k] && local.coef[k] % size == 0) {
                    int64_t c = local.coef[k] / size;
                    xdc_ast_id atom = widened_atom(p, local.atom[k], q != 0), term = atom;
                    if (atom == XDC_IR_NONE) return SIZE_MAX;
                    if (c != 1)
                        term = xdc_ast_binary(&p->ast, XDC_IR_MUL, p->ast.expressions[atom].type, atom,
                                              xdc_ast_literal(&p->ast, p->ast.expressions[atom].type, (uint64_t)c));
                    index = index == XDC_IR_NONE ? term : xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, term);
                    local.coef[k] = 0;
                }
            if (index == XDC_IR_NONE) continue;
            if (q)
                index = xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, xdc_ast_literal(&p->ast, p->ast.expressions[index].type, (uint64_t)q));
            unsigned step = path->count++;
            path->array[step] = true;
            path->dynamic[step] = index + 1;
            local.constant -= q * size;
            if (indexed_member(p, object->type, &local, bits, path, 0)) return i;
            continue;
        }
        if (indexed_member(p, object->type, &local, bits, path, 0)) return i;
    }
    memset(path, 0, sizeof(*path));
    return SIZE_MAX;
}
static xdc_ir_type memory_type(source_printer *, xdc_ast_id, xdc_ir_type);
/* A union read through a typed pointer whose alternatives include record
 * pointers: the member dereferenced at (address, width) selects the
 * alternative (ptr->a->field). */
static bool union_pointer_member(source_printer *p, xdc_ast_id address, xdc_ir_type t, xdc_ast_id *loaded_base, xdc_ast_id *outer, const char **field, member_path *inner)
{
    if (!display(p)) return false;
    address_terms terms = {{0}, {0}, 0, 0};
    unsigned atom = UINT_MAX;
    if (!address_collect(p, address, 1, &terms, 0) || terms.constant < 0) return false;
    for (unsigned i = 0; i < terms.count; i++)
        if (terms.coef[i]) {
            if (terms.coef[i] == 1 && atom == UINT_MAX && p->ast.expressions[terms.atom[i]].op == XDC_IR_LOAD) atom = i;
            else return false;
        }
    if (atom == UINT_MAX) return false;
    xdc_ast_id base = terms.atom[atom];
    int64_t offset = terms.constant;
    const xdc_ast_expression *loaded = p->ast.expressions + base;
    if (loaded->type.kind == XDC_IR_POINTER) return false;
    int64_t outer_offset;
    if (!pointer_offset(p, loaded->inputs[0], outer, &outer_offset, 0) || outer_offset) return false;
    const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[*outer].source);
    const xdc_type_node *pn = binding ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type)) : NULL;
    const xdc_type_node *u = pn && pn->kind == XDC_TYPE_POINTER ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, pn->element)) : NULL;
    for (size_t i = 0; u && u->kind == XDC_TYPE_UNION && i < u->field_count; i++) {
        const xdc_type_field *f = u->fields + i;
        const xdc_type_node *fp = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, f->type));
        if (!f->name || f->offset || !fp || fp->kind != XDC_TYPE_POINTER || fp->size * 8 != loaded->type.bits) continue;
        const xdc_type_node *record = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, fp->element));
        if (!record || (record->kind != XDC_TYPE_STRUCT && record->kind != XDC_TYPE_UNION)) continue;
        member_path trial = *inner;
        if (!find_member(p->options->types, fp->element, (uint64_t)offset, t.bits, &trial) || !trial.count) continue;
        if (t.kind != XDC_IR_FLOAT && trial.scalar.kind == XDC_IR_FLOAT) continue;
        *inner = trial;
        *field = f->name;
        *loaded_base = base;
        return true;
    }
    return false;
}
/* ---- Bitfields (DISPLAY) ---- */
static bool small_count(source_printer *, uint64_t);
typedef struct record_site {
    unsigned kind;
    size_t object;
    xdc_ast_id base;
    xdc_type_id type;
    uint64_t offset;
} record_site;
static bool reread_safe(source_printer *, xdc_ir_id, xdc_ir_id, unsigned);
static bool local_unaddressed(source_printer *p, size_t local);
/* Record object an address designates: a local record object, a typed
 * record pointer plus constant offset, or a global record. */
static bool record_at(source_printer *p, xdc_ast_id address, record_site *out)
{
    const xdc_type_graph *types = p->options->types;
    memset(out, 0, sizeof(*out));
    if (!types || address >= p->ast.count) return false;
    uint64_t delta;
    size_t local = local_address(p, address, &delta);
    if (local != SIZE_MAX) {
        const xdc_source_local_object *object = p->options->local_objects + local;
        if (object->type == XDC_TYPE_NONE || object->count) return false;
        out->kind = 1;
        out->object = local;
        out->type = object->type;
        out->offset = delta;
        return true;
    }
    xdc_ast_id base;
    int64_t offset;
    if (pointer_offset(p, address, &base, &offset, 0) && offset >= 0) {
        const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[base].source);
        if (!binding) return false;
        const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, binding->type));
        xdc_type_id target = binding->indirect ? binding->type : n && n->kind == XDC_TYPE_POINTER ? n->element : XDC_TYPE_NONE;
        if (target == XDC_TYPE_NONE) return false;
        out->kind = 2;
        out->base = base;
        out->type = target;
        out->offset = (uint64_t)offset;
        return true;
    }
    if (p->ast.expressions[address].op == XDC_IR_CONSTANT) {
        uint64_t absolute = p->ast.expressions[address].immediate;
        for (size_t i = 0; i < p->options->global_count; i++) {
            const xdc_source_global_binding *global = p->options->globals + i;
            const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, global->type));
            if (!n || !n->sized || absolute < global->address || absolute - global->address >= n->size) continue;
            out->kind = 3;
            out->object = i;
            out->type = global->type;
            out->offset = absolute - global->address;
            return true;
        }
    }
    return false;
}
/* Member at an absolute bit range: a bitfield (exact range) or an ordinary
 * integer member exactly covering it; nested records are searched. */
static bool find_bitfield(const xdc_type_graph *types, xdc_type_id id, uint64_t bit, unsigned width, member_path *path, xdc_ir_type *scalar, bool *bitfield,
                          unsigned depth)
{
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, id));
    if (!n || depth > 16 || path->count >= 32 || (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION)) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
        if (!field || !f->name) continue;
        if (field->kind == XDC_TYPE_ENUM) field = xdc_type_get(types, xdc_type_unalias(types, field->element));
        if (!field) continue;
        uint64_t start = f->offset * 8 + f->bit_offset, size = f->bit_width ? f->bit_width : field->size * 8;
        if (bit < start || bit + width > start + size) continue;
        if (f->bit_width || ((field->kind == XDC_TYPE_INTEGER || field->kind == XDC_TYPE_BOOL) && bit == start && width == size)) {
            if (bit != start || width != size) continue;
            unsigned step = path->count++;
            path->array[step] = false;
            path->names[step] = f->name;
            path->dynamic[step] = 0;
            *scalar = field->kind == XDC_TYPE_BOOL ? integer_type(1, false) : integer_type(field->value_bits, field->is_signed);
            *bitfield = f->bit_width != 0;
            return true;
        }
        if (field->kind == XDC_TYPE_STRUCT || field->kind == XDC_TYPE_UNION) {
            unsigned step = path->count++;
            path->array[step] = false;
            path->names[step] = f->name;
            path->dynamic[step] = 0;
            if (find_bitfield(types, f->type, bit - f->offset * 8, width, path, scalar, bitfield, depth + 1)) return true;
            path->count = step;
        }
    }
    return false;
}
static bool print_record_site(source_printer *p, const record_site *site, const member_path *path, unsigned depth)
{
    size_t start = p->text.size;
    if (site->kind == 1) {
        if (site->object < 64) p->used_locals |= UINT64_C(1) << site->object;
        return source_identity(p, p->options->local_objects[site->object].name) && print_member_path_at(p, path, false, start);
    }
    if (site->kind == 3) {
        if (site->object < 64) p->used_globals |= UINT64_C(1) << site->object;
        return source_identity(p, p->options->globals[site->object].name) && print_member_path_at(p, path, false, start);
    }
    return expression(p, site->base, 13, p->ast.expressions[site->base].type, depth + 1) && print_member_path_at(p, path, true, start);
}
/* A load (inline, or a materialized one that may be re-read) and the bit
 * position its value is viewed at: x, x >> s, through width casts. */
static bool loaded_bits(source_printer *p, xdc_ast_id id, xdc_ast_id *address, unsigned *shift, unsigned *bits, xdc_ir_id *materialized, unsigned depth)
{
    if (id >= p->ast.count || depth > 8) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_IR_LOAD && (e->source >= p->graph->node_count || p->inline_load[e->source])) {
        *address = e->inputs[0];
        *bits = e->type.bits;
        *materialized = XDC_IR_NONE;
        return true;
    }
    if ((e->op == XDC_AST_LEAF || e->op == XDC_IR_LOAD) && e->source < p->graph->node_count && p->graph->nodes[e->source].op == XDC_IR_LOAD) {
        const xdc_ir_node *load = p->graph->nodes + e->source;
        if (load->effects & XDC_IR_EFFECT_VOLATILE || !reread_safe(p, e->source, xdc_ir_resolve(p->graph, load->inputs[0]), 0)) return false;
        *address = value_ast(p, load->inputs[1]);
        *bits = load->type.bits;
        *materialized = e->source;
        return *address != XDC_IR_NONE;
    }
    if ((e->op == XDC_IR_ZEXT || e->op == XDC_IR_TRUNC || e->op == XDC_IR_COPY) && e->input_count == 1)
        return loaded_bits(p, e->inputs[0], address, shift, bits, materialized, depth + 1);
    if ((e->op == XDC_IR_SUB || e->op == XDC_IR_ADD) && e->input_count == 2 && p->ast.expressions[e->inputs[1]].op == XDC_IR_CONSTANT &&
        !(p->ast.expressions[e->inputs[1]].immediate & xdc_pc_width_mask(e->type.bits)))
        return loaded_bits(p, e->inputs[0], address, shift, bits, materialized, depth + 1);
    if (e->op == XDC_IR_LSHR && e->input_count == 2 && p->ast.expressions[e->inputs[1]].op == XDC_IR_CONSTANT) {
        unsigned extra = (unsigned)p->ast.expressions[e->inputs[1]].immediate;
        if (!loaded_bits(p, e->inputs[0], address, shift, bits, materialized, depth + 1)) return false;
        *shift += extra;
        return true;
    }
    if (e->op == XDC_IR_EXTRACT && e->input_count == 1) {
        if (!loaded_bits(p, e->inputs[0], address, shift, bits, materialized, depth + 1)) return false;
        *shift += (unsigned)e->immediate;
        return true;
    }
    return false;
}
/* Two address expressions denote the same byte address (same linear form). */
static bool same_address_ast(source_printer *p, xdc_ast_id a, xdc_ast_id b)
{
    if (a == b) return true;
    address_terms x = {{0}, {0}, 0, 0}, y = {{0}, {0}, 0, 0};
    if (!address_collect(p, a, 1, &x, 0) || !address_collect(p, b, 1, &y, 0) || x.constant != y.constant) return false;
    for (unsigned i = 0; i < x.count; i++)
        if (x.coef[i]) {
            int64_t other = 0;
            for (unsigned j = 0; j < y.count; j++)
                if (y.atom[j] == x.atom[i]) other += y.coef[j];
            if (other != x.coef[i]) return false;
        }
    for (unsigned j = 0; j < y.count; j++)
        if (y.coef[j]) {
            int64_t other = 0;
            for (unsigned i = 0; i < x.count; i++)
                if (x.atom[i] == y.atom[j]) other += x.coef[i];
            if (other != y.coef[j]) return false;
        }
    return true;
}
static bool contiguous_mask(uint64_t mask, unsigned *lo, unsigned *width)
{
    if (!mask) return false;
    unsigned l = 0;
    while (!((mask >> l) & 1)) l++;
    unsigned w = 0;
    while (l + w < 64 && ((mask >> (l + w)) & 1)) w++;
    if (l + w < 64 && (mask >> (l + w))) return false;
    *lo = l;
    *width = w;
    return true;
}
/* Print the bitfield read at (address, bit range), noting a re-read load. */
static int bitfield_member(source_printer *p, xdc_ast_id address, unsigned lo, unsigned width, xdc_ir_id materialized, xdc_ir_type *scalar, bool print, unsigned depth)
{
    record_site site;
    member_path path = {0};
    bool bitfield = false;
    if (!record_at(p, address, &site) || !find_bitfield(p->options->types, site.type, site.offset * 8 + lo, width, &path, scalar, &bitfield, 0) || !bitfield) return 0;
    if (!print) return 1;
    if (materialized != XDC_IR_NONE && !p->inline_load[materialized]) {
        p->inline_load[materialized] = 1;
        p->inline_marked = true;
    }
    return print_record_site(p, &site, &path, depth) ? 1 : -1;
}
/* (x & bit) != 0 testing the sign bit of a signed bitfield: its position. */
static bool sign_test_field(source_printer *p, xdc_ast_id id, xdc_ast_id *address, unsigned *lo, unsigned *width, xdc_ir_id *materialized)
{
    if (!display(p) || !p->options->types || id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op != XDC_IR_NE || e->input_count != 2) return false;
    const xdc_ast_expression *k = p->ast.expressions + e->inputs[1], *m = p->ast.expressions + e->inputs[0];
    if (k->op != XDC_IR_CONSTANT || k->immediate || m->op != XDC_IR_AND || m->input_count != 2) return false;
    for (unsigned side = 0; side < 2; side++) {
        const xdc_ast_expression *c = p->ast.expressions + m->inputs[side];
        unsigned top, one, shift = 0, bits = 0;
        if (c->op != XDC_IR_CONSTANT || !contiguous_mask(c->immediate & xdc_pc_width_mask(m->type.bits), &top, &one) || one != 1 ||
            !loaded_bits(p, m->inputs[side ^ 1], address, &shift, &bits, materialized, 0))
            continue;
        for (unsigned w = 2; w <= top + shift + 1 && w <= 32; w++) {
            xdc_ir_type scalar;
            if (bitfield_member(p, *address, shift + top + 1 - w, w, *materialized, &scalar, false, 0) > 0 && scalar.is_signed) {
                *lo = shift + top + 1 - w;
                *width = w;
                return true;
            }
        }
    }
    return false;
}
/* The enum member holding bytes [offset, offset+bytes) of a record. */
static bool enum_member_at(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bytes, member_path *path, uint64_t *field_offset,
                           xdc_type_id *enumeration, unsigned depth)
{
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, id));
    if (!n || depth > 16 || path->count >= 32 || (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION)) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        xdc_type_id type = xdc_type_unalias(types, f->type);
        const xdc_type_node *field = xdc_type_get(types, type);
        if (!f->name || f->bit_width || !field || !field->sized || offset < f->offset || offset + bytes > f->offset + field->size) continue;
        unsigned step = path->count++;
        path->array[step] = false;
        path->names[step] = f->name;
        path->dynamic[step] = 0;
        path->union_member[step] = false;
        if (field->kind == XDC_TYPE_ENUM) {
            *field_offset = *field_offset + f->offset;
            *enumeration = type;
            return true;
        }
        uint64_t saved = *field_offset;
        *field_offset += f->offset;
        if (enum_member_at(types, f->type, offset - f->offset, bytes, path, field_offset, enumeration, depth + 1)) return true;
        *field_offset = saved;
        path->count = step;
    }
    return false;
}
/* An enum constant: one enumerator, else an OR of enumerators (Ghidra's
 * descending order), else a plain number. */
static bool enum_constant(source_printer *p, xdc_type_id enumeration, uint64_t value)
{
    const xdc_type_node *n = xdc_type_get(p->options->types, enumeration);
    if (!n || n->kind != XDC_TYPE_ENUM) return false;
    for (size_t i = 0; i < n->enumerator_count; i++)
        if ((uint64_t)n->enumerators[i].value == value && n->enumerators[i].name) return source_identity(p, n->enumerators[i].name);
    size_t chosen[64];
    size_t count = 0;
    uint64_t remaining = value;
    while (remaining && count < 64) {
        size_t best = SIZE_MAX;
        uint64_t best_value = 0;
        for (size_t i = 0; i < n->enumerator_count; i++) {
            uint64_t v = (uint64_t)n->enumerators[i].value;
            if (v && (v & remaining) == v && v > best_value && n->enumerators[i].name) {
                best = i;
                best_value = v;
            }
        }
        if (best == SIZE_MAX) break;
        chosen[count++] = best;
        remaining &= ~best_value;
    }
    if (remaining || count < 2) return xdc_printf(&p->text, "0x%" PRIx64, value);
    if (!xdc_append(&p->text, "(")) return false;
    for (size_t i = 0; i < count; i++)
        if ((i && !xdc_append(&p->text, "|")) || !source_identity(p, n->enumerators[chosen[i]].name)) return false;
    return xdc_append(&p->text, ")");
}
/* Masks and comparisons of enum members print enumerator names. */
/* Fields and enumerations are looked for in every expression; most functions
 * have no type that holds any. */
static bool has_member_types(source_printer *p)
{
    if (!p->member_types_known) {
        const xdc_type_graph *types = p->options->types;
        p->member_types_known = true;
        for (size_t i = 0; types && i < types->count && !p->member_types; i++)
            p->member_types = types->nodes[i].kind == XDC_TYPE_STRUCT || types->nodes[i].kind == XDC_TYPE_UNION || types->nodes[i].kind == XDC_TYPE_ENUM;
    }
    return p->member_types;
}
static int enum_expression(source_printer *p, xdc_ast_id id, unsigned parent, unsigned depth)
{
    if (!display(p) || !has_member_types(p) || id >= p->ast.count) return 0;
    const xdc_ast_expression e = p->ast.expressions[id];
    if ((e.op != XDC_IR_AND && e.op != XDC_IR_EQ && e.op != XDC_IR_NE) || e.input_count != 2) return 0;
    for (unsigned side = 0; side < 2; side++) {
        const xdc_ast_expression *c = p->ast.expressions + e.inputs[side];
        if (c->op != XDC_IR_CONSTANT) continue;
        xdc_ast_id address;
        unsigned shift = 0, bits = 0;
        xdc_ir_id materialized;
        if (!loaded_bits(p, e.inputs[side ^ 1], &address, &shift, &bits, &materialized, 0) || shift || bits % 8) continue;
        record_site site;
        member_path path = {0};
        uint64_t field = 0;
        xdc_type_id enumeration = XDC_TYPE_NONE;
        if (!record_at(p, address, &site) || !enum_member_at(p->options->types, site.type, site.offset, bits / 8, &path, &field, &enumeration, 0)) continue;
        const xdc_type_node *en = xdc_type_get(p->options->types, enumeration);
        unsigned piece = (unsigned)(site.offset - field);
        uint64_t value = c->immediate & xdc_pc_width_mask(bits);
        bool whole = !piece && en && en->size * 8 == bits;
        if (e.op != XDC_IR_AND && !whole) continue;
        if (materialized != XDC_IR_NONE && !p->inline_load[materialized]) {
            p->inline_load[materialized] = 1;
            p->inline_marked = true;
        }
        unsigned own = e.op == XDC_IR_AND ? 6 : 7;
        bool parens = parent > own;
        if (parens && !xdc_append(&p->text, "(")) return -1;
        if (!print_record_site(p, &site, &path, depth)) return -1;
        if (e.op != XDC_IR_AND) {
            if (!xdc_append(&p->text, e.op == XDC_IR_EQ ? " == " : " != ") || !enum_constant(p, enumeration, value)) return -1;
        } else if (site.kind == 1 && piece) {
            /* A local's partial read keeps Ghidra's piece notation. */
            if (!xdc_printf(&p->text, "._%u_%u_ & ", piece, bits / 8) || !enum_constant(p, enumeration, value << (8 * piece)) ||
                !xdc_printf(&p->text, " >> 0x%x", 8 * piece))
                return -1;
        } else if (!xdc_append(&p->text, " & ") || !enum_constant(p, enumeration, piece < 8 ? value << (8 * piece) : 0)) return -1;
        if (parens && !xdc_append(&p->text, ")")) return -1;
        return 1;
    }
    return 0;
}
/* Field reads, sign-extended field reads and field comparisons. */
static int bitfield_expression(source_printer *p, xdc_ast_id id, unsigned parent, unsigned depth, bool print)
{
    if (!display(p) || !has_member_types(p) || id >= p->ast.count) return 0;
    const xdc_ast_expression e = p->ast.expressions[id];
    xdc_ast_id address;
    unsigned shift = 0, bits = 0;
    xdc_ir_id materialized;
    xdc_ir_type scalar;
    /* A width cast of a field read is the field itself (its value fits). */
    if ((e.op == XDC_IR_SEXT || e.op == XDC_IR_ZEXT || e.op == XDC_IR_TRUNC) && e.input_count == 1 && bitfield_expression(p, e.inputs[0], parent, depth + 1, false) > 0)
        return bitfield_expression(p, e.inputs[0], parent, depth + 1, print);
    if (e.op == XDC_IR_AND && e.input_count == 2) {
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *c = p->ast.expressions + e.inputs[side];
            unsigned lo, width;
            shift = 0;
            if (c->op != XDC_IR_CONSTANT || !contiguous_mask(c->immediate & xdc_pc_width_mask(e.type.bits), &lo, &width) || lo) continue;
            if (!loaded_bits(p, e.inputs[side ^ 1], &address, &shift, &bits, &materialized, 0) || shift + width > bits) continue;
            int r = bitfield_member(p, address, shift, width, materialized, &scalar, print, depth);
            if (r) return r;
        }
    }
    if ((e.op == XDC_IR_LSHR || e.op == XDC_IR_EXTRACT) && loaded_bits(p, id, &address, &shift, &bits, &materialized, 0) && shift < bits) {
        unsigned width = e.op == XDC_IR_EXTRACT ? e.type.bits : bits - shift;
        if (shift + width <= bits) {
            int r = bitfield_member(p, address, shift, width, materialized, &scalar, print, depth);
            if (r) return r;
        }
    }
    /* (x << a) >> b (arithmetic): the signed field at bit b-a of width w-b. */
    if (e.op == XDC_IR_ASHR && e.input_count == 2 && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT) {
        unsigned b = (unsigned)p->ast.expressions[e.inputs[1]].immediate, w = e.type.bits, a = 0;
        xdc_ast_id inner = e.inputs[0];
        while (inner < p->ast.count && (p->ast.expressions[inner].op == XDC_IR_TRUNC || p->ast.expressions[inner].op == XDC_IR_COPY) &&
               p->ast.expressions[inner].type.bits == w)
            inner = p->ast.expressions[inner].inputs[0];
        const xdc_ast_expression *left = p->ast.expressions + inner;
        if ((left->op == XDC_IR_SHL || left->op == XDC_IR_MUL) && left->input_count == 2 && p->ast.expressions[left->inputs[1]].op == XDC_IR_CONSTANT) {
            uint64_t k = p->ast.expressions[left->inputs[1]].immediate;
            if (left->op == XDC_IR_SHL) a = (unsigned)k;
            else {
                if (!k || (k & (k - 1))) a = 64;
                else
                    while (!((k >> a) & 1)) a++;
            }
            inner = left->inputs[0];
        }
        shift = 0;
        if (a <= b && b < w && loaded_bits(p, inner, &address, &shift, &bits, &materialized, 0) && shift == 0 && w <= bits) {
            int r = bitfield_member(p, address, b - a, w - b, materialized, &scalar, false, depth);
            if (r > 0 && scalar.is_signed) return print ? bitfield_member(p, address, b - a, w - b, materialized, &scalar, true, depth) : 1;
        }
    }
    /* (x & top) != 0 for the sign bit of a signed field: field < 0. */
    if (e.op == XDC_IR_NE && sign_test_field(p, id, &address, &shift, &bits, &materialized)) {
        if (!print) return 0;
        if (parent > 8 && !xdc_append(&p->text, "(")) return -1;
        if (bitfield_member(p, address, shift, bits, materialized, &scalar, true, depth) < 0 || !xdc_append(&p->text, " < 0")) return -1;
        if (parent > 8 && !xdc_append(&p->text, ")")) return -1;
        return 1;
    }
    /* (x << a) < c with c clear below the top field: that field < c >> s. */
    if ((e.op == XDC_IR_SLT || e.op == XDC_IR_ULT) && e.input_count == 2 && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT) {
        xdc_ast_id inner = e.inputs[0];
        unsigned w = p->ast.expressions[inner].type.bits, a = 0;
        uint64_t c = p->ast.expressions[e.inputs[1]].immediate & xdc_pc_width_mask(w);
        while (inner < p->ast.count && (p->ast.expressions[inner].op == XDC_IR_TRUNC || p->ast.expressions[inner].op == XDC_IR_COPY))
            inner = p->ast.expressions[inner].inputs[0];
        const xdc_ast_expression *left = p->ast.expressions + inner;
        if ((left->op == XDC_IR_SHL || left->op == XDC_IR_MUL) && left->input_count == 2 && p->ast.expressions[left->inputs[1]].op == XDC_IR_CONSTANT) {
            uint64_t k = p->ast.expressions[left->inputs[1]].immediate;
            if (left->op == XDC_IR_SHL) a = (unsigned)k;
            else {
                if (!k || (k & (k - 1))) a = 64;
                else
                    while (!((k >> a) & 1)) a++;
            }
            inner = left->inputs[0];
        }
        shift = 0;
        if (a < w && w <= 64 && loaded_bits(p, inner, &address, &shift, &bits, &materialized, 0) && !shift) {
            for (unsigned width = 1; width + a <= w && width < w; width++) {
                unsigned low = w - width;
                if (c & xdc_pc_width_mask(low) || low < a || w - a > bits) continue;
                if (bitfield_member(p, address, low - a, width, materialized, &scalar, false, depth) <= 0) continue;
                if (scalar.is_signed != (e.op == XDC_IR_SLT)) continue;
                if (!print) return 0;
                uint64_t value = c >> low;
                bool negative = scalar.is_signed && ((value >> (width - 1)) & 1);
                if (parent > 8 && !xdc_append(&p->text, "(")) return -1;
                if (bitfield_member(p, address, low - a, width, materialized, &scalar, true, depth) < 0 || !xdc_append(&p->text, " < ")) return -1;
                if (negative) {
                    if (!xdc_append(&p->text, "-") || !small_count(p, (UINT64_C(1) << width) - value)) return -1;
                } else if (!small_count(p, value)) return -1;
                if (parent > 8 && !xdc_append(&p->text, ")")) return -1;
                return 1;
            }
        }
    }
    /* (x & mask) == c over whole fields: per-field comparisons. */
    if ((e.op == XDC_IR_EQ || e.op == XDC_IR_NE) && e.input_count == 2) {
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *k = p->ast.expressions + e.inputs[side], *m = p->ast.expressions + e.inputs[side ^ 1];
            if (k->op != XDC_IR_CONSTANT || m->op != XDC_IR_AND || m->input_count != 2) continue;
            for (unsigned ms = 0; ms < 2; ms++) {
                const xdc_ast_expression *c = p->ast.expressions + m->inputs[ms];
                uint64_t mask;
                shift = 0;
                if (c->op != XDC_IR_CONSTANT || !(mask = c->immediate & xdc_pc_width_mask(m->type.bits)) || (k->immediate & ~mask) ||
                    !loaded_bits(p, m->inputs[ms ^ 1], &address, &shift, &bits, &materialized, 0))
                    continue;
                /* Partition the mask into whole bitfields. */
                unsigned los[8], widths[8];
                xdc_ir_type types8[8];
                unsigned count = 0;
                bool ok = true;
                for (unsigned bit = 0; bit < 64 && ok;) {
                    if (!((mask >> bit) & 1)) {
                        bit++;
                        continue;
                    }
                    bool found = false;
                    for (unsigned width = 1; !found && bit + width <= 64 && shift + bit + width <= bits; width++) {
                        if (!((mask >> (bit + width - 1)) & 1)) break;
                        if (bitfield_member(p, address, shift + bit, width, materialized, &scalar, false, depth) > 0) {
                            if (count == 8) {
                                ok = false;
                                break;
                            }
                            los[count] = bit;
                            widths[count] = width;
                            types8[count++] = scalar;
                            found = true;
                            bit += width;
                        }
                    }
                    if (!found) ok = false;
                }
                if (!ok || !count) continue;
                if (!print) return 0; /* A comparison is not a field value. */
                bool eq = e.op == XDC_IR_EQ, parens = count > 1 && parent > (eq ? 4 : 3);
                if (parens && !xdc_append(&p->text, "(")) return -1;
                for (unsigned f = 0; f < count; f++) {
                    uint64_t value = (k->immediate >> los[f]) & xdc_pc_width_mask(widths[f]);
                    if (f && !xdc_append(&p->text, eq ? " && " : " || ")) return -1;
                    if (bitfield_member(p, address, shift + los[f], widths[f], materialized, &scalar, true, depth) < 0) return -1;
                    if (!xdc_append(&p->text, eq ? " == " : " != ")) return -1;
                    bool negative = types8[f].is_signed && widths[f] > 1 && ((value >> (widths[f] - 1)) & 1);
                    if (negative) {
                        uint64_t magnitude = (UINT64_C(1) << widths[f]) - value;
                        if (!xdc_append(&p->text, "-") || !small_count(p, magnitude)) return -1;
                    } else if (!small_count(p, value)) return -1;
                }
                if (parens && !xdc_append(&p->text, ")")) return -1;
                return 1;
            }
        }
    }
    return 0;
}
static uint64_t ast_zero_bits(const source_printer *, xdc_ast_id, unsigned);
static xdc_ast_id ast_slice(source_printer *, xdc_ast_id, unsigned, unsigned, unsigned);
static bool indent(source_printer *, unsigned);
/* A store into storage holding bitfields: one assignment per member it
 * changes. A read-modify-write (old & keep) | new leaves the kept members;
 * every other member must be wholly written with a slice of the value. */
static int bitfield_store(source_printer *p, xdc_ir_id store, unsigned level)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + store;
    if (!display(p) || !p->options->types) return 0;
    unsigned bits = g->nodes[n->inputs[2]].type.bits;
    if (bits < 8 || bits > 64 || bits % 8 || g->nodes[n->inputs[2]].type.kind != XDC_IR_INTEGER) return 0;
    xdc_ast_id address = value_ast(p, n->inputs[1]), value = value_ast(p, n->inputs[2]);
    record_site site;
    if (address == XDC_IR_NONE || value == XDC_IR_NONE || !record_at(p, address, &site)) return 0;
    const xdc_type_node *record = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, site.type));
    if (!record || record->kind != XDC_TYPE_STRUCT) return 0;
    /* Members overlapping the written bit range. */
    uint64_t base = site.offset * 8;
    struct piece {
        unsigned lo, width;
        const char *name;
        xdc_ir_type scalar;
        bool bitfield;
    } pieces[16];
    unsigned count = 0;
    bool any_bitfield = false;
    uint64_t partial = 0; /* Store bits of members extending beyond the store. */
    for (size_t i = 0; i < record->field_count; i++) {
        const xdc_type_field *f = record->fields + i;
        const xdc_type_node *field = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, f->type));
        if (!field || !f->name) continue;
        if (field->kind == XDC_TYPE_ENUM) field = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, field->element));
        uint64_t start = f->offset * 8 + f->bit_offset, size = f->bit_width ? f->bit_width : field->size * 8;
        if (start + size <= base || start >= base + bits) continue;
        if (count == 16) return 0;
        if (start < base || start + size > base + bits) {
            uint64_t lo = start < base ? 0 : start - base, hi = start + size > base + bits ? bits : start + size - base;
            partial |= xdc_pc_width_mask((unsigned)(hi - lo)) << lo;
            continue;
        }
        if (field->kind != XDC_TYPE_INTEGER && field->kind != XDC_TYPE_BOOL) return 0;
        pieces[count].lo = (unsigned)(start - base);
        pieces[count].width = (unsigned)size;
        pieces[count].name = f->name;
        pieces[count].scalar = field->kind == XDC_TYPE_BOOL ? integer_type(1, false) : integer_type(field->value_bits, field->is_signed);
        pieces[count].bitfield = f->bit_width != 0;
        any_bitfield |= pieces[count].bitfield;
        count++;
    }
    if (!any_bitfield || !count) return 0;
    /* (old & keep) | new: flatten OR terms and find the kept-bits term. */
    xdc_ast_id terms[8];
    unsigned term_count = 0, stack_top = 0;
    xdc_ast_id stack[16];
    stack[stack_top++] = value;
    uint64_t keep = 0;
    xdc_ast_id fresh = XDC_IR_NONE;
    bool rmw = false;
    while (stack_top) {
        xdc_ast_id t = stack[--stack_top];
        const xdc_ast_expression *e = p->ast.expressions + t;
        if (e->op == XDC_IR_OR && e->input_count == 2 && stack_top < 14) {
            stack[stack_top++] = e->inputs[0];
            stack[stack_top++] = e->inputs[1];
            continue;
        }
        if (e->op == XDC_IR_AND && e->input_count == 2 && !rmw) {
            for (unsigned side = 0; side < 2 && !rmw; side++) {
                const xdc_ast_expression *c = p->ast.expressions + e->inputs[side];
                xdc_ast_id a2;
                unsigned sh = 0, b2 = 0;
                xdc_ir_id m;
                if (c->op == XDC_IR_CONSTANT && loaded_bits(p, e->inputs[side ^ 1], &a2, &sh, &b2, &m, 0) && !sh && b2 >= bits && same_address_ast(p, a2, address)) {
                    keep = c->immediate & xdc_pc_width_mask(bits);
                    rmw = true;
                    if (m != XDC_IR_NONE && !p->inline_load[m]) {
                        p->inline_load[m] = 1;
                        p->inline_marked = true;
                    }
                }
            }
            if (rmw) continue;
        }
        if (term_count == 8) return 0;
        terms[term_count++] = t;
    }
    for (unsigned t = 0; t < term_count; t++)
        fresh = fresh == XDC_IR_NONE ? terms[t] : xdc_ast_binary(&p->ast, XDC_IR_OR, p->ast.expressions[value].type, fresh, terms[t]);
    if (fresh == XDC_IR_NONE) fresh = xdc_ast_literal(&p->ast, p->ast.expressions[value].type, 0);
    if (rmw && (ast_zero_bits(p, fresh, 0) & keep) != keep) return 0;
    /* A member only partly inside the store must be wholly kept. */
    if (partial && (!rmw || (keep & partial) != partial)) return 0;
    xdc_ast_id slices[16];
    bool assigned[16];
    for (unsigned k = 0; k < count; k++) {
        uint64_t range = xdc_pc_width_mask(pieces[k].width) << pieces[k].lo;
        assigned[k] = !rmw || !(keep & range);
        if (rmw && (keep & range) && (keep & range) != range) return 0;
        if (!assigned[k]) continue;
        unsigned saved_narrow = p->slice_narrow;
        bool saved_signed = p->slice_signed;
        xdc_ast_id saved_address = p->slice_load_address;
        p->slice_narrow = pieces[k].bitfield ? bits : 0;
        p->slice_signed = pieces[k].scalar.is_signed;
        p->slice_load_address = rmw ? address : XDC_IR_NONE;
        slices[k] = ast_slice(p, fresh, pieces[k].lo, pieces[k].width, 0);
        p->slice_narrow = saved_narrow;
        p->slice_signed = saved_signed;
        p->slice_load_address = saved_address;
        if (slices[k] == XDC_IR_NONE) return 0;
    }
    for (unsigned k = 0; k < count; k++)
        if (assigned[k]) {
            member_path path = {0};
            path.count = 1;
            path.names[0] = pieces[k].name;
            if (!indent(p, level) || !print_record_site(p, &site, &path, 0) || !xdc_append(&p->text, " = ") || !expression(p, slices[k], 0, pieces[k].scalar, 0) ||
                !xdc_append(&p->text, ";\n"))
                return -1;
        }
    return 1;
}
/* An index atom stripped of its extension is widened back when a constant
 * joins it: the address arithmetic happened at pointer width. */
static xdc_ast_id widened_atom(source_printer *p, xdc_ast_id atom, bool widen)
{
    const xdc_ast_expression *e = p->ast.expressions + atom;
    if (!widen || e->type.kind != XDC_IR_INTEGER || e->type.bits >= 64) return atom;
    xdc_ast_expression wide = {e->type.is_signed ? XDC_IR_SEXT : XDC_IR_ZEXT, integer_type(64, e->type.is_signed), {atom}, 1, 0, XDC_IR_NONE};
    if (p->ast.count >= p->ast.capacity) return XDC_IR_NONE;
    p->ast.expressions[p->ast.count] = wide;
    return (xdc_ast_id)p->ast.count++;
}
/* Typed pointer plus variable terms: base atom and member path. */
static bool pointer_indexed(source_printer *p, xdc_ast_id address, unsigned bits, xdc_ast_id *base, member_path *path)
{
    if (!display(p)) return false;
    address_terms t = {{0}, {0}, 0, 0};
    if (!address_collect(p, address, 1, &t, 0) || !t.count) return false;
    unsigned pointer = UINT_MAX;
    bool variable = false;
    for (unsigned i = 0; i < t.count; i++) {
        if (!t.coef[i]) continue;
        const xdc_ast_expression *e = p->ast.expressions + t.atom[i];
        if (pointer == UINT_MAX && t.coef[i] == 1 && e->type.kind == XDC_IR_POINTER && type_binding(p, e->source)) pointer = i;
        else variable = true;
    }
    if (pointer == UINT_MAX || !variable) return false;
    const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[t.atom[pointer]].source);
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    xdc_type_id target = binding->indirect ? binding->type : n && n->kind == XDC_TYPE_POINTER ? n->element : XDC_TYPE_NONE;
    const xdc_type_node *record = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, target));
    /* x87 elements are 80-bit values padded to their storage size. */
    bool x87_element = record && record->kind == XDC_TYPE_FLOAT && record->float_format == XDC_FLOAT_X87_80 && record->value_bits == 80 && bits == 80;
    if (record && (record->kind == XDC_TYPE_INTEGER || record->kind == XDC_TYPE_POINTER || x87_element) && record->sized && record->size &&
        (record->size * 8 == bits || x87_element) && record->size < (UINT64_C(1) << 31)) {
        /* A scalar element: ptr[index] with every term a whole element. */
        int64_t size = (int64_t)record->size;
        xdc_ast_id index = XDC_IR_NONE;
        if (t.constant % size) return false;
        for (unsigned i = 0; i < t.count; i++)
            if (t.coef[i] && i != pointer) {
                if (t.coef[i] % size) return false;
                int64_t c = t.coef[i] / size;
                xdc_ast_id atom = widened_atom(p, t.atom[i], t.constant != 0), term = atom;
                if (atom == XDC_IR_NONE) return false;
                if (c != 1)
                    term = xdc_ast_binary(&p->ast, XDC_IR_MUL, p->ast.expressions[atom].type, atom, xdc_ast_literal(&p->ast, p->ast.expressions[atom].type, (uint64_t)c));
                index = index == XDC_IR_NONE ? term : xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, term);
                if (index == XDC_IR_NONE) return false;
            }
        if (index == XDC_IR_NONE) return false;
        if (t.constant)
            index = xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index,
                                   xdc_ast_literal(&p->ast, p->ast.expressions[index].type, (uint64_t)(t.constant / size)));
        if (index == XDC_IR_NONE) return false;
        *base = t.atom[pointer];
        xdc_ir_type want = path->want;
        bool want_set = path->want_set;
        memset(path, 0, sizeof(*path));
        path->want = want;
        path->want_set = want_set;
        path->array[0] = true;
        path->dynamic[0] = index + 1;
        path->count = 1;
        path->pointer_index = true;
        return find_member(p->options->types, target, 0, bits, path);
    }
    if (!record || (record->kind != XDC_TYPE_STRUCT && record->kind != XDC_TYPE_UNION) || t.constant < 0) return false;
    *base = t.atom[pointer];
    t.coef[pointer] = 0;
    xdc_ir_type want = path->want;
    bool want_set = path->want_set;
    memset(path, 0, sizeof(*path));
    path->want = want;
    path->want_set = want_set;
    /* Terms that are multiples of the record size index the pointer as an
     * array of records (ptr[i].member); the rest selects within a record. */
    if (record->sized && record->size && record->size < (UINT64_C(1) << 31)) {
        int64_t size = (int64_t)record->size;
        address_terms local = t;
        xdc_ast_id index = XDC_IR_NONE;
        bool rest = false;
        int64_t whole = local.constant >= 0 ? local.constant / size : -((-local.constant + size - 1) / size);
        for (unsigned i = 0; i < local.count; i++)
            if (local.coef[i]) {
                if (local.coef[i] % size) {
                    rest = true;
                    continue;
                }
                int64_t c = local.coef[i] / size;
                xdc_ast_id atom = widened_atom(p, local.atom[i], whole != 0), term = atom;
                if (atom == XDC_IR_NONE) return false;
                if (c != 1)
                    term = xdc_ast_binary(&p->ast, XDC_IR_MUL, p->ast.expressions[atom].type, atom, xdc_ast_literal(&p->ast, p->ast.expressions[atom].type, (uint64_t)c));
                index = index == XDC_IR_NONE ? term : xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, term);
                if (index == XDC_IR_NONE) return false;
                local.coef[i] = 0;
            }
        if (index != XDC_IR_NONE && !rest) {
            int64_t q = local.constant >= 0 ? local.constant / size : -((-local.constant + size - 1) / size);
            if (q)
                index = xdc_ast_binary(&p->ast, XDC_IR_ADD, p->ast.expressions[index].type, index, xdc_ast_literal(&p->ast, p->ast.expressions[index].type, (uint64_t)q));
            local.constant -= q * size;
            path->array[0] = true;
            path->dynamic[0] = index + 1;
            path->count = 1;
            path->pointer_index = true;
            if (find_member(p->options->types, target, (uint64_t)local.constant, bits, path)) return true;
            memset(path, 0, sizeof(*path));
            path->want = want;
            path->want_set = want_set;
        }
    }
    return indexed_member(p, target, &t, bits, path, 0) && path->count;
}
/* A member reached through a relative pointer at byte offset from its
 * value: inside the record field it points at (adjusted false: ptr->m), or
 * anywhere else in the parent (adjusted true: ADJ(ptr)->m). */
static bool relative_member(source_printer *p, const xdc_type_node *pointer, int64_t offset, unsigned bits, member_path *path, bool *adjusted)
{
    const xdc_type_graph *types = p->options->types;
    xdc_type_id parent = xdc_type_unalias(types, pointer->element);
    const xdc_type_node *pn = xdc_type_get(types, parent);
    if (!pn || !pn->sized) return false;
    int64_t at = (int64_t)pointer->relative_offset + offset;
    if (at < 0 || (uint64_t)at >= pn->size) return false;
    for (size_t i = 0; i < pn->field_count; i++)
        if (pn->fields[i].offset == pointer->relative_offset && !pn->fields[i].bit_width) {
            xdc_type_id inner = xdc_type_unalias(types, pn->fields[i].type);
            const xdc_type_node *in = xdc_type_get(types, inner);
            if (!in || (in->kind != XDC_TYPE_STRUCT && in->kind != XDC_TYPE_UNION) || !in->sized || offset < 0 || (uint64_t)offset >= in->size) continue;
            /* An integer-carried access may also designate an IEEE member. */
            for (int floating = 0; floating < 2; floating++) {
                member_path trial = *path;
                if (find_member_kind(types, inner, (uint64_t)offset, bits, &trial, floating || (path->want_set && path->want.kind == XDC_IR_FLOAT)) && trial.count) {
                    *path = trial;
                    *adjusted = false;
                    return true;
                }
            }
        }
    for (int floating = 0; floating < 2; floating++) {
        member_path trial = *path;
        if (find_member_kind(types, parent, (uint64_t)at, bits, &trial, floating || (path->want_set && path->want.kind == XDC_IR_FLOAT)) && trial.count) {
            *path = trial;
            *adjusted = true;
            return true;
        }
    }
    return false;
}
/* The relative pointer type of a value: a typed formal/variable, or a
 * whole read of a declared local object of that type. */
static const xdc_type_node *relative_pointer_of(source_printer *p, xdc_ast_id id)
{
    if (id >= p->ast.count) return NULL;
    const xdc_ast_expression *e = p->ast.expressions + id;
    const xdc_type_node *n = NULL;
    if (e->op == XDC_AST_LEAF) {
        const xdc_source_type_binding *binding = type_binding(p, e->source);
        if (binding && !binding->indirect) n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    } else if (e->op == XDC_IR_LOAD && e->input_count) {
        uint64_t delta;
        size_t local = local_address(p, e->inputs[0], &delta);
        if (local != SIZE_MAX && !delta && p->options->local_objects[local].type != XDC_TYPE_NONE)
            n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->local_objects[local].type));
    }
    return n && n->kind == XDC_TYPE_POINTER && n->relative ? n : NULL;
}
/* The declared (non-relative) pointer type of a value, from the same two
 * identities as relative_pointer_of: a typed formal/variable, or a whole read
 * of a declared local object of that type. xdc_ir_type carries only a scalar
 * pointee, so an element that is itself a pointer has no width there; the
 * declared type graph is the authority for the element size. */
static const xdc_type_node *declared_pointer_of(source_printer *p, xdc_ast_id id)
{
    if (!display(p) || id >= p->ast.count) return NULL;
    const xdc_ast_expression *e = p->ast.expressions + id;
    const xdc_type_node *n = NULL;
    if (e->op == XDC_AST_LEAF) {
        const xdc_source_type_binding *binding = type_binding(p, e->source);
        if (binding && !binding->indirect) n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    } else if (e->op == XDC_IR_LOAD && e->input_count) {
        uint64_t delta;
        size_t local = local_address(p, e->inputs[0], &delta);
        if (local != SIZE_MAX && !delta && !p->options->local_objects[local].count && p->options->local_objects[local].type != XDC_TYPE_NONE)
            n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->local_objects[local].type));
    }
    /* The value must be the whole declared pointer, not a part of it. */
    return n && n->kind == XDC_TYPE_POINTER && !n->relative && n->sized && n->size * 8 == e->type.bits ? n : NULL;
}
/* Width of a declared pointer's element where it is a pointer: the one
 * element kind xdc_ir_type cannot represent as a pointee. */
static unsigned declared_pointer_element_bits(source_printer *p, xdc_ast_id id)
{
    const xdc_type_node *n = declared_pointer_of(p, id);
    const xdc_type_node *element = n ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, n->element)) : NULL;
    if (!element || element->kind != XDC_TYPE_POINTER || !element->sized || !element->size || element->size > 8) return 0;
    return (unsigned)element->size * 8;
}
/* The declared pointer type a load reads, where the location is an element of
 * a declared pointer whose element is itself a pointer of exactly the access
 * width. That is the one element kind xdc_ir_type cannot view as a pointee, so
 * the graph view of such a read carries integer bits while the printed text is
 * a pointer expression. */
static bool loaded_pointer_element(source_printer *p, xdc_ast_id address, unsigned bits, xdc_ir_type *out)
{
    xdc_ast_id base;
    int64_t offset;
    if (!display(p) || !bits || bits % 8 || !pointer_offset(p, address, &base, &offset, 0)) return false;
    const xdc_type_node *n = declared_pointer_of(p, base);
    /* Whole elements only, above or below the base, as the element form that
     * prints them accepts: a part of an element is no pointer. */
    if (!n || offset % (int64_t)(bits / 8)) return false;
    const xdc_type_node *element = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, n->element));
    if (!element || element->kind != XDC_TYPE_POINTER || element->relative || !element->sized || element->size * 8 != bits) return false;
    *out = integer_type(bits, false);
    out->kind = XDC_IR_POINTER;
    const xdc_type_node *pointee = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, element->element));
    if (pointee && pointee->kind == XDC_TYPE_INTEGER) {
        out->pointee_bits = pointee->value_bits;
        out->pointee_signed = pointee->is_signed;
    }
    return true;
}
/* An address through a relative pointer (base plus constant): its member. */
static bool relative_address(source_printer *p, xdc_ast_id address, xdc_ir_type want, member_path *path, bool *adjusted, xdc_ast_id *base)
{
    int64_t offset;
    if (!display(p) || !pointer_offset(p, address, base, &offset, 0)) return false;
    const xdc_type_node *relative = relative_pointer_of(p, *base);
    if (!relative || relative->kind != XDC_TYPE_POINTER || !relative->relative) return false;
    memset(path, 0, sizeof(*path));
    path->want = want;
    path->want_set = true;
    return relative_member(p, relative, offset, want.bits, path, adjusted);
}
static void address_sum(source_printer *p, xdc_ast_id id, bool negative, size_t *scalar, uint64_t *constant, bool *varies, unsigned depth);
static bool touches_local(source_printer *p, xdc_ir_id id, size_t local);
static bool scalar_locals(const source_printer *p);
/* A machine address has no C effective type. A store can change a different
 * view of the same memory, even in a caller after inlining. Only raw accesses
 * need these typedefs. Preserve declared members, named locals and pointers. */
static const char *const raw_types[] = {"int16_t", "uint16_t", "int32_t", "uint32_t", "int64_t", "uint64_t", "float", "double"};
static bool access_type(source_printer *p, xdc_ir_type t)
{
    if (!p->mixed_access || (t.bits != 16 && t.bits != 32 && t.bits != 64) ||
        (t.kind != XDC_IR_INTEGER && (t.kind != XDC_IR_FLOAT || t.bits == 16))) return type(p, t);
    const unsigned i = t.kind == XDC_IR_FLOAT ? (t.bits == 32 ? 6 : 7) : (t.bits == 16 ? 0 : t.bits == 32 ? 2 : 4) + !t.is_signed;
    p->raw_types |= 1u << i;
    return xdc_printf(&p->text, "xdc_mem_%s", raw_types[i]);
}
static const char *data_object(source_printer *, xdc_ast_id, unsigned, bool);
static const char *direct_global(source_printer *, uint64_t, unsigned);
static bool lvalue(source_printer *p, xdc_ast_id address, xdc_ir_type t, unsigned depth)
{
    if (display(p) && p->options->data_slot_needs_access && address < p->ast.count) {
        const xdc_ast_expression *slot = p->ast.expressions + address;
        if (slot->op == XDC_IR_LOAD && slot->source < p->graph->node_count && p->inline_load[slot->source]) {
            const char *name = data_object(p, slot->inputs[0], slot->type.bits, false);
            if (name) return xdc_append(&p->text, "*(") && type(p, t) && xdc_printf(&p->text, " *)&%s", name);
        }
    }
    if (display(p) && p->options->exact_negation && scalar_locals(p)) {
        /* An access that leaves the one variable its address comes from: the
         * machine code reaches the next one, C does not. */
        size_t scalar = SIZE_MAX;
        uint64_t constant = 0;
        bool varies = false;
        address_sum(p, address, false, &scalar, &constant, &varies, 0);
        if (scalar != SIZE_MAX && !varies && (constant & xdc_pc_width_mask(p->ast.expressions[address].type.bits)) + t.bits / 8 > p->options->local_objects[scalar].size)
            return fail(p, "access past the end of a single stack variable", p->ast.expressions[address].source);
    }
    /* Relative pointer: ptr->m inside the record it points at, else
     * ADJ(ptr)->m in the parent (Ghidra's functional syntax). */
    {
        member_path path;
        bool adjusted;
        xdc_ast_id base;
        if (relative_address(p, address, t, &path, &adjusted, &base)) {
            size_t start = p->text.size;
            if (adjusted && !xdc_append(&p->text, "ADJ(")) return false;
            if (!expression(p, base, adjusted ? 0 : 13, p->ast.expressions[base].type, depth + 1) || (adjusted && !xdc_append(&p->text, ")"))) return false;
            return print_member_path_at(p, &path, true, start);
        }
    }
    uint64_t delta;
    size_t local = local_address(p, address, &delta);
    if (local != SIZE_MAX) {
        const xdc_source_local_object *object = p->options->local_objects + local;
        member_path path = {0};
        path.want = t;
        path.want_set = true;
        if (local < 64) p->used_locals |= UINT64_C(1) << local;
        if (object->type == XDC_TYPE_NONE) {
            if (!delta && object->size * 8 == t.bits) return source_identity(p, local_name(p, local));
            /* C: some bytes of an integer slot, read or written where they
             * are in the variable's memory, whatever the byte order. */
            if (p->options->exact_negation && object->scalar.kind == XDC_IR_INTEGER && t.bits && t.bits % 8 == 0 && delta + t.bits / 8 <= object->size) {
                if (!xdc_append(&p->text, "*(") || !access_type(p, t.kind == XDC_IR_FLOAT ? t : integer_type(t.bits, t.is_signed))) return false;
                if (!delta) return xdc_append(&p->text, " *)&") && source_identity(p, local_name(p, local));
                return xdc_append(&p->text, " *)((") && type(p, integer_type(8, false)) && xdc_append(&p->text, " *)&") && source_identity(p, local_name(p, local)) &&
                       xdc_printf(&p->text, " + %" PRIu64 ")", delta);
            }
        } else if (local_member(p, object, delta, t.bits, &path)) return source_identity(p, object->name) && print_member_path(p, &path, false);
        /* A structure copied by SPUSH@ has byte storage and no recovered
         * field declarations. Read a word without assuming alignment. */
        bool record16 = false;
        for (size_t j = 0; p->options->structure16_bytes && j < p->options->stack_parameter_count; j++)
            if (p->options->structure16_bytes[j] && local == p->options->stack_parameters[j]) record16 = true;
        if (record16 && !p->lvalue_store && t.kind == XDC_IR_INTEGER && t.bits == 16 && delta + 2 <= object->size)
            return xdc_append(&p->text, "((") && access_type(p, t) && xdc_append(&p->text, ")(") && source_identity(p, object->name) &&
                   xdc_printf(&p->text, ".bytes[%" PRIu64 "] | (", delta) && type(p, integer_type(16, false)) && xdc_append(&p->text, ")") &&
                   source_identity(p, object->name) && xdc_printf(&p->text, ".bytes[%" PRIu64 "] << 8))", delta + 1);
        /* Part of a scalar local (Ghidra SUBPIECE): a read of the low part is
         * a cast, (int4)local; any other part is local._OFFSET_SIZE_. */
        const xdc_type_node *whole =
            object->type == XDC_TYPE_NONE || object->count ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
        /* A split copy into an x87 local reads each dword of a double.
         * Take its raw bits without aliasing the parameter as an integer. */
        if (display(p) && !p->lvalue_store && whole && whole->kind == XDC_TYPE_FLOAT && whole->float_format == XDC_FLOAT_BINARY64 && whole->size == 8 &&
            t.kind == XDC_IR_INTEGER && t.bits == 32 && (delta == 0 || delta == 4)) {
            const bool high = p->graph->big_endian ? !delta : delta != 0;
            return xdc_append(&p->text, "(") && type(p, t) && xdc_append(&p->text, ")(FLOAT8_RAW_BITS(") &&
                   source_identity(p, object->name) && xdc_append(&p->text, high ? ") >> 32)" : "))");
        }
        if (display(p) && whole && (whole->kind == XDC_TYPE_INTEGER || whole->kind == XDC_TYPE_POINTER || whole->kind == XDC_TYPE_ENUM) && t.bits && t.bits % 8 == 0 &&
            t.bits < whole->size * 8 && delta + t.bits / 8 <= whole->size) {
            /* Where the first byte in memory is the highest, the last ones are the low part. */
            const uint64_t up = p->graph->big_endian ? whole->size - delta - t.bits / 8 : delta;
            /* The macros stand for a memory in the other byte order than the variables': an address into one would reach the wrong end. */
            const bool number = p->options->exact_negation && t.kind == XDC_IR_FLOAT; /* Its bits, not the integer they make. */
            if ((p->lvalue_store || number) && p->options->byte_swap_macros) return fail(p, "part of a stack variable written", p->ast.expressions[address].source);
            if (number) {
                if (!xdc_append(&p->text, "*(") || !access_type(p, t)) return false;
                if (!delta) return xdc_append(&p->text, " *)&") && source_identity(p, object->name);
                return xdc_append(&p->text, " *)((") && type(p, integer_type(8, false)) && xdc_append(&p->text, " *)&") && source_identity(p, object->name) &&
                       xdc_printf(&p->text, " + %" PRIu64 ")", delta);
            }
            if (!up && !p->lvalue_store)
                return xdc_append(&p->text, "(") && type(p, integer_type(t.bits, !p->options->exact_negation || t.is_signed)) && xdc_append(&p->text, ")") && source_identity(p, object->name);
            /* C has no name for the part: shift it down. */
            if (p->options->standard_types && !p->lvalue_store && whole->kind == XDC_TYPE_INTEGER)
                return xdc_append(&p->text, "(") && type(p, integer_type(t.bits, t.is_signed)) && xdc_append(&p->text, ")((") &&
                       type(p, integer_type((unsigned)(whole->size * 8), false)) && xdc_append(&p->text, ")") && source_identity(p, object->name) &&
                       xdc_printf(&p->text, " >> %" PRIu64 ")", up * 8);
            if (p->options->exact_negation) { /* C proper: the part of the object in memory. */
                if (!xdc_append(&p->text, "*(") || !access_type(p, integer_type(t.bits, false))) return false;
                if (!delta) return xdc_append(&p->text, " *)&") && source_identity(p, object->name);
                return xdc_append(&p->text, " *)((") && type(p, integer_type(8, false)) && xdc_append(&p->text, " *)&") && source_identity(p, object->name) &&
                       xdc_printf(&p->text, " + %" PRIu64 ")", delta);
            }
            return source_identity(p, object->name) && xdc_printf(&p->text, "._%" PRIu64 "_%u_", delta, t.bits / 8);
        }
    }
    member_path indexed_path = {0};
    indexed_path.want = t;
    indexed_path.want_set = true;
    size_t indexed = local_indexed(p, address, t.bits, &indexed_path);
    if (indexed != SIZE_MAX) {
        if (indexed < 64) p->used_locals |= UINT64_C(1) << indexed;
        return source_identity(p, p->options->local_objects[indexed].name) && print_member_path(p, &indexed_path, false);
    }
    member_path global_path = {0};
    global_path.want = t;
    global_path.want_set = true;
    if (p->facet && p->lvalue_store) {
        const xdc_source_union_facet *facet = p->options->union_facets + p->facet - 1;
        global_path.facet_set = true;
        global_path.facet_type = facet->type;
        global_path.facet_field = facet->field;
    }
    size_t global = global_member(p, address, t.bits, &global_path);
    if (global != SIZE_MAX) {
        p->used_globals |= UINT64_C(1) << global;
        if (global_path.facet_hit) p->facet_hit = true;
        if (global_path.narrowed && (!xdc_append(&p->text, "(") || !type(p, integer_type(global_path.narrowed, t.is_signed)) || !xdc_append(&p->text, ")"))) return false;
        return source_identity(p, p->options->globals[global].name) && print_member_path(p, &global_path, false);
    }
    global = global_indexed(p, address, t.bits, &global_path);
    if (global != SIZE_MAX) {
        p->used_globals |= UINT64_C(1) << global;
        return source_identity(p, p->options->globals[global].name) && print_member_path(p, &global_path, false);
    }
    uint64_t object_offset;
    global = global_object(p, address, t.bits, &object_offset);
    if (global != SIZE_MAX) {
        p->used_globals |= UINT64_C(1) << global;
        bool ok = xdc_append(&p->text, "*(") && access_type(p, t) && pointer_declarator(p) && xdc_append(&p->text, ")");
        if (!object_offset) return ok && xdc_append(&p->text, "&") && source_identity(p, p->options->globals[global].name);
        return ok && xdc_append(&p->text, p->options->terminate_labels ? "((uint8_t *)&" : "((uint1 *)&") && source_identity(p, p->options->globals[global].name) &&
               xdc_printf(&p->text, " + %" PRIu64 ")", object_offset);
    }
    if (display(p) && address < p->ast.count && p->ast.expressions[address].op == XDC_IR_CONSTANT) {
        const char *name = direct_global(p, p->ast.expressions[address].immediate, t.bits);
        if (name) return xdc_append(&p->text, "*(") && access_type(p, t) && pointer_declarator(p) && xdc_printf(&p->text, ")%s", name);
    }
    xdc_ast_id base;
    int64_t offset;
    /* A union read through a pointer whose alternatives include record
     * pointers: the dereferenced member selects the alternative. */
    {
        xdc_ast_id outer, loaded_base;
        const char *field;
        member_path inner = {0};
        inner.want = t;
        inner.want_set = true;
        if (union_pointer_member(p, address, t, &loaded_base, &outer, &field, &inner)) {
            const xdc_ast_expression *loaded = p->ast.expressions + loaded_base;
            /* The member read stands for the loaded pointer: record its use. */
            if (loaded->source < p->graph->node_count && !p->inline_load[loaded->source]) {
                p->load_uses[loaded->source]++;
                p->load_use_block[loaded->source] = p->on_edge ? p->edge_from : p->block;
                p->load_use_node[loaded->source] = p->current_statement;
                p->load_conditional[loaded->source] |= (p->lazy_expression ? 1 : 0) | (p->on_edge ? 2 : 0);
            }
            return expression(p, outer, 13, p->ast.expressions[outer].type, depth + 1) && xdc_append(&p->text, "->") && source_identity(p, field) &&
                   print_member_path(p, &inner, true);
        }
    }
    /* A pointer member of a register-carried aggregate parameter. */
    if (display(p)) {
        aggregate_bits projection;
        member_path carried = {0};
        size_t work = 1000;
        xdc_type_id record;
        if (aggregate_projection(p, address, &projection, &work, 0) && projection.source < p->graph->node_count &&
            p->graph->nodes[projection.source].op == XDC_IR_PARAMETER && projection.width == 64 && !projection.bits[0] &&
            aggregate_carrier(p, projection.source, &record) && p->names[projection.source]) {
            bool contiguous = true;
            for (unsigned i = 0; i < 64; i++)
                if (projection.bits[i] != i) contiguous = false;
            if (contiguous && parameter_member(p->options->types, record, 0, 64, XDC_IR_POINTER, &carried, 0) && carried.count && carried.scalar.kind == XDC_IR_POINTER &&
                carried.scalar.pointee_bits == t.bits)
                return xdc_append(&p->text, "*") && xdc_append(&p->text, p->names[projection.source]) && print_member_path(p, &carried, false);
        }
    }
    /* A pointer read from a typed member: dereference with its pointee. */
    if (display(p) && address < p->ast.count && p->ast.expressions[address].op == XDC_IR_LOAD && p->ast.expressions[address].type.kind != XDC_IR_POINTER &&
        p->ast.expressions[address].type.bits == 64) {
        xdc_ir_type member = memory_type(p, p->ast.expressions[address].inputs[0], p->ast.expressions[address].type);
        if (member.kind == XDC_IR_POINTER && member.pointee_bits == t.bits) return xdc_append(&p->text, "*") && expression(p, address, 12, member, depth + 1);
    }
    member_path dynamic_path = {0};
    dynamic_path.want = t;
    dynamic_path.want_set = true;
    size_t dynamic_start = p->text.size;
    if (pointer_indexed(p, address, t.bits, &base, &dynamic_path))
        return expression(p, base, 13, p->ast.expressions[base].type, depth + 1) && print_member_path_at(p, &dynamic_path, !dynamic_path.pointer_index, dynamic_start);
    if (pointer_offset(p, address, &base, &offset, 0)) {
        const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[base].source);
        if (binding && offset >= 0) {
            const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
            xdc_type_id target = binding->indirect ? binding->type : n && n->kind == XDC_TYPE_POINTER ? n->element : XDC_TYPE_NONE;
            member_path path = {0};
            path.want = t;
            path.want_set = true;
            if (find_member(p->options->types, target, (uint64_t)offset, t.bits, &path) && path.count) {
                size_t start = p->text.size;
                if (!expression(p, base, 13, p->ast.expressions[base].type, depth + 1)) return false;
                return print_member_path_at(p, &path, true, start);
            }
            /* A whole x87 element of a float10 pointer: *p, p[k] (storage stride). */
            const xdc_type_node *element = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, target));
            if (element && element->kind == XDC_TYPE_FLOAT && element->float_format == XDC_FLOAT_X87_80 && t.bits == 80 && element->sized && element->size &&
                offset % (int64_t)element->size == 0) {
                if (!offset) return xdc_append(&p->text, "*") && expression(p, base, 12, p->ast.expressions[base].type, depth + 1);
                return expression(p, base, 13, p->ast.expressions[base].type, depth + 1) && xdc_printf(&p->text, "[%" PRId64 "]", offset / (int64_t)element->size);
            }
        }
        xdc_ir_type pointer = p->ast.expressions[base].type;
        pointer_variable(p, base, &pointer);
        /* A loaded pointer takes its pointee from the member it was read from. */
        if (display(p) && p->ast.expressions[base].op == XDC_IR_LOAD && !pointer.pointee_bits) {
            xdc_ir_type member = memory_type(p, p->ast.expressions[base].inputs[0], pointer);
            if (member.kind == XDC_IR_POINTER && member.pointee_bits) pointer = member;
        }
        unsigned element_bits = pointer.pointee_bits ? pointer.pointee_bits : declared_pointer_element_bits(p, base);
        /* A pointer to integers does not name an IEEE object: *(float *)p. */
        const bool other_kind = t.kind == XDC_IR_FLOAT && !binding && pointer.pointee_bits;
        if (!other_kind && element_bits == t.bits && t.bits % 8 == 0 && offset % (t.bits / 8) == 0) {
            /* Read through as the pointer it is, whatever the value read is wanted for. */
            const bool outer = p->byte_addresses;
            p->byte_addresses = false;
            const bool done = offset ? expression(p, base, 13, pointer, depth + 1) && xdc_printf(&p->text, "[%" PRId64 "]", offset / (t.bits / 8))
                                     : xdc_append(&p->text, "*") && expression(p, base, 12, pointer, depth + 1);
            p->byte_addresses = outer;
            return done;
        }
    }
    bool previous = p->byte_addresses;
    p->byte_addresses = true;
    /* An offset is relative to the data segment. FAR16 has already
     * supplied the host pointer for a distinct segment. */
    const bool near_offset = p->graph->address16 && p->ast.expressions[address].type.bits == 16;
    bool ok = near_offset ? xdc_append(&p->text, "*(") && access_type(p, t) && xdc_append(&p->text, " *)NEAR16(") &&
                                        expression(p, address, 0, p->ast.expressions[address].type, depth + 1) && xdc_append(&p->text, ")")
                                  : xdc_append(&p->text, "*(") && access_type(p, t) && pointer_declarator(p) && xdc_append(&p->text, ")") &&
                                        expression(p, address, 12, p->ast.expressions[address].type, depth + 1);
    p->byte_addresses = previous;
    return ok;
}
static xdc_ir_type memory_type(source_printer *p, xdc_ast_id address, xdc_ir_type fallback)
{
    if (display(p)) {
        member_path path = {0};
        path.want = fallback;
        path.want_set = true;
        {
            member_path relative;
            bool adjusted;
            xdc_ast_id base;
            if (relative_address(p, address, fallback, &relative, &adjusted, &base)) return relative.scalar;
        }
        if (global_member(p, address, fallback.bits, &path) != SIZE_MAX) return path.scalar;
        if (global_indexed(p, address, fallback.bits, &path) != SIZE_MAX) return path.scalar;
        if (local_indexed(p, address, fallback.bits, &path) != SIZE_MAX) return path.scalar;
        uint64_t delta;
        size_t local = local_address(p, address, &delta);
        if (local != SIZE_MAX && p->options->local_objects[local].type == XDC_TYPE_NONE) {
            if (!delta && p->options->local_objects[local].size * 8 == fallback.bits) return local_scalar(p, local);
        } else if (local != SIZE_MAX && local_member(p, p->options->local_objects + local, delta, fallback.bits, &path)) return path.scalar;
    }
    xdc_ast_id base;
    int64_t offset;
    {
        xdc_ir_type held;
        if (loaded_pointer_element(p, address, fallback.bits, &held)) return held;
    }
    if (display(p)) {
        member_path dynamic_path = {0};
        dynamic_path.want = fallback;
        dynamic_path.want_set = true;
        if (pointer_indexed(p, address, fallback.bits, &base, &dynamic_path)) return dynamic_path.scalar;
        xdc_ast_id outer, loaded;
        const char *field;
        member_path inner = {0};
        inner.want = fallback;
        inner.want_set = true;
        if (union_pointer_member(p, address, fallback, &loaded, &outer, &field, &inner)) return inner.scalar;
    }
    if (!display(p) || !pointer_offset(p, address, &base, &offset, 0) || offset < 0) return fallback;
    const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[base].source);
    /* A whole element through a typed scalar pointer has the pointee view. */
    if (!binding && fallback.kind == XDC_IR_INTEGER) {
        xdc_ir_type pointer = p->ast.expressions[base].type;
        pointer_variable(p, base, &pointer);
        if (pointer.kind == XDC_IR_POINTER && pointer.pointee_bits == fallback.bits && !(offset % (fallback.bits / 8)))
            return integer_type(pointer.pointee_bits, pointer.pointee_signed);
    }
    if (!binding) return fallback;
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    xdc_type_id target = binding->indirect ? binding->type : n && n->kind == XDC_TYPE_POINTER ? n->element : XDC_TYPE_NONE;
    member_path path = {0};
    path.want = fallback;
    path.want_set = true;
    return find_member(p->options->types, target, (uint64_t)offset, fallback.bits, &path) ? path.scalar : fallback;
}
static bool taken_name(const source_printer *, const char *, xdc_ir_id);
static bool indent(source_printer *, unsigned);
/* Exact scalar member designated by an address of the given width. */
static bool member_scalar(source_printer *p, xdc_ast_id address, unsigned bits, xdc_ir_type *out)
{
    member_path path = {0};
    path.want = (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
    path.want_set = true;
    {
        member_path relative;
        bool adjusted;
        xdc_ast_id base;
        if (relative_address(p, address, path.want, &relative, &adjusted, &base)) {
            if (!relative.count) return false;
            *out = relative.scalar;
            return true;
        }
    }
    if (global_member(p, address, bits, &path) != SIZE_MAX) {
        *out = path.scalar;
        return true;
    }
    memset(&path, 0, sizeof(path));
    path.want = (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
    path.want_set = true;
    uint64_t delta;
    size_t local = local_address(p, address, &delta);
    if (local != SIZE_MAX) {
        if (p->options->local_objects[local].type == XDC_TYPE_NONE) return false;
        if (!local_member(p, p->options->local_objects + local, delta, bits, &path) || !path.count) return false;
        *out = path.scalar;
        return true;
    }
    xdc_ast_id base;
    int64_t offset;
    if (!pointer_offset(p, address, &base, &offset, 0) || offset < 0) return false;
    const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[base].source);
    if (!binding) return false;
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    xdc_type_id target = binding->indirect ? binding->type : n && n->kind == XDC_TYPE_POINTER ? n->element : XDC_TYPE_NONE;
    if (!find_member(p->options->types, target, (uint64_t)offset, bits, &path) || !path.count) return false;
    *out = path.scalar;
    return true;
}
static xdc_ast_id address_plus(source_printer *p, xdc_ast_id address, unsigned offset)
{
    if (!offset) return address;
    xdc_ir_type t = p->ast.expressions[address].type;
    return xdc_ast_binary(&p->ast, XDC_IR_ADD, t, address, xdc_ast_literal(&p->ast, t, offset));
}
/* Greedy widest-member partition of [address,address+bytes); zero when any
 * byte is not covered by an exact integer or pointer member. */
static unsigned member_pieces(source_printer *p, xdc_ast_id address, unsigned bytes, split_piece *pieces)
{
    unsigned count = 0;
    for (unsigned k = 0; k < bytes;) {
        unsigned width = 0;
        for (unsigned c = 8; c && !width; c >>= 1)
            if (c <= bytes - k) {
                xdc_ast_id at = address_plus(p, address, k);
                xdc_ir_type t;
                if (at == XDC_IR_NONE) return 0;
                if (member_scalar(p, at, c * 8, &t) && (t.kind == XDC_IR_INTEGER || t.kind == XDC_IR_POINTER) && t.bits == c * 8) {
                    if (count == 8) return 0;
                    pieces[count] = (split_piece){k, c * 8, t};
                    width = c;
                }
            }
        if (!width) return 0;
        count++;
        k += width;
    }
    return count;
}
static bool split_temp_name(source_printer *p, xdc_ir_type t, char *out)
{
    const char *prefix = t.kind == XDC_IR_POINTER ? "pVar" : t.bits == 8 && t.is_signed ? "cVar" : t.is_signed ? "iVar" : "uVar";
    char candidate[32];
    for (unsigned k = 1; k < 100000; k++) {
        snprintf(candidate, sizeof(candidate), "%s%u", prefix, k);
        if (!taken_name(p, candidate, XDC_IR_NONE)) {
            memcpy(out, candidate, sizeof(candidate));
            return true;
        }
    }
    return fail(p, "source identifier limit exceeded", XDC_IR_NONE);
}
static bool loaded_bits(source_printer *, xdc_ast_id, xdc_ast_id *, unsigned *, unsigned *, xdc_ir_id *, unsigned);
/* EXTRACT of a value's bit range (rendered as a field read by recognition). */
static xdc_ast_id make_extract(source_printer *p, xdc_ast_id id, unsigned offset, unsigned bits)
{
    xdc_ast_expression e = {XDC_IR_EXTRACT, integer_type(bits, false), {id}, 1, offset, XDC_IR_NONE};
    if (!offset && bits == p->ast.expressions[id].type.bits) return id;
    if (p->ast.count >= p->ast.capacity) return XDC_IR_NONE;
    p->ast.expressions[p->ast.count] = e;
    return (xdc_ast_id)p->ast.count++;
}
static xdc_ast_id xdc_ast_narrow_cast(source_printer *p, xdc_ast_id id, xdc_ir_type narrow)
{
    const xdc_ast_expression *x = p->ast.expressions + id;
    if (x->op == XDC_IR_CONSTANT) return xdc_ast_literal(&p->ast, narrow, x->immediate & xdc_pc_width_mask(narrow.bits));
    /* A truncation to the storage width takes the storage signedness. */
    if (x->op == XDC_IR_TRUNC && x->input_count == 1 && x->type.bits == narrow.bits && x->type.is_signed != narrow.is_signed) id = x->inputs[0];
    else if (x->type.bits <= narrow.bits) return id;
    xdc_ast_expression e = {XDC_IR_TRUNC, narrow, {id}, 1, 0, XDC_IR_NONE};
    if (p->ast.count >= p->ast.capacity) return XDC_IR_NONE;
    p->ast.expressions[p->ast.count] = e;
    return (xdc_ast_id)p->ast.count++;
}
/* Bits proven zero in an integer AST value (within its width). */
static uint64_t ast_zero_bits(const source_printer *p, xdc_ast_id id, unsigned depth)
{
    if (id >= p->ast.count || depth > 32) return 0;
    const xdc_ast_expression *e = p->ast.expressions + id;
    uint64_t mask = xdc_pc_width_mask(e->type.bits);
    if (e->type.kind != XDC_IR_INTEGER && e->type.kind != XDC_IR_POINTER) return 0;
    switch (e->op) {
        case XDC_IR_CONSTANT: return ~e->immediate & mask;
        case XDC_IR_ZEXT: return (ast_zero_bits(p, e->inputs[0], depth + 1) | ~xdc_pc_width_mask(p->ast.expressions[e->inputs[0]].type.bits)) & mask;
        case XDC_IR_AND: return (ast_zero_bits(p, e->inputs[0], depth + 1) | ast_zero_bits(p, e->inputs[1], depth + 1)) & mask;
        case XDC_IR_OR: return ast_zero_bits(p, e->inputs[0], depth + 1) & ast_zero_bits(p, e->inputs[1], depth + 1);
        case XDC_IR_TRUNC:
        case XDC_IR_COPY: return ast_zero_bits(p, e->inputs[0], depth + 1) & mask;
        case XDC_IR_LSHR: {
            const xdc_ast_expression *c = p->ast.expressions + e->inputs[1];
            if (c->op != XDC_IR_CONSTANT || c->immediate >= e->type.bits) return 0;
            unsigned k = (unsigned)c->immediate;
            return ((ast_zero_bits(p, e->inputs[0], depth + 1) >> k) | ~(mask >> k)) & mask;
        }
        case XDC_IR_EXTRACT: return (ast_zero_bits(p, e->inputs[0], depth + 1) >> e->immediate) & mask;
        case XDC_IR_INSERT: {
            unsigned field = p->ast.expressions[e->inputs[1]].type.bits, at = (unsigned)e->immediate;
            if (e->input_count != 2 || at + field > e->type.bits) return 0;
            uint64_t inside = xdc_pc_width_mask(field) << at;
            return ((ast_zero_bits(p, e->inputs[0], depth + 1) & ~inside) | ((ast_zero_bits(p, e->inputs[1], depth + 1) << at) & inside)) & mask;
        }
        case XDC_IR_EQ:
        case XDC_IR_NE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
        case XDC_IR_ULT:
        case XDC_IR_ULE: return mask & ~UINT64_C(1);
        case XDC_IR_SHL:
        case XDC_IR_MUL: {
            const xdc_ast_expression *c = p->ast.expressions + e->inputs[1];
            uint64_t k = c->immediate;
            unsigned amount = 0;
            if (c->op != XDC_IR_CONSTANT) return 0;
            if (e->op == XDC_IR_MUL) {
                if (!k || (k & (k - 1))) return 0;
                while (!((k >> amount) & 1)) amount++;
            } else amount = (unsigned)k;
            if (amount >= e->type.bits) return 0;
            return ((ast_zero_bits(p, e->inputs[0], depth + 1) << amount) | ((UINT64_C(1) << amount) - 1)) & mask;
        }
        case XDC_IR_ADD: {
            /* A sum of operands that are zero above bit h stays zero above h+1. */
            uint64_t zx = ast_zero_bits(p, e->inputs[0], depth + 1), zy = ast_zero_bits(p, e->inputs[1], depth + 1), live = ~(zx & zy) & mask;
            if (!live) return mask;
            unsigned h = 63;
            while (h && !((live >> h) & 1)) h--;
            uint64_t above = h >= 63 ? 0 : mask & ~xdc_pc_width_mask(h + 2);
            /* Disjoint operands add without carries. */
            if (!(~zx & ~zy & mask)) return zx & zy & mask;
            return above;
        }
        default: return 0;
    }
}
/* Expression for bits [offset,offset+bits) of an integer AST value, when it
 * is an exact operand of an OR/shift/extension/mask composition. */
static xdc_ast_id ast_slice(source_printer *p, xdc_ast_id id, unsigned offset, unsigned bits, unsigned depth)
{
    if (id >= p->ast.count || depth > 32) return XDC_IR_NONE;
    const xdc_ast_expression e = p->ast.expressions[id];
    uint64_t range = xdc_pc_width_mask(bits) << offset;
    if (e.type.kind != XDC_IR_INTEGER || offset + bits > e.type.bits) return XDC_IR_NONE;
    if (e.op == XDC_IR_CONSTANT) return xdc_ast_literal(&p->ast, (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false}, (e.immediate >> offset) & xdc_pc_width_mask(bits));
    if (!offset && bits == e.type.bits) return id;
    if ((ast_zero_bits(p, id, 0) & range) == range) return xdc_ast_literal(&p->ast, integer_type(bits, false), 0);
    if (p->slice_narrow && !offset && (e.op == XDC_IR_TRUNC || e.op == XDC_IR_COPY) && e.input_count == 1) return ast_slice(p, e.inputs[0], 0, bits, depth + 1);
    if (p->slice_narrow && e.op == XDC_IR_ADD && e.input_count == 2) {
        /* Disjoint operands: the field comes from one of them. */
        uint64_t left = ast_zero_bits(p, e.inputs[0], 0), right = ast_zero_bits(p, e.inputs[1], 0), mask = xdc_pc_width_mask(e.type.bits);
        if (!(~left & ~right & mask)) {
            if ((left & range) == range) return ast_slice(p, e.inputs[1], offset, bits, depth + 1);
            if ((right & range) == range) return ast_slice(p, e.inputs[0], offset, bits, depth + 1);
        }
    }
    if (p->slice_narrow) {
        /* Bitfield assignment: a reload of the stored storage reads the field. */
        xdc_ast_id address;
        unsigned shift = 0, width = 0;
        xdc_ir_id materialized;
        if (p->slice_load_address != XDC_IR_NONE && loaded_bits(p, id, &address, &shift, &width, &materialized, 0) && same_address_ast(p, address, p->slice_load_address))
            return make_extract(p, id, offset, bits);
        /* Low bits of arithmetic: computed at the storage width (Ghidra). */
        /* Operands clear below the field add without carries into it. */
        uint64_t below = xdc_pc_width_mask(offset);
        bool aligned = offset && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB) && e.input_count == 2 && (ast_zero_bits(p, e.inputs[0], 0) & below) == below &&
                       (ast_zero_bits(p, e.inputs[1], 0) & below) == below;
        if ((!offset || aligned) && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL) && e.input_count == 2) {
            xdc_ir_type narrow = integer_type(p->slice_narrow, p->slice_signed);
            xdc_ast_id x = ast_slice(p, e.inputs[0], offset, bits, depth + 1), y = ast_slice(p, e.inputs[1], offset, bits, depth + 1);
            if (x == XDC_IR_NONE || y == XDC_IR_NONE) return XDC_IR_NONE;
            if (p->ast.expressions[x].type.bits != p->slice_narrow) x = xdc_ast_narrow_cast(p, x, narrow);
            if (p->ast.expressions[y].type.bits != p->slice_narrow) y = xdc_ast_narrow_cast(p, y, narrow);
            /* Constants print as plain numbers, last in commutative forms. */
            xdc_ir_type number = integer_type(p->slice_narrow, false);
            if (p->ast.expressions[x].op == XDC_IR_CONSTANT) x = xdc_ast_literal(&p->ast, number, p->ast.expressions[x].immediate);
            if (p->ast.expressions[y].op == XDC_IR_CONSTANT) y = xdc_ast_literal(&p->ast, number, p->ast.expressions[y].immediate);
            if (e.op != XDC_IR_SUB && p->ast.expressions[x].op == XDC_IR_CONSTANT && p->ast.expressions[y].op != XDC_IR_CONSTANT) {
                xdc_ast_id t = x;
                x = y;
                y = t;
            }
            bool literal_operand = p->ast.expressions[x].op == XDC_IR_CONSTANT || p->ast.expressions[y].op == XDC_IR_CONSTANT;
            return xdc_ast_binary(&p->ast, e.op, literal_operand ? number : narrow, x, y);
        }
        /* An assignment to a narrower bitfield truncates implicitly. */
        if (!offset && e.op != XDC_IR_OR && e.op != XDC_IR_AND && e.op != XDC_IR_SHL && e.op != XDC_IR_MUL) return id;
    }
    switch (e.op) {
        case XDC_IR_OR: {
            uint64_t left = ast_zero_bits(p, e.inputs[0], 0), right = ast_zero_bits(p, e.inputs[1], 0);
            if ((left & range) == range) return ast_slice(p, e.inputs[1], offset, bits, depth + 1);
            if ((right & range) == range) return ast_slice(p, e.inputs[0], offset, bits, depth + 1);
            return XDC_IR_NONE;
        }
        case XDC_IR_SHL:
        case XDC_IR_MUL: {
            const xdc_ast_expression *c = p->ast.expressions + e.inputs[1];
            uint64_t k = c->immediate;
            unsigned amount = 0;
            if (c->op != XDC_IR_CONSTANT) return XDC_IR_NONE;
            if (e.op == XDC_IR_MUL) {
                if (!k || (k & (k - 1))) return XDC_IR_NONE;
                while (!((k >> amount) & 1)) amount++;
            } else amount = (unsigned)k;
            if (offset < amount) return (ast_zero_bits(p, id, 0) & range) == range ? xdc_ast_literal(&p->ast, integer_type(bits, false), 0) : XDC_IR_NONE;
            return ast_slice(p, e.inputs[0], offset - amount, bits, depth + 1);
        }
        case XDC_IR_ADD: {
            /* Disjoint operands add like OR. */
            uint64_t left = ast_zero_bits(p, e.inputs[0], 0), right = ast_zero_bits(p, e.inputs[1], 0), mask = xdc_pc_width_mask(e.type.bits);
            if (!(~left & ~right & mask)) {
                if ((left & range) == range) return ast_slice(p, e.inputs[1], offset, bits, depth + 1);
                if ((right & range) == range) return ast_slice(p, e.inputs[0], offset, bits, depth + 1);
            }
            return XDC_IR_NONE;
        }
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT: {
            unsigned inner = p->ast.expressions[e.inputs[0]].type.bits;
            if (offset + bits <= inner) return ast_slice(p, e.inputs[0], offset, bits, depth + 1);
            return XDC_IR_NONE;
        }
        case XDC_IR_TRUNC:
        case XDC_IR_COPY: return ast_slice(p, e.inputs[0], offset, bits, depth + 1);
        case XDC_IR_INSERT: {
            /* Bits inside the inserted field come from it; others from the base. */
            unsigned field = p->ast.expressions[e.inputs[1]].type.bits, at = (unsigned)e.immediate;
            if (offset >= at && offset + bits <= at + field) return ast_slice(p, e.inputs[1], offset - at, bits, depth + 1);
            if (offset + bits <= at || offset >= at + field) return ast_slice(p, e.inputs[0], offset, bits, depth + 1);
            return XDC_IR_NONE;
        }
        case XDC_IR_AND: {
            for (unsigned side = 0; side < 2; side++) {
                const xdc_ast_expression *c = p->ast.expressions + e.inputs[side];
                if (c->op == XDC_IR_CONSTANT && (c->immediate & range) == range) return ast_slice(p, e.inputs[side ^ 1], offset, bits, depth + 1);
            }
            return XDC_IR_NONE;
        }
        default: return XDC_IR_NONE;
    }
}
/* A load read only by this store, with no write between them (same memory
 * state), may be re-read at the store: the split reads each member there. */
static bool split_inline_load(const source_printer *p, xdc_ir_id load, xdc_ir_id store)
{
    const xdc_ir_graph *g = p->graph;
    if (xdc_ir_resolve(g, g->nodes[load].inputs[0]) != xdc_ir_resolve(g, g->nodes[store].inputs[0]) || p->materialized[load]) return false;
    /* Carrier chain from the stored value down to the load. */
    xdc_ir_id chain[8];
    unsigned count = 0;
    xdc_ir_id v = xdc_ir_resolve(g, g->nodes[store].inputs[2]);
    while (v != load && count < 8 && v < g->node_count && g->nodes[v].input_count == 1 && !p->materialized[v]) {
        chain[count++] = v;
        v = xdc_ir_resolve(g, g->nodes[v].inputs[0]);
    }
    if (v != load) return false;
    chain[count++] = load;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
        bool internal = i == store;
        for (unsigned c = 0; c < count; c++)
            if (chain[c] == i) internal = true;
        /* Unrendered register-state joins are not observations. */
        if (internal || (n->op == XDC_IR_PHI && (!p->needed[i] || xdc_ir_resolve(g, (xdc_ir_id)i) != i))) continue;
        for (size_t k = 0; k < n->input_count; k++)
            for (unsigned c = 0; c < count; c++)
                if (xdc_ir_resolve(g, n->inputs[k]) == chain[c]) return false;
    }
    return true;
}
/* Character element width of a pointer-typed AST atom (0 if not char-like). */
static unsigned char_pointee(const source_printer *p, xdc_ast_id atom)
{
    const xdc_ast_expression *e = p->ast.expressions + atom;
    if (e->source >= p->graph->node_count || (e->op != XDC_AST_LEAF && e->op != XDC_IR_LOAD)) return 0;
    const xdc_source_type_binding *binding = type_binding(p, e->source);
    if (!binding || binding->indirect) return 0;
    const xdc_type_node *pointer = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
    if (!pointer || pointer->kind != XDC_TYPE_POINTER) return 0;
    xdc_type_id element = pointer->element;
    for (unsigned steps = 0; steps < 16; steps++) {
        const xdc_type_node *n = xdc_type_get(p->options->types, element);
        if (!n) return 0;
        if (n->name && !strcmp(n->name, "char")) return 1;
        if (n->name && !strcmp(n->name, "wchar2")) return 2;
        if (n->name && !strcmp(n->name, "wchar4")) return 4;
        if (n->kind != XDC_TYPE_ALIAS) return 0;
        element = n->element;
    }
    return 0;
}
/* Character element width of a type (0 if not char-like). */
static unsigned char_type(const source_printer *p, xdc_type_id id)
{
    for (unsigned steps = 0; steps < 16; steps++) {
        const xdc_type_node *n = xdc_type_get(p->options->types, id);
        if (!n) return 0;
        if (n->name && !strcmp(n->name, "char")) return 1;
        if (n->name && !strcmp(n->name, "wchar2")) return 2;
        if (n->name && !strcmp(n->name, "wchar4")) return 4;
        if (n->kind != XDC_TYPE_ALIAS) return 0;
        id = n->element;
    }
    return 0;
}
typedef struct string_base {
    unsigned kind, element;
    xdc_ast_id pointer;
    size_t object;
    const char *member;
} string_base;
/* Character array within an object type: the whole object (synthesized or
 * array type) or a direct character-array member containing delta. */
static bool char_array(const source_printer *p, xdc_type_id type, uint64_t count, uint64_t delta, uint64_t *start, const char **member, unsigned *element)
{
    const xdc_type_graph *types = p->options->types;
    if (count) {
        *element = char_type(p, type);
        *start = 0;
        *member = NULL;
        return *element != 0;
    }
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, type));
    if (!n) return false;
    if (n->kind == XDC_TYPE_ARRAY) {
        *element = char_type(p, n->element);
        *start = 0;
        *member = NULL;
        return *element != 0;
    }
    if (n->kind != XDC_TYPE_STRUCT) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
        if (!field || field->kind != XDC_TYPE_ARRAY || !field->sized || !f->name || delta < f->offset || delta - f->offset >= field->size) continue;
        *element = char_type(p, field->element);
        *start = f->offset;
        *member = f->name;
        return *element != 0;
    }
    return false;
}
/* Address terms of a store into character storage, with the base removed
 * and the constant made relative to the character array start. */
static bool string_address(source_printer *p, xdc_ir_id store, address_terms *t, string_base *base)
{
    xdc_ast_id address = value_ast(p, p->graph->nodes[store].inputs[1]);
    memset(t, 0, sizeof(*t));
    memset(base, 0, sizeof(*base));
    base->pointer = XDC_IR_NONE;
    if (address == XDC_IR_NONE || !address_collect(p, address, 1, t, 0)) return false;
    for (unsigned i = 0; i < t->count; i++)
        if (t->coef[i] == 1 && p->ast.expressions[t->atom[i]].type.kind == XDC_IR_POINTER) {
            unsigned width = char_pointee(p, t->atom[i]);
            if (width) {
                base->pointer = t->atom[i];
                base->element = width;
                t->coef[i] = 0;
                return true;
            }
        }
    for (unsigned i = 0; i < t->count; i++) {
        const xdc_ast_expression *e = p->ast.expressions + t->atom[i];
        if (t->coef[i] != 1 || e->op != XDC_AST_LEAF || e->source >= p->graph->node_count || !local_stack_base(p, e->source)) continue;
        xdc_ir_id root = xdc_ir_resolve(p->graph, e->source);
        uint64_t mask = xdc_pc_width_mask(p->graph->nodes[root].type.bits);
        for (size_t k = 0; k < p->options->local_count; k++) {
            const xdc_source_local_object *object = p->options->local_objects + k;
            uint64_t delta = ((uint64_t)t->constant - object->offset) & mask, start;
            if (object->type == XDC_TYPE_NONE || xdc_ir_resolve(p->graph, object->base) != root || delta >= object->size ||
                !char_array(p, object->type, object->count, delta, &start, &base->member, &base->element))
                continue;
            base->kind = 1;
            base->object = k;
            t->coef[i] = 0;
            t->constant = (int64_t)(delta - start);
            return true;
        }
    }
    bool variable = false;
    for (unsigned i = 0; i < t->count; i++)
        if (t->coef[i]) variable = true;
    for (size_t k = 0; !variable && k < p->options->global_count; k++) {
        const xdc_source_global_binding *global = p->options->globals + k;
        const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, global->type));
        uint64_t start;
        if (!n || !n->sized || (uint64_t)t->constant < global->address || (uint64_t)t->constant - global->address >= n->size ||
            !char_array(p, global->type, 0, (uint64_t)t->constant - global->address, &start, &base->member, &base->element))
            continue;
        base->kind = 2;
        base->object = k;
        t->constant = (int64_t)((uint64_t)t->constant - global->address - start);
        return true;
    }
    return false;
}
static bool same_base(const string_base *a, const string_base *b)
{
    return a->kind == b->kind && a->element == b->element && a->pointer == b->pointer && a->object == b->object && a->member == b->member;
}
static bool same_terms(const address_terms *a, const address_terms *b)
{
    for (unsigned i = 0; i < a->count; i++)
        if (a->coef[i]) {
            bool found = false;
            for (unsigned j = 0; j < b->count; j++)
                if (b->atom[j] == a->atom[i] && b->coef[j] == a->coef[i]) found = true;
            if (!found) return false;
        }
    for (unsigned j = 0; j < b->count; j++)
        if (b->coef[j]) {
            bool found = false;
            for (unsigned i = 0; i < a->count; i++)
                if (a->atom[i] == b->atom[j] && a->coef[i] == b->coef[j]) found = true;
            if (!found) return false;
        }
    return true;
}
static bool string_text(const string_run *run)
{
    unsigned count = run->length / run->element;
    if (count < 4 || run->length % run->element) return false;
    for (unsigned i = 0; i < count; i++) {
        uint32_t c = 0;
        for (unsigned b = 0; b < run->element; b++) c |= (uint32_t)run->data[i * run->element + b] << (8 * b);
        if (!c) {
            for (unsigned j = i; j < count; j++)
                for (unsigned b = 0; b < run->element; b++)
                    if (run->data[j * run->element + b]) return false;
            return i >= 4 && i + 1 == count;
        }
        if (c < 0x20 && c != '\n' && c != '\t' && c != '\r') return false;
        /* Narrow strings render bytes as Latin-1 (Ghidra); C1 controls are not text. */
        if (c == 0x7f || (c >= 0x80 && c < 0xa0) || (c >= 0xd800 && c < 0xe000)) return false;
        if (c > 0xffff && run->element == 2) return false;
    }
    return true;
}
/* Every observation of value flows, through unmaterialized pure arithmetic,
 * only into the listed statements (unrendered register joins ignored). */
static bool used_only_by(const source_printer *p, xdc_ir_id value, const xdc_ir_id *members, unsigned count, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 8) return false;
    for (size_t q, k = 0; next_reader(p, value, &k, &q);) {
        const xdc_ir_node *u = g->nodes + q;
        if (u->block != XDC_IR_NONE && !g->blocks[u->block].reachable) continue;
        if (u->op == XDC_IR_PHI && (!p->needed[q] || xdc_ir_resolve(g, (xdc_ir_id)q) != q)) continue;
        bool member = false;
        for (unsigned m = 0; m < count; m++)
            if (members[m] == q) member = true;
        if (member) continue;
        if (u->op == XDC_IR_LOAD || u->op == XDC_IR_STORE || u->op == XDC_IR_CALL || u->op == XDC_IR_PHI || fp_operation(u->op) || p->materialized[q] ||
            u->type.kind == XDC_IR_MEMORY || !used_only_by(p, (xdc_ir_id)q, members, count, depth + 1))
            return false;
    }
    return true;
}
/* Bytes [from,to) of a local character run are overwritten on every path
 * after `after` before any call or read can observe them (dead tail). */
static bool string_tail_dead(source_printer *p, const string_run *run, xdc_ir_id after, int64_t from, int64_t to)
{
    const xdc_ir_graph *g = p->graph;
    if (run->kind != 1 || to - from > 64 || to <= from) return false;
    uint32_t stack_blocks[256];
    uint64_t stack_masks[256];
    size_t top = 0;
    size_t work = 0;
    uint64_t full = (to - from) == 64 ? UINT64_MAX : (UINT64_C(1) << (to - from)) - 1;
    unsigned char *seen = calloc(g->block_count, 1);
    if (!seen) return false;
    stack_blocks[top] = g->nodes[after].block;
    stack_masks[top++] = full;
    bool dead = true;
    size_t begin = after + 1;
    bool first = true;
    while (dead && top) {
        uint32_t block = stack_blocks[--top];
        uint64_t live = stack_masks[top];
        if (!first) {
            if (seen[block]) continue;
            seen[block] = 1;
        }
        for (size_t k = first ? begin : 0; k < g->node_count && live && dead; k++) {
            const xdc_ir_node *m = g->nodes + k;
            if (m->block != block || !source_effect(p, k) || ++work > 100000) continue;
            if (m->op == XDC_IR_STORE) {
                address_terms t;
                string_base where;
                if (string_address(p, (xdc_ir_id)k, &t, &where) && where.kind == 1 && where.object == run->object && where.member == run->member) {
                    bool variable = false;
                    for (unsigned a = 0; a < t.count; a++)
                        if (t.coef[a]) variable = true;
                    unsigned bytes = g->nodes[m->inputs[2]].type.bits / 8;
                    for (unsigned b = 0; !variable && b < bytes; b++) {
                        int64_t at = t.constant + b;
                        if (at >= from && at < to) live &= ~(UINT64_C(1) << (at - from));
                    }
                }
                continue;
            }
            dead = false; /* A call or read may observe the bytes. */
        }
        first = false;
        if (!dead || !live) continue;
        const xdc_ir_block *b = g->blocks + block;
        if (b->terminator == XDC_IR_RETURN) continue; /* The local object dies. */
        if (!b->successor_count || top + b->successor_count > 256) {
            dead = false;
            break;
        }
        for (size_t q = 0; q < b->successor_count; q++) {
            stack_blocks[top] = b->successors[q];
            stack_masks[top++] = live;
        }
    }
    free(seen);
    return dead;
}
static bool string_runs(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    free(p->strings);
    p->strings = NULL;
    p->string_count = 0;
    if (!display(p)) return true;
    if (!p->string_store && !(p->string_store = calloc(g->node_count, 1))) return fail(p, "cannot allocate string runs", XDC_IR_NONE);
    memset(p->string_store, 0, g->node_count);
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || p->string_store[i] || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || private_store(p, i)) continue;
        address_terms base;
        string_base where;
        p->block = n->block; /* What is known where the store stands, not behind a loop's exit. */
        p->on_edge = false;
        xdc_ast_id value = value_ast(p, n->inputs[2]);
        if (value == XDC_IR_NONE || p->ast.expressions[value].op != XDC_IR_CONSTANT || !string_address(p, (xdc_ir_id)i, &base, &where)) continue;
        xdc_ast_id pointer = where.pointer;
        unsigned element = where.element;
        if (g->big_endian && element > 1) continue; /* The text is read least significant byte first. */
        string_run run;
        memset(&run, 0, sizeof(run));
        run.pointer = pointer;
        run.element = element;
        run.kind = where.kind;
        run.object = where.object;
        run.member = where.member;
        xdc_ir_id members[32];
        int64_t member_at[32];
        unsigned member_bytes[32];
        unsigned member_count = 0;
        int64_t low = INT64_MAX, high = INT64_MIN;
        unsigned char written[256] = {0};
        int64_t origin = base.constant;
        /* Walk straight-line program order from this store. */
        uint32_t block = n->block;
        size_t k = i;
        bool stop = false;
        while (!stop) {
            for (; k < g->node_count && !stop; k++) {
                const xdc_ir_node *m = g->nodes + k;
                if (m->block != block || (k != i && !source_effect(p, k))) continue;
                address_terms t;
                string_base other;
                xdc_ast_id stored = m->op == XDC_IR_STORE ? value_ast(p, m->inputs[2]) : XDC_IR_NONE;
                if (m->op != XDC_IR_STORE || p->string_store[k] || stored == XDC_IR_NONE || p->ast.expressions[stored].op != XDC_IR_CONSTANT ||
                    !string_address(p, (xdc_ir_id)k, &t, &other) || !same_base(&other, &where) || !same_terms(&t, &base)) {
                    stop = true;
                    break;
                }
                unsigned bytes = g->nodes[m->inputs[2]].type.bits / 8;
                int64_t at = t.constant - origin;
                if (at < -128 || at + bytes > 128 || member_count == 32) {
                    stop = true;
                    break;
                }
                uint64_t data = p->ast.expressions[stored].immediate;
                for (unsigned b = 0; b < bytes; b++) {
                    run.data[at + 128 + b] = (unsigned char)(data >> (8 * (g->big_endian ? bytes - 1 - b : b)));
                    written[at + 128 + b] = 1;
                }
                if (at < low) low = at;
                if (at + (int64_t)bytes > high) high = at + bytes;
                member_at[member_count] = at;
                member_bytes[member_count] = bytes;
                members[member_count++] = (xdc_ir_id)k;
            }
            if (stop) break;
            const xdc_ir_block *b = g->blocks + block;
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1 || g->blocks[b->successors[0]].predecessor_count != 1) break;
            block = b->successors[0];
            k = 0;
        }
        if (!member_count) continue;
        for (int64_t at = low; at < high; at++)
            if (!written[at + 128]) member_count = 0;
        if (!member_count) continue;
        memmove(run.data, run.data + 128 + low, (size_t)(high - low));
        run.length = (unsigned)(high - low);
        run.start = origin + low;
        run.last = members[member_count - 1];
        for (unsigned a = 0; a < base.count && run.atom_count < 8; a++)
            if (base.coef[a]) {
                run.atoms[run.atom_count] = base.atom[a];
                run.coefs[run.atom_count++] = base.coef[a];
            }
        if (run.start % (int64_t)element || run.length % element) continue;
        /* Interior terminators separate strings: each segment ends after
         * its NUL; every segment must be a printable string on its own. */
        string_run segments[16];
        unsigned segment_count = 0;
        bool valid = true;
        for (unsigned at = 0; valid && at < run.length;) {
            unsigned end = at;
            while (end < run.length) {
                uint32_t c = 0;
                for (unsigned b = 0; b < element; b++) c |= (uint32_t)run.data[end + b] << (8 * b);
                end += element;
                if (!c) break;
            }
            if (segment_count == 16) {
                valid = false;
                break;
            }
            string_run *segment = segments + segment_count;
            *segment = run;
            memcpy(segment->data, run.data + at, end - at);
            segment->length = end - at;
            segment->start = run.start + at;
            if (!string_text(segment)) {
                /* A non-string tail stays as ordinary stores when it is made
                 * of whole member stores disjoint from the string prefix. */
                int64_t cut = low + at;
                bool clean = segment_count > 0;
                unsigned kept = 0;
                for (unsigned m = 0; clean && m < member_count; m++) {
                    bool before = member_at[m] + (int64_t)member_bytes[m] <= cut, after = member_at[m] >= cut;
                    if (!before && !after) clean = false;
                    else if (before) {
                        members[kept] = members[m];
                        member_at[kept] = member_at[m];
                        member_bytes[kept++] = member_bytes[m];
                    }
                }
                if (!clean) {
                    valid = false;
                    break;
                }
                member_count = kept;
                run.last = members[member_count - 1];
                for (unsigned q = 0; q < segment_count; q++) segments[q].last = run.last;
                break;
            }
            segment_count++;
            at = end;
        }
        if (!valid || !segment_count) continue;
        /* A terminator overwritten on every path before any observation is
         * a dead tail; Ghidra omits it from the copied length. */
        string_run *tail = segments + segment_count - 1;
        if (tail->length > tail->element * 4) {
            uint32_t c = 0;
            for (unsigned b = 0; b < element; b++) c |= (uint32_t)tail->data[tail->length - element + b] << (8 * b);
            if (!c && string_tail_dead(p, tail, members[member_count - 1], tail->start + tail->length - element, tail->start + tail->length)) tail->length -= element;
        }
        string_run *grown = realloc(p->strings, (p->string_count + segment_count) * sizeof(*grown));
        if (!grown) return fail(p, "cannot allocate string runs", (xdc_ir_id)i);
        p->strings = grown;
        for (unsigned g2 = 0; g2 < segment_count; g2++) p->strings[p->string_count++] = segments[g2];
        for (unsigned m = 0; m < member_count; m++) p->string_store[members[m]] = 1;
        p->string_store[run.last] = 2;
        /* A pointer read only by this run is rendered inside the call. */
        xdc_ir_id source = pointer != XDC_IR_NONE ? p->ast.expressions[pointer].source : XDC_IR_NONE;
        if (source < g->node_count && g->nodes[source].op == XDC_IR_LOAD && !p->materialized[source] && used_only_by(p, source, members, member_count, 0))
            p->inline_load[source] = 1;
    }
    return true;
}
static bool print_string_literal(source_printer *p, const string_run *run)
{
    unsigned count = run->length / run->element;
    if (run->element > 1 && !xdc_append(&p->text, "L")) return false;
    if (!xdc_append(&p->text, "\"")) return false;
    for (unsigned i = 0; i < count; i++) {
        uint32_t c = 0;
        for (unsigned b = 0; b < run->element; b++) c |= (uint32_t)run->data[i * run->element + b] << (8 * b);
        if (!c) break;
        bool ok;
        switch (c) {
            case '\n': ok = xdc_append(&p->text, "\\n"); break;
            case '\t': ok = xdc_append(&p->text, "\\t"); break;
            case '\r': ok = xdc_append(&p->text, "\\r"); break;
            case '"': ok = xdc_append(&p->text, "\\\""); break;
            case '\\': ok = xdc_append(&p->text, "\\\\"); break;
            default:
                if (c < 0x80) {
                    char one[2] = {(char)c, 0};
                    ok = xdc_append(&p->text, one);
                } else if (c < 0x800) ok = xdc_printf(&p->text, "%c%c", (char)(0xc0 | (c >> 6)), (char)(0x80 | (c & 63)));
                else if (c < 0x10000) ok = xdc_printf(&p->text, "%c%c%c", (char)(0xe0 | (c >> 12)), (char)(0x80 | ((c >> 6) & 63)), (char)(0x80 | (c & 63)));
                else
                    ok = xdc_printf(&p->text, "%c%c%c%c", (char)(0xf0 | (c >> 18)), (char)(0x80 | ((c >> 12) & 63)), (char)(0x80 | ((c >> 6) & 63)),
                                    (char)(0x80 | (c & 63)));
        }
        if (!ok) return false;
    }
    return xdc_append(&p->text, "\"");
}
static bool small_count(source_printer *p, uint64_t value)
{
    return value <= 10 ? xdc_printf(&p->text, "%" PRIu64, value) : xdc_printf(&p->text, "0x%" PRIx64, value);
}
static bool string_statement(source_printer *p, const string_run *run, unsigned level)
{
    const char *name = run->element == 1 ? "builtin_strncpy" : run->element == 4 ? "builtin_wcsncpy" : "builtin_memcpy";
    if (!indent(p, level) || !xdc_printf(&p->text, "%s(", name)) return false;
    if (run->kind == 0 && !expression(p, run->pointer, 10, p->ast.expressions[run->pointer].type, 0)) return false;
    if (run->kind) {
        const char *object = run->kind == 1 ? p->options->local_objects[run->object].name : p->options->globals[run->object].name;
        if (run->kind == 1 && run->object < 64) p->used_locals |= UINT64_C(1) << run->object;
        if (run->kind == 2 && run->object < 64) p->used_globals |= UINT64_C(1) << run->object;
        if (!source_identity(p, object) || (run->member && (!xdc_append(&p->text, ".") || !source_identity(p, run->member)))) return false;
    }
    for (unsigned i = 0; i < run->atom_count; i++) {
        int64_t coef = run->coefs[i];
        if (coef % (int64_t)run->element) return fail(p, "string address term is not an element multiple", XDC_IR_NONE);
        coef /= (int64_t)run->element;
        if (!xdc_append(&p->text, " + ") || !expression(p, run->atoms[i], 11, p->ast.expressions[run->atoms[i]].type, 0)) return false;
        if (coef != 1 && !xdc_printf(&p->text, " * %" PRId64, coef)) return false;
    }
    int64_t index = run->start / (int64_t)run->element;
    if (index > 0 && (!xdc_append(&p->text, " + ") || !small_count(p, (uint64_t)index))) return false;
    if (index < 0 && (!xdc_append(&p->text, " + -") || !small_count(p, (uint64_t)-index))) return false;
    uint64_t count = run->element == 2 ? run->length : run->length / run->element;
    return xdc_append(&p->text, ",") && print_string_literal(p, run) && xdc_append(&p->text, ",") && small_count(p, count) && xdc_append(&p->text, ");\n");
}
static unsigned piece_shift(const source_printer *p, const split_piece *piece, unsigned bits);
static bool split_plans(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    free(p->splits);
    p->splits = NULL;
    p->split_count = 0;
    if (!display(p)) return true;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || private_store(p, i) || (p->string_store && p->string_store[i]))
            continue;
        xdc_ir_id value = xdc_ir_resolve(g, n->inputs[2]);
        unsigned bits = g->nodes[value].type.bits;
        if (bits < 16 || bits > 64 || bits % 8 || g->nodes[value].type.kind == XDC_IR_FLOAT) continue;
        p->block = n->block; /* As in string_runs(). */
        p->on_edge = false;
        /* Value-preserving register carriers of the loaded value. */
        for (unsigned steps = 0; steps < 4; steps++) {
            const xdc_ir_node *v = g->nodes + value;
            if (v->op == XDC_IR_COPY && v->input_count == 1) value = xdc_ir_resolve(g, v->inputs[0]);
            else if ((v->op == XDC_IR_TRUNC || (v->op == XDC_IR_EXTRACT && !v->immediate)) && v->input_count == 1) {
                const xdc_ir_node *w = g->nodes + xdc_ir_resolve(g, v->inputs[0]);
                if ((w->op == XDC_IR_ZEXT || w->op == XDC_IR_SEXT) && w->input_count == 1 && g->nodes[xdc_ir_resolve(g, w->inputs[0])].type.bits == bits)
                    value = xdc_ir_resolve(g, w->inputs[0]);
                else break;
            } else break;
        }
        xdc_ast_id address = value_ast(p, n->inputs[1]);
        xdc_ir_type whole;
        if (address == XDC_IR_NONE || member_scalar(p, address, bits, &whole)) continue;
        split_plan plan;
        memset(&plan, 0, sizeof(plan));
        plan.store = (xdc_ir_id)i;
        plan.source = XDC_IR_NONE;
        for (unsigned k = 0; k < 8; k++) plan.values[k] = XDC_IR_NONE;
        plan.count = member_pieces(p, address, bits / 8, plan.pieces);
        if (plan.count < 2) continue;
        xdc_ast_id stored = value_ast(p, value);
        if (stored < p->ast.count && p->ast.expressions[stored].op == XDC_IR_CONSTANT) {
        } else if (g->nodes[value].op == XDC_IR_LOAD && (!p->needed[value] || p->inline_load[value] || split_inline_load(p, value, (xdc_ir_id)i))) {
            split_piece source[8];
            xdc_ast_id from = value_ast(p, g->nodes[value].inputs[1]);
            if (from == XDC_IR_NONE || member_pieces(p, from, bits / 8, source) != plan.count) continue;
            bool same = true;
            for (unsigned k = 0; k < plan.count; k++)
                if (source[k].offset != plan.pieces[k].offset || source[k].bits != plan.pieces[k].bits) same = false;
            if (!same) continue;
            plan.source = from;
            plan.inlined = value;
            for (unsigned k = 0; k < plan.count; k++) plan.pieces[k].type = source[k].type;
            /* A local object cannot overlap a distinct local object, nor
             * storage reached through an incoming parameter pointer (the C
             * object did not exist when that argument was formed). */
            uint64_t delta;
            size_t to = local_address(p, address, &delta), src = local_address(p, from, &delta);
            xdc_ast_id base;
            int64_t offset;
            plan.disjoint = to != SIZE_MAX &&
                            (src != SIZE_MAX ? src != to
                                             : pointer_offset(p, from, &base, &offset, 0) && p->ast.expressions[base].op == XDC_AST_LEAF &&
                                                   p->ast.expressions[base].source < g->node_count && g->nodes[p->ast.expressions[base].source].op == XDC_IR_PARAMETER);
        } else {
            bool sliced = true;
            for (unsigned k = 0; sliced && k < plan.count; k++) {
                plan.values[k] = ast_slice(p, stored, piece_shift(p, plan.pieces + k, bits), plan.pieces[k].bits, 0);
                sliced = plan.values[k] != XDC_IR_NONE;
            }
            if (!sliced) continue;
        }
        split_plan *grown = realloc(p->splits, (p->split_count + 1) * sizeof(*grown));
        if (!grown) return fail(p, "cannot allocate split store plans", (xdc_ir_id)i);
        p->splits = grown;
        p->splits[p->split_count++] = plan;
        if (plan.source != XDC_IR_NONE) p->inline_load[plan.inlined] = 1;
        split_plan *stored_plan = p->splits + p->split_count - 1;
        if (stored_plan->source != XDC_IR_NONE && !stored_plan->disjoint)
            for (unsigned k = 1; k < stored_plan->count; k++)
                if (!split_temp_name(p, stored_plan->pieces[k].type, stored_plan->temps[k])) return false;
    }
    return true;
}
static const split_plan *store_split(const source_printer *p, xdc_ir_id store)
{
    for (size_t i = 0; i < p->split_count; i++)
        if (p->splits[i].store == store) return p->splits + i;
    return NULL;
}
/* Where the bits of a member are in a stored value of `bits`. */
static unsigned piece_shift(const source_printer *p, const split_piece *piece, unsigned bits)
{
    const unsigned at = (unsigned)piece->offset * 8;
    return p->graph->big_endian ? bits - at - piece->bits : at;
}
static bool split_store(source_printer *p, const split_plan *plan, unsigned level)
{
    const xdc_ir_node *n = p->graph->nodes + plan->store;
    xdc_ast_id address = value_ast(p, n->inputs[1]);
    bool temps = plan->source != XDC_IR_NONE && !plan->disjoint;
    if (temps)
        for (unsigned k = 1; k < plan->count; k++) {
            const split_piece *piece = plan->pieces + k;
            if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", plan->temps[k]) || !lvalue(p, address_plus(p, plan->source, piece->offset), piece->type, 0) ||
                !xdc_append(&p->text, ";\n"))
                return false;
        }
    uint64_t constant = 0;
    if (plan->source == XDC_IR_NONE) constant = p->ast.expressions[value_ast(p, xdc_ir_resolve(p->graph, n->inputs[2]))].immediate;
    for (unsigned k = 0; k < plan->count; k++) {
        const split_piece *piece = plan->pieces + k;
        if (!indent(p, level) || !lvalue(p, address_plus(p, address, piece->offset), piece->type, 0) || !xdc_append(&p->text, " = ")) return false;
        bool ok;
        if (plan->values[0] != XDC_IR_NONE && plan->source == XDC_IR_NONE && plan->values[k] != XDC_IR_NONE) ok = expression(p, plan->values[k], 0, piece->type, 0);
        else if (plan->source == XDC_IR_NONE) {
            uint64_t slice = (constant >> piece_shift(p, piece, p->graph->nodes[n->inputs[2]].type.bits)) & xdc_pc_width_mask(piece->bits);
            ok = expression(p, xdc_ast_literal(&p->ast, piece->type, slice), 0, piece->type, 0);
        } else if (k && temps) ok = xdc_append(&p->text, plan->temps[k]);
        else ok = lvalue(p, address_plus(p, plan->source, piece->offset), piece->type, 0);
        if (!ok || !xdc_append(&p->text, ";\n")) return false;
    }
    return true;
}
/* Half of a 64-bit value, which is printed with its own type. */
static bool printed_half(const source_printer *p, const xdc_ast_expression *e)
{
    return display(p) && p->options->exact_negation && e->op == XDC_IR_EXTRACT && e->type.bits == 32 && p->ast.expressions[e->inputs[0]].type.bits > 32;
}
static bool cast_expression(source_printer *p, xdc_ast_id id, xdc_ir_type t, unsigned depth)
{
    if (t.kind == XDC_IR_INTEGER && t.bits == 32 && !t.is_signed && printed_half(p, p->ast.expressions + id)) return expression(p, id, 12, t, depth + 1);
    if (display(p)) {
        if (!xdc_append(&p->text, "(") || !type(p, t) || !xdc_append(&p->text, ")")) return false;
        p->under_cast = t.kind == XDC_IR_INTEGER ? t.bits : 0;
        return expression(p, id, 12, t, depth + 1);
    }
    return xdc_append(&p->text, "(") && type(p, t) && xdc_append(&p->text, ")(") && expression(p, id, 0, t, depth + 1) && xdc_append(&p->text, ")");
}
static size_t padded_formal_read(source_printer *p, xdc_ast_id load, unsigned bits);
static xdc_ir_id held_variable(const source_printer *p, xdc_ir_id source);
/* The value in exactly this view, whatever type its own text has. */
static bool exact_cast(source_printer *p, xdc_ast_id id, xdc_ir_type t, unsigned depth)
{
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_IR_TRUNC && e->type.bits == t.bits && t.bits > 1 && p->ast.expressions[e->inputs[0]].type.kind == XDC_IR_INTEGER &&
        padded_formal_read(p, e->inputs[0], t.bits) == SIZE_MAX) {
        const xdc_ast_expression *from = p->ast.expressions + e->inputs[0];
        const xdc_ir_id held = from->op == XDC_AST_LEAF ? held_variable(p, from->source) : XDC_IR_NONE;
        if (held == XDC_IR_NONE || p->locals[held].bits >= t.bits) id = e->inputs[0];
    }
    return cast_expression(p, id, t, depth);
}
/* Whether the text of this operand has the type declared_expression_type
 * tells: it names a variable or an object. C computes in int at least, and
 * the cast a narrowing is printed with is not known here. */
/* A read that is printed as the value a folded store wrote has the type of that
 * value, not of the slot: false when `id` is none, or a constant, which is
 * spelled in the view asked for. */
static bool forwarded_value(source_printer *p, xdc_ast_id id, xdc_ast_id *value)
{
    if (!p->options->exact_negation || !p->load_forward || id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if ((e->op != XDC_IR_LOAD && e->op != XDC_AST_LEAF) || e->source >= p->graph->node_count || p->load_forward[e->source] == XDC_IR_NONE) return false;
    const xdc_ir_node *folded = p->graph->nodes + p->load_forward[e->source];
    const uint32_t block = p->block;
    const bool on_edge = p->on_edge;
    p->block = folded->block;
    p->on_edge = false;
    *value = value_ast(p, folded->inputs[2]);
    p->block = block;
    p->on_edge = on_edge;
    return *value != XDC_IR_NONE && *value != id && p->ast.expressions[*value].op != XDC_IR_CONSTANT;
}
static bool stated_type(source_printer *p, xdc_ast_id id)
{
    xdc_ast_id value;
    for (unsigned i = 0; i < 16 && forwarded_value(p, id, &value); i++) id = value;
    while (id < p->ast.count && p->ast.expressions[id].op == XDC_IR_COPY) id = p->ast.expressions[id].inputs[0];
    if (id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    return e->op == XDC_AST_LEAF || e->op == XDC_IR_LOAD || e->op == XDC_IR_SEXT || e->op == XDC_IR_ZEXT || (e->type.bits >= 32 && e->op != XDC_IR_TRUNC);
}
static bool bit_pattern(source_printer *p, xdc_ast_id id, unsigned bits, unsigned depth)
{
    bool saved = p->bitvector_arithmetic;
    p->bitvector_arithmetic = true;
    bool ok = xdc_append(&p->text, "((uint64_t)(") && expression(p, id, 0, p->ast.expressions[id].type, depth + 1) &&
              xdc_printf(&p->text, ") & UINT64_C(0x%" PRIx64 "))", xdc_pc_width_mask(bits));
    p->bitvector_arithmetic = saved;
    return ok;
}
/* The display variable a value is held in: a PHI's own variable, or the one a
 * latch update merged into it is stored in. None when the value has no
 * variable of its own. */
static xdc_ir_id held_variable(const source_printer *p, xdc_ir_id source)
{
    if (source >= p->graph->node_count) return XDC_IR_NONE;
    if (p->graph->nodes[source].op != XDC_IR_PHI && p->merged && p->merged[source] != XDC_IR_NONE) source = p->merged[source];
    return source < p->graph->node_count && p->graph->nodes[source].op == XDC_IR_PHI ? source : XDC_IR_NONE;
}
/* DISPLAY: the pointer view of a PHI variable, or of a latch update merged
 * into one (it is stored in that variable). */
static bool pointer_variable(const source_printer *p, xdc_ast_id id, xdc_ir_type *out)
{
    if (!display(p) || id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op != XDC_AST_LEAF || e->source >= p->graph->node_count) return false;
    xdc_ir_id v = e->source;
    if (p->graph->nodes[v].op != XDC_IR_PHI && p->merged && p->merged[v] != XDC_IR_NONE) v = p->merged[v];
    bool variable = p->graph->nodes[v].op == XDC_IR_PHI || (p->explicit_value && p->explicit_value[v]);
    if (!variable || p->locals[v].kind != XDC_IR_POINTER || p->locals[v].bits != e->type.bits) return false;
    *out = p->locals[v];
    return true;
}
/* A read of a narrow stack formal through its padded 8-byte slot, truncated
 * to the formal's width (GCC loads a short argument as 32 bits): the formal.
 * Returns the local index or SIZE_MAX. */
static size_t padded_formal_read(source_printer *p, xdc_ast_id load, unsigned bits)
{
    if (!display(p) || load >= p->ast.count) return SIZE_MAX;
    const xdc_ast_expression *e = p->ast.expressions + load;
    if (e->op != XDC_IR_LOAD || !e->input_count || e->type.bits <= bits) return SIZE_MAX;
    uint64_t delta;
    size_t local = local_address(p, e->inputs[0], &delta);
    if (local == SIZE_MAX || delta || p->options->local_objects[local].size * 8 != bits) return SIZE_MAX;
    for (size_t k = 0; k < p->options->stack_parameter_count; k++)
        if (p->options->stack_parameters[k] == local) return local;
    return SIZE_MAX;
}
/* DISPLAY: the declared source pointer type an expression reads as a whole
 * object. The flattened graph view cannot spell a pointer whose pointee is
 * not an integer (it degenerates to "void *"), so the declarator comes from
 * the source type graph. Whole objects and bound values only. */
static bool declared_pointer_type(source_printer *p, xdc_ast_id id, xdc_type_id *out)
{
    if (!display(p) || !p->options->types || id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    xdc_type_id type = XDC_TYPE_NONE;
    if (e->op == XDC_IR_LOAD && e->input_count) {
        uint64_t delta;
        size_t local = local_address(p, e->inputs[0], &delta);
        if (local != SIZE_MAX && !delta && !p->options->local_objects[local].count) type = p->options->local_objects[local].type;
    } else if (e->op == XDC_AST_LEAF && e->source < p->graph->node_count) {
        const xdc_source_value_binding *named = named_value(p, e->source, NULL);
        const xdc_source_type_binding *binding = type_binding(p, e->source);
        if (named) type = named->type;
        else if (binding && !binding->indirect) type = binding->type;
    }
    if (type == XDC_TYPE_NONE) return false;
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, type));
    if (!n || n->kind != XDC_TYPE_POINTER || n->relative || !n->sized || n->size * 8 != e->type.bits) return false;
    *out = type;
    return true;
}
/* A variable that is kept in a stack parameter is declared by that. */
static void formal_sign(source_printer *p, xdc_ir_id load, xdc_ir_type *out)
{
    if (!p->options->exact_negation || load >= p->graph->node_count || p->graph->nodes[load].op != XDC_IR_LOAD || out->kind != XDC_IR_INTEGER) return;
    const uint32_t block = p->block;
    const bool on_edge = p->on_edge;
    uint64_t delta;
    p->block = p->graph->nodes[load].block;
    p->on_edge = false;
    const size_t local = local_address(p, value_ast(p, p->graph->nodes[load].inputs[1]), &delta);
    p->block = block;
    p->on_edge = on_edge;
    for (size_t k = 0; local != SIZE_MAX && !delta && k < p->options->stack_parameter_count; k++) {
        const xdc_source_local_object *o = p->options->local_objects + local;
        const xdc_type_node *t = o->type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, o->type));
        if (p->options->stack_parameters[k] == local && (!t || t->kind == XDC_TYPE_INTEGER)) out->is_signed = t ? t->is_signed : local_scalar(p, local).is_signed;
    }
}
static bool declared_expression_type(source_printer *p, xdc_ast_id id, xdc_ir_type *out, unsigned depth)
{
    if (id >= p->ast.count || depth > 512) return false;
    xdc_ast_id value;
    if (forwarded_value(p, id, &value)) return declared_expression_type(p, value, out, depth + 1);
    const xdc_ast_expression *e = p->ast.expressions + id;
    *out = e->type;
    if (display(p)) {
        aggregate_bits projection;
        member_path path = {0};
        if (parameter_projection(p, id, &projection, &path)) {
            *out = path.scalar;
            return true;
        }
    }
    if (e->op == XDC_AST_LEAF) {
        xdc_ir_id variable = held_variable(p, e->source);
        if (variable != XDC_IR_NONE) {
            *out = p->locals[variable];
            formal_sign(p, p->coalesced ? p->coalesced[variable] : XDC_IR_NONE, out);
        }
        /* A call's result kept in a variable has the type that was declared. */
        else if (p->options->exact_negation && e->source < p->graph->node_count &&
                 (p->graph->nodes[e->source].op == XDC_IR_CALL || (p->graph->nodes[e->source].op == XDC_IR_LOAD && !p->inline_load[e->source]) || (p->explicit_value && p->explicit_value[e->source]))) {
            const xdc_ir_type declared = node_type(p, e->source);
            if (declared.kind == XDC_IR_INTEGER && declared.bits == e->type.bits) *out = declared;
        }
        pointer_variable(p, id, out);
        return true;
    }
    if (e->op == XDC_IR_COPY) return declared_expression_type(p, e->inputs[0], out, depth + 1);
    if (e->op == XDC_IR_TRUNC) {
        const xdc_ast_expression *from = p->ast.expressions + e->inputs[0];
        size_t formal = padded_formal_read(p, e->inputs[0], e->type.bits);
        if (formal != SIZE_MAX) {
            const xdc_source_local_object *o = p->options->local_objects + formal;
            const xdc_type_node *t = o->type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, o->type));
            *out = t && t->kind == XDC_TYPE_INTEGER ? integer_type(e->type.bits, t->is_signed) : local_scalar(p, formal);
            return true;
        }
        xdc_ir_id variable = from->op == XDC_AST_LEAF ? held_variable(p, from->source) : XDC_IR_NONE;
        if (variable != XDC_IR_NONE && p->locals[variable].bits <= e->type.bits) *out = p->locals[variable];
        else out->is_signed = false;
        return true;
    }
    if (e->op == XDC_IR_ZEXT || e->op == XDC_AST_UDIV || e->op == XDC_AST_UREM || e->op == XDC_AST_BYTESWAP) {
        out->is_signed = false;
        return true;
    }
    if (e->op == XDC_IR_SEXT) {
        out->is_signed = true;
        return true;
    }
    if (e->op == XDC_IR_LOAD) {
        /* A read kept in a variable has the type that was declared for it. */
        if (p->options->exact_negation && e->source < p->graph->node_count && p->graph->nodes[e->source].op == XDC_IR_LOAD && p->needed[e->source] && !p->inline_load[e->source]) {
            const xdc_ir_type declared = node_type(p, e->source);
            if (declared.kind == XDC_IR_INTEGER && declared.bits == e->type.bits) *out = declared;
            return true;
        }
        /* A slot spelled as a parameter has that parameter's type. */
        uint64_t delta;
        const size_t local = e->input_count ? local_address(p, e->inputs[0], &delta) : SIZE_MAX;
        if (local < 64 && !delta && p->slot_parameter[local]) {
            const xdc_ir_type formal = p->graph->nodes[p->slot_parameter[local] - 1].type;
            if (formal.kind == XDC_IR_INTEGER && formal.bits == e->type.bits) *out = formal;
        }
        return true;
    }
    if (p->options->exact_negation && e->type.bits < 32) return false; /* Computed in int. */
    /* C arithmetic of declared signed operands (constants neutral) is signed:
     * int4 * 3 is int4 (DISPLAY needs no cast to view it signed). */
    if (display(p) && (e->op == XDC_IR_ADD || e->op == XDC_IR_SUB || e->op == XDC_IR_MUL) && e->input_count == 2 && e->type.kind == XDC_IR_INTEGER) {
        bool any = false;
        /* Arithmetic on bit patterns is spelled (uint32_t)(...): unsigned. */
        if (p->options->exact_negation && p->bitvector_arithmetic) return false;
        for (unsigned i = 0; i < 2; i++) {
            if (p->ast.expressions[e->inputs[i]].op == XDC_IR_CONSTANT) {
                /* A constant above the signed range makes it unsigned. */
                if (p->options->exact_negation && (p->ast.expressions[e->inputs[i]].immediate >> (e->type.bits - 1) & 1)) return false;
                continue;
            }
            xdc_ir_type operand;
            if (!declared_expression_type(p, e->inputs[i], &operand, depth + 1) || operand.kind != XDC_IR_INTEGER || !operand.is_signed || operand.bits != e->type.bits)
                return false;
            any = true;
        }
        if (any) {
            *out = e->type;
            out->is_signed = true;
            return true;
        }
    }
    return false;
}
/* A floating display local retains precisely the original phi bits. */
static xdc_ir_id floating_phi_storage(const source_printer *p, xdc_ast_id id, unsigned bits, unsigned depth)
{
    if (depth > 512 || id >= p->ast.count) return XDC_IR_NONE;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_AST_LEAF && e->source < p->graph->node_count && p->graph->nodes[e->source].op == XDC_IR_PHI && p->locals[e->source].kind == XDC_IR_FLOAT &&
        p->locals[e->source].bits == bits)
        return e->source;
    if ((e->op == XDC_IR_TRUNC || e->op == XDC_IR_COPY) && e->type.bits >= bits) return floating_phi_storage(p, e->inputs[0], bits, depth + 1);
    return XDC_IR_NONE;
}
/* A constant char pointer into immutable image bytes, NUL-terminated within
 * bounds and made of printable or conventionally escaped characters. */
static bool string_literal(source_printer *p, uint64_t address)
{
    char buffer[1100];
    size_t used = 0;
    for (unsigned i = 0; i < 512; i++) {
        bool found = false;
        uint8_t c = 0;
        for (unsigned set = 0; set < 2 && !found; set++)
            for (size_t r = 0; r < p->options->image_counts[set] && !found; r++) {
                const xxdecompiler_pseudoc_readonly *region = p->options->image_regions[set] + r;
                if (address + i >= region->address && address + i - region->address < region->size) {
                    c = region->data[(size_t)(address + i - region->address)];
                    found = true;
                }
            }
        if (!found) return false;
        if (!c) {
            if (!xdc_append(&p->text, "\"") || (used && !xdc_append_n(&p->text, buffer, used)) || !xdc_append(&p->text, "\"")) return false;
            /* Bytes of a mapped global character object were displayed. */
            for (size_t g = 0; g < p->options->global_count && g < 64; g++) {
                const xdc_source_global_binding *global = p->options->globals + g;
                const xdc_type_node *object = p->options->types ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, global->type)) : NULL;
                if (object && object->sized && address >= global->address && address - global->address < object->size) p->used_globals |= UINT64_C(1) << g;
            }
            return true;
        }
        const char *escape = c == '\n' ? "\\n" : c == '\t' ? "\\t" : c == '\r' ? "\\r" : c == '\\' ? "\\\\" : c == '"' ? "\\\"" : NULL;
        if (escape) {
            memcpy(buffer + used, escape, 2);
            used += 2;
        } else if (c >= 32 && c < 127) buffer[used++] = (char)c;
        else return false;
    }
    return false;
}
/* Only typed, immutable strings may replace an address. Validate the entire
 * literal in one region before emitting it. UTF-16LE belongs to the target,
 * independently of the size and encoding of the host's wchar_t. */
static int typed_literal(source_printer *p, xdc_ast_id id, char kind)
{
    if (!kind || id >= p->ast.count || p->ast.expressions[id].op != XDC_IR_CONSTANT) return 0;
    const uint64_t address = p->ast.expressions[id].immediate;
    if (!address) return xdc_append(&p->text, "NULL") ? 1 : -1;
    const bool wide = kind == 'w';
    if (!wide && kind != 'a') return 0;
    if (wide && (address & 1)) return 0;
    for (size_t r = 0; r < p->options->image_counts[1]; ++r) {
        const xxdecompiler_pseudoc_readonly *region = p->options->image_regions[1] + r;
        if (address < region->address || address - region->address >= region->size) continue;
        const size_t offset = (size_t)(address - region->address);
        const uint8_t *bytes = region->data + offset;
        const size_t available = region->size - offset, step = wide ? 2 : 1;
        char buffer[512 * 10 + 1]; /* Longest escape is \U followed by eight digits. */
        size_t used = 0;
        for (size_t i = 0; i < 512 * step && i + step <= available && i + step - 1 <= UINT64_MAX - address; i += step) {
            unsigned c = bytes[i];
            if (wide) c |= (unsigned)bytes[i + 1] << 8;
            if (!c)
                return xdc_append(&p->text, wide ? "L\"" : "\"") && (!used || xdc_append_n(&p->text, buffer, used)) && xdc_append(&p->text, "\"") ? 1 : -1;
            if (c >= 0xd800 && c <= 0xdfff) {
                if (c >= 0xdc00 || i + 4 > available || i + 3 > UINT64_MAX - address) return 0;
                i += 2;
                const unsigned low = bytes[i] | (unsigned)bytes[i + 1] << 8;
                if (low < 0xdc00 || low > 0xdfff) return 0;
                c = 0x10000 + ((c - 0xd800) << 10) + low - 0xdc00;
            }
            if (c == '"' || c == '\\' || c == '?' || c == '\n' || c == '\t' || c == '\r') {
                buffer[used++] = '\\';
                buffer[used++] = c == '\n' ? 'n' : c == '\t' ? 't' : c == '\r' ? 'r' : (char)c;
            } else if (c >= 32 && c < 127) buffer[used++] = (char)c;
            else {
                /* Fixed-width octal escapes do not swallow the next hex digit. */
                const char *format = !wide || c < 0xa0 ? "\\%03o" : c <= 0xffff ? "\\u%04x" : "\\U%08x";
                int n = snprintf(buffer + used, sizeof(buffer) - used, format, c);
                if (n < 0 || (size_t)n >= sizeof(buffer) - used) return 0;
                used += (size_t)n;
            }
        }
        return 0;
    }
    return 0;
}
static const char *string_pointer_type(char kind)
{
    return kind == 'a' ? "const char *" : kind == 'w' ? "const wchar_t *" : NULL;
}
static int bitfield_expression(source_printer *, xdc_ast_id, unsigned, unsigned, bool);
/* The record field a relative pointer points at (offset K in its parent). */
static const xdc_type_field *relative_target(source_printer *p, const xdc_type_node *pointer)
{
    const xdc_type_node *parent = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, pointer->element));
    for (size_t i = 0; parent && i < parent->field_count; i++)
        if (parent->fields[i].offset == pointer->relative_offset && !parent->fields[i].bit_width) return parent->fields + i;
    return NULL;
}
/* A value assigned to a relative pointer (DISPLAY): parent + K is the
 * address of the field at K (&ptr->c); the pointer itself plus a multiple of
 * that field's size counts in fields (ptrrel + 0x14). 0 when not applicable. */
static int relative_assignment(source_printer *p, xdc_ast_id id, unsigned depth)
{
    const xdc_type_node *relative = p->relative_context;
    p->relative_context = NULL;
    xdc_ast_id base;
    int64_t offset;
    if (!relative || !pointer_offset(p, id, &base, &offset, 0)) return 0;
    const xdc_type_field *field = relative_target(p, relative);
    const xdc_type_node *ft = field ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, field->type)) : NULL;
    if (relative_pointer_of(p, base) == relative) {
        if (!ft || !ft->sized || !ft->size || offset % (int64_t)ft->size) return 0;
        int64_t count = offset / (int64_t)ft->size;
        if (!expression(p, base, 10, p->ast.expressions[base].type, depth + 1)) return -1;
        if (!count) return 1;
        return xdc_append(&p->text, count < 0 ? " - " : " + ") && literal(p, (uint64_t)(count < 0 ? -count : count), integer_type(64, false)) ? 1 : -1;
    }
    const xdc_source_type_binding *binding = p->ast.expressions[base].op == XDC_AST_LEAF ? type_binding(p, p->ast.expressions[base].source) : NULL;
    const xdc_type_node *pointer = binding && !binding->indirect ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type)) : NULL;
    if (!field || !pointer || pointer->kind != XDC_TYPE_POINTER || pointer->relative || offset != (int64_t)relative->relative_offset ||
        xdc_type_unalias(p->options->types, pointer->element) != xdc_type_unalias(p->options->types, relative->element))
        return 0;
    return xdc_append(&p->text, "&") && expression(p, base, 13, p->ast.expressions[base].type, depth + 1) && xdc_append(&p->text, "->") && source_identity(p, field->name)
               ? 1
               : -1;
}
/* Match the quotient and scale in x - (x / c) * c. */
static xdc_ast_id signed_remainder_divisor(const source_printer *p, const xdc_ast_expression *difference, xdc_ast_id quotient, xdc_ast_id scale)
{
    const unsigned bits = difference->type.bits;
    const xdc_ast_id x = difference->inputs[0];
    const xdc_ast_expression *q = p->ast.expressions + quotient, *factor = p->ast.expressions + scale;
    if (q->type.bits != bits) return XDC_IR_NONE;
    if (q->op == XDC_IR_SDIV && q->input_count == 2 && q->inputs[0] == x) {
        const xdc_ast_expression *c = p->ast.expressions + q->inputs[1];
        if (q->inputs[1] == scale || (factor->op == XDC_IR_CONSTANT && c->op == XDC_IR_CONSTANT &&
                                      !((c->immediate ^ factor->immediate) & xdc_pc_width_mask(bits))))
            return q->inputs[1];
    }
    /* A wide reciprocal can already be a quotient when the subtraction
     * is narrowed. trunc(sext(x) / c) equals x / c for a positive signed
     * word c. Require the entire wide divisor to match the scale. */
    if (q->op != XDC_IR_TRUNC || q->input_count != 1 || p->ast.expressions[x].type.bits != bits ||
        factor->op != XDC_IR_CONSTANT || factor->type.bits != bits || factor->immediate < 2 || factor->immediate > xdc_pc_width_mask(bits - 1))
        return XDC_IR_NONE;
    const xdc_ast_expression *d = p->ast.expressions + q->inputs[0];
    if (d->op != XDC_IR_SDIV || d->input_count != 2 || d->type.bits <= bits) return XDC_IR_NONE;
    const xdc_ast_expression *wide = p->ast.expressions + d->inputs[0], *c = p->ast.expressions + d->inputs[1];
    if (wide->op != XDC_IR_SEXT || wide->type.bits != d->type.bits || wide->inputs[0] != x ||
        c->op != XDC_IR_CONSTANT || c->type.bits != d->type.bits || c->immediate != factor->immediate)
        return XDC_IR_NONE;
    return scale;
}
/* DISPLAY: x - ((x + bias) & -2^k), bias = (x < 0 ? 2^k - 1 : 0) as
 * x >>> (w-1) (k=1), (x >> (w-1)) >>> (w-k), (x >> (w-1)) & (2^k-1), or a
 * select on x's sign of x + (2^k-1) and x: the signed remainder x % 2^k. */
static bool sign_test_of(const source_printer *p, xdc_ast_id id, xdc_ast_id x, unsigned w, bool *negative)
{
    const xdc_ast_expression *e = p->ast.expressions + id;
    *negative = true;
    if (e->op == XDC_AST_NOT) {
        if (!sign_test_of(p, e->inputs[0], x, w, negative)) return false;
        *negative = !*negative;
        return true;
    }
    if (e->op == XDC_IR_SLT && e->input_count == 2 && e->inputs[0] == x && p->ast.expressions[e->inputs[1]].op == XDC_IR_CONSTANT &&
        !p->ast.expressions[e->inputs[1]].immediate)
        return true;
    if (e->op == XDC_IR_EXTRACT && e->input_count == 1 && e->inputs[0] == x && e->immediate == w - 1) return true;
    const xdc_ast_expression *inner = e;
    if ((e->op == XDC_IR_TRUNC || (e->op == XDC_IR_AND && p->ast.expressions[e->inputs[1]].op == XDC_IR_CONSTANT && p->ast.expressions[e->inputs[1]].immediate == 1)))
        inner = p->ast.expressions + e->inputs[0];
    return inner->op == XDC_IR_LSHR && inner->inputs[0] == x && p->ast.expressions[inner->inputs[1]].op == XDC_IR_CONSTANT &&
           p->ast.expressions[inner->inputs[1]].immediate == w - 1;
}
static unsigned power_remainder(const source_printer *p, xdc_ast_id id, xdc_ast_id *numerator)
{
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op != XDC_IR_SUB || e->input_count != 2 || e->type.kind != XDC_IR_INTEGER) return 0;
    unsigned w = e->type.bits;
    uint64_t mask = xdc_pc_width_mask(w);
    xdc_ast_id x = e->inputs[0];
    const xdc_ast_expression *masked = p->ast.expressions + e->inputs[1];
    if (masked->op != XDC_IR_AND || masked->input_count != 2) return 0;
    for (unsigned side = 0; side < 2; side++) {
        const xdc_ast_expression *c = p->ast.expressions + masked->inputs[side ^ 1], *y = p->ast.expressions + masked->inputs[side];
        if (c->op != XDC_IR_CONSTANT) continue;
        uint64_t m = c->immediate & mask, low = (~m + 1) & mask;
        if (!low || (low & (low - 1)) || low < 2 || low >= (UINT64_C(1) << (w - 1))) continue;
        unsigned k = 0;
        while ((UINT64_C(1) << k) != low) k++;
        if (y->op == XDC_IR_ADD && y->input_count == 2) {
            for (unsigned order = 0; order < 2; order++) {
                if (y->inputs[order] != x) continue;
                const xdc_ast_expression *b = p->ast.expressions + y->inputs[order ^ 1];
                const xdc_ast_expression *b1 = b->input_count == 2 ? p->ast.expressions + b->inputs[1] : NULL;
                bool ok = false;
                if (b->op == XDC_IR_LSHR && b1 && b1->op == XDC_IR_CONSTANT) {
                    if (k == 1 && b->inputs[0] == x && b1->immediate == w - 1) ok = true;
                    const xdc_ast_expression *s = p->ast.expressions + b->inputs[0];
                    if (s->op == XDC_IR_ASHR && s->inputs[0] == x && p->ast.expressions[s->inputs[1]].op == XDC_IR_CONSTANT &&
                        p->ast.expressions[s->inputs[1]].immediate == w - 1 && b1->immediate == w - k)
                        ok = true;
                }
                if (b->op == XDC_IR_AND && b1 && b1->op == XDC_IR_CONSTANT && b1->immediate == low - 1) {
                    const xdc_ast_expression *s = p->ast.expressions + b->inputs[0];
                    if (s->op == XDC_IR_ASHR && s->inputs[0] == x && p->ast.expressions[s->inputs[1]].op == XDC_IR_CONSTANT &&
                        p->ast.expressions[s->inputs[1]].immediate == w - 1)
                        ok = true;
                }
                if (ok) {
                    *numerator = x;
                    return k;
                }
            }
        }
        if (y->op == XDC_IR_SELECT && y->input_count == 3) {
            bool negative;
            if (!sign_test_of(p, y->inputs[0], x, w, &negative)) continue;
            xdc_ast_id biased = negative ? y->inputs[1] : y->inputs[2], plain = negative ? y->inputs[2] : y->inputs[1];
            const xdc_ast_expression *a = p->ast.expressions + biased;
            if (plain != x || a->op != XDC_IR_ADD || a->input_count != 2) continue;
            for (unsigned order = 0; order < 2; order++)
                if (a->inputs[order] == x && p->ast.expressions[a->inputs[order ^ 1]].op == XDC_IR_CONSTANT &&
                    (p->ast.expressions[a->inputs[order ^ 1]].immediate & mask) == low - 1) {
                    *numerator = x;
                    return k;
                }
        }
    }
    return 0;
}
/* A value of a graph-typed pointer to an array, plus whole pointee elements:
 * leaf (+ k elements). Ghidra counts these in elements (`param_1 + 1`). */
static const xdc_type_node *array_pointee(const source_printer *p, xdc_type_id type)
{
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, type));
    if (!n || n->kind != XDC_TYPE_POINTER || n->relative) return NULL;
    const xdc_type_node *e = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, n->element));
    return e && e->kind == XDC_TYPE_ARRAY && e->sized && e->size ? e : NULL;
}
static bool array_pointer_term(source_printer *p, xdc_ast_id id, xdc_ast_id *leaf, int64_t *count, xdc_type_id *type)
{
    for (unsigned steps = 0; steps < 4 && id < p->ast.count; steps++) {
        const xdc_ast_expression *c = p->ast.expressions + id;
        if ((c->op == XDC_IR_COPY || c->op == XDC_IR_ZEXT || c->op == XDC_IR_TRUNC) && c->input_count == 1 && c->type.bits == 64 &&
            p->ast.expressions[c->inputs[0]].type.bits == 64)
            id = c->inputs[0];
        else break;
    }
    if (id >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    xdc_ast_id base = id;
    uint64_t delta = 0;
    if ((e->op == XDC_IR_ADD || e->op == XDC_IR_SUB) && e->input_count == 2 && e->type.bits == 64) {
        unsigned side = p->ast.expressions[e->inputs[1]].op == XDC_IR_CONSTANT                          ? 1
                        : e->op == XDC_IR_ADD && p->ast.expressions[e->inputs[0]].op == XDC_IR_CONSTANT ? 0
                                                                                                        : 2;
        if (side == 2) return false;
        uint64_t c = p->ast.expressions[e->inputs[side]].immediate;
        delta = e->op == XDC_IR_ADD ? c : 0 - c;
        base = e->inputs[side ^ 1];
    }
    const xdc_ast_expression *b = p->ast.expressions + base;
    if (b->op != XDC_AST_LEAF || b->source >= p->graph->node_count) return false;
    const xdc_source_type_binding *binding = type_binding(p, b->source);
    if (!binding || binding->indirect) return false;
    const xdc_type_node *e2 = array_pointee(p, binding->type);
    if (!e2 || (int64_t)delta % (int64_t)e2->size) return false;
    *leaf = base;
    *count = (int64_t)delta / (int64_t)e2->size;
    *type = binding->type;
    return true;
}
static bool array_pointer_print(source_printer *p, xdc_ast_id leaf, int64_t count, unsigned parent, unsigned depth)
{
    const xdc_ast_expression *b = p->ast.expressions + leaf;
    bool parens = count && parent > 10;
    p->array_leaf = true;
    if ((parens && !xdc_append(&p->text, "(")) || !expression(p, leaf, count ? 10 : parent, node_type(p, b->source), depth + 1)) return false;
    if (count && !(count < 0 ? xdc_printf(&p->text, " + -%lld", (long long)-count) : xdc_printf(&p->text, " + %lld", (long long)count))) return false;
    return !parens || xdc_append(&p->text, ")");
}
/* The narrower pointer is to the array pointee's (nested) element type. */
static bool array_pointer_decays(const source_printer *p, xdc_type_id wide, xdc_type_id narrow)
{
    const xdc_type_node *w = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, wide));
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, narrow));
    if (!w || !n || w->kind != XDC_TYPE_POINTER || n->kind != XDC_TYPE_POINTER) return false;
    xdc_type_id at = w->element, goal = xdc_type_unalias(p->options->types, n->element);
    for (unsigned depth = 0; depth < 16; depth++) {
        const xdc_type_node *a = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, at));
        if (!a || a->kind != XDC_TYPE_ARRAY) return false;
        at = a->element;
        if (xdc_type_unalias(p->options->types, at) == goal) return true;
    }
    return false;
}
/* Same object type: identical after aliases, or arrays of the same element
 * identity and extent. */
static bool same_object_type(const source_printer *p, xdc_type_id a, xdc_type_id b)
{
    const xdc_type_graph *t = p->options->types;
    a = xdc_type_unalias(t, a);
    b = xdc_type_unalias(t, b);
    if (a == b) return true;
    const xdc_type_node *x = xdc_type_get(t, a), *y = xdc_type_get(t, b);
    return x && y && x->kind == XDC_TYPE_ARRAY && y->kind == XDC_TYPE_ARRAY && x->size == y->size && xdc_type_unalias(t, x->element) == xdc_type_unalias(t, y->element);
}
/* ".member" path to the field of type goal at offset inside type. */
static bool object_member_path(const source_printer *p, xdc_type_id type, uint64_t offset, xdc_type_id goal, char *path, size_t size, unsigned depth)
{
    if (same_object_type(p, type, goal) && !offset) return true;
    const xdc_type_node *n = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, type));
    if (!n || depth > 8 || (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION)) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        const xdc_type_node *ft = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, f->type));
        if (!ft || !f->name || f->bit_width || offset < f->offset || offset - f->offset >= ft->size) continue;
        size_t used = strlen(path);
        if (used + strlen(f->name) + 2 > size) return false;
        snprintf(path + used, size - used, ".%s", f->name);
        if (object_member_path(p, f->type, offset - f->offset, goal, path, size, depth + 1)) return true;
        path[used] = 0;
    }
    return false;
}
/* A value whose target is a pointer to array A, addressing an object (or a
 * member) of type A, is that object's address (`&c`, `&myval.b`). */
static int array_object_address(source_printer *p, xdc_ast_id id, xdc_type_id target)
{
    if (!display(p) || target == XDC_TYPE_NONE || id >= p->ast.count) return 0;
    const xdc_type_node *pointer = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, target));
    if (!pointer || pointer->kind != XDC_TYPE_POINTER || pointer->relative) return 0;
    const xdc_type_node *pointee = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, pointer->element));
    if (!pointee || pointee->kind != XDC_TYPE_ARRAY) return 0;
    char path[256] = {0};
    const char *name = NULL;
    uint64_t delta;
    size_t local = local_address(p, id, &delta);
    if (local != SIZE_MAX) {
        const xdc_source_local_object *o = p->options->local_objects + local;
        if (o->type == XDC_TYPE_NONE || o->count || !object_member_path(p, o->type, delta, pointer->element, path, sizeof(path), 0)) return 0;
        name = local_name(p, local);
        if (local < 64) p->used_locals |= UINT64_C(1) << local;
    } else {
        const xdc_ast_expression *e = p->ast.expressions + id;
        if (e->op != XDC_IR_CONSTANT) return 0;
        for (size_t g = 0; g < p->options->global_count && !name; g++) {
            const xdc_source_global_binding *global = p->options->globals + g;
            const xdc_type_node *gt = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, global->type));
            if (!gt || e->immediate < global->address || e->immediate - global->address >= gt->size) continue;
            if (object_member_path(p, global->type, e->immediate - global->address, pointer->element, path, sizeof(path), 0)) {
                name = global->name;
                if (g < 64) p->used_globals |= UINT64_C(1) << g;
            } else return 0;
        }
        if (!name) return 0;
    }
    return xdc_append(&p->text, "&") && source_identity(p, name) && xdc_append(&p->text, path) ? 1 : -1;
}
/* Operations whose output signedness follows their inputs (Ghidra's
 * inherits_sign): arithmetic, bitwise and (in)equality. */
static bool sign_inheriting(xdc_ir_op op)
{
    return op == XDC_IR_ADD || op == XDC_IR_SUB || op == XDC_IR_MUL || op == XDC_IR_AND || op == XDC_IR_OR || op == XDC_IR_XOR || op == XDC_IR_EQ || op == XDC_IR_NE;
}
/* Ghidra's CastStrategyC::markExplicitUnsigned: a constant operand of a
 * bitwise operation (unsigned by default) beside a signed operand, in an
 * operation feeding another sign-inheriting one, prints with a U suffix so
 * the unsigned interpretation is explicit (`(val & 1U) == 0`). */
static bool explicit_unsigned(source_printer *p, const xdc_ast_expression *e, unsigned slot, bool sign_context)
{
    if (!display(p) || !sign_context || e->input_count != 2 || e->type.kind != XDC_IR_INTEGER || e->type.bits <= 1 ||
        (e->op != XDC_IR_AND && e->op != XDC_IR_OR && e->op != XDC_IR_XOR))
        return false;
    const xdc_ast_expression *c = p->ast.expressions + e->inputs[slot];
    if (c->op != XDC_IR_CONSTANT || p->ast.expressions[e->inputs[slot ^ 1]].op == XDC_IR_CONSTANT) return false;
    /* A variable of undefined type (Ghidra's uVar naming) already reads unsigned. */
    xdc_ast_id at = e->inputs[slot ^ 1];
    for (unsigned steps = 0; steps < 8 && at < p->ast.count; steps++) {
        const xdc_ast_expression *o = p->ast.expressions + at;
        if (o->op == XDC_AST_LEAF) {
            xdc_ir_id group = o->source < p->graph->node_count ? p->phi_group[o->source] : XDC_IR_NONE;
            if (p->untyped_groups && group < p->graph->node_count && p->untyped_groups[group]) return false;
            break;
        }
        if (o->input_count != 1 || (o->op != XDC_IR_TRUNC && o->op != XDC_IR_ZEXT && o->op != XDC_IR_SEXT && o->op != XDC_IR_COPY)) break;
        at = o->inputs[0];
    }
    xdc_ir_type other;
    return declared_expression_type(p, e->inputs[slot ^ 1], &other, 0) && other.kind == XDC_IR_INTEGER && other.is_signed && other.bits == e->type.bits && !other.numeric;
}
/* Signed power-of-two quotient (GCC/MSVC): (x + bias) >> k with the
 * rounding bias 2^k - 1 for negative x: x >>> (w-1) when k is 1,
 * (x >> (w-1)) >>> (w-k), (x >> (w-1)) & (2^k-1), or x < 0 ? x + (2^k-1) : x.
 * Returns k (x / 2^k under C99 truncating division) or 0. */
static unsigned power_quotient(const source_printer *p, xdc_ast_id id, xdc_ast_id *numerator)
{
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op != XDC_IR_ASHR || e->input_count != 2 || e->type.kind != XDC_IR_INTEGER) return 0;
    const xdc_ast_expression *count = p->ast.expressions + e->inputs[1], *y = p->ast.expressions + e->inputs[0];
    unsigned w = e->type.bits;
    uint64_t mask = xdc_pc_width_mask(w);
    if (count->op != XDC_IR_CONSTANT || !count->immediate || count->immediate >= w - 1 || y->type.bits != w) return 0;
    unsigned k = (unsigned)count->immediate;
    uint64_t low = UINT64_C(1) << k;
#define QUOTIENT_SHIFT(at, amount) (p->ast.expressions[at].op == XDC_IR_CONSTANT && p->ast.expressions[at].immediate == (amount))
    if (y->op == XDC_IR_ADD && y->input_count == 2)
        for (unsigned order = 0; order < 2; order++) {
            xdc_ast_id x = y->inputs[order];
            const xdc_ast_expression *b = p->ast.expressions + y->inputs[order ^ 1];
            if (b->input_count != 2) continue;
            const xdc_ast_expression *s = p->ast.expressions + b->inputs[0];
            bool sign = s->op == XDC_IR_ASHR && s->input_count == 2 && s->inputs[0] == x && QUOTIENT_SHIFT(s->inputs[1], w - 1);
            if ((b->op == XDC_IR_LSHR && k == 1 && b->inputs[0] == x && QUOTIENT_SHIFT(b->inputs[1], w - 1)) ||
                (b->op == XDC_IR_LSHR && sign && QUOTIENT_SHIFT(b->inputs[1], w - k)) || (b->op == XDC_IR_AND && sign && QUOTIENT_SHIFT(b->inputs[1], low - 1))) {
                *numerator = x;
                return k;
            }
        }
#undef QUOTIENT_SHIFT
    if (y->op == XDC_IR_SELECT && y->input_count == 3)
        for (unsigned pick = 0; pick < 2; pick++) {
            xdc_ast_id plain = y->inputs[2 - pick], biased = y->inputs[1 + pick];
            bool negative;
            const xdc_ast_expression *a = p->ast.expressions + biased;
            if (!sign_test_of(p, y->inputs[0], plain, w, &negative) || negative != (pick == 0) || a->op != XDC_IR_ADD || a->input_count != 2) continue;
            for (unsigned order = 0; order < 2; order++)
                if (a->inputs[order] == plain && p->ast.expressions[a->inputs[order ^ 1]].op == XDC_IR_CONSTANT &&
                    (p->ast.expressions[a->inputs[order ^ 1]].immediate & mask) == low - 1) {
                    *numerator = plain;
                    return k;
                }
        }
    return 0;
}
/* A stack variable that is no array: the only kind address_sum() looks for. */
static bool scalar_local(const source_printer *p, size_t local)
{
    const xdc_source_local_object *object = p->options->local_objects + local;
    const xdc_type_node *type = object->type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
    return !object->count && (!type || type->kind == XDC_TYPE_INTEGER || type->kind == XDC_TYPE_FLOAT || type->kind == XDC_TYPE_POINTER);
}
static bool scalar_locals(const source_printer *p)
{
    for (size_t i = 0; i < p->options->local_count; i++)
        if (scalar_local(p, i)) return true;
    return false;
}
/* The terms of a sum: the scalar local whose address is one of them, the
 * constant part, and whether anything else is added. */
static void address_sum(source_printer *p, xdc_ast_id id, bool negative, size_t *scalar, uint64_t *constant, bool *varies, unsigned depth)
{
    if (!depth && p->readbacks) memset(p->readbacks, 0, ADDRESS_READBACK_SLOTS * sizeof(*p->readbacks));
    id = window_address(p, id);
    const xdc_ast_expression *e = p->ast.expressions + id;
    uint64_t delta;
    const size_t local = given_address(p, id, &delta);
    if (local != SIZE_MAX) {
        if (!negative && scalar_local(p, local)) *scalar = local, *constant += delta;
        else *varies = true;
    } else if (p->load_forward && depth < 64 && (e->op == XDC_IR_LOAD || e->op == XDC_AST_LEAF) && e->source < p->graph->node_count && p->load_forward[e->source] != XDC_IR_NONE) {
        /* An address kept in a variable: the text has the stored value here. */
        const xdc_ir_node *folded = p->graph->nodes + p->load_forward[e->source];
        const uint32_t saved = p->block;
        const bool saved_edge = p->on_edge;
        p->block = folded->block;
        p->on_edge = false;
        const xdc_ast_id value = value_ast(p, folded->inputs[2]);
        if (value != XDC_IR_NONE) address_sum(p, value, negative, scalar, constant, varies, depth + 1);
        else *varies = true;
        p->block = saved;
        p->on_edge = saved_edge;
    } else if (p->graph->window16 && e->type.bits < 16) *varies = true; /* A byte is no address. */
    else if (depth < 48 && (e->op == XDC_IR_LOAD || e->op == XDC_AST_LEAF) && e->source < p->graph->node_count && p->graph->nodes[e->source].op == XDC_IR_LOAD) {
        /* Read back from a local: the address of a variable any store may have put there. */
        const xdc_ir_id source = e->source;
        const uint32_t saved = p->block;
        const bool saved_edge = p->on_edge;
        p->block = p->graph->nodes[source].block;
        p->on_edge = false;
        const size_t slot = local_address(p, value_ast(p, p->graph->nodes[source].inputs[1]), &delta);
        size_t found = SIZE_MAX, stores = 0;
        uint64_t part = 0;
        bool other = false;
        /* Outside the byte-addressed 16-bit window every load of the
         * same local visits exactly the same stores. Depth matters: the
         * walk stops looking through loads after three nested readbacks.
         * Store only complete answers and keep the sign at the caller. */
        address_readback *entry = NULL;
        if (slot != SIZE_MAX && !p->graph->window16) {
            if (!p->readbacks) p->readbacks = calloc(ADDRESS_READBACK_SLOTS, sizeof(*p->readbacks));
            if (p->readbacks) entry = &p->readbacks[(slot * 53 + depth) % ADDRESS_READBACK_SLOTS];
        }
        if (entry && entry->valid && entry->slot == slot && entry->depth == depth) {
            found = entry->found;
            stores = entry->stores;
            part = entry->part;
            other = entry->other;
        } else {
            for (size_t i = 0; slot != SIZE_MAX && i < p->graph->node_count; i++) {
                const xdc_ir_node *n = p->graph->nodes + i;
                if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !p->graph->blocks[n->block].reachable || !touches_local(p, (xdc_ir_id)i, slot)) continue;
                if (p->graph->window16) {
                    /* One object holds the whole frame there: a store to other bytes of it is no store to this one. */
                    uint64_t to = 0;
                    local_address(p, value_ast(p, n->inputs[1]), &to);
                    if (to + p->graph->nodes[n->inputs[2]].type.bits / 8 <= delta || delta + p->graph->nodes[source].type.bits / 8 <= to) continue;
                }
                const xdc_ast_id value = value_ast(p, n->inputs[2]);
                stores++;
                if (value != XDC_IR_NONE) address_sum(p, value, false, &found, &part, &other, depth + 16);
                else other = true;
            }
            if (entry) *entry = (address_readback){slot, found, stores, part, depth, true, other};
        }
        p->block = saved;
        p->on_edge = saved_edge;
        if (found != SIZE_MAX && !negative) *scalar = found, *constant += part;
        if (found == SIZE_MAX || negative || stores != 1 || other) *varies = true;
    } else if (e->op == XDC_IR_CONSTANT) *constant += negative ? 0 - e->immediate : e->immediate;
    else if ((e->op == XDC_IR_ADD || e->op == XDC_IR_SUB) && e->input_count == 2 && depth < 64) {
        const xdc_ast_id left = e->inputs[0], right = e->inputs[1];
        const bool other = negative != (e->op == XDC_IR_SUB);
        address_sum(p, left, negative, scalar, constant, varies, depth + 1);
        address_sum(p, right, other, scalar, constant, varies, depth + 1);
    } else *varies = true;
}
/* Minus and its operand; an operand that starts with a minus of its own stays
 * apart from it, as the two together would be a decrement. */
static bool minus_operand(source_printer *p, xdc_ast_id id, xdc_ir_type t, unsigned depth)
{
    if (!xdc_append(&p->text, "-")) return false;
    const size_t at = p->text.size;
    if (!expression(p, id, 12, t, depth)) return false;
    if (p->text.size <= at || p->text.data[at] != '-') return true;
    if (!xdc_append(&p->text, " ")) return false;
    memmove(p->text.data + at + 1, p->text.data + at, p->text.size - at - 1);
    p->text.data[at] = ' ';
    return true;
}
/* A slot is storage for an object's address. A second load in a pointer
 * context can use the name directly only for a known pointer object. */
static const char *data_object(source_printer *p, xdc_ast_id address, unsigned bits, bool pointer)
{
    if (!p->options->data_slot || address >= p->ast.count || p->ast.expressions[address].op != XDC_IR_CONSTANT) return NULL;
    bool is_pointer = false;
    const char *name = p->options->data_slot(p->options->data_context, p->ast.expressions[address].immediate, bits, &is_pointer);
    if (!name || !*name || (pointer && !is_pointer)) return NULL;
    for (unsigned i = 0; i < 64; ++i) {
        if (!p->data_names[i]) {
            char *safe = xdc_identifier(name, XXDECOMPILER_C);
            const bool valid = safe && !strcmp(safe, name);
            free(safe);
            if (!valid || taken_name(p, name, XDC_IR_NONE)) return NULL;
            p->data_names[i] = name;
        } else if (strcmp(p->data_names[i], name)) continue;
        else if (p->direct_data & (UINT64_C(1) << i)) return NULL;
        p->used_data |= UINT64_C(1) << i;
        if (is_pointer) p->pointer_data |= UINT64_C(1) << i;
        return p->data_names[i];
    }
    return NULL;
}
static bool variable_identifier(const source_printer *p, const char *name, xdc_ir_id except)
{
    if (!name || !*name || !strncmp(name, "xdc_", 4) || strlen(name) >= 256) return false;
    char *safe = xdc_identifier(name, XXDECOMPILER_C);
    bool valid = safe && !strcmp(safe, name);
    free(safe);
    if (!valid || taken_name(p, name, except)) return false;
    for (size_t i = 0; i < p->options->value_binding_count; ++i)
        if (!strcmp(name, p->options->value_bindings[i].name)) return false;
    return true;
}
/* A direct memory operand names storage, unlike data_slot which supplies
 * the address held inside an import/GOT slot. Never name plain integers. */
static const char *direct_global(source_printer *p, uint64_t address, unsigned bits)
{
    const xxdecompiler_options *v = p->options->variable_options;
    if (!v || !v->global_name) return NULL;
    size_t size = 0;
    const char *name = v->global_name(v->variable_user, address, &size);
    if (!name || !*name || (size && (size < (bits + 7) / 8 || size - 1 > UINT64_MAX - address))) return NULL;
    for (unsigned i = 0; i < 64; ++i) {
        const uint64_t bit = UINT64_C(1) << i;
        if (!p->data_names[i]) {
            if (!variable_identifier(p, name, XDC_IR_NONE)) return NULL;
            p->data_names[i] = name;
            p->data_addresses[i] = address;
            p->data_sizes[i] = size;
            p->direct_data |= bit;
        } else if (strcmp(name, p->data_names[i])) continue;
        else if (!(p->direct_data & bit) || p->data_addresses[i] != address) return NULL;
        p->used_data |= bit;
        return p->data_names[i];
    }
    return NULL;
}
/* Cast signed words to uint64_t before widening them to 128 bits. */
static bool unsigned_word(source_printer *p, xdc_ast_id id, unsigned depth)
{
    const xdc_ir_type u64 = integer_type(64, false);
    xdc_ir_type declared;
    if (stated_type(p, id) && declared_expression_type(p, id, &declared, 0) && declared.kind == XDC_IR_INTEGER &&
        declared.bits == 64 && !declared.is_signed) return expression(p, id, 12, u64, depth + 1);
    return exact_cast(p, id, u64, depth);
}
static bool unsigned_product(source_printer *p, xdc_ast_id x, xdc_ast_id y, unsigned depth)
{
    return xdc_append(&p->text, "(unsigned __int128)") && unsigned_word(p, x, depth) &&
           xdc_append(&p->text, " * ") && unsigned_word(p, y, depth);
}
static bool unsigned_pair(source_printer *p, xdc_ast_id low, xdc_ast_id high, bool divisor, unsigned depth)
{
    const xdc_ast_expression lo = p->ast.expressions[low], hi = p->ast.expressions[high];
    /* Recombine only matching halves of the same product. */
    if (lo.op == XDC_IR_MUL && hi.op == XDC_IR_UMULH &&
        ((lo.inputs[0] == hi.inputs[0] && lo.inputs[1] == hi.inputs[1]) ||
         (lo.inputs[1] == hi.inputs[0] && lo.inputs[0] == hi.inputs[1])))
        return (!divisor || xdc_append(&p->text, "(")) && unsigned_product(p, lo.inputs[0], lo.inputs[1], depth) &&
               (!divisor || xdc_append(&p->text, ")"));
    if (hi.op == XDC_IR_CONSTANT && !hi.immediate)
        return (divisor || xdc_append(&p->text, "(unsigned __int128)")) && unsigned_word(p, low, depth);
    return xdc_append(&p->text, "(") && unsigned_word(p, low, depth) &&
           xdc_append(&p->text, " | (unsigned __int128)") && unsigned_word(p, high, depth) && xdc_append(&p->text, " << 64)");
}
static bool expression(source_printer *p, xdc_ast_id id, unsigned parent, xdc_ir_type context, unsigned depth)
{
    bool sign_context = p->sign_parent;
    p->sign_parent = false;
    bool untyped_context = p->untyped_argument;
    p->untyped_argument = false;
    const unsigned cast_width = p->under_cast;
    p->under_cast = 0;
    bool array_leaf = p->array_leaf;
    p->array_leaf = false;
    xdc_type_id pointer_literal = p->pointer_literal;
    p->pointer_literal = XDC_TYPE_NONE;
    xdc_type_id pointer_destination = p->pointer_destination;
    p->pointer_destination = XDC_TYPE_NONE;
    if (display(p) && !array_leaf && id < p->ast.count && (context.kind == XDC_IR_POINTER || (context.kind == XDC_IR_INTEGER && context.bits == 64))) {
        xdc_ast_id leaf;
        int64_t count;
        xdc_type_id type;
        if (array_pointer_term(p, id, &leaf, &count, &type) && (count || leaf != id || context.kind == XDC_IR_POINTER))
            return array_pointer_print(p, leaf, count, parent, depth);
    }
    if (p->relative_context) {
        int handled = relative_assignment(p, id, depth);
        if (handled) return handled > 0;
    }
    if (p->load_forward && id < p->ast.count) {
        const xdc_ast_expression *f = p->ast.expressions + id;
        if ((f->op == XDC_IR_LOAD || f->op == XDC_AST_LEAF) && f->source < p->graph->node_count && p->load_forward[f->source] != XDC_IR_NONE) {
            const xdc_ir_node *folded = p->graph->nodes + p->load_forward[f->source];
            uint32_t saved = p->block;
            bool saved_edge = p->on_edge;
            p->block = folded->block;
            p->on_edge = false;
            xdc_ast_id value = value_ast(p, folded->inputs[2]);
            bool ok = value != XDC_IR_NONE && expression(p, value, parent, context, depth + 1);
            p->block = saved;
            p->on_edge = saved_edge;
            return ok;
        }
    }
    if (display(p) && depth < 512 && id < p->ast.count) {
        int field = bitfield_expression(p, id, parent, depth, true);
        if (field) return field > 0;
        field = enum_expression(p, id, parent, depth);
        if (field) return field > 0;
    }
    if (p->error) return false;
    if (id >= p->ast.count || depth > 512) return fail(p, "source expression limit exceeded", XDC_IR_NONE);
    xdc_ast_expression e = p->ast.expressions[id];
    /* A pointer-typed PHI variable has its pointer view. */
    {
        xdc_ir_type view;
        if (pointer_variable(p, id, &view)) e.type = view;
    }
    /* A relative pointer minus its offset is the parent record: ADJ(ptr). */
    if (display(p) && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB) && e.input_count == 2) {
        xdc_ast_id base;
        int64_t offset;
        if (pointer_offset(p, id, &base, &offset, 0) && base != id) {
            const xdc_type_node *relative = relative_pointer_of(p, base);
            if (relative && offset == -(int64_t)relative->relative_offset)
                return xdc_append(&p->text, "ADJ(") && expression(p, base, 0, p->ast.expressions[base].type, depth + 1) && xdc_append(&p->text, ")");
        }
    }
    if (display(p) && (e.op == XDC_IR_SLE || e.op == XDC_IR_ULE) && e.input_count == 2 && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT) {
        /* x <= c displays as x < c + 1 (Ghidra's canonical comparison). */
        xdc_ast_expression c = p->ast.expressions[e.inputs[1]];
        uint64_t maximum = e.op == XDC_IR_SLE ? (UINT64_C(1) << (c.type.bits - 1)) - 1 : xdc_pc_width_mask(c.type.bits);
        if ((c.immediate & xdc_pc_width_mask(c.type.bits)) != maximum) {
            xdc_ast_id next = xdc_ast_literal(&p->ast, c.type, (c.immediate + 1) & xdc_pc_width_mask(c.type.bits));
            xdc_ast_id less = next == XDC_IR_NONE ? XDC_IR_NONE : xdc_ast_binary(&p->ast, e.op == XDC_IR_SLE ? XDC_IR_SLT : XDC_IR_ULT, e.type, e.inputs[0], next);
            if (less != XDC_IR_NONE && p->ast.expressions[less].op != e.op) return expression(p, less, parent, context, depth + 1);
        }
    }
    if (display(p) && e.op == XDC_IR_SUB && e.input_count == 2 && e.type.kind == XDC_IR_INTEGER && p->ast.expressions[e.inputs[0]].op == XDC_IR_CONSTANT &&
        !p->ast.expressions[e.inputs[0]].immediate && p->ast.expressions[e.inputs[1]].op != XDC_IR_CONSTANT) {
        /* 0 - x is the negation -x; a widened truth value keeps its cast. */
        xdc_ast_id operand = e.inputs[1];
        const xdc_ast_expression *o = p->ast.expressions + operand;
        bool parens = parent > 12, ok = !parens || xdc_append(&p->text, "(");
        if (ok && o->op == XDC_IR_ZEXT && o->input_count == 1 && xdc_ast_is_boolean(&p->ast, o->inputs[0]) &&
            (p->ast.expressions[o->inputs[0]].type.bits == 1 || (ast_zero_bits(p, o->inputs[0], 0) | 1) == xdc_pc_width_mask(p->ast.expressions[o->inputs[0]].type.bits)))
            ok = xdc_append(&p->text, "-(") && type(p, integer_type(o->type.bits, false)) && xdc_append(&p->text, ")") &&
                 expression(p, o->inputs[0], 12, p->ast.expressions[o->inputs[0]].type, depth + 1);
        else if (ok && p->options->exact_negation && p->options->standard_types && !p->options->cplusplus && (e.type.bits == 32 || e.type.bits == 64)) {
            /* The minimum signed value is its own machine negation. */
            xdc_ir_type declared;
            if (declared_expression_type(p, operand, &declared, 0) && !declared.is_signed && declared.bits == e.type.bits)
                ok = minus_operand(p, operand, e.type, depth + 1);
            else
                ok = xdc_printf(&p->text, "(int%u_t)(-", e.type.bits) && exact_cast(p, operand, integer_type(e.type.bits, false), depth + 1) &&
                     xdc_append(&p->text, ")");
        } else if (ok) ok = minus_operand(p, operand, e.type, depth + 1);
        return ok && (!parens || xdc_append(&p->text, ")"));
    }
    if (display(p) && e.op == XDC_IR_ULT && e.input_count == 2 && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT &&
        p->ast.expressions[e.inputs[1]].immediate == 1) {
        /* A 0/1 field or truth value below 1 is its negation. */
        xdc_ast_id inner = e.inputs[0];
        while (inner < p->ast.count &&
               (p->ast.expressions[inner].op == XDC_IR_TRUNC || p->ast.expressions[inner].op == XDC_IR_ZEXT || p->ast.expressions[inner].op == XDC_IR_COPY) &&
               p->ast.expressions[inner].input_count == 1)
            inner = p->ast.expressions[inner].inputs[0];
        const xdc_ast_expression *x = p->ast.expressions + inner;
        bool truth = x->type.bits == 1 || (x->type.kind == XDC_IR_INTEGER && (ast_zero_bits(p, inner, 0) | 1) == xdc_pc_width_mask(x->type.bits) &&
                                           bitfield_expression(p, inner, 12, depth + 1, false) > 0);
        if (truth) {
            bool parens = parent > 12;
            return (!parens || xdc_append(&p->text, "(")) && xdc_append(&p->text, "!") && expression(p, inner, 12, x->type, depth + 1) &&
                   (!parens || xdc_append(&p->text, ")"));
        }
    }
    if (display(p) && e.op == XDC_IR_CONSTANT && context.kind == XDC_IR_POINTER && context.pointee_bits == 8 && e.immediate) {
        size_t mark = p->text.size;
        if (string_literal(p, e.immediate)) return true;
        p->text.size = mark;
        if (p->text.data) p->text.data[mark] = '\0';
    }
    if (display(p) && e.op == XDC_IR_ADD && e.input_count == 2 && context.kind == XDC_IR_INTEGER && context.bits == e.type.bits) {
        /* x + 0 in a context requesting exactly x's integer view is x. */
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *zero = p->ast.expressions + e.inputs[side], *other = p->ast.expressions + e.inputs[side ^ 1];
            if (zero->op == XDC_IR_CONSTANT && !zero->immediate && other->type.kind == XDC_IR_INTEGER && other->type.bits == context.bits &&
                other->type.is_signed == context.is_signed)
                return expression(p, e.inputs[side ^ 1], parent, context, depth + 1);
        }
    }
    if (display(p) && p->options->exact_negation && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB) && e.input_count == 2 && scalar_locals(p)) {
        /* The address of one variable reaches no other: C need not keep them
         * where the machine code had them. */
        size_t scalar = SIZE_MAX;
        uint64_t constant = 0;
        bool varies = false;
        address_sum(p, id, false, &scalar, &constant, &varies, 0);
        if (scalar != SIZE_MAX && (varies || (constant & xdc_pc_width_mask(e.type.bits)) > p->options->local_objects[scalar].size))
            return fail(p, "arithmetic on the address of a single stack variable", e.source);
    }
    if (display(p) && p->options->exact_negation && e.input_count == 2 && p->options->local_count &&
        (e.op == XDC_IR_EQ || e.op == XDC_IR_ULT || e.op == XDC_IR_SUB)) {
        /* A pointer compared with where an array ends is not compared with the
         * variable that happens to follow the array. */
        uint64_t delta, other;
        for (unsigned side = 0; side < 2; side++) {
            const size_t local = local_address(p, window_address(p, e.inputs[side]), &delta);
            if (local != SIZE_MAX && e.op != XDC_IR_SUB && p->ast.expressions[e.inputs[side]].type.bits == 8) return fail(p, "comparison of a byte of a stack address", e.source);
            if (local == SIZE_MAX || delta || local_address(p, window_address(p, e.inputs[side ^ 1]), &other) != SIZE_MAX) continue;
            if (e.op == XDC_IR_SUB && p->ast.expressions[e.inputs[side ^ 1]].op == XDC_IR_CONSTANT) continue;
            const xdc_source_local_object *next = p->options->local_objects + local;
            const uint64_t mask = xdc_pc_width_mask(p->ast.expressions[e.inputs[side]].type.bits);
            for (size_t i = 0; i < p->options->local_count; i++) {
                const xdc_source_local_object *before = p->options->local_objects + i;
                if (i != local && !before->scalar.bits && before->size > 1 && !((before->offset + before->size - next->offset) & mask) && xdc_ir_resolve(p->graph, before->base) == xdc_ir_resolve(p->graph, next->base))
                    return fail(p, "comparison with the end of a stack object", e.source);
            }
        }
    }
    if (display(p)) {
        int member = parameter_member_expression(p, id);
        if (member) return member > 0;
        member = aggregate_member_expression(p, id, parent);
        if (member) return member > 0;
        uint64_t delta;
        size_t local = given_address(p, id, &delta);
        if (local != SIZE_MAX) {
            const char *name = local_name(p, local);
            if (local < 64) p->used_locals |= UINT64_C(1) << local;
            bool untyped = untyped_context && !p->byte_addresses && context.bits == 64;
            /* Real mode: OFFSET16(&object) is the object's 16-bit offset in
             * the data segment, the inverse of NEAR16. */
            if (p->graph->address16) {
                if (!xdc_append(&p->text, delta ? "(OFFSET16(&" : "OFFSET16(&") || !source_identity(p, name) || !xdc_append(&p->text, ")")) return false;
                return !delta || xdc_printf(&p->text, " + %" PRIu64 ")", delta);
            }
            if (!untyped && (p->byte_addresses || context.kind != XDC_IR_POINTER)) {
                if (!xdc_append(&p->text, "((uintptr_t)&") || !source_identity(p, name)) return false;
                return (!delta || xdc_printf(&p->text, " + %" PRIu64, delta)) && xdc_append(&p->text, ")");
            }
            /* An array object decays to its element pointer (Ghidra style). */
            const xdc_source_local_object *object = p->options->local_objects + local;
            const xdc_type_node *declared = object->type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
            const xdc_type_node *element = object->count ? declared
                                           : declared && declared->kind == XDC_TYPE_ARRAY
                                               ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, declared->element))
                                               : NULL;
            if (element && element->sized && element->size && delta % element->size == 0) {
                if (!source_identity(p, name)) return false;
                return !delta || (xdc_append(&p->text, " + ") && small_count(p, delta / element->size));
            }
            if (!delta) return xdc_append(&p->text, "&") && source_identity(p, name);
            return xdc_append(&p->text, p->options->terminate_labels ? "(void *)((uint8_t *)&" : "(void *)((uint1 *)&") && source_identity(p, name) && xdc_printf(&p->text, " + %" PRIu64 ")", delta);
        }
    } else if (e.op == XDC_AST_LEAF && e.source < p->graph->node_count && p->graph->nodes[e.source].op == XDC_IR_STACK_ADDRESS && local_stack_base(p, e.source)) {
        return xdc_printf(&p->text, "(xdc_frame_base + UINT64_C(%" PRIu64 "))", p->options->frame_bytes);
    }
    if (e.op == XDC_IR_CONSTANT) {
        xdc_ir_type target = context.bits && context.bits <= e.type.bits ? context : e.type;
        /* A null pointer constant converts portably, so it needs no uintptr_t
         * bridge: it is the declared pointer type applied to the address 0x0.
         * A nonzero address keeps its explicit integral conversion below. The
         * type is the one the context declares, whether the constant is
         * compared with a pointer or stored into one. */
        xdc_type_id spelled = pointer_literal != XDC_TYPE_NONE ? pointer_literal : pointer_destination;
        if (display(p) && !p->byte_addresses && !e.immediate && target.kind == XDC_IR_POINTER && spelled != XDC_TYPE_NONE)
            return xdc_append(&p->text, "(") && graph_type(p, spelled, false, 0) && xdc_append(&p->text, ")") && xdc_printf(&p->text, "0x%" PRIx64, e.immediate);
        if (display(p) && !p->byte_addresses && target.kind == XDC_IR_POINTER && e.immediate)
            return xdc_append(&p->text, "(") && type(p, target) && xdc_append(&p->text, ")(uintptr_t)") && literal(p, e.immediate, integer_type(target.bits, false));
        return literal(p, e.immediate, target);
    }
    /* Byte offset added to a typed pointer: C pointer arithmetic in elements. */
    if (display(p) && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB) && e.input_count == 2 && context.kind == XDC_IR_POINTER && context.pointee_bits &&
        context.pointee_bits % 8 == 0 && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT) {
        xdc_ir_type left_type;
        uint64_t size = context.pointee_bits / 8, k = p->ast.expressions[e.inputs[1]].immediate & xdc_pc_width_mask(e.type.bits);
        const xdc_ast_expression *left = p->ast.expressions + e.inputs[0];
        bool typed = declared_expression_type(p, e.inputs[0], &left_type, 0);
        if (!typed && left->op == XDC_IR_LOAD) {
            left_type = memory_type(p, left->inputs[0], left->type);
            typed = true;
        }
        if (typed && left_type.kind == XDC_IR_POINTER && left_type.pointee_bits == context.pointee_bits && k % size == 0 && k / size < (UINT64_C(1) << 31)) {
            bool parens = parent > 10;
            return (!parens || xdc_append(&p->text, "(")) && expression(p, e.inputs[0], 10, left_type, depth + 1) &&
                   xdc_append(&p->text, e.op == XDC_IR_ADD ? " + " : " - ") && small_count(p, k / size) && (!parens || xdc_append(&p->text, ")"));
        }
    }
    /* The complete object read through a loader slot, used as void *.
     * Preserve materialized loads, which may have other uses. */
    if (display(p) && p->options->data_slot && context.kind == XDC_IR_POINTER && !context.pointee_bits && e.op == XDC_IR_LOAD &&
        e.type.bits == context.bits && e.source < p->graph->node_count && p->inline_load[e.source]) {
        const xdc_ast_expression *address = p->ast.expressions + e.inputs[0];
        if (address->op == XDC_IR_LOAD && address->type.bits == context.bits && address->source < p->graph->node_count && p->inline_load[address->source]) {
            const char *name = data_object(p, address->inputs[0], context.bits, true);
            if (name) return xdc_append(&p->text, name);
        }
    }
    /* A load from a typed pointer member already has that pointer type: the
     * printed text is a pointer expression however the graph view carries its
     * bits, so a conversion to a different pointer type below is a plain
     * pointer conversion and needs no integral bridge. */
    if (display(p) && e.op == XDC_IR_LOAD && context.kind == XDC_IR_POINTER && e.type.kind != XDC_IR_POINTER && e.type.bits == context.bits) {
        xdc_ir_type member = memory_type(p, e.inputs[0], e.type);
        if (member.kind == XDC_IR_POINTER && member.bits == e.type.bits) e.type = member;
    }
    /* A record pointer plus a member offset in a pointer context: an array
     * member decays (ptr->arr), any other member is addressed (&ptr->fval). */
    if (display(p) && !p->byte_addresses && context.kind == XDC_IR_POINTER && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB)) {
        xdc_ast_id base;
        int64_t offset;
        if (pointer_offset(p, id, &base, &offset, 0) && base != id && offset > 0 && p->ast.expressions[base].op == XDC_AST_LEAF) {
            const xdc_source_type_binding *binding = type_binding(p, p->ast.expressions[base].source);
            const xdc_type_node *pointer = binding && !binding->indirect ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type)) : NULL;
            const xdc_type_node *record = pointer && pointer->kind == XDC_TYPE_POINTER && !pointer->relative
                                              ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, pointer->element))
                                              : NULL;
            for (size_t i = 0; record && (record->kind == XDC_TYPE_STRUCT || record->kind == XDC_TYPE_UNION) && i < record->field_count; i++) {
                const xdc_type_field *field = record->fields + i;
                if (field->offset != (uint64_t)offset || field->bit_width || !field->name) continue;
                const xdc_type_node *ft = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, field->type));
                const xdc_type_node *element =
                    ft && ft->kind == XDC_TYPE_ARRAY ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, ft->element)) : NULL;
                bool decays = element && element->sized && element->size * 8 == context.pointee_bits;
                bool parens = parent > 12;
                return (!parens || xdc_append(&p->text, "(")) && (decays || xdc_append(&p->text, "&")) &&
                       expression(p, base, 13, p->ast.expressions[base].type, depth + 1) && xdc_append(&p->text, "->") && source_identity(p, field->name) &&
                       (!parens || xdc_append(&p->text, ")"));
            }
        }
    }
    if (e.op == XDC_IR_UMULH)
        return xdc_append(&p->text, "(uint64_t)(") && unsigned_product(p, e.inputs[0], e.inputs[1], depth) && xdc_append(&p->text, " >> 64)");
    if (e.op == XDC_IR_UREM128)
        return xdc_append(&p->text, "(uint64_t)(") && unsigned_pair(p, e.inputs[0], e.inputs[1], false, depth) &&
               xdc_append(&p->text, " % ") && unsigned_pair(p, e.inputs[2], e.inputs[3], true, depth) &&
               xdc_append(&p->text, e.immediate ? " >> 64)" : ")");
    if (e.op == XDC_IR_CLZ || e.op == XDC_IR_RBIT) {
        const xdc_ast_expression *operand = p->ast.expressions + e.inputs[0];
        const bool trailing = e.op == XDC_IR_CLZ && operand->op == XDC_IR_RBIT;
        return xdc_printf(&p->text, "%s%u(", trailing ? "CTZ" : e.op == XDC_IR_CLZ ? "CLZ" : "RBIT", e.type.bits) &&
               expression(p, trailing ? operand->inputs[0] : e.inputs[0], 0, e.type, depth + 1) && xdc_append(&p->text, ")");
    }
    /* A record pointer where a pointer to its first member's scalar type is
     * expected is that member's address (Ghidra: &out->base). */
    if (display(p) && !p->byte_addresses && context.kind == XDC_IR_POINTER && context.pointee_bits && e.op == XDC_AST_LEAF && e.source < p->graph->node_count &&
        e.type.bits == context.bits) {
        const xdc_source_type_binding *binding = type_binding(p, e.source);
        const xdc_type_node *pointer = binding && !binding->indirect ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type)) : NULL;
        xdc_type_id record = pointer && pointer->kind == XDC_TYPE_POINTER ? xdc_type_unalias(p->options->types, pointer->element) : XDC_TYPE_NONE;
        const xdc_type_node *rn = record != XDC_TYPE_NONE ? xdc_type_get(p->options->types, record) : NULL;
        member_path path = {0};
        path.want = integer_type(context.pointee_bits, context.pointee_signed);
        path.want_set = true;
        if (rn && (rn->kind == XDC_TYPE_STRUCT || rn->kind == XDC_TYPE_UNION) && find_member(p->options->types, record, 0, context.pointee_bits, &path) && path.count &&
            path.scalar.kind == XDC_IR_INTEGER && path.scalar.bits == context.pointee_bits && path.scalar.is_signed == context.pointee_signed) {
            bool parens = parent > 12;
            return (!parens || xdc_append(&p->text, "(")) && xdc_append(&p->text, "&") && expression(p, id, 13, e.type, depth + 1) && print_member_path(p, &path, true) &&
                   (!parens || xdc_append(&p->text, ")"));
        }
    }
    if (display(p) && !p->byte_addresses && context.bits && e.type.bits && (context.kind == XDC_IR_POINTER || e.type.kind == XDC_IR_POINTER) &&
        (context.kind != e.type.kind || context.pointee_bits != e.type.pointee_bits || context.pointee_signed != e.type.pointee_signed)) {
        /* The declarator comes from the source type graph where the context is
         * a declared object whose pointer type the graph view cannot spell. */
        bool declared = context.kind == XDC_IR_POINTER && pointer_destination != XDC_TYPE_NONE;
        /* Only an integer/pointer conversion needs the explicit integral
         * bridge; one pointer type to another is a plain conversion in C. */
        bool bridge = context.kind != e.type.kind;
        const bool parens = parent > 12 && p->options->cplusplus; /* A subscript or a member may follow. */
        return xdc_append(&p->text, parens ? "((" : "(") && (declared ? graph_type(p, pointer_destination, false, 0) : type(p, context)) && xdc_append(&p->text, ")") &&
               (!bridge || xdc_append(&p->text, "(uintptr_t)")) && expression(p, id, 12, e.type, depth + 1) && (!parens || xdc_append(&p->text, ")"));
    }
    if (e.op == XDC_AST_LEAF && e.source < p->graph->node_count && fp_operation(p->graph->nodes[e.source].op) && p->inline_fp[e.source])
        return fp_expression(p, e.source, parent, depth + 1);
    {
        char input[64];
        if (e.op == XDC_AST_LEAF && register_input(p, e.source, input, sizeof(input))) return xdc_append(&p->text, input);
    }
    if (display(p) && p->options->exact_negation && parent && cast_width != e.type.bits && e.op == XDC_AST_LEAF && e.type.kind == XDC_IR_INTEGER && e.type.bits > 1 && e.source < p->graph->node_count &&
        p->names[e.source]) {
        /* A 32-bit update kept in the 64-bit variable of its loop: C would
         * otherwise compute with all 64 bits. */
        const xdc_ir_id held = held_variable(p, e.source);
        if (held != XDC_IR_NONE && held != e.source && p->locals[held].kind == XDC_IR_INTEGER && p->locals[held].bits > e.type.bits)
            return xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, false)) && xdc_append(&p->text, ")") && expression(p, id, 0, e.type, depth + 1);
    }
    if (e.op == XDC_AST_LEAF && e.source < p->graph->node_count && p->graph->nodes[e.source].op == XDC_IR_RETURN_ADDRESS)
        return xdc_append(&p->text, p->options->msvc_syntax ? "(uintptr_t)_ReturnAddress()" : "(uintptr_t)__builtin_return_address(0)");
    if (e.op == XDC_AST_LEAF && e.source < p->graph->node_count && p->graph->nodes[e.source].op == XDC_IR_SEGMENT_BASE) {
        if (p->graph->nodes[e.source].immediate == XDC_SEGMENT_DS16) return xdc_append(&p->text, "DS16()");
        if (p->graph->nodes[e.source].immediate >= 2) return p->options->variadic ? xdc_append(&p->text, p->graph->nodes[e.source].immediate == 4 ? "va_vectors" : p->graph->nodes[e.source].immediate == 3 ? "va_saved" : "va_area") : fail(p, "unbound variable argument area", e.source);
        if (!display(p)) return fail(p, "thread segment base has no executable source form", e.source);
        return xdc_append(&p->text, p->graph->nodes[e.source].immediate ? "in_GS_OFFSET" : "in_FS_OFFSET");
    }
    if (e.op == XDC_AST_LEAF || (e.op == XDC_IR_LOAD && !p->inline_load[e.source])) {
        if (e.source >= p->graph->node_count || !p->names[e.source]) return fail(p, "unbound source value", e.source);
        if (p->late && p->graph->nodes[e.source].op == XDC_IR_PHI && !p->needed[e.source] && !p->late[e.source]) {
            p->late[e.source] = 1;
            p->late_found = true;
        }
        if (p->late && p->late[e.source] == 2 && p->graph->nodes[e.source].op == XDC_IR_PHI)
            for (size_t k = 0; k < p->graph->nodes[e.source].input_count; k++)
                if (update_only(p, e.source, k)) return fail(p, "observable undefined source value", e.source);
        if (p->late && p->merged && p->merged[e.source] != XDC_IR_NONE && p->late[p->merged[e.source]] == 2 &&
            (p->current_statement == e.source || (p->current_statement < p->graph->node_count ? runs_before(p->graph, p->current_statement, e.source)
                                                  : p->on_edge ? p->edge_from != p->graph->nodes[e.source].block && !xdc_ir_dominates(p->graph, p->graph->nodes[e.source].block, p->edge_from)
                                                               : p->block != p->graph->nodes[e.source].block && !xdc_ir_dominates(p->graph, p->graph->nodes[e.source].block, p->block)))) {
            /* The update stands for the join itself, before its first run. */
            const xdc_ir_id join = p->merged[e.source];
            for (size_t k = 0; k < p->graph->nodes[join].input_count; k++)
                if (update_only(p, join, k)) return fail(p, "observable undefined source value", e.source);
        }
        xdc_type_id record;
        if (display(p) && aggregate_carrier(p, e.source, &record)) {
            member_path whole = {0};
            if (e.type.kind == XDC_IR_INTEGER && e.type.bits == 64 && p->names[e.source] &&
                parameter_member(p->options->types, record, 0, 64, XDC_IR_INTEGER, &whole, 0) && whole.count)
                return xdc_append(&p->text, p->names[e.source]) && print_member_path(p, &whole, false);
            return fail(p, "aggregate register value has no exact member projection", e.source);
        }
        if (e.op == XDC_IR_LOAD || fp_operation(p->graph->nodes[e.source].op)) {
            p->load_uses[e.source]++;
            p->load_use_block[e.source] = p->on_edge ? p->edge_from : p->block;
            p->load_use_node[e.source] = p->current_statement;
            /* Bit 0: lazily evaluated use; bit 1: phi copy on a CFG edge. */
            p->load_conditional[e.source] |= (p->lazy_expression ? 1 : 0) | (p->on_edge ? 2 : 0);
        }
        /* A variable of a floating phi, or the update stored in it. */
        const xdc_ir_id kept = display(p) ? held_variable(p, e.source) : XDC_IR_NONE;
        if (kept != XDC_IR_NONE && p->locals[kept].kind == XDC_IR_FLOAT && e.type.kind != XDC_IR_FLOAT)
            return xdc_printf(&p->text, "FLOAT%u_RAW_BITS(%s)", p->locals[kept].bits / 8, p->names[e.source]);
        return (!display(p) || !p->byte_addresses || e.type.kind != XDC_IR_POINTER || xdc_append(&p->text, "(uintptr_t)")) && xdc_append(&p->text, p->names[e.source]);
    }
    if (e.op == XDC_IR_LOAD) {
        if (display(p)) {
            if (e.type.kind == XDC_IR_INTEGER && !p->options->data_slot_needs_access) {
                const char *name = data_object(p, e.inputs[0], e.type.bits, false);
                if (name) return xdc_printf(&p->text, "((uintptr_t)&%s)", name);
            }
            if (e.type.kind == XDC_IR_FLOAT && e.type.bits == 80) {
                uint8_t bytes[10];
                if (xdc_readonly_x87(p->graph, e.source, p->options->image_regions[1], p->options->image_counts[1], bytes)) {
                    char text[80];
                    if (!xdc_float_literal_x87(bytes, text, sizeof(text))) return fail(p, "cannot format x87 literal", e.source);
                    /* Parenthesize negative literals even under unary minus. */
                    return text[0] == '-' ? xdc_printf(&p->text, "(%s)", text) : xdc_append(&p->text, text);
                }
            }
            xdc_ir_type recovered = memory_type(p, e.inputs[0], e.type);
            if (recovered.kind == XDC_IR_FLOAT && e.type.kind != XDC_IR_FLOAT)
                return xdc_printf(&p->text, "FLOAT%u_RAW_BITS(", e.type.bits / 8) && lvalue(p, e.inputs[0], recovered, depth + 1) && xdc_append(&p->text, ")");
            bool cast = recovered.is_signed != e.type.is_signed &&
                        !(context.kind == XDC_IR_INTEGER && context.bits == recovered.bits && context.is_signed == recovered.is_signed);
            /* A variable declared as a pointer counts elements where an address counts bytes. */
            if (p->byte_addresses && !cast && parent > 0 && parent < 12 && (e.type.kind == XDC_IR_POINTER || recovered.kind == XDC_IR_POINTER) && !xdc_append(&p->text, "(uintptr_t)")) return false;
            return (!cast || (xdc_append(&p->text, "(") && type(p, e.type) && xdc_append(&p->text, ")("))) && lvalue(p, e.inputs[0], e.type, depth + 1) &&
                   (!cast || xdc_append(&p->text, ")"));
        }
        return xdc_printf(&p->text, "xdc_load_le_%u(", e.type.bits) && expression(p, e.inputs[0], 0, p->ast.expressions[e.inputs[0]].type, depth + 1) &&
               xdc_append(&p->text, ")");
    }
    if (e.op == XDC_AST_UDIV || e.op == XDC_AST_UREM) {
        bool parentheses = parent > 11;
        xdc_ir_type unsigned_type = integer_type(e.type.bits, false);
        /* Truncate the numerator to its original unsigned bit width before
         * division/remainder. Integer promotions of narrow inputs and signed
         * declarations must not change the operation's unsigned domain. */
        /* A narrow divisor declared signed is promoted to int with its sign,
         * so it is truncated like the numerator. */
        return (!parentheses || xdc_append(&p->text, "(")) && cast_expression(p, e.inputs[0], unsigned_type, depth + 1) &&
               xdc_append(&p->text, e.op == XDC_AST_UDIV ? " / " : " % ") &&
               ((p->graph->address16 || p->options->exact_negation) && e.type.bits < 32 ? cast_expression(p, e.inputs[1], unsigned_type, depth + 1) : expression(p, e.inputs[1], 12, unsigned_type, depth + 1)) &&
               (!parentheses || xdc_append(&p->text, ")"));
    }
    if (display(p)) {
        xdc_ast_id x;
        unsigned k = power_quotient(p, id, &x);
        if (k) {
            xdc_ir_type signed_type = integer_type(e.type.bits, true), declared;
            bool signed_value = declared_expression_type(p, x, &declared, 0) && declared.bits == e.type.bits && declared.is_signed;
            bool parentheses = parent > 11;
            return (!parentheses || xdc_append(&p->text, "(")) &&
                   (signed_value ? expression(p, x, 11, signed_type, depth + 1) : cast_expression(p, x, signed_type, depth + 1)) &&
                   xdc_printf(&p->text, " / %u", 1u << k) && (!parentheses || xdc_append(&p->text, ")"));
        }
    }
    if (display(p)) {
        xdc_ast_id x;
        unsigned k = power_remainder(p, id, &x);
        if (k) {
            xdc_ir_type signed_type = integer_type(e.type.bits, true), declared;
            bool signed_value = declared_expression_type(p, x, &declared, 0) && declared.bits == e.type.bits && declared.is_signed;
            bool parentheses = parent > 11;
            return (!parentheses || xdc_append(&p->text, "(")) &&
                   (signed_value ? expression(p, x, 11, signed_type, depth + 1) : cast_expression(p, x, signed_type, depth + 1)) &&
                   xdc_printf(&p->text, " %% %u", 1u << k) && (!parentheses || xdc_append(&p->text, ")"));
        }
    }
    /* DISPLAY: x - (x / c) * c with a signed division is x % c (C99
     * truncating division makes the identity exact). */
    if (display(p) && e.op == XDC_IR_SUB && e.input_count == 2 && p->ast.expressions[e.inputs[1]].op == XDC_IR_MUL && p->ast.expressions[e.inputs[1]].input_count == 2) {
        const xdc_ast_expression *m = p->ast.expressions + e.inputs[1];
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_id divisor = signed_remainder_divisor(p, &e, m->inputs[side], m->inputs[side ^ 1]);
            if (divisor == XDC_IR_NONE) continue;
            bool parentheses = parent > 11, ok = !parentheses || xdc_append(&p->text, "(");
            xdc_ir_type signed_type = integer_type(e.type.bits, true);
            for (unsigned i = 0; ok && i < 2; i++) {
                if (i) ok = xdc_append(&p->text, " % ");
                xdc_ast_id operand = i ? divisor : e.inputs[0];
                xdc_ir_type declared;
                bool signed_value = declared_expression_type(p, operand, &declared, 0) && declared.bits == e.type.bits && declared.is_signed;
                if (ok)
                    ok = p->ast.expressions[operand].op == XDC_IR_CONSTANT || signed_value ? expression(p, operand, 11 + i, signed_type, depth + 1)
                                                                                           : cast_expression(p, operand, signed_type, depth + 1);
            }
            return ok && (!parentheses || xdc_append(&p->text, ")"));
        }
    }
    if (e.op == XDC_IR_SDIV) {
        if (e.type.bits == 1) return fail(p, "one-bit signed division has no source scalar representation", e.source);
        if (!display(p))
            return xdc_printf(&p->text, "xdc_sdiv_%u(", e.type.bits) && expression(p, e.inputs[0], 0, p->ast.expressions[e.inputs[0]].type, depth + 1) &&
                   xdc_append(&p->text, ", ") && expression(p, e.inputs[1], 0, p->ast.expressions[e.inputs[1]].type, depth + 1) && xdc_append(&p->text, ")");
        bool parentheses = parent > 11, ok = !parentheses || xdc_append(&p->text, "(");
        xdc_ir_type signed_type = integer_type(e.type.bits, true);
        for (unsigned i = 0; ok && i < 2; i++) {
            if (i) ok = xdc_append(&p->text, " / ");
            xdc_ir_type declared;
            bool signed_value = declared_expression_type(p, e.inputs[i], &declared, 0) && declared.bits == e.type.bits && declared.is_signed;
            if (ok)
                ok = p->ast.expressions[e.inputs[i]].op == XDC_IR_CONSTANT || signed_value ? expression(p, e.inputs[i], 11 + i, signed_type, depth + 1)
                                                                                           : cast_expression(p, e.inputs[i], signed_type, depth + 1);
        }
        return ok && (!parentheses || xdc_append(&p->text, ")"));
    }
    bool binary = e.input_count == 2;
    const char *symbol = NULL;
    switch (e.op) {
        case XDC_IR_ADD: symbol = " + "; break;
        case XDC_IR_SUB: symbol = " - "; break;
        case XDC_IR_MUL: symbol = " * "; break;
        case XDC_IR_AND: symbol = e.type.bits == 1 ? " && " : " & "; break;
        case XDC_IR_OR: symbol = e.type.bits == 1 ? " || " : " | "; break;
        case XDC_IR_XOR: symbol = " ^ "; break;
        case XDC_IR_SHL: symbol = " << "; break;
        case XDC_IR_LSHR:
        case XDC_IR_ASHR: symbol = " >> "; break;
        case XDC_IR_EQ: symbol = " == "; break;
        case XDC_IR_NE: symbol = " != "; break;
        case XDC_IR_ULT:
        case XDC_IR_SLT:
        case XDC_IR_SUB_BORROW: symbol = " < "; break;
        case XDC_IR_ULE:
        case XDC_IR_SLE: symbol = " <= "; break;
        default: binary = false; break;
    }
    /* DISPLAY writes a constant subtracted from a signed value as addition of
     * its negation (Ghidra: x + -c; unsigned keeps x - c). This is the same modular SUB expression; EXEC
     * keeps its explicit unsigned subtraction and no AST facts change. The
     * hexadecimal literal must fit signed int before unary minus; otherwise
     * C integer promotions can wrap it at 32 bits before a 64-bit addition. */
    if (display(p) && e.op == XDC_IR_SUB && e.type.kind == XDC_IR_INTEGER && e.type.bits >= 16) {
        const xdc_ast_expression right = p->ast.expressions[e.inputs[1]];
        xdc_ir_type left;
        if (declared_expression_type(p, e.inputs[0], &left, 0) && left.kind == XDC_IR_INTEGER && left.bits == e.type.bits && left.is_signed &&
            right.op == XDC_IR_CONSTANT && right.immediate <= INT32_MAX && right.immediate < (UINT64_C(1) << (e.type.bits - 1)))
            symbol = " + -";
        /* Ghidra keeps an addition of a negative constant as "+ -c" (only a
         * true subtraction prints "- c"): an AST SUB canonicalized from an IR
         * ADD of a signed value, or synthesized index arithmetic. */
        bool from_add = e.source == XDC_IR_NONE || (e.source < p->graph->node_count && p->graph->nodes[e.source].op == XDC_IR_ADD);
        if (from_add && right.op == XDC_IR_CONSTANT && right.immediate <= INT32_MAX && right.immediate < (UINT64_C(1) << (e.type.bits - 1)) &&
            (e.source == XDC_IR_NONE || (declared_expression_type(p, e.inputs[0], &left, 0) && left.kind == XDC_IR_INTEGER && left.is_signed)))
            symbol = " + -";
    }
    unsigned prec = precedence(&e);
    /* Half of a 64-bit value is given its own width: the shift alone has the
     * wide type, and beside a signed value C would compute in that. */
    const bool half = printed_half(p, &e);
    if (half) prec = 12;
    bool parens = prec < parent;
    if (parens && !xdc_append(&p->text, "(")) return false;
    bool ok = true;
    /* Ghidra orders two incoming values of a commutative operation by their
     * storage location (for example RDX before RSI on x86-64). */
    if (display(p) && binary && symbol && p->options->parameter_keys && e.input_count == 2 &&
        (e.op == XDC_IR_ADD || e.op == XDC_IR_MUL || e.op == XDC_IR_AND || e.op == XDC_IR_OR || e.op == XDC_IR_XOR)) {
        uint64_t key[2];
        bool keyed = true;
        for (unsigned side = 0; side < 2 && keyed; side++) {
            xdc_ast_id id2 = e.inputs[side];
            for (unsigned steps = 0; steps < 4 && id2 < p->ast.count; steps++) {
                const xdc_ast_expression *c = p->ast.expressions + id2;
                if ((c->op == XDC_IR_SEXT || c->op == XDC_IR_ZEXT || c->op == XDC_IR_TRUNC) && c->input_count == 1) id2 = c->inputs[0];
                else break;
            }
            const xdc_ast_expression *leaf = p->ast.expressions + id2;
            keyed = false;
            for (size_t k = 0; leaf->op == XDC_AST_LEAF && k < p->options->parameter_count; k++)
                if (p->options->parameters[k] == leaf->source) {
                    key[side] = p->options->parameter_keys[k];
                    keyed = true;
                }
        }
        if (keyed && key[1] < key[0]) {
            xdc_ast_id swap = e.inputs[0];
            e.inputs[0] = e.inputs[1];
            e.inputs[1] = swap;
        }
    }
    if (binary && symbol) {
        unsigned operand_parent[2] = {prec, prec + 1};
        if (display(p) && e.type.bits == 1 && (e.op == XDC_IR_AND || e.op == XDC_IR_OR)) operand_parent[0]++;
        if (display(p) && e.type.bits > 1 && (e.op == XDC_IR_AND || e.op == XDC_IR_OR || e.op == XDC_IR_XOR))
            for (unsigned i = 0; i < 2; i++) {
                const xdc_ast_expression *child = p->ast.expressions + e.inputs[i];
                if (child->op != e.op && child->type.bits > 1 && (child->op == XDC_IR_AND || child->op == XDC_IR_OR || child->op == XDC_IR_XOR)) operand_parent[i] = 7;
            }
        xdc_ir_type operand = p->ast.expressions[e.inputs[0]].type;
        /* A constant left operand takes its partner's view (e.g. numeric bytes). */
        if (display(p) && p->ast.expressions[e.inputs[0]].op == XDC_IR_CONSTANT && p->ast.expressions[e.inputs[1]].op != XDC_IR_CONSTANT &&
            p->ast.expressions[e.inputs[1]].type.bits == operand.bits)
            operand.numeric = p->ast.expressions[e.inputs[1]].type.numeric;
        xdc_ir_type declared_left, declared_right;
        bool left_known = declared_expression_type(p, e.inputs[0], &declared_left, 0);
        bool right_known = declared_expression_type(p, e.inputs[1], &declared_right, 0);
        bool signed_compare = e.op == XDC_IR_SLT || e.op == XDC_IR_SLE;
        const bool exact = display(p) && p->options->exact_negation;
        if (exact) {
            left_known = left_known && stated_type(p, e.inputs[0]);
            right_known = right_known && stated_type(p, e.inputs[1]);
        }
        bool compare = (e.op >= XDC_IR_EQ && e.op <= XDC_IR_SLE) || e.op == XDC_IR_SUB_BORROW;
        /* Integer arithmetic over a pointer's value: C would scale a typed
         * pointer, and has no such operation at all for a mask or a shift. */
        if (display(p) && !compare && operand.kind != XDC_IR_POINTER && p->ast.expressions[e.inputs[1]].type.kind == XDC_IR_POINTER) operand = integer_type(operand.bits, false);
        if (display(p) && !compare && operand.kind == XDC_IR_POINTER && context.kind != XDC_IR_POINTER) operand = integer_type(operand.bits, false);
        if (compare) operand.is_signed = signed_compare || ((e.op == XDC_IR_EQ || e.op == XDC_IR_NE) && operand.is_signed);
        /* An equality against a constant is spelled in the view of the value
         * it compares, not of the carrier the value was read through: the
         * variable's own declared type decides (Ghidra: cVar1 == '\0'). The
         * value must be one that is read -- a variable, a memory read, or one
         * of those narrowed back to its own width. A computed one carries no
         * declaration of a view: sbyte pins `Var1 == 10` for a declared int1,
         * and arithmetic over it is no more a character than it is. */
        if (display(p) && (e.op == XDC_IR_EQ || e.op == XDC_IR_NE) && left_known && declared_left.kind == XDC_IR_INTEGER && declared_left.bits == operand.bits &&
            p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT &&
            (p->ast.expressions[e.inputs[0]].op == XDC_AST_LEAF || p->ast.expressions[e.inputs[0]].op == XDC_IR_LOAD ||
             p->ast.expressions[e.inputs[0]].op == XDC_IR_TRUNC)) {
            operand.is_signed = declared_left.is_signed;
            operand.numeric = declared_left.numeric;
        }
        /* Pointer (in)equality compares in the pointer view of a PHI variable. */
        if (display(p) && (e.op == XDC_IR_EQ || e.op == XDC_IR_NE) && left_known && declared_left.kind == XDC_IR_POINTER && declared_left.bits == operand.bits &&
            p->ast.expressions[e.inputs[0]].op == XDC_AST_LEAF)
            operand = declared_left;
        /* An unsigned ordering of a pointer variable is a pointer comparison. */
        bool pointer_compare = false;
        if (display(p) && (e.op == XDC_IR_ULT || e.op == XDC_IR_ULE || e.op == XDC_IR_EQ || e.op == XDC_IR_NE) && left_known && declared_left.kind == XDC_IR_POINTER &&
            declared_left.bits == operand.bits && (p->ast.expressions[e.inputs[0]].op == XDC_AST_LEAF || p->ast.expressions[e.inputs[0]].op == XDC_IR_LOAD)) {
            operand = declared_left;
            pointer_compare = true;
        }
        if (display(p) && (e.op == XDC_IR_EQ || e.op == XDC_IR_NE)) {
            xdc_ast_expression left = p->ast.expressions[e.inputs[0]], right = p->ast.expressions[e.inputs[1]];
            xdc_ast_id base;
            int64_t offset;
            if (left.op == XDC_IR_LOAD && left.type.bits == 8 && right.op == XDC_IR_CONSTANT && right.immediate < 128 &&
                pointer_offset(p, left.inputs[0], &base, &offset, 0) && p->ast.expressions[base].type.pointee_bits == 8 && p->ast.expressions[base].type.pointee_signed)
                operand.is_signed = true;
        }
        /* A constant compared against a pointer is spelled in that pointer's
         * declared source type (Ghidra: "loopvar != (int4 **)0x0"). */
        xdc_type_id literal_type[2] = {XDC_TYPE_NONE, XDC_TYPE_NONE};
        if (display(p) && compare && operand.kind == XDC_IR_POINTER)
            for (unsigned side = 0; side < 2; side++)
                if (p->ast.expressions[e.inputs[side]].op == XDC_IR_CONSTANT && p->ast.expressions[e.inputs[side ^ 1]].op != XDC_IR_CONSTANT)
                    declared_pointer_type(p, e.inputs[side ^ 1], literal_type + side);
        bool wrap = (!display(p) || p->bitvector_arithmetic) && !compare && e.type.bits > 1;
        /* Machine operations wrap before a following comparison, division,
         * shift or extension. Force unsigned arithmetic on the left, then
         * restore the signed view declared_expression_type reports. A single
         * unsigned operand suffices at full width (only the left for <<). */
        bool modular = false;
        if (exact && p->options->standard_types && !p->options->cplusplus && !wrap && !p->byte_addresses && e.type.kind == XDC_IR_INTEGER &&
            (e.type.bits == 32 || e.type.bits == 64) && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL || e.op == XDC_IR_SHL)) {
            const bool lhs = left_known && declared_left.kind == XDC_IR_INTEGER && declared_left.bits == e.type.bits &&
                             p->ast.expressions[e.inputs[0]].op != XDC_IR_CONSTANT;
            const bool rhs = right_known && declared_right.kind == XDC_IR_INTEGER && declared_right.bits == e.type.bits &&
                             p->ast.expressions[e.inputs[1]].op != XDC_IR_CONSTANT;
            const xdc_ast_expression *a = p->ast.expressions + e.inputs[0], *b = p->ast.expressions + e.inputs[1];
            const bool computed = a->op == XDC_IR_ADD || a->op == XDC_IR_SUB || a->op == XDC_IR_MUL ||
                                  b->op == XDC_IR_ADD || b->op == XDC_IR_SUB || b->op == XDC_IR_MUL;
            modular = e.op == XDC_IR_SHL ? ((lhs && declared_left.is_signed) || (!lhs && computed))
                                         : ((lhs || rhs || computed) && (!lhs || declared_left.is_signed) && (!rhs || declared_right.is_signed));
        }
        /* Narrow operands of == are promoted: both sides need one view. */
        bool force[2] = {false, false};
        if (exact && (e.op == XDC_IR_EQ || e.op == XDC_IR_NE) && !pointer_compare && operand.kind == XDC_IR_INTEGER && (operand.bits == 8 || operand.bits == 16)) {
            const xdc_ir_type *declared[2] = {&declared_left, &declared_right};
            const bool known[2] = {left_known, right_known};
            for (unsigned side = 0; side < 2; side++)
                force[side] = p->ast.expressions[e.inputs[side]].op != XDC_IR_CONSTANT &&
                              !(known[side] && declared[side]->kind == XDC_IR_INTEGER && declared[side]->bits == operand.bits && declared[side]->is_signed == operand.is_signed);
        }
        xdc_ast_id saved_narrow[2] = {p->narrow_operands[0], p->narrow_operands[1]};
        if (display(p) && !wrap && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL)) {
            p->narrow_operands[0] = e.inputs[0];
            p->narrow_operands[1] = e.inputs[1];
        } else p->narrow_operands[0] = p->narrow_operands[1] = XDC_IR_NONE;
        if (wrap || modular) ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, modular)) && xdc_append(&p->text, ")(");
        if (ok && signed_compare && !display(p)) {
            /* Sign-bit bias compares two's-complement encodings without a
             * host implementation-defined conversion to a signed integer. */
            uint64_t sign = UINT64_C(1) << (operand.bits - 1);
            ok = xdc_append(&p->text, "((") && expression(p, e.inputs[0], 0, operand, depth + 1) &&
                 xdc_printf(&p->text, ") ^ UINT64_C(0x%" PRIx64 "))%s((", sign, symbol) && expression(p, e.inputs[1], 0, operand, depth + 1) &&
                 xdc_printf(&p->text, ") ^ UINT64_C(0x%" PRIx64 "))", sign);
        } else if (ok && e.op == XDC_IR_ASHR && !display(p)) {
            /* All graph shift counts are proven in range by analysis. The
             * helper supplies arithmetic fill using unsigned operations. */
            ok = xdc_printf(&p->text, "xdc_ashr_%u(", e.type.bits) && expression(p, e.inputs[0], 0, operand, depth + 1) && xdc_append(&p->text, ", ") &&
                 expression(p, e.inputs[1], 0, p->ast.expressions[e.inputs[1]].type, depth + 1) && xdc_append(&p->text, ")");
        } else if (ok) {
            /* What a right shift brings in is told by the operand's own width
             * and sign, not by the type its text happens to have. */
            const bool right_shift = wrap && exact && (e.op == XDC_IR_LSHR || e.op == XDC_IR_ASHR) && operand.kind == XDC_IR_INTEGER &&
                                     (operand.bits == 8 || operand.bits == 16 || operand.bits == 32 || operand.bits == 64) &&
                                     (e.op == XDC_IR_ASHR ? operand.bits == 64 || !left_known || declared_left.kind != XDC_IR_INTEGER || declared_left.bits != operand.bits || !declared_left.is_signed
                                                          : operand.bits < 64 && (!left_known || declared_left.kind != XDC_IR_INTEGER || declared_left.bits != operand.bits || declared_left.is_signed));
            if (modular) ok = exact_cast(p, e.inputs[0], integer_type(e.type.bits, false), depth + 1);
            else if (right_shift)
                ok = xdc_append(&p->text, e.op == XDC_IR_ASHR ? "(int64_t)" : "(uint64_t)") && exact_cast(p, e.inputs[0], integer_type(operand.bits, e.op == XDC_IR_ASHR), depth + 1);
            else if (wrap) ok = xdc_append(&p->text, "(uint64_t)(") && expression(p, e.inputs[0], 0, operand, depth + 1) && xdc_append(&p->text, ")");
            else if (display(p) && ((compare && !pointer_compare && e.op != XDC_IR_EQ && e.op != XDC_IR_NE && p->ast.expressions[e.inputs[0]].op != XDC_IR_CONSTANT &&
                                     (!left_known || declared_left.is_signed != operand.is_signed)) ||
                                    ((e.op == XDC_IR_ASHR || (signed_compare && !pointer_compare)) && unsigned_factor(p, e.inputs[0])) ||
                                    (e.op == XDC_IR_ASHR && (!left_known || !declared_left.is_signed || declared_left.bits != operand.bits)) ||
                                    (e.op == XDC_IR_LSHR && (!left_known || declared_left.is_signed))))
                ok = (exact ? exact_cast : cast_expression)(p, e.inputs[0], integer_type(operand.bits, e.op == XDC_IR_ASHR || signed_compare), depth + 1);
            else if (force[0]) ok = exact_cast(p, e.inputs[0], integer_type(operand.bits, operand.is_signed), depth + 1);
            /* A variable bit index can select bit 31. Shifting a signed
             * literal into that bit would be undefined in C. */
            else if (display(p) && e.op == XDC_IR_SHL && e.type.bits == 32 && p->ast.expressions[e.inputs[0]].op == XDC_IR_CONSTANT &&
                     p->ast.expressions[e.inputs[0]].immediate == 1 && p->ast.expressions[e.inputs[1]].op != XDC_IR_CONSTANT)
                ok = xdc_append(&p->text, "1u");
            else if (display(p) && e.op == XDC_IR_SHL && e.type.bits == 64 && printed_as_int(p, e.inputs[0], 0))
                ok = xdc_append(&p->text, "(") && type(p, integer_type(64, false)) && xdc_append(&p->text, ")(") && expression(p, e.inputs[0], 0, operand, depth + 1) &&
                     xdc_append(&p->text, ")");
            else {
                p->sign_parent = display(p) && sign_inheriting(e.op);
                p->pointer_literal = literal_type[0];
                ok = (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL) ? arithmetic_operand(p, e.inputs[0], prec, operand, depth + 1)
                                                                                      : expression(p, e.inputs[0], operand_parent[0], operand, depth + 1);
                p->sign_parent = false;
                p->pointer_literal = XDC_TYPE_NONE;
                if (ok && explicit_unsigned(p, &e, 0, sign_context)) ok = unsigned_suffix(p, operand.bits);
            }
            ok = ok && xdc_append(&p->text, symbol);
            bool saved_lazy = p->lazy_expression;
            if (e.type.bits == 1 && (e.op == XDC_IR_AND || e.op == XDC_IR_OR)) p->lazy_expression = true;
            if (ok && display(p) && compare && !pointer_compare && e.op != XDC_IR_EQ && e.op != XDC_IR_NE && p->ast.expressions[e.inputs[1]].op != XDC_IR_CONSTANT &&
                (!right_known || declared_right.is_signed != operand.is_signed))
                ok = (exact ? exact_cast : cast_expression)(p, e.inputs[1], integer_type(operand.bits, signed_compare), depth + 1);
            else if (ok && force[1]) ok = exact_cast(p, e.inputs[1], integer_type(operand.bits, operand.is_signed), depth + 1);
            else if (ok) {
                /* A constant beside a synthesized narrowing keeps the
                 * expression's own (numeric) type. */
                const xdc_ast_expression *l = p->ast.expressions + e.inputs[0];
                xdc_ir_type right = operand;
                if (display(p) && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT && l->op == XDC_IR_TRUNC && l->source == XDC_IR_NONE &&
                    e.type.kind == XDC_IR_INTEGER && !e.type.is_signed)
                    right = e.type;
                p->sign_parent = display(p) && sign_inheriting(e.op);
                p->pointer_literal = literal_type[1];
                ok = (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL) ? arithmetic_operand(p, e.inputs[1], prec + 1, right, depth + 1)
                                                                                      : expression(p, e.inputs[1], operand_parent[1], operand, depth + 1);
                p->sign_parent = false;
                p->pointer_literal = XDC_TYPE_NONE;
                if (ok && explicit_unsigned(p, &e, 1, sign_context)) ok = unsigned_suffix(p, operand.bits);
            }
            p->lazy_expression = saved_lazy;
        }
        p->narrow_operands[0] = saved_narrow[0];
        p->narrow_operands[1] = saved_narrow[1];
        if (ok && (wrap || modular)) ok = xdc_append(&p->text, ")");
    } else switch (e.op) {
            case XDC_IR_BITCAST:
                if (!display(p)) ok = expression(p, e.inputs[0], parent, p->ast.expressions[e.inputs[0]].type, depth + 1);
                else {
                    xdc_ir_id phi = e.type.kind == XDC_IR_FLOAT ? floating_phi_storage(p, e.inputs[0], e.type.bits, 0) : XDC_IR_NONE;
                    const xdc_ast_expression *loaded = p->ast.expressions + e.inputs[0];
                    xdc_ir_type float_view = {e.type.bits, XDC_IR_FLOAT, false, 0, false};
                    if (phi != XDC_IR_NONE) ok = xdc_append(&p->text, p->names[phi]);
                    /* Bits read from memory and used as IEEE: the floating member.
                     * Not where the store it reads is folded into it: only the
                     * value itself is printed then. */
                    else if (e.type.kind == XDC_IR_FLOAT && loaded->op == XDC_IR_LOAD && p->inline_load[loaded->source] &&
                             !(p->load_forward && p->load_forward[loaded->source] != XDC_IR_NONE) &&
                             memory_type(p, loaded->inputs[0], float_view).kind == XDC_IR_FLOAT)
                        ok = lvalue(p, loaded->inputs[0], float_view, depth + 1);
                    else
                        ok = xdc_printf(&p->text, e.type.kind == XDC_IR_FLOAT ? "FLOAT%u_BITS(" : "FLOAT%u_RAW_BITS(", e.type.bits / 8) &&
                             expression(p, e.inputs[0], 0, p->ast.expressions[e.inputs[0]].type, depth + 1) && xdc_append(&p->text, ")");
                }
                break;
            case XDC_AST_NOT: {
                /* DISPLAY follows Ghidra's boolean flip of a floating comparison:
                 * !(a < b) is written b <= a (Ghidra's FLOAT_LESS flip ignores NaN). */
                const xdc_ast_expression *inner = p->ast.expressions + e.inputs[0];
                const xdc_ast_expression *comparison =
                    inner->op == XDC_AST_FP_ORDERED_LT && inner->input_count == 1 && inner->immediate <= 1 ? p->ast.expressions + inner->inputs[0] : NULL;
                if (display(p) && !p->options->exact_negation && comparison && comparison->op == XDC_AST_LEAF && comparison->source < p->graph->node_count &&
                    p->graph->nodes[comparison->source].op == XDC_IR_FP_COMPARE && p->inline_fp[comparison->source]) {
                    const xdc_ir_node *cmp = p->graph->nodes + comparison->source;
                    unsigned left = inner->immediate ? 1 : 2, right = inner->immediate ? 2 : 1;
                    bool parens = parent > 8;
                    ok = (!parens || xdc_append(&p->text, "(")) &&
                         expression(p, value_ast(p, cmp->inputs[left]), 8, p->graph->nodes[cmp->inputs[left]].type, depth + 1) && xdc_append(&p->text, " <= ") &&
                         expression(p, value_ast(p, cmp->inputs[right]), 9, p->graph->nodes[cmp->inputs[right]].type, depth + 1) &&
                         (!parens || xdc_append(&p->text, ")"));
                    break;
                }
                /* The comparison is printed without parentheses of its own. */
                const bool bare = comparison && display(p);
                ok = xdc_append(&p->text, bare ? "!(" : "!") && expression(p, e.inputs[0], bare ? 0 : 12, e.type, depth + 1) && (!bare || xdc_append(&p->text, ")"));
                break;
            }
            case XDC_AST_BYTESWAP: /* The macro converts its operand to the width itself. */
                ok = xdc_printf(&p->text, "BE%u(", e.type.bits) && expression(p, e.inputs[0], 0, integer_type(e.type.bits, false), depth + 1) && xdc_append(&p->text, ")");
                break;
            case XDC_AST_F_NEG:
            case XDC_AST_F_ABS:
                if (display(p))
                    ok = e.op == XDC_AST_F_NEG ? minus_operand(p, e.inputs[0], e.type, depth + 1)
                                               : (p->options->standard_types && !p->options->cplusplus ? xdc_printf(&p->text, "FLOAT%u_ABS(", e.type.bits / 8)
                                                                                                     : xdc_append(&p->text, "ABS(")) &&
                                                 expression(p, e.inputs[0], 0, e.type, depth + 1) && xdc_append(&p->text, ")");
                else {
                    uint64_t sign = UINT64_C(1) << (e.type.bits - 1);
                    ok = xdc_append(&p->text, "(") && expression(p, e.inputs[0], 0, e.type, depth + 1) && xdc_append(&p->text, e.op == XDC_AST_F_NEG ? " ^ " : " & ") &&
                         literal(p, e.op == XDC_AST_F_NEG ? sign : xdc_pc_width_mask(e.type.bits) ^ sign, integer_type(e.type.bits, false)) && xdc_append(&p->text, ")");
                }
                break;
            case XDC_AST_FP_UNORDERED: {
                xdc_ast_expression comparison = p->ast.expressions[e.inputs[0]];
                if (e.input_count != 1 || comparison.op != XDC_AST_LEAF || comparison.source >= p->graph->node_count ||
                    p->graph->nodes[comparison.source].op != XDC_IR_FP_COMPARE)
                    return fail(p, "unbound floating comparison", e.source);
                const xdc_ir_node *cmp = p->graph->nodes + comparison.source;
                if (display(p) && p->inline_fp[comparison.source]) {
                    /* Ghidra's NAN(x) predicate. */
                    bool same = xdc_ir_same_fp_operand(p->graph, cmp->inputs[1], cmp->inputs[2]);
                    bool parens = !same && parent > 3;
                    if (p->options->exact_negation) { /* C proper: only a NaN differs from itself. */
                        parens = parent > (same ? 7u : 2u);
                        ok = !parens || xdc_append(&p->text, "(");
                        for (unsigned side = 1; ok && side <= (same ? 1u : 2u); side++) {
                            const xdc_ast_id value = value_ast(p, cmp->inputs[side]);
                            const xdc_ir_type view = p->graph->nodes[cmp->inputs[side]].type;
                            ok = (side == 1 || xdc_append(&p->text, " || ")) && expression(p, value, 8, view, depth + 1) && xdc_append(&p->text, " != ") &&
                                 expression(p, value, 8, view, depth + 1);
                        }
                        if (ok && parens) ok = xdc_append(&p->text, ")");
                        break;
                    }
                    ok = (!parens || xdc_append(&p->text, "(")) && xdc_append(&p->text, "NAN(") &&
                         expression(p, value_ast(p, cmp->inputs[1]), 0, p->graph->nodes[cmp->inputs[1]].type, depth + 1) && xdc_append(&p->text, ")");
                    if (ok && !same)
                        ok = xdc_append(&p->text, " || NAN(") && expression(p, value_ast(p, cmp->inputs[2]), 0, p->graph->nodes[cmp->inputs[2]].type, depth + 1) &&
                             xdc_append(&p->text, ")");
                    if (ok && parens) ok = xdc_append(&p->text, ")");
                } else ok = xdc_append(&p->text, "((") && expression(p, e.inputs[0], 0, comparison.type, depth + 1) && xdc_append(&p->text, " & 2) != 0)");
                break;
            }
            case XDC_AST_FP_ORDERED_LT: {
                if (e.input_count != 1 || e.immediate > 1) return fail(p, "invalid floating predicate", e.source);
                xdc_ast_expression comparison = p->ast.expressions[e.inputs[0]];
                if (comparison.op != XDC_AST_LEAF || comparison.source >= p->graph->node_count || p->graph->nodes[comparison.source].op != XDC_IR_FP_COMPARE)
                    return fail(p, "unbound floating comparison", e.source);
                if (display(p) && p->inline_fp[comparison.source]) {
                    const xdc_ir_node *cmp = p->graph->nodes + comparison.source;
                    unsigned left = e.immediate ? 2 : 1, right = e.immediate ? 1 : 2;
                    ok = expression(p, value_ast(p, cmp->inputs[left]), 8, p->graph->nodes[cmp->inputs[left]].type, depth + 1) && xdc_append(&p->text, " < ") &&
                         expression(p, value_ast(p, cmp->inputs[right]), 9, p->graph->nodes[cmp->inputs[right]].type, depth + 1);
                } else
                    ok = xdc_append(&p->text, "((") && expression(p, e.inputs[0], 0, comparison.type, depth + 1) &&
                         xdc_printf(&p->text, e.immediate ? " & 5) == 0)" : " & 7) == 1)");
                break;
            }
            case XDC_IR_TRUNC:
            case XDC_IR_ZEXT:
            case XDC_IR_COPY:
                if (e.op == XDC_IR_TRUNC) {
                    size_t formal = padded_formal_read(p, e.inputs[0], e.type.bits);
                    if (formal != SIZE_MAX) {
                        if (formal < 64) p->used_locals |= UINT64_C(1) << formal;
                        ok = source_identity(p, local_name(p, formal));
                        break;
                    }
                }
                if (e.op == XDC_IR_TRUNC && p->ast.expressions[e.inputs[0]].op == XDC_AST_LEAF) {
                    /* The variable's own width decides, whether the value read is a
                     * phi or a loop-carried update stored in that phi's variable. */
                    xdc_ir_id source = held_variable(p, p->ast.expressions[e.inputs[0]].source);
                    if (source != XDC_IR_NONE && p->locals[source].bits <= e.type.bits) {
                        ok = expression(p, e.inputs[0], parent, context, depth + 1);
                        break;
                    }
                }
                if (e.op == XDC_IR_TRUNC && e.type.bits == 1) {
                    ok = xdc_append(&p->text, "((") && expression(p, e.inputs[0], 0, p->ast.expressions[e.inputs[0]].type, depth + 1) && xdc_append(&p->text, ") & 1)");
                    break;
                }
                if (display(p) && e.op == XDC_IR_ZEXT && e.type.bits > 1) {
                    /* A C comparison already converts to the integer 0 or 1. */
                    xdc_ast_id inner = e.inputs[0];
                    while (inner < p->ast.count && p->ast.expressions[inner].op == XDC_IR_ZEXT && p->ast.expressions[inner].type.bits > 1)
                        inner = p->ast.expressions[inner].inputs[0];
                    if (inner < p->ast.count && p->ast.expressions[inner].type.bits == 1) {
                        bool wrap = parent > 2;
                        ok = (!wrap || xdc_append(&p->text, "(")) && expression(p, inner, 0, p->ast.expressions[inner].type, depth + 1) &&
                             (!wrap || xdc_append(&p->text, ")"));
                        break;
                    }
                }
                if (display(p) && e.op == XDC_IR_ZEXT) {
                    /* The source value may be declared signed. Convert its original
                     * width to unsigned before widening; an implicit return/operand
                     * conversion would otherwise sign-extend negative inputs. The
                     * wide cast also keeps subsequent arithmetic at the IR width. */
                    unsigned from = p->ast.expressions[e.inputs[0]].type.bits;
                    ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, false)) && xdc_append(&p->text, ")") &&
                         cast_expression(p, e.inputs[0], integer_type(from, false), depth + 1);
                } else if (display(p) && e.op == XDC_IR_COPY) ok = expression(p, e.inputs[0], parent, context, depth + 1);
                else {
                    /* DISPLAY narrows a signed value (or into a signed context) with a
                     * signed cast, as Ghidra does; the low bits are identical. */
                    bool sign = false;
                    xdc_ir_type declared;
                    /* Only for a declared signed source that is an operand of a
                     * same-width + - * (or a signed same-width context), where both
                     * readings agree on every bit of the result. */
                    if (display(p) && e.op == XDC_IR_TRUNC && e.source == XDC_IR_NONE) sign = e.type.is_signed;
                    else if (display(p) && e.op == XDC_IR_TRUNC)
                        sign = ((context.kind == XDC_IR_INTEGER && context.bits == e.type.bits && context.is_signed) || id == p->narrow_operands[0] ||
                                id == p->narrow_operands[1]) &&
                               declared_expression_type(p, e.inputs[0], &declared, 0) && declared.kind == XDC_IR_INTEGER && declared.is_signed;
                    ok = cast_expression(p, e.inputs[0], integer_type(e.type.bits, sign), depth + 1);
                }
                break;
            case XDC_IR_SEXT:
                if (display(p)) {
                    xdc_ir_type from = p->ast.expressions[e.inputs[0]].type;
                    const xdc_ast_expression *source_e = p->ast.expressions + e.inputs[0];
                    /* A load of a signed member is already signed at its width. */
                    if (!from.is_signed && source_e->op == XDC_IR_LOAD) {
                        xdc_ir_type member = memory_type(p, source_e->inputs[0], from);
                        if (member.kind == XDC_IR_INTEGER && member.bits == from.bits && member.is_signed) {
                            ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, true)) && xdc_append(&p->text, ")") &&
                                 expression(p, e.inputs[0], 12, member, depth + 1);
                            break;
                        }
                    }
                    xdc_ir_type declared;
                    if (p->options->exact_negation && from.bits > 1) {
                        const bool plain = stated_type(p, e.inputs[0]) && declared_expression_type(p, e.inputs[0], &declared, 0) && declared.kind == XDC_IR_INTEGER &&
                                           declared.is_signed && declared.bits == from.bits;
                        ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, true)) && xdc_append(&p->text, ")") &&
                             (plain ? expression(p, e.inputs[0], 12, declared, depth + 1) : exact_cast(p, e.inputs[0], integer_type(from.bits, true), depth + 1));
                        break;
                    }
                    if (!from.is_signed && !(p->bitvector_arithmetic && source_e->op != XDC_AST_LEAF && source_e->op != XDC_IR_LOAD) &&
                        declared_expression_type(p, e.inputs[0], &declared, 0) && declared.kind == XDC_IR_INTEGER && declared.is_signed && declared.bits == from.bits) {
                        /* Already a signed C value at its width: (int8)(val * 3). */
                        ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, true)) && xdc_append(&p->text, ")") &&
                             expression(p, e.inputs[0], 12, declared, depth + 1);
                        break;
                    }
                    /* A narrowing of a wider value is spelled with an unsigned cast,
                     * whatever view the narrow value has here. */
                    bool unsigned_cast = source_e->op == XDC_IR_TRUNC && source_e->source != XDC_IR_NONE && padded_formal_read(p, source_e->inputs[0], from.bits) == SIZE_MAX;
                    if (unsigned_cast && p->ast.expressions[source_e->inputs[0]].op == XDC_AST_LEAF) {
                        const xdc_ir_id held = held_variable(p, p->ast.expressions[source_e->inputs[0]].source);
                        if (held != XDC_IR_NONE && p->locals[held].bits <= from.bits) unsigned_cast = false;
                    }
                    /* So is arithmetic on bit patterns. */
                    if (p->bitvector_arithmetic && source_e->op != XDC_AST_LEAF && source_e->op != XDC_IR_LOAD) unsigned_cast = true;
                    if (from.is_signed && !unsigned_cast) ok = cast_expression(p, e.inputs[0], integer_type(e.type.bits, true), depth + 1);
                    else
                        ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, true)) && xdc_append(&p->text, ")(") &&
                             cast_expression(p, e.inputs[0], integer_type(from.bits, true), depth + 1) && xdc_append(&p->text, ")");
                } else {
                    unsigned from = p->ast.expressions[e.inputs[0]].type.bits;
                    uint64_t sign = UINT64_C(1) << (from - 1);
                    ok = xdc_append(&p->text, "(") && type(p, integer_type(e.type.bits, false)) && xdc_append(&p->text, ")(((") &&
                         expression(p, e.inputs[0], 0, integer_type(from, false), depth + 1) &&
                         xdc_printf(&p->text, ") ^ UINT64_C(0x%" PRIx64 ")) - UINT64_C(0x%" PRIx64 "))", sign, sign);
                }
                break;
            case XDC_IR_SELECT: {
                if (display(p) && e.type.bits > 1 && e.type.kind == XDC_IR_INTEGER && p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT &&
                    p->ast.expressions[e.inputs[2]].op == XDC_IR_CONSTANT && p->ast.expressions[e.inputs[1]].immediate == 1 &&
                    p->ast.expressions[e.inputs[2]].immediate == 0) {
                    /* c ? 1 : 0 is the C value of the predicate itself. */
                    bool wrap = parent > 2;
                    ok = (!wrap || xdc_append(&p->text, "(")) && expression(p, e.inputs[0], 0, integer_type(1, false), depth + 1) && (!wrap || xdc_append(&p->text, ")"));
                    break;
                }
                ok = expression(p, e.inputs[0], 2, integer_type(1, false), depth + 1) && xdc_append(&p->text, " ? ");
                bool saved_lazy = p->lazy_expression;
                p->lazy_expression = true;
                ok = ok && expression(p, e.inputs[1], 2, context, depth + 1) && xdc_append(&p->text, " : ") && expression(p, e.inputs[2], 1, context, depth + 1);
                p->lazy_expression = saved_lazy;
                break;
            }
            case XDC_IR_EXTRACT: {
                bool saved = p->bitvector_arithmetic;
                p->bitvector_arithmetic = true;
                xdc_ir_type whole = p->ast.expressions[e.inputs[0]].type;
                if (p->options->exact_negation && whole.kind == XDC_IR_POINTER) whole = integer_type(whole.bits, false); /* C shifts no pointer. */
                if (half)
                    ok = xdc_append(&p->text, "(uint32_t)(") && expression(p, e.inputs[0], 9, whole, depth + 1) &&
                         xdc_printf(&p->text, " >> %" PRIu64 ")", e.immediate);
                else
                    ok = xdc_append(&p->text, "(") && expression(p, e.inputs[0], 9, whole, depth + 1) &&
                         xdc_printf(&p->text, " >> %" PRIu64 ") & ", e.immediate) && literal(p, xdc_pc_width_mask(e.type.bits), integer_type(e.type.bits, false));
                p->bitvector_arithmetic = saved;
                break;
            }
            case XDC_IR_INSERT: {
                unsigned field_bits = p->ast.expressions[e.inputs[1]].type.bits;
                uint64_t field = xdc_pc_width_mask(field_bits) << e.immediate;
                ok = xdc_append(&p->text, "(") && expression(p, e.inputs[0], 7, e.type, depth + 1) && xdc_append(&p->text, " & ") &&
                     literal(p, ~field & xdc_pc_width_mask(e.type.bits), e.type);
                /* INSERT remains rare after demand-driven truncation. Spell its mask
                 * explicitly; parentheses also preserve shifts of promoted operands. */
                if (ok)
                    /* The field may be a signed C value: it is placed by its own bits. */
                    ok = xdc_append(&p->text, ") | ((uint64_t)") &&
                         (!display(p) || (field_bits != 8 && field_bits != 16 && field_bits != 32) || (xdc_append(&p->text, "(") && type(p, integer_type(field_bits, false)) && xdc_append(&p->text, ")"))) &&
                         xdc_append(&p->text, "(") && expression(p, e.inputs[1], 0, p->ast.expressions[e.inputs[1]].type, depth + 1) &&
                         xdc_printf(&p->text, ") << %" PRIu64 ")", e.immediate);
                break;
            }
            case XDC_IR_POPCOUNT:
                ok = xdc_printf(&p->text, "POPCOUNT%u(", e.type.bits) && expression(p, e.inputs[0], 0, e.type, depth + 1) && xdc_append(&p->text, ")");
                break;
            case XDC_IR_ADD_CARRY: {
                unsigned bits = p->ast.expressions[e.inputs[0]].type.bits;
                ok = xdc_append(&p->text, "(") && bit_pattern(p, e.inputs[0], bits, depth) &&
                     xdc_printf(&p->text, " > UINT64_C(0x%" PRIx64 ") - ", xdc_pc_width_mask(bits)) && bit_pattern(p, e.inputs[1], bits, depth) &&
                     xdc_append(&p->text, ")");
                break;
            }
            case XDC_IR_ADD_OVERFLOW:
            case XDC_IR_SUB_OVERFLOW: {
                unsigned bits = p->ast.expressions[e.inputs[0]].type.bits;
                ok = xdc_append(&p->text, e.op == XDC_IR_ADD_OVERFLOW ? "((~(" : "(((") && bit_pattern(p, e.inputs[0], bits, depth) && xdc_append(&p->text, " ^ ") &&
                     bit_pattern(p, e.inputs[1], bits, depth) && xdc_append(&p->text, ") & (") && bit_pattern(p, e.inputs[0], bits, depth) &&
                     xdc_append(&p->text, " ^ (") && bit_pattern(p, e.inputs[0], bits, depth) && xdc_append(&p->text, e.op == XDC_IR_ADD_OVERFLOW ? " + " : " - ") &&
                     bit_pattern(p, e.inputs[1], bits, depth) && xdc_printf(&p->text, ")) & UINT64_C(0x%" PRIx64 ")) != 0)", UINT64_C(1) << (bits - 1));
                break;
            }
            default: ok = fail(p, "unrecovered source operation", e.source); break;
        }
    if (ok && parens) ok = xdc_append(&p->text, ")");
    return ok;
}

static bool mark_value(source_printer *, xdc_ir_id, xdc_ir_type, unsigned);
/* What a named value or a phi reads depends on nothing but the type asked of
 * it, so one walk from a root visits it once for each type. */
static bool already_marked(source_printer *p, xdc_ir_id id, xdc_ir_type type)
{
    const xdc_ir_type seen = p->marked_type[id];
    if (p->marked[id] == p->mark_walk && seen.kind == type.kind && seen.bits == type.bits && seen.is_signed == type.is_signed) return true;
    p->marked[id] = p->mark_walk;
    p->marked_type[id] = type;
    return false;
}
static bool mark_expression(source_printer *p, xdc_ast_id id, xdc_ir_type demand, unsigned depth)
{
    if (!depth) ++p->mark_walk;
    if (id >= p->ast.count || depth > 512) return fail(p, "source dependency limit exceeded", XDC_IR_NONE);
    xdc_ast_expression e = p->ast.expressions[id];
    if (display(p)) {
        uint64_t delta;
        if (given_address(p, id, &delta) != SIZE_MAX) return true;
        /* An address in the frame but in no object: relative to another
         * object it would be a different place. */
        xdc_ast_id base;
        int64_t offset;
        if (p->options->arguments_at_stack && e.op != XDC_AST_LEAF && pointer_offset(p, id, &base, &offset, 0) && p->ast.expressions[base].source < p->graph->node_count &&
            p->graph->nodes[xdc_ir_resolve(p->graph, p->ast.expressions[base].source)].op == XDC_IR_STACK_ADDRESS)
            return fail(p, "an address in the frame that belongs to no recovered object", e.source);
    }
    if (e.op == XDC_AST_UDIV || e.op == XDC_AST_UREM) {
        const xdc_ast_expression divisor = p->ast.expressions[e.inputs[1]];
        const xdc_ir_node *original = e.source < p->graph->node_count ? p->graph->nodes + e.source : NULL;
        bool source = original && (e.op == XDC_AST_UDIV ? original->op == XDC_IR_LSHR && original->type.bits == e.type.bits * 2
                                                        : original->op == XDC_IR_SUB && original->type.bits == e.type.bits);
        /* A wide subtract followed by a low-word projection can produce
         * x - (x / y) * y at the projected width. The AST has already
         * matched both operands at that width. Check the defined bits of
         * the projection itself, not unrelated upper register contents. */
        if (original && e.op == XDC_AST_UREM && original->op == XDC_IR_TRUNC && original->type.bits == e.type.bits) {
            const xdc_ir_id wide = xdc_ir_resolve(p->graph, original->inputs[0]);
            source = wide < p->graph->node_count && p->graph->nodes[wide].op == XDC_IR_SUB &&
                     p->graph->nodes[wide].type.bits > e.type.bits;
        }
        bool machine = original && e.op == XDC_AST_UDIV && original->op == XDC_IR_UDIV && original->type.bits == e.type.bits;
        source = source || machine;
        xdc_pc_bitvector facts = {0};
        bool proved = source && (divisor.op == XDC_IR_CONSTANT ? divisor.immediate != 0 : machine || e.op == XDC_AST_UREM) &&
                      (p->on_edge ? xdc_flow_edge_facts(&p->flow, flow_block(p, p->edge_from), flow_block(p, p->edge_to), e.source, &facts)
                                  : xdc_flow_facts(&p->flow, flow_block(p, p->block), e.source, &facts));
        if (!proved || facts.defined != xdc_pc_width_mask(original->type.bits)) return fail(p, "unsigned reciprocal has an undefined source input", e.source);
    }
    if (e.op == XDC_IR_SDIV) {
        xdc_pc_bitvector facts = {0};
        p->divide_helpers[e.type.bits] = true;
        /* A reciprocal ADD or SUB becomes SDIV only after the AST's complete-domain
         * proof. Its positive constant divisor cannot trap; preserve the
         * original operation's defined-input proof and all source dependencies. */
        const xdc_ast_expression divisor = p->ast.expressions[e.inputs[1]];
        /* A wide add/subtract can be narrowed before the AST matches the
         * reciprocal. Check its origin, but prove the bits at the truncation. */
        const xdc_ir_node *origin = e.source < p->graph->node_count ? p->graph->nodes + e.source : NULL;
        const xdc_ir_node *arithmetic = origin;
        if (origin && origin->op == XDC_IR_TRUNC && origin->input_count == 1) {
            const xdc_ir_id input = xdc_ir_resolve(p->graph, origin->inputs[0]);
            arithmetic = input < p->graph->node_count ? p->graph->nodes + input : NULL;
        }
        bool reciprocal = arithmetic && (arithmetic->op == XDC_IR_SUB || arithmetic->op == XDC_IR_ADD) &&
                          origin->type.bits == e.type.bits &&
                          divisor.op == XDC_IR_CONSTANT && divisor.immediate >= 2 && divisor.immediate < (UINT64_C(1) << (e.type.bits - 1));
        bool proved = e.source < p->graph->node_count && (p->graph->nodes[e.source].op == XDC_IR_SDIV || reciprocal) &&
                      (p->on_edge ? xdc_flow_edge_facts(&p->flow, flow_block(p, p->edge_from), flow_block(p, p->edge_to), e.source, &facts)
                                  : xdc_flow_facts(&p->flow, flow_block(p, p->block), e.source, &facts));
        if (!proved || facts.defined != xdc_pc_width_mask(e.type.bits)) return fail(p, "signed division has an undefined or potentially trapping input", e.source);
    }
    if (e.op == XDC_IR_SHL || e.op == XDC_IR_LSHR || e.op == XDC_IR_ASHR) {
        if (e.op == XDC_IR_ASHR) p->shift_helpers[e.type.bits] = true;
        const xdc_ast_expression *count = p->ast.expressions + e.inputs[1];
        uint64_t maximum;
        if (count->op == XDC_IR_CONSTANT) maximum = count->immediate;
        else if (count->source < p->graph->node_count) {
            xdc_pc_bitvector bits = p->graph->nodes[count->source].facts;
            maximum = (bits.value | ~bits.known) & xdc_pc_width_mask(bits.width);
        } else return fail(p, "unproven source shift count", e.source);
        if (maximum >= e.type.bits) return fail(p, "source shift count may exceed width", e.source);
    }
    if (e.op == XDC_AST_LEAF) {
        const xdc_ir_node *n = p->graph->nodes + e.source;
        if (e.source < p->graph->node_count && n->op == XDC_IR_SEGMENT_BASE && n->immediate == XDC_SEGMENT_DS16) p->uses_ds16 = true;
        if (named_value(p, e.source, NULL) ||
            (e.source < p->graph->node_count && p->materialized[e.source] && (conditional_select(p, e.source) || (p->explicit_value && p->explicit_value[e.source])))) {
            p->needed[e.source] = 1;
            if (!p->marking[e.source] && !already_marked(p, e.source, n->type)) {
                p->marking[e.source] = 1;
                uint32_t saved_block = p->block;
                bool saved_edge = p->on_edge;
                p->block = n->block;
                p->on_edge = false;
                bool ok = mark_expression(p, named_definition(p, e.source), n->type, depth + 1);
                p->block = saved_block;
                p->on_edge = saved_edge;
                p->marking[e.source] = 0;
                if (!ok) return false;
            }
        }
        if (n->op == XDC_IR_UNDEFINED) {
            char name[64];
            if (register_input(p, e.source, name, sizeof(name))) {
                p->needed[e.source] = 1;
                return true;
            }
            return fail(p, "observable undefined source value", e.source);
        }
        if (n->op == XDC_IR_STACK_ADDRESS)
            return !display(p) && local_stack_base(p, e.source) ? true : fail(p, "private stack object has no source storage proof", e.source);
        if (n->op == XDC_IR_PHI && !p->marking[e.source]) {
            p->marking[e.source] = 1;
            p->needed[e.source] = 1;
            if (demand.bits > p->locals[e.source].bits) p->locals[e.source] = demand;
            else {
                if (display(p) && demand.bits == p->locals[e.source].bits && demand.kind == XDC_IR_FLOAT) p->locals[e.source] = demand;
                else if (demand.bits == p->locals[e.source].bits && demand.kind == XDC_IR_INTEGER && demand.is_signed &&
                         (!p->coalesced || p->coalesced[e.source] == XDC_IR_NONE)) /* Parameter storage keeps its declared type. */
                    p->locals[e.source].is_signed = true;
                demand = p->locals[e.source];
            }
            const bool again = already_marked(p, e.source, demand);
            const xdc_ir_block *b = p->graph->blocks + n->block;
            for (size_t i = 0; i < n->input_count && !again; i++) {
                if (!(n->block == 0 && !i) && !p->graph->blocks[b->predecessors[i - (n->block == 0)]].reachable) continue;
                uint32_t saved_block = p->block, saved_from = p->edge_from, saved_to = p->edge_to;
                bool saved_edge = p->on_edge;
                p->on_edge = !(n->block == 0 && !i);
                p->block = 0;
                p->edge_from = p->on_edge ? b->predecessors[i - (n->block == 0)] : XDC_IR_NONE;
                p->edge_to = n->block;
                bool ok = mark_value(p, n->inputs[i], demand, depth + 1);
                p->on_edge = saved_edge;
                p->block = saved_block;
                p->edge_from = saved_from;
                p->edge_to = saved_to;
                if (!ok) return false;
            }
            p->marking[e.source] = 0;
        } else if (n->op == XDC_IR_PHI && demand.bits > p->locals[e.source].bits) {
            p->locals[e.source] = demand;
        }
        if (n->op == XDC_IR_CALL || fp_operation(n->op)) p->needed[e.source] = 1;
    }
    if (e.op == XDC_IR_LOAD) p->needed[e.source] = 1;
    for (unsigned i = 0; i < e.input_count; i++) {
        xdc_ir_type input = p->ast.expressions[e.inputs[i]].type;
        if (display(p) && e.op == XDC_IR_BITCAST && e.type.kind == XDC_IR_FLOAT) input = e.type;
        if ((e.op == XDC_IR_TRUNC || e.op == XDC_IR_ZEXT || e.op == XDC_IR_COPY || (e.op == XDC_IR_SELECT && i > 0) || e.op == XDC_IR_ADD || e.op == XDC_IR_SUB ||
             e.op == XDC_IR_AND || e.op == XDC_IR_OR || e.op == XDC_IR_XOR) &&
            demand.bits <= input.bits) {
            input = demand;
        }
        if (e.op == XDC_IR_SLT || e.op == XDC_IR_SLE) input.is_signed = true;
        if (!mark_expression(p, e.inputs[i], input, depth + 1)) return false;
    }
    return true;
}
static bool mark_value(source_printer *p, xdc_ir_id id, xdc_ir_type demand, unsigned depth)
{
    if (!depth) ++p->mark_walk;
    xdc_ast_id ast = value_ast(p, id);
    /* Match the exact low-bit projection used by PHI edge emission. A narrow
     * scalar demand must not visit undefined high neighbors in an INSERT of
     * a fully defined ABI parameter into its wider architectural register. */
    if (ast != XDC_IR_NONE && demand.kind == XDC_IR_INTEGER && demand.bits && p->ast.expressions[ast].type.kind == XDC_IR_INTEGER &&
        demand.bits < p->ast.expressions[ast].type.bits)
        ast = xdc_ast_narrow(&p->ast, ast, demand.bits);
    if (ast == XDC_IR_NONE) return fail(p, p->ast.error ? p->ast.error : "invalid source value", id);
    return mark_expression(p, ast, demand, depth + 1);
}
static bool indent(source_printer *p, unsigned amount)
{
    for (unsigned i = 0; i < amount; i++)
        if (!xdc_append(&p->text, "    ")) return false;
    return true;
}
static bool print_value(source_printer *p, xdc_ir_id id, xdc_ir_type t)
{
    return expression(p, value_ast(p, id), 0, t, 0);
}
/* DISPLAY presentation: an else arm holding exactly one if statement (with
 * its own else chain) prints as "else if". The arm's text is re-indented;
 * no statement is moved or changed. True when folded, in which case the
 * caller omits the arm's closing brace. */
static bool fold_else_if(source_printer *p, size_t else_start, unsigned level)
{
    if (!display(p) || !p->text.data) return false;
    static const char opener[] = " else {\n";
    size_t arm = else_start + sizeof(opener) - 1;
    if (p->text.size <= arm || strncmp(p->text.data + else_start, opener, sizeof(opener) - 1)) return false;
    unsigned inner = (level + 1) * 4;
    const char *text = p->text.data;
    size_t end = p->text.size;
    if (end - arm < inner + 4 || text[end - 1] != '\n') return false;
    for (unsigned i = 0; i < inner; i++)
        if (text[arm + i] != ' ') return false;
    if (strncmp(text + arm + inner, "if (", 4)) return false;
    /* A single brace-less statement (if (c) goto L;) folds as one line. */
    {
        size_t line_end = arm;
        while (line_end < end && text[line_end] != '\n') line_end++;
        if (line_end + 1 == end && text[line_end - 1] == ';' && !memchr(text + arm, '{', line_end - arm)) {
            size_t length = line_end - (arm + inner);
            char *copy = malloc(length + 1);
            if (!copy) return false;
            memcpy(copy, text + arm + inner, length);
            copy[length] = 0;
            p->text.size = else_start;
            p->text.data[else_start] = 0;
            bool ok = xdc_append(&p->text, " else ") && xdc_append(&p->text, copy);
            free(copy);
            if (!ok) fail(p, "else-if presentation allocation failed", XDC_IR_NONE);
            return ok;
        }
    }
    /* Every line at the arm's own depth continues that single statement. */
    size_t last_line = arm;
    for (size_t line = arm; line < end;) {
        size_t next = line;
        while (next < end && text[next] != '\n') next++;
        unsigned spaces = 0;
        while (line + spaces < next && text[line + spaces] == ' ') spaces++;
        if (spaces < inner) return false;
        if (spaces == inner && line != arm && text[line + spaces] != '}') return false;
        last_line = line;
        line = next + 1;
    }
    if (end - last_line != inner + 2 || text[last_line + inner] != '}') return false;
    /* Rebuild: " else " + first line without indent, other lines dedented. */
    size_t length = end - arm;
    char *copy = malloc(length + 1);
    if (!copy) return false;
    memcpy(copy, text + arm, length);
    copy[length] = 0;
    p->text.size = else_start;
    p->text.data[else_start] = 0;
    bool ok = xdc_append(&p->text, " else ");
    for (size_t line = 0; ok && line < length;) {
        size_t next = line;
        while (next < length && copy[next] != '\n') next++;
        size_t skip = line == 0 ? inner : 4;
        bool final = next + 1 >= length;
        char saved = copy[next];
        copy[next] = 0;
        ok = xdc_append(&p->text, copy + line + skip) && (final || xdc_append(&p->text, "\n"));
        copy[next] = saved;
        line = next + 1;
    }
    free(copy);
    if (!ok) fail(p, "else-if presentation allocation failed", XDC_IR_NONE);
    return ok;
}
/* Behind a printed operand: the suffix of a decimal float constant. */
static bool float_suffix(source_printer *p, xdc_ast_id id)
{
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op != XDC_IR_CONSTANT || e->type.kind != XDC_IR_FLOAT || e->type.bits != 32 || !p->text.size) return true;
    const char last = p->text.data[p->text.size - 1];
    return (last != '.' && (last < '0' || last > '9')) || xdc_append(&p->text, "f");
}
static const char *fp_math_name(xdc_ir_op op)
{
    switch (op) {
        case XDC_IR_FP_SQRT: return "sqrt";
        case XDC_IR_FP_FLOOR: return "floor";
        case XDC_IR_FP_SIN: return "sin";
        case XDC_IR_FP_COS: return "cos";
        case XDC_IR_FP_TAN: return "tan";
        case XDC_IR_FP_ATAN2: return "atan2";
        default: return NULL;
    }
}
/* FP expressions are leaves in the scalar AST: only this explicit emission
 * site evaluates them. EXEC helpers exchange raw bits and share guest MXCSR. */
static bool fp_expression(source_printer *p, xdc_ir_id id, unsigned parent, unsigned depth)
{
    if (depth > 512 || id >= p->graph->node_count) return fail(p, "floating-point expression limit exceeded", id);
    const xdc_ir_node *n = p->graph->nodes + id;
    if (!fp_operation(n->op)) return fail(p, "invalid floating-point expression", id);
    const char *math = fp_math_name(n->op);
    if (math) {
        if (!display(p)) return fail(p, "scalar math operations are DISPLAY only", id);
        if (!xdc_printf(&p->text, "%s%s(", math, n->type.bits == 32 ? "f" : n->type.bits == 80 ? "l" : "")) return false;
        for (size_t i = 1; i < n->input_count; i++) {
            if (i > 1 && !xdc_append(&p->text, ", ")) return false;
            if (!expression(p, value_ast(p, n->inputs[i]), 0, n->type, depth + 1)) return false;
        }
        return xdc_append(&p->text, ")");
    }
    if (n->op == XDC_IR_FP_FUSED) {
        if (!display(p)) return fail(p, "a fused multiplication is DISPLAY only", id);
        if (!xdc_append(&p->text, n->type.bits == 32 ? "fmaf(" : "fma(")) return false;
        for (size_t a = 1; a < 4; a++)
            if ((a > 1 && !xdc_append(&p->text, ", ")) || !expression(p, value_ast(p, n->inputs[a]), 0, n->type, depth + 1)) return false;
        return xdc_append(&p->text, ")");
    }
    if (n->op == XDC_IR_FP_F_TO_I && !n->type.is_signed && !display(p)) return fail(p, "unsigned conversion is DISPLAY only", id);
    if (n->op == XDC_IR_FP_F_TO_I && n->immediate == 2) {
        return xdc_printf(&p->text, "FCVTZU%u(", n->type.bits) &&
               expression(p, value_ast(p, n->inputs[1]), 0, p->graph->nodes[n->inputs[1]].type, depth + 1) && xdc_append(&p->text, ")");
    }
    if (!display(p) || n->op == XDC_IR_FP_COMPARE) {
        char helper[48];
        if (display(p)) snprintf(helper, sizeof(helper), "FLOAT%u_COMPARE", p->graph->nodes[n->inputs[1]].type.bits / 8);
        else if (!fp_helper(p, n, helper, sizeof(helper))) return false;
        if (!xdc_printf(&p->text, "%s(", helper)) return false;
        for (size_t a = 1; a < n->input_count; a++)
            if ((a > 1 && !xdc_append(&p->text, ", ")) || !expression(p, value_ast(p, n->inputs[a]), 0, p->graph->nodes[n->inputs[a]].type, depth + 1)) return false;
        return (n->op != XDC_IR_FP_COMPARE || xdc_printf(&p->text, ", %u", (unsigned)n->immediate)) && xdc_append(&p->text, ")");
    }
    unsigned prec = n->op == XDC_IR_FP_MUL || n->op == XDC_IR_FP_DIV ? 11 : n->op == XDC_IR_FP_ADD || n->op == XDC_IR_FP_SUB ? 10 : 12;
    bool parens = prec < parent;
    if (parens && !xdc_append(&p->text, "(")) return false;
    bool ok;
    if (n->op == XDC_IR_FP_I_TO_F || n->op == XDC_IR_FP_U_TO_F || n->op == XDC_IR_FP_F_TO_F || n->op == XDC_IR_FP_F_TO_I) {
        xdc_ir_type input = p->graph->nodes[n->inputs[1]].type;
        input.is_signed = n->op == XDC_IR_FP_I_TO_F;
        /* A folded unsigned conversion can still read a signed parameter
         * (e.g. the source of the sign test). Check its printed declaration,
         * not the signedness of the temporary that carries it into the IR. */
        const bool from_integer = n->op == XDC_IR_FP_I_TO_F || n->op == XDC_IR_FP_U_TO_F;
        xdc_ir_type declared;
        xdc_ast_id operand = value_ast(p, n->inputs[1]);
        bool plain = display(p) && from_integer && declared_expression_type(p, operand, &declared, 0) && declared.kind == XDC_IR_INTEGER &&
                     declared.is_signed == input.is_signed && declared.bits == input.bits;
        ok = xdc_append(&p->text, "(") && type(p, n->type) && xdc_append(&p->text, ")") &&
             (from_integer && !plain ? cast_expression(p, operand, input, depth + 1) : expression(p, operand, 12, input, depth + 1));
    } else if (n->op == XDC_IR_FP_MUL && n->immediate) { /* FCHS: also the sign of a NaN. */
        const xdc_ast_id negated = value_ast(p, n->inputs[1]);
        if (negated == XDC_IR_NONE) return false;
        ok = minus_operand(p, negated, p->ast.expressions[negated].type, depth + 1);
    } else {
        xdc_ast_id left = value_ast(p, n->inputs[1]), right = value_ast(p, n->inputs[2]);
        if (left == XDC_IR_NONE || right == XDC_IR_NONE) return false;
        /* A finite literal times an unsigned conversion has no NaN operand
         * priority to preserve. Put that coefficient after the recovered
         * cast in DISPLAY; EXEC retains the original SSE operand order. */
        const xdc_ast_expression *a = p->ast.expressions + left, *b = p->ast.expressions + right;
        /* Ghidra places a constant operand of a commutative operation last. */
        if (display(p) && (n->op == XDC_IR_FP_ADD || n->op == XDC_IR_FP_MUL) && a->op == XDC_IR_CONSTANT && b->op != XDC_IR_CONSTANT) {
            xdc_ast_id swap = left;
            left = right;
            right = swap;
            a = p->ast.expressions + left;
            b = p->ast.expressions + right;
        }
        uint64_t exponent = n->type.bits == 32 ? UINT64_C(0x7f800000) : UINT64_C(0x7ff0000000000000);
        if (n->op == XDC_IR_FP_MUL && a->op == XDC_IR_CONSTANT && a->type.kind == XDC_IR_FLOAT && (a->immediate & exponent) != exponent && b->op == XDC_AST_LEAF &&
            b->source < p->graph->node_count && p->graph->nodes[b->source].op == XDC_IR_FP_U_TO_F) {
            xdc_ast_id swap = left;
            left = right;
            right = swap;
        }
        /* Usual floating conversions supply one binary32-to-binary64
         * widening when the other operand retains binary64 type. The event
         * is already proved single-use and ordered by select_inline_fp. */
        xdc_ast_id *operands[2] = {&left, &right};
        if (n->type.bits == 64)
            for (unsigned side = 0; side < 2; side++) {
                const xdc_ast_expression *operand = p->ast.expressions + *operands[side];
                if (operand->op != XDC_AST_LEAF || operand->source >= p->graph->node_count || !p->inline_fp[operand->source]) continue;
                const xdc_ir_node *conversion = p->graph->nodes + operand->source;
                if (conversion->op != XDC_IR_FP_F_TO_F || conversion->type.bits != 64 || p->graph->nodes[conversion->inputs[1]].type.bits != 32) continue;
                *operands[side] = value_ast(p, conversion->inputs[1]);
                break;
            }
        /* A constant without a suffix makes C compute in double; that shows
         * unless the result is stored as a float at once. */
        const bool single = display(p) && p->options->exact_negation && n->type.bits == 32 && p->inline_fp[id];
        ok = expression(p, left, prec, p->ast.expressions[left].type, depth + 1) && (!single || float_suffix(p, left)) &&
             xdc_append(&p->text, n->op == XDC_IR_FP_MUL   ? " * "
                                  : n->op == XDC_IR_FP_ADD ? " + "
                                  : n->op == XDC_IR_FP_DIV ? " / "
                                                           : " - ") &&
             expression(p, right, prec + 1, p->ast.expressions[right].type, depth + 1) && (!single || float_suffix(p, right));
    }
    return ok && (!parens || xdc_append(&p->text, ")"));
}
static xdc_ast_id phi_value_ast(source_printer *p, xdc_ir_id value, xdc_ir_id phi)
{
    xdc_ast_id ast = value_ast(p, value);
    if (ast != XDC_IR_NONE && p->locals[phi].bits < p->ast.expressions[ast].type.bits) ast = xdc_ast_narrow(&p->ast, ast, p->locals[phi].bits);
    if (ast != XDC_IR_NONE && display(p) && p->locals[phi].kind == XDC_IR_FLOAT && p->ast.expressions[ast].type.kind != XDC_IR_FLOAT)
        ast = xdc_ast_reinterpret(&p->ast, ast, p->locals[phi]);
    return ast;
}
static xdc_ir_id expression_phi(const source_printer *p, xdc_ast_id ast)
{
    if (ast >= p->ast.count) return XDC_IR_NONE;
    const xdc_ast_expression *e = p->ast.expressions + ast;
    unsigned bits = e->type.bits;
    if (e->op == XDC_IR_TRUNC) e = p->ast.expressions + e->inputs[0];
    /* A value merged into a phi's variable is spelled as that variable, so an
     * expression that reads it reads that variable. */
    xdc_ir_id variable = e->op == XDC_AST_LEAF ? held_variable(p, e->source) : XDC_IR_NONE;
    return variable != XDC_IR_NONE && p->locals[variable].bits <= bits ? variable : XDC_IR_NONE;
}
static bool phi_assignment_empty(source_printer *p, xdc_ir_id id, size_t incoming)
{
    if (update_only(p, id, incoming)) return true;
    /* The arm carrying a coalesced stack formal's own value copies nothing. */
    if (p->coalesced[id] != XDC_IR_NONE && p->graph->nodes[p->coalesced[id]].op == XDC_IR_LOAD &&
        xdc_ir_resolve(p->graph, p->graph->nodes[id].inputs[incoming]) == p->coalesced[id])
        return true;
    if (p->merged) {
        xdc_ir_id source = xdc_ir_resolve(p->graph, p->graph->nodes[id].inputs[incoming]);
        if (source < p->graph->node_count && p->graph->nodes[source].op == XDC_IR_ZEXT) source = xdc_ir_resolve(p->graph, p->graph->nodes[source].inputs[0]);
        if (source < p->graph->node_count && p->merged[source] != XDC_IR_NONE && p->phi_group[p->merged[source]] == p->phi_group[id]) return true;
    }
    if (p->on_edge && p->hoisted_phi[id] != XDC_IR_NONE && p->edge_to == p->graph->nodes[id].block && xdc_ir_dominates(p->graph, p->hoisted_phi[id], p->edge_from)) {
        if (p->hoisted_rhs[id] == XDC_IR_NONE || xdc_ast_value(&p->ast, p->graph->nodes[id].inputs[incoming]) == p->hoisted_rhs[id]) return true;
    }
    xdc_ast_id ast = phi_value_ast(p, p->graph->nodes[id].inputs[incoming], id);
    xdc_ir_id source = expression_phi(p, ast);
    if (source == XDC_IR_NONE && ast < p->ast.count) {
        const xdc_ast_expression *e = p->ast.expressions + ast;
        if (e->op == XDC_AST_LEAF && e->source < p->graph->node_count &&
            (fp_operation(p->graph->nodes[e->source].op) || p->graph->nodes[e->source].op == XDC_IR_PARAMETER))
            source = e->source;
    }
    return source != XDC_IR_NONE &&
           (p->phi_group[id] == p->phi_group[source] || (p->coalesced[id] != XDC_IR_NONE && (p->coalesced[id] == source || p->coalesced[id] == p->coalesced[source])));
}
static xdc_ir_id source_storage(const source_printer *p, xdc_ir_id id)
{
    return p->coalesced[id] != XDC_IR_NONE ? p->coalesced[id] : p->phi_group[id];
}
static bool copies_read_storage(source_printer *p, xdc_ast_id ast, const xdc_ir_id *written, size_t count, size_t *work, unsigned depth)
{
    if (ast >= p->ast.count || depth > 512 || !*work) return true;
    --*work;
    const xdc_ast_expression e = p->ast.expressions[ast];
    if ((p->graph->address16 || p->options->exact_negation) && (e.op == XDC_AST_LEAF || e.op == XDC_IR_LOAD) && p->load_forward && e.source < p->graph->node_count &&
        p->load_forward[e.source] != XDC_IR_NONE) {
        /* A load printed as the value stored before it reads what that value reads. */
        const xdc_ir_node *folded = p->graph->nodes + p->load_forward[e.source];
        const uint32_t saved = p->block;
        const bool saved_edge = p->on_edge;
        p->block = folded->block;
        p->on_edge = false;
        xdc_ast_id value = value_ast(p, folded->inputs[2]);
        p->block = saved;
        p->on_edge = saved_edge;
        return value == XDC_IR_NONE || copies_read_storage(p, value, written, count, work, depth + 1);
    }
    if (e.op == XDC_AST_LEAF || (e.op == XDC_IR_LOAD && !p->inline_load[e.source])) {
        if (e.source >= p->graph->node_count) return true;
        xdc_ir_id storage = source_storage(p, e.source);
        for (size_t i = 0; i < count; i++) {
            if (storage == written[i]) return true;
            /* A value coalesced into another's variable has that one's name
             * and not its storage number: one name is one C variable. */
            if ((p->graph->address16 || p->options->exact_negation) && p->names && written[i] < p->graph->node_count && p->names[e.source] && p->names[written[i]] &&
                !strcmp(p->names[e.source], p->names[written[i]]))
                return true;
        }
        return false;
    }
    for (unsigned i = 0; i < e.input_count; i++)
        if (copies_read_storage(p, e.inputs[i], written, count, work, depth + 1)) return true;
    return false;
}
static bool aggregate_fields(source_printer *p, xdc_type_id record, const char *name, xdc_ast_id result, xdc_ir_id source, unsigned level)
{
    /* Each field is the exact target bit interval. The ABI classifier
     * requires complete integer coverage, so no implicit padding or
     * invented initialized bytes enter the returned object. */
    for (unsigned offset = 0; offset < 8;) {
        member_path path = {0};
        unsigned bits;
        for (bits = 8; bits <= 64; bits *= 2) {
            memset(&path, 0, sizeof(path));
            if (find_member(p->options->types, record, offset, bits, &path)) break;
        }
        if (bits > 64 || !path.count || path.scalar.kind != XDC_IR_INTEGER || bits / 8 > 8 - offset)
            return fail(p, "register aggregate result has no exact member interval", source);
        xdc_ast_id value = xdc_ast_extract(&p->ast, result, offset * 8, bits);
        /* The unsigned container is needed for shifts and masks. At a
         * completed field assignment an equal-width view of a matching
         * declared scalar can use that scalar's own spelling. */
        if (value != XDC_IR_NONE)
            for (unsigned depth = 0; depth < 128; depth++) {
                const xdc_ast_expression *view = p->ast.expressions + value;
                if ((view->op != XDC_IR_TRUNC && view->op != XDC_IR_ZEXT && view->op != XDC_IR_COPY) || view->input_count != 1 || view->type.bits != bits ||
                    p->ast.expressions[view->inputs[0]].type.bits != bits)
                    break;
                xdc_ir_type declared;
                if (!declared_expression_type(p, view->inputs[0], &declared, 0) || !equal_source_type(declared, path.scalar)) break;
                value = view->inputs[0];
            }
        if (value == XDC_IR_NONE || !indent(p, level) || !xdc_append(&p->text, name) || !print_member_path(p, &path, false) || !xdc_append(&p->text, " = ") ||
            !expression(p, value, 0, path.scalar, 0) || !xdc_append(&p->text, ";\n"))
            return false;
        offset += bits / 8;
    }
    return true;
}
static const xdc_source_value_binding *named_return(source_printer *p, xdc_ir_id value)
{
    if (!display(p) || value == XDC_IR_NONE) return NULL;
    xdc_ast_id ast = return_ast(p, value);
    if (ast >= p->ast.count) return NULL;
    const xdc_ast_expression *e = p->ast.expressions + ast;
    const xdc_source_value_binding *named = e->op == XDC_AST_LEAF ? named_value(p, e->source, NULL) : NULL;
    return named && named->type == p->options->result_type ? named : NULL;
}
/* A typed floating tail call and its return occupy one instruction block.
 * Print the call once at that site, without introducing a temporary. */
static xdc_ir_id returned_float_call(source_printer *p, const xdc_ir_block *block)
{
    if (!display(p) || !p->options->exact_negation || p->options->cplusplus || p->options->return_type.kind != XDC_IR_FLOAT ||
        block->terminator != XDC_IR_RETURN || block->result == XDC_IR_NONE) return XDC_IR_NONE;
    const xdc_ast_id ast = xdc_ast_value(&p->ast, block->result);
    if (ast >= p->ast.count || p->ast.expressions[ast].op != XDC_AST_LEAF) return XDC_IR_NONE;
    const xdc_ir_id id = p->ast.expressions[ast].source;
    if (id >= p->graph->node_count) return XDC_IR_NONE;
    const xdc_ir_node *n = p->graph->nodes + id;
    return n->op == XDC_IR_CALL && n->block < p->graph->block_count && p->graph->blocks + n->block == block &&
           n->type.kind == XDC_IR_FLOAT && n->type.bits == p->options->return_type.bits && !named_value(p, id, NULL) ? id : XDC_IR_NONE;
}
static bool return_statement(source_printer *p, const xdc_ir_block *block, unsigned level)
{
    p->current_statement = XDC_IR_NONE;
    if (p->options->returned_tls) {
        const xdc_source_global_binding *global = p->options->globals + p->options->returned_tls - 1;
        return indent(p, level) && xdc_append(&p->text, "return &") && source_identity(p, global->name) && xdc_append(&p->text, ";\n");
    }
    if (returned_float_call(p, block) != XDC_IR_NONE) return true;
    const xdc_source_value_binding *named = named_return(p, block->result);
    if (named) return indent(p, level) && xdc_printf(&p->text, "return %s;\n", p->names[named->value]);
    if (display(p) && block->result != XDC_IR_NONE && p->options->result_type != XDC_TYPE_NONE) {
        xdc_ast_id leaf;
        int64_t count;
        xdc_type_id type;
        xdc_ast_id value = value_ast(p, block->result);
        if (array_pointer_term(p, value, &leaf, &count, &type) &&
            xdc_type_unalias(p->options->types, type) == xdc_type_unalias(p->options->types, p->options->result_type))
            return indent(p, level) && xdc_append(&p->text, "return ") && array_pointer_print(p, leaf, count, 0, 0) && xdc_append(&p->text, ";\n");
    }
    if (p->aggregate_result_name && block->result != XDC_IR_NONE) {
        xdc_ast_id result = return_ast(p, block->result);
        return result != XDC_IR_NONE && aggregate_fields(p, p->options->result_type, p->aggregate_result_name, result, block->result, level) && indent(p, level) &&
               xdc_printf(&p->text, "return %s;\n", p->aggregate_result_name);
    }
    bool frame = !display(p) && p->options->local_count;
    if (frame) {
        if (block->result != XDC_IR_NONE && (!indent(p, level) || !xdc_append(&p->text, "xdc_return_value = ") ||
                                             !expression(p, return_ast(p, block->result), 0, p->options->return_type, 0) || !xdc_append(&p->text, ";\n")))
            return false;
        if (!indent(p, level) || !xdc_printf(&p->text, "xdc_private_stack_release(xdc_frame_base, UINT64_C(%" PRIu64 "));\n", p->options->frame_bytes)) return false;
    }
    if (!indent(p, level) || !xdc_append(&p->text, "return")) return false;
    if (block->result != XDC_IR_NONE &&
        (!xdc_append(&p->text, " ") || !(frame ? xdc_append(&p->text, "xdc_return_value") : expression(p, return_ast(p, block->result), 0, p->options->return_type, 0))))
        return false;
    return xdc_append(&p->text, ";\n");
}
static bool edge(source_printer *p, uint32_t from, uint32_t to, unsigned level)
{
    bool omit_one = from == p->omitted_edge_from && to == p->omitted_edge_to && p->omitted_phi != XDC_IR_NONE;
    if (from == p->omitted_edge_from && to == p->omitted_edge_to && !omit_one) return true;
    /* A goto's copies are those of its real edge (the phantom's slot). */
    uint32_t match = from;
    size_t goto_index;
    if (goto_stub(p, to, &goto_index)) {
        match = to + 1;
        to = p->goto_target[goto_index];
    }
    const xdc_ir_block *target = p->graph->blocks + to;
    size_t incoming = SIZE_MAX;
    if (from == XDC_IR_NONE && to == 0) incoming = 0;
    for (size_t i = 0; i < target->predecessor_count; i++)
        if (target->predecessors[i] == match) incoming = i + (to == 0);
    if (incoming == SIZE_MAX) return fail(p, "invalid source phi edge", XDC_IR_NONE);
    bool saved_edge = p->on_edge;
    uint32_t saved_from = p->edge_from, saved_to = p->edge_to;
    p->on_edge = from != XDC_IR_NONE;
    p->edge_from = from;
    p->edge_to = to;
    size_t copies = 0;
    bool direct = true;
    xdc_ir_id written[128], ids[128];
    xdc_ast_id values[128];
    size_t order[128];
    unsigned char pending[128] = {0}, reads[128][128] = {{0}};
    for (size_t v = p->phi_begin[to]; v < p->phi_begin[to + 1]; v++) {
        xdc_ir_id id = p->phis[v];
        if (!p->needed[id] || phi_assignment_empty(p, id, incoming)) continue;
        if (omit_one && p->phi_group[id] == p->phi_group[p->omitted_phi]) continue;
        if (copies < 128) {
            ids[copies] = id;
            written[copies] = source_storage(p, id);
            values[copies] = phi_value_ast(p, p->graph->nodes[id].inputs[incoming], id);
            pending[copies] = 1;
        } else direct = false;
        copies++;
    }
    size_t work = 100000;
    if (direct)
        for (size_t i = 0; i < copies; i++)
            for (size_t j = 0; j < copies; j++)
                if (i != j) {
                    if (written[i] == written[j]) direct = false;
                    reads[i][j] = copies_read_storage(p, values[i], written + j, 1, &work, 0) ||
                                  ((p->graph->address16 || p->options->exact_negation) && copies_read_storage(p, values[i], ids + j, 1, &work, 0));
                }
    /* Schedule a write only after every other RHS reading its old storage.
     * Self reads are safe; a cycle (including a swap) uses simultaneous-copy
     * temporaries. Compute the complete order before emitting any assignment. */
    if (direct)
        for (size_t step = 0; step < copies; step++) {
            size_t candidate = SIZE_MAX;
            for (size_t i = 0; i < copies; i++)
                if (pending[i]) {
                    bool safe = true;
                    for (size_t j = 0; j < copies; j++)
                        if (pending[j] && reads[j][i]) {
                            safe = false;
                            break;
                        }
                    if (safe) {
                        candidate = i;
                        break;
                    }
                }
            if (candidate == SIZE_MAX) {
                direct = false;
                break;
            }
            order[step] = candidate;
            pending[candidate] = 0;
        }
    if (direct) {
        for (size_t i = 0; i < copies; i++) {
            size_t k = order[i];
            xdc_ir_id id = ids[k];
            if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[id]) || !expression(p, values[k], 0, p->locals[id], 0) || !xdc_append(&p->text, ";\n"))
                return false;
        }
        p->on_edge = saved_edge;
        p->edge_from = saved_from;
        p->edge_to = saved_to;
        return true;
    }
    /* Otherwise evaluate every RHS before overwriting any destination. */
    for (size_t v = p->phi_begin[to]; v < p->phi_begin[to + 1]; v++) {
        xdc_ir_id id = p->phis[v];
        if (!p->needed[id]) continue;
        const xdc_ir_node *phi = p->graph->nodes + id;
        if (omit_one && p->phi_group[id] == p->phi_group[p->omitted_phi]) continue;
        if (p->coalesced[id] != XDC_IR_NONE && value_ast(p, phi->inputs[incoming]) == value_ast(p, p->coalesced[id])) continue;
        if (phi_assignment_empty(p, id, incoming)) continue;
        xdc_ast_id ast = phi_value_ast(p, phi->inputs[incoming], id);
        p->edge_temp_used[id] = 1;
        if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->edge_names[id]) || !expression(p, ast, 0, p->locals[id], 0) || !xdc_append(&p->text, ";\n"))
            return false;
    }
    for (size_t v = p->phi_begin[to]; v < p->phi_begin[to + 1]; v++) {
        xdc_ir_id id = p->phis[v];
        if (!p->needed[id]) continue;
        if (omit_one && p->phi_group[id] == p->phi_group[p->omitted_phi]) continue;
        if (phi_assignment_empty(p, id, incoming)) continue;
        if (!indent(p, level) || !xdc_printf(&p->text, "%s = %s;\n", p->names[id], p->edge_names[id])) return false;
    }
    p->on_edge = saved_edge;
    p->edge_from = saved_from;
    p->edge_to = saved_to;
    return true;
}
static int bitfield_store(source_printer *, xdc_ir_id, unsigned);
/* Instruction comments of a block, once, each on its own line. */
static bool emit_comments(source_printer *p, uint32_t block, unsigned level)
{
    if (!display(p) || p->comment_trial) return true;
    for (size_t i = 0; i < p->options->comment_count && i < 64; i++)
        if (p->comment_block[i] == block && !p->comment_done[i]) {
            p->comment_done[i] = 1;
            if (!indent(p, level) || !xdc_printf(&p->text, "/* %s */\n", p->options->comments[i].text)) return false;
        }
    return true;
}
/* The label of a goto target (a mapped label name, else Ghidra's LAB_). */
static const char *goto_label(source_printer *p, uint32_t target)
{
    for (size_t i = 0; i < p->goto_count; i++)
        if (p->goto_target[i] == target) {
            if (!p->goto_labels[i][0]) {
                uint64_t at = p->real_graph->blocks[target].address;
                for (size_t k = 0; k < p->options->label_count && k < 64; k++)
                    if (p->options->labels[k].address == at) {
                        snprintf(p->goto_labels[i], sizeof(p->goto_labels[i]), "%s", p->options->labels[k].name);
                        p->used_labels |= UINT64_C(1) << k;
                    }
                if (!p->goto_labels[i][0]) snprintf(p->goto_labels[i], sizeof(p->goto_labels[i]), "LAB_%08llx", (unsigned long long)at);
            }
            return p->goto_labels[i];
        }
    return NULL;
}
static bool statements_emit_label(const source_printer *p, uint32_t block)
{
    return p->shadowed && !p->comment_trial && block < p->real_blocks;
}
static bool emit_label(source_printer *p, uint32_t block, unsigned level)
{
    if (!statements_emit_label(p, block)) return true;
    const char *label = goto_label(p, block);
    return !label || (indent(p, level ? level - 1 : 0) && xdc_printf(&p->text, "%s:\n", label));
}
/* The declared pointer type a store's destination carries, when the store
 * writes exactly that whole pointer object: the type a converted value takes
 * in the printed text. Wherever a store is rendered, the value beside it is
 * converted to this type rather than to the graph view of its width. */
static xdc_type_id pointer_slot_type(source_printer *p, xdc_ast_id address, xdc_ir_type t)
{
    uint64_t delta;
    size_t local = local_address(p, address, &delta);
    if (!display(p) || local == SIZE_MAX || delta || p->options->local_objects[local].count || p->options->local_objects[local].type == XDC_TYPE_NONE)
        return XDC_TYPE_NONE;
    const xdc_type_node *declared = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->local_objects[local].type));
    if (declared && declared->kind == XDC_TYPE_POINTER && !declared->relative && declared->sized && declared->size * 8 == t.bits)
        return p->options->local_objects[local].type;
    return XDC_TYPE_NONE;
}
/* A caller-provided result object is passed as a machine word. With no
 * declared type, prefer a pointer only if every use passes a local address. */
static bool local_pointer_parameter(source_printer *p, size_t first, unsigned arg)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *call = g->nodes + first;
    if (!display(p) || p->options->cplusplus || !p->options->terminate_labels || p->byte_addresses ||
        !p->options->local_count || g->nodes[call->inputs[arg]].type.bits != 64 ||
        named_value(p, call->inputs[arg], NULL) || type_binding(p, call->inputs[arg])) return false;
    for (size_t i = first; i < g->node_count; ++i) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->indirect_call || n->immediate != call->immediate ||
            (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable)) continue;
        uint64_t delta;
        if (arg >= n->input_count || argument_local(p, (xdc_ir_id)i, arg) ||
            given_address(p, call_argument_ast(p, (xdc_ir_id)i, arg), &delta) == SIZE_MAX) return false;
    }
    return true;
}

/* Whether the declaration written for the callee of this call has a pointer
 * there: it follows the first call to it. */
static bool declares_pointer(source_printer *p, xdc_ir_id call, unsigned arg)
{
    const xdc_ir_graph *const g = p->graph;
    const xdc_ir_node *n = g->nodes + call;
    for (size_t i = 0; i < call && !n->indirect_call; i++) {
        const xdc_ir_node *const other = g->nodes + i;
        if (other->op != XDC_IR_CALL || other->indirect_call || other->immediate != n->immediate || arg >= other->input_count || (other->block != XDC_IR_NONE && !g->blocks[other->block].reachable)) continue;
        n = other;
        break;
    }
    const size_t mark = p->text.size;
    const bool pointer = value_type(p, n->inputs[arg], g->nodes[n->inputs[arg]].type) && p->text.size > mark && p->text.data[p->text.size - 1] == '*';
    p->text.size = mark;
    if (p->text.data) p->text.data[mark] = '\0';
    return pointer;
}
/* The declaration follows the first call. A different call may supply
 * local storage in the same integer argument slot. Keep the scalar calls
 * unchanged and convert only the local address through uintptr_t. */
static bool mixed_local_argument(source_printer *p, xdc_ir_id call, unsigned arg, xdc_ast_id argument)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + call;
    uint64_t delta;
    if (!p->untyped_argument || !p->options->terminate_labels || p->options->cplusplus || p->byte_addresses ||
        n->indirect_call || n->intrinsic || g->nodes[n->inputs[arg]].type.bits != 64 ||
        given_address(p, argument, &delta) == SIZE_MAX || declares_pointer(p, call, arg)) return false;
    for (size_t i = 0; i < g->node_count; ++i) {
        const xdc_ir_node *other = g->nodes + i;
        if (i == call || other->op != XDC_IR_CALL || other->indirect_call || other->immediate != n->immediate ||
            arg >= other->input_count || (other->block != XDC_IR_NONE && !g->blocks[other->block].reachable)) continue;
        if (given_address(p, call_argument_ast(p, (xdc_ir_id)i, arg), &delta) == SIZE_MAX) return true;
    }
    return false;
}

static bool statements(source_printer *p, uint32_t block, unsigned level)
{
    if (!emit_comments(p, block, level) || !emit_label(p, block, level)) return false;
    p->block = block;
    p->on_edge = false;
    int bitfield_handled = 0;
    for (size_t i, at_node = 0; next_in_block(p, block, &at_node, &i);) {
        const xdc_ir_node *n = p->graph->nodes + i;
        if (n->op == XDC_IR_STORE && split_array(p, value_ast(p, n->inputs[2]))) return fail(p, "two places of what may be one array on the stack", (xdc_ir_id)i);
        if (private_store(p, i)) continue;
        if (p->for_skip && p->for_skip[i]) continue;
        if (p->load_forward && n->op == XDC_IR_STORE && folded_store(p, (xdc_ir_id)i)) continue;
        if (n->op == XDC_IR_STORE && p->fused_store && p->fused_store[i]) continue;
        if (n->op == XDC_IR_STORE && !private_store(p, i) && outside_variables(p, value_ast(p, n->inputs[2]))) return fail(p, "a stack address inside no variable", (xdc_ir_id)i);
        for (size_t arg = 1; n->op == XDC_IR_CALL && arg < n->input_count; arg++)
        {
            if (outside_variables(p, call_argument_ast(p, (xdc_ir_id)i, (unsigned)arg))) return fail(p, "a stack address inside no variable", (xdc_ir_id)i);
            if (split_array(p, call_argument_ast(p, (xdc_ir_id)i, (unsigned)arg))) return fail(p, "two places of what may be one array on the stack", (xdc_ir_id)i);
        }
        p->current_statement = (xdc_ir_id)i;
        size_t binding_index = 0;
        const xdc_source_value_binding *named = n->op == XDC_IR_PHI ? NULL : named_value(p, (xdc_ir_id)i, &binding_index);
        if (named && p->needed[i]) {
            xdc_ast_id definition = named_definition(p, (xdc_ir_id)i);
            if (display(p) && scalar_named_type(p->options->types, named->type, n->type.bits)) {
                /* The retained LOAD reads its object here (as a materialized load). */
                if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[i])) return false;
                p->inline_load[i] = 1;
                bool read = expression(p, definition, 0, scalar_named_ir(p, named->type), 0);
                p->inline_load[i] = 0;
                if (!read || !xdc_append(&p->text, ";\n")) return false;
            } else if (display(p)) {
                if (!aggregate_fields(p, named->type, p->names[i], definition, (xdc_ir_id)i, level)) return false;
            } else if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[i]) || !expression(p, definition, 0, n->type, 0) || !xdc_append(&p->text, ";\n"))
                return false;
            p->used_values |= UINT64_C(1) << binding_index;
        } else if (p->materialized[i] && conditional_select(p, (xdc_ir_id)i) && p->needed[i]) {
            /* v = old; if (c) { v = new; } */
            xdc_ast_id kept = value_ast(p, n->inputs[2]), moved = value_ast(p, n->inputs[1]);
            xdc_ast_id predicate = xdc_ast_condition_at(&p->ast, &p->flow, block, n->inputs[0], false);
            if (kept == XDC_IR_NONE || moved == XDC_IR_NONE || predicate == XDC_IR_NONE) return fail(p, "conditional move has no source form", (xdc_ir_id)i);
            if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[i]) || !expression(p, kept, 0, p->locals[i].bits ? p->locals[i] : n->type, 0) ||
                !xdc_append(&p->text, ";\n") || !indent(p, level) || !xdc_append(&p->text, "if (") || !expression(p, predicate, 0, integer_type(1, false), 0) ||
                !xdc_append(&p->text, ") {\n") || !indent(p, level + 1) || !xdc_printf(&p->text, "%s = ", p->names[i]) ||
                !expression(p, moved, 0, p->locals[i].bits ? p->locals[i] : n->type, 0) || !xdc_append(&p->text, ";\n") || !indent(p, level) ||
                !xdc_append(&p->text, "}\n"))
                return false;
        } else if (p->explicit_value && p->explicit_value[i] && p->needed[i]) {
            xdc_ast_id definition = named_definition(p, (xdc_ir_id)i);
            if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[i]) || !expression(p, definition, 0, node_type(p, (xdc_ir_id)i), 0) ||
                !xdc_append(&p->text, ";\n"))
                return false;
        } else if (p->merged && p->merged[i] != XDC_IR_NONE) {
            /* The loop-carried update is always observed by its phi. It is
             * stored in that phi's variable, which holds the variable's own
             * width alone: the value written is that low projection, exactly
             * as phi_value_ast writes one on an incoming edge, and a widening
             * the declaration already discards is not part of the statement. */
            xdc_ast_id definition = named_definition(p, (xdc_ir_id)i);
            xdc_ir_type held = p->locals[p->merged[i]];
            if (definition != XDC_IR_NONE && definition < p->ast.count && held.kind == XDC_IR_INTEGER && held.bits &&
                held.bits < p->ast.expressions[definition].type.bits)
                definition = xdc_ast_narrow(&p->ast, definition, held.bits);
            /* A floating variable takes the value, not its bits. */
            if (definition != XDC_IR_NONE && definition < p->ast.count && held.kind == XDC_IR_FLOAT && p->ast.expressions[definition].type.kind != XDC_IR_FLOAT) {
                const xdc_ast_expression *d = p->ast.expressions + definition;
                if (d->op == XDC_IR_BITCAST && p->ast.expressions[d->inputs[0]].type.kind == XDC_IR_FLOAT && p->ast.expressions[d->inputs[0]].type.bits == held.bits)
                    definition = d->inputs[0];
                else definition = d->type.bits == held.bits ? xdc_ast_reinterpret(&p->ast, definition, held) : XDC_IR_NONE;
            }
            if (definition == XDC_IR_NONE) return fail(p, p->ast.error ? p->ast.error : "merged loop update has no source form", (xdc_ir_id)i);
            if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[i]) || !expression(p, definition, 0, held, 0) || !xdc_append(&p->text, ";\n")) return false;
        } else if (n->op == XDC_IR_STORE && display(p) && !private_store(p, i) && (bitfield_handled = bitfield_store(p, (xdc_ir_id)i, level)) != 0) {
            if (bitfield_handled < 0) return false;
        } else if (n->op == XDC_IR_STORE && p->string_store && p->string_store[i]) {
            for (size_t r = 0; p->string_store[i] == 2 && r < p->string_count; r++)
                if (p->strings[r].last == (xdc_ir_id)i && !string_statement(p, p->strings + r, level)) return false;
        } else if (n->op == XDC_IR_STORE && store_split(p, (xdc_ir_id)i)) {
            if (!split_store(p, store_split(p, (xdc_ir_id)i), level)) return false;
        } else if (n->op == XDC_IR_STORE) {
            xdc_ir_id value = n->inputs[2];
            xdc_ir_type t = p->graph->nodes[value].type;
            if (!indent(p, level)) return false;
            p->facet = 0;
            p->facet_hit = false;
            for (size_t k = 0; display(p) && k < p->options->union_facet_count && k < 64; k++)
                if (p->options->union_facets[k].address == n->origin.address) {
                    p->facet = (int)k + 1;
                    break;
                }
            xdc_ast_id stored_ast = display(p) ? value_ast(p, value) : XDC_IR_NONE;
            const xdc_ast_expression *stored_e = stored_ast < p->ast.count ? p->ast.expressions + stored_ast : NULL;
            xdc_ir_type float_view = {t.bits, XDC_IR_FLOAT, false, 0, false};
            if (stored_e && stored_e->op == XDC_IR_BITCAST && t.kind != XDC_IR_FLOAT && p->ast.expressions[stored_e->inputs[0]].type.kind == XDC_IR_FLOAT &&
                memory_type(p, value_ast(p, n->inputs[1]), float_view).kind == XDC_IR_FLOAT) {
                /* IEEE bits written to a floating member (union selection). */
                p->lvalue_store = true;
                const bool place = lvalue(p, value_ast(p, n->inputs[1]), float_view, 0);
                p->lvalue_store = false;
                if (!place || !xdc_append(&p->text, " = ") || !expression(p, stored_e->inputs[0], 0, float_view, 0))
                    return false;
            } else if (display(p)) {
                xdc_ir_type carried = t;
                t = memory_type(p, value_ast(p, n->inputs[1]), t);
                if (p->facet) {
                    /* The facet's member, not the access interpretation, gives the stored type. */
                    const xdc_source_union_facet *facet = p->options->union_facets + p->facet - 1;
                    member_path trial = {0};
                    trial.want = carried;
                    trial.want_set = true;
                    trial.facet_set = true;
                    trial.facet_type = facet->type;
                    trial.facet_field = facet->field;
                    if (global_member(p, value_ast(p, n->inputs[1]), carried.bits, &trial) != SIZE_MAX && trial.facet_hit) t = trial.scalar;
                }
                /* A store narrower than a scalar slot with no declared type keeps
                 * the rest of it. Ghidra has no member to address there, so it
                 * assigns the whole slot the concatenation of the surviving
                 * piece and the stored value; a piece in the middle leaves
                 * both ends surviving and keeps the pointer form below. */
                unsigned concat_tail = 0, tail_bytes = 0;
                size_t tail_local = 0;
                {
                    uint64_t delta;
                    size_t local = local_address(p, value_ast(p, n->inputs[1]), &delta);
                    const xdc_source_local_object *slot = local == SIZE_MAX ? NULL : p->options->local_objects + local;
                    unsigned width = t.bits / 8;
                    if (display(p) && slot && slot->type == XDC_TYPE_NONE && !slot->count && t.bits && t.bits % 8 == 0 && width < slot->size &&
                        delta + width <= slot->size && (!delta || delta + width == slot->size)) {
                        unsigned rest = (unsigned)(slot->size - width);
                        if (p->options->exact_negation) { /* C proper: the part of the object in memory. */
                            if (!xdc_append(&p->text, "*(") || !access_type(p, t) || !xdc_append(&p->text, delta ? " *)((" : " *)&") ||
                                (delta && (!type(p, integer_type(8, false)) || !xdc_append(&p->text, " *)&"))) || !source_identity(p, local_name(p, local)) ||
                                (delta && !xdc_printf(&p->text, " + %" PRIu64 ")", delta)) || !xdc_append(&p->text, " = "))
                                return false;
                            concat_tail = 3;
                        } else if (!delta) { /* The low bytes: the high piece comes first. */
                            if (!source_identity(p, local_name(p, local)) || !xdc_printf(&p->text, " = CONCAT%u%u(", rest, width) ||
                                !source_identity(p, local_name(p, local)) || !xdc_printf(&p->text, "._%u_%u_, ", width, rest))
                                return false;
                            concat_tail = 1;
                        } else { /* The high bytes: the low piece comes last. */
                            if (!source_identity(p, local_name(p, local)) || !xdc_printf(&p->text, " = CONCAT%u%u(", width, rest)) return false;
                            concat_tail = 2;
                            tail_bytes = rest;
                            tail_local = local;
                        }
                        if (local < 64) p->used_locals |= UINT64_C(1) << local;
                    }
                }
                if (!concat_tail) {
                    p->lvalue_store = true;
                    bool written = lvalue(p, value_ast(p, n->inputs[1]), t, 0);
                    p->lvalue_store = false;
                    if (!written || !xdc_append(&p->text, " = ")) return false;
                }
                {
                    uint64_t delta;
                    size_t local = local_address(p, value_ast(p, n->inputs[1]), &delta);
                    if (local != SIZE_MAX && !delta && p->options->local_objects[local].type != XDC_TYPE_NONE) {
                        const xdc_type_node *declared = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->local_objects[local].type));
                        if (declared && declared->kind == XDC_TYPE_POINTER && declared->relative) p->relative_context = declared;
                    }
                }
                /* A store to a global of pointer-to-array type. */
                xdc_type_id destination = XDC_TYPE_NONE;
                {
                    const xdc_ast_id at = value_ast(p, n->inputs[1]);
                    if (at < p->ast.count && p->ast.expressions[at].op == XDC_IR_CONSTANT)
                        for (size_t g = 0; g < p->options->global_count; g++)
                            if (p->options->globals[g].address == p->ast.expressions[at].immediate) destination = p->options->globals[g].type;
                }
                int object = destination != XDC_TYPE_NONE ? array_object_address(p, value_ast(p, value), destination) : 0;
                if (object) {
                    if (object < 0) return false;
                } else if (t.kind == XDC_IR_FLOAT && carried.kind != XDC_IR_FLOAT) {
                    /* Integer-carried bits stored into an IEEE object. */
                    xdc_ast_id stored = value_ast(p, value);
                    if (stored < p->ast.count && p->ast.expressions[stored].op == XDC_IR_CONSTANT) {
                        if (!float_bits_literal(p, p->ast.expressions[stored].immediate, t.bits)) return false;
                    } else if (!xdc_printf(&p->text, "FLOAT%u_BITS(", t.bits / 8) || !print_value(p, value, carried) || !xdc_append(&p->text, ")")) return false;
                } else {
                    p->pointer_destination = pointer_slot_type(p, value_ast(p, n->inputs[1]), t);
                    bool stored = print_value(p, value, t);
                    p->pointer_destination = XDC_TYPE_NONE;
                    if (!stored) return false;
                }
                if (concat_tail == 1 && !xdc_append(&p->text, ")")) return false;
                if (concat_tail == 2 && (!xdc_append(&p->text, ", ") || !source_identity(p, local_name(p, tail_local)) || !xdc_printf(&p->text, "._0_%u_)", tail_bytes)))
                    return false;
            } else if (!xdc_printf(&p->text, "xdc_store_le_%u(", t.bits) || !print_value(p, n->inputs[1], p->graph->nodes[n->inputs[1]].type) ||
                       !xdc_append(&p->text, ", ") || !print_value(p, value, t) || !xdc_append(&p->text, ")"))
                return false;
            if (!xdc_append(&p->text, ";\n")) return false;
            if (p->facet && p->facet_hit) p->used_facets |= UINT64_C(1) << (p->facet - 1);
            p->facet = 0;
            p->facet_hit = false;
        } else if (n->op == XDC_IR_LOAD && p->needed[i] && !p->inline_load[i] && !(p->load_forward && p->load_forward[i] != XDC_IR_NONE)) {
            if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[i])) return false;
            p->inline_load[i] = 1;
            bool ok = print_value(p, (xdc_ir_id)i, n->type);
            p->inline_load[i] = 0;
            if (!ok || !xdc_append(&p->text, ";\n")) return false;
        } else if (fp_operation(n->op) && !p->inline_fp[i] && display(p) && !p->needed[i] && (n->op == XDC_IR_FP_COMPARE || exact_dead_conversion(p, i))) {
            /* An unobserved comparison has no source-level effect in DISPLAY. */
        } else if (fp_operation(n->op) && (!p->inline_fp[i] || (p->needed[i] && p->phi_group[i] != i))) {
            /* A value printed at each use that is also a variable shared with others is set here all the same. */
            if (!indent(p, level)) return false;
            if (p->needed[i] && !xdc_printf(&p->text, "%s = ", p->names[i])) return false;
            if (!p->needed[i] && display(p) && !xdc_append(&p->text, "(void)(")) return false;
            if (!fp_expression(p, (xdc_ir_id)i, 0, 0) || (!p->needed[i] && display(p) && !xdc_append(&p->text, ")")) || !xdc_append(&p->text, ";\n")) return false;
        } else if (n->op == XDC_IR_CALL) {
            for (unsigned arg = 1; arg < n->input_count; arg++) {
                const aggregate_argument *local = argument_local(p, (xdc_ir_id)i, arg);
                if (local && !aggregate_fields(p, local->type, local->name, call_argument_ast(p, (xdc_ir_id)i, arg), n->inputs[arg], level)) return false;
            }
            if (!indent(p, level)) return false;
            if (n->block < p->graph->block_count && returned_float_call(p, p->graph->blocks + n->block) == i) {
                if (!xdc_append(&p->text, "return ")) return false;
            } else if (p->call_store && p->call_store[i] != XDC_IR_NONE) {
                /* local = callee(...): the result's only use is the next store. */
                const xdc_ir_node *st = p->graph->nodes + p->call_store[i];
                xdc_ir_type t = memory_type(p, value_ast(p, st->inputs[1]), p->graph->nodes[st->inputs[2]].type);
                p->lvalue_store = true;
                bool written = lvalue(p, value_ast(p, st->inputs[1]), t, 0);
                p->lvalue_store = false;
                if (!written || !xdc_append(&p->text, " = ")) return false;
            } else if (n->type.bits && p->needed[i] && !xdc_printf(&p->text, "%s = ", p->names[i])) return false;
            bool ok;
            unsigned arguments = n->input_count;
            if (n->indirect_call) {
                /* Ghidra: a call through a computed target is (*target)(args). */
                arguments--;
                xdc_ast_id callee = value_ast(p, n->inputs[arguments]);
                ok = callee != XDC_IR_NONE && xdc_append(&p->text, "(*");
                if (ok && p->options->terminate_labels) {
                    /* C calls through a pointer to function, not an integer. */
                    const char *registers = NULL;
                    bool removes = false;
                    for (size_t k = 0; k < p->options->removing_site_count; k++) removes = removes || p->options->removing_sites[k] == n->origin.address;
                    for (size_t k = 0; k < p->options->register_site_count; k++)
                        if (p->options->register_sites[k] == n->origin.address)
                            registers = p->options->thiscall_sites >> k & 1 ? "__thiscall" : p->options->register_site_convention;
                    ok = xdc_append(&p->text, "(") && (n->type.bits && n->type.kind != XDC_IR_MEMORY ? type(p, n->type) : xdc_append(&p->text, "void")) &&
                         xdc_append(&p->text, " (") && (!registers || (xdc_append(&p->text, registers) && xdc_append(&p->text, " "))) && (registers || !removes || xdc_append(&p->text, "__stdcall ")) && xdc_append(&p->text, "*)(");
                    for (unsigned arg = 1; ok && arg < arguments; arg++)
                        ok = (arg == 1 || xdc_append(&p->text, ", ")) && type(p, p->graph->nodes[n->inputs[arg]].type);
                    ok = ok && (arguments > 1 || xdc_append(&p->text, "void")) && xdc_append(&p->text, "))");
                }
                /* Real mode: the target is an offset in the code segment, and
                 * CODE16(offset) is the host's pointer to the function there,
                 * as NEAR16 is for data. */
                if (ok && p->graph->address16 && p->options->terminate_labels)
                    /* CODE32(pointer): the same for a far pointer, segment above offset. */
                    ok = xdc_append(&p->text, p->graph->nodes[n->inputs[arguments]].type.bits == 32 ? "CODE32(" : "CODE16(") && expression(p, callee, 0, p->graph->nodes[n->inputs[arguments]].type, 0) && xdc_append(&p->text, "))(");
                else ok = ok && expression(p, callee, 13, p->graph->nodes[n->inputs[arguments]].type, 0) && xdc_append(&p->text, ")(");
            } else {
                char *name = xdc_identifier(n->name, XXDECOMPILER_C);
                if (!name) return fail(p, "cannot allocate callee name", (xdc_ir_id)i);
                ok = xdc_printf(&p->text, "%s(", name);
                free(name);
            }
            size_t index = 0;
            const xdc_source_callee_binding *binding = n->indirect_call ? NULL : callee_binding(p, n->immediate, &index);
            for (unsigned arg = 1; ok && arg < arguments; arg++) {
                ok = arg == 1 || xdc_append(&p->text, display(p) ? "," : ", ");
                if (binding && arg <= 8 && binding->structure16_bytes[arg - 1]) {
                    const xdc_ast_id address = call_argument_ast(p, (xdc_ir_id)i, arg);
                    if (address == XDC_IR_NONE) return false;
                    const xdc_ir_type t = p->ast.expressions[address].type;
                    ok = ok && xdc_printf(&p->text, "*(const xdc_arg_%u *)", binding->structure16_bytes[arg - 1]) &&
                         (t.bits != 16 || xdc_append(&p->text, "NEAR16(")) &&
                         expression(p, address, t.bits == 16 ? 0 : 12, t, 0) && (t.bits != 16 || xdc_append(&p->text, ")"));
                    continue;
                }
                const aggregate_argument *local = argument_local(p, (xdc_ir_id)i, arg);
                if (ok && display(p) && binding && !binding->indirect_result && arg <= binding->parameter_count && arg <= sizeof(binding->pointer_kinds) && !local && binding->pointer_kinds[arg - 1]) {
                    int rendered = typed_literal(p, call_argument_ast(p, (xdc_ir_id)i, arg), binding->pointer_kinds[arg - 1]);
                    if (rendered < 0) return false;
                    if (rendered) continue;
                }
                int global = !ok || local || !binding || arg - 1 >= binding->parameter_count || !binding->parameter_types
                                 ? 0
                                 : global_address_argument(p, call_argument_ast(p, (xdc_ir_id)i, arg), binding->parameter_types[arg - 1]);
                if (global < 0) ok = false;
                else if (!global && ok) {
                    /* A typed string in writable memory stays an address.
                     * Use the declared pointer type to preserve qualifiers. */
                    if (display(p) && binding && !local && !binding->indirect_result && arg <= binding->parameter_count &&
                        arg <= sizeof(binding->pointer_kinds) && binding->parameter_types && binding->parameter_types[arg - 1] != XDC_TYPE_NONE &&
                        string_pointer_type(binding->pointer_kinds[arg - 1])) {
                        xdc_ast_id value = call_argument_ast(p, (xdc_ir_id)i, arg);
                        if (value < p->ast.count && p->ast.expressions[value].op == XDC_IR_CONSTANT) {
                            ok = xdc_append(&p->text, "(") && graph_type(p, binding->parameter_types[arg - 1], false, 0) &&
                                 xdc_printf(&p->text, ")(uintptr_t)0x%" PRIx64, p->ast.expressions[value].immediate);
                            continue;
                        }
                    }
                    /* An untyped (undefined) parameter takes an object address as written in C. */
                    p->untyped_argument = display(p) && (!binding || arg - 1 >= binding->parameter_count || !binding->parameter_types ||
                                                         binding->parameter_types[arg - 1] == XDC_TYPE_NONE);
                    uint64_t within;
                    if (p->untyped_argument && p->options->cplusplus && !local && !n->indirect_call && local_address(p, call_argument_ast(p, (xdc_ir_id)i, arg), &within) != SIZE_MAX && !declares_pointer(p, (xdc_ir_id)i, arg)) p->untyped_argument = false;
                    /* The type a call through a pointer states has integers there. */
                    const bool stated = p->untyped_argument && p->options->cplusplus && p->options->terminate_labels && !local && n->indirect_call && p->graph->nodes[n->inputs[arg]].type.kind != XDC_IR_POINTER &&
                                        local_address(p, call_argument_ast(p, (xdc_ir_id)i, arg), &within) != SIZE_MAX;
                    if (stated) p->untyped_argument = false;
                    /* A callee without a stated prototype has no types to compare with. */
                    const bool typed = binding && arg - 1 < binding->parameter_count && binding->parameter_types;
                    xdc_ast_id leaf;
                    int64_t count;
                    xdc_type_id array_type;
                    xdc_ast_id argument = local ? XDC_IR_NONE : call_argument_ast(p, (xdc_ir_id)i, arg);
                    int object = typed && display(p) && !local && !stated && !p->untyped_argument ? array_object_address(p, argument, binding->parameter_types[arg - 1]) : 0;
                    if (object) {
                        ok = object > 0;
                        p->untyped_argument = false;
                    } else if (typed && display(p) && !local && !stated && !p->untyped_argument && array_pointer_term(p, argument, &leaf, &count, &array_type) &&
                               array_pointer_decays(p, array_type, binding->parameter_types[arg - 1])) {
                        /* The element array decays to the parameter's pointer: p[k], *p. */
                        p->untyped_argument = false;
                        const xdc_ast_expression *b = p->ast.expressions + leaf;
                        ok = count ? expression(p, leaf, 15, node_type(p, b->source), 1) && xdc_printf(&p->text, "[%lld]", (long long)count)
                                   : xdc_append(&p->text, "*") && expression(p, leaf, 13, node_type(p, b->source), 1);
                    } else if (arg == 1 && n->intrinsic == XDC_INTRINSIC_ALLOCA_WIN64) {
                        ok = xdc_append(&p->text, "32 + (") && expression(p, argument, 0, p->graph->nodes[n->inputs[arg]].type, 0) &&
                             xdc_append(&p->text, ")");
                    } else if (arg == 1 && xdc_intrinsic_pointer(n->intrinsic)) ok = xdc_append(&p->text, xdc_intrinsic_pointer(n->intrinsic)) && expression(p, argument, 13, p->graph->nodes[n->inputs[arg]].type, 0);
                    else if (!local && mixed_local_argument(p, (xdc_ir_id)i, arg, argument))
                        ok = xdc_append(&p->text, "(uintptr_t)(") && expression(p, argument, 0, p->graph->nodes[n->inputs[arg]].type, 0) && xdc_append(&p->text, ")");
                    else {
                        xdc_ir_type type = p->graph->nodes[n->inputs[arg]].type;
                        /* The wrapper's prototype uses void *. Keep that
                         * declaration but display its narrow format text. */
                        if (binding && binding->narrow_format == arg && type.kind == XDC_IR_POINTER && !type.pointee_bits)
                            type.pointee_bits = 8;
                        ok = local ? xdc_append(&p->text, local->name) : expression(p, argument, 0, type, 0);
                    }
                    p->untyped_argument = false;
                }
            }
            if (!ok || !xdc_append(&p->text, ");\n")) return false;
            if (binding) p->used_callees |= UINT64_C(1) << index;
        }
    }
    p->current_statement = XDC_IR_NONE;
    return true;
}
static int switch_gotos(source_printer *, uint32_t, unsigned);
/* True when the line at [from,end) is a label of the structured path --
 * `LAB_<hex>:` -- and nothing in the body jumps to it. */
static bool unnamed_structured_label(const source_printer *p, size_t from, size_t end, size_t start)
{
    const char *text = p->text.data;
    size_t at = from;
    while (at < end && text[at] == ' ') ++at;
    if (end - at < 6 || memcmp(text + at, "LAB_", 4)) return false;
    size_t name = at;
    at += 4;
    while (at < end && ((text[at] >= '0' && text[at] <= '9') || (text[at] >= 'a' && text[at] <= 'f'))) ++at;
    if (at == name + 4 || at + 2 != end || memcmp(text + at, ":\n", 2)) return false;
    /* A jump to it is "goto " followed by exactly this name and a semicolon. */
    size_t length = at - name;
    for (size_t i = start; i + 5 + length + 1 <= p->text.size; i++) {
        if (memcmp(text + i, "goto ", 5)) continue;
        if (!memcmp(text + i + 5, text + name, length) && text[i + 5 + length] == ';') return false;
    }
    return true;
}
/* Removes the `block_N:;` lines in the emitted body that no `goto block_N;`
 * names, and the `LAB_<hex>:` lines of the structured path that nothing jumps
 * to: whether a label is needed is settled only once the whole body is
 * written, because a jump to the block printed next is a fallthrough and is
 * never emitted, and because an attempt may roll text back and take another
 * shape. The fallback printer labels every block, because whether a jump to
 * one survives is only settled once the whole body is written: a jump to the
 * block printed next is a fallthrough and is not emitted, and the structured
 * paths emit jumps of their own. An unnamed label is dead text that a
 * compiler warns about, so this removes it rather than leaving the output to
 * be explained. */
static void drop_unused_block_labels(source_printer *p, size_t start)
{
    if (p->text.status != XXDECOMPILER_OK || start >= p->text.size) return;
    size_t count = p->graph->block_count;
    unsigned char *named = calloc(count ? count : 1, 1);
    if (!named) return;
    char *text = p->text.data;
    for (size_t i = start; i + 11 <= p->text.size; i++) {
        if (memcmp(text + i, "goto block_", 11)) continue;
        size_t at = i + 11, value = 0;
        while (at < p->text.size && text[at] >= '0' && text[at] <= '9') {
            value = value * 10 + (size_t)(text[at] - '0');
            ++at;
        }
        if (at > i + 11 && value < count) named[value] = 1;
    }
    size_t write = start, read = start;
    while (read < p->text.size) {
        size_t end = read;
        while (end < p->text.size && text[end] != '\n') ++end;
        if (end < p->text.size) ++end;
        bool drop = false;
        if (end - read > 8 && !memcmp(text + read, "block_", 6)) {
            size_t at = read + 6, value = 0;
            while (at < end && text[at] >= '0' && text[at] <= '9') {
                value = value * 10 + (size_t)(text[at] - '0');
                ++at;
            }
            drop = at > read + 6 && at + 3 == end && !memcmp(text + at, ":;\n", 3) && value < count && !named[value];
        }
        if (!drop) drop = unnamed_structured_label(p, read, end, start);
        if (!drop) {
            if (write != read) memmove(text + write, text + read, end - read);
            write += end - read;
        }
        read = end;
    }
    p->text.size = write;
    p->text.data[write] = '\0';
    free(named);
}

static bool body(source_printer *p)
{
    p->block = 0;
    memset(p->emitted, 0, p->graph->block_count);
    if (!edge(p, XDC_IR_NONE, 0, 1)) return false;
    for (size_t b = 0; b < p->graph->block_count; b++) {
        const xdc_ir_block *block = p->graph->blocks + b;
        if (!block->reachable || p->emitted[b]) continue;
        /* Every block keeps its label here; drop_unused_block_labels removes
         * the ones no surviving jump names, which is decidable from the
         * emitted text and not from the predecessor counts (a block can be
         * named by a jump the structured paths emit, or by none at all). */
        if ((b || block->predecessor_count) && !xdc_printf(&p->text, "block_%zu:;\n", b)) return false;
        if (!statements(p, (uint32_t)b, 1)) return false;
        switch (block->terminator) {
            case XDC_IR_RETURN:
                if (!return_statement(p, block, 1)) return false;
                break;
            case XDC_IR_JUMP: {
                /* The next block this loop will print, decided after this block's
                 * statements, since printing them can emit other blocks. */
                size_t next = b + 1;
                while (next < p->graph->block_count && (!p->graph->blocks[next].reachable || p->emitted[next])) ++next;
                if (!edge(p, (uint32_t)b, block->successors[0], 1)) return false;
                if ((next >= p->graph->block_count || block->successors[0] != next) && !xdc_printf(&p->text, "    goto block_%u;\n", block->successors[0])) return false;
                break;
            }
            case XDC_IR_BRANCH: {
                int recovered = switch_gotos(p, (uint32_t)b, 1);
                if (recovered < 0) return false;
                if (recovered) break;
                xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, (uint32_t)b, block->condition, false);
                uint32_t taken = block->successors[0], untaken = block->successors[block->successor_count - 1];
                size_t next = b + 1;
                while (next < p->graph->block_count && (!p->graph->blocks[next].reachable || p->emitted[next])) ++next;
                /* An else arm that only jumps to the block printed next is the
                 * fallthrough out of the if: its edge assignments belong after
                 * the closing brace, which is where control reaches them, and
                 * the taken arm ends in a jump so nothing else arrives there. */
                bool untaken_falls = next < p->graph->block_count && untaken == next && taken != untaken;
                if (!xdc_append(&p->text, "    if (") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n") ||
                    !edge(p, (uint32_t)b, taken, 2))
                    return false;
                const xdc_ir_block *exit = p->graph->blocks + taken;
                if (exit->terminator == XDC_IR_RETURN && exit->synthetic_parent == b && exit->predecessor_count == 1 && taken != untaken) {
                    if (!statements(p, taken, 2) || !return_statement(p, exit, 2)) return false;
                    p->emitted[taken] = true;
                } else if (!xdc_printf(&p->text, "        goto block_%u;\n", taken)) return false;
                if (untaken_falls) {
                    if (!xdc_append(&p->text, "    }\n") || !edge(p, (uint32_t)b, untaken, 1)) return false;
                } else if (!xdc_append(&p->text, "    } else {\n") || !edge(p, (uint32_t)b, untaken, 2) ||
                           !xdc_printf(&p->text, "        goto block_%u;\n    }\n", untaken))
                    return false;
                break;
            }
            case XDC_IR_NORETURN: {
                /* A cut edge of an irreducible loop goes on at its target. */
                size_t cut;
                if (goto_stub(p, (uint32_t)b, &cut)) {
                    if (!xdc_printf(&p->text, "    goto block_%u;\n", p->goto_target[cut])) return false;
                    break;
                }
                if (!xdc_append(&p->text, "    ") || !xdc_append(&p->text, noreturn_text(p, block->trap))) return false;
                break;
            }
            default: return fail(p, "unterminated source block", XDC_IR_NONE);
        }
    }
    return true;
}
static bool is_acyclic(const xdc_ir_graph *g)
{
    size_t *degree = calloc(g->block_count, sizeof(*degree));
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    if (!degree || !queue) {
        free(degree);
        free(queue);
        return false;
    }
    size_t reachable = 0, head = 0, tail = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            reachable++;
            for (unsigned e = 0; e < g->blocks[b].successor_count; e++) degree[g->blocks[b].successors[e]]++;
        }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && !degree[b]) queue[tail++] = (uint32_t)b;
    while (head < tail) {
        const xdc_ir_block *b = g->blocks + queue[head++];
        for (unsigned e = 0; e < b->successor_count; e++)
            if (!--degree[b->successors[e]]) queue[tail++] = b->successors[e];
    }
    free(queue);
    free(degree);
    return tail == reachable;
}
static bool phi_temp(const source_printer *p, xdc_ir_id id)
{
    uint32_t block = p->graph->nodes[id].block;
    size_t count = 0;
    for (size_t v = p->phi_begin[block]; v < p->phi_begin[block + 1]; v++) count += p->needed[p->phis[v]] != 0;
    return count > 1;
}
static bool edge_empty(source_printer *p, uint32_t from, uint32_t to)
{
    uint32_t match = from;
    size_t goto_index;
    if (goto_stub(p, to, &goto_index)) {
        match = to + 1;
        to = p->goto_target[goto_index];
    }
    const xdc_ir_block *b = p->graph->blocks + to;
    for (size_t i = p->phi_begin[to]; i < p->phi_begin[to + 1]; i++)
        if (p->needed[p->phis[i]]) {
            xdc_ir_id id = p->phis[i];
            size_t incoming = 0;
            while (incoming < b->predecessor_count && b->predecessors[incoming] != match) incoming++;
            if (incoming == b->predecessor_count) return false;
            incoming += to == 0;
            bool saved = p->on_edge;
            uint32_t saved_from = p->edge_from, saved_to = p->edge_to;
            p->on_edge = true;
            p->edge_from = from;
            p->edge_to = to;
            bool empty = phi_assignment_empty(p, id, incoming);
            p->on_edge = saved;
            p->edge_from = saved_from;
            p->edge_to = saved_to;
            if (empty) continue;
            if (p->coalesced[id] == XDC_IR_NONE) return false;
            xdc_ast_id original = xdc_ast_value_on_edge(&p->ast, &p->flow, from, to, p->coalesced[id]);
            xdc_ast_id replacement = xdc_ast_value_on_edge(&p->ast, &p->flow, from, to, p->graph->nodes[id].inputs[incoming]);
            if (original == XDC_IR_NONE || original != replacement) return false;
        }
    return true;
}
/* A sequence of equality tests over one immutable SSA expression can be
 * represented by a switch. This also consumes the ordinary binary branches
 * produced by checked indirect-jump recovery. The skipped false path must be
 * single-entry and have no effects or source-storage assignments. Case edge
 * copies remain at their original logical edge; shared destinations retain
 * their identity through the goto fallback. */
typedef struct source_switch {
    xdc_ast_id selector;
    uint64_t labels[128];
    uint32_t branches[128], targets[128], skipped[512], default_from, default_to;
    size_t count, skipped_count, wide_formal;
} source_switch;
static bool switch_comparison(source_printer *p, xdc_ast_id *selector, uint64_t *label, size_t *work)
{
    /* Equality is invariant under modular translation. Normalize constants
     * locally so (x-c)==k and x==(k+c) share a selector without disturbing
     * the flag AST's unsigned-range comparisons elsewhere. */
    for (unsigned depth = 0; depth < 512; depth++) {
        if (!*work || *selector >= p->ast.count) return false;
        --*work;
        const xdc_ast_expression e = p->ast.expressions[*selector];
        if ((e.op != XDC_IR_ADD && e.op != XDC_IR_SUB) || e.input_count != 2) return true;
        xdc_ast_id base = e.inputs[0], number = e.inputs[1];
        if (e.op == XDC_IR_ADD && p->ast.expressions[base].op == XDC_IR_CONSTANT) {
            xdc_ast_id swap = base;
            base = number;
            number = swap;
        }
        const xdc_ast_expression *n = p->ast.expressions + number, *b = p->ast.expressions + base;
        if (n->op != XDC_IR_CONSTANT || b->type.kind != XDC_IR_INTEGER || b->type.bits != e.type.bits) return true;
        *label = (e.op == XDC_IR_SUB ? *label + n->immediate : *label - n->immediate) & xdc_pc_width_mask(e.type.bits);
        *selector = base;
    }
    return false;
}
static bool switch_selector_valid(source_printer *p, xdc_ast_id id, size_t *work, unsigned depth)
{
    if (!*work || depth > 512 || id >= p->ast.count) return false;
    --*work;
    const xdc_ast_expression e = p->ast.expressions[id];
    /* A shared SSA load is evaluated at the first predicate, exactly once.
     * Keep the recovered shape stable if the later one-use inlining pass
     * places that same load directly in the switch selector. Distinct loads
     * cannot have the same AST identity, and intervening effects are barred. */
    if (e.op == XDC_IR_LOAD || e.op == XDC_AST_LEAF) return e.source < p->graph->node_count;
    for (unsigned i = 0; i < e.input_count; i++)
        if (!switch_selector_valid(p, e.inputs[i], work, depth + 1)) return false;
    return true;
}
static bool merges_still_held(source_printer *, xdc_ast_id, uint32_t, size_t *, unsigned);
static bool block_pure(source_printer *, uint32_t);
static bool switch_path_block(source_printer *p, uint32_t from, uint32_t to)
{
    const xdc_ir_graph *g = p->graph;
    if (to >= g->block_count || p->emitted[to]) return false;
    const xdc_ir_block *block = g->blocks + to;
    size_t incoming = 0;
    for (size_t i = 0; i < block->predecessor_count; i++)
        if (g->blocks[block->predecessors[i]].reachable) {
            if (block->predecessors[i] != from) return false;
            incoming++;
        }
    if (incoming != 1 || !edge_empty(p, from, to)) return false;
    /* The same connector can be visited from many candidate roots.
     * Its effects depend only on nodes indexed under this block. */
    for (size_t i, k = 0; next_in_block(p, to, &k, &i);)
        if (source_effect(p, i)) {
            /* The read-only table load and its address can be materialized
             * in IR but unused after dispatch recovery. A jump through
             * memory loads the table in the first dispatch test itself,
             * before the synthetic case tests. Only skip a DISPLAY block
             * if rendering it confirms no statement is lost. */
            const bool dispatch = block->terminator == XDC_IR_BRANCH && block->successor_count == 2 &&
                                  g->blocks[block->successors[1]].synthetic_parent == to &&
                                  g->nodes[i].op == XDC_IR_LOAD && !(g->nodes[i].effects & XDC_IR_EFFECT_VOLATILE);
            return display(p) && (block->terminator == XDC_IR_JUMP || dispatch) && block_pure(p, to);
        }
    return true;
}
static bool switch_shape(source_printer *p, uint32_t first, source_switch *shape)
{
    memset(shape, 0, sizeof(*shape));
    shape->wide_formal = SIZE_MAX;
    shape->selector = XDC_IR_NONE;
    const xdc_ir_graph *g = p->graph;
    uint32_t current = first;
    size_t work = 100000;
    for (;;) {
        if (current >= g->block_count || shape->count == 128) break;
        const xdc_ir_block *block = g->blocks + current;
        if (block->terminator != XDC_IR_BRANCH || block->successor_count != 2 || block->successors[0] == block->successors[1]) break;
        xdc_ast_id condition = xdc_ast_condition(&p->ast, block->condition, false);
        if (condition == XDC_IR_NONE) return false;
        xdc_ast_expression e = p->ast.expressions[condition];
        if ((e.op != XDC_IR_EQ && e.op != XDC_IR_NE) || e.input_count != 2) break;
        xdc_ast_id selector = e.inputs[0], label = e.inputs[1];
        if (p->ast.expressions[selector].op == XDC_IR_CONSTANT) {
            xdc_ast_id swap = selector;
            selector = label;
            label = swap;
        }
        if (p->ast.expressions[label].op != XDC_IR_CONSTANT || p->ast.expressions[selector].op == XDC_IR_CONSTANT ||
            p->ast.expressions[selector].type.kind != XDC_IR_INTEGER || p->ast.expressions[selector].type.bits < 2)
            break;
        uint64_t number = p->ast.expressions[label].immediate;
        if (!switch_comparison(p, &selector, &number, &work)) return false;
        if (shape->count && shape->selector != selector) break;
        if (!shape->count && !switch_selector_valid(p, selector, &work, 0)) break;
        /* In display mode only an indirect dispatch (synthetic tests)
         * forms a switch. Once another comparison matches, an ordinary
         * branch disqualifies the chain regardless of the remaining arms. */
        if (shape->count && display(p) && block->synthetic_parent == XDC_IR_NONE) return false;
        for (size_t i = 0; i < shape->count; i++)
            if (shape->labels[i] == number) return false;
        shape->selector = selector;
        size_t index = shape->count++;
        shape->labels[index] = number;
        shape->branches[index] = current;
        shape->targets[index] = block->successors[e.op == XDC_IR_EQ ? 0 : 1];
        uint32_t next = block->successors[e.op == XDC_IR_EQ ? 1 : 0];
        shape->default_from = current;
        shape->default_to = next;
        if (!switch_path_block(p, current, next)) break;
        /* Keep a rollback point: only blocks leading to another matched test
         * may disappear. A final pure default block must still be executed. */
        size_t rollback = shape->skipped_count;
        while (next < g->block_count && g->blocks[next].terminator == XDC_IR_JUMP && g->blocks[next].successor_count == 1) {
            if (shape->skipped_count == 512) return false;
            for (size_t i = 0; i < shape->skipped_count; i++)
                if (shape->skipped[i] == next) return false;
            shape->skipped[shape->skipped_count++] = next;
            uint32_t following = g->blocks[next].successors[0];
            if (!switch_path_block(p, next, following)) break;
            next = following;
        }
        if (next >= g->block_count || g->blocks[next].terminator != XDC_IR_BRANCH) {
            shape->skipped_count = rollback;
            break;
        }
        /* A candidate test is marked only after its selector has matched. */
        if (shape->skipped_count == 512) return false;
        shape->skipped[shape->skipped_count++] = next;
        current = next;
    }
    if (shape->count < 3) return false;
    /* If the last candidate did not match, it and its preceding connector
     * blocks belong to the default path, not to the recovered dispatch. */
    size_t keep = 0;
    for (size_t i = 0; i < shape->skipped_count; i++) {
        uint32_t block = shape->skipped[i];
        bool matched = false;
        for (size_t j = 1; j < shape->count; j++)
            if (shape->branches[j] == block) {
                matched = true;
                break;
            }
        if (matched) keep = i + 1;
    }
    shape->skipped_count = keep;
    for (size_t i = 0; i < shape->count; i++)
        for (size_t j = 0; j < shape->skipped_count; j++)
            if (shape->targets[i] == shape->skipped[j]) return false;
    return true;
}
static bool guarded_switch_shape(source_printer *p, uint32_t root, source_switch *shape);
/* What a switch goes by. C does the arithmetic of a value narrower than an int
 * in an int, where it does not wrap as the value does: the cast puts it back
 * in its width, which is where the labels are. */
static bool switch_selector(source_printer *p, const source_switch *shape)
{
    if (shape->wide_formal != SIZE_MAX) return source_identity(p, local_name(p, shape->wide_formal));
    const xdc_ast_id selector = shape->selector;
    const xdc_ast_expression e = p->ast.expressions[selector];
    const bool wraps = e.type.kind == XDC_IR_INTEGER && e.type.bits > 1 && e.type.bits < 32 && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL || e.op == XDC_IR_SHL || e.op == XDC_IR_XOR);
    if (!wraps) return expression(p, selector, 0, e.type, 0);
    return xdc_append(&p->text, "(") && type(p, e.type) && xdc_append(&p->text, ")(") && expression(p, selector, 0, e.type, 0) && xdc_append(&p->text, ")");
}
/* Equality in the dispatch uses bit patterns. In the C switch, however,
 * the selector and labels undergo integer promotion. In particular SEXT
 * prints a signed cast even when the comparison used an unsigned word. */
static bool switch_label(source_printer *p, const source_switch *shape, size_t index)
{
    xdc_ir_type t = p->ast.expressions[shape->selector].type;
    xdc_ir_type declared;
    if (display(p) && p->graph->address16 && t.kind == XDC_IR_INTEGER && t.bits == 16 && shape->wide_formal == SIZE_MAX &&
        declared_expression_type(p, shape->selector, &declared, 0) && declared.kind == XDC_IR_INTEGER && declared.bits == t.bits)
        t.is_signed = declared.is_signed;
    return literal(p, shape->labels[index], t);
}
static int switch_gotos(source_printer *p, uint32_t block, unsigned level)
{
    /* A dispatch whose range check this block makes is one switch: the check
     * admits exactly the labels, so the default covers what it rejects. */
    source_switch shape;
    if (!switch_shape(p, block, &shape) && !guarded_switch_shape(p, block, &shape)) return p->ast.error || p->flow.error ? -1 : 0;
    p->block = block;
    p->on_edge = false;
    if (!indent(p, level) || !xdc_append(&p->text, display(p) ? "switch(" : "switch (") ||
        !switch_selector(p, &shape) || !xdc_append(&p->text, ") {\n"))
        return -1;
    for (size_t i = 0; i < shape.count; i++) {
        /* A label whose target is the default's, with nothing of its own on
         * the edge, is that default: Ghidra lists only the labels that go
         * somewhere else. */
        if (display(p) && shape.targets[i] == shape.default_to && edge_empty(p, shape.branches[i], shape.targets[i]) &&
            edge_empty(p, shape.default_from, shape.default_to))
            continue;
        if (!indent(p, level) || !xdc_append(&p->text, "case ") || !switch_label(p, &shape, i) ||
            !xdc_append(&p->text, ":\n") || !edge(p, shape.branches[i], shape.targets[i], level + 1) || !indent(p, level + 1) ||
            !xdc_printf(&p->text, "goto block_%u;\n", shape.targets[i]))
            return -1;
    }
    if (!indent(p, level) || !xdc_append(&p->text, "default:\n") || !edge(p, shape.default_from, shape.default_to, level + 1) || !indent(p, level + 1) ||
        !xdc_printf(&p->text, "goto block_%u;\n", shape.default_to) || !indent(p, level) || !xdc_append(&p->text, "}\n"))
        return -1;
    for (size_t i = 0; i < shape.skipped_count; i++) p->emitted[shape.skipped[i]] = 1;
    return 1;
}
static bool region_empty(source_printer *p, uint32_t block, uint32_t stop, unsigned depth)
{
    if (block == stop) return true;
    if (block >= p->graph->block_count || depth > 512) return false;
    for (size_t i, at_node = 0; next_in_block(p, block, &at_node, &i);) {
        const xdc_ir_node *n = p->graph->nodes + i;
        if (private_store(p, i)) continue;
        if (p->materialized[i] || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp_operation(n->op) || (n->op == XDC_IR_LOAD && p->needed[i] && !p->inline_load[i]))
            return false;
    }
    const xdc_ir_block *b = p->graph->blocks + block;
    if (b->terminator != XDC_IR_JUMP && b->terminator != XDC_IR_BRANCH) return false;
    for (unsigned e = 0; e < b->successor_count; e++)
        if (!edge_empty(p, block, b->successors[e]) || !region_empty(p, b->successors[e], stop, depth + 1)) return false;
    return true;
}
static bool structured(source_printer *, uint32_t, uint32_t, unsigned, unsigned);
static bool structured_at(source_printer *, uint32_t, uint32_t, unsigned, unsigned);
/* switch_shape proved unique labels, so this also excludes any gaps. */
static bool switch_covers(const source_switch *shape, uint64_t count)
{
    if (count != shape->count) return false;
    for (size_t i = 0; i < shape->count; i++)
        if (shape->labels[i] >= count) return false;
    return true;
}
static bool immutable_formal(source_printer *, size_t);
static bool switch_constant(const xdc_ast *ast, xdc_ast_id id, uint64_t value)
{
    return ast->expressions[id].op == XDC_IR_CONSTANT && ast->expressions[id].immediate == value;
}
/* The high word of x-K is hi-1 + carry(lo,-K). The labels are the
 * non-wrapping interval [K,K+N), so for every matching low word that
 * carry is one. Testing the adjusted high word for zero therefore
 * selects exactly those full-width labels. Both words must read the
 * same qword formal and the low check must admit every label. */
static bool switch_word_pair(source_printer *p, source_switch *shape, xdc_ast_id high, xdc_ast_expression bound)
{
    const xdc_ast *ast = &p->ast;
    const uint64_t start = shape->labels[0], limit = shape->count - 1;
    if (!start || start > INT32_MAX - limit || high >= ast->count) return false;
    for (size_t i = 1; i < shape->count; i++)
        if (shape->labels[i] != start + i) return false;
    const xdc_ast_expression *nodes = ast->expressions, *sum = nodes + high;
    if (sum->op != XDC_IR_ADD || sum->type.bits != 32) return false;
    const xdc_ast_expression *decrement = nodes + sum->inputs[0], *ext = nodes + sum->inputs[1];
    if (decrement->op != XDC_IR_SUB || !switch_constant(ast, decrement->inputs[1], 1) || ext->op != XDC_IR_ZEXT) return false;
    const xdc_ast_expression *carry = nodes + ext->inputs[0], *hi = nodes + decrement->inputs[0], *lo = nodes + shape->selector;
    if (carry->op != XDC_IR_ADD_CARRY || carry->inputs[0] != shape->selector || !switch_constant(ast, carry->inputs[1], UINT64_C(0x100000000) - start) ||
        hi->op != XDC_IR_LOAD || lo->op != XDC_IR_LOAD || hi->type.bits != 32 || lo->type.bits != 32) return false;
    if (bound.op == XDC_IR_OR) {
        const xdc_ast_expression *last = nodes + bound.inputs[1];
        bound = nodes[bound.inputs[0]];
        if (bound.op != XDC_IR_ULT || last->op != XDC_IR_EQ || last->inputs[0] != shape->selector || !switch_constant(ast, last->inputs[1], start + limit))
            return false;
    } else if (bound.op != XDC_IR_ULE) return false;
    const xdc_ast_expression *index = nodes + bound.inputs[0];
    if (!switch_constant(ast, bound.inputs[1], limit) || index->op != XDC_IR_SUB || index->inputs[0] != shape->selector ||
        !switch_constant(ast, index->inputs[1], start)) return false;
    uint64_t low_at, high_at;
    const size_t local = local_address(p, lo->inputs[0], &low_at);
    if (local == SIZE_MAX || low_at || local_address(p, hi->inputs[0], &high_at) != local || high_at != 4) return false;
    const xdc_source_local_object *object = p->options->local_objects + local;
    const xdc_type_node *t = object->type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
    if (object->size != 8 || (t ? t->kind != XDC_TYPE_INTEGER : object->scalar.kind != XDC_IR_INTEGER)) return false;
    const uint32_t block = p->block;
    const bool immutable = immutable_formal(p, local);
    p->block = block;
    if (immutable) shape->wide_formal = local;
    return immutable;
}
/* Absorb an adjacent unsigned range guard only when its selected arm
 * reaches the equality dispatch through pure single-entry blocks, every
 * guarded value has an explicit case, and the other arm is the same default.
 * Empty edge copies make the removed control edges storage-neutral. */
static bool guarded_switch_shape(source_printer *p, uint32_t root, source_switch *shape)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_block *guard = g->blocks + root;
    if (guard->terminator != XDC_IR_BRANCH || guard->successor_count != 2) return false;
    for (unsigned arm = 0; arm < 2; arm++) {
        uint32_t path[512], from = root, to = guard->successors[arm], low_guard = XDC_IR_NONE;
        const uint32_t out = guard->successors[arm ^ 1];
        size_t count = 0;
        while (count < 512 && switch_path_block(p, from, to)) {
            path[count++] = to;
            const xdc_ir_block *b = g->blocks + to;
            if (b->terminator == XDC_IR_BRANCH) {
                if (!display(p) || low_guard != XDC_IR_NONE || b->successor_count != 2 || b->successors[0] != out || !edge_empty(p, to, out)) break;
                low_guard = from = to;
                to = b->successors[1];
                continue;
            }
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) break;
            from = to;
            to = b->successors[0];
        }
        if (!count || path[count - 1] != to || !switch_shape(p, to, shape) || shape->default_to != out ||
            !edge_empty(p, root, shape->default_to) || shape->skipped_count > 512 - count)
            continue;
        xdc_ast_id condition = xdc_ast_condition(&p->ast, guard->condition, arm != 0);
        if (condition >= p->ast.count) return false;
        const xdc_ast_expression e = p->ast.expressions[condition];
        if (display(p) && (low_guard != XDC_IR_NONE || e.op == XDC_IR_AND)) {
            xdc_ast_id high = XDC_IR_NONE;
            xdc_ast_expression low;
            if (low_guard != XDC_IR_NONE) {
                if (!((e.op == XDC_IR_EQ && switch_constant(&p->ast, e.inputs[1], 0)) ||
                      (e.op == XDC_IR_ULT && switch_constant(&p->ast, e.inputs[1], 1)))) continue;
                high = e.inputs[0];
                const xdc_ast_id test = xdc_ast_condition(&p->ast, g->blocks[low_guard].condition, true);
                if (test >= p->ast.count) return false;
                low = p->ast.expressions[test];
            } else low = xdc_jumptable_borrow_bound(&p->ast, e, &high);
            if (!switch_word_pair(p, shape, high, low)) continue;
        } else {
            if ((e.op != XDC_IR_ULT && e.op != XDC_IR_ULE) || e.inputs[0] != shape->selector || p->ast.expressions[e.inputs[1]].op != XDC_IR_CONSTANT) continue;
            uint64_t bound = p->ast.expressions[e.inputs[1]].immediate;
            if (e.op == XDC_IR_ULE) {
                if (bound == UINT64_MAX) continue;
                bound++;
            }
            if (!switch_covers(shape, bound)) continue;
        }
        for (size_t i = 0; i < count; i++) shape->skipped[shape->skipped_count++] = path[i];
        /* Inside the guard every selector value has a case. The remaining
         * default is reached from the outer guard, so PHI specialization must
         * use that real predecessor rather than the impossible final test. */
        shape->default_from = root;
        return true;
    }
    return false;
}
/* Bounded terminal regions need no common postdominator. Distinct arms must
 * own disjoint straight-line paths and terminate; duplicated destinations
 * share one region only when every incoming source-storage copy is empty. */
static bool terminal_path(source_printer *p, uint32_t root, uint32_t start, uint32_t *owners, uint32_t owner)
{
    const xdc_ir_graph *g = p->graph;
    uint32_t block = start;
    for (unsigned depth = 0; depth < 512; depth++) {
        if (block >= g->block_count || p->emitted[block] || !xdc_ir_dominates(g, root, block)) return false;
        if (owners) {
            if (owners[block] != XDC_IR_NONE) return false;
            owners[block] = owner;
        }
        const xdc_ir_block *b = g->blocks + block;
        if (b->terminator == XDC_IR_RETURN || b->terminator == XDC_IR_NORETURN) return true;
        if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) return false;
        block = b->successors[0];
    }
    return false;
}
/* The final false edge of an equality chain can stand for one remaining
 * case when a global unsigned range proves complete label coverage or
 * the display reports the compiler's missing range check explicitly. */
static bool exhaustive_switch(source_printer *p, source_switch *shape)
{
    uint64_t minimum, maximum;
    if (!shape->count || shape->count >= 128) return false;
    if (display(p) && p->graph->blocks[shape->branches[0]].assumed_cases == shape->count + 1) maximum = shape->count;
    else if (!xdc_ast_unsigned_range(&p->ast, shape->selector, &minimum, &maximum, 4096) || minimum != 0 || maximum != shape->count) return false;
    unsigned char seen[129] = {0};
    for (size_t i = 0; i < shape->count; i++) {
        if (shape->labels[i] > maximum || seen[shape->labels[i]]) return false;
        seen[shape->labels[i]] = 1;
    }
    uint64_t missing = 0;
    while (missing <= maximum && seen[missing]) missing++;
    if (missing > maximum) return false;
    size_t index = shape->count++;
    shape->labels[index] = missing;
    shape->branches[index] = shape->default_from;
    shape->targets[index] = shape->default_to;
    return true;
}
/* Shared terminal tails can be specialized once per mutually exclusive arm.
 * Only pure, closed, acyclic return regions qualify: every PHI is reconstructed
 * using the actual traversed predecessor, and no source storage/effect escapes
 * the region. The ordinary region emitter still owns all other cases. */
static int pure_terminal_switch(source_printer *p, uint32_t root, const source_switch *shape, bool exhaustive, unsigned level)
{
    const xdc_ir_graph *g = p->graph;
    if (p->options->return_type.kind != XDC_IR_INTEGER || p->options->return_type.bits < 8 || p->options->local_count || p->options->value_binding_count ||
        p->aggregate_result_name)
        return 0;
    size_t count = shape->count + !exhaustive;
    uint32_t *paths = malloc(count * 513 * sizeof(*paths));
    unsigned char *members = calloc(g->block_count, 1), *dispatch = calloc(g->block_count, 1);
    size_t lengths[129] = {0};
    xdc_ast_id values[129];
    int result = 0;
    if (!paths || !members || !dispatch) goto done;
    dispatch[root] = 1;
    for (size_t i = 0; i < shape->skipped_count; i++) dispatch[shape->skipped[i]] = 1;
    for (size_t i = 0; i < count; i++) {
        uint32_t *path = paths + 513 * i;
        path[0] = i < shape->count ? shape->branches[i] : shape->default_from;
        uint32_t block = i < shape->count ? shape->targets[i] : shape->default_to;
        bool terminal = false;
        for (size_t n = 1; n < 513; n++) {
            if (block >= g->block_count || p->emitted[block] || dispatch[block] || !xdc_ir_dominates(g, root, block)) goto done;
            for (size_t j = 0; j < n; j++)
                if (path[j] == block) goto done;
            path[n] = block;
            lengths[i] = n + 1;
            members[block] = 1;
            const xdc_ir_block *b = g->blocks + block;
            if (b->terminator == XDC_IR_RETURN && b->result != XDC_IR_NONE) {
                terminal = true;
                break;
            }
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) goto done;
            block = b->successors[0];
        }
        if (!terminal) goto done;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (members[b]) {
            const xdc_ir_block *block = g->blocks + b;
            for (size_t j = 0; j < block->predecessor_count; j++) {
                uint32_t from = block->predecessors[j];
                if (g->blocks[from].reachable && !members[from] && !dispatch[from]) goto done;
            }
        }
    for (size_t n = 0; n < g->node_count; n++) {
        const xdc_ir_node *node = g->nodes + n;
        if (node->block < g->block_count && members[node->block] &&
            (p->materialized[n] || node->op == XDC_IR_LOAD || node->op == XDC_IR_STORE || node->op == XDC_IR_CALL || fp_operation(node->op)))
            goto done;
    }
    for (size_t i = 0; i < count; i++) {
        uint32_t *path = paths + 513 * i, terminal = path[lengths[i] - 1];
        values[i] = xdc_ast_value_on_linear_path(&p->ast, &p->flow, root, path, lengths[i], g->blocks[terminal].result, 100000);
        size_t left = 4096;
        if (values[i] == XDC_IR_NONE || !merges_still_held(p, values[i], root, &left, 0)) goto done;
        if (p->ast.expressions[values[i]].type.kind != XDC_IR_INTEGER) goto done;
        if (p->ast.expressions[values[i]].type.bits > p->options->return_type.bits) values[i] = xdc_ast_narrow(&p->ast, values[i], p->options->return_type.bits);
        if (values[i] == XDC_IR_NONE) goto done;
        p->block = terminal;
        p->on_edge = false;
        if (!mark_expression(p, values[i], p->options->return_type, 0)) {
            result = -1;
            goto done;
        }
    }
    /* Commit only after every path and reconstructed expression succeeded. */
    for (size_t b = 0; b < g->block_count; b++)
        if (members[b] || dispatch[b]) p->emitted[b] = 1;
    for (size_t n = 0; n < g->node_count; n++)
        if (g->nodes[n].op == XDC_IR_PHI && g->nodes[n].block < g->block_count && members[g->nodes[n].block]) p->cloned_phi[n] = 1;
    p->block = root;
    p->on_edge = false;
    result = -1;
    if (!indent(p, level) || !xdc_append(&p->text, display(p) ? "switch(" : "switch (") ||
        !switch_selector(p, shape) || !xdc_append(&p->text, ") {\n"))
        goto done;
    for (size_t i = 0; i < count; i++) {
        /* A shared destination retains grouped case labels only when its
         * path-specific return expressions also agree. Different incoming
         * PHI values must remain separate even at the same destination. */
        bool shared = false;
        for (size_t j = 0; j < i; j++)
            if (paths[513 * i + 1] == paths[513 * j + 1] && values[i] == values[j]) shared = true;
        if (shared) continue;
        for (size_t j = i; j < count; j++)
            if (paths[513 * i + 1] == paths[513 * j + 1] && values[i] == values[j]) {
                if (!indent(p, level)) goto done;
                if (j < shape->count) {
                    if (!xdc_append(&p->text, "case ") || !switch_label(p, shape, j) || !xdc_append(&p->text, ":\n"))
                        goto done;
                } else if (!xdc_append(&p->text, "default:\n")) goto done;
            }
        p->block = paths[513 * i + lengths[i] - 1];
        p->current_statement = XDC_IR_NONE;
        if (!indent(p, level + 1) || !xdc_append(&p->text, "return ") || !expression(p, values[i], 0, p->options->return_type, 0) || !xdc_append(&p->text, ";\n"))
            goto done;
    }
    if (!indent(p, level) || !xdc_append(&p->text, "}\n")) goto done;
    /* A complete intrinsic range proves this continuation unreachable even
     * when the C compiler does not propagate that range through the switch. */
    if (exhaustive && (!indent(p, level) || !xdc_append(&p->text, g->blocks[shape->branches[0]].assumed_cases ? noreturn_text(p, false) : unreachable_text(p)))) goto done;
    result = 1;
done:
    free(paths);
    free(members);
    free(dispatch);
    return result;
}
static int terminal_switch(source_printer *p, uint32_t block, unsigned level, unsigned depth)
{
    if (!p->acyclic) return 0;
    source_switch shape;
    if (!switch_shape(p, block, &shape) && !guarded_switch_shape(p, block, &shape)) return p->ast.error || p->flow.error ? -1 : 0;
    bool exhaustive = exhaustive_switch(p, &shape);
    int specialized = pure_terminal_switch(p, block, &shape, exhaustive, level);
    if (specialized) return specialized;
    for (size_t i = 0; i < shape.count; i++)
        if (!edge_empty(p, shape.branches[i], shape.targets[i])) return 0;
    if (!edge_empty(p, shape.default_from, shape.default_to)) return 0;
    const xdc_ir_graph *g = p->graph;
    uint32_t *owners = malloc(g->block_count * sizeof(*owners));
    if (!owners) return 0;
    for (size_t b = 0; b < g->block_count; b++) owners[b] = XDC_IR_NONE;
    bool valid = terminal_path(p, block, shape.default_to, owners, shape.default_to);
    for (size_t i = 0; valid && i < shape.count; i++) {
        bool shared = shape.targets[i] == shape.default_to;
        for (size_t j = 0; j < i; j++) shared |= shape.targets[i] == shape.targets[j];
        if (!shared) valid = terminal_path(p, block, shape.targets[i], owners, shape.targets[i]);
    }
    free(owners);
    if (!valid) return 0;
    for (size_t i = 0; i < shape.skipped_count; i++) p->emitted[shape.skipped[i]] = 1;
    p->block = block;
    p->on_edge = false;
    if (!indent(p, level) || !xdc_append(&p->text, display(p) ? "switch(" : "switch (") ||
        !switch_selector(p, &shape) || !xdc_append(&p->text, ") {\n"))
        return -1;
    for (size_t i = 0; i < shape.count; i++) {
        if (!exhaustive && shape.targets[i] == shape.default_to) continue;
        bool shared = false;
        for (size_t j = 0; j < i; j++) shared |= shape.targets[i] == shape.targets[j];
        if (shared) continue;
        for (size_t j = i; j < shape.count; j++)
            if (shape.targets[j] == shape.targets[i]) {
                if (!indent(p, level) || !xdc_append(&p->text, "case ") || !switch_label(p, &shape, j) ||
                    !xdc_append(&p->text, ":\n"))
                    return -1;
            }
        if (!edge(p, shape.branches[i], shape.targets[i], level + 1) || !structured(p, shape.targets[i], XDC_IR_NONE, level + 1, depth + 1)) return -1;
    }
    if (!exhaustive && (!indent(p, level) || !xdc_append(&p->text, "default:\n") || !edge(p, shape.default_from, shape.default_to, level + 1) ||
                        !structured(p, shape.default_to, XDC_IR_NONE, level + 1, depth + 1)))
        return -1;
    if (!indent(p, level) || !xdc_append(&p->text, "}\n")) return -1;
    if (exhaustive && (!indent(p, level) || !xdc_append(&p->text, g->blocks[shape.branches[0]].assumed_cases ? noreturn_text(p, false) : unreachable_text(p)))) return -1;
    return 1;
}
static bool switch_arm_region(source_printer *p, uint32_t head, uint32_t join, unsigned char *seen)
{
    const xdc_ir_graph *g = p->graph;
    uint32_t *stack = malloc(g->block_count * sizeof(*stack));
    size_t top = 0;
    bool ok = stack != NULL;
    if (ok && head != join) {
        stack[top++] = head;
        seen[head] = 1;
    }
    while (ok && top) {
        uint32_t b = stack[--top];
        if (p->emitted[b] || !xdc_ir_dominates(g, head, b)) {
            ok = false;
            break;
        }
        for (unsigned k = 0; k < g->blocks[b].successor_count; k++) {
            uint32_t next = g->blocks[b].successors[k];
            if (next != join && !seen[next]) {
                seen[next] = 1;
                stack[top++] = next;
            }
        }
    }
    free(stack);
    return ok;
}
static bool switch_arms_disjoint(source_printer *p, const source_switch *shape, uint32_t join, bool exhaustive)
{
    unsigned char *seen = calloc(p->graph->block_count, 1);
    bool ok = seen != NULL;
    for (size_t i = 0; ok && i < shape->count; i++) {
        memset(seen, 0, p->graph->block_count);
        ok = switch_arm_region(p, shape->targets[i], join, seen);
    }
    if (ok && !exhaustive) {
        memset(seen, 0, p->graph->block_count);
        ok = switch_arm_region(p, shape->default_to, join, seen);
    }
    free(seen);
    return ok;
}
static uint32_t effective_target(source_printer *, uint32_t, uint32_t, uint32_t *, size_t *);
static bool pure_return_arm(source_printer *, uint32_t, uint32_t, xdc_ast_id *, bool);
static bool print_return_value(source_printer *, xdc_ast_id, uint32_t, unsigned);
/* DISPLAY: a range guard whose out-of-range arm is the switch default
 * (Ghidra folds the jump table bound check into default). The guard's arm
 * must exclude every case label: K < selector (unsigned) with labels <= K. */
static bool guarded_switch(source_printer *p, uint32_t block, source_switch *shape, uint32_t *head, uint32_t *connectors, size_t *connector_count)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_block *b = g->blocks + block;
    if (!display(p) || b->terminator != XDC_IR_BRANCH || b->successor_count != 2) return false;
    for (unsigned k = 0; k < 2; k++) {
        *connector_count = 0;
        uint32_t target = effective_target(p, block, b->successors[k], connectors, connector_count);
        if (target == XDC_IR_NONE || target == block || !switch_shape(p, target, shape)) continue;
        uint32_t out = b->successors[k ^ 1];
        if (out != shape->default_to || !edge_empty(p, block, out)) continue;
        xdc_ast_id taken = xdc_ast_condition(&p->ast, b->condition, k == 0);
        if (taken == XDC_IR_NONE) return false;
        const xdc_ast_expression *e = p->ast.expressions + taken;
        if (e->op != XDC_IR_ULT || e->input_count != 2 || e->inputs[1] != shape->selector || p->ast.expressions[e->inputs[0]].op != XDC_IR_CONSTANT) continue;
        uint64_t bound = p->ast.expressions[e->inputs[0]].immediate;
        /* A complete set of distinct in-range labels leaves only the
         * outer guard as the default predecessor. The synthetic final
         * comparison carries the state after the table address was
         * computed, which the out-of-range path never executes. */
        if (bound == UINT64_MAX || !switch_covers(shape, bound + 1)) continue;
        shape->default_from = block;
        *head = target;
        return true;
    }
    return false;
}
/* Nearest block every path from each case target reaches first (no return
 * or cycle through the dispatch on the way): the join of the case arms. */
static int case_reaches(const source_printer *p, uint32_t block, uint32_t join, uint32_t head, unsigned char *state, unsigned depth)
{
    if (block == join) return 1;
    if (block >= p->graph->block_count || block == head || depth > 4096) return 0;
    if (state[block] == 2) return 1;
    if (state[block] == 1) return 0;
    const xdc_ir_block *b = p->graph->blocks + block;
    if (!b->successor_count) return 0;
    state[block] = 1;
    for (unsigned k = 0; k < b->successor_count; k++)
        if (!case_reaches(p, b->successors[k], join, head, state, depth + 1)) return 0;
    state[block] = 2;
    return 1;
}
static uint32_t case_join(source_printer *p, const source_switch *shape, uint32_t head)
{
    const xdc_ir_graph *g = p->graph;
    size_t n = g->block_count;
    uint32_t *queue = malloc(n * sizeof(*queue));
    unsigned char *seen = calloc(n, 1), *state = malloc(n);
    uint32_t answer = XDC_IR_NONE;
    if (!queue || !seen || !state || !shape->count) goto done;
    size_t front = 0, back = 0;
    queue[back++] = shape->targets[0];
    seen[shape->targets[0]] = 1;
    while (front < back && answer == XDC_IR_NONE) {
        uint32_t candidate = queue[front++];
        bool all = true;
        for (size_t i = 0; all && i < shape->count; i++) {
            memset(state, 0, n);
            all = case_reaches(p, shape->targets[i], candidate, head, state, 0) == 1;
        }
        if (all) {
            answer = candidate;
            break;
        }
        const xdc_ir_block *b = g->blocks + candidate;
        for (unsigned k = 0; k < b->successor_count; k++)
            if (b->successors[k] < n && !seen[b->successors[k]] && b->successors[k] != head) {
                seen[b->successors[k]] = 1;
                queue[back++] = b->successors[k];
            }
    }
done:
    free(queue);
    free(seen);
    free(state);
    return answer;
}
static uint32_t soft_join(source_printer *, uint32_t, bool);
static int structured_switch(source_printer *p, uint32_t block, uint32_t stop, unsigned level, unsigned depth)
{
    source_switch shape;
    uint32_t head = block, guard_connectors[64];
    size_t guard_connector_count = 0;
    bool guarded = false;
    if (!switch_shape(p, block, &shape)) {
        if (p->ast.error || p->flow.error) return -1;
        if (guarded_switch(p, block, &shape, &head, guard_connectors, &guard_connector_count)) guarded = true;
        else if (!display(p) || !guarded_switch_shape(p, block, &shape) || shape.wide_formal == SIZE_MAX) return p->ast.error || p->flow.error ? -1 : 0;
    }
    uint32_t join = xdc_flow_join(p->shadowed ? &p->join_flow : &p->flow, block);
    /* A protected call also has a path where the exception leaves the
     * function. It cannot reach the continuation shared by the cases. */
    if (join == XDC_IR_NONE && guarded) join = soft_join(p, block, true);
    /* A complete global selector range turns the final false edge into its
     * missing label; no default arm is then reachable. */
    bool exhaustive = exhaustive_switch(p, &shape);
    /* DISPLAY: a default that splits off a shared return is rendered in place. */
    xdc_ast_id default_value = XDC_IR_NONE;
    bool returning_default = false;
    if (join == XDC_IR_NONE && display(p) && !exhaustive && pure_return_arm(p, shape.default_from, shape.default_to, &default_value, false)) {
        returning_default = true;
        join = case_join(p, &shape, head);
    }
    if (p->error || p->ast.error) return -1;
    if (join == XDC_IR_NONE) return 0;
    /* Shared destinations can have different edge copies. Preserve those
     * through the switch/goto form until a grouped-label proof is available. */
    for (size_t i = 0; i < shape.count; i++) {
        /* A label whose target is the default's, with nothing of its own on
         * either edge, is that default and goes unlisted; one that carries an
         * edge copy of its own is kept for the goto form. */
        if (!exhaustive && shape.targets[i] == shape.default_to) {
            if (!display(p) || !edge_empty(p, shape.branches[i], shape.targets[i]) || !edge_empty(p, shape.default_from, shape.default_to)) return 0;
            continue;
        }
        for (size_t j = 0; j < i; j++)
            if (shape.targets[i] == shape.targets[j]) return 0;
    }
    /* Each arm must own its whole region up to the join: a block reached from
     * two arms (a shared inner tail) is left to the terminal/goto forms. */
    if (!switch_arms_disjoint(p, &shape, join, exhaustive || returning_default)) return 0;
    if (guarded) {
        for (size_t c = 0; c < guard_connector_count; c++) {
            p->emitted[guard_connectors[c]] = 1;
            if (!statements(p, guard_connectors[c], level)) return -1;
        }
        if (!statements(p, head, level)) return -1;
        p->emitted[head] = 1;
    }
    for (size_t i = 0; i < shape.skipped_count; i++) p->emitted[shape.skipped[i]] = 1;
    p->block = head;
    p->on_edge = false;
    if (!indent(p, level) || !xdc_append(&p->text, display(p) ? "switch(" : "switch (") ||
        !switch_selector(p, &shape) || !xdc_append(&p->text, ") {\n"))
        return -1;
    for (size_t i = 0; i < shape.count; i++) {
        if (!exhaustive && shape.targets[i] == shape.default_to) continue;
        if (!indent(p, level) || !xdc_append(&p->text, "case ") || !switch_label(p, &shape, i) ||
            !xdc_append(&p->text, ":\n") || !edge(p, shape.branches[i], shape.targets[i], level + 1) || !structured(p, shape.targets[i], join, level + 1, depth + 1) ||
            !indent(p, level + 1) || !xdc_append(&p->text, "break;\n"))
            return -1;
    }
    if (returning_default) {
        if (!indent(p, level) || !xdc_append(&p->text, "default:\n") || !print_return_value(p, default_value, shape.default_from, level + 1)) return -1;
    } else if (!exhaustive && (!indent(p, level) || !xdc_append(&p->text, "default:\n") || !edge(p, shape.default_from, shape.default_to, level + 1) ||
                               !structured(p, shape.default_to, join, level + 1, depth + 1) || !indent(p, level + 1) || !xdc_append(&p->text, "break;\n")))
        return -1;
    if (!indent(p, level) || !xdc_append(&p->text, "}\n")) return -1;
    return structured(p, join, stop, level, depth + 1) ? 1 : -1;
}
typedef struct source_loop_shape {
    uint32_t test, body, exit;
    bool invert, pure;
} source_loop_shape;
static bool loop_shape(source_printer *p, uint32_t index, source_loop_shape *shape)
{
    const xdc_loop *loop = p->loops.loops + index;
    const xdc_ir_graph *g = p->graph;
    if (loop->exit_count != 1 || loop->backedge_count != 1) return false;
    uint32_t block = loop->header;
    shape->pure = true;
    for (size_t steps = 0; steps < loop->member_count; steps++) {
        const xdc_ir_block *b = g->blocks + block;
        for (size_t i, at_node = 0; next_in_block(p, block, &at_node, &i);) {
            const xdc_ir_node *n = g->nodes + i;
            if (private_store(p, i)) continue;
            if (p->materialized[i] || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp_operation(n->op) ||
                (n->op == XDC_IR_LOAD && p->needed[i] && !p->inline_load[i]))
                shape->pure = false;
        }
        if (b->terminator == XDC_IR_BRANCH && b->successor_count == 2 && loop->exits[0].from == block) {
            shape->test = block;
            shape->exit = loop->exits[0].to;
            shape->invert = loop->exits[0].successor_index == 0;
            shape->body = b->successors[shape->invert ? 1 : 0];
            return xdc_loops_contains(&p->loops, index, shape->body);
        }
        if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) return false;
        uint32_t next = b->successors[0];
        if (next == loop->header || !xdc_loops_contains(&p->loops, index, next) || g->blocks[next].predecessor_count != 1 || !edge_empty(p, block, next)) return false;
        block = next;
    }
    return false;
}
static xdc_ir_id single_phi(source_printer *p, uint32_t block)
{
    xdc_ir_id result = XDC_IR_NONE;
    for (size_t v = p->phi_begin[block]; v < p->phi_begin[block + 1]; v++) {
        xdc_ir_id id = p->phis[v];
        if (!p->needed[id]) continue;
        if (result != XDC_IR_NONE) return XDC_IR_NONE;
        result = id;
    }
    return result;
}
static xdc_ast_id phi_on_edge(source_printer *p, xdc_ir_id phi, uint32_t from)
{
    const xdc_ir_node *n = p->graph->nodes + phi;
    const xdc_ir_block *block = p->graph->blocks + n->block;
    size_t incoming = 0;
    while (incoming < block->predecessor_count && block->predecessors[incoming] != from) incoming++;
    if (incoming == block->predecessor_count) return XDC_IR_NONE;
    incoming += n->block == 0;
    p->on_edge = true;
    p->edge_from = from;
    p->edge_to = n->block;
    xdc_ast_id ast = phi_value_ast(p, n->inputs[incoming], phi);
    p->on_edge = false;
    return ast;
}
/* Whether an AST reads any value of a phi storage group (as a leaf). */
static bool ast_uses_group(const source_printer *p, xdc_ast_id id, xdc_ir_id group, unsigned depth)
{
    if (id >= p->ast.count || depth > 512) return true;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_AST_LEAF || (e->op == XDC_IR_LOAD && e->source < p->graph->node_count && p->inline_load[e->source] == 0 && e->input_count == 0))
        return e->source < p->graph->node_count && p->graph->nodes[e->source].op == XDC_IR_PHI && p->phi_group[e->source] == group;
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_uses_group(p, e->inputs[i], group, depth + 1)) return true;
    return false;
}
/* Recover a top-tested natural loop without moving any effect across an edge.
 * The for form additionally moves one exact preheader copy and one latch copy
 * into the corresponding clauses. The body may update that same variable. */
/* The latch update moves into a for clause only when the loop phi is its
 * sole consumer; any other use observes the updated value in the body. */
static bool observed_value(const source_printer *, xdc_ir_id, xdc_ir_id, unsigned);
static bool latch_value_reused(source_printer *p, xdc_ir_id phi, uint32_t latch)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + phi;
    const xdc_ir_block *block = g->blocks + n->block;
    size_t incoming = 0;
    while (incoming < block->predecessor_count && block->predecessors[incoming] != latch) incoming++;
    if (incoming == block->predecessor_count) return true;
    incoming += n->block == 0;
    xdc_ir_id update = xdc_ir_resolve(g, n->inputs[incoming]);
    for (size_t i, r = 0; next_reader(p, update, &r, &i);) {
        const xdc_ir_node *m = g->nodes + i;
        if (i == phi || m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || (m->op == XDC_IR_PHI && p->phi_group[i] == p->phi_group[phi])) continue;
        /* Unrendered joins and condition codes nobody consumes are not uses. */
        if (m->op == XDC_IR_PHI && (!p->needed[i] || xdc_ir_resolve(g, (xdc_ir_id)i) != i)) continue;
        if (m->op != XDC_IR_PHI && !source_effect(p, i) && !observed_value(p, (xdc_ir_id)i, XDC_IR_NONE, 0)) continue;
        return true;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && ((g->blocks[b].condition != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].condition) == update) ||
                                       (g->blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].result) == update)))
            return true;
    return false;
}
static int structured_loop_general(source_printer *, uint32_t, uint32_t, unsigned, unsigned, uint32_t);
static int structured_chain(source_printer *, uint32_t, uint32_t, unsigned, unsigned);
static bool pure_return_arm(source_printer *, uint32_t, uint32_t, xdc_ast_id *, bool);
static bool print_return_value(source_printer *, xdc_ast_id, uint32_t, unsigned);
/* The value a for clause stores in an object of type t: integer-carried bits
 * put in an IEEE object keep their pattern, as in a store statement. */
static bool print_stored(source_printer *p, xdc_ir_id value, xdc_ir_type t)
{
    if (t.kind != XDC_IR_FLOAT || p->graph->nodes[value].type.kind == XDC_IR_FLOAT) return print_value(p, value, t);
    const xdc_ast_id stored = value_ast(p, value);
    if (stored >= p->ast.count) return false;
    const xdc_ast_expression e = p->ast.expressions[stored];
    if (e.op == XDC_IR_BITCAST && equal_source_type(p->ast.expressions[e.inputs[0]].type, t)) return expression(p, e.inputs[0], 0, t, 0);
    if (e.op == XDC_IR_CONSTANT) return float_bits_literal(p, e.immediate, t.bits);
    return xdc_printf(&p->text, "FLOAT%u_BITS(", t.bits / 8) && print_value(p, value, p->graph->nodes[value].type) && xdc_append(&p->text, ")");
}
static int structured_loop(source_printer *p, uint32_t index, uint32_t stop, unsigned level, unsigned depth, uint32_t from)
{
    const xdc_loop *loop = p->loops.loops + index;
    source_loop_shape shape;
    if (!loop_shape(p, index, &shape)) return 0;
    const xdc_ir_graph *g = p->graph;
    uint32_t latch = loop->backedges[0].from;
    /* A test at the latch with effects before it is Ghidra's do-while. */
    if (display(p) && !shape.pure && shape.test == latch && shape.body == loop->header) return 0;
    xdc_ir_id induction = single_phi(p, loop->header);
    xdc_ast_id initial = XDC_IR_NONE, update = XDC_IR_NONE;
    bool for_form = false;
    if (shape.pure && from != XDC_IR_NONE && from == loop->preheader && induction != XDC_IR_NONE) {
        initial = phi_on_edge(p, induction, from);
        update = phi_on_edge(p, induction, latch);
        if (initial != XDC_IR_NONE && update != XDC_IR_NONE && p->ast.expressions[initial].op == XDC_IR_CONSTANT) {
            xdc_ast_expression e = p->ast.expressions[update];
            xdc_ir_id left = e.input_count == 2 ? expression_phi(p, e.inputs[0]) : XDC_IR_NONE;
            for_form = (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB) && left != XDC_IR_NONE && p->phi_group[left] == p->phi_group[induction] &&
                       p->ast.expressions[e.inputs[1]].op == XDC_IR_CONSTANT && !latch_value_reused(p, induction, latch);
        }
    }
    /* Ghidra's general for form: the variable the condition tests, its
     * preheader assignment, and a latch update reading only that variable;
     * other loop-carried copies stay at the end of the body. */
    bool general_for = false;
    if (!for_form && display(p) && shape.pure && from != XDC_IR_NONE && from == loop->preheader) {
        p->block = shape.test;
        p->on_edge = false;
        xdc_ast_id test = xdc_ast_condition_at(&p->ast, &p->flow, shape.test, g->blocks[shape.test].condition, shape.invert);
        xdc_ir_id candidate = XDC_IR_NONE;
        bool unique = true;
        for (size_t v = p->phi_begin[loop->header]; v < p->phi_begin[loop->header + 1]; v++) {
            xdc_ir_id id = p->phis[v];
            if (!p->needed[id]) continue;
            if (ast_uses_group(p, test, p->phi_group[id], 0)) {
                if (candidate != XDC_IR_NONE && p->phi_group[candidate] != p->phi_group[id]) unique = false;
                candidate = id;
            }
        }
        if (candidate != XDC_IR_NONE && unique && !latch_value_reused(p, candidate, latch)) {
            xdc_ast_id first = phi_on_edge(p, candidate, from), next = phi_on_edge(p, candidate, latch);
            bool ok = first != XDC_IR_NONE && next != XDC_IR_NONE && ast_uses_group(p, next, p->phi_group[candidate], 0);
            for (size_t v = p->phi_begin[loop->header]; ok && v < p->phi_begin[loop->header + 1]; v++) {
                xdc_ir_id id = p->phis[v];
                if (!p->needed[id] || p->phi_group[id] == p->phi_group[candidate]) continue;
                if (ast_uses_group(p, next, p->phi_group[id], 0)) ok = false;
                /* The clause runs after the body's copies: it must not read
                 * what one of them wrote, however the old value is held. */
                size_t work = 100000;
                xdc_ir_id storage[2] = {source_storage(p, id), id};
                if (ok && p->options->exact_negation && copies_read_storage(p, next, storage, 2, &work, 0)) ok = false;
                /* Nor may the initializer, printed after the preheader's
                 * other copies, read a variable one of them has written. */
                if (ok && p->options->exact_negation && copies_read_storage(p, first, storage, 2, &work, 0)) ok = false;
            }
            if (ok) {
                induction = candidate;
                initial = first;
                update = next;
                general_for = true;
            }
        }
    }
    if (from != XDC_IR_NONE && general_for) {
        /* Preheader copies except the induction variable's initializer. */
        uint32_t outer_from = p->omitted_edge_from, outer_to = p->omitted_edge_to;
        xdc_ir_id outer_phi = p->omitted_phi;
        p->omitted_edge_from = from;
        p->omitted_edge_to = loop->header;
        p->omitted_phi = induction;
        bool ok = edge(p, from, loop->header, level);
        p->omitted_edge_from = outer_from;
        p->omitted_edge_to = outer_to;
        p->omitted_phi = outer_phi;
        if (!ok) return -1;
    }
    if (from != XDC_IR_NONE && !for_form && !general_for && !edge(p, from, loop->header, level)) return -1;
    if (general_for) for_form = true;
    p->block = shape.test;
    p->on_edge = false;
    xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, shape.test, g->blocks[shape.test].condition, shape.invert);
    if (!indent(p, level)) return -1;
    if (for_form) {
        /* An initializer naming the variable's own storage is omitted. A step
         * that does the same is not: on a loop whose variable is advanced
         * inside the body rather than at the head, this prints `i = i`, which
         * says nothing. The test that omits the initializer does not match
         * there -- the update is not a bare reference to the variable's own
         * storage -- so it is left as it is rather than suppressed by a
         * guess. One fixture shows it (`switchloop`). */
        const xdc_ast_expression *first = p->ast.expressions + initial;
        bool self = first->op == XDC_AST_LEAF && first->source < g->node_count &&
                    ((p->coalesced[induction] != XDC_IR_NONE && first->source == p->coalesced[induction]) ||
                     (g->nodes[first->source].op == XDC_IR_PHI && p->phi_group[first->source] == p->phi_group[induction]));
        if (self && !xdc_append(&p->text, "for (; ")) return -1;
        if (!self && (!xdc_printf(&p->text, "for (%s = ", p->names[induction]) || !expression(p, initial, 0, p->locals[induction], 0) || !xdc_append(&p->text, "; ")))
            return -1;
        if (!expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, "; ")) return -1;
        size_t step_at = p->text.size;
        if (!xdc_printf(&p->text, "%s = ", p->names[induction]) || !expression(p, update, 0, p->locals[induction], 0)) return -1;
        /* A step that assigns the variable to itself says nothing -- the loop
         * advances it inside the body -- and a compiler rejects it outright
         * (-Wself-assign), so the clause is left empty. The rendered text is
         * what is compared, because the update is not always a bare reference
         * to the variable's own storage even when it prints as one. */
        {
            char expected[96];
            int written = snprintf(expected, sizeof(expected), "%s = %s", p->names[induction], p->names[induction]);
            size_t length = p->text.size - step_at;
            if (written > 0 && (size_t)written < sizeof(expected) && (size_t)written == length && !memcmp(p->text.data + step_at, expected, length)) {
                p->text.size = step_at;
                p->text.data[step_at] = '\0';
            }
        }
        if (!xdc_append(&p->text, ") {\n")) return -1;
    } else if (shape.pure && p->memory_for_step && p->memory_for_step[index] != XDC_IR_NONE) {
        /* for (i = 0; i < count; i = i + 1) over a memory variable, or
         * for (; i != 0; i = i + -1) when the loop has no initializer the
         * clause can name. */
        xdc_ir_id stores[2] = {p->memory_for_init[index], p->memory_for_step[index]};
        p->memory_for_used[index] = 1;
        if (!xdc_append(&p->text, "for (")) return -1;
        for (unsigned k = 0; k < 2; k++) {
            if (!k && stores[0] == XDC_IR_NONE) continue;
            const xdc_ir_node *st = g->nodes + stores[k];
            p->block = st->block;
            p->on_edge = false;
            xdc_ir_type t = memory_type(p, value_ast(p, st->inputs[1]), g->nodes[st->inputs[2]].type);
            if (k && (!xdc_append(&p->text, "; ") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, "; "))) return -1;
            if (!lvalue(p, value_ast(p, st->inputs[1]), t, 0) || !xdc_append(&p->text, " = ")) return -1;
            p->pointer_destination = pointer_slot_type(p, value_ast(p, st->inputs[1]), t);
            bool stored = print_stored(p, st->inputs[2], t);
            p->pointer_destination = XDC_TYPE_NONE;
            if (!stored) return -1;
        }
        if (!xdc_append(&p->text, ") {\n")) return -1;
    } else if (shape.pure) {
        if (!xdc_append(&p->text, "while (") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n")) return -1;
    } else if (!xdc_append(&p->text, "while( true ) {\n")) return -1;
    uint32_t block = loop->header;
    for (;;) {
        if (p->emitted[block]) return -1;
        p->emitted[block] = 1;
        if (!statements(p, block, level + 1)) return -1;
        if (block == shape.test) break;
        uint32_t next = g->blocks[block].successors[0];
        if (!edge(p, block, next, level + 1)) return -1;
        block = next;
    }
    if (!shape.pure) {
        p->block = shape.test;
        xdc_ast_id leave = xdc_ast_condition_at(&p->ast, &p->flow, shape.test, g->blocks[shape.test].condition, !shape.invert);
        if (!indent(p, level + 1) || !xdc_append(&p->text, "if (") || !expression(p, leave, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n") ||
            !edge(p, shape.test, shape.exit, level + 2) || !indent(p, level + 2) || !xdc_append(&p->text, "break;\n") || !indent(p, level + 1) ||
            !xdc_append(&p->text, "}\n"))
            return -1;
    }
    uint32_t saved_from = p->omitted_edge_from, saved_to = p->omitted_edge_to;
    xdc_ir_id saved_phi = p->omitted_phi;
    if (for_form) {
        p->omitted_edge_from = latch;
        p->omitted_edge_to = loop->header;
        p->omitted_phi = general_for ? induction : XDC_IR_NONE;
    }
    bool ok = edge(p, shape.test, shape.body, level + 1) && structured(p, shape.body, loop->header, level + 1, depth + 1);
    p->omitted_edge_from = saved_from;
    p->omitted_edge_to = saved_to;
    p->omitted_phi = saved_phi;
    if (!ok || !indent(p, level) || !xdc_append(&p->text, "}\n")) return -1;
    if (shape.pure && !edge(p, shape.test, shape.exit, level)) return -1;
    return structured(p, shape.exit, stop, level, depth + 1) ? 1 : -1;
}
/* No statement of this block is rendered: a trial rendering is empty. */
static bool block_pure(source_printer *p, uint32_t block)
{
    const xdc_ir_graph *g = p->graph;
    bool trial = false;
    for (size_t i, at_node = 0; next_in_block(p, block, &at_node, &i);) {
        const xdc_ir_node *n = g->nodes + i;
        if (private_store(p, i)) {
            trial = true; /* statements also checks for split arrays. */
            continue;
        }
        if (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp_operation(n->op)) return false;
        /* Arithmetic and comparisons without an assignment cannot emit
         * a statement. Avoid copying the whole graph for each such test. */
        if ((p->merged && p->merged[i] != XDC_IR_NONE) ||
            (p->needed[i] && (n->op == XDC_IR_LOAD || p->materialized[i] ||
                              (p->explicit_value && p->explicit_value[i]) ||
                              (n->op != XDC_IR_PHI && named_value(p, (xdc_ir_id)i, NULL))))) trial = true;
    }
    if (!trial) return true;
    /* The trial must leave no trace: snapshot every per-node render state. */
    size_t n = g->node_count;
    unsigned char *bytes = malloc(n * 7 + 1);
    size_t *uses = malloc((n + 1) * sizeof(*uses));
    uint32_t *use_blocks = malloc((n + 1) * sizeof(*use_blocks));
    xdc_ir_id *use_nodes = malloc((n + 1) * sizeof(*use_nodes));
    xdc_ir_type *locals = malloc((n + 1) * sizeof(*locals));
    uint32_t *hoisted = p->hoisted_phi ? malloc((n + 1) * sizeof(*hoisted)) : NULL;
    if (!bytes || !uses || !use_blocks || !use_nodes || !locals || (p->hoisted_phi && !hoisted)) {
        free(bytes);
        free(uses);
        free(use_blocks);
        free(use_nodes);
        free(locals);
        free(hoisted);
        return false;
    }
    unsigned char *arrays[] = {p->inline_load, p->inline_fp, p->edge_temp_used, p->cloned_phi, p->load_conditional, p->needed, p->marking};
    for (unsigned k = 0; k < 7; k++)
        if (arrays[k]) memcpy(bytes + k * n, arrays[k], n);
    memcpy(uses, p->load_uses, n * sizeof(*uses));
    memcpy(use_blocks, p->load_use_block, n * sizeof(*use_blocks));
    memcpy(use_nodes, p->load_use_node, n * sizeof(*use_nodes));
    memcpy(locals, p->locals, n * sizeof(*locals));
    if (hoisted) memcpy(hoisted, p->hoisted_phi, n * sizeof(*hoisted));
    uint64_t masks[6] = {p->used_globals, p->used_callees, p->used_values, p->used_locals, p->used_data, p->pointer_data};
    bool helpers[2][65];
    memcpy(helpers[0], p->shift_helpers, sizeof(helpers[0]));
    memcpy(helpers[1], p->divide_helpers, sizeof(helpers[1]));
    bool marked = p->inline_marked, lazy = p->lazy_expression;
    size_t mark = p->text.size;
    const char *error = p->error;
    xdc_ir_id failed = p->failed_value;
    uint32_t saved_block = p->block;
    bool saved_edge = p->on_edge;
    xdc_ir_id saved_statement = p->current_statement;
    bool saved_trial = p->comment_trial;
    p->comment_trial = true;
    bool ok = statements(p, block, 0) && p->text.size == mark;
    p->comment_trial = saved_trial;
    p->text.size = mark;
    if (p->text.data) p->text.data[mark] = '\0';
    p->error = error;
    p->failed_value = failed;
    p->block = saved_block;
    p->on_edge = saved_edge;
    p->current_statement = saved_statement;
    for (unsigned k = 0; k < 7; k++)
        if (arrays[k]) memcpy(arrays[k], bytes + k * n, n);
    memcpy(p->load_uses, uses, n * sizeof(*uses));
    memcpy(p->load_use_block, use_blocks, n * sizeof(*use_blocks));
    memcpy(p->load_use_node, use_nodes, n * sizeof(*use_nodes));
    memcpy(p->locals, locals, n * sizeof(*locals));
    if (hoisted) memcpy(p->hoisted_phi, hoisted, n * sizeof(*hoisted));
    p->used_data = masks[4];
    p->pointer_data = masks[5];
    p->used_globals = masks[0];
    p->used_callees = masks[1];
    p->used_values = masks[2];
    p->used_locals = masks[3];
    memcpy(p->shift_helpers, helpers[0], sizeof(helpers[0]));
    memcpy(p->divide_helpers, helpers[1], sizeof(helpers[1]));
    p->inline_marked = marked;
    p->lazy_expression = lazy;
    free(bytes);
    free(uses);
    free(use_blocks);
    free(use_nodes);
    free(locals);
    free(hoisted);
    return ok;
}
/* The block an edge effectively reaches through empty pure connectors. */
static uint32_t effective_target(source_printer *p, uint32_t from, uint32_t to, uint32_t *connectors, size_t *count)
{
    const xdc_ir_graph *g = p->graph;
    for (unsigned steps = 0; steps < 64 && to < g->block_count; steps++) {
        const xdc_ir_block *b = g->blocks + to;
        /* A later edge with copies ends the walk at the connector before it. */
        if (!edge_empty(p, from, to)) {
            if (!steps) return XDC_IR_NONE;
            if (connectors && *count) (*count)--;
            return from;
        }
        if (b->terminator != XDC_IR_JUMP || b->successor_count != 1 || !block_pure(p, to) || xdc_loops_by_header(&p->loops, to) != XDC_IR_NONE) return to;
        if (connectors && *count < 64) connectors[(*count)++] = to;
        from = to;
        to = b->successors[0];
    }
    return XDC_IR_NONE;
}
/* Reconvergence ignoring gotos (DISPLAY, irreducible flow): the nearest
 * block both arms reach such that every path from either arm reaches it or
 * ends in a goto first, without a cycle. Ghidra keeps the goto inside its
 * arm instead of refusing the region. */
static int soft_reaches(source_printer *p, uint32_t block, uint32_t join, unsigned char *state, unsigned depth, bool allow_noreturn)
{
    if (block == join) return 1;
    if (block >= p->graph->block_count || depth > 4096) return 0;
    if (state[block] == 2) return 1;
    if (state[block] == 1) return 0;
    const xdc_ir_block *b = p->graph->blocks + block;
    if (block >= p->real_blocks || (allow_noreturn && b->terminator == XDC_IR_NORETURN)) {
        state[block] = 2;
        return 1;
    }
    if (b->terminator == XDC_IR_RETURN || b->terminator == XDC_IR_NORETURN) return 0;
    state[block] = 1;
    for (unsigned k = 0; k < b->successor_count; k++)
        if (!soft_reaches(p, b->successors[k], join, state, depth + 1, allow_noreturn)) return 0;
    state[block] = 2;
    return 1;
}
static uint32_t soft_join(source_printer *p, uint32_t branch, bool allow_noreturn)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_block *b = g->blocks + branch;
    if (!display(p) || (!p->shadowed && !allow_noreturn) || b->terminator != XDC_IR_BRANCH || b->successor_count != 2) return XDC_IR_NONE;
    size_t n = g->block_count;
    uint32_t *dist[2];
    unsigned char *state = malloc(n);
    uint32_t *queue = malloc(n * sizeof(*queue));
    dist[0] = malloc(n * sizeof(uint32_t));
    dist[1] = malloc(n * sizeof(uint32_t));
    uint32_t answer = XDC_IR_NONE;
    if (!state || !queue || !dist[0] || !dist[1]) goto done;
    for (unsigned arm = 0; arm < 2; arm++) {
        for (size_t i = 0; i < n; i++) dist[arm][i] = UINT32_MAX;
        size_t head = 0, tail = 0;
        uint32_t start = b->successors[arm];
        dist[arm][start] = 0;
        queue[tail++] = start;
        while (head < tail) {
            uint32_t x = queue[head++];
            if (x == branch) continue;
            const xdc_ir_block *xb = g->blocks + x;
            for (unsigned k = 0; k < xb->successor_count; k++) {
                uint32_t y = xb->successors[k];
                if (y < n && dist[arm][y] == UINT32_MAX) {
                    dist[arm][y] = dist[arm][x] + 1;
                    queue[tail++] = y;
                }
            }
        }
    }
    for (unsigned tries = 0; tries < 64; tries++) {
        uint32_t best = XDC_IR_NONE;
        uint64_t score = UINT64_MAX;
        for (size_t i = 0; i < n; i++)
            if (i != branch && dist[0][i] != UINT32_MAX && dist[1][i] != UINT32_MAX && g->blocks[i].reachable) {
                uint64_t sc = (uint64_t)dist[0][i] + dist[1][i];
                if (sc < score) {
                    score = sc;
                    best = (uint32_t)i;
                }
            }
        if (best == XDC_IR_NONE) break;
        memset(state, 0, n);
        if (soft_reaches(p, b->successors[0], best, state, 0, allow_noreturn) && soft_reaches(p, b->successors[1], best, state, 0, allow_noreturn)) {
            answer = best;
            break;
        }
        dist[0][best] = UINT32_MAX;
    }
done:
    free(state);
    free(queue);
    free(dist[0]);
    free(dist[1]);
    return answer;
}
static uint32_t branch_join(source_printer *p, uint32_t block)
{
    uint32_t join = xdc_flow_join(p->shadowed ? &p->join_flow : &p->flow, block);
    return join != XDC_IR_NONE ? join : soft_join(p, block, false);
}
/* Short-circuit block conditions (Ghidra's collapsed BlockCondition): a
 * pure branch block entered only from the chain, sharing one target with
 * it, joins as c1 || c2 (shared true target) or c1 && c2 (shared false
 * target). Every removed edge must carry no copies. */
typedef struct block_chain {
    uint32_t blocks[32];
    unsigned stay[32]; /* Leaf i: block, successor taken when true. */
    bool or_op[32];    /* Operator joining leaf i to the preceding chain (i>0). */
    size_t count;
    uint32_t yes, no;
    uint32_t connectors[32];
    size_t connector_count; /* Empty jumps between tests. */
} block_chain;
static bool chain_member(const block_chain *c, uint32_t block)
{
    for (size_t i = 0; i < c->count; i++)
        if (c->blocks[i] == block) return true;
    for (size_t i = 0; i < c->connector_count; i++)
        if (c->connectors[i] == block) return true;
    return false;
}
static bool block_chain_build(source_printer *p, uint32_t first, block_chain *c)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_block *b = g->blocks + first;
    c->count = 1;
    c->blocks[0] = first;
    c->stay[0] = 0;
    c->or_op[0] = false;
    c->yes = b->successors[0];
    c->no = b->successors[1];
    c->connector_count = 0;
    for (bool changed = true; changed && c->count < 32;) {
        changed = false;
        for (unsigned side = 0; side < 2 && !changed; side++) {
            uint32_t x = side ? c->no : c->yes, other = side ? c->yes : c->no;
            /* Pure single-entry jumps between two tests join the chain. */
            uint32_t walked[8];
            size_t walked_count = 0, from = XDC_IR_NONE;
            for (size_t k = 0; k < c->count; k++)
                for (unsigned e = 0; e < 2; e++)
                    if (g->blocks[c->blocks[k]].successors[e] == x) from = c->blocks[k];
            while (x < g->block_count && walked_count < 8 && !p->emitted[x] && g->blocks[x].terminator == XDC_IR_JUMP && g->blocks[x].successor_count == 1 &&
                   g->blocks[x].predecessor_count == 1 && from != XDC_IR_NONE && edge_empty(p, from, x) && block_pure(p, x) &&
                   xdc_loops_by_header(&p->loops, x) == XDC_IR_NONE) {
                walked[walked_count++] = x;
                from = x;
                x = g->blocks[x].successors[0];
            }
            if (walked_count && (x >= g->block_count || !edge_empty(p, from, x))) continue;
            if (x >= g->block_count || p->emitted[x] || chain_member(c, x) || xdc_loops_by_header(&p->loops, x) != XDC_IR_NONE) continue;
            const xdc_ir_block *xb = g->blocks + x;
            if (xb->terminator != XDC_IR_BRANCH || xb->successor_count != 2 || xb->successors[0] == xb->successors[1]) continue;
            bool entered = true;
            size_t live = 0;
            for (size_t j = 0; j < xb->predecessor_count; j++)
                if (g->blocks[xb->predecessors[j]].reachable) {
                    live++;
                    bool walked_pred = false;
                    for (size_t w = 0; w < walked_count; w++)
                        if (walked[w] == xb->predecessors[j]) walked_pred = true;
                    if (!chain_member(c, xb->predecessors[j]) && !walked_pred) entered = false;
                }
            if (!entered || !live || !block_pure(p, x)) continue;
            unsigned shared = xb->successors[0] == other ? 0 : xb->successors[1] == other ? 1 : 2;
            if (shared == 2) continue;
            /* Edges into x and into the shared target must be copy-free. */
            bool empty = edge_empty(p, x, other);
            for (size_t i = 0; empty && i < c->count; i++) {
                const xdc_ir_block *m = g->blocks + c->blocks[i];
                for (unsigned k = 0; k < 2; k++)
                    if ((m->successors[k] == x || m->successors[k] == other) && !edge_empty(p, c->blocks[i], m->successors[k])) empty = false;
            }
            if (!empty || c->connector_count + walked_count > 32) continue;
            for (size_t w = 0; w < walked_count; w++) c->connectors[c->connector_count++] = walked[w];
            size_t i = c->count++;
            c->blocks[i] = x;
            if (side) {
                c->or_op[i] = true;
                c->stay[i] = shared;
                c->no = xb->successors[shared ^ 1];
            } else {
                c->or_op[i] = false;
                c->stay[i] = shared ^ 1;
                c->yes = xb->successors[shared ^ 1];
            }
            changed = true;
        }
    }
    return c->count >= 2;
}
/* ((A) && (B)) || (C): every leaf parenthesized; inner groups too. */
static bool print_block_chain(source_printer *p, const block_chain *c, size_t last, bool invert)
{
    const xdc_ir_graph *g = p->graph;
    if (last > 0) {
        if (last >= 2 && !xdc_append(&p->text, "(")) return false;
        if (!print_block_chain(p, c, last - 1, invert)) return false;
        if (last >= 2 && !xdc_append(&p->text, ")")) return false;
        if (!xdc_append(&p->text, c->or_op[last] != invert ? " || " : " && ")) return false;
    }
    uint32_t block = c->blocks[last];
    p->block = block;
    p->on_edge = false;
    xdc_ast_id leaf = xdc_ast_condition_at(&p->ast, &p->flow, block, g->blocks[block].condition, (c->stay[last] != 0) != invert);
    return leaf != XDC_IR_NONE && xdc_append(&p->text, "(") && expression(p, leaf, 0, integer_type(1, false), 0) && xdc_append(&p->text, ")");
}
static uint32_t chain_edge_from(source_printer *p, const block_chain *c, uint32_t target)
{
    for (size_t i = 0; i < c->count; i++) {
        const xdc_ir_block *m = p->graph->blocks + c->blocks[i];
        for (unsigned k = 0; k < 2; k++)
            if (m->successors[k] == target) return c->blocks[i];
    }
    return XDC_IR_NONE;
}
/* An if/else over a collapsed block condition. 0: not applicable. */
static int structured_chain(source_printer *p, uint32_t block, uint32_t stop, unsigned level, unsigned depth)
{
    if (!display(p)) return 0;
    block_chain c;
    if (!block_chain_build(p, block, &c)) return 0;
    uint32_t join = branch_join(p, block);
    if (join != XDC_IR_NONE && chain_member(&c, join)) return 0;
    uint32_t yes = c.yes, no = c.no, yes_from = chain_edge_from(p, &c, yes), no_from = chain_edge_from(p, &c, no);
    if (yes == no || yes_from == XDC_IR_NONE || no_from == XDC_IR_NONE) return 0;
    bool exits[2] = {false, false};
    if (join == XDC_IR_NONE) {
        exits[0] = terminal_path(p, block, yes, NULL, 0);
        exits[1] = terminal_path(p, block, no, NULL, 0);
        if (!exits[0] && !exits[1]) return 0;
    }
    for (size_t i = 1; i < c.count; i++) {
        if (!emit_comments(p, c.blocks[i], level)) return -1;
        p->emitted[c.blocks[i]] = 1;
    }
    for (size_t i = 0; i < c.connector_count; i++) {
        if (!emit_comments(p, c.connectors[i], level)) return -1;
        p->emitted[c.connectors[i]] = 1;
    }
    if (join == XDC_IR_NONE) {
        /* One arm leaves through a terminal path; the other continues
         * (both terminal: the longer one follows the if). */
        bool invert = exits[1] && !exits[0];
        uint32_t target = invert ? no : yes, target_from = invert ? no_from : yes_from, next = invert ? yes : no, next_from = invert ? yes_from : no_from;
        if (!indent(p, level) || !xdc_append(&p->text, "if (") || !print_block_chain(p, &c, c.count - 1, invert) || !xdc_append(&p->text, ") {\n") ||
            !edge(p, target_from, target, level + 1) || !structured(p, target, XDC_IR_NONE, level + 1, depth + 1) || !indent(p, level) || !xdc_append(&p->text, "}\n"))
            return -1;
        return edge(p, next_from, next, level) && structured(p, next, stop, level, depth + 1) ? 1 : -1;
    }
    bool yes_empty = edge_empty(p, yes_from, yes) && region_empty(p, yes, join, 0);
    bool no_empty = edge_empty(p, no_from, no) && region_empty(p, no, join, 0);
    bool invert = yes_empty && !no_empty;
    if (invert) {
        uint32_t t = yes;
        yes = no;
        no = t;
        t = yes_from;
        yes_from = no_from;
        no_from = t;
        bool e = yes_empty;
        yes_empty = no_empty;
        no_empty = e;
    }
    if (!yes_empty || !no_empty) {
        if (!indent(p, level) || !xdc_append(&p->text, "if (") || !print_block_chain(p, &c, c.count - 1, invert) || !xdc_append(&p->text, ") {\n") ||
            !edge(p, yes_from, yes, level + 1) || !structured(p, yes, join, level + 1, depth + 1) || !indent(p, level) || !xdc_append(&p->text, "}"))
            return -1;
        if (!no_empty) {
            size_t else_start = p->text.size;
            if (!xdc_append(&p->text, " else {\n") || !edge(p, no_from, no, level + 1) || !structured(p, no, join, level + 1, depth + 1)) return -1;
            if (!fold_else_if(p, else_start, level) && (p->error || !indent(p, level) || !xdc_append(&p->text, "}"))) return -1;
        }
        if (!xdc_append(&p->text, "\n")) return -1;
    } else if (!edge(p, yes_from, yes, level) || !structured(p, yes, join, level, depth + 1)) return -1;
    return structured(p, join, stop, level, depth + 1) ? 1 : -1;
}
/* Whether each merged value the expression reads is still in its variable at
 * the end of `root`. Several of them share a variable where the reads known
 * then allowed it; an expression put together afterwards may read one that
 * another has replaced since. */
static bool merges_still_held(source_printer *p, xdc_ast_id ast, uint32_t root, size_t *work, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (!*work || depth > 512 || ast >= p->ast.count) return false;
    --*work;
    const xdc_ast_expression e = p->ast.expressions[ast];
    if (e.op != XDC_AST_LEAF) {
        if (e.op == XDC_IR_LOAD && !p->inline_load[e.source]) return true;
        for (unsigned i = 0; i < e.input_count; i++)
            if (!merges_still_held(p, e.inputs[i], root, work, depth + 1)) return false;
        return true;
    }
    if (!p->phi_group || e.source >= g->node_count || g->nodes[e.source].op != XDC_IR_PHI) return true;
    const xdc_ir_id group = p->phi_group[e.source];
    const uint32_t from = g->nodes[e.source].block;
    bool shared = false;
    for (size_t i = 0; !shared && i < g->node_count; i++) shared = i != e.source && g->nodes[i].op == XDC_IR_PHI && p->needed[i] && p->phi_group[i] == group;
    if (!shared || from == root) return true;
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    unsigned char *seen = calloc(g->block_count, 1);
    bool held = queue && seen;
    size_t head = 0, tail = 0;
    if (held) queue[tail++] = root, seen[root] = 1;
    while (held && head < tail) {
        const uint32_t b = queue[head++];
        if (b == from) continue;
        for (size_t v = p->phi_begin[b]; held && v < p->phi_begin[b + 1]; v++) held = !p->needed[p->phis[v]] || p->phi_group[p->phis[v]] != group;
        for (size_t i = 0; i < g->blocks[b].predecessor_count; i++) {
            const uint32_t before = g->blocks[b].predecessors[i];
            if (before < g->block_count && g->blocks[before].reachable && !seen[before]) seen[before] = 1, queue[tail++] = before;
        }
    }
    free(queue);
    free(seen);
    return held;
}
/* An arm reaching a shared return block through pure jump blocks, with its
 * path-specialized result (NONE for void): Ghidra splits such returns, so
 * the shared block itself is not emitted for this arm.
 * restate: this split is being printed rather than weighed, so a tail one of
 * whose copies has already been printed is restated instead of refused. Two
 * live predecessors are still required: a shared tail is what Ghidra splits,
 * and an unshared one is printed once, in its own place. */
static bool pure_return_arm(source_printer *p, uint32_t root, uint32_t to, xdc_ast_id *value, bool restate)
{
    const xdc_ir_graph *g = p->graph;
    if (!display(p) || p->aggregate_result_name) return false;
    uint32_t path[66];
    size_t length = 0;
    path[length++] = root;
    uint32_t block = to;
    for (;;) {
        if (block >= g->block_count || (p->emitted[block] && !restate) || length == 66) return false;
        for (size_t j = 0; j < length; j++)
            if (path[j] == block) return false;
        path[length++] = block;
        const xdc_ir_block *b = g->blocks + block;
        if (!block_pure(p, block)) return false;
        if (b->terminator == XDC_IR_RETURN) break;
        if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) return false;
        block = b->successors[0];
    }
    const xdc_ir_block *ret = g->blocks + block;
    /* The tail is shared: some block on it joins another path. */
    size_t live = 0;
    for (size_t k = 1; k < length && live < 2; k++) {
        const xdc_ir_block *on = g->blocks + path[k];
        live = 0;
        for (size_t j = 0; j < on->predecessor_count; j++)
            if (g->blocks[on->predecessors[j]].reachable) live++;
    }
    if (live < 2 || named_return(p, ret->result)) return false;
    *value = XDC_IR_NONE;
    if (ret->result == XDC_IR_NONE) return p->options->return_type.bits == 0;
    if (p->options->return_type.kind != XDC_IR_INTEGER && p->options->return_type.kind != XDC_IR_POINTER) return false;
    xdc_ast_id v = xdc_ast_value_on_linear_path(&p->ast, &p->flow, root, path, length, ret->result, 100000);
    if (v == XDC_IR_NONE || (p->ast.expressions[v].type.kind != XDC_IR_INTEGER && p->ast.expressions[v].type.kind != XDC_IR_POINTER)) return false;
    if (p->ast.expressions[v].type.bits > p->options->return_type.bits) v = xdc_ast_narrow(&p->ast, v, p->options->return_type.bits);
    if (v == XDC_IR_NONE) return false;
    size_t work = 4096;
    if (!merges_still_held(p, v, root, &work, 0)) return false;
    p->block = block;
    p->on_edge = false;
    if (!mark_expression(p, v, p->options->return_type, 0)) return false;
    *value = v;
    return true;
}
static bool print_return_value(source_printer *p, xdc_ast_id value, uint32_t block, unsigned level)
{
    p->block = block;
    p->on_edge = false;
    p->current_statement = XDC_IR_NONE;
    return indent(p, level) && xdc_append(&p->text, "return") &&
           (value == XDC_IR_NONE || (xdc_append(&p->text, " ") && expression(p, value, 0, p->options->return_type, 0))) && xdc_append(&p->text, ";\n");
}
/* Loops whose exits all reach one follow block, tested either by a chain of
 * pure conditions at the top (while (a && b)) or at the bottom
 * (do { } while (a && b)). Every exit edge is one of the chain's tests. */
/* An endless loop: one back edge and no exit at all. Ghidra renders it as
 * do { ... } while( true );. The body must be a straight chain of blocks
 * from the header to the latch, each with empty incoming copies. */
static int structured_loop_endless(source_printer *p, uint32_t index, unsigned level, uint32_t from)
{
    if (!display(p)) return 0;
    const xdc_loop *loop = p->loops.loops + index;
    const xdc_ir_graph *g = p->graph;
    if (loop->backedge_count != 1 || loop->exit_count) return 0;
    uint32_t header = loop->header, latch = loop->backedges[0].from, chain[64];
    size_t count = 0;
    for (uint32_t b = header;;) {
        if (count == 64 || p->emitted[b] || !xdc_loops_contains(&p->loops, index, b)) return 0;
        chain[count++] = b;
        if (b == latch) break;
        const xdc_ir_block *block = g->blocks + b;
        if (block->terminator != XDC_IR_JUMP || block->successor_count != 1 || !edge_empty(p, b, block->successors[0])) return 0;
        b = block->successors[0];
    }
    if (g->blocks[latch].terminator != XDC_IR_JUMP || g->blocks[latch].successors[0] != header || !edge_empty(p, latch, header)) return 0;
    if (from != XDC_IR_NONE && !edge(p, from, header, level)) return -1;
    if (!indent(p, level) || !xdc_append(&p->text, "do {\n")) return -1;
    for (size_t i = 0; i < count; i++) {
        p->emitted[chain[i]] = 1;
        if (!emit_comments(p, chain[i], level + 1) || !statements(p, chain[i], level + 1)) return -1;
    }
    return indent(p, level) && xdc_append(&p->text, "} while( true );\n") ? 1 : -1;
}
/* A loop each of whose exits ends the function, no two of them reaching one
 * follow block: no exit can be the loop's condition, and the loop has nothing
 * to fall through to, so Ghidra states every exit where it stands --
 * if (c) { return v; } -- inside while( true ). The conditioned forms are
 * tried first and keep every loop they accept; this is what is left when they
 * refuse, and it refuses in turn unless each exit is one the body can state:
 * a terminal path of its own, or a copy of a shared return Ghidra splits. */
static int structured_loop_stated(source_printer *p, uint32_t index, unsigned level, unsigned depth, uint32_t from)
{
    if (!display(p)) return 0;
    const xdc_loop *loop = p->loops.loops + index;
    if (loop->backedge_count != 1 || loop->exit_count < 2 || loop->exit_count > 32) return 0;
    uint32_t header = loop->header, targets[32];
    if (p->emitted[header]) return 0;
    for (size_t i = 0; i < loop->exit_count; i++) {
        const xdc_loop_edge *e = loop->exits + i;
        xdc_ast_id value;
        if (!terminal_path(p, e->from, e->to, NULL, 0) && !pure_return_arm(p, e->from, e->to, &value, true)) return 0;
        if (p->error || p->ast.error) return -1;
        /* Copies on the exit edge, and a follow two exits agree on, both
         * belong to a form with a condition: neither is stated here. */
        uint32_t target = effective_target(p, e->from, e->to, NULL, NULL);
        if (target == XDC_IR_NONE) return 0;
        for (size_t j = 0; j < i; j++)
            if (targets[j] == target) return 0;
        targets[i] = target;
    }
    if (from != XDC_IR_NONE && !edge(p, from, header, level)) return -1;
    if (!indent(p, level) || !xdc_append(&p->text, "while( true ) {\n")) return -1;
    uint32_t saved = p->loop_body_header;
    p->loop_body_header = header + 1;
    bool ok = structured_at(p, header, header, level + 1, depth + 1);
    p->loop_body_header = saved;
    if (!ok || !indent(p, level) || !xdc_append(&p->text, "}\n")) return -1;
    return 1;
}
static int structured_loop_general(source_printer *p, uint32_t index, uint32_t stop, unsigned level, unsigned depth, uint32_t from)
{
    if (!display(p)) return 0;
    const xdc_loop *loop = p->loops.loops + index;
    const xdc_ir_graph *g = p->graph;
    if (loop->backedge_count != 1 || !loop->exit_count || loop->exit_count > 32) return 0;
    uint32_t header = loop->header, latch = loop->backedges[0].from, follow = XDC_IR_NONE;
    uint32_t connectors[64];
    size_t connector_count = 0;
    /* Exits that split off a shared return are rendered in place. */
    bool returning[32] = {false};
    size_t returning_count = 0;
    for (size_t i = 0; i < loop->exit_count; i++) {
        xdc_ast_id value;
        if (loop->exits[i].from != latch && pure_return_arm(p, loop->exits[i].from, loop->exits[i].to, &value, false)) {
            returning[i] = true;
            returning_count++;
        }
    }
    if (p->error || p->ast.error) return -1;
    for (size_t i = 0; i < loop->exit_count; i++) {
        if (returning[i]) continue;
        uint32_t target = effective_target(p, loop->exits[i].from, loop->exits[i].to, connectors, &connector_count);
        if (target == XDC_IR_NONE || (follow != XDC_IR_NONE && follow != target)) return 0;
        follow = target;
    }
    if (follow == XDC_IR_NONE || xdc_loops_contains(&p->loops, index, follow) || p->emitted[follow]) return 0;
    /* An exit with a result of its own is not one of the loop's tests: leaving
     * through the combined condition would continue at the follow block. */
    bool separate[32] = {false};
    for (size_t i = 0; i < loop->exit_count; i++)
        if (returning[i]) separate[i] = effective_target(p, loop->exits[i].from, loop->exits[i].to, NULL, NULL) != follow;
    struct {
        uint32_t block;
        unsigned stay;
    } tests[32];
    size_t count = 0;
    uint32_t body = XDC_IR_NONE;
    bool bottom = false, latch_copies = false;
    /* Top chain. */
    uint32_t inner[64];
    size_t inner_count = 0, inner_at_test = 0;
    for (uint32_t b = header; count < 32 && b < g->block_count;) {
        const xdc_ir_block *block = g->blocks + b;
        if (block->terminator == XDC_IR_JUMP && block->successor_count == 1 && block_pure(p, b) && inner_count < 64 && (b == header || block->predecessor_count == 1) &&
            block->successors[0] != header && xdc_loops_contains(&p->loops, index, block->successors[0]) && edge_empty(p, b, block->successors[0])) {
            inner[inner_count++] = b;
            b = block->successors[0];
            continue;
        }
        if (block->terminator != XDC_IR_BRANCH || block->successor_count != 2 || !block_pure(p, b) || (b != header && block->predecessor_count != 1)) break;
        unsigned out = 2;
        for (unsigned k = 0; k < 2; k++)
            if (!xdc_loops_contains(&p->loops, index, block->successors[k])) out = k;
        if (out == 2 || xdc_loops_contains(&p->loops, index, block->successors[out ^ 1]) == false) break;
        bool own_result = false;
        for (size_t i = 0; i < loop->exit_count; i++)
            if (separate[i] && loop->exits[i].from == b) own_result = true;
        if (own_result) break;
        tests[count].block = b;
        tests[count++].stay = out ^ 1;
        b = block->successors[out ^ 1];
        body = b;
        inner_at_test = inner_count;
        if (b == header) {
            body = XDC_IR_NONE;
            break;
        }
    }
    inner_count = inner_at_test;
    size_t covered = returning_count;
    for (size_t i = 0; i < loop->exit_count; i++)
        if (!returning[i])
            for (size_t t = 0; t < count; t++)
                if (loop->exits[i].from == tests[t].block) {
                    covered++;
                    break;
                }
    if (!count || covered != loop->exit_count || body == XDC_IR_NONE) {
        /* Bottom chain, from the latch back towards the header. */
        count = 0;
        bottom = true;
        inner_count = 0;
        uint32_t next = header;
        for (uint32_t b = latch; count < 32 && b < g->block_count;) {
            const xdc_ir_block *block = g->blocks + b;
            if (count && b != header && block->terminator == XDC_IR_JUMP && block->successor_count == 1 && block_pure(p, b) && block->predecessor_count == 1 &&
                inner_count < 64 && edge_empty(p, b, block->successors[0])) {
                inner[inner_count++] = b;
                next = b;
                b = block->predecessors[0];
                continue;
            }
            if (block->terminator != XDC_IR_BRANCH || block->successor_count != 2) break;
            unsigned stay = 2;
            for (unsigned k = 0; k < 2; k++)
                if (block->successors[k] == next && !xdc_loops_contains(&p->loops, index, block->successors[k ^ 1])) stay = k;
            if (stay == 2) break;
            bool own_result = false;
            for (size_t i = 0; i < loop->exit_count; i++)
                if (separate[i] && loop->exits[i].from == b) own_result = true;
            if (own_result) break;
            if (count && !block_pure(p, tests[count - 1].block)) break;
            tests[count].block = b;
            tests[count++].stay = stay;
            next = b;
            if (b == header || block->predecessor_count != 1) break;
            b = block->predecessors[0];
        }
        /* Connectors walked past the earliest test belong to the body. */
        while (inner_count && count && xdc_ir_dominates(g, inner[inner_count - 1], tests[count - 1].block) && inner[inner_count - 1] != tests[count - 1].block)
            inner_count--;
        covered = returning_count;
        for (size_t i = 0; i < loop->exit_count; i++)
            if (!returning[i])
                for (size_t t = 0; t < count; t++)
                    if (loop->exits[i].from == tests[t].block) {
                        covered++;
                        break;
                    }
        if (!count || covered != loop->exit_count) return 0;
        /* Reverse into execution order. */
        for (size_t i = 0; i < count / 2; i++) {
            uint32_t b = tests[i].block;
            unsigned s = tests[i].stay;
            tests[i] = tests[count - 1 - i];
            tests[count - 1 - i].block = b;
            tests[count - 1 - i].stay = s;
        }
        for (size_t t = 1; t < count; t++)
            if (!block_pure(p, tests[t].block)) return 0;
        /* Copies on the back edge cannot run before a do-while test: a
         * single test then reads while (true) { ... if (leave) break; ... }. */
        if (!edge_empty(p, latch, header)) {
            if (count != 1) return 0;
            latch_copies = true;
        }
    }
    for (size_t t = 0; t + 1 < count; t++)
        if (!edge_empty(p, tests[t].block, g->blocks[tests[t].block].successors[tests[t].stay])) return 0;
    /* The combined condition keeps every test in order (short-circuit). */
    p->block = tests[0].block;
    p->on_edge = false;
    xdc_ast_id condition = XDC_IR_NONE;
    for (size_t t = 0; t < count; t++) {
        xdc_ast_id test = xdc_ast_condition_at(&p->ast, &p->flow, tests[t].block, g->blocks[tests[t].block].condition, tests[t].stay != 0);
        if (test == XDC_IR_NONE) return -1;
        condition = condition == XDC_IR_NONE ? test : xdc_ast_binary(&p->ast, XDC_IR_AND, integer_type(1, false), condition, test);
        if (condition == XDC_IR_NONE) return -1;
    }
    if (from != XDC_IR_NONE && !edge(p, from, header, level)) return -1;
    for (size_t c = 0; c < connector_count; c++) p->emitted[connectors[c]] = 1;
    for (size_t c = 0; c < inner_count; c++) p->emitted[inner[c]] = 1;
    uint32_t saved = p->loop_body_header;
    if (!bottom) {
        for (size_t t = 0; t < count; t++)
            if (!emit_comments(p, tests[t].block, level)) return -1;
        for (size_t c = 0; c < inner_count; c++)
            if (!emit_comments(p, inner[c], level)) return -1;
        for (size_t t = 0; t < count; t++) p->emitted[tests[t].block] = 1;
        if (count == 1 && p->memory_for_step && p->memory_for_step[index] != XDC_IR_NONE) {
            /* for (i = 0; i < count; i = i + 1) over a memory variable, with
             * the initializer omitted when the clause has none to name. */
            xdc_ir_id stores[2] = {p->memory_for_init[index], p->memory_for_step[index]};
            p->memory_for_used[index] = 1;
            if (!indent(p, level) || !xdc_append(&p->text, "for (")) return -1;
            for (unsigned k = 0; k < 2; k++) {
                if (!k && stores[0] == XDC_IR_NONE) continue;
                const xdc_ir_node *st = g->nodes + stores[k];
                if (k) {
                    p->block = tests[0].block;
                    p->on_edge = false;
                    if (!xdc_append(&p->text, "; ") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, "; ")) return -1;
                }
                p->block = st->block;
                p->on_edge = false;
                xdc_ir_type t = memory_type(p, value_ast(p, st->inputs[1]), g->nodes[st->inputs[2]].type);
                if (!lvalue(p, value_ast(p, st->inputs[1]), t, 0) || !xdc_append(&p->text, " = ")) return -1;
                p->pointer_destination = pointer_slot_type(p, value_ast(p, st->inputs[1]), t);
                bool stored = print_stored(p, st->inputs[2], t);
                p->pointer_destination = XDC_TYPE_NONE;
                if (!stored) return -1;
            }
            if (!xdc_append(&p->text, ") {\n") || !edge(p, tests[count - 1].block, body, level + 1)) return -1;
        } else if (!indent(p, level) || !xdc_append(&p->text, "while (") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n") ||
                   !edge(p, tests[count - 1].block, body, level + 1))
            return -1;
        bool ok = structured(p, body, header, level + 1, depth + 1);
        if (!ok || !indent(p, level) || !xdc_append(&p->text, "}\n")) return -1;
    } else {
        uint32_t first = tests[0].block;
        if (!indent(p, level) || !xdc_append(&p->text, latch_copies ? "while( true ) {\n" : "do {\n")) return -1;
        if (first != header) {
            p->loop_body_header = header + 1;
            bool ok = structured(p, header, first, level + 1, depth + 1);
            p->loop_body_header = saved;
            if (!ok) return -1;
        }
        for (size_t t = 0; t < count; t++) {
            if (p->emitted[tests[t].block]) return -1;
            p->emitted[tests[t].block] = 1;
        }
        if (!statements(p, first, level + 1)) return -1;
        for (size_t c = 0; c < inner_count; c++)
            if (!emit_comments(p, inner[c], level + 1)) return -1;
        for (size_t t = 1; t < count; t++)
            if (!emit_comments(p, tests[t].block, level + 1)) return -1;
        p->block = first;
        p->on_edge = false;
        if (latch_copies) {
            const xdc_ir_block *test = g->blocks + first;
            xdc_ast_id leave = xdc_ast_condition_at(&p->ast, &p->flow, first, test->condition, tests[0].stay == 0);
            if (leave == XDC_IR_NONE || !indent(p, level + 1) || !xdc_append(&p->text, "if (") || !expression(p, leave, 0, integer_type(1, false), 0) ||
                !xdc_append(&p->text, ") {\n") || !edge(p, first, test->successors[tests[0].stay ^ 1], level + 2) || !indent(p, level + 2) ||
                !xdc_append(&p->text, "break;\n") || !indent(p, level + 1) || !xdc_append(&p->text, "}\n") || !edge(p, first, header, level + 1) || !indent(p, level) ||
                !xdc_append(&p->text, "}\n"))
                return -1;
        } else if (!indent(p, level) || !xdc_append(&p->text, "} while (") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ");\n"))
            return -1;
    }
    return structured(p, follow, stop, level, depth + 1) ? 1 : -1;
}
/* A compound condition reads more directly with fewer explicitly negative
 * leaves. Its complement changes only the chosen arm; each arm's effects and
 * incoming phi copies remain attached to the same CFG edge. Keep empty-arm
 * selection and simple comparison orientation unchanged. */
static unsigned negative_leaves(const source_printer *p, xdc_ast_id id, bool invert, unsigned depth, size_t *work)
{
    if (id >= p->ast.count || depth > 128 || !*work) return UINT_MAX;
    --*work;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_IR_EQ) return invert ? 1 : 0;
    if (e->op == XDC_IR_NE || e->op == XDC_AST_NOT) return invert ? 0 : 1;
    if (e->type.bits == 1 && e->input_count == 2 && (e->op == XDC_IR_AND || e->op == XDC_IR_OR)) {
        unsigned left = negative_leaves(p, e->inputs[0], invert, depth + 1, work);
        unsigned right = negative_leaves(p, e->inputs[1], invert, depth + 1, work);
        if (left == UINT_MAX || right == UINT_MAX || left > UINT_MAX - right) return UINT_MAX;
        return left + right;
    }
    return 0;
}
static bool prefer_complement(const source_printer *p, xdc_ast_id condition)
{
    if (!display(p) || condition >= p->ast.count) return false;
    const xdc_ast_expression *e = p->ast.expressions + condition;
    /* An explicitly negated single leaf reads better complemented. */
    if (e->op == XDC_AST_NOT && e->input_count == 1 && p->ast.expressions[e->inputs[0]].op != XDC_IR_AND && p->ast.expressions[e->inputs[0]].op != XDC_IR_OR) return true;
    if (e->type.bits != 1 || (e->op != XDC_IR_AND && e->op != XDC_IR_OR)) return false;
    size_t work = 10000;
    unsigned direct = negative_leaves(p, condition, false, 0, &work);
    unsigned inverse = negative_leaves(p, condition, true, 0, &work);
    return direct != UINT_MAX && inverse < direct;
}
/* Consecutive regions controlled by the same immutable SSA predicate can be
 * grouped without reordering the effects on either path. This is common for
 * predicated instructions. No emitted text participates in the proof: Boolean
 * AST identities (including the normalized complement), exact reconvergence,
 * and absence of intervening effects are required. */
static int predicate_regions(source_printer *p, uint32_t first, uint32_t stop, unsigned level, unsigned depth)
{
    struct part {
        uint32_t branch, join, arm[2];
    } parts[64];
    size_t count = 0;
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_block *entry = g->blocks + first;
    xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, first, entry->condition, false);
    if (condition == XDC_IR_NONE) return -1;
    uint32_t current = first;
    while (count < 64 && current != stop && current < g->block_count) {
        const xdc_ir_block *b = g->blocks + current;
        if (b->terminator != XDC_IR_BRANCH || b->successor_count != 2 || b->successors[0] == b->successors[1] || (count && p->emitted[current])) break;
        if (count) {
            bool effect = false;
            for (size_t i = 0; i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->block == current && !private_store(p, i) &&
                    (p->materialized[i] || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp_operation(n->op) ||
                     (n->op == XDC_IR_LOAD && p->needed[i] && !p->inline_load[i]))) {
                    effect = true;
                    break;
                }
            }
            if (effect) break;
        }
        xdc_ast_id test = xdc_ast_condition_at(&p->ast, &p->flow, current, b->condition, false);
        bool invert = false;
        if (test != condition) {
            test = xdc_ast_condition_at(&p->ast, &p->flow, current, b->condition, true);
            if (test != condition) break;
            invert = true;
        }
        uint32_t join = xdc_flow_join(p->shadowed ? &p->join_flow : &p->flow, current);
        if (join == XDC_IR_NONE) break;
        parts[count].branch = current;
        parts[count].join = join;
        parts[count].arm[0] = b->successors[invert ? 1 : 0];
        parts[count].arm[1] = b->successors[invert ? 0 : 1];
        count++;
        current = join;
    }
    if (p->ast.error || p->flow.error) return -1;
    if (count < 2) return 0;
    bool empty[2] = {true, true};
    for (size_t i = 0; i < count; i++)
        for (unsigned a = 0; a < 2; a++) empty[a] = empty[a] && edge_empty(p, parts[i].branch, parts[i].arm[a]) && region_empty(p, parts[i].arm[a], parts[i].join, 0);
    for (size_t i = 1; i < count; i++) p->emitted[parts[i].branch] = 1;
    if (!empty[0] || !empty[1]) {
        unsigned first_arm = empty[0] || (!empty[1] && prefer_complement(p, condition)) ? 1 : 0;
        if (first_arm) condition = xdc_ast_condition_at(&p->ast, &p->flow, first, entry->condition, true);
        p->block = first;
        p->on_edge = false;
        if (!indent(p, level) || !xdc_append(&p->text, "if (") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n")) return -1;
        for (unsigned pass = 0; pass < 2; pass++) {
            unsigned a = first_arm ^ pass;
            if (pass && empty[a]) break;
            if (pass && !xdc_append(&p->text, " else {\n")) return -1;
            for (size_t i = 0; i < count; i++)
                if (!edge(p, parts[i].branch, parts[i].arm[a], level + 1) || !structured(p, parts[i].arm[a], parts[i].join, level + 1, depth + 1)) return -1;
            if (!indent(p, level) || !xdc_append(&p->text, "}")) return -1;
        }
        if (!xdc_append(&p->text, "\n")) return -1;
    }
    return structured(p, current, stop, level, depth + 1) ? 1 : -1;
}
/* Factor a constant edge assignment only across two finite pure arms. The
 * destination may share storage with an earlier value, so both the branch
 * predicate and every other parallel-copy RHS must be independent of it. */
static bool constant_arm(source_printer *p, uint32_t from, uint32_t current, uint32_t join, uint32_t *predecessor, size_t *work)
{
    for (unsigned depth = 0; depth < 512; depth++) {
        if (current == join) {
            *predecessor = from;
            return true;
        }
        if (current >= p->graph->block_count || !*work) return false;
        --*work;
        if (!edge_empty(p, from, current)) return false;
        const xdc_ir_block *block = p->graph->blocks + current;
        if (block->terminator != XDC_IR_JUMP || block->successor_count != 1) return false;
        for (size_t i = 0; i < p->graph->node_count; i++) {
            if (!*work) return false;
            --*work;
            if (p->graph->nodes[i].block == current && source_effect(p, i)) return false;
        }
        from = current;
        current = block->successors[0];
    }
    return false;
}
/* A recovered stack slot may receive the same immutable scalar on several
 * incoming paths. Initialize its source variable once, then keep all differing
 * edge assignments. Only constants and unchanged integer parameters qualify:
 * their reads are nontrapping and unobservable even on a path that exits early.
 * Register/parameter coalescing is disabled for graphs with promoted PHIs. */
static bool hoist_stack_defaults(source_printer *p, uint32_t branch, uint32_t join, unsigned level, xdc_ir_id *hoisted, size_t *count)
{
    *count = 0;
    if (!display(p) || !p->acyclic || join == XDC_IR_NONE || !p->extra_phis) return true;
    const xdc_ir_graph *g = p->graph;
    if (!xdc_ir_dominates(g, branch, join)) return true;
    for (size_t at = p->phi_begin[join]; at < p->phi_begin[join + 1] && *count < 128; at++) {
        xdc_ir_id id = p->phis[at];
        const xdc_ir_node *phi = g->nodes + id;
        if (!p->needed[id] || !stack_value(p, id) || p->hoisted_phi[id] != XDC_IR_NONE) continue;
        xdc_ast_id best = XDC_IR_NONE;
        size_t most = 1, work = 100000;
        for (size_t edge = 0; edge < phi->input_count; edge++) {
            uint32_t from = g->blocks[join].predecessors[edge];
            if (!g->blocks[from].reachable || !xdc_ir_dominates(g, branch, from)) continue;
            xdc_ast_id candidate = xdc_ast_value(&p->ast, phi->inputs[edge]);
            if (candidate >= p->ast.count) return false;
            const xdc_ast_expression e = p->ast.expressions[candidate];
            if (e.type.kind != XDC_IR_INTEGER || e.type.bits != phi->type.bits ||
                (e.op != XDC_IR_CONSTANT && (e.op != XDC_AST_LEAF || e.source >= g->node_count || g->nodes[e.source].op != XDC_IR_PARAMETER)))
                continue;
            size_t copies = 0;
            for (size_t other = 0; other < phi->input_count; other++) {
                if (!work--) return true;
                uint32_t predecessor = g->blocks[join].predecessors[other];
                if (g->blocks[predecessor].reachable && xdc_ir_dominates(g, branch, predecessor) && xdc_ast_value(&p->ast, phi->inputs[other]) == candidate) copies++;
            }
            if (copies > most) {
                most = copies;
                best = candidate;
            }
        }
        if (best == XDC_IR_NONE) continue;
        if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[id]) || !expression(p, best, 0, p->locals[id], 0) || !xdc_append(&p->text, ";\n")) return false;
        hoisted[(*count)++] = id;
        p->hoisted_phi[id] = branch;
        p->hoisted_rhs[id] = best;
    }
    return true;
}
static bool hoist_constants(source_printer *p, uint32_t branch, uint32_t join, unsigned level, xdc_ir_id *hoisted, size_t *count)
{
    *count = 0;
    if (!display(p) || !p->acyclic || join == XDC_IR_NONE) return true;
    const xdc_ir_graph *g = p->graph;
    uint32_t pred[2];
    size_t incoming[2], work = 100000;
    for (unsigned arm = 0; arm < 2; arm++) {
        if (!constant_arm(p, branch, g->blocks[branch].successors[arm], join, pred + arm, &work)) return true;
        for (incoming[arm] = 0; incoming[arm] < g->blocks[join].predecessor_count && g->blocks[join].predecessors[incoming[arm]] != pred[arm]; incoming[arm]++) {
        }
        if (incoming[arm] == g->blocks[join].predecessor_count) return true;
        incoming[arm] += join == 0;
    }
    bool saved_edge = p->on_edge;
    uint32_t saved_from = p->edge_from, saved_to = p->edge_to;
    xdc_ast_id constants[128];
    xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, branch, g->blocks[branch].condition, false);
    for (size_t v = p->phi_begin[join]; v < p->phi_begin[join + 1] && *count < 128; v++) {
        xdc_ir_id phi = p->phis[v];
        if (!p->needed[phi] || p->locals[phi].kind != XDC_IR_FLOAT || p->hoisted_phi[phi] != XDC_IR_NONE) continue;
        xdc_ir_id storage = source_storage(p, phi);
        if (copies_read_storage(p, condition, &storage, 1, &work, 0)) continue;
        xdc_ast_id values[2];
        bool safe = true;
        for (unsigned arm = 0; arm < 2; arm++) {
            p->on_edge = true;
            p->edge_from = pred[arm];
            p->edge_to = join;
            values[arm] = phi_value_ast(p, g->nodes[phi].inputs[incoming[arm]], phi);
            if (values[arm] >= p->ast.count || p->ast.expressions[values[arm]].op != XDC_IR_CONSTANT) {
                safe = false;
                break;
            }
            for (size_t other = p->phi_begin[join]; other < p->phi_begin[join + 1]; other++) {
                xdc_ir_id target = p->phis[other];
                if (!p->needed[target] || target == phi) continue;
                xdc_ast_id value = phi_value_ast(p, g->nodes[target].inputs[incoming[arm]], target);
                if (copies_read_storage(p, value, &storage, 1, &work, 0)) {
                    safe = false;
                    break;
                }
            }
        }
        if (safe && values[0] == values[1]) {
            hoisted[*count] = phi;
            constants[(*count)++] = values[0];
        }
    }
    p->on_edge = saved_edge;
    p->edge_from = saved_from;
    p->edge_to = saved_to;
    for (size_t i = 0; i < *count; i++) {
        xdc_ir_id phi = hoisted[i];
        if (!indent(p, level) || !xdc_printf(&p->text, "%s = ", p->names[phi]) || !expression(p, constants[i], 0, p->locals[phi], 0) || !xdc_append(&p->text, ";\n"))
            return false;
    }
    for (size_t i = 0; i < *count; i++) p->hoisted_phi[hoisted[i]] = branch;
    return true;
}
/* An arm that only jumps (through empty, copy-free blocks) to a goto stub. */
static bool block_pure(source_printer *, uint32_t);
static bool goto_only(source_printer *p, uint32_t from, uint32_t to, uint32_t *connectors, size_t *count, size_t *index)
{
    *count = 0;
    for (unsigned steps = 0; steps < 16 && to < p->graph->block_count; steps++) {
        if (goto_stub(p, to, index)) return edge_empty(p, from, to);
        const xdc_ir_block *b = p->graph->blocks + to;
        if (to >= p->real_blocks || p->emitted[to] || b->terminator != XDC_IR_JUMP || b->successor_count != 1 || b->predecessor_count != 1 || !edge_empty(p, from, to) ||
            !block_pure(p, to) || goto_label(p, to))
            return false;
        connectors[(*count)++] = to;
        from = to;
        to = b->successors[0];
    }
    return false;
}
/* structured renders a region that ends at its follow block; structured_at
 * renders one block and its continuation. A loop body is the one region whose
 * first block is also its stop, the back edge returning to it, so that body
 * is the only caller that enters through structured_at. */
/* The label of a real block, minted on first use. Registering the block as a
 * goto target is what lets goto_label name it; no stub block exists for it,
 * and goto_stub only ever asks about blocks past the real ones. */
static const char *block_label(source_printer *p, uint32_t block)
{
    if (block >= p->real_blocks) return NULL;
    const char *existing = goto_label(p, block);
    if (existing) return existing;
    if (p->goto_count >= 64) return NULL;
    size_t slot = p->goto_count++;
    p->goto_source[slot] = block;
    p->goto_target[slot] = block;
    p->goto_labels[slot][0] = 0;
    const char *label = goto_label(p, block);
    if (!label) p->goto_count--;
    return label;
}
static bool structured(source_printer *p, uint32_t block, uint32_t stop, unsigned level, unsigned depth)
{
    return block == stop || structured_at(p, block, stop, level, depth);
}
static bool structured_at(source_printer *p, uint32_t block, uint32_t stop, unsigned level, unsigned depth)
{
    size_t goto_index;
    if (goto_stub(p, block, &goto_index)) {
        const char *label = goto_label(p, p->goto_target[goto_index]);
        return label && indent(p, level) && xdc_printf(&p->text, "goto %s;\n", label);
    }
    if (block >= p->graph->block_count || depth > 512) return false;
    /* A block reached a second time: the shared tail that two early-out arms
     * both continue into. Measured over `xwinobj.exe`, this is 57 of the 61
     * functions that fall back to the label-and-goto form, and none of them
     * falls back for irreducible flow. The form Ghidra prints for it is a
     * label on the tail and a goto from the second arm, which is what this
     * does on the attempt that is allowed to; the edge's own assignments are
     * already written, because every caller emits them before descending. */
    if (p->emitted[block]) {
        const char *label = p->label_blocks ? block_label(p, block) : NULL;
        if (!label) return false;
        return indent(p, level) && xdc_printf(&p->text, "goto %s;\n", label);
    }
    uint32_t loop = xdc_loops_by_header(&p->loops, block);
    if (loop != XDC_IR_NONE) {
        int result = block + 1 == p->loop_body_header ? 0 : structured_loop(p, loop, stop, level, depth, XDC_IR_NONE);
        if (!result && block + 1 != p->loop_body_header) result = structured_loop_general(p, loop, stop, level, depth, XDC_IR_NONE);
        if (!result && block + 1 != p->loop_body_header) result = structured_loop_stated(p, loop, level, depth, XDC_IR_NONE);
        if (!result && block + 1 != p->loop_body_header) result = structured_loop_endless(p, loop, level, XDC_IR_NONE);
        if (result) return result > 0;
    }
    p->emitted[block] = 1;
    /* A block more than one edge can reach may be jumped to later, so it is
     * labelled as it is printed; the pass over the finished body removes the
     * labels nothing came to need. Writing the label here rather than
     * inserting it afterwards is what makes this safe against the handlers
     * that roll text back: the label goes with the text. */
    if (p->label_blocks && p->graph->blocks[block].predecessor_count > 1) {
        /* Still register the target for later edges. In a split graph
         * statements() below already writes the registered label. */
        const char *label = block_label(p, block);
        if (label && !statements_emit_label(p, block) && (!indent(p, level ? level - 1 : 0) || !xdc_printf(&p->text, "%s:\n", label))) return false;
    }
    const xdc_ir_block *b = p->graph->blocks + block;
    if (!statements(p, block, level)) return false;
    if (b->terminator == XDC_IR_RETURN) {
        return return_statement(p, b, level);
    }
    if (b->terminator == XDC_IR_NORETURN) return indent(p, level) && xdc_append(&p->text, noreturn_text(p, b->trap));
    if (b->terminator == XDC_IR_JUMP) {
        if (b->successors[0] != stop && !p->emitted[b->successors[0]]) {
            loop = xdc_loops_by_header(&p->loops, b->successors[0]);
            if (loop != XDC_IR_NONE) {
                int result = structured_loop(p, loop, stop, level, depth, block);
                if (!result) result = structured_loop_general(p, loop, stop, level, depth, block);
                if (!result) result = structured_loop_stated(p, loop, level, depth, block);
                if (!result) result = structured_loop_endless(p, loop, level, block);
                if (result) return result > 0;
            }
        }
        return edge(p, block, b->successors[0], level) && structured(p, b->successors[0], stop, level, depth + 1);
    }
    if (b->terminator != XDC_IR_BRANCH) return false;
    /* Arms that reconverge keep their shared continuation (break form);
     * only arms without a common join are specialized as terminal paths. */
    int switched = structured_switch(p, block, stop, level, depth);
    if (switched) return switched > 0;
    int terminal = terminal_switch(p, block, level, depth);
    if (terminal) return terminal > 0;
    int grouped = predicate_regions(p, block, stop, level, depth);
    if (grouped) return grouped > 0;
    uint32_t yes = b->successors[0], no = b->successors[b->successor_count - 1];
    if (yes == no) return edge(p, block, yes, level) && structured(p, yes, stop, level, depth + 1);
    bool in_loop = false;
    for (size_t l = 0; display(p) && !in_loop && l < p->loops.loop_count; l++) in_loop = xdc_loops_contains(&p->loops, (uint32_t)l, block);
    if (in_loop) {
        /* Loop exits that split off a shared return: if (c) { return v; } */
        xdc_ast_id values[2];
        bool returns[2] = {false, false};
        for (unsigned k = 0; k < 2; k++) returns[k] = pure_return_arm(p, block, b->successors[k], &values[k], true);
        if (p->error || p->ast.error) return false;
        if (returns[0] || returns[1]) {
            unsigned arm = returns[0] ? 0 : 1;
            uint32_t other = b->successors[arm ^ 1];
            p->block = block;
            p->on_edge = false;
            xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, block, b->condition, arm != 0);
            if (condition == XDC_IR_NONE || !indent(p, level) || !xdc_append(&p->text, "if (") || !expression(p, condition, 0, integer_type(1, false), 0) ||
                !xdc_append(&p->text, ") {\n") || !print_return_value(p, values[arm], block, level + 1) || !indent(p, level) || !xdc_append(&p->text, "}\n"))
                return false;
            if (returns[arm ^ 1]) return print_return_value(p, values[arm ^ 1], block, level);
            return edge(p, block, other, level) && structured(p, other, stop, level, depth + 1);
        }
    }
    int chained = structured_chain(p, block, stop, level, depth);
    if (chained) return chained > 0;
    uint32_t join = branch_join(p, block);
    if ((p->acyclic || display(p)) && join == XDC_IR_NONE) {
        bool exits[2] = {terminal_path(p, block, yes, NULL, 0), terminal_path(p, block, no, NULL, 0)};
        if (exits[0] != exits[1]) {
            unsigned arm = exits[0] ? 0 : 1;
            uint32_t target = b->successors[arm], next = b->successors[arm ^ 1];
            xdc_ast_id predicate = xdc_ast_condition_at(&p->ast, &p->flow, block, b->condition, arm != 0);
            uint32_t connectors[16];
            size_t connector_count, goto_index;
            if (goto_only(p, block, target, connectors, &connector_count, &goto_index)) {
                /* Ghidra: if (c) goto LABEL; */
                for (size_t c = 0; c < connector_count; c++) p->emitted[connectors[c]] = 1;
                const char *label = goto_label(p, p->goto_target[goto_index]);
                if (!label || !indent(p, level) || !xdc_append(&p->text, "if (") || !expression(p, predicate, 0, integer_type(1, false), 0) ||
                    !xdc_printf(&p->text, ") goto %s;\n", label))
                    return false;
                return edge(p, block, next, level) && structured(p, next, stop, level, depth + 1);
            }
            if (!indent(p, level) || !xdc_append(&p->text, "if (") || !expression(p, predicate, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n") ||
                !edge(p, block, target, level + 1) || !structured(p, target, XDC_IR_NONE, level + 1, depth + 1) || !indent(p, level) || !xdc_append(&p->text, "}\n"))
                return false;
            return edge(p, block, next, level) && structured(p, next, stop, level, depth + 1);
        }
    }
    xdc_ir_id defaults[128];
    size_t default_count;
    if (!hoist_stack_defaults(p, block, join, level, defaults, &default_count)) return false;
    xdc_ir_id hoisted[128];
    size_t hoisted_count;
    if (!hoist_constants(p, block, join, level, hoisted, &hoisted_count)) return false;
    bool yes_empty = join != XDC_IR_NONE && edge_empty(p, block, yes) && region_empty(p, yes, join, 0);
    bool no_empty = join != XDC_IR_NONE && edge_empty(p, block, no) && region_empty(p, no, join, 0);
    bool ok = true;
    if (yes_empty && no_empty) goto branch_done;
    xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, block, b->condition, false);
    /* With two non-empty arms a single inequality reads as its equality
     * complement; compound predicates prefer the form with fewer negations. */
    xdc_ast_id sign_address;
    unsigned sign_lo, sign_width;
    xdc_ir_id sign_load;
    bool equality_first = display(p) && !yes_empty && !no_empty && condition < p->ast.count && p->ast.expressions[condition].op == XDC_IR_NE &&
                          !sign_test_field(p, condition, &sign_address, &sign_lo, &sign_width, &sign_load);
    bool invert = yes_empty || equality_first || (!no_empty && prefer_complement(p, condition));
    if (invert) {
        uint32_t swap = yes;
        yes = no;
        no = swap;
    }
    if (invert) condition = xdc_ast_condition_at(&p->ast, &p->flow, block, b->condition, true);
    if (!indent(p, level) || !xdc_append(&p->text, "if (") || !expression(p, condition, 0, integer_type(1, false), 0) || !xdc_append(&p->text, ") {\n") ||
        !edge(p, block, yes, level + 1) || !structured(p, yes, join, level + 1, depth + 1) || !indent(p, level) || !xdc_append(&p->text, "}")) {
        ok = false;
        goto branch_done;
    }
    if (!(invert ? yes_empty : no_empty)) {
        size_t else_start = p->text.size;
        if (!xdc_append(&p->text, " else {\n") || !edge(p, block, no, level + 1) || !structured(p, no, join, level + 1, depth + 1)) {
            ok = false;
            goto branch_done;
        }
        if (!fold_else_if(p, else_start, level) && (p->error || !indent(p, level) || !xdc_append(&p->text, "}"))) {
            ok = false;
            goto branch_done;
        }
    }
    ok = xdc_append(&p->text, "\n");
branch_done:
    for (size_t i = 0; i < default_count; i++) {
        p->hoisted_phi[defaults[i]] = XDC_IR_NONE;
        p->hoisted_rhs[defaults[i]] = XDC_IR_NONE;
    }
    for (size_t i = 0; i < hoisted_count; i++) p->hoisted_phi[hoisted[i]] = XDC_IR_NONE;
    return ok && (join == XDC_IR_NONE || structured(p, join, stop, level, depth + 1));
}
static bool taken_name(const source_printer *p, const char *name, xdc_ir_id except)
{
    if (runtime_name(p, name)) return true;
    if (p->aggregate_result_name && !strcmp(p->aggregate_result_name, name)) return true;
    for (size_t i = 0; i < p->aggregate_argument_count; i++)
        if (p->aggregate_arguments[i].name && !strcmp(p->aggregate_arguments[i].name, name)) return true;
    for (size_t i = 0; i < p->options->local_count; i++)
        if ((i >= 64 || !p->slot_parameter[i]) && !strcmp(name, local_name(p, i))) return true;
    for (size_t i = 0; i < p->options->global_count; i++)
        if (!strcmp(name, p->options->globals[i].name)) return true;
    if (p->options->types)
        for (size_t i = 0; i < p->options->types->count; i++) {
            const xdc_type_node *type = xdc_type_get(p->options->types, (xdc_type_id)i);
            if (type && type->name && !strcmp(name, type->name)) return true;
        }
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (i != except && (p->needed[i] || p->graph->nodes[i].op == XDC_IR_PARAMETER) && p->names[i] && !strcmp(p->names[i], name)) return true;
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->edge_names[i] && !strcmp(p->edge_names[i], name)) return true;
    for (size_t i = 0; i < p->split_count; i++)
        for (unsigned j = 1; j < p->splits[i].count; j++)
            if (p->splits[i].temps[j][0] && !strcmp(p->splits[i].temps[j], name)) return true;
    char *function = xdc_identifier(p->options->name, XXDECOMPILER_C);
    bool taken = !function || !strcmp(function, name);
    free(function);
    for (size_t i = 0; !taken && i < p->graph->node_count; i++)
        if (p->graph->nodes[i].op == XDC_IR_CALL && p->graph->nodes[i].name) {
            char *callee = xdc_identifier(p->graph->nodes[i].name, XXDECOMPILER_C);
            taken = !callee || !strcmp(callee, name);
            free(callee);
        }
    return taken || !strncmp(name, "xdc_load_le_", 12) || !strncmp(name, "xdc_store_le_", 13) || !strncmp(name, "xdc_ashr_", 9) || !strncmp(name, "xdc_sdiv_", 9);
}
static char *unique_name(source_printer *p, const char *base, xdc_ir_id except)
{
    char name[256], safe[256];
    if (!strncmp(base, "xdc_", 4)) {
        snprintf(safe, sizeof(safe), "local_%.230s", base);
        base = safe;
    }
    for (unsigned suffix = 0; suffix < 100000; suffix++) {
        if (!suffix) snprintf(name, sizeof(name), "%s", base);
        else snprintf(name, sizeof(name), "%.220s_%u", base, suffix);
        if (!taken_name(p, name, except)) return xdc_identifier(name, XXDECOMPILER_C);
    }
    fail(p, "source identifier limit exceeded", except);
    return NULL;
}
static bool ast_uses_parameter(const source_printer *p, xdc_ast_id id, xdc_ir_id parameter, unsigned depth)
{
    if (id >= p->ast.count || depth > 512) return true;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_AST_LEAF) return e->source == parameter;
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_uses_parameter(p, e->inputs[i], parameter, depth + 1)) return true;
    return false;
}
/* A stack slot already spelled as the parameter owns that variable. */
static bool parameter_in_slot(const source_printer *p, xdc_ir_id parameter)
{
    for (size_t i = 0; i < 64; i++)
        if (p->slot_parameter[i] == parameter + 1) return true;
    return false;
}
/* Whether control can come back to a block once it has run. True also when
 * that cannot be decided. */
static bool block_on_cycle(const xdc_ir_graph *g, uint32_t block)
{
    unsigned char *seen = calloc(g->block_count ? g->block_count : 1, 1);
    uint32_t *queue = malloc((g->block_count ? g->block_count : 1) * sizeof(*queue));
    size_t head = 0, tail = 0;
    bool back = !seen || !queue;
    if (!back) queue[tail++] = block;
    while (!back && head < tail) {
        const xdc_ir_block *at = g->blocks + queue[head++];
        for (unsigned e = 0; e < at->successor_count; e++) {
            const uint32_t next = at->successors[e];
            if (next == block || next >= g->block_count) back = true;
            else if (!seen[next]) seen[next] = 1, queue[tail++] = next;
        }
    }
    free(seen);
    free(queue);
    return back;
}
/* Ghidra's adjacent merge (Merge::mergeAdjacent): an explicit operation
 * output takes the variable of a parameter input of the same width and type
 * class when that parameter has no other observable use (its range ends at
 * the operation): `param_2 = glob1.a + param_2;`. */
static xdc_ir_id adjacent_parameter(source_printer *p, xdc_ir_id id)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + id;
    if (!display(p) || p->options->value_binding_count || p->aggregate_parameters || !p->explicit_value || !p->explicit_value[id] || n->input_count != 2 ||
        n->type.kind != XDC_IR_INTEGER ||
        (n->op != XDC_IR_ADD && n->op != XDC_IR_SUB && n->op != XDC_IR_MUL && n->op != XDC_IR_AND && n->op != XDC_IR_OR && n->op != XDC_IR_XOR))
        return XDC_IR_NONE;
    xdc_ast_id definition = named_definition(p, id);
    if (definition >= p->ast.count) return XDC_IR_NONE;
    const xdc_ast_expression *e = p->ast.expressions + definition;
    xdc_ir_id parameter = XDC_IR_NONE;
    for (unsigned k = 0; k < e->input_count && parameter == XDC_IR_NONE; k++) {
        xdc_ast_id at = e->inputs[k];
        for (unsigned steps = 0; steps < 8 && at < p->ast.count; steps++) {
            const xdc_ast_expression *x = p->ast.expressions + at;
            if (x->op == XDC_AST_LEAF) {
                if (x->source < g->node_count && g->nodes[x->source].op == XDC_IR_PARAMETER) parameter = x->source;
                break;
            }
            if (x->input_count != 1 || (x->op != XDC_IR_TRUNC && x->op != XDC_IR_ZEXT && x->op != XDC_IR_SEXT && x->op != XDC_IR_COPY)) break;
            at = x->inputs[0];
        }
    }
    if (parameter == XDC_IR_NONE || g->nodes[parameter].type.kind != XDC_IR_INTEGER || g->nodes[parameter].type.bits != p->locals[id].bits) return XDC_IR_NONE;
    for (size_t i = 0; i < g->node_count; i++)
        if (p->coalesced[i] == parameter) return XDC_IR_NONE;
    if (parameter_in_slot(p, parameter)) return XDC_IR_NONE;
    /* An operation in a loop reads the parameter again the next time round:
     * its own output must not have replaced it. */
    if (n->block >= g->block_count || block_on_cycle(g, n->block)) return XDC_IR_NONE;
    uint32_t saved_block = p->block;
    bool saved_edge = p->on_edge, other = false;
    for (size_t b = 0; !other && b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            const xdc_ir_block *block = g->blocks + b;
            p->block = (uint32_t)b;
            p->on_edge = false;
            if (block->condition != XDC_IR_NONE && ast_uses_parameter(p, xdc_ast_condition_at(&p->ast, &p->flow, (uint32_t)b, block->condition, false), parameter, 0))
                other = true;
            if (block->result != XDC_IR_NONE && ast_uses_parameter(p, value_ast(p, block->result), parameter, 0)) other = true;
            for (unsigned s = 0; !other && s < block->successor_count; s++) {
                const xdc_ir_block *next = g->blocks + block->successors[s];
                size_t incoming = 0;
                while (incoming < next->predecessor_count && next->predecessors[incoming] != b) incoming++;
                if (incoming == next->predecessor_count) continue;
                incoming += block->successors[s] == 0;
                for (size_t v = 0; !other && v < g->variable_count; v++) {
                    xdc_ir_id phi = next->entry[v];
                    if (phi >= g->node_count || !p->needed[phi] || g->nodes[phi].op != XDC_IR_PHI || incoming >= g->nodes[phi].input_count) continue;
                    if (ast_uses_parameter(p, xdc_ast_value_on_edge(&p->ast, &p->flow, (uint32_t)b, block->successors[s], g->nodes[phi].inputs[incoming]), parameter, 0))
                        other = true;
                }
            }
        }
    for (size_t i = 0; !other && i < g->node_count; i++) {
        const xdc_ir_node *m = g->nodes + i;
        if (i == id || m->block >= g->block_count || !g->blocks[m->block].reachable || private_store(p, i)) continue;
        p->block = m->block;
        p->on_edge = false;
        if (p->needed[i] && (p->materialized[i] || p->explicit_value[i]) && m->op != XDC_IR_PHI && ast_uses_parameter(p, named_definition(p, (xdc_ir_id)i), parameter, 0))
            other = true;
        if (m->op == XDC_IR_LOAD || m->op == XDC_IR_STORE || m->op == XDC_IR_CALL || fp_operation(m->op))
            for (size_t a = 1; !other && a < m->input_count; a++)
                if (ast_uses_parameter(p, value_ast(p, m->inputs[a]), parameter, 0)) other = true;
    }
    p->block = saved_block;
    p->on_edge = saved_edge;
    return other ? XDC_IR_NONE : parameter;
}
/* An acyclic two-arm merge may reuse a parameter's source variable only when
 * every later observable use refers to the merge, never the old SSA input. */
static unsigned power_quotient(const source_printer *, xdc_ast_id, xdc_ast_id *);
static unsigned power_remainder(const source_printer *, xdc_ast_id, xdc_ast_id *);
/* The parameter that is a direct operand (through register-width carriers)
 * of this expression's top operation, or of its recovered x / 2^k or x % 2^k. */
static xdc_ir_id direct_parameter(source_printer *p, xdc_ast_id id)
{
    if (id >= p->ast.count) return XDC_IR_NONE;
    const xdc_ast_expression *e = p->ast.expressions + id;
    xdc_ast_id operands[2];
    unsigned count = 0;
    xdc_ast_id x;
    if (power_quotient(p, id, &x) || power_remainder(p, id, &x)) {
        operands[0] = x;
        count = 1;
    } else if (e->input_count == 2 && e->type.kind == XDC_IR_INTEGER &&
               (e->op == XDC_IR_ADD || e->op == XDC_IR_SUB || e->op == XDC_IR_MUL || e->op == XDC_IR_AND || e->op == XDC_IR_OR || e->op == XDC_IR_XOR ||
                e->op == XDC_IR_SDIV)) {
        operands[0] = e->inputs[0];
        operands[1] = e->inputs[1];
        count = 2;
    }
    xdc_ir_id found = XDC_IR_NONE;
    for (unsigned k = 0; k < count; k++) {
        xdc_ast_id at = operands[k];
        for (unsigned steps = 0; steps < 8 && at < p->ast.count; steps++) {
            const xdc_ast_expression *o = p->ast.expressions + at;
            if (o->op == XDC_AST_LEAF) {
                if (o->source < p->graph->node_count && p->graph->nodes[o->source].op == XDC_IR_PARAMETER) {
                    if (found != XDC_IR_NONE && found != o->source) return XDC_IR_NONE;
                    found = o->source;
                }
                break;
            }
            if (o->input_count != 1 || (o->op != XDC_IR_TRUNC && o->op != XDC_IR_ZEXT && o->op != XDC_IR_SEXT && o->op != XDC_IR_COPY)) break;
            at = o->inputs[0];
        }
    }
    return found;
}
/* Whether a block marked here still reads the parameter's incoming value. */
static bool parameter_read_after(source_printer *p, xdc_ir_id id, xdc_ir_id parameter, const unsigned char *after)
{
    for (size_t b = 0; b < p->graph->block_count; b++)
        if (after[b] && p->graph->blocks[b].reachable) {
            p->block = (uint32_t)b;
            const xdc_ir_block *block = p->graph->blocks + b;
            if (block->condition != XDC_IR_NONE && ast_uses_parameter(p, value_ast(p, block->condition), parameter, 0)) return true;
            if (block->result != XDC_IR_NONE && ast_uses_parameter(p, value_ast(p, block->result), parameter, 0)) return true;
            for (size_t n = 0; n < p->graph->node_count; n++) {
                const xdc_ir_node *node = p->graph->nodes + n;
                if (node->block != b) continue;
                /* A value kept in a variable is written there, whoever reads it. */
                if (p->materialized[n] && node->op != XDC_IR_PHI && node->op != XDC_IR_LOAD && !private_store(p, n) && node->input_count &&
                    p->graph->nodes[node->inputs[0]].type.kind != XDC_IR_MEMORY && ast_uses_parameter(p, named_definition(p, (xdc_ir_id)n), parameter, 0))
                    return true;
                if (node->op == XDC_IR_LOAD || node->op == XDC_IR_STORE || node->op == XDC_IR_CALL || fp_operation(node->op))
                    for (size_t i = 1; i < node->input_count; i++)
                        if (ast_uses_parameter(p, value_ast(p, node->inputs[i]), parameter, 0)) return true;
            }
            for (unsigned e = 0; e < block->successor_count; e++) {
                const xdc_ir_block *next = p->graph->blocks + block->successors[e];
                for (size_t v = 0; v < p->graph->variable_count; v++) {
                    xdc_ir_id target = next->entry[v];
                    if (!p->needed[target] || target == id) continue;
                    size_t incoming = 0;
                    while (incoming < next->predecessor_count && next->predecessors[incoming] != b) incoming++;
                    if (incoming == next->predecessor_count) return true;
                    xdc_ir_id source = p->graph->nodes[target].inputs[incoming + (block->successors[e] == 0)];
                    if (ast_uses_parameter(p, value_ast(p, source), parameter, 0)) return true;
                }
            }
        }
    return false;
}
static xdc_ir_id coalescing_parameter(source_printer *p, xdc_ir_id id)
{
    if (!display(p) || !p->acyclic || p->options->value_binding_count || p->aggregate_parameters || p->extra_phis) return XDC_IR_NONE;
    const xdc_ir_node *phi = p->graph->nodes + id;
    /* A direct parameter input needs a recognized two-arm merge; the adjacent
     * form below relies on the later-use proof alone. */
    xdc_flow_select select;
    bool two_arm = xdc_flow_phi_select(&p->flow, id, &select);
    xdc_ir_id parameter = XDC_IR_NONE;
    for (size_t i = 0; two_arm && i < phi->input_count; i++) {
        xdc_ir_id source = xdc_ir_resolve(p->graph, phi->inputs[i]);
        if (source != XDC_IR_NONE && p->graph->nodes[source].op == XDC_IR_PARAMETER) parameter = source;
    }
    /* Ghidra's adjacent merge: an arm value computed directly from a parameter
     * (the parameter is an operand of its top operation) merges with it, and
     * the MULTIEQUAL merges the whole group (`val = val / 2;`). */
    const xdc_ir_block *join = p->graph->blocks + phi->block;
    if (parameter == XDC_IR_NONE && phi->block && phi->input_count == join->predecessor_count) {
        for (size_t i = 0; i < phi->input_count; i++) {
            if (!p->graph->blocks[join->predecessors[i]].reachable) continue;
            xdc_ast_id value = xdc_ast_value_on_edge(&p->ast, &p->flow, flow_block(p, join->predecessors[i]), flow_block(p, phi->block), phi->inputs[i]);
            if (value != XDC_IR_NONE && p->locals[id].bits && p->locals[id].bits < p->ast.expressions[value].type.bits)
                value = xdc_ast_narrow(&p->ast, value, p->locals[id].bits);
            xdc_ir_id direct = direct_parameter(p, value);
            if (direct == XDC_IR_NONE) continue;
            if (parameter != XDC_IR_NONE && parameter != direct) return XDC_IR_NONE;
            parameter = direct;
        }
        /* The other incoming assignments at this join must not read it. */
        for (size_t v = 0; parameter != XDC_IR_NONE && v < p->graph->variable_count; v++) {
            xdc_ir_id other = join->entry[v];
            if (other == id || other >= p->graph->node_count || !p->needed[other] || p->graph->nodes[other].op != XDC_IR_PHI ||
                p->graph->nodes[other].block != phi->block || p->graph->nodes[other].input_count != join->predecessor_count)
                continue;
            for (size_t i = 0; i < join->predecessor_count; i++)
                if (p->graph->blocks[join->predecessors[i]].reachable &&
                    ast_uses_parameter(
                        p, xdc_ast_value_on_edge(&p->ast, &p->flow, flow_block(p, join->predecessors[i]), flow_block(p, phi->block), p->graph->nodes[other].inputs[i]),
                        parameter, 0))
                    return XDC_IR_NONE;
        }
    }
    if (parameter == XDC_IR_NONE || p->graph->nodes[parameter].type.bits != p->locals[id].bits) return XDC_IR_NONE;
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->coalesced[i] == parameter) return XDC_IR_NONE;
    if (parameter_in_slot(p, parameter)) return XDC_IR_NONE;
    unsigned char *after = calloc(p->graph->block_count, 1);
    if (!after) return XDC_IR_NONE;
    after[phi->block] = 1;
    for (bool grown = true; grown;) {
        grown = false;
        for (size_t b = 0; b < p->graph->block_count; b++)
            for (unsigned e = 0; after[b] && e < p->graph->blocks[b].successor_count; e++)
                if (!after[p->graph->blocks[b].successors[e]]) after[p->graph->blocks[b].successors[e]] = 1, grown = true;
    }
    const bool read = parameter_read_after(p, id, parameter, after);
    free(after);
    return read ? XDC_IR_NONE : parameter;
}
/* DISPLAY: Ghidra merges a register copy of a stack parameter with it when
 * a two-arm MULTIEQUAL is that copy's only use: the PHI is the formal (`y =
 * 0x1e;` on the other arm). The copy must be the formal's only access in the
 * function (its incoming value, never stored), read whole at offset 0. */
static bool ast_reads_node(const source_printer *p, xdc_ast_id id, xdc_ir_id node, size_t *work, unsigned depth)
{
    if (id >= p->ast.count || depth > 512 || !*work) return true;
    --*work;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_AST_LEAF || e->op == XDC_IR_LOAD) {
        if (e->source < p->graph->node_count && xdc_ir_resolve(p->graph, e->source) == node) return true;
        if (e->op == XDC_AST_LEAF) return false;
    }
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_reads_node(p, e->inputs[i], node, work, depth + 1)) return true;
    return false;
}
/* Whether anything printed at or after the merge still reads the value: the
 * reads inside a larger expression are not separate variables. */
static bool read_after_merge(source_printer *p, xdc_ir_id id, xdc_ir_id value)
{
    const xdc_ir_graph *g = p->graph;
    const uint32_t join = g->nodes[id].block, saved = p->block;
    size_t work = 200000;
    unsigned char *seen = calloc(g->block_count, 1);
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    bool found = true;
    size_t head = 0, tail = 0;
    if (!seen || !queue) goto done;
    seen[join] = 1;
    queue[tail++] = join;
    for (size_t i = 0; i < g->node_count; i++)
        if (i != id && g->nodes[i].op == XDC_IR_PHI && g->nodes[i].block == join && p->needed[i])
            for (size_t k = 0; k < g->nodes[i].input_count; k++)
                if (ast_reads_node(p, value_ast(p, g->nodes[i].inputs[k]), value, &work, 0)) goto done;
    while (head < tail) {
        const uint32_t b = queue[head++];
        const xdc_ir_block *block = g->blocks + b;
        p->block = b;
        if (block->condition != XDC_IR_NONE && ast_reads_node(p, value_ast(p, block->condition), value, &work, 0)) goto done;
        if (block->result != XDC_IR_NONE && ast_reads_node(p, value_ast(p, block->result), value, &work, 0)) goto done;
        for (size_t n = 0; n < g->node_count; n++) {
            const xdc_ir_node *node = g->nodes + n;
            if (node->block == b && (xdc_ir_id)n != value && p->materialized[n] && node->op != XDC_IR_PHI && node->op != XDC_IR_LOAD && !private_store(p, n) && node->input_count &&
                g->nodes[node->inputs[0]].type.kind != XDC_IR_MEMORY && ast_reads_node(p, named_definition(p, (xdc_ir_id)n), value, &work, 0))
                goto done;
            if (node->block != b || (node->op != XDC_IR_LOAD && node->op != XDC_IR_STORE && node->op != XDC_IR_CALL && !fp_operation(node->op))) continue;
            for (size_t i = 1; i < node->input_count; i++)
                if (ast_reads_node(p, value_ast(p, node->inputs[i]), value, &work, 0)) goto done;
        }
        for (unsigned e = 0; e < block->successor_count; e++) {
            const uint32_t next = block->successors[e];
            for (size_t v = 0; next != join && v < g->variable_count; v++) {
                const xdc_ir_id phi = g->blocks[next].entry[v];
                if (phi >= g->node_count || !p->needed[phi] || g->nodes[phi].op != XDC_IR_PHI) continue;
                for (size_t i = 0; i < g->nodes[phi].input_count; i++)
                    if (ast_reads_node(p, value_ast(p, g->nodes[phi].inputs[i]), value, &work, 0)) goto done;
            }
            if (!seen[next]) {
                seen[next] = 1;
                queue[tail++] = next;
            }
        }
    }
    found = false;
done:
    p->block = saved;
    free(seen);
    free(queue);
    return found;
}
static xdc_ir_id coalescing_formal(source_printer *p, xdc_ir_id id, size_t *formal)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *phi = g->nodes + id;
    if (!display(p) || !p->acyclic || !p->options->stack_parameter_count || p->extra_phis || named_value(p, id, NULL) || phi->type.kind != XDC_IR_INTEGER)
        return XDC_IR_NONE;
    xdc_flow_select select;
    if (!xdc_flow_phi_select(&p->flow, id, &select)) return XDC_IR_NONE;
    xdc_ir_id load = XDC_IR_NONE;
    size_t object = SIZE_MAX;
    for (size_t i = 0; i < phi->input_count; i++) {
        xdc_ir_id source = xdc_ir_resolve(g, phi->inputs[i]);
        if (source >= g->node_count || g->nodes[source].op != XDC_IR_LOAD) continue;
        uint64_t delta;
        size_t local = local_address(p, value_ast(p, g->nodes[source].inputs[1]), &delta);
        bool stack_formal = false;
        for (size_t k = 0; local != SIZE_MAX && k < p->options->stack_parameter_count; k++)
            if (p->options->stack_parameters[k] == local) stack_formal = true;
        if (!stack_formal || delta || p->options->local_objects[local].size * 8 != g->nodes[source].type.bits || g->nodes[source].type.bits != phi->type.bits) continue;
        /* The bits of a merge are no value of a formal declared floating. */
        const xdc_type_node *declared = p->options->exact_negation && p->options->local_objects[local].type != XDC_TYPE_NONE ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->local_objects[local].type)) : NULL;
        if (declared && declared->kind == XDC_TYPE_FLOAT) continue;
        if (load != XDC_IR_NONE) return XDC_IR_NONE;
        load = source;
        object = local;
    }
    if (load == XDC_IR_NONE) return XDC_IR_NONE;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)i) != i) continue;
        if ((n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) && i != load) {
            uint64_t delta;
            if (local_address(p, value_ast(p, n->inputs[1]), &delta) == object) return XDC_IR_NONE;
        }
        if (i == id) continue;
        for (size_t k = 0; k < n->input_count; k++)
            if (xdc_ir_resolve(g, n->inputs[k]) == load && (p->needed[i] || n->op == XDC_IR_PHI)) return XDC_IR_NONE;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && ((g->blocks[b].condition != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].condition) == load) ||
                                       (g->blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].result) == load)))
            return XDC_IR_NONE;
    for (size_t i = 0; i < g->node_count; i++)
        if (p->coalesced[i] == load) return XDC_IR_NONE;
    if (read_after_merge(p, id, load)) return XDC_IR_NONE;
    *formal = object;
    return load;
}
static bool phi_uses(source_printer *p, xdc_ast_id ast, const uint32_t *index, unsigned char *uses, size_t *work, unsigned depth)
{
    if (!*work || depth > 512 || ast >= p->ast.count) return false;
    --*work;
    xdc_ast_expression e = p->ast.expressions[ast];
    if (e.op == XDC_AST_LEAF) {
        if (index[e.source] != XDC_IR_NONE) uses[index[e.source]] = 1;
        return true;
    }
    /* A materialized load uses its address at its own statement, not again at
     * every scalar use of the loaded value. */
    if (e.op == XDC_IR_LOAD && !p->inline_load[e.source]) return true;
    for (unsigned i = 0; i < e.input_count; i++)
        if (!phi_uses(p, e.inputs[i], index, uses, work, depth + 1)) return false;
    return true;
}
/* SSA phis of the same machine variable, or connected by an exact value copy,
 * may share a source variable only if
 * neither value remains live when the other is defined. Uses are obtained
 * from the actual expression DAG, including edge operands before parallel
 * copies. Backward liveness stops at the phi's own definition; this also
 * distinguishes iterations and keeps mutually dependent swaps separate. */
/* Position order inside one activation: a strictly dominating block runs
 * first; within one block (one instruction) node order is program order. */
static bool runs_before(const xdc_ir_graph *g, xdc_ir_id a, xdc_ir_id b)
{
    uint32_t ba = g->nodes[a].block, bb = g->nodes[b].block;
    if (ba == bb) return a < b;
    return ba != XDC_IR_NONE && bb != XDC_IR_NONE && xdc_ir_dominates(g, ba, bb);
}
/* Whether node lies in the pure expression tree computing root. */
static bool in_expression(const xdc_ir_graph *g, xdc_ir_id root, xdc_ir_id node, unsigned depth)
{
    root = xdc_ir_resolve(g, root);
    if (root == node) return true;
    if (depth > 16 || root >= g->node_count) return false;
    const xdc_ir_node *n = g->nodes + root;
    if (n->op == XDC_IR_PHI || n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL || n->type.kind == XDC_IR_MEMORY) return false;
    for (size_t i = 0; i < n->input_count; i++)
        if (in_expression(g, n->inputs[i], node, depth + 1)) return true;
    return false;
}
/* Every consumer of value (through pure arithmetic) observes it before
 * `update` is computed, and no other phi reads it. */
static bool load_used(const source_printer *, xdc_ir_id);
static bool consumed_before(const source_printer *p, xdc_ir_id value, xdc_ir_id update, xdc_ir_id phi, unsigned char *seen, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 64) return false;
    if (seen[value]) return true;
    seen[value] = 1;
    for (size_t u, r = 0; next_reader(p, value, &r, &u);) {
        const xdc_ir_node *m = g->nodes + u;
        if (m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || u == update) continue;
        /* A part of the new value reads the old one before the update, but the
         * same part printed again in a later statement would read the new one:
         * its other consumers are followed like any other. */
        /* Trivial phis are aliases: their readers are visited directly. */
        if (m->op == XDC_IR_PHI) {
            if ((u == phi && depth == 0) || xdc_ir_resolve(g, (xdc_ir_id)u) != u || !load_used(p, (xdc_ir_id)u)) continue;
            return false;
        }
        if (m->op == XDC_IR_LOAD || m->op == XDC_IR_STORE || m->op == XDC_IR_CALL || fp_operation(m->op) || (p->materialized && p->materialized[u])) {
            if (!runs_before(g, (xdc_ir_id)u, update)) return false;
            /* A read spelled where its value is used reads there. */
            if (m->op == XDC_IR_LOAD && p->inline_load && p->inline_load[u] && !consumed_before(p, (xdc_ir_id)u, update, phi, seen, depth + 1)) return false;
            continue;
        }
        if (m->type.kind == XDC_IR_MEMORY || !consumed_before(p, (xdc_ir_id)u, update, phi, seen, depth + 1)) return false;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            const xdc_ir_block *block = g->blocks + b;
            const bool condition = block->condition != XDC_IR_NONE && xdc_ir_resolve(g, block->condition) == value;
            const bool result = block->result != XDC_IR_NONE && xdc_ir_resolve(g, block->result) == value;
            if ((condition || result) && (b == g->nodes[update].block || !xdc_ir_dominates(g, (uint32_t)b, g->nodes[update].block))) return false;
            /* A two-arm phi can print as a conditional expression at a
             * later use, including a parallel copy on the backedge. The
             * condition then reads its operands there as well. Follow
             * all possible such joins before moving the update earlier. */
            if (condition)
                for (uint32_t j = 1; j < g->block_count; j++) {
                    if (!g->blocks[j].reachable || g->blocks[j].immediate_dominator != b || g->blocks[j].predecessor_count != 2) continue;
                    for (size_t q = p->phi_begin[j]; q < p->phi_begin[j + 1]; q++) {
                        const xdc_ir_id id = p->phis[q];
                        if (g->nodes[id].type.kind == XDC_IR_MEMORY || xdc_ir_resolve(g, id) != id) continue;
                        if (!consumed_before(p, id, update, phi, seen, depth + 1)) return false;
                    }
                }
        }
    return true;
}
/* Whether a read spelled at its value's use would follow a merged update of a
 * variable its address reads. */
static bool read_crosses_update(const source_printer *p, xdc_ir_id load)
{
    const xdc_ir_graph *g = p->graph;
    for (size_t u = 0; p->merged && u < g->node_count; u++) {
        const xdc_ir_id phi = p->merged[u];
        if (phi == XDC_IR_NONE || !in_expression(g, g->nodes[load].inputs[1], phi, 0)) continue;
        unsigned char *seen = calloc(g->node_count, 1);
        const bool before = seen && consumed_before(p, load, (xdc_ir_id)u, phi, seen, 0);
        free(seen);
        if (!before) return true;
    }
    return false;
}
/* Whether value reaches an effect or a branch condition through pure
 * arithmetic, ignoring phis and the given register carrier. */
static bool observed_value(const source_printer *p, xdc_ir_id value, xdc_ir_id carrier, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 12) return false;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && g->blocks[b].condition != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].condition) == value) return true;
    for (size_t u, r = 0; next_reader(p, value, &r, &u);) {
        const xdc_ir_node *m = g->nodes + u;
        (void)carrier;
        if (m->op == XDC_IR_PHI || m->block == XDC_IR_NONE || !g->blocks[m->block].reachable) continue;
        if (m->op == XDC_IR_LOAD || m->op == XDC_IR_STORE || m->op == XDC_IR_CALL || fp_operation(m->op)) return true;
        if (m->type.kind != XDC_IR_MEMORY && observed_value(p, (xdc_ir_id)u, carrier, depth + 1)) return true;
    }
    return false;
}
/* Ghidra keeps a loop variable in one storage: an update that is also used
 * inside the body is assigned to the variable where it is computed
 * (i = i + 1; g = i * 100;). Requires every read of the old value first. */
static bool merge_latch_updates(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    bool any = false;
    if (!display(p) || p->options->value_binding_count) return false;
    for (size_t l = 0; l < p->loops.loop_count; l++) {
        const xdc_loop *loop = p->loops.loops + l;
        if (loop->backedge_count != 1) continue;
        uint32_t header = loop->header, latch = loop->backedges[0].from;
        const xdc_ir_block *hb = g->blocks + header;
        size_t incoming = SIZE_MAX;
        for (size_t i = 0; i < hb->predecessor_count; i++)
            if (hb->predecessors[i] == latch) incoming = i + (header == 0);
        if (incoming == SIZE_MAX) continue;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *phi = g->nodes + i;
            if (phi->op != XDC_IR_PHI || phi->block != header || phi->type.kind != XDC_IR_INTEGER || incoming >= phi->input_count) continue;
            xdc_ir_id update = xdc_ir_resolve(g, phi->inputs[incoming]);
            if (update >= g->node_count) continue;
            /* Look through the x86 32-to-64-bit register-write extension. */
            if (g->nodes[update].op == XDC_IR_ZEXT && g->nodes[update].type.bits == 64 && g->nodes[xdc_ir_resolve(g, g->nodes[update].inputs[0])].type.bits == 32)
                update = xdc_ir_resolve(g, g->nodes[update].inputs[0]);
            const xdc_ir_node *v = g->nodes + update;
            if (v->op == XDC_IR_PHI || v->op == XDC_IR_CONSTANT || v->op == XDC_IR_LOAD || v->op == XDC_IR_CALL || v->op == XDC_IR_STORE || fp_operation(v->op) ||
                !v->input_count || v->block == XDC_IR_NONE || !xdc_loops_contains(&p->loops, (uint32_t)l, v->block) ||
                (v->type.bits != phi->type.bits && !(phi->type.bits == 64 && v->type.bits == 32)) || v->type.kind != XDC_IR_INTEGER || p->merged[update] != XDC_IR_NONE)
                continue;
            /* An update inside an inner loop runs again before the header does:
             * the variable would be overwritten while its old value is still
             * read there (hi in a binary search, kept while lo moves). C modes
             * only, so that the others print as before. */
            bool inner = false;
            for (size_t k = 0; (g->address16 || p->options->exact_negation) && k < p->loops.loop_count; k++)
                if (k != l && p->loops.loops[k].header != header && xdc_loops_contains(&p->loops, (uint32_t)k, v->block) &&
                    xdc_loops_contains(&p->loops, (uint32_t)l, p->loops.loops[k].header))
                    inner = true;
            if (inner) continue;
            /* The loop variable itself must be read outside its update. */
            bool read = false;
            for (size_t u, r = 0; !read && next_reader(p, (xdc_ir_id)i, &r, &u);) {
                const xdc_ir_node *m = g->nodes + u;
                if (u == i || m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || in_expression(g, update, (xdc_ir_id)u, 0)) continue;
                if (m->op == XDC_IR_PHI && xdc_ir_resolve(g, (xdc_ir_id)u) != u) continue;
                /* A partial register write keeps the old upper bits; that alone observes nothing. */
                for (size_t k = m->op == XDC_IR_INSERT ? 1 : 0; k < m->input_count; k++)
                    if (xdc_ir_resolve(g, m->inputs[k]) == (xdc_ir_id)i) read = true;
            }
            for (size_t b = 0; b < g->block_count && !read; b++)
                if (g->blocks[b].reachable && g->blocks[b].condition != XDC_IR_NONE && in_expression(g, g->blocks[b].condition, (xdc_ir_id)i, 0)) read = true;
            if (!read) continue;
            /* A register that merely carries the update round the loop is not
             * the variable: only a phi some effect depends on is one. */
            if (xdc_ir_resolve(g, (xdc_ir_id)i) != i || !load_used(p, (xdc_ir_id)i)) continue;
            /* The update must also be observed elsewhere in the body. */
            bool other = observed_value(p, update, xdc_ir_resolve(g, phi->inputs[incoming]), 0);
            if (!other) continue;
            /* A narrow write into a wider register is not an update of it. */
            if (v->op == XDC_IR_INSERT) continue;
            /* A conditional move is two statements: the first would already
             * overwrite what the second reads. */
            if (conditional_select(p, update)) continue;
            unsigned char *seen = calloc(g->node_count, 1);
            bool consumed = seen && consumed_before(p, (xdc_ir_id)i, update, (xdc_ir_id)i, seen, 0);
            free(seen);
            if (!consumed) continue;
            p->merged[update] = (xdc_ir_id)i;
            p->materialized[update] = 1;
            any = true;
        }
    }
    return any;
}
/* DISPLAY (Ghidra): a pure value computed from a parameter before a loop
 * and read inside it, where a loop header PHI is entered with that same
 * parameter and redefined in the loop, is its own variable. The parameter's
 * storage then holds the loop variable; the old value is not live there. */
/* Ghidra's implied-cover rule (ActionMarkImplied): an implied expression may
 * not extend over a write to storage it reads. A memory read whose single-use
 * pure chain is consumed past the next write or call in its block becomes one
 * variable at the last operation before that write (`param_2 = glob1.a +
 * param_2;`), with the read inside it, rather than a variable for the read
 * alone. Dead condition-code users are ignored. */
static bool implied_cover_values(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    bool any = false;
    if (g->node_count > 200000) return false;
    /* Live values: reached from effects, conditions and results (carrier
     * COPYs are transparent), so unconsumed condition codes drop out. */
    uint32_t *uses = calloc(g->node_count, sizeof(*uses));
    int32_t *position = malloc(g->block_count * sizeof(*position));
    xdc_ir_id *work = malloc(g->node_count * sizeof(*work));
    size_t tail = 0;
    if (!uses || !position || !work) {
        free(uses);
        free(position);
        free(work);
        return false;
    }
#define COVER_MARK(x)                          \
    do {                                       \
        xdc_ir_id m_ = xdc_ir_resolve(g, (x)); \
        if (m_ < g->node_count && !uses[m_]) { \
            uses[m_] = 1;                      \
            work[tail++] = m_;                 \
        }                                      \
    } while (0)
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block < g->block_count && g->blocks[n->block].reachable && !private_store(p, i) && (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL))
            COVER_MARK((xdc_ir_id)i);
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].condition != XDC_IR_NONE) COVER_MARK(g->blocks[b].condition);
            if (g->blocks[b].result != XDC_IR_NONE) COVER_MARK(g->blocks[b].result);
        }
    while (tail) {
        const xdc_ir_node *n = g->nodes + work[--tail];
        for (size_t a = 0; a < n->input_count; a++) COVER_MARK(n->inputs[a]);
    }
#undef COVER_MARK
    free(work);
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || n->block >= g->block_count || !g->blocks[n->block].reachable || (n->effects & XDC_IR_EFFECT_VOLATILE) ||
            n->type.kind != XDC_IR_INTEGER || p->materialized[i] || named_value(p, (xdc_ir_id)i, NULL) || xdc_ir_resolve(g, (xdc_ir_id)i) != i)
            continue;
        /* The straight-line block chain from the read (order = chain index, node id). */
        for (size_t b = 0; b < g->block_count; b++) position[b] = -1;
        uint32_t block = n->block;
        int32_t length = 0;
        for (;;) {
            position[block] = length++;
            const xdc_ir_block *b = g->blocks + block;
            if (length >= 4096 || b->terminator != XDC_IR_JUMP || b->successor_count != 1) break;
            uint32_t next = b->successors[0];
            if (next >= g->block_count || g->blocks[next].predecessor_count != 1 || position[next] >= 0) break;
            block = next;
        }
#define COVER_BEFORE(x, y) (position[g->nodes[x].block] < position[g->nodes[y].block] || (position[g->nodes[x].block] == position[g->nodes[y].block] && (x) < (y)))
        size_t clobber = SIZE_MAX;
        for (size_t k = 0; k < g->node_count; k++) {
            const xdc_ir_node *m = g->nodes + k;
            if (m->block >= g->block_count || position[m->block] < 0 || private_store(p, k) || (m->op != XDC_IR_STORE && m->op != XDC_IR_CALL) || !COVER_BEFORE(i, k))
                continue;
            if (clobber == SIZE_MAX || COVER_BEFORE(k, clobber)) clobber = k;
        }
        if (clobber == SIZE_MAX) continue;
        xdc_ir_id v = (xdc_ir_id)i, top = (xdc_ir_id)i;
        for (unsigned steps = 0; steps < 16; steps++) {
            xdc_ir_id next = XDC_IR_NONE;
            size_t live = 0;
            for (size_t q, r = 0; next_reader(p, v, &r, &q);) {
                const xdc_ir_node *u = g->nodes + q;
                if (u->block >= g->block_count || !g->blocks[u->block].reachable || private_store(p, q) || xdc_ir_resolve(g, (xdc_ir_id)q) != q || !uses[q]) continue;
                live++;
                next = (xdc_ir_id)q;
            }
            bool block_use = false;
            for (size_t b = 0; b < g->block_count; b++)
                if (g->blocks[b].reachable && ((g->blocks[b].condition != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].condition) == v) ||
                                               (g->blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].result) == v)))
                    block_use = true;
            if (live != 1 || block_use) break;
            const xdc_ir_node *u = g->nodes + next;
            if (u->block >= g->block_count || position[u->block] < 0 || !COVER_BEFORE(next, clobber) || u->type.kind != XDC_IR_INTEGER || p->materialized[next]) break;
            /* Register-width carriers (zero/sign extension, truncation) pass the value on. */
            bool carrier = (u->op == XDC_IR_ZEXT || u->op == XDC_IR_SEXT || u->op == XDC_IR_TRUNC) && u->input_count == 1;
            bool arithmetic = u->input_count == 2 && u->type.bits == g->nodes[i].type.bits &&
                              (u->op == XDC_IR_ADD || u->op == XDC_IR_SUB || u->op == XDC_IR_MUL || u->op == XDC_IR_AND || u->op == XDC_IR_OR || u->op == XDC_IR_XOR);
            if (!carrier && !arithmetic) break;
            v = next;
            if (arithmetic) top = next;
        }
        if (top == i) continue;
        v = top;
        /* Every consumer of the chain top (through carriers) lies past the write. */
        bool past = true;
        xdc_ir_id pending[32];
        size_t count = 0;
        pending[count++] = v;
        while (past && count) {
            xdc_ir_id w = pending[--count];
            for (size_t q, r = 0; past && next_reader(p, w, &r, &q);) {
                const xdc_ir_node *u = g->nodes + q;
                if (u->block >= g->block_count || !g->blocks[u->block].reachable || private_store(p, q) || xdc_ir_resolve(g, (xdc_ir_id)q) != q || !uses[q]) continue;
                /* Outside the chain runs after all of it. The write that
                 * consumes the value itself is not between. */
                if (position[u->block] < 0 || (q != clobber && COVER_BEFORE(clobber, q))) continue;
                if ((u->op == XDC_IR_ZEXT || u->op == XDC_IR_SEXT || u->op == XDC_IR_TRUNC) && u->input_count == 1 && count < 32) pending[count++] = (xdc_ir_id)q;
                else past = false;
            }
        }
#undef COVER_BEFORE
        if (!past) continue;
        {
            /* v is printed where it is computed: past a merged update of the
             * address it would read the next element. */
            bool crosses = false;
            for (size_t u = 0; p->merged && u < g->node_count && !crosses; u++)
                crosses = p->merged[u] != XDC_IR_NONE && in_expression(g, n->inputs[1], p->merged[u], 0) && !runs_before(g, (xdc_ir_id)v, (xdc_ir_id)u);
            if (crosses) continue;
        }
        p->explicit_value[v] = 1;
        p->materialized[v] = 1;
        p->locals[v] = g->nodes[v].type;
        p->inline_load[i] = 1;
        any = true;
    }
    free(uses);
    free(position);
    return any;
}
/* Ghidra heritages a global as one variable: reads of it at the end of every
 * arm of a join (each after a call or write there) are the variable's merged
 * value, read once at the join (`return glob1.a + 7;`). A PHI qualifies when
 * every input is a non-volatile read of the same constant address, used only
 * by that PHI, and no write or call follows the read on its incoming edge
 * (the edge's memory state is the read's). */
static bool phi_rereads(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    p->phi_rereads = malloc(g->node_count * sizeof(*p->phi_rereads));
    if (!p->phi_rereads) return false;
    for (size_t i = 0; i < g->node_count; i++) p->phi_rereads[i] = XDC_IR_NONE;
    if (p->options->value_binding_count) return true;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *phi = g->nodes + i;
        if (phi->op != XDC_IR_PHI || phi->type.kind != XDC_IR_INTEGER || phi->block >= g->block_count || !phi->block || !g->blocks[phi->block].reachable ||
            xdc_ir_resolve(g, (xdc_ir_id)i) != i)
            continue;
        const xdc_ir_block *join = g->blocks + phi->block;
        if (phi->input_count != join->predecessor_count || phi->input_count < 2) continue;
        xdc_ir_id first = XDC_IR_NONE, first_value = XDC_IR_NONE;
        uint64_t address = 0;
        bool valid = true;
        xdc_ir_op carrier = XDC_IR_LOAD;
        for (size_t k = 0; valid && k < phi->input_count; k++) {
            xdc_ir_id value = xdc_ir_resolve(g, phi->inputs[k]), in = value;
            /* A register-width extension of the read carries it (one kind for all inputs). */
            if (value < g->node_count && (g->nodes[value].op == XDC_IR_ZEXT || g->nodes[value].op == XDC_IR_SEXT) && g->nodes[value].input_count == 1)
                in = xdc_ir_resolve(g, g->nodes[value].inputs[0]);
            xdc_ir_op kind = value < g->node_count && value != in ? g->nodes[value].op : XDC_IR_LOAD;
            if (k == 0) carrier = kind;
            else if (kind != carrier) {
                valid = false;
                break;
            }
            if (value != in && (value >= g->node_count || g->nodes[value].type.bits != phi->type.bits || p->materialized[value])) {
                valid = false;
                break;
            }
            const xdc_ir_node *load = in < g->node_count ? g->nodes + in : NULL;
            if (!load || load->op != XDC_IR_LOAD || (load->effects & XDC_IR_EFFECT_VOLATILE) || (value == in && load->type.bits != phi->type.bits) ||
                load->type.kind != XDC_IR_INTEGER || load->block >= g->block_count || !g->blocks[load->block].reachable || p->materialized[in]) {
                valid = false;
                break;
            }
            const xdc_ir_node *where = g->nodes + xdc_ir_resolve(g, load->inputs[1]);
            uint64_t at = where->op == XDC_IR_CONSTANT ? where->immediate : where->facts.value;
            if (!(where->op == XDC_IR_CONSTANT || (where->facts_reached && xdc_pc_bits_constant(where->facts)))) {
                valid = false;
                break;
            }
            if (first == XDC_IR_NONE) {
                first = in;
                first_value = value;
                address = at;
            } else if (at != address) {
                valid = false;
                break;
            }
            /* The incoming edge leaves with the read's memory state. */
            uint32_t pred = join->predecessors[k];
            bool same = false;
            xdc_ir_id token = xdc_ir_resolve(g, load->inputs[0]);
            for (size_t v = 0; v < g->variable_count; v++)
                if (!g->variable_bits[v] && xdc_ir_resolve(g, g->blocks[pred].output[v]) == token) same = true;
            if (!same) valid = false;
            /* The read (and its carrier) has no consumer but this PHI (carrier COPYs aside). */
            for (size_t q = 0; valid && q < g->node_count; q++) {
                const xdc_ir_node *u = g->nodes + q;
                if (q == i || q == value || u->block >= g->block_count || !g->blocks[u->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)q) != q) continue;
                for (size_t a = 0; a < u->input_count; a++)
                    if (xdc_ir_resolve(g, u->inputs[a]) == in || xdc_ir_resolve(g, u->inputs[a]) == value) valid = false;
            }
            for (size_t b = 0; valid && b < g->block_count; b++)
                if (g->blocks[b].reachable &&
                    ((g->blocks[b].condition != XDC_IR_NONE && (xdc_ir_resolve(g, g->blocks[b].condition) == in || xdc_ir_resolve(g, g->blocks[b].condition) == value)) ||
                     (g->blocks[b].result != XDC_IR_NONE && (xdc_ir_resolve(g, g->blocks[b].result) == in || xdc_ir_resolve(g, g->blocks[b].result) == value))))
                    valid = false;
        }
        if (!valid || first == XDC_IR_NONE) continue;
        /* Every input read is replaced by the join read (none is a statement). */
        p->phi_rereads[i] = first_value;
        for (size_t k = 0; k < phi->input_count; k++) {
            xdc_ir_id value = xdc_ir_resolve(g, phi->inputs[k]);
            if (g->nodes[value].op != XDC_IR_LOAD) value = xdc_ir_resolve(g, g->nodes[value].inputs[0]);
            p->inline_load[value] = 1;
        }
    }
    return true;
}
/* An apparent large expression can already be small after normalization.
 * Count the expanded tree, stopping as soon as the threshold is reached. */
static bool small_expression(const xdc_ast *ast, xdc_ast_id id, unsigned *room)
{
    if (id >= ast->count || !*room) return false;
    --*room;
    const xdc_ast_expression *e = ast->expressions + id;
    for (unsigned i = 0; i < e->input_count; i++)
        if (!small_expression(ast, e->inputs[i], room)) return false;
    return true;
}
/* A large expression read more than once becomes a variable: written out at
 * each use, a chain of such values (an unrolled checksum loop) doubles with
 * every step. */
static bool repeated_values(source_printer *p)
{
    /* stale 1: reads a loop variable that is updated in place, which may no
     * longer hold that value where this one would be written. 2: an address in
     * this frame, which accesses must keep in sight to find their object. */
    enum { REPEATED_SIZE = 24 };
    xdc_ast normalized = {0};
    const xdc_ir_graph *g = p->graph;
    uint32_t *size = calloc(g->node_count + 1, sizeof(*size)), *uses = calloc(g->node_count + 1, sizeof(*uses));
    unsigned char *stale = calloc(g->node_count + 1, 1);
    bool any = false;
    if (size && uses && stale) {
        for (size_t u = 0; u < g->node_count; u++)
            if (p->merged[u] != XDC_IR_NONE) stale[p->merged[u]] = 1;
        for (size_t i = 0; i < g->node_count; i++)
            if (g->nodes[i].op == XDC_IR_STACK_ADDRESS) stale[i] |= 2;
        for (bool changed = true; changed;) {
            changed = false;
            for (size_t i = 0; i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL || n->type.kind == XDC_IR_MEMORY) continue;
                unsigned char reached = stale[i];
                for (size_t a = 0; a < n->input_count; a++) reached |= stale[xdc_ir_resolve(g, n->inputs[a])] & (n->op == XDC_IR_PHI ? 2 : 3);
                changed = changed || reached != stale[i];
                stale[i] = reached;
            }
        }
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->block >= g->block_count || !g->blocks[n->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)i) != i || private_store(p, i)) continue;
            for (size_t a = 0; a < n->input_count; a++) {
                const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[a]);
                if (in < g->node_count && uses[in] < 1000) uses[in]++;
            }
        }
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            uint64_t total = 1;
            size[i] = 1;
            if (n->block >= g->block_count || !g->blocks[n->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)i) != i || p->materialized[i]) continue;
            switch (n->op) {
                case XDC_IR_ADD: case XDC_IR_SUB: case XDC_IR_MUL: case XDC_IR_AND: case XDC_IR_OR: case XDC_IR_XOR: case XDC_IR_SHL: case XDC_IR_LSHR:
                case XDC_IR_ASHR: case XDC_IR_ZEXT: case XDC_IR_SEXT: case XDC_IR_TRUNC: case XDC_IR_EXTRACT: case XDC_IR_INSERT: case XDC_IR_SELECT:
                case XDC_IR_EQ: case XDC_IR_NE: case XDC_IR_ULT: case XDC_IR_ULE: case XDC_IR_SLT: case XDC_IR_SLE: case XDC_IR_COPY: break;
                default: continue;
            }
            for (size_t a = 0; a < n->input_count; a++) {
                const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[a]);
                total += in < g->node_count && size[in] ? size[in] : 1;
            }
            size[i] = total > 1000000 ? 1000000 : (uint32_t)total;
            if (size[i] < REPEATED_SIZE || uses[i] < 2 || n->type.kind != XDC_IR_INTEGER || (n->type.bits != 8 && n->type.bits != 16 && n->type.bits != 32 && n->type.bits != 64) ||
                n->facts.defined != xdc_pc_width_mask(n->type.bits))
                continue;
            if (stale[i]) continue;
            /* A reciprocal multiply and its corrections can turn into a
             * short quotient. Naming it here would split x - (x/d)*d
             * before the display can recover x % d. Keep this scratch AST
             * separate from the later pass that binds explicit values. */
            if (!normalized.graph && xdc_ast_init(&normalized, g, 100000)) normalized.preserve_scalar_phis = true;
            unsigned room = REPEATED_SIZE - 1;
            if (!normalized.error && small_expression(&normalized, xdc_ast_value(&normalized, (xdc_ir_id)i), &room)) {
                size[i] = REPEATED_SIZE - 1 - room;
                continue;
            }
            p->explicit_value[i] = 1;
            p->materialized[i] = 1;
            p->locals[i] = n->type;
            size[i] = 1;
            any = true;
        }
    }
    xdc_ast_free(&normalized);
    free(size);
    free(uses);
    free(stale);
    return any;
}
static bool explicit_values(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    bool any = false;
    for (size_t l = 0; l < p->loops.loop_count; l++) {
        const xdc_loop *loop = p->loops.loops + l;
        const xdc_ir_block *header = g->blocks + loop->header;
        if (loop->header >= g->block_count || !loop->header) continue;
        for (size_t v = 0; v < g->variable_count; v++) {
            xdc_ir_id phi = header->entry[v];
            if (phi >= g->node_count || g->nodes[phi].op != XDC_IR_PHI || g->nodes[phi].block != loop->header || g->nodes[phi].input_count != header->predecessor_count)
                continue;
            xdc_ir_id parameter = XDC_IR_NONE;
            bool redefined = false, entered = true;
            for (size_t k = 0; k < header->predecessor_count; k++) {
                xdc_ir_id in = xdc_ir_resolve(g, g->nodes[phi].inputs[k]);
                if (xdc_loops_contains(&p->loops, (uint32_t)l, header->predecessors[k])) {
                    /* The loop updates this variable from itself (an induction). */
                    const xdc_ir_node *update = g->nodes + in;
                    if (in != phi && (update->op == XDC_IR_ADD || update->op == XDC_IR_SUB) && update->input_count == 2 &&
                        (xdc_ir_resolve(g, update->inputs[0]) == phi || xdc_ir_resolve(g, update->inputs[1]) == phi))
                        redefined = true;
                    continue;
                }
                if (g->nodes[in].op != XDC_IR_PARAMETER || (parameter != XDC_IR_NONE && parameter != in)) entered = false;
                parameter = in;
            }
            if (!entered || !redefined || parameter == XDC_IR_NONE) continue;
            for (size_t i = 0; i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->block >= g->block_count || !g->blocks[n->block].reachable || xdc_loops_contains(&p->loops, (uint32_t)l, n->block) ||
                    n->type.kind != XDC_IR_INTEGER || n->type.bits < 8 || n->input_count != 2 || p->explicit_value[i] ||
                    (n->op != XDC_IR_ADD && n->op != XDC_IR_SUB && n->op != XDC_IR_MUL && n->op != XDC_IR_AND && n->op != XDC_IR_OR && n->op != XDC_IR_XOR &&
                     n->op != XDC_IR_SHL && n->op != XDC_IR_LSHR))
                    continue;
                if (xdc_ir_resolve(g, n->inputs[0]) != parameter && xdc_ir_resolve(g, n->inputs[1]) != parameter) continue;
                bool inside = false;
                for (size_t u, r = 0; !inside && next_reader(p, (xdc_ir_id)i, &r, &u);) {
                    const xdc_ir_node *m = g->nodes + u;
                    if (m->block < g->block_count && xdc_loops_contains(&p->loops, (uint32_t)l, m->block)) inside = true;
                }
                for (size_t b = 0; !inside && b < loop->member_count; b++) {
                    const xdc_ir_block *block = g->blocks + loop->members[b];
                    if (block->condition != XDC_IR_NONE && xdc_ir_resolve(g, block->condition) == i) inside = true;
                }
                if (!inside) continue;
                p->explicit_value[i] = 1;
                p->materialized[i] = 1;
                any = true;
                p->locals[i] = n->type;
                /* A whole-element offset from a typed pointer stays that pointer. */
                const xdc_ir_type pt = g->nodes[parameter].type;
                xdc_ir_id other = xdc_ir_resolve(g, n->inputs[xdc_ir_resolve(g, n->inputs[0]) == parameter]);
                if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && pt.kind == XDC_IR_POINTER && pt.pointee_bits >= 8 && pt.bits == n->type.bits &&
                    g->nodes[other].op == XDC_IR_CONSTANT && !((g->nodes[other].immediate * 8) % pt.pointee_bits))
                    p->locals[i] = pt;
            }
        }
    }
    /* A pure arithmetic value of a variable read on several separate paths
     * below its definition (for example every switch case) is one variable
     * there, not an expression re-specialized per path. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block >= g->block_count || !g->blocks[n->block].reachable || p->explicit_value[i] || p->materialized[i] || n->type.kind != XDC_IR_INTEGER ||
            n->type.bits < 8 || n->input_count != 2 || (n->op != XDC_IR_ADD && n->op != XDC_IR_SUB && n->op != XDC_IR_MUL))
            continue;
        bool variable = false;
        for (unsigned a = 0; a < 2; a++) {
            xdc_ir_op op = g->nodes[xdc_ir_resolve(g, n->inputs[a])].op;
            if (op == XDC_IR_PHI || op == XDC_IR_PARAMETER) variable = true;
            else if (op != XDC_IR_CONSTANT && op != XDC_IR_ZEXT && op != XDC_IR_SEXT && op != XDC_IR_TRUNC) variable = false;
        }
        if (!variable) continue;
        uint32_t blocks[32];
        size_t count = 0;
        bool valid = true;
        for (size_t u, r = 0; valid && next_reader(p, (xdc_ir_id)i, &r, &u);) {
            const xdc_ir_node *m = g->nodes + u;
            if (m->block >= g->block_count || !g->blocks[m->block].reachable || (m->type.bits <= 1 && m->op != XDC_IR_STORE) || private_store(p, u)) continue;
            /* PHIs carry the value elsewhere; a variable read is valid there too. */
            if (m->op == XDC_IR_PHI) continue;
            if (m->block == n->block || !xdc_ir_dominates(g, n->block, m->block)) {
                valid = false;
                break;
            }
            bool known = false;
            for (size_t k = 0; k < count; k++)
                if (blocks[k] == m->block) known = true;
            if (!known) {
                if (count == 32) {
                    valid = false;
                    break;
                }
                blocks[count++] = m->block;
            }
        }
        /* Separate paths: use blocks that no other use block dominates. */
        size_t separate = 0;
        for (size_t x = 0; valid && x < count; x++) {
            bool dominated = false;
            for (size_t y = 0; y < count; y++)
                if (x != y && xdc_ir_dominates(g, blocks[y], blocks[x])) dominated = true;
            if (!dominated) separate++;
        }
        if (!valid || separate < 3) continue;
        p->explicit_value[i] = 1;
        p->materialized[i] = 1;
        p->locals[i] = n->type;
        any = true;
    }
    if (implied_cover_values(p)) any = true;
    if (p->name_repeated && repeated_values(p)) any = true;
    return any;
}
static bool coalesce_loop_phis(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    if (p->acyclic || !p->loops.reducible || p->options->value_binding_count || p->extra_phis) return true;
    xdc_ir_id phis[128];
    unsigned variables[128];
    size_t count = 0;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable)
            for (size_t v = 0; v < g->variable_count; v++) {
                xdc_ir_id id = g->blocks[b].entry[v];
                if (!p->needed[id]) continue;
                if (count == 128) return true;
                phis[count] = id;
                variables[count++] = (unsigned)v;
            }
    if (!count || g->block_count > 8192) return true;
    uint32_t *index = malloc(g->node_count * sizeof(*index)), *queue = malloc(g->block_count * sizeof(*queue));
    unsigned char *uses = calloc(g->block_count, count), *live = calloc(g->block_count, 1), *conflict = calloc(count, count), *copies = calloc(count, count);
    if (!index || !queue || !uses || !live || !conflict || !copies) goto done;
    for (size_t i = 0; i < g->node_count; i++) index[i] = XDC_IR_NONE;
    for (size_t i = 0; i < count; i++) index[phis[i]] = (uint32_t)i;
    /* A merged update is read back from its loop variable. */
    for (size_t u = 0; p->merged && u < g->node_count; u++)
        if (p->merged[u] != XDC_IR_NONE && index[u] == XDC_IR_NONE) index[u] = index[p->merged[u]];
    size_t work = 1000000;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            p->block = (uint32_t)b;
            p->on_edge = false;
            unsigned char *used = uses + b * count;
            const xdc_ir_block *block = g->blocks + b;
            for (size_t i = 0; i < g->node_count; i++) {
                if (!work--) goto done;
                const xdc_ir_node *n = g->nodes + i;
                if (n->block != b || private_store(p, i)) continue;
                if (!source_effect(p, i)) continue;
                /* A value kept in a variable reads its first operand too. */
                for (size_t a = n->input_count && g->nodes[n->inputs[0]].type.kind != XDC_IR_MEMORY ? 0 : 1; a < n->input_count; a++)
                    if (!phi_uses(p, value_ast(p, n->inputs[a]), index, used, &work, 0)) goto done;
            }
            if (block->condition != XDC_IR_NONE && !phi_uses(p, xdc_ast_condition_at(&p->ast, &p->flow, (uint32_t)b, block->condition, false), index, used, &work, 0))
                goto done;
            if (block->result != XDC_IR_NONE && !phi_uses(p, return_ast(p, block->result), index, used, &work, 0)) goto done;
            for (unsigned e = 0; e < block->successor_count; e++) {
                uint32_t next = block->successors[e];
                const xdc_ir_block *target = g->blocks + next;
                size_t incoming = 0;
                while (incoming < target->predecessor_count && target->predecessors[incoming] != b) incoming++;
                if (incoming == target->predecessor_count) goto done;
                incoming += next == 0;
                p->on_edge = true;
                p->edge_from = (uint32_t)b;
                p->edge_to = next;
                for (size_t v = 0; v < g->variable_count; v++) {
                    xdc_ir_id phi = target->entry[v];
                    if (!p->needed[phi]) continue;
                    xdc_ast_id value = phi_value_ast(p, g->nodes[phi].inputs[incoming], phi);
                    if (!phi_uses(p, value, index, used, &work, 0)) goto done;
                    xdc_ir_id source = expression_phi(p, value);
                    if (source != XDC_IR_NONE && index[source] != XDC_IR_NONE && index[phi] != XDC_IR_NONE)
                        copies[index[source] * count + index[phi]] = copies[index[phi] * count + index[source]] = 1;
                }
                p->on_edge = false;
            }
        }
    for (size_t a = 0; a < count; a++) {
        memset(live, 0, g->block_count);
        size_t head = 0, tail = 0;
        for (size_t b = 0; b < g->block_count; b++)
            if (uses[b * count + a]) {
                live[b] = 1;
                queue[tail++] = (uint32_t)b;
            }
        while (head < tail) {
            uint32_t block = queue[head++];
            if (block == g->nodes[phis[a]].block) continue;
            const xdc_ir_block *n = g->blocks + block;
            for (size_t i = 0; i < n->predecessor_count; i++) {
                if (!work--) goto done;
                uint32_t from = n->predecessors[i];
                if (g->blocks[from].reachable && !live[from]) {
                    live[from] = 1;
                    queue[tail++] = from;
                }
            }
        }
        for (size_t b = 0; b < count; b++)
            if (a != b && live[g->nodes[phis[b]].block]) conflict[a * count + b] = conflict[b * count + a] = 1;
        /* A merged update writes its loop variable where it is computed. */
        for (size_t u = 0; p->merged && u < g->node_count; u++)
            if (p->merged[u] != XDC_IR_NONE && index[p->merged[u]] != XDC_IR_NONE && g->nodes[u].block < g->block_count && live[g->nodes[u].block]) {
                size_t b = index[p->merged[u]];
                if (a != b) conflict[a * count + b] = conflict[b * count + a] = 1;
            }
    }
    /* From there it holds the next round's value: nothing else may be written
     * to that variable before the loop's header. */
    for (size_t u = 0; p->merged && u < g->node_count; u++) {
        const xdc_ir_id phi = p->merged[u];
        if (phi == XDC_IR_NONE || index[phi] == XDC_IR_NONE || g->nodes[u].block >= g->block_count) continue;
        for (size_t l = 0; l < p->loops.loop_count; l++)
            if (p->loops.loops[l].header == g->nodes[phi].block)
                for (size_t c = 0; c < count; c++) {
                    const uint32_t at = g->nodes[phis[c]].block;
                    if (c != index[phi] && at != g->nodes[phi].block && at != g->nodes[u].block && xdc_loops_contains(&p->loops, (uint32_t)l, at) && xdc_ir_dominates(g, g->nodes[u].block, at))
                        conflict[c * count + index[phi]] = conflict[index[phi] * count + c] = 1;
                }
    }
    for (size_t a = 0; a < count; a++)
        for (size_t b = a + 1; b < count; b++) {
            xdc_ir_type x = p->locals[phis[a]], y = p->locals[phis[b]];
            if (x.bits != y.bits || x.kind != y.kind || x.is_signed != y.is_signed || x.pointee_bits != y.pointee_bits || x.pointee_signed != y.pointee_signed) continue;
            const xdc_source_type_binding *tx = type_binding(p, phis[a]), *ty = type_binding(p, phis[b]);
            if ((tx != NULL) != (ty != NULL) || (tx && (tx->type != ty->type || tx->indirect != ty->indirect))) continue;
            xdc_ir_id ra = p->phi_group[phis[a]], rb = p->phi_group[phis[b]];
            if (ra == rb) continue;
            bool compatible = true, affinity = variables[a] == variables[b];
            for (size_t i = 0; i < count; i++)
                if (p->phi_group[phis[i]] == ra)
                    for (size_t j = 0; j < count; j++)
                        if (p->phi_group[phis[j]] == rb) {
                            if (!work--) goto done;
                            if (conflict[i * count + j]) compatible = false;
                            if (copies[i * count + j]) affinity = true;
                        }
            if (compatible && affinity)
                for (size_t i = 0; i < count; i++)
                    if (p->phi_group[phis[i]] == rb) p->phi_group[phis[i]] = ra;
        }
done:
    p->on_edge = false;
    free(index);
    free(queue);
    free(uses);
    free(live);
    free(conflict);
    free(copies);
    return !p->ast.error && !p->flow.error;
}
/* Groups whose value reaches an untyped call argument slot: a variadic extra
 * argument or an inferred prototype's parameter. Ghidra names such variables
 * by their undefined storage type rather than a signed view. */
static unsigned char *untyped_argument_groups(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    unsigned char *mark = calloc(g->node_count ? g->node_count : 1, 1);
    if (!mark) return NULL;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_source_callee_binding *binding = callee_binding(p, n->immediate, NULL);
        size_t hidden = binding && binding->indirect_result ? 1 : 0;
        for (size_t arg = 1 + hidden; arg < n->input_count; arg++) {
            size_t index = arg - 1 - hidden;
            bool untyped = !binding || index >= binding->parameter_count || binding->parameter_types[index] == XDC_TYPE_NONE;
            if (!untyped) continue;
            xdc_ir_id v = xdc_ir_resolve(g, n->inputs[arg]);
            for (unsigned steps = 0; steps < 8 && v < g->node_count; steps++) {
                const xdc_ir_node *m = g->nodes + v;
                if (m->op == XDC_IR_COPY || m->op == XDC_IR_TRUNC || m->op == XDC_IR_ZEXT || m->op == XDC_IR_SEXT || (m->op == XDC_IR_EXTRACT && !m->immediate))
                    v = xdc_ir_resolve(g, m->inputs[0]);
                else if (m->op == XDC_IR_INSERT && m->input_count == 2 && !m->immediate) v = xdc_ir_resolve(g, m->inputs[1]);
                else break;
            }
            if (v < g->node_count) mark[p->phi_group[v] < g->node_count ? p->phi_group[v] : v] = 1;
        }
    }
    return mark;
}
/* Register variable holding a value: a PHI's own variable, else a block
 * output that is this value; none (Ghidra's unique space) sorts last. */
static size_t storage_key(const source_printer *p, size_t id)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_PHI && n->immediate < g->variable_count && n->block < g->block_count && g->blocks[n->block].entry[n->immediate] == id)
        return (size_t)n->immediate;
    for (size_t v = 0; v < g->variable_count; v++)
        if (g->variable_bits[v])
            for (size_t b = 0; b < g->block_count; b++)
                if (g->blocks[b].reachable && xdc_ir_resolve(g, g->blocks[b].output[v]) == id) return v;
    return SIZE_MAX;
}
static int64_t stack_displacement(uint64_t offset, unsigned width)
{
    const uint64_t mask = xdc_pc_width_mask(width);
    return offset >> (width - 1) ? -1 - (int64_t)(mask - offset) : (int64_t)offset;
}
static const char *resolved_local(source_printer *p, uint64_t site, const char *base, int64_t offset, uint64_t bytes, xdc_ir_id except)
{
    const xxdecompiler_options *v = p->options->variable_options;
    size_t size = 0;
    const char *name = v->local_name(v->variable_user, p->options->function_address, site, base, offset, &size);
    return (!size || size == bytes) && variable_identifier(p, name, except) ? name : NULL;
}
static void storage_order(source_printer *p, size_t *order)
{
    size_t count = p->graph->node_count;
    size_t *key = malloc(count * sizeof(*key));
    if (!key) return;
    for (size_t i = 0; i < count; i++) key[i] = p->needed[i] && p->phi_group[i] == i ? storage_key(p, i) : SIZE_MAX;
    /* Stable insertion by key; ties keep definition (node) order. */
    for (size_t i = 1; i < count; i++) {
        size_t x = order[i], j = i;
        while (j && key[order[j - 1]] > key[x]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = x;
    }
    free(key);
}
/* Ghidra's base type for a one-byte integer is char, and a one-byte display
 * variable carries no declared type of its own. Its view is therefore the
 * view of the values stored in it: where every one of them is a byte already
 * seen as that base type -- a read of memory nothing declares, or another
 * such variable -- the variable is that type too, and a use that reads it
 * unsigned takes a cast at the use site. Where any value carries a view of
 * its own (a declared object, member, parameter or pointee; an arithmetic
 * result; a call result) the variable keeps the view the graph gave it: a
 * default decides nothing against a declaration, whatever instruction the
 * value arrived by, and a declaration its own statements contradict states
 * less than none.
 *
 * The byte reaches a register variable inside the register's own width, so
 * the extension a byte load arrives in, a narrowing back to the byte and a
 * copy carry that byte and no view of their own. */
static bool base_typed_byte(const source_printer *p, xdc_ast_id id, const unsigned char *candidate, unsigned depth)
{
    if (id >= p->ast.count || depth > 64) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->type.kind != XDC_IR_INTEGER) return false;
    if (e->op == XDC_AST_LEAF) {
        xdc_ir_id variable = held_variable(p, e->source);
        return variable != XDC_IR_NONE && p->locals[variable].bits == 8 && candidate[variable];
    }
    if (e->input_count && (e->op == XDC_IR_ZEXT || e->op == XDC_IR_SEXT || e->op == XDC_IR_TRUNC || e->op == XDC_IR_COPY || (e->op == XDC_IR_EXTRACT && !e->immediate)))
        return base_typed_byte(p, e->inputs[0], candidate, depth + 1);
    return e->type.bits == 8 && e->op == XDC_IR_LOAD && e->type.is_signed && !e->type.numeric;
}
/* The largest set of such variables that holds: a candidate drops out as soon
 * as one value reaching it is neither a base-typed byte read nor another
 * candidate, and the rest are re-tested until nothing drops. Variables that
 * carry a byte round a loop between them therefore stand or fall together. */
static void default_byte_variables(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    if (!display(p) || !g->node_count || !p->needed || !p->locals || !p->coalesced) return;
    unsigned char *candidate = calloc(g->node_count, 1);
    size_t *begin = calloc(g->node_count + 1, sizeof(*begin));
    if (!candidate || !begin) {
        free(candidate);
        free(begin);
        return;
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        begin[i + 1] = n->op == XDC_IR_PHI ? n->input_count : 0;
        xdc_ir_type t = p->locals[i];
        if (n->op != XDC_IR_PHI || !n->input_count || !p->needed[i]) continue;
        if (p->coalesced[i] != XDC_IR_NONE || type_binding(p, (xdc_ir_id)i) || named_value(p, (xdc_ir_id)i, NULL)) continue;
        if (t.kind != XDC_IR_INTEGER || t.bits != 8 || t.is_signed || t.numeric) continue;
        candidate[i] = 1;
    }
    for (size_t i = 0; i < g->node_count; i++) begin[i + 1] += begin[i];
    size_t total = begin[g->node_count];
    xdc_ast_id *values = total ? malloc(total * sizeof(*values)) : NULL;
    xdc_ast scratch;
    if ((total && !values) || !xdc_ast_init(&scratch, p->flow.graph, 100000)) {
        free(candidate);
        free(begin);
        free(values);
        return;
    }
    scratch.load_types = p->load_types;
    xdc_ast saved = p->ast;
    p->ast = scratch;
    for (size_t i = 0; i < g->node_count; i++) {
        if (!candidate[i]) continue;
        const xdc_ir_node *n = g->nodes + i;
        for (size_t e = 0; e < n->input_count; e++) {
            xdc_ast_id id = xdc_ast_value(&p->ast, n->inputs[e]);
            values[begin[i] + e] = id;
            if (id == XDC_IR_NONE) candidate[i] = 0;
        }
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            if (!candidate[i]) continue;
            const xdc_ir_node *n = g->nodes + i;
            for (size_t e = 0; e < n->input_count; e++)
                if (!base_typed_byte(p, values[begin[i] + e], candidate, 0)) {
                    candidate[i] = 0;
                    changed = true;
                    break;
                }
        }
    }
    xdc_ast_free(&p->ast);
    p->ast = saved;
    for (size_t i = 0; i < g->node_count; i++)
        if (candidate[i]) p->locals[i].is_signed = true;
    free(candidate);
    free(begin);
    free(values);
}
static bool source_names(source_printer *p)
{
    unsigned counters[7] = {0};
    free(p->untyped_groups);
    p->untyped_groups = display(p) ? untyped_argument_groups(p) : NULL;
    unsigned char *untyped = p->untyped_groups;
    if (display(p) && !untyped) return fail(p, "cannot allocate untyped argument groups", XDC_IR_NONE);
    /* User-selected names are locked. Resolve collisions before automatic
     * names can move a parameter or another explicit object out of the way. */
    for (size_t i = 0; i < p->options->value_binding_count; i++) {
        const xdc_source_value_binding *binding = p->options->value_bindings + i;
        if (!p->needed[binding->value]) return fail(p, "named source value has no observable use", binding->value);
        char *name = xdc_identifier(binding->name, XXDECOMPILER_C);
        if (!name || strcmp(name, binding->name) || taken_name(p, name, binding->value)) {
            free(name);
            return fail(p, "named source value identity conflicts", binding->value);
        }
        /* A PHI variable is written by its edges, not by a statement of its
         * own; the name belongs to its whole group (the group root). */
        xdc_ir_id holder = binding->value;
        if (p->graph->nodes[holder].op == XDC_IR_PHI) {
            holder = p->phi_group[holder];
            if (holder >= p->graph->node_count || !p->needed[holder]) {
                free(name);
                return fail(p, "named source variable is not one PHI group", binding->value);
            }
            p->used_values |= UINT64_C(1) << i;
            char *copy = xdc_identifier(name, XXDECOMPILER_C);
            if (!copy) {
                free(name);
                return fail(p, "cannot allocate source name", holder);
            }
            free(p->names[holder]);
            p->names[holder] = copy;
        }
        free(p->names[binding->value]);
        p->names[binding->value] = name;
    }
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->graph->nodes[i].op == XDC_IR_PARAMETER) {
            const char *base = p->names[i];
            if (display(p) && p->options->variable_options && p->options->variable_options->local_name &&
                base && !strncmp(base, "param_", 6) && !named_value(p, (xdc_ir_id)i, NULL)) {
                for (size_t j = 0; j < p->options->parameter_count; ++j) {
                    if (p->options->parameters[j] != i) continue;
                    const char *resolved = resolved_local(p, 0, "parameter", (int64_t)j,
                                                          (p->graph->nodes[i].type.bits + 7) / 8, (xdc_ir_id)i);
                    if (resolved) base = resolved;
                    break;
                }
            }
            char *name = unique_name(p, base, (xdc_ir_id)i);
            if (!name) return false;
            free(p->names[i]);
            p->names[i] = name;
        }
    /* DISPLAY numbers variables as Ghidra does: one counter, in storage order
     * (register, then definition order); values with no register come last. */
    size_t *order = malloc(p->graph->node_count * sizeof(*order));
    if (!order) return fail(p, "cannot allocate source name order", XDC_IR_NONE);
    for (size_t i = 0; i < p->graph->node_count; i++) order[i] = i;
    if (display(p)) storage_order(p, order);
    for (size_t step = 0; step < p->graph->node_count; step++) {
        size_t i = order[step];
        if (!p->needed[i]) continue;
        const xdc_ir_node *n = p->graph->nodes + i;
        xdc_ir_type t = node_type(p, (xdc_ir_id)i);
        if (p->phi_group[i] != i || named_value(p, (xdc_ir_id)i, NULL)) continue;
        /* Values rendered inline never print their name: no counter slot. */
        if (display(p) && n->op != XDC_IR_PHI && p->coalesced[i] == XDC_IR_NONE && (p->inline_load[i] || p->inline_fp[i])) {
            char base[64];
            snprintf(base, sizeof(base), "xdc_inline_%zu", i);
            char *name = unique_name(p, base, (xdc_ir_id)i);
            if (!name) return false;
            free(p->names[i]);
            p->names[i] = name;
            continue;
        }
        if (p->coalesced[i] != XDC_IR_NONE) {
            /* A stack formal's register copy (LOAD) is spelled as the formal. */
            const char *spelling = p->names[p->coalesced[i]];
            if (p->graph->nodes[p->coalesced[i]].op == XDC_IR_LOAD) {
                uint64_t delta;
                size_t formal = local_address(p, value_ast(p, p->graph->nodes[p->coalesced[i]].inputs[1]), &delta);
                if (formal != SIZE_MAX) spelling = local_name(p, formal);
            }
            char *name = xdc_identifier(spelling, XXDECOMPILER_C);
            if (!name) return false;
            free(p->names[i]);
            p->names[i] = name;
            if (n->op == XDC_IR_PHI && phi_temp(p, (xdc_ir_id)i)) {
                char base[64];
                snprintf(base, sizeof(base), "xdc_edge_%zu", i);
                p->edge_names[i] = unique_name(p, base, XDC_IR_NONE);
                if (!p->edge_names[i]) return false;
            }
            continue;
        }
        if (n->op != XDC_IR_PHI) {
            xdc_ir_id parameter = adjacent_parameter(p, (xdc_ir_id)i);
            if (parameter != XDC_IR_NONE) {
                p->coalesced[i] = parameter;
                p->locals[i] = p->graph->nodes[parameter].type;
                char *name = xdc_identifier(p->names[parameter], XXDECOMPILER_C);
                if (!name) return false;
                free(p->names[i]);
                p->names[i] = name;
                continue;
            }
        }
        if (n->op == XDC_IR_PHI && !phi_temp(p, (xdc_ir_id)i)) {
            xdc_ir_id parameter = coalescing_parameter(p, (xdc_ir_id)i);
            if (parameter != XDC_IR_NONE && parameter_in_slot(p, parameter)) parameter = XDC_IR_NONE;
            if (parameter != XDC_IR_NONE) {
                p->coalesced[i] = parameter;
                p->locals[i] = p->graph->nodes[parameter].type;
                char *name = xdc_identifier(p->names[parameter], XXDECOMPILER_C);
                if (!name) return false;
                free(p->names[i]);
                p->names[i] = name;
                continue;
            }
        }
        /* The formal is read nowhere else, so the parallel copies of a
         * multi-PHI join cannot observe it. */
        if (n->op == XDC_IR_PHI) {
            size_t formal;
            xdc_ir_id copy = coalescing_formal(p, (xdc_ir_id)i, &formal);
            if (copy != XDC_IR_NONE) {
                p->coalesced[i] = copy;
                p->locals[i] = p->graph->nodes[copy].type;
                char *name = xdc_identifier(local_name(p, formal), XXDECOMPILER_C);
                if (!name) return false;
                free(p->names[i]);
                p->names[i] = name;
                if (formal < 64) p->used_locals |= UINT64_C(1) << formal;
                continue;
            }
        }
        unsigned category = t.kind == XDC_IR_FLOAT ? 5 : t.kind == XDC_IR_POINTER ? 4 : t.bits == 1 ? 3 : t.bits == 8 && t.is_signed ? 0 : t.is_signed ? 1 : 2;
        if (category == 1 && untyped && untyped[p->phi_group[i] < p->graph->node_count ? p->phi_group[i] : i]) category = 2;
        const char *prefix = category == 5 ? "fVar" : category == 4 ? "pVar" : category == 3 ? "bVar" : category == 0 ? "cVar" : category == 1 ? "iVar" : "uVar";
        char pointer_prefix[8];
        const xdc_source_type_binding *binding = type_binding(p, (xdc_ir_id)i);
        xdc_type_id record;
        if (display(p) && aggregate_carrier(p, (xdc_ir_id)i, &record)) {
            const xdc_type_node *aggregate = xdc_type_get(p->options->types, record);
            char initial = aggregate && aggregate->name ? aggregate->name[0] : 's';
            if (!((initial >= 'a' && initial <= 'z') || (initial >= 'A' && initial <= 'Z'))) initial = 's';
            snprintf(pointer_prefix, sizeof(pointer_prefix), "%cVar", initial);
            prefix = pointer_prefix;
            category = 6;
        }
        if (category == 4 && binding) {
            const xdc_type_node *pointer = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
            const xdc_type_node *target = binding->indirect ? pointer
                                          : pointer && pointer->kind == XDC_TYPE_POINTER
                                              ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, pointer->element))
                                              : NULL;
            if (target && target->kind == XDC_TYPE_STRUCT && target->name &&
                ((target->name[0] >= 'a' && target->name[0] <= 'z') || (target->name[0] >= 'A' && target->name[0] <= 'Z'))) {
                snprintf(pointer_prefix, sizeof(pointer_prefix), "p%cVar", target->name[0]);
                prefix = pointer_prefix;
            }
        }
        /* Ghidra names a pointer to a primitive after its pointee (piVar). */
        if (display(p) && category == 4 && !strcmp(prefix, "pVar") && t.pointee_bits && t.pointee_bits <= 64) {
            char letter = t.pointee_signed      ? (t.pointee_bits == 8    ? 'c'
                                                   : t.pointee_bits == 16 ? 's'
                                                   : t.pointee_bits == 32 ? 'i'
                                                                          : 'l')
                          : t.pointee_bits == 8 ? 'b'
                                                : 'u';
            snprintf(pointer_prefix, sizeof(pointer_prefix), "p%cVar", letter);
            prefix = pointer_prefix;
        }
        /* Ghidra: a pointer to an array of a primitive is pa + the element letter (paiVar). */
        char stack_prefix[8] = {prefix[0], 0};
        if (display(p) && category == 4 && binding && !binding->indirect) {
            const xdc_type_node *array = array_pointee(p, binding->type);
            const xdc_type_node *element = array ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, array->element)) : NULL;
            if (element && element->kind == XDC_TYPE_INTEGER && element->size >= 1 && element->size <= 8) {
                char letter = element->is_signed   ? (element->size == 1   ? 'c'
                                                      : element->size == 2 ? 's'
                                                      : element->size == 4 ? 'i'
                                                                           : 'l')
                              : element->size == 1 ? 'b'
                                                   : 'u';
                snprintf(pointer_prefix, sizeof(pointer_prefix), "pa%cVar", letter);
                prefix = pointer_prefix;
                snprintf(stack_prefix, sizeof(stack_prefix), "pa%c", letter);
            } else if (element && element->kind == XDC_TYPE_FLOAT) {
                snprintf(pointer_prefix, sizeof(pointer_prefix), "pafVar");
                prefix = pointer_prefix;
                snprintf(stack_prefix, sizeof(stack_prefix), "paf");
            }
        }
        char base[64];
        const xdc_private_phi_slot *slot = display(p) ? stack_value(p, (xdc_ir_id)i) : NULL;
        if (slot) {
            unsigned width = p->graph->nodes[slot->root].type.bits;
            bool negative = (slot->offset >> (width - 1)) != 0;
            uint64_t magnitude = negative ? (UINT64_C(0) - slot->offset) & xdc_pc_width_mask(width) : slot->offset;
            snprintf(base, sizeof(base), "%sStack_%s%" PRIx64, stack_prefix, negative ? "" : "p", magnitude);
        } else snprintf(base, sizeof(base), "%s%u", prefix, display(p) ? ++counters[0] : ++counters[category]);
        const char *resolved = NULL;
        if (p->options->variable_options && p->options->variable_options->local_name) {
            if (slot) {
                unsigned width = p->graph->nodes[slot->root].type.bits;
                uint64_t site = 0;
                for (size_t j = 0; j < slot->incoming_count; ++j) {
                    if (slot->stores[j] >= p->graph->node_count) continue;
                    uint64_t at = p->graph->nodes[slot->stores[j]].origin.address;
                    if (!site || at < site) site = at;
                }
                resolved = resolved_local(p, site, "entry_sp", stack_displacement(slot->offset, width), slot->bits / 8, (xdc_ir_id)i);
            } else if (p->options->register_names) {
                const size_t reg = storage_key(p, i);
                if (reg < p->options->register_name_count && p->options->register_names[reg]) {
                    const char *input = p->options->register_names[reg];
                    char lower[32];
                    if (strlen(input) < sizeof(lower)) {
                        for (size_t k = 0; k <= strlen(input); ++k) lower[k] = input[k] >= 'A' && input[k] <= 'Z' ? input[k] + 'a' - 'A' : input[k];
                        resolved = resolved_local(p, n->origin.address, lower, 0, (t.bits + 7) / 8, (xdc_ir_id)i);
                    }
                }
            }
        }
        char *name = unique_name(p, resolved ? resolved : base, (xdc_ir_id)i);
        if (!name) return false;
        free(p->names[i]);
        p->names[i] = name;
        if (n->op == XDC_IR_PHI && phi_temp(p, (xdc_ir_id)i)) {
            snprintf(base, sizeof(base), "xdc_edge_%zu", i);
            p->edge_names[i] = unique_name(p, base, XDC_IR_NONE);
            if (!p->edge_names[i]) return false;
        }
    }
    free(order);
    /* A stack formal's coalesced register copy is spelled as the formal. */
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->coalesced[i] != XDC_IR_NONE && p->graph->nodes[i].op == XDC_IR_PHI && p->graph->nodes[p->coalesced[i]].op == XDC_IR_LOAD && p->names[i]) {
            char *name = xdc_identifier(p->names[i], XXDECOMPILER_C);
            if (!name) return false;
            free(p->names[p->coalesced[i]]);
            p->names[p->coalesced[i]] = name;
        }
    /* The variable of the update's phi is that of the phi's whole group. */
    for (size_t i = 0; p->merged && i < p->graph->node_count; i++)
        if (p->merged[i] != XDC_IR_NONE && p->names[p->phi_group[p->merged[i]]]) {
            char *name = xdc_identifier(p->names[p->phi_group[p->merged[i]]], XXDECOMPILER_C);
            if (!name) return false;
            free(p->names[i]);
            p->names[i] = name;
        }
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->needed[i] && p->phi_group[i] != i) {
            char *name = xdc_identifier(p->names[p->phi_group[i]], XXDECOMPILER_C);
            if (!name) return false;
            free(p->names[i]);
            p->names[i] = name;
            if (p->graph->nodes[i].op == XDC_IR_PHI && phi_temp(p, (xdc_ir_id)i)) {
                char base[64];
                snprintf(base, sizeof(base), "xdc_edge_%zu", i);
                p->edge_names[i] = unique_name(p, base, XDC_IR_NONE);
                if (!p->edge_names[i]) return false;
            }
        }
    if (display(p)) {
        size_t count = 0;
        for (size_t i = 0; i < p->graph->node_count; i++) {
            const xdc_ir_node *call = p->graph->nodes + i;
            if (call->op != XDC_IR_CALL || (call->block != XDC_IR_NONE && !p->graph->blocks[call->block].reachable)) continue;
            for (unsigned arg = 1; arg < call->input_count; arg++)
                if (aggregate_argument_type(p, (xdc_ir_id)i, arg) != XDC_TYPE_NONE) {
                    if (count == 4096) return fail(p, "aggregate argument storage limit exceeded", (xdc_ir_id)i);
                    count++;
                }
        }
        if (count) {
            p->aggregate_arguments = calloc(count, sizeof(*p->aggregate_arguments));
            if (!p->aggregate_arguments) return fail(p, "cannot allocate aggregate argument storage", XDC_IR_NONE);
        }
        for (size_t i = 0; i < p->graph->node_count; i++) {
            const xdc_ir_node *call = p->graph->nodes + i;
            if (call->op != XDC_IR_CALL || (call->block != XDC_IR_NONE && !p->graph->blocks[call->block].reachable)) continue;
            for (unsigned arg = 1; arg < call->input_count; arg++) {
                xdc_type_id ref = aggregate_argument_type(p, (xdc_ir_id)i, arg);
                if (ref == XDC_TYPE_NONE) continue;
                aggregate_argument *local = p->aggregate_arguments + p->aggregate_argument_count++;
                local->call = (xdc_ir_id)i;
                local->input = arg;
                local->type = ref;
                const xdc_type_node *record = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, ref));
                char initial = record->name ? record->name[0] : 's';
                if (!((initial >= 'a' && initial <= 'z') || (initial >= 'A' && initial <= 'Z'))) initial = 's';
                char base[64];
                snprintf(base, sizeof(base), "%cVar%u", initial, ++counters[6]);
                local->name = unique_name(p, base, XDC_IR_NONE);
                if (!local->name) return false;
            }
        }
    }
    /* Naming may run again (a later presentation pass): the record result is renamed too. */
    free(p->aggregate_result_name);
    p->aggregate_result_name = NULL;
    if (display(p) && p->options->types && p->options->result_type != XDC_TYPE_NONE) {
        const xdc_type_node *result = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->result_type));
        if (result && result->kind == XDC_TYPE_STRUCT) {
            bool returns = false;
            uint32_t saved_block = p->block;
            for (size_t i = 0; i < p->graph->block_count; i++)
                if (p->graph->blocks[i].reachable && p->graph->blocks[i].terminator == XDC_IR_RETURN && p->graph->blocks[i].result != XDC_IR_NONE) {
                    p->block = (uint32_t)i;
                    if (!named_return(p, p->graph->blocks[i].result)) returns = true;
                }
            p->block = saved_block;
            if (returns) {
                char initial = result->name ? result->name[0] : 's';
                if (!((initial >= 'a' && initial <= 'z') || (initial >= 'A' && initial <= 'Z'))) initial = 's';
                char base[64];
                snprintf(base, sizeof(base), "%cVar%u", initial, ++counters[6]);
                p->aggregate_result_name = unique_name(p, base, XDC_IR_NONE);
                if (!p->aggregate_result_name) return false;
            }
        }
    }
    return true;
}
/* DISPLAY: a register-width PHI fed only by a typed pointer parameter, by
 * PHIs of the same view, or by such a PHI plus/minus a whole number of
 * elements is that pointer (Ghidra propagates the pointer type around the
 * loop). Greatest fixed point: a PHI with any other input keeps its integer. */
static bool pointer_phis(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    xdc_ir_type *view = calloc(g->node_count, sizeof(*view));
    unsigned char *candidate = calloc(g->node_count, 1);
    if (!view || !candidate) {
        free(view);
        free(candidate);
        return fail(p, "cannot allocate pointer PHI views", XDC_IR_NONE);
    }
    for (size_t i = 0; i < g->node_count; i++)
        if (p->needed[i] && g->nodes[i].op == XDC_IR_PHI && p->locals[i].kind == XDC_IR_INTEGER && p->locals[i].bits == g->nodes[i].type.bits &&
            g->nodes[i].type.bits == 64 && !type_binding(p, (xdc_ir_id)i))
            candidate[i] = 1;
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++)
            if (candidate[i]) {
                const xdc_ir_node *n = g->nodes + i;
                const xdc_ir_block *b = g->blocks + n->block;
                xdc_ir_type found = view[i];
                bool ok = true;
                for (size_t k = 0; ok && k < n->input_count; k++) {
                    if (!(n->block == 0 && !k) && !g->blocks[b->predecessors[k - (n->block == 0)]].reachable) continue;
                    xdc_ir_id r = xdc_ir_resolve(g, n->inputs[k]);
                    xdc_ir_type t = {0};
                    uint64_t step = 0;
                    const xdc_ir_node *m = g->nodes + r;
                    if ((m->op == XDC_IR_ADD || m->op == XDC_IR_SUB) && m->input_count == 2) {
                        xdc_ir_id x = xdc_ir_resolve(g, m->inputs[0]), c = xdc_ir_resolve(g, m->inputs[1]);
                        if (m->op == XDC_IR_ADD && g->nodes[x].op == XDC_IR_CONSTANT) {
                            xdc_ir_id s2 = x;
                            x = c;
                            c = s2;
                        }
                        if (g->nodes[c].op != XDC_IR_CONSTANT || !candidate[x]) {
                            ok = false;
                            break;
                        }
                        r = x;
                        step = g->nodes[c].immediate;
                        m = g->nodes + r;
                    }
                    if (m->op == XDC_IR_PARAMETER && m->type.kind == XDC_IR_POINTER && m->type.pointee_bits >= 8 && m->type.bits == 64) t = m->type;
                    else if (candidate[r]) t = view[r];
                    else {
                        ok = false;
                        break;
                    }
                    if (!t.bits) continue; /* Not yet known: optimistic. */
                    if (step && (step * 8) % t.pointee_bits && ((0 - step) * 8) % t.pointee_bits) {
                        ok = false;
                        break;
                    }
                    if (!found.bits) found = t;
                    else if (found.bits != t.bits || found.kind != t.kind || found.pointee_bits != t.pointee_bits || found.pointee_signed != t.pointee_signed) {
                        ok = false;
                        break;
                    }
                }
                if (!ok) {
                    candidate[i] = 0;
                    memset(view + i, 0, sizeof(view[i]));
                    changed = true;
                    continue;
                }
                if (found.bits && !view[i].bits) {
                    view[i] = found;
                    changed = true;
                }
            }
    }
    for (size_t i = 0; i < g->node_count; i++)
        if (candidate[i] && view[i].bits) p->locals[i] = view[i];
    free(view);
    free(candidate);
    return true;
}
/* The value reaches a rendered effect, condition or result through operations
 * whose results are not already known constants (xor r,r reads r for nothing). */
static bool load_used(const source_printer *p, xdc_ir_id id)
{
    const xdc_ir_graph *g = p->graph;
    unsigned char *live = calloc(g->node_count, 1), *root = calloc(g->node_count, 1);
    xdc_ir_id *work = malloc(g->node_count * sizeof(*work));
    size_t tail = 0;
    if (!live || !work || !root) {
        free(live);
        free(work);
        free(root);
        return true;
    }
#define LIVE_MARK(x)                           \
    do {                                       \
        xdc_ir_id m_ = xdc_ir_resolve(g, (x)); \
        if (m_ < g->node_count && !live[m_]) { \
            live[m_] = 1;                      \
            work[tail++] = m_;                 \
        }                                      \
    } while (0)
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block < g->block_count && g->blocks[n->block].reachable && !private_store(p, i) &&
            (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || ((n->op == XDC_IR_LOAD) && (n->effects & XDC_IR_EFFECT_VOLATILE)))) {
            LIVE_MARK((xdc_ir_id)i);
            root[i] = 1;
        }
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].condition != XDC_IR_NONE) LIVE_MARK(g->blocks[b].condition);
            if (g->blocks[b].result != XDC_IR_NONE) LIVE_MARK(g->blocks[b].result);
        }
    while (tail) {
        xdc_ir_id at = work[--tail];
        const xdc_ir_node *n = g->nodes + at;
        if (n->op != XDC_IR_STORE && n->op != XDC_IR_CALL && n->type.kind != XDC_IR_MEMORY && n->facts_reached && xdc_pc_bits_constant(n->facts)) continue;
        /* A memory state reached as a token carries no value use (a hidden store). */
        if (n->type.kind == XDC_IR_MEMORY && !root[at]) {
            for (size_t a = 0; a < n->input_count; a++)
                if (g->nodes[n->inputs[a]].type.kind == XDC_IR_MEMORY) LIVE_MARK(n->inputs[a]);
            continue;
        }
        for (size_t a = 0; a < n->input_count; a++) LIVE_MARK(n->inputs[a]);
    }
#undef LIVE_MARK
    bool used = live[xdc_ir_resolve(g, id)] != 0;
    free(live);
    free(work);
    free(root);
    return used;
}
/* Whether the expression reads a join variable nothing has marked yet. */
static bool unmarked_join(const source_printer *p, xdc_ast_id id, unsigned depth)
{
    if (id >= p->ast.count || depth > 512) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_AST_LEAF)
        return e->source < p->graph->node_count && (p->graph->nodes[e->source].op == XDC_IR_PHI || p->graph->nodes[e->source].op == XDC_IR_CALL) && !p->needed[e->source];
    for (unsigned i = 0; i < e->input_count; i++)
        if (unmarked_join(p, e->inputs[i], depth + 1)) return true;
    return false;
}
/* A latch update stored in its loop variable is a statement of its own: the
 * variable, and every value the update reads, must exist even when the only
 * other readers use the updated value. */
static bool mark_merged_updates(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    for (size_t round = 0; p->merged && round <= g->node_count; round++) {
        bool changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_id phi = p->merged[i];
            if (phi == XDC_IR_NONE || g->nodes[i].block >= g->block_count || !g->blocks[g->nodes[i].block].reachable) continue;
            p->block = g->nodes[phi].block;
            p->on_edge = false;
            /* The variable also holds the update, at the width its readers need. */
            if (!p->needed[phi] || (p->options->terminate_labels && p->locals[phi].kind == XDC_IR_INTEGER && p->locals[phi].bits < g->nodes[i].type.bits)) {
                if (!mark_value(p, phi, g->nodes[phi].type, 0)) return false;
                if (p->locals[phi].bits < g->nodes[i].type.bits) p->locals[phi] = g->nodes[phi].type;
                changed = true;
            }
            p->block = g->nodes[i].block;
            xdc_ast_id definition = named_definition(p, (xdc_ir_id)i);
            if (definition != XDC_IR_NONE && unmarked_join(p, definition, 0)) {
                if (!mark_expression(p, definition, g->nodes[i].type, 0)) return false;
                changed = true;
            }
        }
        if (!changed) break;
    }
    return true;
}
/* Emit only the headers used by this function. The C++ lifter reads
 * intermediate C and supplies its own headers. */
static bool intrinsic_headers(source_printer *p)
{
    if (!display(p) || p->options->cplusplus) return true;
    if (p->uses_ds16 && !xdc_append(&p->text, "extern uint16_t DS16(void); /* Data segment on entry. */\n")) return false;
    bool used[XDC_INTRINSIC_COUNT] = {false};
    bool microsoft = false, return_address = false;
    for (size_t i = 0; i < p->graph->node_count; ++i) {
        const xdc_ir_node *n = p->graph->nodes + i;
        if (n->op == XDC_IR_RETURN_ADDRESS && p->options->msvc_syntax) return_address = microsoft = true;
        if (n->op != XDC_IR_CALL || !n->intrinsic || n->intrinsic >= XDC_INTRINSIC_COUNT ||
            (n->block != XDC_IR_NONE && !p->graph->blocks[n->block].reachable)) continue;
        used[n->intrinsic] = true;
        microsoft |= n->intrinsic <= XDC_INTRINSIC_BIT_RESET64 || n->intrinsic == XDC_INTRINSIC_TIME_STAMP ||
                     n->intrinsic == XDC_INTRINSIC_FASTFAIL;
    }
    if ((used[XDC_INTRINSIC_SETJMP] || used[XDC_INTRINSIC_LONGJMP]) && !xdc_append(&p->text, "#include <setjmp.h>\n")) return false;
    if (used[XDC_INTRINSIC_ALLOCA_WIN64] &&
        !xdc_append(&p->text, "#if defined(_MSC_VER) || defined(__MINGW32__)\n#include <malloc.h>\n"
                              "#elif !defined(_alloca)\n#define _alloca __builtin_alloca\n#endif\n")) return false;
    if ((used[XDC_INTRINSIC_FENCE] || used[XDC_INTRINSIC_LOAD_FENCE] || used[XDC_INTRINSIC_PAUSE]) &&
        !xdc_append(&p->text, "#include <emmintrin.h>\n")) return false;
    if (used[XDC_INTRINSIC_STORE_FENCE] && !xdc_append(&p->text, "#include <xmmintrin.h>\n")) return false;
    if (used[XDC_INTRINSIC_XGETBV] && !xdc_append(&p->text, "#include <immintrin.h>\n")) return false;
    if (!microsoft) return true;
    if (!xdc_append(&p->text, "#if defined(_MSC_VER) || defined(__MINGW32__)\n#include <intrin.h>\n#else\n")) return false;
    if (return_address && !xdc_append(&p->text, "#define _ReturnAddress() __builtin_return_address(0)\n")) return false;
    if (used[XDC_INTRINSIC_READ_GS64] && !xdc_append(&p->text, "extern uint64_t __readgsqword(uint32_t);\n")) return false;
    if (used[XDC_INTRINSIC_TIME_STAMP] && !xdc_append(&p->text, "#include <x86intrin.h>\n")) return false;
    /* Microsoft's long is 32 bits even where a Unix long would be 64. */
    if (used[XDC_INTRINSIC_INCREMENT32] &&
        !xdc_append(&p->text, "#define _InterlockedIncrement(p) __atomic_add_fetch((volatile int32_t *)(p),1,__ATOMIC_SEQ_CST)\n")) return false;
    for (unsigned id = XDC_INTRINSIC_ADD8; id <= XDC_INTRINSIC_COMPARE_SWAP64; ++id) {
        static const char *const operations[] = {"fetch_add", "fetch_or", "fetch_and", "fetch_xor", "exchange_n"};
        if (!used[id]) continue;
        const unsigned width = 8u << ((id - XDC_INTRINSIC_ADD8) % 4);
        if (id >= XDC_INTRINSIC_COMPARE_SWAP8) {
            if (!xdc_printf(&p->text, "#define %s(p,v,c) __sync_val_compare_and_swap((volatile int%u_t *)(p),(c),(v))\n",
                            xdc_intrinsic_name(id), width)) return false;
        } else if (!xdc_printf(&p->text, "#define %s(p,v) __atomic_%s((volatile int%u_t *)(p),(v),__ATOMIC_SEQ_CST)\n",
                               xdc_intrinsic_name(id), operations[(id - XDC_INTRINSIC_ADD8) / 4], width)) return false;
    }
    return xdc_append(&p->text, "#endif\n");
}

static bool prepare(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    register_inputs_compute(p);
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
        if (n->type.bits && n->type.bits != 1 && n->type.bits != 8 && n->type.bits != 16 && n->type.bits != 32 && n->type.bits != 64 &&
            !(display(p) && n->type.kind == XDC_IR_FLOAT && n->type.bits == 80))
            return fail(p, "source scalar width is not implemented", (xdc_ir_id)i);
        p->block = n->block == XDC_IR_NONE ? 0 : n->block;
        if (n->op == XDC_IR_PARAMETER) {
            bool found = false;
            for (size_t j = 0; j < p->options->parameter_count; j++)
                if (p->options->parameters[j] == i) found = true;
            if (!found) return fail(p, "parameter is absent from the source signature", (xdc_ir_id)i);
            p->names[i] = xdc_identifier(n->name, XXDECOMPILER_C);
        } else if (n->op == XDC_IR_PHI || n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL || fp_operation(n->op) || named_value(p, (xdc_ir_id)i, NULL) ||
                   (p->materialized[i] && conditional_select(p, (xdc_ir_id)i)) || p->explicit_value[i]) {
            char generated[48];
            snprintf(generated, sizeof(generated), "value_%zu", i);
            p->names[i] = xdc_identifier(generated, XXDECOMPILER_C);
        }
        if (n->op == XDC_IR_CALL) {
            if (((!n->name || !*n->name) && !n->indirect_call) || !n->input_count) return fail(p, "call has no resolved source contract", (xdc_ir_id)i);
            if (!n->indirect_call && !callee_contract(p, (xdc_ir_id)i, callee_binding(p, n->immediate, NULL))) return false;
            for (unsigned j = 1; j < n->input_count; j++)
                if (!mark_expression(p, call_argument_ast(p, (xdc_ir_id)i, j), g->nodes[n->inputs[j]].type, 0)) return false;
        }
        if (fp_operation(n->op))
            for (size_t j = 1; j < n->input_count; j++)
                if (!mark_value(p, n->inputs[j], g->nodes[n->inputs[j]].type, 0)) return false;
        /* DISPLAY follows Ghidra's dead-code elimination: a non-volatile read
         * nobody uses has no source effect; EXEC keeps every guest read. */
        if (n->op == XDC_IR_LOAD && (!display(p) || (n->effects & XDC_IR_EFFECT_VOLATILE) || load_used(p, (xdc_ir_id)i))) {
            p->needed[i] = 1;
            if (!mark_value(p, n->inputs[1], g->nodes[n->inputs[1]].type, 0)) return false;
        }
        if (n->op == XDC_IR_STORE && !private_store(p, i)) {
            for (size_t j = 1; j < 3; j++)
                if (!mark_value(p, n->inputs[j], g->nodes[n->inputs[j]].type, 0)) return false;
        }
        if ((n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) && !private_store(p, i)) {
            member_path path = {0};
            unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
            size_t global = global_member(p, value_ast(p, n->inputs[1]), bits, &path);
            if (global == SIZE_MAX && display(p)) global = global_indexed(p, value_ast(p, n->inputs[1]), bits, &path);
            uint64_t object_offset;
            if (global == SIZE_MAX && display(p)) global = global_object(p, value_ast(p, n->inputs[1]), bits, &object_offset);
            if (global != SIZE_MAX) p->used_globals |= UINT64_C(1) << global;
            /* Ghidra resolves a union symbol's member once per function, from
             * every access to it: the widest access decides, since a member
             * narrower than it cannot hold what the function reads, and the
             * narrower reads of that member are casts of it. */
            if (display(p) && global != SIZE_MAX && global < 64 && bits && !(bits % 8) && p->options->types) {
                const xdc_source_global_binding *binding = p->options->globals + global;
                const xdc_type_node *t = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, binding->type));
                xdc_ast_id at = value_ast(p, n->inputs[1]);
                if (t && t->kind == XDC_TYPE_UNION && at < p->ast.count && p->ast.expressions[at].op == XDC_IR_CONSTANT &&
                    p->ast.expressions[at].immediate == binding->address && bits > p->union_bits[global])
                    p->union_bits[global] = bits;
            }
        }
    }
    for (size_t i = 0; i < g->block_count; i++)
        if (g->blocks[i].reachable) {
            const xdc_ir_block *b = g->blocks + i;
            p->block = (uint32_t)i;
            if (b->condition != XDC_IR_NONE) {
                xdc_ast_id condition = xdc_ast_condition_at(&p->ast, &p->flow, (uint32_t)i, b->condition, false);
                if (condition == XDC_IR_NONE || !mark_expression(p, condition, integer_type(1, false), 0)) return false;
            }
            if ((b->result != XDC_IR_NONE) != (p->options->return_type.bits != 0) && b->terminator == XDC_IR_RETURN)
                return fail(p, "return differs from source signature", b->result);
            if (p->options->returned_tls) p->used_globals |= UINT64_C(1) << (p->options->returned_tls - 1);
            if (b->result != XDC_IR_NONE && !mark_expression(p, return_ast(p, b->result), p->options->return_type, 0)) return false;
        }
    for (size_t i = 0; p->late && i < g->node_count; i++)
        if (p->late[i] && !p->needed[i]) {
            p->block = g->nodes[i].block;
            p->on_edge = false;
            if (!mark_value(p, (xdc_ir_id)i, g->nodes[i].type, 0)) return false;
            if (!p->needed[i] && p->materialized[i] && p->explicit_value[i]) {
                /* Here it reads as an expression, elsewhere by its name. */
                p->needed[i] = 1;
                if (!mark_expression(p, named_definition(p, (xdc_ir_id)i), g->nodes[i].type, 0)) return false;
            } else if (!p->needed[i] && g->nodes[i].op == XDC_IR_PHI) {
                const xdc_ir_block *b = g->blocks + g->nodes[i].block;
                p->needed[i] = 1;
                for (size_t k = 0; k < g->nodes[i].input_count; k++) {
                    const bool entry = g->nodes[i].block == 0 && !k;
                    const uint32_t from = entry ? 0 : b->predecessors[k - (g->nodes[i].block == 0)];
                    if (!g->blocks[from].reachable || update_only(p, (xdc_ir_id)i, k)) continue;
                    p->on_edge = !entry;
                    p->block = 0;
                    p->edge_from = entry ? XDC_IR_NONE : from;
                    p->edge_to = g->nodes[i].block;
                    if (!mark_value(p, g->nodes[i].inputs[k], p->locals[i].bits ? p->locals[i] : g->nodes[i].type, 0)) return false;
                }
                p->on_edge = false;
            }
        }
    if (!mark_merged_updates(p)) return false;
    /* Width demand is a separate monotone fixed point. A later wide use must
     * propagate through every loop phi previously visited for a narrow use. */
    for (size_t pass = 0; pass <= g->node_count; pass++) {
        size_t before = 0, after = 0;
        for (size_t i = 0; i < g->node_count; i++) before += 8 * p->locals[i].bits + 2 * p->locals[i].kind + p->locals[i].is_signed;
        for (size_t i = 0; i < g->node_count; i++)
            if (p->needed[i] && g->nodes[i].op == XDC_IR_PHI) {
                p->block = g->nodes[i].block;
                /* An update alone may have kept this phi alive without
                 * putting a width on its local. Seed the demand from its
                 * physical type before visiting incoming edges. */
                if (!p->locals[i].bits) p->locals[i] = g->nodes[i].type;
                if (!mark_value(p, (xdc_ir_id)i, p->locals[i], 0)) return false;
            }
        for (size_t i = 0; i < g->node_count; i++) after += 8 * p->locals[i].bits + 2 * p->locals[i].kind + p->locals[i].is_signed;
        if (before == after) break;
        if (pass == g->node_count) return fail(p, "source width demand did not converge", XDC_IR_NONE);
    }
    if (display(p) && !pointer_phis(p)) return false;
    /* No memory read is duplicated, moved across a write/call, or moved onto a
     * different path. Subsequent region recovery can prove safe single uses. */
    return true;
}
/* An ABI-level pointer description loses const and the pointed-to type.
 * Let the C header declare the ISO string and memory functions. */
static bool string_function(const char *name, size_t arguments)
{
    static const struct { const char *name; unsigned count; } functions[] = {
        {"memchr", 3}, {"memcmp", 3}, {"memcpy", 3}, {"memmove", 3}, {"memset", 3},
        {"strcat", 2}, {"strchr", 2}, {"strcmp", 2}, {"strcoll", 2}, {"strcpy", 2},
        {"strcspn", 2}, {"strerror", 1}, {"strlen", 1}, {"strncat", 3}, {"strncmp", 3},
        {"strncpy", 3}, {"strpbrk", 2}, {"strrchr", 2}, {"strspn", 2}, {"strstr", 2},
        {"strtok", 2}, {"strxfrm", 3}
    };
    for (size_t i = 0; i < sizeof(functions) / sizeof(*functions); ++i)
        if (arguments == functions[i].count && !strcmp(name, functions[i].name)) return true;
    return false;
}

static bool allocation_function(const char *name, size_t arguments)
{
    return (arguments == 1 && (!strcmp(name, "malloc") || !strcmp(name, "free"))) ||
           (arguments == 2 && (!strcmp(name, "realloc") || !strcmp(name, "calloc") || !strcmp(name, "aligned_alloc")));
}

static bool declarations(source_printer *p)
{
    bool string_header = false, stdlib_header = false;
    bool loads[65] = {false}, stores[65] = {false}, fp_conversions[2][2] = {{false}}, fp_products[2] = {false}, fp_sums[2] = {false}, fp_unsigned[2][2] = {{false}};
    const bool *shifts = p->shift_helpers, *divides = p->divide_helpers;
    bool fp_to_integer[2][2] = {{false}};
    bool fp_divisions[2] = {false}, fp_subtractions[2] = {false}, fp_formats[2] = {false}, fp_compares[2] = {false};
    const xdc_ir_graph *g = p->graph;
    if (!display(p) && p->options->local_count &&
        !xdc_append(&p->text, "extern uint64_t xdc_private_stack_allocate(uint64_t, unsigned);\nextern void xdc_private_stack_release(uint64_t, uint64_t);\n"))
        return false;
    if (display(p))
        for (size_t i = 0; i < p->options->global_count; i++)
            if ((p->used_globals & (UINT64_C(1) << i)) && !p->options->globals[i].function_scope) {
                const xdc_source_global_binding *global = p->options->globals + i;
                if (!xdc_append(&p->text, global->tls ? "extern _Thread_local " : "extern ") || !graph_declaration(p, global->type, global->name) || !xdc_append(&p->text, ";\n")) return false;
            }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
        /* Executable access helpers are scalar (x87 values are DISPLAY only). */
        if (n->op == XDC_IR_LOAD && n->type.bits <= 64) loads[n->type.bits] = true;
        if (n->op == XDC_IR_STORE && !private_store(p, i) && g->nodes[n->inputs[2]].type.bits <= 64) stores[g->nodes[n->inputs[2]].type.bits] = true;
        if (n->op == XDC_IR_FP_F_TO_I) fp_to_integer[g->nodes[n->inputs[1]].type.bits == 64][n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_I_TO_F) fp_conversions[g->nodes[n->inputs[1]].type.bits == 64][n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_MUL) fp_products[n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_ADD) fp_sums[n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_DIV) fp_divisions[n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_SUB) fp_subtractions[n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_F_TO_F) fp_formats[n->type.bits == 64] = true;
        if (n->op == XDC_IR_FP_COMPARE) fp_compares[g->nodes[n->inputs[1]].type.bits == 64] = true;
        if (n->op == XDC_IR_FP_U_TO_F) fp_unsigned[g->nodes[n->inputs[1]].type.bits == 64][n->type.bits == 64] = true;
        if (n->op == XDC_IR_CALL && n->indirect_call) {
            if (!display(p)) return fail(p, "indirect call has no executable source form", (xdc_ir_id)i);
        } else if (n->op == XDC_IR_CALL) {
            const xdc_source_callee_binding *binding = callee_binding(p, n->immediate, NULL);
            if (!callee_contract(p, (xdc_ir_id)i, binding)) return false;
            bool earlier = false;
            for (size_t j = 0; j < i; j++) {
                const xdc_ir_node *previous = g->nodes + j;
                if (previous->op != XDC_IR_CALL || previous->indirect_call || previous->immediate != n->immediate ||
                    (previous->block != XDC_IR_NONE && !g->blocks[previous->block].reachable))
                    continue;
                bool variadic = binding && binding->variadic;
                size_t fixed = variadic ? 1 + binding->parameter_count + (binding->indirect_result ? 1 : 0) : n->input_count;
                if ((!variadic && previous->input_count != n->input_count) || !equal_source_type(previous->type, n->type) ||
                    previous->does_not_return != n->does_not_return || !previous->name || !n->name || strcmp(previous->name, n->name))
                    return fail(p, "callee has inconsistent source signatures", (xdc_ir_id)i);
                const xdc_source_type_binding *old_type = type_binding(p, (xdc_ir_id)j), *new_type = type_binding(p, (xdc_ir_id)i);
                if ((old_type != NULL) != (new_type != NULL) || (old_type && (old_type->type != new_type->type || old_type->indirect != new_type->indirect)))
                    return fail(p, "callee has inconsistent result type identities", (xdc_ir_id)i);
                for (size_t arg = 1; arg < fixed && arg < previous->input_count; arg++)
                    if (!equal_source_type(g->nodes[previous->inputs[arg]].type, g->nodes[n->inputs[arg]].type))
                        return fail(p, "callee has inconsistent source parameter types", (xdc_ir_id)i);
                earlier = true;
            }
            if (earlier) continue;
            if (display(p) && !p->options->cplusplus && (!binding || !binding->variadic) && string_function(n->name, n->input_count - 1)) {
                if (!string_header && !xdc_append(&p->text, "#include <string.h>\n")) return false;
                string_header = true;
                continue;
            }
            if (display(p) && !p->options->cplusplus && (!binding || !binding->variadic) && allocation_function(n->name, n->input_count - 1)) {
                if (!stdlib_header && !xdc_append(&p->text, "#include <stdlib.h>\n")) return false;
                stdlib_header = true;
                continue;
            }
            if (n->intrinsic) { /* The compiler's own: a header states it, not this file. */
                if (!xdc_printf(&p->text, "/* %s: %s. */\n", n->name, xdc_intrinsic_note(n->intrinsic))) return false;
                if (display(p) && !p->options->cplusplus && !bit_helper(&p->text, n->intrinsic)) return false;
                continue;
            }
            char *name = xdc_identifier(n->name, XXDECOMPILER_C);
            if (!name) return fail(p, "callee declaration allocation", (xdc_ir_id)i);
            size_t hidden = binding && binding->indirect_result ? 1 : 0;
            bool ok = (!n->does_not_return || xdc_append(&p->text, p->options->msvc_syntax ? "__declspec(noreturn) " : "_Noreturn ")) && xdc_append(&p->text, "extern ") &&
                      (display(p) && binding && !hidden && binding->result_type != XDC_TYPE_NONE ? graph_type(p, binding->result_type, false, 0)
                                                                                                 : value_type(p, (xdc_ir_id)i, n->type)) &&
                      xdc_printf(&p->text, " %s%s%s(", binding && binding->convention ? binding->convention : "", binding && binding->convention ? " " : "", name);
            free(name);
            size_t declared = binding && binding->variadic ? 1 + hidden + binding->parameter_count : n->input_count;
            /* C before C23 requires a parameter before the ellipsis. When
             * inference left none, use the common first actual argument.
             * With no such argument leave the parameter list unspecified. */
            if (declared == 1 && binding && binding->variadic && !p->options->cplusplus && n->input_count > 1) {
                declared = 2;
                for (size_t j = i + 1; j < g->node_count; ++j) {
                    const xdc_ir_node *next = g->nodes + j;
                    if (next->op != XDC_IR_CALL || next->indirect_call || next->immediate != n->immediate ||
                        (next->block != XDC_IR_NONE && !g->blocks[next->block].reachable)) continue;
                    if (next->input_count < 2 || !equal_source_type(g->nodes[n->inputs[1]].type, g->nodes[next->inputs[1]].type)) {
                        declared = 1;
                        break;
                    }
                }
            }
            for (size_t arg = 1; ok && arg < declared; arg++) {
                ok = arg == 1 || xdc_append(&p->text, ", ");
                if (ok && binding && arg <= 8 && binding->structure16_bytes[arg - 1]) ok = xdc_printf(&p->text, "xdc_arg_%u", binding->structure16_bytes[arg - 1]);
                else if (ok && display(p) && binding && hidden && arg == 1) ok = graph_type(p, binding->result_type, true, 0);
                else if (ok && display(p) && binding && arg - 1 - hidden < binding->parameter_count && binding->parameter_types[arg - 1 - hidden] != XDC_TYPE_NONE)
                {
                    xdc_type_id id = binding->parameter_types[arg - 1 - hidden];
                    const xdc_type_node *node = xdc_type_get(p->options->types, id);
                    ok = node && node->name && arg - 1 - hidden < sizeof(binding->pointer_kinds) && binding->pointer_kinds[arg - 1 - hidden] == 'h' && node->kind == XDC_TYPE_POINTER
                             ? source_identity(p, node->name) : graph_type(p, id, false, 0);
                }
                else if (ok && display(p) && binding && !hidden && arg <= binding->parameter_count && arg <= sizeof(binding->pointer_kinds) && string_pointer_type(binding->pointer_kinds[arg - 1]))
                    ok = xdc_append(&p->text, string_pointer_type(binding->pointer_kinds[arg - 1]));
                else if (ok && !hidden && (!binding || !binding->variadic) && local_pointer_parameter(p, i, (unsigned)arg))
                    ok = xdc_append(&p->text, "void *");
                else if (ok) ok = value_type(p, n->inputs[arg], g->nodes[n->inputs[arg]].type);
            }
            if (ok && binding && binding->variadic) {
                if (declared > 1 || p->options->cplusplus) ok = xdc_append(&p->text, declared > 1 ? ", ..." : "...");
            }
            else if (ok && n->input_count == 1) ok = xdc_append(&p->text, "void");
            if (!ok || !xdc_append(&p->text, ");")) return false;
            if (binding && binding->leading_registers) {
                const char *where = binding->leading_registers;
                if (!xdc_append(&p->text, strchr(where, ',') ? " /* The first arguments are passed in " : " /* The first argument is passed in ") ||
                    !xdc_append(&p->text, where) || !xdc_append(&p->text, ". */")) return false;
            }
            if (!xdc_append(&p->text, "\n")) return false;
        }
    }
    if (!display(p))
        for (unsigned output = 0; output < 2; output++) {
            unsigned bits = output ? 64 : 32;
            for (unsigned input = 0; input < 2; input++)
                if (fp_conversions[input][output] &&
                    !xdc_printf(&p->text, "extern uint%u_t xdc_x86_cvtsi%u_f%u(uint%u_t);\n", bits, input ? 64 : 32, bits, input ? 64 : 32))
                    return false;
            for (unsigned input = 0; input < 2; input++)
                if (fp_to_integer[input][output] &&
                    !xdc_printf(&p->text, "extern uint%u_t xdc_x86_cvtt_f%u_i%u(uint%u_t);\n", bits, input ? 64 : 32, bits, input ? 64 : 32))
                    return false;
            if (fp_products[output] && !xdc_printf(&p->text, "extern uint%u_t xdc_x86_mul_f%u(uint%u_t, uint%u_t);\n", bits, bits, bits, bits)) return false;
            if (fp_sums[output] && !xdc_printf(&p->text, "extern uint%u_t xdc_x86_add_f%u(uint%u_t, uint%u_t);\n", bits, bits, bits, bits)) return false;
            if (fp_divisions[output] && !xdc_printf(&p->text, "extern uint%u_t xdc_x86_div_f%u(uint%u_t, uint%u_t);\n", bits, bits, bits, bits)) return false;
            if (fp_subtractions[output] && !xdc_printf(&p->text, "extern uint%u_t xdc_x86_sub_f%u(uint%u_t, uint%u_t);\n", bits, bits, bits, bits)) return false;
            if (fp_formats[output] && !xdc_printf(&p->text, "extern uint%u_t xdc_x86_convert_f%u_f%u(uint%u_t);\n", bits, output ? 32 : 64, bits, output ? 32 : 64))
                return false;
            if (fp_compares[output] && !xdc_printf(&p->text, "extern uint8_t xdc_x86_compare_f%u(uint%u_t, uint%u_t, unsigned);\n", bits, bits, bits)) return false;
            for (unsigned input = 0; input < 2; input++)
                if (fp_unsigned[input][output] &&
                    !xdc_printf(&p->text, "extern uint%u_t xdc_x86_cvtui%u_f%u(uint%u_t);\n", bits, input ? 64 : 32, bits, input ? 64 : 32))
                    return false;
        }
    if (!display(p))
        for (unsigned bits = 1; bits <= 64; bits++) {
            if (loads[bits] && (!xdc_printf(&p->text, "extern uint%u_t xdc_load_le_%u(uint64_t);\n", storage_bits(bits), bits))) return false;
            if (stores[bits] && (!xdc_printf(&p->text, "extern void xdc_store_le_%u(uint64_t, uint%u_t);\n", bits, storage_bits(bits)))) return false;
            if (shifts[bits] && !xdc_printf(&p->text,
                                            "static uint%u_t xdc_ashr_%u(uint%u_t x, unsigned n) {\n"
                                            "    uint64_t sign = (uint64_t)(x >> %u);\n"
                                            "    return (uint%u_t)((((uint64_t)x >> n) | (n ? (UINT64_C(0) - sign) << (%u - n) : 0)) & UINT64_C(0x%" PRIx64 "));\n}\n",
                                            storage_bits(bits), bits, storage_bits(bits), bits - 1, storage_bits(bits), bits, xdc_pc_width_mask(bits)))
                return false;
            /* Only analysis-proved nontrapping SDIV values reach source emission.
             * Unsigned magnitudes preserve two's-complement division without a
             * host signed cast, signed overflow, or dependence on host rounding. */
            if (divides[bits] &&
                !xdc_printf(&p->text,
                            "static uint%u_t xdc_sdiv_%u(uint%u_t x, uint%u_t y) {\n"
                            "    const uint64_t mask = UINT64_C(0x%" PRIx64 ");\n"
                            "    uint64_t a = (uint64_t)x & mask, b = (uint64_t)y & mask;\n"
                            "    uint64_t sa = a >> %u, sb = b >> %u;\n"
                            "    uint64_t am = sa ? (UINT64_C(0) - a) & mask : a;\n"
                            "    uint64_t bm = sb ? (UINT64_C(0) - b) & mask : b;\n"
                            "    uint64_t quotient = am / bm;\n"
                            "    return (uint%u_t)((sa ^ sb ? UINT64_C(0) - quotient : quotient) & mask);\n}\n",
                            storage_bits(bits), bits, storage_bits(bits), storage_bits(bits), xdc_pc_width_mask(bits), bits - 1, bits - 1, storage_bits(bits)))
                return false;
        }
    return true;
}
static bool all_paths_reach(const xdc_ir_graph *g, uint32_t block, uint32_t use, unsigned char *visited, unsigned depth)
{
    if (block == use) return true;
    if (block >= g->block_count || depth > 512) return false;
    if (visited[block]) return visited[block] == 2;
    visited[block] = 1;
    const xdc_ir_block *b = g->blocks + block;
    if (!b->successor_count) return false;
    for (unsigned e = 0; e < b->successor_count; e++)
        if (!all_paths_reach(g, b->successors[e], use, visited, depth + 1)) return false;
    visited[block] = 2;
    return true;
}
/* A read whose only use lies on its straight-line continuation (each block
 * has one successor, entered only from its predecessor) moves to that use
 * when no other source effect lies between the read and the use. */
static xdc_ir_type memory_type(source_printer *, xdc_ast_id, xdc_ir_type);
/* DISPLAY loads take the signedness of the declared integer object they read.
 * Computed once before any expression is built; bit widths never change. */
/* Bit 0: an unsigned interpretation (logical shift, unsigned compare,
 * zero extension); bit 1: a signed one. Register carriers (the x86 32-to-64
 * zero extension, same-width truncation back, copies) are looked through. */
static int load_signedness_hint(const source_printer *p, xdc_ir_id value, unsigned bits, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    int hint = 0;
    if (depth > 4) return 0;
    for (size_t u = 0; u < g->node_count && hint != 3; u++) {
        const xdc_ir_node *m = g->nodes + u;
        if (m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || !m->input_count || xdc_ir_resolve(g, m->inputs[0]) != value) continue;
        bool register_write = m->op == XDC_IR_ZEXT && bits == 32 && m->type.bits == 64;
        bool narrow_back = (m->op == XDC_IR_TRUNC || (m->op == XDC_IR_EXTRACT && !m->immediate)) && m->type.bits == bits;
        if (register_write || narrow_back || m->op == XDC_IR_COPY) {
            hint |= load_signedness_hint(p, (xdc_ir_id)u, bits, depth + 1);
            continue;
        }
        if (m->op == XDC_IR_LSHR || m->op == XDC_IR_ULT || m->op == XDC_IR_ULE || m->op == XDC_IR_ZEXT) hint |= 1;
        if (m->op == XDC_IR_ASHR || m->op == XDC_IR_SDIV || m->op == XDC_IR_SLT || m->op == XDC_IR_SLE || m->op == XDC_IR_SEXT) hint |= 2;
    }
    return hint;
}
/* Whether a value is, or carries, a pointer some declaration describes: an IR
 * pointer, a value a type binding declares a pointer, or a whole read of a
 * declared pointer object. Followed through the copies, extensions and joins
 * that carry a pointer without changing it, because the question is asked
 * before the passes that record a loop-carried pointer view run, and an answer
 * that depended on which pass had run would let one address take two types. */
static bool value_carries_pointer(source_printer *p, xdc_ir_id value, unsigned char *seen)
{
    const xdc_ir_graph *g = p->graph;
    if (value >= g->node_count || seen[value]) return false;
    seen[value] = 1;
    const xdc_ir_node *n = g->nodes + value;
    if (n->type.kind == XDC_IR_POINTER) return true;
    const xdc_source_type_binding *b = type_binding(p, value);
    if (b) {
        if (b->indirect) return true;
        const xdc_type_node *t = xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, b->type));
        if (t && t->kind == XDC_TYPE_POINTER) return true;
    }
    if (n->op == XDC_IR_LOAD && n->input_count > 1) {
        uint64_t delta;
        size_t local = local_address(p, value_ast(p, n->inputs[1]), &delta);
        const xdc_source_local_object *o = local == SIZE_MAX ? NULL : p->options->local_objects + local;
        const xdc_type_node *t = o && o->type != XDC_TYPE_NONE ? xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, o->type)) : NULL;
        if (t && t->kind == XDC_TYPE_POINTER) return true;
    }
    if (n->op == XDC_IR_PHI || n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT)
        for (unsigned i = 0; i < n->input_count; i++)
            if (value_carries_pointer(p, xdc_ir_resolve(g, n->inputs[i]), seen)) return true;
    return false;
}
/* Whether some declaration describes the storage an address names: a declared
 * local object or a piece of one, a declared global or a piece of one, or any
 * pointer whose declared type the printer spells beside it. What such bytes
 * mean at a width or an offset the layout has no scalar for -- a bitfield
 * container, padding, part of a wider element -- is that declaration's
 * business and not a default's. */
static bool declared_storage_address(source_printer *p, xdc_ast_id address, unsigned bits, unsigned char *seen, unsigned depth)
{
    if (address >= p->ast.count || depth > 128) return true; /* Unknown shape: no default. */
    if (depth == 0) {
        xdc_ast_id base;
        int64_t offset;
        uint64_t delta, object;
        if (pointer_offset(p, address, &base, &offset, 0)) return true;
        if (local_address(p, address, &delta) != SIZE_MAX) return true;
        if (global_object(p, address, bits, &object) != SIZE_MAX) return true;
    }
    const xdc_ast_expression *e = p->ast.expressions + address;
    /* The value the address is: a read of one is where a declaration can sit,
     * and the address inside that read is a different question already
     * answered for that read. */
    if (e->op == XDC_AST_LEAF || e->op == XDC_IR_LOAD) return e->source < p->graph->node_count && value_carries_pointer(p, xdc_ir_resolve(p->graph, e->source), seen);
    /* Displacement and width adjustments carry the base they are applied to. */
    if (e->op == XDC_IR_ADD || e->op == XDC_IR_SUB || e->op == XDC_IR_COPY || e->op == XDC_IR_TRUNC || e->op == XDC_IR_ZEXT || e->op == XDC_IR_SEXT)
        for (unsigned i = 0; i < e->input_count; i++)
            if (declared_storage_address(p, e->inputs[i], bits, seen, depth + 1)) return true;
    return false;
}
/* Whether an address establishes no integer view of its own at this width.
 * A view memory_type recovers from a declared object, member or pointee does
 * not follow the fallback it was asked with; one that merely echoes both
 * fallbacks recovers nothing at all. An address into storage a declaration
 * describes is not nothing even where it echoes (declared_storage_address). */
static bool undeclared_memory_view(source_printer *p, xdc_ast_id address, unsigned bits, unsigned char *seen)
{
    memset(seen, 0, p->graph->node_count ? p->graph->node_count : 1);
    if (declared_storage_address(p, address, bits, seen, 0)) return false;
    xdc_ir_type as_signed = memory_type(p, address, integer_type(bits, true));
    xdc_ir_type as_unsigned = memory_type(p, address, integer_type(bits, false));
    return as_signed.kind == XDC_IR_INTEGER && as_signed.bits == bits && as_signed.is_signed && !as_signed.numeric && as_unsigned.kind == XDC_IR_INTEGER &&
           as_unsigned.bits == bits && !as_unsigned.is_signed && !as_unsigned.numeric;
}
static bool recover_load_types(source_printer *p)
{
    /* The shadow graph only structures statements. Type recovery can
     * request a contextual address for a nested load, so its scratch
     * ASTs must share the original graph with the flow queries. */
    const xdc_ir_graph *g = p->graph;
    p->load_types = calloc(g->node_count ? g->node_count : 1, sizeof(*p->load_types));
    if (!p->load_types) return fail(p, "cannot allocate load type views", XDC_IR_NONE);
    xdc_ast scratch;
    if (!xdc_ast_init(&scratch, p->flow.graph, 100000)) return fail(p, "cannot allocate load type AST", XDC_IR_NONE);
    unsigned char *carried = calloc(g->node_count ? g->node_count : 1, 1);
    if (!carried) {
        xdc_ast_free(&scratch);
        return fail(p, "cannot allocate load type views", XDC_IR_NONE);
    }
    xdc_ast saved = p->ast;
    p->ast = scratch;
    bool ok = true;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || n->type.kind != XDC_IR_INTEGER || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        xdc_ast_id address = xdc_ast_value(&p->ast, n->inputs[1]);
        if (address == XDC_IR_NONE) {
            ok = false;
            break;
        }
        /* Consumers that interpret the bits (logical vs arithmetic shift,
         * signed vs unsigned compare/extension) select a union member. */
        xdc_ir_type want = n->type;
        int hint = load_signedness_hint(p, (xdc_ir_id)i, n->type.bits, 0);
        if (hint == 1) want.is_signed = false;
        else if (hint == 2) want.is_signed = true;
        /* Ghidra's base type for a one-byte integer is char. A byte read out
         * of memory that declares nothing is therefore signed and not
         * numeric whatever its consumers interpret; a use that reads it
         * unsigned is spelled with a cast at the use site, not by retyping
         * the read. */
        if (n->type.bits == 8 && undeclared_memory_view(p, address, 8, carried)) {
            want.is_signed = true;
            want.numeric = false;
        }
        xdc_ir_type recovered = memory_type(p, address, want);
        if (recovered.kind == XDC_IR_INTEGER && recovered.bits == n->type.bits && (recovered.is_signed != n->type.is_signed || recovered.numeric != n->type.numeric))
            p->load_types[i] = recovered;
    }
    if (!ok && p->ast.error) fail(p, p->ast.error, XDC_IR_NONE);
    free(carried);
    xdc_ast_free(&p->ast);
    p->ast = saved;
    p->ast.load_types = p->load_types;
    /* An implicit frame slot storing a signed view is itself signed. */
    if (ok && xdc_ast_init(&scratch, p->flow.graph, 100000)) {
        scratch.load_types = p->load_types;
        xdc_ast keep = p->ast;
        p->ast = scratch;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            xdc_ast_id address = xdc_ast_value(&p->ast, n->inputs[1]), value = xdc_ast_value(&p->ast, n->inputs[2]);
            if (address == XDC_IR_NONE || value == XDC_IR_NONE) break;
            uint64_t delta;
            size_t local = local_address(p, address, &delta);
            if (local < 64 && !delta && p->options->local_objects[local].type == XDC_TYPE_NONE && p->ast.expressions[value].type.kind == XDC_IR_INTEGER &&
                p->ast.expressions[value].type.is_signed)
                p->implicit_signed[local] = true;
        }
        /* Reads of a refined slot use its view as well. */
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->op != XDC_IR_LOAD || n->type.kind != XDC_IR_INTEGER || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            xdc_ast_id address = xdc_ast_value(&p->ast, n->inputs[1]);
            if (address == XDC_IR_NONE) break;
            uint64_t delta;
            size_t local = local_address(p, address, &delta);
            if (local < 64 && !delta && p->implicit_signed[local] && p->options->local_objects[local].size * 8 == n->type.bits) p->load_types[i] = local_scalar(p, local);
        }
        xdc_ast_free(&p->ast);
        p->ast = keep;
        for (size_t k = 0; k < p->options->local_count && k < 64; k++) {
            const xdc_source_local_object *o = p->options->local_objects + k;
            if (o->type != XDC_TYPE_NONE || !p->implicit_signed[k] || o->scalar.is_signed || o->name[0] != 'u') continue;
            const char *prefix = o->size == 1 ? "c" : o->size == 2 ? "s" : o->size == 4 ? "i" : "l";
            snprintf(p->implicit_names[k], sizeof(p->implicit_names[k]), "%s%s", prefix, o->name + 1);
        }
    }
    return ok;
}
/* Ghidra merges a parameter with the frame slot it is spilled to when the
 * incoming value has no other use: the slot is that variable. Requires one
 * full-width spill of a same-width integer parameter whose block dominates
 * every other access of the slot (same block: a later node). */
static bool parameter_slots(source_printer *p)
{
    const xdc_ir_graph *g = p->graph, *real = p->real_graph ? p->real_graph : g;
    xdc_ast scratch;
    if (!xdc_ast_init(&scratch, p->flow.graph, 100000)) return fail(p, scratch.error ? scratch.error : "parameter slot analysis", XDC_IR_NONE);
    scratch.load_types = p->load_types;
    xdc_ast keep = p->ast;
    p->ast = scratch;
    size_t *local_of = malloc(g->node_count * sizeof(*local_of));
    bool ok = local_of != NULL;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        local_of[i] = SIZE_MAX;
        if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        xdc_ast_id address = xdc_ast_value(&p->ast, n->inputs[1]);
        if (address == XDC_IR_NONE) {
            ok = false;
            break;
        }
        uint64_t delta = 0;
        size_t local = local_address(p, address, &delta);
        if (local != SIZE_MAX) local_of[i] = delta ? SIZE_MAX - 1 : local;
    }
    for (size_t k = 0; ok && k < p->options->local_count && k < 64; k++) {
        const xdc_source_local_object *o = p->options->local_objects + k;
        if (o->type != XDC_TYPE_NONE || o->scalar.kind != XDC_IR_INTEGER) continue;
        xdc_ir_id spill = XDC_IR_NONE, parameter = XDC_IR_NONE;
        bool valid = true;
        for (size_t i = 0; valid && i < g->node_count; i++)
            if (local_of[i] == k && g->nodes[i].op == XDC_IR_STORE) {
                xdc_ir_id value = xdc_ir_resolve(g, g->nodes[i].inputs[2]);
                xdc_ast_id stored = xdc_ast_value(&p->ast, value);
                if (stored < p->ast.count && p->ast.expressions[stored].op == XDC_AST_LEAF && p->ast.expressions[stored].source < g->node_count)
                    value = p->ast.expressions[stored].source;
                if (g->nodes[value].op != XDC_IR_PARAMETER) continue;
                if (spill != XDC_IR_NONE) valid = false;
                spill = (xdc_ir_id)i;
                parameter = value;
            }
        if (!valid || spill == XDC_IR_NONE) continue;
        const xdc_ir_node *pn = g->nodes + parameter;
        if (pn->type.kind != XDC_IR_INTEGER || pn->type.bits != o->size * 8 || g->nodes[g->nodes[spill].inputs[2]].type.bits != o->size * 8) continue;
        uint32_t home = g->nodes[spill].block;
        /* An assignment in a loop reinitializes the slot on each visit.
         * Merging it with the parameter would discard those resets. */
        if (home >= real->block_count || block_on_cycle(real, home)) continue;
        for (size_t i = 0; valid && i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (i == spill || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            if (local_of[i] == k || local_of[i] == SIZE_MAX - 1) {
                if (local_of[i] == SIZE_MAX - 1) continue;
                if (n->block == home ? i < spill : !xdc_ir_dominates(real, home, n->block)) valid = false;
                continue;
            }
            /* Every rendered root: effects, PHI inputs. */
            if (!source_effect(p, i) && !(n->op == XDC_IR_PHI && p->needed[i])) continue;
            for (size_t a = n->op == XDC_IR_PHI ? 0 : 1; valid && a < n->input_count; a++)
                if (ast_uses_parameter(p, xdc_ast_value(&p->ast, n->inputs[a]), parameter, 0)) valid = false;
        }
        for (size_t b = 0; valid && b < g->block_count; b++)
            if (g->blocks[b].reachable) {
                const xdc_ir_block *block = g->blocks + b;
                if ((block->condition != XDC_IR_NONE && ast_uses_parameter(p, xdc_ast_value(&p->ast, block->condition), parameter, 0)) ||
                    (block->result != XDC_IR_NONE && ast_uses_parameter(p, xdc_ast_value(&p->ast, block->result), parameter, 0)))
                    valid = false;
            }
        if (valid) {
            p->slot_parameter[k] = parameter + 1;
            p->slot_spill[k] = spill;
        }
    }
    free(local_of);
    xdc_ast_free(&p->ast);
    p->ast = keep;
    return ok || fail(p, "parameter slot analysis failed", XDC_IR_NONE);
}
/* Every effect consuming value (through unmaterialized pure arithmetic) runs
 * with memory state token, so a re-read there observes the same contents. */
/* Whether something printed reads the value through computations that have no
 * text of their own: a comparison is written from its operands. */
static bool flag_consumed(source_printer *p, xdc_ir_id value, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 8) return true;
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && ((g->blocks[b].condition != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].condition) == value) ||
                                       (g->blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].result) == value)))
            return true;
    for (size_t q, k = 0; next_reader(p, value, &k, &q);) {
        const xdc_ir_node *u = g->nodes + q;
        if (u->block == XDC_IR_NONE || !g->blocks[u->block].reachable) continue;
        if (p->needed[q] || source_effect(p, q) || (u->op != XDC_IR_PHI && flag_consumed(p, (xdc_ir_id)q, depth + 1))) return true;
    }
    return false;
}
/* Whether nothing between the memory state `token` and this effect may have
 * written the local. */
static bool unwritten_since(source_printer *p, xdc_ir_id effect, xdc_ir_id token)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + effect;
    if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE && n->op != XDC_IR_CALL) || !n->input_count) return true;
    xdc_ir_id at = xdc_ir_resolve(g, n->inputs[0]);
    int addressed = -1;
    for (size_t steps = 0; at != token; steps++) {
        if (at >= g->node_count || steps > g->node_count) return false;
        const xdc_ir_node *m = g->nodes + at;
        if (m->op != XDC_IR_STORE && m->op != XDC_IR_CALL) return false;
        if (m->op == XDC_IR_STORE && p->reread_local != SIZE_MAX && touches_local(p, at, p->reread_local)) return false;
        if (m->op == XDC_IR_CALL || !private_store(p, at)) {
            if (p->reread_local == SIZE_MAX) return false;
            if (addressed < 0) addressed = !local_unaddressed(p, p->reread_local);
            uint64_t delta;
            p->block = m->block;
            p->on_edge = false;
            if (addressed && (m->op == XDC_IR_CALL || local_address(p, value_ast(p, m->inputs[1]), &delta) == SIZE_MAX)) return false;
        }
        at = xdc_ir_resolve(g, m->inputs[0]);
    }
    return true;
}
static bool reread_safe(source_printer *p, xdc_ir_id value, xdc_ir_id token, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (depth > 24) return false;
    /* Within one question a value already followed gives nothing new. */
    if (!depth) {
        ++p->reread_walk;
        p->reread_local = SIZE_MAX;
        if (p->options->exact_negation && g->nodes[value].op == XDC_IR_LOAD) {
            uint64_t delta;
            const uint32_t block = p->block;
            const bool on_edge = p->on_edge;
            p->block = g->nodes[value].block;
            p->on_edge = false;
            p->reread_local = local_address(p, value_ast(p, g->nodes[value].inputs[1]), &delta);
            p->block = block;
            p->on_edge = on_edge;
        }
    }
    else if (p->reread[value] == p->reread_walk) return true;
    p->reread[value] = p->reread_walk;
    for (size_t q, k = 0; next_reader(p, value, &k, &q);) {
        const xdc_ir_node *u = g->nodes + q;
        if (u->block == XDC_IR_NONE || !g->blocks[u->block].reachable) continue;
        if (u->op == XDC_IR_PHI) {
            if (!p->needed[q] || xdc_ir_resolve(g, (xdc_ir_id)q) != q) continue;
            return false;
        }
        /* Unconsumed condition-code computations are never rendered. */
        if (u->type.bits == 1 && !source_effect(p, q) && !p->needed[q] &&
            (u->op == XDC_IR_ADD_CARRY || u->op == XDC_IR_ADD_OVERFLOW || u->op == XDC_IR_SUB_BORROW || u->op == XDC_IR_SUB_OVERFLOW || u->op == XDC_IR_EXTRACT) &&
            (!p->options->exact_negation || !flag_consumed(p, (xdc_ir_id)q, 0)))
            continue;
        bool same = false;
        for (size_t v = 0; v < g->variable_count; v++)
            if (!g->variable_bits[v] && xdc_ir_resolve(g, g->blocks[u->block].entry[v]) == token) same = true;
        if (!same || (p->options->exact_negation && !unwritten_since(p, (xdc_ir_id)q, token))) return false;
        if (!source_effect(p, q) && !reread_safe(p, (xdc_ir_id)q, token, depth + 1)) return false;
        /* A store that is not printed: the value is written where it is read back. */
        for (size_t r = 0; p->options->exact_negation && p->load_forward && u->op == XDC_IR_STORE && r < g->node_count; r++)
            if (p->load_forward[r] == q && !reread_safe(p, (xdc_ir_id)r, token, depth + 1)) return false;
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            const xdc_ir_block *block = g->blocks + b;
            bool uses = false;
            if (block->condition != XDC_IR_NONE && xdc_ir_resolve(g, block->condition) == value) uses = true;
            if (block->result != XDC_IR_NONE && xdc_ir_resolve(g, block->result) == value) uses = true;
            if (!uses) continue;
            bool same = false;
            for (size_t v = 0; v < g->variable_count; v++)
                if (!g->variable_bits[v] && xdc_ir_resolve(g, block->output[v]) == token) same = true;
            if (!same) return false;
        }
    return true;
}
/* A stack formal that nothing writes and whose address no call receives
 * holds its incoming value everywhere: a read of it is the formal. */
static bool immutable_formal(source_printer *p, size_t local)
{
    bool formal = false;
    for (size_t k = 0; k < p->options->stack_parameter_count; k++)
        if (p->options->stack_parameters[k] == local) formal = true;
    if (!formal) return false;
    const xdc_ir_graph *g = p->graph;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        p->block = n->block;
        uint64_t delta;
        if (n->op == XDC_IR_STORE && local_address(p, value_ast(p, n->inputs[1]), &delta) == local) return false;
        if (n->op == XDC_IR_CALL)
            for (size_t a = 1; a < n->input_count; a++)
                if (local_address(p, value_ast(p, n->inputs[a]), &delta) == local) return false;
    }
    return true;
}
static bool select_local_inline_loads(source_printer *p)
{
    if (!display(p)) return false;
    bool changed = false;
    const xdc_ir_graph *g = p->graph;
    /* Ghidra reads a named local variable at each use: a load of a whole
     * declared scalar local is re-read wherever memory is unchanged. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || !p->needed[i] || p->inline_load[i] || p->materialized[i] || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable ||
            (n->effects & XDC_IR_EFFECT_VOLATILE))
            continue;
        p->block = n->block;
        uint64_t delta;
        size_t local = local_address(p, value_ast(p, n->inputs[1]), &delta);
        if (local == SIZE_MAX) continue;
        const xdc_source_local_object *object = p->options->local_objects + local;
        const xdc_type_node *declared = object->type == XDC_TYPE_NONE ? NULL : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, object->type));
        /* A qword integer stack parameter can supply both argument
         * words of a switch. Re-read its immutable halves in place. */
        if ((delta == 0 || delta == 4) && object->size == 8 && n->type.bits == 32 && n->type.kind == XDC_IR_INTEGER &&
            declared && declared->kind == XDC_TYPE_INTEGER && immutable_formal(p, local)) {
            p->inline_load[i] = 1;
            changed = true;
            continue;
        }
        if (delta) continue;
        bool x87 = declared && declared->kind == XDC_TYPE_FLOAT && declared->float_format == XDC_FLOAT_X87_80 && n->type.bits == 80;
        /* A narrow stack formal read through its padded slot. */
        bool padded = object->size * 8 < n->type.bits && n->type.bits <= 64 && immutable_formal(p, local);
        if (object->size * 8 != n->type.bits && !x87 && !padded) continue;
        if (padded) {
            p->inline_load[i] = 1;
            changed = true;
            continue;
        }
        if (object->type != XDC_TYPE_NONE &&
            (!declared || (declared->kind != XDC_TYPE_INTEGER && declared->kind != XDC_TYPE_POINTER && declared->kind != XDC_TYPE_ENUM && !x87)))
            continue;
        if (reread_safe(p, (xdc_ir_id)i, xdc_ir_resolve(g, n->inputs[0]), 0) || immutable_formal(p, local)) {
            p->inline_load[i] = 1;
            changed = true;
        }
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || !p->needed[i] || p->inline_load[i] || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable ||
            (n->effects & XDC_IR_EFFECT_VOLATILE) || p->load_uses[i] != 1 || (p->load_conditional[i] & 1) || p->load_use_block[i] >= g->block_count)
            continue;
        /* An edge copy runs after every statement of its source block. */
        uint32_t use_block = p->load_use_block[i];
        xdc_ir_id use = (p->load_conditional[i] & 2) ? XDC_IR_NONE : p->load_use_node[i];
        uint32_t chain[64];
        size_t length = 0;
        uint32_t block = n->block;
        bool clear = true;
        uint64_t delta;
        p->block = n->block;
        p->on_edge = false;
        const size_t own = p->options->exact_negation ? local_address(p, value_ast(p, n->inputs[1]), &delta) : SIZE_MAX;
        for (;;) {
            if (length == 64) {
                clear = false;
                break;
            }
            chain[length++] = block;
            if (block == use_block) break;
            const xdc_ir_block *b = g->blocks + block;
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) {
                clear = false;
                break;
            }
            block = b->successors[0];
            if (g->blocks[block].predecessor_count != 1) {
                clear = false;
                break;
            }
        }
        if (!clear || (use_block == n->block && use != XDC_IR_NONE && use <= i)) continue;
        /* Only intervening statements can prevent inlining. Check the
         * path before resolving each store's forwarded loads. */
        for (size_t k = 0; k < g->node_count && clear; k++) {
            const xdc_ir_node *m = g->nodes + k;
            if (k == i || k == use || m->block == XDC_IR_NONE) continue;
            if ((m->block == n->block && k < i) || (m->block == use_block && use != XDC_IR_NONE && k > use)) continue;
            size_t c = 0;
            while (c < length && chain[c] != m->block) ++c;
            if (c == length || (private_store(p, k) && (own == SIZE_MAX || !touches_local(p, (xdc_ir_id)k, own))) || !source_effect(p, k)) continue;
            /* Another read consumed by the same statement evaluates there too. */
            if (m->op == XDC_IR_LOAD && !(m->effects & XDC_IR_EFFECT_VOLATILE) && p->load_uses[k] == 1 && p->load_use_block[k] == use_block && p->load_use_node[k] == use)
                continue;
            clear = false;
        }
        for (size_t k = 0; clear && k < g->node_count; k++)
            if (p->coalesced[k] != XDC_IR_NONE) {
                p->block = n->block;
                xdc_ast_id address = value_ast(p, n->inputs[1]);
                if (ast_uses_parameter(p, address, p->coalesced[k], 0)) clear = false;
            }
        if (clear && !read_crosses_update(p, (xdc_ir_id)i)) {
            p->inline_load[i] = 1;
            changed = true;
        }
    }
    /* A read whose only use lies in a dominated block reached with the same
     * memory state (no write on any path between) may be evaluated there. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || !p->needed[i] || p->inline_load[i] || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable ||
            (n->effects & XDC_IR_EFFECT_VOLATILE) || p->load_uses[i] != 1 || p->load_use_block[i] >= g->block_count || p->load_use_block[i] == n->block ||
            p->load_use_node[i] != XDC_IR_NONE || p->materialized[i] || !xdc_ir_dominates(g, n->block, p->load_use_block[i]))
            continue;
        uint32_t use_block = p->load_use_block[i];
        xdc_ir_id token = xdc_ir_resolve(g, n->inputs[0]);
        bool same = false;
        for (size_t v = 0; v < g->variable_count; v++)
            if (!g->variable_bits[v] && xdc_ir_resolve(g, g->blocks[use_block].output[v]) == token) same = true;
        for (size_t k = 0; same && k < g->node_count; k++)
            if (g->nodes[k].block == use_block && (g->nodes[k].op == XDC_IR_STORE || g->nodes[k].op == XDC_IR_CALL)) same = false;
        for (size_t k = 0; same && k < g->node_count; k++)
            if (p->coalesced[k] != XDC_IR_NONE) {
                p->block = n->block;
                xdc_ast_id address = value_ast(p, n->inputs[1]);
                if (ast_uses_parameter(p, address, p->coalesced[k], 0)) same = false;
            }
        if (same && !read_crosses_update(p, (xdc_ir_id)i)) {
            p->inline_load[i] = 1;
            changed = true;
        }
    }
    return changed;
}
static bool select_inline_load(source_printer *p)
{
    if (!p->acyclic) {
        /* A single header read may be evaluated in the loop condition when
         * its sole unconditional use is that test. No other header effect or
         * phi copy can intervene, and the read remains on every test visit. */
        bool changed = false;
        for (size_t loop = 0; loop < p->loops.loop_count; loop++) {
            source_loop_shape shape;
            if (!loop_shape(p, (uint32_t)loop, &shape)) continue;
            uint32_t block = p->loops.loops[loop].header;
            xdc_ir_id candidate = XDC_IR_NONE;
            bool allowed = true;
            for (;;) {
                for (size_t i, at_node = 0; next_in_block(p, block, &at_node, &i);) {
                    const xdc_ir_node *n = p->graph->nodes + i;
                    if (private_store(p, i)) continue;
                    if (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || fp_operation(n->op)) allowed = false;
                    if (n->op == XDC_IR_LOAD && p->needed[i]) {
                        if (candidate != XDC_IR_NONE || (n->effects & XDC_IR_EFFECT_VOLATILE) || p->load_uses[i] != 1 || p->load_use_block[i] != shape.test ||
                            p->load_conditional[i])
                            allowed = false;
                        candidate = (xdc_ir_id)i;
                    }
                }
                if (block == shape.test) break;
                block = p->graph->blocks[block].successors[0];
            }
            if (allowed && candidate != XDC_IR_NONE && !p->inline_load[candidate] && !read_crosses_update(p, candidate)) {
                p->inline_load[candidate] = 1;
                changed = true;
            }
        }
        return changed;
    }
    if (!display(p) && p->options->local_count) return false;
    xdc_ir_id candidate = XDC_IR_NONE;
    for (size_t i = 0; i < p->graph->node_count; i++) {
        const xdc_ir_node *n = p->graph->nodes + i;
        if (n->block == XDC_IR_NONE || !p->graph->blocks[n->block].reachable) continue;
        if (source_effect(p, i)) {
            if (n->op == XDC_IR_LOAD && !(n->effects & XDC_IR_EFFECT_VOLATILE) && p->load_uses[i] == 1 && !p->load_conditional[i]) candidate = (xdc_ir_id)i;
        }
    }
    if (candidate == XDC_IR_NONE) return false;
    const xdc_ir_node *load = p->graph->nodes + candidate;
    for (size_t i = 0; i < p->graph->node_count; i++) {
        const xdc_ir_node *n = p->graph->nodes + i;
        if (i == candidate || n->block == XDC_IR_NONE || !p->graph->blocks[n->block].reachable || private_store(p, i)) continue;
        if (!source_effect(p, i)) continue;
        /* Moving this read to its sole use cannot cross an effect: every
         * other effect either strictly precedes the original read or strictly
         * follows that use (dominated by the use, after it in its block). */
        bool before = n->block == load->block ? i < candidate : xdc_ir_dominates(p->graph, n->block, load->block);
        uint32_t use_block = p->load_use_block[candidate];
        xdc_ir_id use_node = p->load_use_node[candidate];
        bool after = use_block < p->graph->block_count &&
                     (n->block == use_block ? (use_node != XDC_IR_NONE && i > use_node) : xdc_ir_dominates(p->graph, use_block, n->block)) &&
                     (use_block != load->block || use_node == XDC_IR_NONE || use_node > candidate);
        if (!before && !after) return false;
    }
    p->block = load->block;
    xdc_ast_id address = value_ast(p, load->inputs[1]);
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->coalesced[i] != XDC_IR_NONE && ast_uses_parameter(p, address, p->coalesced[i], 0)) return false;
    unsigned char *visited = calloc(p->graph->block_count, 1);
    if (!visited) return false;
    bool allowed = all_paths_reach(p->graph, p->graph->nodes[candidate].block, p->load_use_block[candidate], visited, 0);
    free(visited);
    if (allowed) p->inline_load[candidate] = 1;
    return allowed;
}
/* Every path to the sole use must preserve execution and source variables.
 * This also permits a now-pure sign-split region after unsigned-FP recovery. */
static bool fp_inline_path(source_printer *p, uint32_t block, uint32_t use, xdc_ir_id producer, xdc_ir_id consumer, unsigned char *visited, size_t *work, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (block >= g->block_count || depth > 512 || !*work) return false;
    --*work;
    if (visited[block]) return visited[block] == 2;
    visited[block] = 1;
    for (size_t n = 0; n < g->node_count; n++) {
        if (!*work) return false;
        --*work;
        if (g->nodes[n].block != block || (block == g->nodes[producer].block && n <= producer) || (block == use && consumer != XDC_IR_NONE && n >= consumer)) continue;
        /* DISPLAY (Ghidra) orders FP results by data flow only: another pure
         * FP operation does not pin this one's position. */
        xdc_ir_op op = g->nodes[n].op;
        if (display(p) && (op == XDC_IR_FP_ADD || op == XDC_IR_FP_SUB || op == XDC_IR_FP_MUL || op == XDC_IR_FP_DIV || op == XDC_IR_FP_I_TO_F || op == XDC_IR_FP_F_TO_F ||
                           op == XDC_IR_FP_U_TO_F || op == XDC_IR_FP_FUSED || fp_math_name(op)))
            continue;
        /* Nor does a non-volatile read: it neither feeds nor observes the FP value. */
        if (display(p) && op == XDC_IR_LOAD && !(g->nodes[n].effects & XDC_IR_EFFECT_VOLATILE)) continue;
        if (source_effect(p, n)) return false;
    }
    if (block == use) {
        visited[block] = 2;
        return true;
    }
    const xdc_ir_block *b = g->blocks + block;
    if ((b->terminator != XDC_IR_JUMP && b->terminator != XDC_IR_BRANCH) || !b->successor_count) return false;
    for (unsigned e = 0; e < b->successor_count; e++)
        if (!edge_empty(p, block, b->successors[e]) || !fp_inline_path(p, b->successors[e], use, producer, consumer, visited, work, depth + 1)) return false;
    visited[block] = 2;
    return true;
}
/* DISPLAY can nest a single FP result into the next FP operation or return
 * only along an all-path, copy-free continuation. An intervening read, write,
 * call, or FP operation forbids the move, so independent operands never gain
 * an unspecified evaluation order. EXEC always retains ordered statements. */
/* A result merged into the variable of a phi is assigned to it. */
static bool fp_in_variable(const source_printer *p, xdc_ir_id id)
{
    if (p->phi_group[id] != id) return true;
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (i != id && p->needed[i] && p->phi_group[i] == id) return true;
    return false;
}
static bool select_inline_fp(source_printer *p)
{
    if (!display(p)) return false;
    const xdc_ir_graph *g = p->graph;
    bool changed = false;
    size_t work = 1000000;
    unsigned char *visited = calloc(g->block_count, 1);
    if (!visited) return false;
    for (size_t id = 0; id < g->node_count && work; id++) {
        const xdc_ir_node *producer = g->nodes + id;
        if (!fp_operation(producer->op) || !p->needed[id] || p->load_uses[id] != 1 || p->load_conditional[id] || fp_in_variable(p, (xdc_ir_id)id)) continue;
        uint32_t use = p->load_use_block[id];
        xdc_ir_id consumer = p->load_use_node[id];
        /* A store consumes the value without touching the FP environment. */
        /* A branch condition consumes it after every statement of its block. */
        if (use >= g->block_count ||
            (consumer == XDC_IR_NONE
                 ? g->blocks[use].terminator != XDC_IR_RETURN && g->blocks[use].terminator != XDC_IR_BRANCH
                 : consumer >= g->node_count || (!fp_operation(g->nodes[consumer].op) && g->nodes[consumer].op != XDC_IR_STORE && g->nodes[consumer].op != XDC_IR_CALL)))
            continue;
        if (!xdc_ir_dominates(g, producer->block, use) || (producer->block == use && consumer != XDC_IR_NONE && consumer <= id)) continue;
        memset(visited, 0, g->block_count);
        if (fp_inline_path(p, producer->block, use, (xdc_ir_id)id, consumer, visited, &work, 0)) {
            p->inline_fp[id] = 1;
            changed = true;
        }
    }
    free(visited);
    return changed;
}
static bool folded_store(const source_printer *p, xdc_ir_id store)
{
    if (p->forward_keep && store < p->graph->node_count && p->forward_keep[store]) return false;
    for (size_t i = 0; i < p->graph->node_count; i++)
        if (p->load_forward[i] == store) return true;
    return false;
}
/* The scalar local a store or load addresses as a whole, else SIZE_MAX. */
static size_t whole_local(source_printer *p, xdc_ir_id id)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    uint64_t delta;
    unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : p->graph->nodes[n->inputs[2]].type.bits;
    p->block = n->block;
    p->on_edge = false;
    size_t local = local_address(p, value_ast(p, n->inputs[1]), &delta);
    const xdc_type_node *t = local == SIZE_MAX || p->options->local_objects[local].type == XDC_TYPE_NONE
                                 ? NULL
                                 : xdc_type_get(p->options->types, xdc_type_unalias(p->options->types, p->options->local_objects[local].type));
    /* An x87 extended local holds its 80-bit value in padded storage. */
    bool x87 = t && t->kind == XDC_TYPE_FLOAT && t->float_format == XDC_FLOAT_X87_80 && bits == 80;
    if (local == SIZE_MAX || delta || (p->options->local_objects[local].size * 8 != bits && !x87) || p->options->local_objects[local].count) return SIZE_MAX;
    if (t && t->kind != XDC_TYPE_INTEGER && t->kind != XDC_TYPE_FLOAT && t->kind != XDC_TYPE_POINTER && t->kind != XDC_TYPE_ENUM) return SIZE_MAX;
    return local;
}
/* The local's address appears other than as a load address. */
static bool ast_reads_address(source_printer *p, xdc_ast_id id, size_t local, unsigned depth)
{
    if (id >= p->ast.count || depth > 256) return false;
    uint64_t delta;
    if (local_address(p, id, &delta) == local) return true;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_IR_LOAD) return false;
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_reads_address(p, e->inputs[i], local, depth + 1)) return true;
    return false;
}
static bool ast_contains_load(const source_printer *p, xdc_ast_id id, xdc_ir_id load, unsigned depth)
{
    if (id >= p->ast.count || depth > 256) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if ((e->op == XDC_IR_LOAD || e->op == XDC_AST_LEAF) && e->source == load) return true;
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_contains_load(p, e->inputs[i], load, depth + 1)) return true;
    return false;
}
/* A call result whose only use is the store that follows it, with no
 * rendered effect between, prints as one assignment (local = perfect(100)). */
static bool fuse_call_stores(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    if (!display(p)) return true;
    if (!p->call_store) p->call_store = malloc(g->node_count * sizeof(*p->call_store));
    if (!p->fused_store) p->fused_store = calloc(g->node_count, 1);
    if (!p->call_store || !p->fused_store) return fail(p, "cannot allocate call stores", XDC_IR_NONE);
    for (size_t i = 0; i < g->node_count; i++) {
        p->call_store[i] = XDC_IR_NONE;
        p->fused_store[i] = 0;
    }
    for (size_t c = 0; c < g->node_count; c++) {
        const xdc_ir_node *call = g->nodes + c;
        if (call->op != XDC_IR_CALL || call->type.kind != XDC_IR_INTEGER || !call->type.bits || call->block >= g->block_count || !g->blocks[call->block].reachable ||
            call->does_not_return)
            continue;
        xdc_ir_id store = XDC_IR_NONE;
        size_t uses = 0;
        for (size_t q, k = 0; next_reader(p, (xdc_ir_id)c, &k, &q);) {
            const xdc_ir_node *u = g->nodes + q;
            if (u->block >= g->block_count || !g->blocks[u->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)q) != q) continue;
            for (size_t a = 0; a < u->input_count; a++)
                if (xdc_ir_resolve(g, u->inputs[a]) == c) {
                    if (u->op == XDC_IR_STORE && a == 2 && !private_store(p, q)) store = (xdc_ir_id)q;
                    if (!(u->op == XDC_IR_MEMORY_CLOBBER || u->op == XDC_IR_FP_STATE_CLOBBER)) uses++;
                }
        }
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable && ((g->blocks[b].condition != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].condition) == c) ||
                                           (g->blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].result) == c)))
                uses++;
        if (store == XDC_IR_NONE || uses != 1 || folded_store(p, store) || g->nodes[g->nodes[store].inputs[2]].type.bits != call->type.bits) continue;
        /* Straight line from the call to the store with no other rendered effect. */
        uint32_t block = call->block;
        size_t after = c + 1;
        bool found = false, valid = true;
        for (unsigned steps = 0; valid && !found && steps < 64; steps++) {
            for (size_t i = after; valid && !found && i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->block != block) continue;
                if (i == store) {
                    found = true;
                    break;
                }
                if (source_effect(p, i) && !private_store(p, i) && !(n->op == XDC_IR_LOAD && !p->needed[i])) valid = false;
            }
            if (found || !valid) break;
            const xdc_ir_block *bk = g->blocks + block;
            if (bk->terminator != XDC_IR_JUMP || bk->successor_count != 1) {
                valid = false;
                break;
            }
            uint32_t next = bk->successors[0];
            if (g->blocks[next].predecessor_count != 1 || !edge_empty(p, block, next)) {
                valid = false;
                break;
            }
            block = next;
            after = 0;
        }
        if (!found || !valid) continue;
        if (p->for_skip && p->for_skip[store]) continue; /* A loop's own clause has it. */
        p->call_store[c] = store;
        p->fused_store[store] = 1;
    }
    return true;
}
/* The access addresses any byte of the local (whole or partial). */
static bool touches_local(source_printer *p, xdc_ir_id id, size_t local)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    uint64_t delta;
    p->block = n->block;
    p->on_edge = false;
    return local_address(p, value_ast(p, n->inputs[1]), &delta) == local;
}
/* The node is printed as a variable of its own, which hides what it is made
 * of from the text of whatever uses it: one of several addresses, say. */
static bool hides_operands(const source_printer *p, size_t i)
{
    const xdc_ir_node *n = p->graph->nodes + i;
    if (n->type.kind == XDC_IR_MEMORY || n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL) return false;
    return n->op == XDC_IR_PHI ? p->needed[i] : p->materialized[i];
}
/* No call argument, stored value, condition or result takes the local's address. */
static bool local_unaddressed(source_printer *p, size_t local)
{
    const xdc_ir_graph *g = p->graph;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block >= g->block_count || !g->blocks[n->block].reachable) continue;
        p->block = n->block;
        p->on_edge = false;
        size_t first = n->op == XDC_IR_CALL ? 1 : n->op == XDC_IR_STORE ? 2 : SIZE_MAX;
        for (size_t a = first; first != SIZE_MAX && a < n->input_count; a++)
            if (ast_reads_address(p, value_ast(p, n->inputs[a]), local, 0)) return false;
        if (!p->options->exact_negation) continue;
        /* It may be one of several that are chosen from before the access. */
        for (size_t a = 0; hides_operands(p, i) && a < n->input_count; a++)
            if (g->nodes[n->inputs[a]].type.kind != XDC_IR_MEMORY && ast_reads_address(p, value_ast(p, n->inputs[a]), local, 0)) return false;
        uint64_t delta = 0;
        if ((n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) && local_address(p, value_ast(p, n->inputs[1]), &delta) == SIZE_MAX && ast_reads_address(p, value_ast(p, n->inputs[1]), local, 0)) return false;
    }
    return true;
}
static bool ast_reads_local(source_printer *, xdc_ast_id, size_t, unsigned);
/* Whether the value's text reads memory where it stands: past a write, that
 * text gives something else. */
static bool reads_in_place(source_printer *p, xdc_ir_id id, unsigned depth)
{
    const xdc_ir_graph *g = p->graph;
    if (id >= g->node_count) return false;
    id = xdc_ir_resolve(g, id);
    const xdc_ir_node *n = g->nodes + id;
    if (depth > 24) return true;
    if (n->op == XDC_IR_PHI || n->op == XDC_IR_CALL || (p->materialized[id] && n->op != XDC_IR_LOAD && !fp_operation(n->op) && n->op != XDC_IR_BITCAST)) return false; /* A floating value may be put in line yet. */
    if (n->op == XDC_IR_LOAD) {
        if (p->load_forward && p->load_forward[id] != XDC_IR_NONE) return reads_in_place(p, g->nodes[p->load_forward[id]].inputs[2], depth + 1);
        if (!p->inline_load[id]) return false;
        uint64_t delta;
        p->block = n->block;
        p->on_edge = false;
        const size_t local = local_address(p, value_ast(p, n->inputs[1]), &delta);
        return local == SIZE_MAX || !immutable_formal(p, local);
    }
    for (size_t i = 0; i < n->input_count; i++)
        if (g->nodes[n->inputs[i]].type.kind != XDC_IR_MEMORY && reads_in_place(p, n->inputs[i], depth + 1)) return true;
    return false;
}
/* What local_unaddressed() found for each local, and the block it was left in.
 * An answer holds until something it is printed with changes: `round` counts. */
typedef struct unaddressed_answers {
    struct {
        size_t round;
        uint32_t block;
        bool answer;
    } *locals;
    size_t round;
} unaddressed_answers;
/* local_unaddressed() for every local in one walk: what a node hands on is
 * built once instead of once for each of them. */
static void unaddressed_all(source_printer *p, unaddressed_answers *kept)
{
    const xdc_ir_graph *g = p->graph;
    const size_t count = p->options->local_count;
    size_t open = count;
    for (size_t k = 0; k < count; k++) kept->locals[k].answer = true;
    for (size_t i = 0; open && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block >= g->block_count || !g->blocks[n->block].reachable) continue;
        p->block = n->block;
        p->on_edge = false;
        const bool merged = p->options->exact_negation && hides_operands(p, i);
        const size_t first = n->op == XDC_IR_CALL ? 1 : n->op == XDC_IR_STORE ? 2 : merged ? 0 : n->input_count;
        for (size_t a = first; open && a < n->input_count; a++) {
            if (merged && g->nodes[n->inputs[a]].type.kind == XDC_IR_MEMORY) continue;
            const xdc_ast_id value = value_ast(p, n->inputs[a]);
            for (size_t k = 0; k < count; k++)
                if (kept->locals[k].answer && ast_reads_address(p, value, k, 0)) kept->locals[k].answer = false, kept->locals[k].block = n->block, open--;
        }
        if (!open || !p->options->exact_negation || (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE)) continue;
        uint64_t delta = 0;
        const xdc_ast_id at = value_ast(p, n->inputs[1]);
        if (local_address(p, at, &delta) != SIZE_MAX) continue;
        for (size_t k = 0; k < count; k++)
            if (kept->locals[k].answer && ast_reads_address(p, at, k, 0)) kept->locals[k].answer = false, kept->locals[k].block = n->block, open--;
    }
    for (size_t k = 0; k < count; k++) {
        if (kept->locals[k].answer) kept->locals[k].block = p->block;
        kept->locals[k].round = kept->round;
    }
}
static bool kept_unaddressed(source_printer *p, unaddressed_answers *kept, size_t local)
{
    if (kept->locals[local].round != kept->round) unaddressed_all(p, kept);
    p->block = kept->locals[local].block;
    p->on_edge = false;
    return kept->locals[local].answer;
}
static bool fold_dead_stores_kept(source_printer *p, unaddressed_answers *kept)
{
    const xdc_ir_graph *g = p->graph;
    free(p->load_forward);
    p->load_forward = NULL;
    free(p->forward_keep);
    p->forward_keep = NULL;
    if (!display(p)) return true;
    p->load_forward = malloc(g->node_count * sizeof(*p->load_forward));
    p->forward_keep = calloc(g->node_count, 1);
    if (!p->load_forward || !p->forward_keep) return fail(p, "cannot allocate store folding", XDC_IR_NONE);
    for (size_t i = 0; i < g->node_count; i++) p->load_forward[i] = XDC_IR_NONE;
    for (size_t s1 = 0; s1 < g->node_count; s1++) {
        const xdc_ir_node *first = g->nodes + s1;
        if (first->op != XDC_IR_STORE || first->block >= g->block_count || !g->blocks[first->block].reachable || private_store(p, s1) ||
            (first->effects & XDC_IR_EFFECT_VOLATILE) || (p->for_skip && p->for_skip[s1]))
            continue;
        size_t local = whole_local(p, (xdc_ir_id)s1);
        if (local == SIZE_MAX || (p->options->exact_negation && !kept_unaddressed(p, kept, local))) continue;
        /* Straight-line successors: the rest of this block, then single-entry jumps. */
        uint32_t block = first->block;
        size_t after = s1 + 1;
        xdc_ir_id reread = XDC_IR_NONE, second = XDC_IR_NONE;
        bool valid = true;
        for (unsigned steps = 0; valid && second == XDC_IR_NONE && steps < 64; steps++) {
            for (size_t i = after; valid && second == XDC_IR_NONE && i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->block != block) continue;
                if (n->op == XDC_IR_LOAD) {
                    if (whole_local(p, (xdc_ir_id)i) == local) {
                        if (reread != XDC_IR_NONE) valid = false;
                        reread = (xdc_ir_id)i;
                    } else if (touches_local(p, (xdc_ir_id)i, local)) valid = false; /* Part of it is read. */
                    continue;
                }
                if (!source_effect(p, i) || private_store(p, i)) continue;
                if (n->op == XDC_IR_STORE && whole_local(p, (xdc_ir_id)i) == local && !(n->effects & XDC_IR_EFFECT_VOLATILE)) second = (xdc_ir_id)i;
                else valid = false;
            }
            if (!valid || second != XDC_IR_NONE) break;
            const xdc_ir_block *b = g->blocks + block;
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) {
                valid = false;
                break;
            }
            uint32_t next = b->successors[0];
            if (g->blocks[next].predecessor_count != 1 || !edge_empty(p, block, next) || xdc_loops_by_header(&p->loops, next) != XDC_IR_NONE) {
                valid = false;
                break;
            }
            block = next;
            after = 0;
        }
        if (!valid || second == XDC_IR_NONE || reread == XDC_IR_NONE || (p->for_skip && p->for_skip[second])) continue;
        p->block = g->nodes[second].block;
        p->on_edge = false;
        if (!ast_contains_load(p, value_ast(p, g->nodes[second].inputs[2]), reread, 0)) continue;
        p->load_forward[reread] = (xdc_ir_id)s1;
        kept->round++;
    }
    /* The last store to a local nothing else addresses: every later read on
     * its straight-line path to the return is that value, and the store has
     * no other observer (Ghidra copy-propagates an unaliased variable). */
    for (size_t s1 = 0; s1 < g->node_count; s1++) {
        const xdc_ir_node *first = g->nodes + s1;
        if (first->op != XDC_IR_STORE || first->block >= g->block_count || !g->blocks[first->block].reachable || private_store(p, s1) ||
            (first->effects & XDC_IR_EFFECT_VOLATILE) || folded_store(p, (xdc_ir_id)s1) || (p->for_skip && p->for_skip[s1]))
            continue;
        size_t local = whole_local(p, (xdc_ir_id)s1);
        if (local == SIZE_MAX || !kept_unaddressed(p, kept, local)) continue;
        uint32_t block = first->block;
        size_t after = s1 + 1;
        bool valid = true, ended = false, written = false;
        const bool in_place = reads_in_place(p, first->inputs[2], 0);
        xdc_ir_id reads[16];
        size_t count = 0;
        for (unsigned steps = 0; valid && !ended && steps < 256; steps++) {
            for (size_t i = after; valid && i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->block != block) continue;
                if (n->op == XDC_IR_LOAD && whole_local(p, (xdc_ir_id)i) == local) {
                    if (count == 16 || (in_place && written)) valid = false;
                    else reads[count++] = (xdc_ir_id)i;
                } else if ((n->op == XDC_IR_LOAD || (n->op == XDC_IR_STORE && !private_store(p, i))) && touches_local(p, (xdc_ir_id)i, local))
                    valid = false; /* Another write, or a partial access, of the local. */
                if (n->op == XDC_IR_CALL || n->op == XDC_IR_STORE) written = true;
            }
            const xdc_ir_block *b = g->blocks + block;
            if (b->terminator == XDC_IR_RETURN) {
                ended = true;
                break;
            }
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) {
                valid = false;
                break;
            }
            uint32_t next = b->successors[0];
            if (g->blocks[next].predecessor_count != 1 || !edge_empty(p, block, next) || xdc_loops_by_header(&p->loops, next) != XDC_IR_NONE) {
                valid = false;
                break;
            }
            block = next;
            after = 0;
        }
        if (!valid || !ended || !count) continue;
        for (size_t k = 0; k < count; k++) p->load_forward[reads[k]] = (xdc_ir_id)s1;
        kept->round++;
        /* A pure FP value stored only here is the variable's value at each
         * forwarded read: it prints at every read site. */
        xdc_ir_id value = xdc_ir_resolve(g, first->inputs[2]);
        size_t users = 0;
        for (size_t q = 0; value < g->node_count && fp_operation(g->nodes[value].op) && q < g->node_count; q++) {
            const xdc_ir_node *u = g->nodes + q;
            if (u->block >= g->block_count || !g->blocks[u->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)q) != q || u->op == XDC_IR_FP_STATE_AFTER)
                continue; /* The environment chain is not a value use. */
            for (size_t a = 0; a < u->input_count; a++)
                if (xdc_ir_resolve(g, u->inputs[a]) == value) {
                    users++;
                    /* Its bits: each reader of them is one of the value. */
                    size_t readers = 0;
                    for (size_t r = 0; p->options->exact_negation && u->op == XDC_IR_BITCAST && r < g->node_count; r++) {
                        const xdc_ir_node *w = g->nodes + r;
                        if (w->block >= g->block_count || !g->blocks[w->block].reachable || xdc_ir_resolve(g, (xdc_ir_id)r) != r) continue;
                        if (w->op == XDC_IR_PHI && !p->needed[r]) continue;
                        for (size_t k = 0; k < w->input_count; k++) readers += xdc_ir_resolve(g, w->inputs[k]) == q;
                    }
                    if (readers > 1) users += readers - 1;
                }
        }
        if (value < g->node_count && fp_operation(g->nodes[value].op) && users == 1 && p->inline_fp && !fp_in_variable(p, value)) p->inline_fp[value] = 1, kept->round++;
    }
    /* A store to an unaddressed local that the function writes again elsewhere.
     * Ghidra's copy propagation gives every read between this write and the
     * next one this store's value, and the store itself stays: the other write
     * is what keeps the variable alive, and its own reads still name it. The
     * pass above is the same propagation for the dead case, where the store
     * goes away with the reads it fed; the two do not overlap, because a local
     * written only once never reaches here.
     *
     * The walk is that pass's walk -- the rest of the block, then single-entry
     * jumps into a block that is not a loop header -- and it ends at the next
     * whole write of the local or where the straight-line path does, instead of
     * requiring a return. What it establishes is the same at every read it
     * collects: the read is on a single path out of this store with no write of
     * the local before it, and nothing takes the local's address, so the value
     * there is this store's value. A partial access of the local, or a read
     * another pass already forwarded, refuses the whole store rather than
     * forwarding part of it. */
    for (size_t s1 = 0; s1 < g->node_count; s1++) {
        const xdc_ir_node *first = g->nodes + s1;
        if (first->op != XDC_IR_STORE || first->block >= g->block_count || !g->blocks[first->block].reachable || private_store(p, s1) ||
            (first->effects & XDC_IR_EFFECT_VOLATILE) || folded_store(p, (xdc_ir_id)s1) || p->forward_keep[s1] || (p->for_skip && p->for_skip[s1]))
            continue;
        size_t local = whole_local(p, (xdc_ir_id)s1);
        if (local == SIZE_MAX || !kept_unaddressed(p, kept, local)) continue;
        /* Only a plain copy is forwarded: the stored value must be a leaf -- a
         * parameter, a register input, another variable or a constant -- with
         * no operation applied to it. This is the p-code COPY the effect is
         * named for, and it is as far as the corpus establishes the rule. The
         * corpus also pins the other side: a store whose value is a call's own
         * result keeps its read (`local = perfect(100); perf_ret = local;`),
         * since that definition is not a copy of anything and the call is
         * rendered by this very statement. Anything between the two -- a
         * computed value, a cast, a widened read -- is refused rather than
         * guessed, because nothing here says which way Ghidra prints it. */
        xdc_ast_id stored = value_ast(p, first->inputs[2]);
        p->block = first->block;
        p->on_edge = false;
        if (stored == XDC_IR_NONE || stored >= p->ast.count) continue;
        unsigned stored_op = p->ast.expressions[stored].op;
        if (stored_op != XDC_AST_LEAF && stored_op != XDC_IR_CONSTANT) continue;
        if (stored_op == XDC_AST_LEAF) {
            xdc_ir_id src = p->ast.expressions[stored].source;
            if (src >= g->node_count) continue;
            src = xdc_ir_resolve(g, src);
            if (src >= g->node_count || g->nodes[src].effects || g->nodes[src].op == XDC_IR_CALL) continue;
        }
        /* A stored value that reads the local would put the variable's own name
         * inside what replaces a read of it; such a store is left alone. */
        if (ast_reads_local(p, stored, local, 0)) continue;
        bool written_elsewhere = false;
        for (size_t k = 0; k < g->node_count && !written_elsewhere; k++) {
            const xdc_ir_node *m = g->nodes + k;
            if (k == s1 || m->op != XDC_IR_STORE || m->block >= g->block_count || !g->blocks[m->block].reachable || private_store(p, k)) continue;
            if (touches_local(p, (xdc_ir_id)k, local)) written_elsewhere = true;
        }
        if (!written_elsewhere) continue;
        uint32_t block = first->block;
        size_t after = s1 + 1;
        bool valid = true, stop = false;
        xdc_ir_id reads[16];
        size_t count = 0;
        for (unsigned steps = 0; valid && !stop && steps < 256; steps++) {
            for (size_t i = after; valid && !stop && i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                if (n->block != block) continue;
                if (n->op == XDC_IR_LOAD && whole_local(p, (xdc_ir_id)i) == local) {
                    if (count == 16 || p->load_forward[i] != XDC_IR_NONE) valid = false;
                    else reads[count++] = (xdc_ir_id)i;
                } else if (n->op == XDC_IR_STORE && !private_store(p, i) && whole_local(p, (xdc_ir_id)i) == local && !(n->effects & XDC_IR_EFFECT_VOLATILE)) stop = true;
                else if ((n->op == XDC_IR_LOAD || (n->op == XDC_IR_STORE && !private_store(p, i))) && touches_local(p, (xdc_ir_id)i, local))
                    valid = false; /* A partial access. */
            }
            if (!valid || stop) break;
            const xdc_ir_block *b = g->blocks + block;
            if (b->terminator != XDC_IR_JUMP || b->successor_count != 1) break;
            uint32_t next = b->successors[0];
            if (g->blocks[next].predecessor_count != 1 || !edge_empty(p, block, next) || xdc_loops_by_header(&p->loops, next) != XDC_IR_NONE) break;
            block = next;
            after = 0;
        }
        if (!valid || !count) continue;
        for (size_t k = 0; k < count; k++) p->load_forward[reads[k]] = (xdc_ir_id)s1;
        kept->round++;
        p->forward_keep[s1] = 1;
        kept->round++;
    }
    /* An exact widening of a floating constant is a literal cast: it prints
     * at each use (no rounding, no exception). */
    for (size_t i = 0; p->inline_fp && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_FP_F_TO_F || n->input_count != 2 || n->type.bits <= g->nodes[n->inputs[1]].type.bits) continue;
        xdc_ir_id in = xdc_ir_resolve(g, n->inputs[1]);
        if (in < g->node_count && g->nodes[in].op == XDC_IR_BITCAST) in = xdc_ir_resolve(g, g->nodes[in].inputs[0]);
        /* One merged into a variable is still assigned to it. */
        if (in < g->node_count && (g->nodes[in].op == XDC_IR_CONSTANT || (g->nodes[in].facts_reached && xdc_pc_bits_constant(g->nodes[in].facts))) && !(p->options->exact_negation && fp_in_variable(p, (xdc_ir_id)i))) p->inline_fp[i] = 1, kept->round++;
    }
    /* A local every store to which is folded never changes in the printed
     * program: its remaining reads print the variable itself. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || p->load_forward[i] != XDC_IR_NONE || p->inline_load[i] || n->block >= g->block_count || !g->blocks[n->block].reachable ||
            (n->effects & XDC_IR_EFFECT_VOLATILE))
            continue;
        size_t local = whole_local(p, (xdc_ir_id)i);
        if (local == SIZE_MAX || !kept_unaddressed(p, kept, local)) continue;
        bool folded = false, unfolded = false;
        for (size_t k = 0; k < g->node_count; k++) {
            const xdc_ir_node *m = g->nodes + k;
            if (m->op != XDC_IR_STORE || m->block >= g->block_count || !g->blocks[m->block].reachable || private_store(p, k)) continue;
            if (whole_local(p, (xdc_ir_id)k) != local) continue;
            if (folded_store(p, (xdc_ir_id)k)) folded = true;
            else unfolded = true;
        }
        /* A folded store may still be printed, as the assignment of a parameter. */
        if (folded && !unfolded && (!p->options->exact_negation || reread_safe(p, (xdc_ir_id)i, xdc_ir_resolve(g, n->inputs[0]), 0))) {
            p->inline_load[i] = 1;
            kept->round++;
            p->inline_marked = true;
        }
    }
    return true;
}
static bool fold_dead_stores(source_printer *p)
{
    unaddressed_answers kept = {calloc(p->options->local_count + 1, sizeof(*kept.locals)), 1};
    const bool done = kept.locals ? fold_dead_stores_kept(p, &kept) : fail(p, "cannot allocate store folding", XDC_IR_NONE);
    free(kept.locals);
    return done;
}
static bool ast_reads_local(source_printer *p, xdc_ast_id id, size_t local, unsigned depth)
{
    if (id >= p->ast.count || depth > 256) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_IR_LOAD && e->input_count) {
        uint64_t delta;
        if (local_address(p, e->inputs[0], &delta) == local && !delta) return true;
    }
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_reads_local(p, e->inputs[i], local, depth + 1)) return true;
    return false;
}

/* One exact scalar access of a declared local: offset 0 and matching width. */
static size_t exact_local(source_printer *p, xdc_ast_id address, unsigned bits)
{
    uint64_t delta;
    size_t local = local_address(p, address, &delta);
    if (local == SIZE_MAX || local >= 64 || delta || !bits || p->options->local_objects[local].size * 8 != bits) return SIZE_MAX;
    return local;
}
/* Whether an expression may be an address of this activation's frame. Any
 * value the taint did not model counts as one. */
static bool ast_frame_value(source_printer *p, xdc_ast_id id, unsigned depth)
{
    if (id >= p->ast.count || depth > 256) return true;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->source < p->graph->node_count && p->frame_value && p->frame_value[xdc_ir_resolve(p->graph, e->source)]) return true;
    /* A loaded value (or a call result) is not an address of this frame: no
     * frame address reached memory or a callee, which is what the taint and
     * the checks in frame_addresses_contained establish together. */
    if (e->op == XDC_IR_LOAD || e->op == XDC_IR_CALL) return false;
    for (unsigned i = 0; i < e->input_count; i++)
        if (ast_frame_value(p, e->inputs[i], depth + 1)) return true;
    return false;
}
/* No address of this frame reaches memory, a call or the result. Under the C
 * object model (the proof xdc_memory already uses for an unescaped frame) a
 * value that is not derived from the frame address then cannot designate any
 * byte of it, so such a read is disjoint from every declared local. */
static bool frame_addresses_contained(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    free(p->frame_value);
    p->frame_value = NULL;
    if (!p->options->local_count || p->options->local_count > 64 || !g->external_objects) return false;
    p->frame_value = calloc(g->node_count, 1);
    if (!p->frame_value) return false;
    for (size_t i = 0; i < p->options->local_count; i++) {
        xdc_ir_id base = p->options->local_objects[i].base;
        xdc_ast_id atom;
        int64_t offset;
        if (base >= g->node_count) return false;
        p->frame_value[xdc_ir_resolve(g, base)] = 1;
        p->block = g->nodes[base].block < g->block_count ? g->nodes[base].block : 0;
        p->on_edge = false;
        if (!pointer_offset(p, value_ast(p, base), &atom, &offset, 0)) return false;
        xdc_ir_id source = p->ast.expressions[atom].source;
        if (source >= g->node_count) return false;
        p->frame_value[xdc_ir_resolve(g, source)] = 1;
    }
    /* A LOAD or a call result is assumed not to be a frame address; the
     * checks below prove that assumption by refusing any frame address that
     * could have reached memory or a callee. */
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (p->frame_value[i] || n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL || n->type.kind == XDC_IR_MEMORY) continue;
            for (size_t k = 0; k < n->input_count; k++) {
                xdc_ir_id in = n->inputs[k];
                if (in < g->node_count && p->frame_value[xdc_ir_resolve(g, in)]) {
                    p->frame_value[i] = 1;
                    again = true;
                    break;
                }
            }
        }
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block >= g->block_count || !g->blocks[n->block].reachable) continue;
        /* A callee writes a frame address only if it was handed one, which
         * the CALL check below refuses; an unknown write of any other origin
         * is not accounted for. */
        if (n->op == XDC_IR_MEMORY_CLOBBER && !(n->input_count > 1 && n->inputs[1] < g->node_count && g->nodes[n->inputs[1]].op == XDC_IR_CALL)) return false;
        /* An unobservable store cannot hand a frame address back: nothing in
         * this function may read the bytes it wrote. */
        if (n->op == XDC_IR_STORE && !private_store(p, i) && n->input_count > 2 && n->inputs[2] < g->node_count && p->frame_value[xdc_ir_resolve(g, n->inputs[2])])
            return false;
        if (n->op == XDC_IR_CALL)
            for (size_t k = 0; k < n->input_count; k++)
                if (n->inputs[k] < g->node_count && p->frame_value[xdc_ir_resolve(g, n->inputs[k])]) return false;
    }
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (block->reachable && block->terminator == XDC_IR_RETURN && block->result != XDC_IR_NONE && block->result < g->node_count &&
            p->frame_value[xdc_ir_resolve(g, block->result)])
            return false;
    }
    return true;
}
/* Declared locals an expression reads. False: this footprint cannot be
 * stated, so nothing may be exchanged with the effect that holds it. */
static bool ast_read_locals(source_printer *p, xdc_ast_id id, uint64_t *locals, unsigned depth)
{
    if (id >= p->ast.count || depth > 256) return false;
    const xdc_ast_expression *e = p->ast.expressions + id;
    if (e->op == XDC_IR_LOAD && e->input_count) {
        if (e->source < p->graph->node_count && (p->graph->nodes[e->source].effects & XDC_IR_EFFECT_VOLATILE)) return false;
        size_t local = exact_local(p, e->inputs[0], e->type.bits);
        /* A read of memory that is no frame location at all needs no record:
         * where frame addresses are contained, no store to a declared local
         * can alias it, so it conflicts with nothing the clause moves. */
        if (local != SIZE_MAX) *locals |= UINT64_C(1) << local;
        else if (!p->frame_contained || ast_frame_value(p, e->inputs[0], 0)) return false;
    }
    for (unsigned i = 0; i < e->input_count; i++)
        if (!ast_read_locals(p, e->inputs[i], locals, depth + 1)) return false;
    return true;
}
/* The locals one rendered effect reads and writes. */
static bool effect_footprint(source_printer *p, xdc_ir_id id, uint64_t *reads, uint64_t *writes)
{
    const xdc_ir_graph *g = p->graph;
    const xdc_ir_node *n = g->nodes + id;
    if ((n->effects & XDC_IR_EFFECT_VOLATILE) || n->block >= g->block_count) return false;
    p->block = n->block;
    p->on_edge = false;
    if (n->op == XDC_IR_STORE) {
        if (n->input_count < 3 || n->inputs[2] >= g->node_count) return false;
        size_t local = exact_local(p, value_ast(p, n->inputs[1]), g->nodes[n->inputs[2]].type.bits);
        if (local == SIZE_MAX) return false;
        *writes |= UINT64_C(1) << local;
        return ast_read_locals(p, value_ast(p, n->inputs[2]), reads, 0);
    }
    if (n->op == XDC_IR_LOAD) return ast_read_locals(p, value_ast(p, id), reads, 0);
    return false;
}
/* Rendered effects of the straight-line chain ending at `block`, in order. */
static size_t chain_effects(source_printer *p, uint32_t block, xdc_ir_id *out, size_t max)
{
    const xdc_ir_graph *g = p->graph;
    uint32_t blocks[32];
    size_t depth = 0, count = 0;
    while (depth < 32 && block < g->block_count) {
        blocks[depth++] = block;
        const xdc_ir_block *b = g->blocks + block;
        if (b->predecessor_count != 1 || !edge_empty(p, b->predecessors[0], block)) break;
        const xdc_ir_block *before = g->blocks + b->predecessors[0];
        if (before->terminator != XDC_IR_JUMP || before->successor_count != 1) break;
        block = b->predecessors[0];
    }
    while (depth--) {
        for (size_t i = 0; i < g->node_count; i++) {
            if (g->nodes[i].block != blocks[depth] || private_store(p, i) || !source_effect(p, i)) continue;
            if (count >= max) return max + 1;
            out[count++] = (xdc_ir_id)i;
        }
    }
    return count;
}
/* A store whose local the for clause names runs at the end of the iteration
 * (or, for the initializer, immediately before the loop). Effects it would
 * then cross must be exchangeable with it: disjoint declared locals, no call
 * and no volatile access in between. */
static bool store_hoistable(source_printer *p, xdc_ir_id store, const xdc_ir_id *later, size_t count, size_t *out)
{
    if (p->graph->nodes[store].op != XDC_IR_STORE) return false;
    uint64_t reads = 0, writes = 0;
    if (!effect_footprint(p, store, &reads, &writes)) return false;
    for (size_t k = 0; k < count; k++) {
        uint64_t r = 0, w = 0;
        if (!effect_footprint(p, later[k], &r, &w)) return false;
        if ((writes & (r | w)) || (reads & w)) return false;
    }
    for (size_t i = 0; i < 64; i++)
        if (writes == (UINT64_C(1) << i)) {
            *out = i;
            return true;
        }
    return false;
}
/* Whether a store moved behind the copies of the edge from -> to would read
 * what one of them wrote. */
static bool edge_overwrites(source_printer *p, xdc_ir_id store, uint32_t to)
{
    size_t work = 100000;
    if (!p->options->exact_negation) return false;
    p->block = p->graph->nodes[store].block;
    p->on_edge = false;
    const xdc_ast_id value = value_ast(p, p->graph->nodes[store].inputs[2]), address = value_ast(p, p->graph->nodes[store].inputs[1]);
    for (size_t v = p->phi_begin[to]; v < p->phi_begin[to + 1]; v++) {
        xdc_ir_id storage = p->phis[v];
        if (!p->needed[storage]) continue;
        storage = source_storage(p, storage);
        if (copies_read_storage(p, value, &storage, 1, &work, 0) || copies_read_storage(p, address, &storage, 1, &work, 0)) return true;
    }
    return false;
}
static bool memory_for_loops(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    free(p->memory_for_init);
    free(p->memory_for_step);
    free(p->for_skip);
    free(p->memory_for_used);
    p->memory_for_init = p->memory_for_step = NULL;
    p->for_skip = p->memory_for_used = NULL;
    if (!display(p) || !p->loops.loop_count) return true;
    if (!p->memory_for_banned) p->memory_for_banned = calloc(p->loops.loop_count, 1);
    p->memory_for_used = calloc(p->loops.loop_count, 1);
    if (!p->memory_for_banned || !p->memory_for_used) return fail(p, "cannot allocate memory for loops", XDC_IR_NONE);
    p->memory_for_init = malloc(p->loops.loop_count * sizeof(xdc_ir_id));
    p->memory_for_step = malloc(p->loops.loop_count * sizeof(xdc_ir_id));
    p->for_skip = calloc(g->node_count, 1);
    if (!p->memory_for_init || !p->memory_for_step || !p->for_skip) return fail(p, "cannot allocate memory for loops", XDC_IR_NONE);
    p->frame_contained = frame_addresses_contained(p);
    for (size_t l = 0; l < p->loops.loop_count; l++) {
        const xdc_loop *loop = p->loops.loops + l;
        p->memory_for_init[l] = p->memory_for_step[l] = XDC_IR_NONE;
        if (loop->preheader == XDC_IR_NONE || loop->backedge_count != 1 || loop->header >= g->block_count) continue;
        /* The loop test: the header, or the first branch its jumps reach. */
        uint32_t test = loop->header;
        for (unsigned steps = 0; steps < 64 && test < g->block_count && g->blocks[test].terminator == XDC_IR_JUMP; steps++) test = g->blocks[test].successors[0];
        if (test >= g->block_count || g->blocks[test].condition == XDC_IR_NONE || !xdc_loops_contains(&p->loops, (uint32_t)l, test)) continue;
        if (p->memory_for_banned && p->memory_for_banned[l]) continue;
        /* The update is the latest store of the latch chain whose local the
         * test reads and which can be exchanged with the effects after it;
         * the initializer is the latest such store before the loop. */
        xdc_ir_id latch_chain[32], pre_chain[32];
        size_t latch_count = chain_effects(p, loop->backedges[0].from, latch_chain, 32);
        size_t pre_count = chain_effects(p, loop->preheader, pre_chain, 32);
        if (latch_count > 32 || pre_count > 32) continue;
        xdc_ir_id init = XDC_IR_NONE, step = XDC_IR_NONE, alone = XDC_IR_NONE;
        for (size_t j = latch_count; j-- > 0 && step == XDC_IR_NONE;) {
            size_t local;
            if (!store_hoistable(p, latch_chain[j], latch_chain + j + 1, latch_count - j - 1, &local) || edge_overwrites(p, latch_chain[j], loop->header)) continue;
            const xdc_ir_node *st = g->nodes + latch_chain[j];
            p->block = st->block;
            p->on_edge = false;
            if (!ast_reads_local(p, value_ast(p, st->inputs[2]), local, 0)) continue;
            p->block = test;
            p->on_edge = false;
            if (!ast_reads_local(p, xdc_ast_condition_at(&p->ast, &p->flow, test, g->blocks[test].condition, false), local, 0)) continue;
            /* The latest update that qualifies on its own, kept in case no
             * update of this loop has an initializer to pair with. */
            if (alone == XDC_IR_NONE) alone = latch_chain[j];
            for (size_t i = pre_count; i-- > 0 && init == XDC_IR_NONE;) {
                size_t first;
                if (store_hoistable(p, pre_chain[i], pre_chain + i + 1, pre_count - i - 1, &first) && first == local && !edge_overwrites(p, pre_chain[i], loop->header)) init = pre_chain[i];
            }
            if (init != XDC_IR_NONE) step = latch_chain[j];
        }
        /* The clause states `init; while (cond) { body; step; }`, and the
         * initializer is the one part of it the loop need not have: a variable
         * the test reads may have been set somewhere the clause cannot name --
         * before a branch the loop is only one arm of, say -- and Ghidra then
         * writes the clause without it. With the initializer omitted the clause
         * states exactly what the while form states, because `store_hoistable`
         * has already established that this update runs at the end of the
         * iteration. An update is never *taken* from a preheader this way: the
         * pairing above is tried first and keeps its answer, so a loop that
         * has an initializer renders exactly as it did. */
        if (step == XDC_IR_NONE) step = alone;
        if (step == XDC_IR_NONE) continue;
        p->memory_for_init[l] = init;
        p->memory_for_step[l] = step;
        p->for_skip[step] = 1;
        if (init != XDC_IR_NONE) p->for_skip[init] = 1;
    }
    return true;
}
static bool function_body_once(source_printer *p);
static bool fold_dead_stores(source_printer *p);
/* A memory for-loop candidate whose header was not rendered (another loop
 * form was chosen) must keep its statements: ban it and render again. */
/* The state every structuring attempt starts from. */
static void attempt_reset(source_printer *p, const xdc_ir_graph *g, size_t start)
{
    memset(p->emitted, 0, g->block_count);
    memset(p->cloned_phi, 0, g->node_count);
    memset(p->edge_temp_used, 0, g->node_count);
    memset(p->comment_done, 0, sizeof(p->comment_done));
    if (p->load_uses) memset(p->load_uses, 0, g->node_count * sizeof(*p->load_uses));
    p->used_callees = 0;
    p->used_values = 0;
    p->omitted_edge_from = p->omitted_edge_to = XDC_IR_NONE;
    /* A loop header printed by an abandoned attempt is not in the text. */
    if (p->memory_for_used) memset(p->memory_for_used, 0, p->loops.loop_count);
    p->text.size = start;
    if (p->text.data) p->text.data[start] = '\0';
}
static size_t count_gotos_n(const char *text, size_t size)
{
    size_t total = 0;
    for (size_t i = 0; i + 5 <= size; i++)
        if (!memcmp(text + i, "goto ", 5)) ++total;
    return total;
}
static size_t count_gotos(const char *text)
{
    return count_gotos_n(text, strlen(text));
}
/* The deepest indentation a rendering reaches, in spaces. */
static size_t deepest_indent(const char *text, size_t size)
{
    size_t deepest = 0, i = 0;
    while (i < size) {
        size_t spaces = 0;
        while (i + spaces < size && text[i + spaces] == ' ') spaces++;
        if (i + spaces < size && text[i + spaces] != '\n' && spaces > deepest) deepest = spaces;
        i += spaces;
        while (i < size && text[i] != '\n') i++;
        if (i < size) i++;
    }
    return deepest;
}
/* How deep a rendering may nest before it reads worse than a flat one,
 * whatever its jump count. Ghidra's own output across the 169 functions of
 * this project's corpus never exceeds four levels; this allows twice that,
 * and the measured case it exists to reject reached twenty-six. */
#define XDC_READABLE_INDENT 32u

static bool function_body(source_printer *p)
{
    p->used_data = p->pointer_data = p->direct_data = 0;
    memset(p->data_names, 0, sizeof(p->data_names));
    size_t start = p->text.size;
    /* Bans hold within one render request; a later render (after inline
     * decisions) may choose the for form again. */
    if (p->memory_for_banned) memset(p->memory_for_banned, 0, p->loops.loop_count);
    for (size_t attempt = 0; attempt <= p->loops.loop_count; attempt++) {
        if (!memory_for_loops(p) || !fold_dead_stores(p) || !fuse_call_stores(p) || !function_body_once(p)) return false;
        bool unused = false;
        for (size_t l = 0; p->memory_for_step && l < p->loops.loop_count; l++)
            if (p->memory_for_step[l] != XDC_IR_NONE && !p->memory_for_used[l]) {
                p->memory_for_banned[l] = 1;
                unused = true;
            }
        if (!unused) return true;
        p->text.size = start;
        if (p->text.data) p->text.data[start] = '\0';
    }
    return fail(p, "memory for-loop rendering did not converge", XDC_IR_NONE);
}
/* A tail printed inside a loop form carries no label; a jump to it needs one. */
static bool gotos_have_labels(const source_printer *p, size_t start)
{
    const char *text = p->text.data;
    size_t size = p->text.size;
    for (size_t i = start; i + 5 <= size; i++) {
        if (memcmp(text + i, "goto ", 5)) continue;
        size_t name = i + 5, length = 0;
        while (name + length < size && text[name + length] != ';') length++;
        bool found = false;
        for (size_t at = start; !found && at + length + 1 < size; at++) {
            if (at > start && text[at - 1] != '\n') continue;
            while (at < size && text[at] == ' ') at++;
            found = at + length + 1 < size && text[at + length] == ':' && !memcmp(text + at, text + name, length);
        }
        if (!found) return false;
    }
    return true;
}
static bool function_body_once(source_printer *p)
{
    const xdc_ir_graph *g = p->graph;
    bool ok = true;
    for (size_t i = 0; i < g->node_count; i++) {
        p->hoisted_phi[i] = XDC_IR_NONE;
        p->hoisted_rhs[i] = XDC_IR_NONE;
    }
    memset(p->emitted, 0, g->block_count);
    memset(p->load_uses, 0, g->node_count * sizeof(*p->load_uses));
    memset(p->load_conditional, 0, g->node_count);
    for (size_t i = 0; display(p) && i < g->block_count; ++i)
        if (g->blocks[i].reachable && g->blocks[i].assumed_cases &&
            !xdc_printf(&p->text, "    /* Jump table at 0x%" PRIx64 ", index range 0..%u assumed */\n",
                        g->blocks[i].address, g->blocks[i].assumed_cases - 1)) return false;
    if (display(p))
        for (size_t i = 0; ok && i < p->options->local_count; i++) {
            const xdc_source_local_object *object = p->options->local_objects + i;
            if (i < 64 && p->slot_parameter[i]) continue;
            bool formal = false;
            for (size_t k = 0; k < p->options->stack_parameter_count; k++)
                if (p->options->stack_parameters[k] == i) formal = true;
            if (formal) continue;
            ok = xdc_append(&p->text, "    ") &&
                 (!object->alignment || p->options->cplusplus ||
                  xdc_printf(&p->text, p->options->msvc_syntax ? "__declspec(align(%u)) " : "_Alignas(%u) ", object->alignment)) &&
                 (object->type == XDC_TYPE_NONE
                      ? type(p, local_scalar(p, i)) && declarator_space(p) && source_identity(p, local_name(p, i))
                      : graph_declaration(p, object->type, object->name) && (!object->count || xdc_printf(&p->text, " [%" PRIu64 "]", object->count))) &&
                 xdc_append(&p->text, object->initial_zero ? " = 0;\n" : ";\n");
        }
    else if (p->options->local_count) {
        ok = xdc_printf(&p->text, "    uint64_t xdc_frame_base = xdc_private_stack_allocate(UINT64_C(%" PRIu64 "), 16);\n", p->options->frame_bytes);
        if (ok && p->options->return_type.bits) ok = xdc_append(&p->text, "    ") && type(p, p->options->return_type) && xdc_append(&p->text, " xdc_return_value;\n");
    }
    for (size_t i = 0; ok && i < p->aggregate_argument_count; i++)
        ok = xdc_append(&p->text, "    ") && graph_type(p, p->aggregate_arguments[i].type, false, 0) && xdc_printf(&p->text, " %s;\n", p->aggregate_arguments[i].name);
    /* Ghidra declares every symbol of the function's own scope in its body,
     * including one mapped at a static address. */
    for (size_t i = 0; ok && display(p) && i < p->options->global_count; i++)
        if (p->options->globals[i].function_scope)
            ok = xdc_append(&p->text, "    ") && graph_declaration(p, p->options->globals[i].type, p->options->globals[i].name) && xdc_append(&p->text, ";\n");
    if (ok) ok = string_runs(p) && split_plans(p);
    /* Ghidra-style register inputs (in_REG, extraout_REG) are declared like locals.
     * Two calls that destroy the same register leave two different values, so
     * each has a name of its own, numbered as Ghidra does: extraout_R8,
     * extraout_R8_00, extraout_R8_01. Every rendering pass numbers them afresh. */
    if (ok && display(p) && p->register_inputs) {
        if (!p->register_input_order) p->register_input_order = malloc((g->node_count ? g->node_count : 1) * sizeof(*p->register_input_order));
        if (!p->register_input_order) return fail(p, "register input allocation failed", XDC_IR_NONE);
        memset(p->register_input_order, 0, g->node_count * sizeof(*p->register_input_order));
    }
    for (size_t i = 0; ok && display(p) && i < g->node_count; i++) {
        char input[64];
        if (!p->needed[i] || !register_input(p, (xdc_ir_id)i, input, sizeof(input))) continue;
        bool repeated = false;
        unsigned order = 0;
        for (size_t k = 0; k < i && !repeated; k++) {
            char earlier[64];
            if (!p->needed[k] || g->nodes[k].op != XDC_IR_UNDEFINED || g->nodes[k].origin.operand != g->nodes[i].origin.operand || !register_input(p, (xdc_ir_id)k, earlier, sizeof(earlier)) ||
                strncmp(earlier, "extraout_", 9))
                continue;
            if (g->nodes[k].origin.address == g->nodes[i].origin.address) {
                p->register_input_order[i] = p->register_input_order[k];
                repeated = true;
            } else if (p->register_input_order[k] >= order) order = p->register_input_order[k] + 1;
        }
        if (repeated) continue;
        if (!strncmp(input, "extraout_", 9)) {
            p->register_input_order[i] = order;
            if (!register_input(p, (xdc_ir_id)i, input, sizeof(input))) return false;
        }
        ok = xdc_append(&p->text, "    ") && type(p, g->nodes[i].type) && xdc_printf(&p->text, " %s;\n", input);
    }
    /* The caller's arguments stay where they are after va_end. */
    if (ok && p->options->variadic && p->options->parameter_count + p->options->stack_parameter_count) {
        const size_t registers = p->options->parameter_count, on_stack = p->options->stack_parameter_count;
        const char *last = on_stack ? p->options->local_objects[p->options->stack_parameters[on_stack - 1]].name : p->names[p->options->parameters[registers - 1]];
        unsigned bits = 64;
        for (size_t i = 0; i < g->node_count; i++)
            if (g->nodes[i].op == XDC_IR_SEGMENT_BASE && g->nodes[i].immediate == 2) bits = g->nodes[i].type.bits;
        ok = xdc_printf(&p->text, "    va_list va_args;\n    va_start(va_args, %s);\n    ", last) && type(p, integer_type(bits, false)) && xdc_append(&p->text, " va_area = (") &&
             type(p, integer_type(bits, false)) && xdc_printf(&p->text, ")va_args%s", p->options->variadic_member ? p->options->variadic_member : "") &&
             (!p->options->variadic_offset || xdc_printf(&p->text, " + %u", (unsigned)p->options->variadic_offset)) && xdc_append(&p->text, ";\n");
        /* System V x64 and ARM64: the arguments passed in registers. */
        for (unsigned area = 3; ok && area < 5; area++) {
            bool saved = false;
            for (size_t i = 0; i < g->node_count; i++)
                for (size_t k = 0; k < g->nodes[i].input_count; k++) saved = saved || (g->nodes[g->nodes[i].inputs[k]].op == XDC_IR_SEGMENT_BASE && g->nodes[g->nodes[i].inputs[k]].immediate == area);
            if (saved)
                ok = xdc_append(&p->text, "    ") && type(p, integer_type(bits, false)) && xdc_printf(&p->text, " %s = (", area == 3 ? "va_saved" : "va_vectors") && type(p, integer_type(bits, false)) &&
                     xdc_printf(&p->text, ")va_args%s;\n", area == 4 ? ".__vr_top" : *p->options->variadic_member == '.' ? ".__gr_top" : "->reg_save_area");
        }
        ok = ok && xdc_append(&p->text, "    va_end(va_args);\n");
    }
    /* Ghidra-style thread segment inputs are declared like locals. */
    for (unsigned segment = 0; ok && display(p) && segment < 2; segment++)
        for (size_t i = 0; i < g->node_count; i++)
            if (g->nodes[i].op == XDC_IR_SEGMENT_BASE && g->nodes[i].immediate == segment) {
                ok = xdc_append(&p->text, p->options->standard_types ? (segment ? "    int64_t in_GS_OFFSET;\n" : "    int64_t in_FS_OFFSET;\n")
                                                                     : (segment ? "    int8 in_GS_OFFSET;\n" : "    int8 in_FS_OFFSET;\n"));
                break;
            }
    for (size_t i = 0; ok && i < p->split_count; i++)
        for (unsigned k = 1; ok && k < p->splits[i].count; k++)
            if (p->splits[i].source != XDC_IR_NONE && !p->splits[i].disjoint)
                ok = xdc_append(&p->text, "    ") && type(p, p->splits[i].pieces[k].type) && xdc_printf(&p->text, " %s;\n", p->splits[i].temps[k]);
    if (ok && p->aggregate_result_name)
        ok = xdc_append(&p->text, "    ") && graph_type(p, p->options->result_type, false, 0) && xdc_printf(&p->text, " %s;\n", p->aggregate_result_name);
    for (size_t i = 0; ok && i < g->node_count; i++)
        if (p->needed[i] && !p->cloned_phi[i] && g->nodes[i].type.bits && !p->inline_load[i] && !p->inline_fp[i] &&
            !(p->merged && p->merged[i] != XDC_IR_NONE && p->names[i] && p->names[p->merged[i]] && !strcmp(p->names[i], p->names[p->merged[i]])) &&
            !(p->load_forward && g->nodes[i].op == XDC_IR_LOAD && p->load_forward[i] != XDC_IR_NONE) && !(p->call_store && p->call_store[i] != XDC_IR_NONE)) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->op == XDC_IR_CALL && n->block < g->block_count && returned_float_call(p, g->blocks + n->block) == i) continue;
            {
                char input[64];
                if (register_input(p, (xdc_ir_id)i, input, sizeof(input))) continue;
            } /* Declared as in_REG/extraout_REG. */
            if (p->coalesced[i] != XDC_IR_NONE) {
                if (n->op == XDC_IR_PHI && p->edge_temp_used[i])
                    ok = xdc_append(&p->text, "    ") && type(p, p->locals[i]) && xdc_printf(&p->text, " %s;\n", p->edge_names[i]);
                continue;
            }
            if (p->phi_group[i] != i) {
                if (n->op == XDC_IR_PHI && p->edge_temp_used[i])
                    ok = xdc_append(&p->text, "    ") && type(p, p->locals[i]) && xdc_printf(&p->text, " %s;\n", p->edge_names[i]);
                continue;
            }
            ok = xdc_append(&p->text, "    ") && value_declaration(p, (xdc_ir_id)i, node_type(p, (xdc_ir_id)i), p->names[i]);
            if (ok && n->op == XDC_IR_PHI && p->edge_temp_used[i]) ok = xdc_printf(&p->text, ", %s", p->edge_names[i]);
            if (ok) ok = xdc_append(&p->text, ";\n");
        }
    if (ok) {
        size_t start = p->text.size;
        p->block = 0;
        memset(p->comment_done, 0, sizeof(p->comment_done));
        memset(p->cloned_phi, 0, g->node_count);
        memset(p->edge_temp_used, 0, g->node_count);
        p->used_callees = 0;
        p->used_values = 0;
        p->omitted_edge_from = p->omitted_edge_to = XDC_IR_NONE;
        ok = p->loops.reducible && edge(p, XDC_IR_NONE, 0, 1) && structured(p, 0, XDC_IR_NONE, 1, 0);
        /* A second attempt that may label a block and jump to it, for the
         * shared tail two early-out arms both continue into. It is a separate
         * attempt rather than the first one's behaviour so a function that
         * structures unaided keeps the text it had.
         *
         * Succeeding is not on its own a reason to prefer it. Letting a jump
         * stand in for a shape the structurer does not take can nest an arm
         * far deeper than anything Ghidra prints -- measured on
         * `xwinobj.exe`'s FUN_140001200, twenty-six levels carrying eighteen
         * jumps, against the flat form's two levels and twenty-five. Both
         * renderings are correct, so the flat one is rendered too and the
         * better kept: fewer jumps wins, the shorter text breaks a tie, and
         * nesting past XDC_READABLE_INDENT loses outright. */
        char *structured_text = NULL;
        size_t structured_size = 0, structured_gotos = 0;
        if (!ok && !p->error && !p->ast.error && !p->flow.error && p->text.status == XXDECOMPILER_OK) {
            size_t labels = p->goto_count;
            attempt_reset(p, g, start);
            p->label_blocks = true;
            ok = p->loops.reducible && edge(p, XDC_IR_NONE, 0, 1) && structured(p, 0, XDC_IR_NONE, 1, 0);
            p->label_blocks = false;
            if (ok && !gotos_have_labels(p, start)) ok = false;
            if (ok) {
                drop_unused_block_labels(p, start);
                structured_size = p->text.size - start;
                structured_text = malloc(structured_size + 1);
                if (structured_text) {
                    memcpy(structured_text, p->text.data + start, structured_size);
                    structured_text[structured_size] = '\0';
                    structured_gotos = count_gotos(structured_text);
                } else ok = false;
            }
            if (!ok)
                while (p->goto_count > labels) p->goto_labels[--p->goto_count][0] = 0;
            /* Either way the flat form is rendered, so the two can be
             * compared; the structured one is restored if it reads better. */
            if (ok) {
                size_t keep_count = p->goto_count;
                attempt_reset(p, g, start);
                if (body(p)) {
                    drop_unused_block_labels(p, start);
                    size_t flat_size = p->text.size - start;
                    char *flat = p->text.data + start;
                    size_t flat_gotos = count_gotos_n(flat, flat_size);
                    bool prefer_flat = deepest_indent(structured_text, structured_size) > XDC_READABLE_INDENT || flat_gotos < structured_gotos ||
                                       (flat_gotos == structured_gotos && flat_size < structured_size);
                    if (!prefer_flat) {
                        p->text.size = start;
                        p->text.data[start] = '\0';
                        ok = xdc_append_n(&p->text, structured_text, structured_size);
                    }
                } else {
                    /* The flat form failed where the structured one did not. */
                    p->text.size = start;
                    p->text.data[start] = '\0';
                    p->goto_count = keep_count;
                    ok = xdc_append_n(&p->text, structured_text, structured_size);
                }
                free(structured_text);
                structured_text = NULL;
                if (ok) goto body_done;
            }
        }
        free(structured_text);
        if (!ok && !p->error && !p->ast.error && !p->flow.error && p->text.status == XXDECOMPILER_OK) {
            memset(p->cloned_phi, 0, g->node_count);
            p->text.size = start;
            p->text.data[start] = '\0';
            memset(p->load_uses, 0, g->node_count * sizeof(*p->load_uses));
            memset(p->edge_temp_used, 0, g->node_count);
            p->used_callees = 0;
            p->used_values = 0;
            memset(p->comment_done, 0, sizeof(p->comment_done));
            p->omitted_edge_from = p->omitted_edge_to = XDC_IR_NONE;
            if (p->memory_for_used) memset(p->memory_for_used, 0, p->loops.loop_count);
            ok = body(p);
            if (ok) drop_unused_block_labels(p, start);
        }
        {
        body_done:;
        }
    }
    return ok;
}
/* ---- Shadow CFG for irreducible flow (DISPLAY gotos) ---- */
typedef struct goto_shadow {
    xdc_ir_graph graph;
    uint32_t source[64], target[64];
    size_t count;
    uint32_t **owned;
    size_t owned_count;
} goto_shadow;
static void goto_shadow_free(goto_shadow *s)
{
    for (size_t i = 0; i < s->owned_count; i++) free(s->owned[i]);
    free(s->owned);
    free(s->graph.blocks);
    free(s->graph.dominators);
    memset(s, 0, sizeof(*s));
}
static bool goto_shadow_own(goto_shadow *s, uint32_t *array)
{
    uint32_t **grown = realloc(s->owned, (s->owned_count + 1) * sizeof(*grown));
    if (!grown) {
        free(array);
        return false;
    }
    s->owned = grown;
    s->owned[s->owned_count++] = array;
    return true;
}
/* Dominators of the shadow view (reachable successors from block 0). */
static bool goto_shadow_dominators(xdc_ir_graph *g)
{
    size_t n = g->block_count, words = (n + 63) / 64;
    uint32_t *order = malloc(n * sizeof(*order)), *index = malloc(n * sizeof(*index)), *idom = malloc(n * sizeof(*idom)), *stack = malloc(n * sizeof(*stack));
    unsigned char *state = calloc(n, 1);
    uint64_t *bits = calloc(n * words, sizeof(*bits));
    bool ok = order && index && idom && stack && state && bits;
    size_t count = 0, top = 0;
    if (ok) {
        /* Iterative DFS postorder. */
        uint32_t *next = calloc(n, sizeof(*next));
        ok = next != NULL;
        if (ok) {
            stack[top++] = 0;
            state[0] = 1;
        }
        while (ok && top) {
            uint32_t b = stack[top - 1];
            const xdc_ir_block *blk = g->blocks + b;
            if (next[b] < blk->successor_count) {
                uint32_t sb = blk->successors[next[b]++];
                if (sb < n && !state[sb] && g->blocks[sb].reachable) {
                    state[sb] = 1;
                    stack[top++] = sb;
                }
            } else {
                order[count++] = b;
                top--;
            }
        }
        free(next);
    }
    for (size_t i = 0; ok && i < n; i++) {
        index[i] = UINT32_MAX;
        idom[i] = UINT32_MAX;
    }
    for (size_t i = 0; ok && i < count; i++) index[order[i]] = (uint32_t)i;
    if (ok && count) {
        idom[0] = 0;
        for (bool changed = true; changed;) {
            changed = false;
            for (size_t k = count; k-- > 0;) {
                uint32_t b = order[k];
                if (b == 0) continue;
                uint32_t candidate = UINT32_MAX;
                const xdc_ir_block *blk = g->blocks + b;
                for (size_t j = 0; j < blk->predecessor_count; j++) {
                    uint32_t q = blk->predecessors[j];
                    if (q >= n || !g->blocks[q].reachable || index[q] == UINT32_MAX || idom[q] == UINT32_MAX) continue;
                    if (candidate == UINT32_MAX) {
                        candidate = q;
                        continue;
                    }
                    uint32_t x = candidate, y = q;
                    while (x != y) {
                        while (index[x] < index[y]) x = idom[x];
                        while (index[y] < index[x]) y = idom[y];
                    }
                    candidate = x;
                }
                if (candidate != UINT32_MAX && idom[b] != candidate) {
                    idom[b] = candidate;
                    changed = true;
                }
            }
        }
    }
    for (size_t b = 0; ok && b < n; b++) {
        g->blocks[b].immediate_dominator = XDC_IR_NONE;
        if (index[b] == UINT32_MAX || idom[b] == UINT32_MAX) continue;
        if (b) g->blocks[b].immediate_dominator = idom[b];
        for (uint32_t x = (uint32_t)b;; x = idom[x]) {
            bits[b * words + x / 64] |= UINT64_C(1) << (x % 64);
            if (x == 0 || idom[x] == x) break;
        }
    }
    free(order);
    free(index);
    free(idom);
    free(stack);
    free(state);
    if (!ok) {
        free(bits);
        return false;
    }
    free(g->dominators);
    g->dominators = bits;
    g->dominator_words = words;
    return true;
}
static bool goto_shadow_build(const xdc_ir_graph *real, goto_shadow *s)
{
    size_t n = real->block_count, total = n + 2 * s->count;
    xdc_ir_graph *g = &s->graph;
    for (size_t i = 0; i < s->owned_count; i++) free(s->owned[i]);
    s->owned_count = 0;
    free(g->blocks);
    free(g->dominators);
    *g = *real;
    g->dominators = NULL;
    g->blocks = calloc(total, sizeof(*g->blocks));
    if (!g->blocks) return false;
    memcpy(g->blocks, real->blocks, n * sizeof(*g->blocks));
    g->block_count = g->block_capacity = total;
    for (size_t e = 0; e < s->count; e++) {
        uint32_t u = s->source[e], v = s->target[e], stub = (uint32_t)(n + 2 * e), phantom = stub + 1;
        xdc_ir_block *ub = g->blocks + u, *vb = g->blocks + v;
        unsigned slot = 2;
        for (unsigned k = 0; k < ub->successor_count; k++)
            if (ub->successors[k] == v) {
                slot = k;
                break;
            }
        if (slot == 2) return false;
        ub->successors[slot] = stub;
        uint32_t *preds = malloc((vb->predecessor_count ? vb->predecessor_count : 1) * sizeof(*preds));
        if (!preds || !goto_shadow_own(s, preds)) return false;
        memcpy(preds, vb->predecessors, vb->predecessor_count * sizeof(*preds));
        bool replaced = false;
        for (size_t j = 0; j < vb->predecessor_count; j++)
            if (preds[j] == u && !replaced) {
                preds[j] = phantom;
                replaced = true;
            }
        if (!replaced) return false;
        vb->predecessors = preds;
        uint32_t *stub_preds = malloc(sizeof(*stub_preds));
        if (!stub_preds || !goto_shadow_own(s, stub_preds)) return false;
        stub_preds[0] = u;
        xdc_ir_block *sb = g->blocks + stub, *pb = g->blocks + phantom;
        memset(sb, 0, sizeof(*sb));
        sb->address = vb->address;
        sb->entry = sb->output = real->blocks[u].output;
        sb->predecessors = stub_preds;
        sb->predecessor_count = 1;
        sb->terminator = XDC_IR_NORETURN;
        sb->condition = sb->result = XDC_IR_NONE;
        sb->started = sb->reachable = true;
        sb->synthetic_parent = XDC_IR_NONE;
        *pb = *sb;
        pb->predecessors = NULL;
        pb->predecessor_count = 0;
        pb->reachable = false;
    }
    return goto_shadow_dominators(g);
}
/* Irreducible entries: in each cycle region with several entries, keep the
 * entry most edges reach (then the lowest block) and turn the edges into the
 * other entries into gotos. Repeat until the view is reducible. */
static bool goto_shadow_plan(const xdc_ir_graph *real, goto_shadow *s)
{
    const xdc_ir_graph *view = real;
    for (unsigned round = 0; round < 8; round++) {
        xdc_loops loops;
        bool reducible = xdc_loops_init(&loops, view, 0) && loops.reducible;
        xdc_loops_free(&loops);
        if (reducible) return round > 0;
        size_t n = view->block_count;
        uint32_t *idx = malloc(n * sizeof(*idx)), *low = malloc(n * sizeof(*low)), *comp = malloc(n * sizeof(*comp)), *stack = malloc(n * sizeof(*stack));
        uint32_t *work = malloc(n * sizeof(*work)), *next = calloc(n, sizeof(*next));
        unsigned char *on = calloc(n, 1);
        if (!idx || !low || !comp || !stack || !work || !next || !on) {
            free(idx);
            free(low);
            free(comp);
            free(stack);
            free(work);
            free(next);
            free(on);
            return false;
        }
        for (size_t i = 0; i < n; i++) idx[i] = comp[i] = UINT32_MAX;
        uint32_t counter = 0, components = 0;
        size_t top = 0, wtop = 0;
        /* Iterative Tarjan from block 0. */
        work[wtop++] = 0;
        idx[0] = low[0] = counter++;
        stack[top++] = 0;
        on[0] = 1;
        while (wtop) {
            uint32_t b = work[wtop - 1];
            const xdc_ir_block *blk = view->blocks + b;
            if (next[b] < blk->successor_count) {
                uint32_t sb = blk->successors[next[b]++];
                if (sb >= n || !view->blocks[sb].reachable) continue;
                if (idx[sb] == UINT32_MAX) {
                    idx[sb] = low[sb] = counter++;
                    stack[top++] = sb;
                    on[sb] = 1;
                    work[wtop++] = sb;
                } else if (on[sb] && idx[sb] < low[b]) low[b] = idx[sb];
            } else {
                wtop--;
                if (wtop && low[b] < low[work[wtop - 1]]) low[work[wtop - 1]] = low[b];
                if (low[b] == idx[b]) {
                    uint32_t x;
                    do {
                        x = stack[--top];
                        on[x] = 0;
                        comp[x] = components;
                    } while (x != b);
                    components++;
                }
            }
        }
        size_t added = 0;
        for (uint32_t c = 0; c < components; c++) {
            size_t members = 0;
            uint32_t one = UINT32_MAX;
            for (size_t b = 0; b < n; b++)
                if (comp[b] == c) {
                    members++;
                    one = (uint32_t)b;
                }
            if (members < 2) continue;
            uint32_t header = UINT32_MAX;
            size_t best = 0, entries = 0;
            for (size_t b = 0; b < n; b++)
                if (comp[b] == c) {
                    size_t outside = 0;
                    const xdc_ir_block *blk = view->blocks + b;
                    for (size_t j = 0; j < blk->predecessor_count; j++) {
                        uint32_t q = blk->predecessors[j];
                        if (q < n && view->blocks[q].reachable && comp[q] != c) outside++;
                    }
                    if (!outside && b != 0) continue;
                    entries++;
                    if (b == 0) outside = SIZE_MAX;
                    if (outside > best) {
                        best = outside;
                        header = (uint32_t)b;
                    }
                }
            (void)one;
            if (entries < 2) continue;
            for (size_t b = 0; b < n; b++)
                if (comp[b] == c && b != header) {
                    const xdc_ir_block *blk = view->blocks + b;
                    for (size_t j = 0; j < blk->predecessor_count; j++) {
                        uint32_t q = blk->predecessors[j];
                        if (q >= real->block_count || !view->blocks[q].reachable || comp[q] == c) continue;
                        if (s->count == 64) {
                            free(idx);
                            free(low);
                            free(comp);
                            free(stack);
                            free(work);
                            free(next);
                            free(on);
                            return false;
                        }
                        s->source[s->count] = q;
                        s->target[s->count] = (uint32_t)b;
                        s->count++;
                        added++;
                    }
                }
        }
        free(idx);
        free(low);
        free(comp);
        free(stack);
        free(work);
        free(next);
        free(on);
        if (!added || !goto_shadow_build(real, s)) return false;
        view = &s->graph;
    }
    return false;
}
/* DISPLAY: a typed object in the caller's argument area above the return
 * address (a stack parameter slot or an addressed caller-area local). */
static bool incoming_area_object(const xdc_source_print_options *options, const xdc_source_local_object *object, unsigned bits)
{
    return options->dialect == XDC_SOURCE_DISPLAY && object->type != XDC_TYPE_NONE && bits >= 16 && !(object->offset >> (bits - 1)) && (options->arguments_at_stack || object->offset >= bits / 8) &&
           object->offset < 0x1000 && object->size <= 0x1000 - object->offset;
}
/* The value under register views (truncation, zero extension, copies). */
static xdc_ir_id view_root(const xdc_ir_graph *g, xdc_ir_id id)
{
    id = xdc_ir_resolve(g, id);
    for (unsigned steps = 0; steps < 8 && id < g->node_count; steps++) {
        const xdc_ir_node *n = g->nodes + id;
        if ((n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_COPY) && n->input_count == 1) id = xdc_ir_resolve(g, n->inputs[0]);
        else break;
    }
    return id;
}
/* A conditional select used only as x - (select & -2^k): the bias of a
 * signed power-of-two remainder, rendered inside that idiom (x % 2^k). */
static bool remainder_bias_select(const source_printer *p, xdc_ir_id id)
{
    const xdc_ir_graph *g = p->graph;
    xdc_ir_id masked = XDC_IR_NONE;
    for (size_t u = 0; u < g->node_count; u++) {
        const xdc_ir_node *m = g->nodes + u;
        if (m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || m->op == XDC_IR_PHI) continue;
        for (size_t a = 0; a < m->input_count; a++)
            if (view_root(g, m->inputs[a]) == id) {
                if (m->op == XDC_IR_TRUNC || m->op == XDC_IR_ZEXT || m->op == XDC_IR_COPY) break;
                if (m->op != XDC_IR_AND || (masked != XDC_IR_NONE && masked != (xdc_ir_id)u)) return false;
                masked = (xdc_ir_id)u;
            }
    }
    if (masked == XDC_IR_NONE) return false;
    const xdc_ir_node *and_node = g->nodes + masked;
    unsigned w = and_node->type.bits;
    uint64_t mask = xdc_pc_width_mask(w);
    xdc_ir_id c = view_root(g, and_node->inputs[view_root(g, and_node->inputs[0]) == id]);
    if (g->nodes[c].op != XDC_IR_CONSTANT) return false;
    uint64_t low = (~g->nodes[c].immediate + 1) & mask;
    if (!low || (low & (low - 1)) || low < 2) return false;
    const xdc_ir_node *s = g->nodes + id;
    xdc_ir_id x = XDC_IR_NONE;
    for (unsigned arm = 1; arm < 3; arm++) {
        const xdc_ir_node *a = g->nodes + view_root(g, s->inputs[arm]);
        if (a->op == XDC_IR_ADD && a->input_count == 2)
            for (unsigned k = 0; k < 2; k++) {
                xdc_ir_id constant = view_root(g, a->inputs[k ^ 1]);
                if (g->nodes[constant].op == XDC_IR_CONSTANT && (g->nodes[constant].immediate & mask) == low - 1 &&
                    view_root(g, a->inputs[k]) == view_root(g, s->inputs[3 - arm]))
                    x = view_root(g, s->inputs[3 - arm]);
            }
    }
    if (x == XDC_IR_NONE) return false;
    for (size_t u = 0; u < g->node_count; u++) {
        const xdc_ir_node *m = g->nodes + u;
        if (m->op == XDC_IR_SUB && m->input_count == 2 && view_root(g, m->inputs[1]) == masked && view_root(g, m->inputs[0]) == x) return true;
    }
    return false;
}
/* The printer may discard a trial rendering. Use the final body to emit
 * only helpers it kept. Guards also let independently printed functions
 * share a translation unit. Use C unions so freestanding code need not
 * import memcpy. */
#define FP_COMPARE(real, width) \
    {"FLOAT" width "_COMPARE", "/* CF/PF/ZF in bits 0/1/2. Unordered sets all three. Floating exceptions are omitted. */\n" \
     "static uint8_t FLOAT" width "_COMPARE(" real " a, " real " b, int mode)\n" \
     "{\n    (void)mode;\n    return a < b ? 1 : a == b ? 4 : a > b ? 0 : 7;\n}\n"}
#define FP_BITS(real, word, width) \
    {"FLOAT" width "_BITS", "static " real " FLOAT" width "_BITS(" word " v) { union { " real " f; " word " u; } x; x.u = v; return x.f; }\n"}, \
    {"FLOAT" width "_RAW_BITS", "static " word " FLOAT" width "_RAW_BITS(" real " v) { union { " real " f; " word " u; } x; x.f = v; return x.u; }\n"}, \
    {"FLOAT" width "_ABS", "static " real " FLOAT" width "_ABS(" real " v) { union { " real " f; " word " u; } x; x.f = v; x.u &= ~(" word ")0 >> 1; return x.f; }\n"}, \
    FP_COMPARE(real, width)
static bool insert_header(xdc_buffer *text, size_t start, const xdc_buffer *header)
{
    const size_t size = text->size;
    if (!xdc_append_n(text, header->data, header->size)) return false;
    memmove(text->data + start + header->size, text->data + start, size - start);
    memcpy(text->data + start, header->data, header->size);
    return true;
}

static bool memory_declarations(source_printer *p, size_t start)
{
    xdc_buffer header;
    xdc_buffer_init(&header, p->text.limit);
    bool ok = xdc_append(&header, "/* Compile with -fno-strict-aliasing when may_alias is unavailable. */\n");
    for (unsigned i = 0; ok && i < sizeof(raw_types) / sizeof(*raw_types); ++i) {
        if (!(p->raw_types & (1u << i))) continue;
        const char *t = raw_types[i];
        ok = xdc_printf(&header, "#ifndef XDC_DEFINED_MEM_%s\n#define XDC_DEFINED_MEM_%s\n"
                                 "#if defined(__GNUC__) || defined(__clang__)\n"
                                 "typedef %s xdc_mem_%s __attribute__((__may_alias__, __aligned__(1)));\n"
                                 "#else\ntypedef %s xdc_mem_%s;\n#endif\n#endif\n", t, t, t, t, t, t);
    }
    if (!ok) p->text.status = header.status;
    else ok = insert_header(&p->text, start, &header);
    xdc_buffer_free(&header);
    return ok;
}

/* Data declarations use the final body's load inlining decisions. */
static bool data_declarations(source_printer *p, size_t start)
{
    xdc_buffer header;
    xdc_buffer_init(&header, p->text.limit);
    bool ok = true;
    for (unsigned i = 0; ok && i < 64 && p->data_names[i]; ++i) {
        const uint64_t bit = UINT64_C(1) << i;
        if (!(p->used_data & bit)) continue;
        if ((p->direct_data & bit) && p->data_sizes[i]) ok = xdc_printf(&header, "extern unsigned char %s[%zu];\n", p->data_names[i], p->data_sizes[i]);
        else ok = xdc_printf(&header, p->pointer_data & bit ? "extern void *%s;\n" : "extern unsigned char %s[];\n", p->data_names[i]);
    }
    if (!ok) p->text.status = header.status;
    else if (header.size) ok = insert_header(&p->text, start, &header);
    xdc_buffer_free(&header);
    return ok;
}
static bool float_definitions(xdc_buffer *text, size_t start)
{
    static const struct { const char *name, *definition; } helpers[] = {
        FP_BITS("float", "uint32_t", "4"),
        FP_BITS("double", "uint64_t", "8"),
        FP_COMPARE("long double", "10")
    };
    const char *body = text->data + start;
    xdc_buffer header;
    xdc_buffer_init(&header, text->limit);
    bool ok = (!strstr(body, "INFINITY") && !strstr(body, "NAN")) || strstr(text->data, "#include <math.h>") || xdc_append(&header, "#include <math.h>\n");
    if (strstr(body, "FLOAT")) {
        for (size_t i = 0; ok && i < sizeof(helpers) / sizeof(*helpers); ++i) {
            const char *name = helpers[i].name;
            const size_t length = strlen(name);
            for (const char *at = strstr(body, name); at; at = strstr(at + length, name)) {
                if (at[length] != '(' || (at != body && (isalnum((unsigned char)at[-1]) || at[-1] == '_'))) continue;
                ok = xdc_printf(&header, "#ifndef XDC_DEFINED_%s\n#define XDC_DEFINED_%s\n%s#endif\n", name, name, helpers[i].definition);
                break;
            }
        }
    }
    if (!ok) text->status = header.status;
    else if (header.size) ok = insert_header(text, start, &header);
    xdc_buffer_free(&header);
    return ok;
}
#undef FP_BITS
#undef FP_COMPARE

/* C allows a label only before a statement (until C23). */
static bool terminate_labels(xdc_buffer *text)
{
    /* The same label on consecutive lines is one label. */
    for (size_t line = 0; line < text->size;) {
        size_t end = line;
        while (end < text->size && text->data[end] != '\n') end++;
        size_t length = end - line + 1, next = end + 1;
        if (length > 2 && text->data[end - 1] == ':' && next + length <= text->size && !memcmp(text->data + line, text->data + next, length)) {
            memmove(text->data + next, text->data + next + length, text->size - (next + length));
            text->size -= length;
            text->data[text->size] = 0;
            continue;
        }
        line = next;
    }
    for (size_t i = 0; i + 1 < text->size; i++) {
        if (text->data[i] != ':' || text->data[i + 1] != '\n') continue;
        size_t next = i + 2;
        while (next < text->size && (text->data[next] == ' ' || text->data[next] == '\n')) next++;
        if (next >= text->size || text->data[next] != '}') continue;
        size_t tail = text->size - (i + 1);
        if (!xdc_append(text, " ;")) return false;
        memmove(text->data + i + 3, text->data + i + 1, tail);
        text->data[i + 1] = ' ';
        text->data[i + 2] = ';';
    }
    return true;
}
static xxdecompiler_status source_print_round(const xdc_ir_graph *g, const xdc_source_print_options *options, unsigned char *late, bool name_repeated, bool *again,
                                              xxdecompiler_result *result)
{
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!g || !options || !options->name || !g->finalized || g->error || (options->parameter_count && !options->parameters) ||
        (unsigned)options->dialect > XDC_SOURCE_DISPLAY || (options->type_binding_count && (!options->types || !options->type_bindings)) || options->global_count > 64 ||
        (options->global_count && (!options->types || !options->globals)) ||
        /* Frame extents are checked per object; caller-area objects need none. */
        options->local_count > 64 || (options->local_count && !options->local_objects) || options->callee_count > 64 || (options->callee_count && !options->callees) ||
        (options->stack_value_count && !options->stack_values) || options->stack_value_count > g->node_count || options->value_binding_count > 64 ||
        (options->value_binding_count && (!options->types || !options->value_bindings)) || (options->types && (!options->types->finalized || options->types->error)))
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid shared source request");
    if (options->types && options->result_type != XDC_TYPE_NONE) {
        const xdc_type_node *record = xdc_type_get(options->types, xdc_type_unalias(options->types, options->result_type));
        if (!record) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid source result type binding");
        if ((record->kind == XDC_TYPE_STRUCT || record->kind == XDC_TYPE_UNION || record->kind == XDC_TYPE_ARRAY) &&
            (record->kind != XDC_TYPE_STRUCT || options->return_type.kind != XDC_IR_INTEGER || options->return_type.bits != 64 ||
             (!xdc_x64_sysv_integer8_result(options->types, options->result_type) && !xdc_x86_msvc_integer8_result(options->types, options->result_type))))
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported register aggregate result layout");
    }
    for (size_t i = 0; i < options->callee_count; i++) {
        const xdc_source_callee_binding *binding = options->callees + i;
        if (binding->parameter_count > 31 || (binding->parameter_count && !binding->parameter_types) ||
            (binding->indirect_result && binding->result_type == XDC_TYPE_NONE) ||
            (binding->result_type != XDC_TYPE_NONE && (!options->types || !xdc_type_get(options->types, binding->result_type))))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid callee source binding");
        for (size_t j = 0; j < binding->parameter_count; j++)
            if (binding->parameter_types[j] != XDC_TYPE_NONE && (!options->types || !xdc_type_get(options->types, binding->parameter_types[j])))
                return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid callee parameter source binding");
        for (size_t j = 0; j < i; j++)
            if (options->callees[j].address == binding->address) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "duplicate callee source binding");
    }
    for (size_t i = 0; i < options->value_binding_count; i++) {
        const xdc_source_value_binding *binding = options->value_bindings + i;
        bool scalar = binding->value < g->node_count && scalar_named_type(options->types, binding->type, g->nodes[binding->value].type.bits);
        if (binding->value >= g->node_count || !binding->name || !*binding->name || (!scalar && !xdc_x64_sysv_integer8_result(options->types, binding->type)))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid named source value binding");
        const xdc_ir_node *node = g->nodes + binding->value;
        if (scalar) {
            /* A scalar lock names one retained LOAD (Ghidra's COPY root), or
             * (DISPLAY) the variable of a PHI or an operation result. */
            if ((node->op != XDC_IR_LOAD && (node->op == XDC_IR_BYTE_JOIN || node->op == XDC_IR_PARAMETER || node->op == XDC_IR_CONSTANT)) ||
                node->type.kind != XDC_IR_INTEGER || node->block == XDC_IR_NONE || node->block >= g->block_count || !g->blocks[node->block].reachable ||
                options->dialect != XDC_SOURCE_DISPLAY)
                return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "named scalar value has no retained load");
        } else if (node->op != XDC_IR_BYTE_JOIN || node->type.kind != XDC_IR_INTEGER || node->type.bits != 64 || node->effects || node->block == XDC_IR_NONE ||
                   node->block >= g->block_count || !g->blocks[node->block].reachable)
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "named source value has no reconstructed private definition");
        for (size_t j = 0; j < i; j++)
            if (options->value_bindings[j].value == binding->value || !strcmp(options->value_bindings[j].name, binding->name))
                return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "duplicate named source value binding");
        for (size_t j = 0; j < options->type_binding_count; j++)
            if (options->type_bindings[j].value == binding->value)
                return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "named source value has another type binding");
    }
    for (size_t i = 0; i < options->type_binding_count; i++) {
        const xdc_source_type_binding *binding = options->type_bindings + i;
        if (binding->value >= g->node_count || !xdc_type_get(options->types, binding->type))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid source type binding");
        for (size_t j = 0; j < i; j++)
            if (options->type_bindings[j].value == binding->value) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "duplicate source type binding");
    }
    if (options->stack_parameter_count && (options->dialect != XDC_SOURCE_DISPLAY || !options->stack_parameters || options->stack_parameter_count > 16))
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid stack parameter objects");
    for (size_t i = 0; i < options->stack_parameter_count; i++) {
        size_t index = options->stack_parameters[i];
        if (index >= options->local_count ||
            !incoming_area_object(options, options->local_objects + index, g->nodes[xdc_ir_resolve(g, options->local_objects[index].base)].type.bits))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid stack parameter objects");
        for (size_t j = 0; j < i; j++)
            if (options->stack_parameters[j] == index) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid stack parameter objects");
    }
    for (size_t i = 0; i < options->local_count; i++) {
        const xdc_source_local_object *object = options->local_objects + i;
        if (object->base >= g->node_count || g->nodes[xdc_ir_resolve(g, object->base)].op != XDC_IR_STACK_ADDRESS || !memchr(object->name, 0, sizeof(object->name)))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid local source object");
        bool implicit = object->type == XDC_TYPE_NONE;
        const xdc_type_node *type = implicit || !options->types ? NULL : xdc_type_get(options->types, xdc_type_unalias(options->types, object->type));
        uint64_t mask = xdc_pc_width_mask(g->nodes[object->base].type.bits), delta = (object->offset + options->frame_bytes) & mask;
        if ((implicit ? (options->dialect != XDC_SOURCE_DISPLAY ||
                         (object->scalar.kind != XDC_IR_INTEGER && object->scalar.kind != XDC_IR_POINTER &&
                          !(object->scalar.kind == XDC_IR_FLOAT && (object->size == 4 || object->size == 8))) ||
                         object->scalar.bits != object->size * 8 || (object->size != 1 && object->size != 2 && object->size != 4 && object->size != 8))
                      : (!type || !type->sized ||
                         (object->count ? !type->size || object->count > object->size / type->size || type->size * object->count != object->size
                                        : type->size != object->size))) ||
            !object->size || options->frame_bytes > mask || object->offset > mask ||
            (!incoming_area_object(options, object, g->nodes[object->base].type.bits) &&
             /* A home slot of a register argument used as a local. */
             !(implicit && g->nodes[object->base].type.bits == 64 && object->offset >= 8 && object->offset + object->size <= 40) && (delta >= options->frame_bytes || object->size > options->frame_bytes - delta)))
return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "local source object exceeds frame");
        for (size_t j = 0; j < i; j++) {
            const xdc_source_local_object *previous = options->local_objects + j;
            if (xdc_ir_resolve(g, previous->base) != xdc_ir_resolve(g, object->base) || !strcmp(previous->name, object->name) ||
                ((object->offset - previous->offset) & mask) < previous->size || ((previous->offset - object->offset) & mask) < object->size)
                return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "overlapping or incompatible local source objects");
        }
    }
    for (size_t i = 0; i < options->stack_value_count; i++) {
        const xdc_private_phi_slot *slot = options->stack_values + i;
        if (slot->value >= g->node_count || slot->root >= g->node_count || !slot->stores || g->nodes[slot->root].op != XDC_IR_STACK_ADDRESS ||
            !xdc_ir_address_bits(g, g->nodes[slot->root].type.bits) || (slot->offset & ~xdc_pc_width_mask(g->nodes[slot->root].type.bits)))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid promoted stack-slot identity");
        const xdc_ir_node *phi = g->nodes + slot->value;
        if (phi->op != XDC_IR_PHI || (phi->type.kind != XDC_IR_INTEGER && phi->type.kind != XDC_IR_POINTER) || phi->type.bits != slot->bits || !phi->block ||
            phi->block >= g->block_count || slot->incoming_count != phi->input_count || slot->incoming_count != g->blocks[phi->block].predecessor_count)
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid promoted stack-slot PHI");
        for (size_t j = 0; j < i; j++)
            if (options->stack_values[j].value == slot->value) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "duplicate promoted stack-slot PHI");
        for (size_t edge = 0; edge < slot->incoming_count; edge++) {
            if (!g->blocks[g->blocks[phi->block].predecessors[edge]].reachable) continue;
            xdc_ir_id id = slot->stores[edge];
            if (id >= g->node_count || g->nodes[id].op != XDC_IR_STORE || g->nodes[id].input_count != 3 || g->nodes[id].inputs[2] != phi->inputs[edge] ||
                !options->private_stores || !options->private_stores[id])
                return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid promoted stack-slot writer proof");
        }
    }
    if (options->stack_value_count) {
        xdc_memory memory;
        bool valid = xdc_memory_init(&memory, g, NULL, 0, 1000000);
        for (size_t i = 0; valid && i < options->stack_value_count; i++) {
            const xdc_private_phi_slot *slot = options->stack_values + i;
            const xdc_ir_node *phi = g->nodes + slot->value;
            for (size_t edge = 0; valid && edge < slot->incoming_count; edge++) {
                if (!g->blocks[g->blocks[phi->block].predecessors[edge]].reachable) continue;
                const xdc_ir_node *writer = g->nodes + slot->stores[edge];
                xdc_memory_address address;
                valid = xdc_memory_resolve_address(&memory, writer->inputs[1], &address) && address.kind == XDC_MEMORY_STACK_RELATIVE && address.base == slot->root &&
                        address.bits == g->nodes[slot->root].type.bits && address.offset == slot->offset && g->nodes[writer->inputs[2]].type.kind == XDC_IR_INTEGER &&
                        g->nodes[writer->inputs[2]].type.bits == slot->bits;
            }
        }
        xdc_memory_free(&memory);
        if (!valid) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "promoted stack-slot writer address disagrees with identity");
    }
    bool aggregate_parameters = false;
    for (size_t i = 0; i < options->type_binding_count; i++) {
        const xdc_source_type_binding *binding = options->type_bindings + i;
        const xdc_ir_node *node = g->nodes + binding->value;
        const xdc_type_node *type = xdc_type_get(options->types, xdc_type_unalias(options->types, binding->type));
        if (node->op == XDC_IR_PARAMETER && !binding->indirect && type &&
            (type->kind == XDC_TYPE_STRUCT || type->kind == XDC_TYPE_UNION || type->kind == XDC_TYPE_ARRAY)) {
            if (node->type.kind != XDC_IR_INTEGER || node->type.bits != 64 || !xdc_x64_sysv_integer8_parameter(options->types, binding->type))
                return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported register aggregate parameter layout");
            aggregate_parameters = true;
        }
    }
    /* DISPLAY: an irreducible graph is structured over a shadow view in which
     * irreducible entry edges become gotos; values still use the real graph. */
    goto_shadow shadow;
    memset(&shadow, 0, sizeof(shadow));
    const xdc_ir_graph *real = g;
    if (options->dialect == XDC_SOURCE_DISPLAY && goto_shadow_plan(g, &shadow)) g = &shadow.graph;
    else goto_shadow_free(&shadow);
    source_printer p = {0};
    p.pointer_literal = XDC_TYPE_NONE;
    p.pointer_destination = XDC_TYPE_NONE;
    p.narrow_operands[0] = p.narrow_operands[1] = XDC_IR_NONE;
    p.omitted_phi = XDC_IR_NONE;
    p.slice_load_address = XDC_IR_NONE;
    p.aggregate_parameters = aggregate_parameters;
    p.current_statement = XDC_IR_NONE;
    p.graph = g;
    p.options = options;
    p.failed_value = XDC_IR_NONE;
    p.late = late;
    p.name_repeated = name_repeated;
    p.real_graph = real;
    p.real_blocks = real->block_count;
    p.shadowed = g != real;
    p.goto_count = p.shadowed ? shadow.count : 0;
    for (size_t i = 0; i < p.goto_count; i++) {
        p.goto_source[i] = shadow.source[i];
        p.goto_target[i] = shadow.target[i];
    }
    xdc_buffer_init(&p.text, options->output_limit ? options->output_limit : 1048576);
    p.materialized = calloc(g->node_count, 1);
    p.cloned_phi = calloc(g->node_count, 1);
    if (p.materialized)
        for (size_t i = 0; i < options->value_binding_count; i++) p.materialized[options->value_bindings[i].value] = 1;
    if (p.materialized)
        for (size_t i = 0; i < g->node_count; i++)
            if (conditional_select(&p, (xdc_ir_id)i) && !remainder_bias_select(&p, (xdc_ir_id)i)) p.materialized[i] = 1;
    p.names = calloc(g->node_count, sizeof(*p.names));
    p.edge_names = calloc(g->node_count, sizeof(*p.edge_names));
    p.needed = calloc(g->node_count, 1);
    p.edge_temp_used = calloc(g->node_count, 1);
    p.inline_fp = calloc(g->node_count, 1);
    p.marking = calloc(g->node_count, 1);
    p.reread = calloc(g->node_count, sizeof(*p.reread));
    p.marked = calloc(g->node_count, sizeof(*p.marked));
    p.marked_type = calloc(g->node_count, sizeof(*p.marked_type));
    p.inline_load = calloc(g->node_count, 1);
    p.locals = calloc(g->node_count, sizeof(*p.locals));
    p.coalesced = malloc(g->node_count * sizeof(*p.coalesced));
    p.phi_group = malloc(g->node_count * sizeof(*p.phi_group));
    p.phi_begin = calloc(g->block_count + 1, sizeof(*p.phi_begin));
    p.phis = malloc(g->node_count * sizeof(*p.phis));
    p.hoisted_phi = malloc(g->node_count * sizeof(*p.hoisted_phi));
    p.hoisted_rhs = malloc(g->node_count * sizeof(*p.hoisted_rhs));
    p.emitted = calloc(g->block_count, 1);
    p.acyclic = is_acyclic(g);
    for (size_t i = 0; i < options->comment_count && i < 64; i++) {
        /* The block starting at the instruction, else the block of any node
         * the instruction produced. */
        uint64_t at = options->comments[i].address;
        p.comment_block[i] = XDC_IR_NONE;
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable && g->blocks[b].synthetic_parent == XDC_IR_NONE && g->blocks[b].address == at) {
                p.comment_block[i] = (uint32_t)b;
                break;
            }
        for (size_t n = 0; p.comment_block[i] == XDC_IR_NONE && n < g->node_count; n++)
            if (g->nodes[n].origin.address == at && g->nodes[n].block != XDC_IR_NONE && g->blocks[g->nodes[n].block].reachable) p.comment_block[i] = g->nodes[n].block;
    }
    p.load_use_node = malloc(g->node_count * sizeof(*p.load_use_node));
    p.load_uses = calloc(g->node_count, sizeof(*p.load_uses));
    p.load_use_block = calloc(g->node_count, sizeof(*p.load_use_block));
    p.load_conditional = calloc(g->node_count, 1);
    bool ok = p.cloned_phi && p.hoisted_rhs && p.phi_begin && p.phis && p.materialized && p.edge_temp_used && p.hoisted_phi && p.inline_fp && p.load_use_node &&
              p.names && p.edge_names && p.needed && p.marking && p.marked && p.marked_type && p.reread && p.inline_load && p.locals && p.coalesced && p.phi_group && p.emitted && p.load_uses &&
              p.load_use_block && p.load_conditional && xdc_ast_init(&p.ast, real, 100000) && xdc_flow_init(&p.flow, real, 1000000) && xdc_loops_init(&p.loops, g, 0) &&
              (!p.shadowed || xdc_flow_init(&p.join_flow, g, 1000000)) && index_readers(&p);
    if (ok) {
        for (size_t i = 0; i < g->node_count; i++)
            if (g->nodes[i].op == XDC_IR_PHI) {
                uint32_t block = g->nodes[i].block;
                if (block >= g->block_count || g->nodes[i].input_count != g->blocks[block].predecessor_count + (block == 0)) {
                    ok = fail(&p, "invalid source PHI topology", (xdc_ir_id)i);
                    break;
                }
                p.phi_begin[block + 1]++;
                bool entry = g->nodes[i].immediate < g->variable_count && g->blocks[block].entry[g->nodes[i].immediate] == i;
                p.extra_phis |= !entry;
            }
        if (ok) {
            for (size_t b = 0; b < g->block_count; b++) p.phi_begin[b + 1] += p.phi_begin[b];
            size_t *next = malloc(g->block_count * sizeof(*next));
            if (!next) ok = fail(&p, "cannot allocate source PHI indices", XDC_IR_NONE);
            else {
                memcpy(next, p.phi_begin, g->block_count * sizeof(*next));
                for (size_t i = 0; i < g->node_count; i++)
                    if (g->nodes[i].op == XDC_IR_PHI) p.phis[next[g->nodes[i].block]++] = (xdc_ir_id)i;
                free(next);
            }
        }
    }
    if (p.coalesced)
        for (size_t i = 0; i < g->node_count; i++) p.coalesced[i] = XDC_IR_NONE;
    if (p.phi_group)
        for (size_t i = 0; i < g->node_count; i++) p.phi_group[i] = (xdc_ir_id)i;
    if (p.hoisted_phi)
        for (size_t i = 0; i < g->node_count; i++) p.hoisted_phi[i] = XDC_IR_NONE;
    if (p.hoisted_rhs)
        for (size_t i = 0; i < g->node_count; i++) p.hoisted_rhs[i] = XDC_IR_NONE;
    p.merged = malloc(g->node_count * sizeof(*p.merged));
    if (!p.merged) ok = false;
    for (size_t i = 0; p.merged && i < g->node_count; i++) p.merged[i] = XDC_IR_NONE;
    bool merged_updates = ok && merge_latch_updates(&p);
    bool selects = false;
    for (size_t i = 0; p.materialized && i < g->node_count; i++)
        if (p.materialized[i] && conditional_select(&p, (xdc_ir_id)i)) selects = true;
    p.explicit_value = calloc(g->node_count, 1);
    if (!p.explicit_value) ok = false;
    bool explicit = ok && display(&p) && explicit_values(&p);
    if (ok && display(&p) && !phi_rereads(&p)) ok = fail(&p, "cannot allocate join re-read plan", XDC_IR_NONE);
    if (ok && display(&p)) {
        p.signed_results = calloc(g->node_count, 1);
        if (!p.signed_results) ok = fail(&p, "cannot allocate result types", XDC_IR_NONE);
        for (size_t i = 0; ok && i < g->node_count && g->node_count <= 200000; i++)
            if (g->nodes[i].op == XDC_IR_CALL && undefined_signed_result(&p, (xdc_ir_id)i)) p.signed_results[i] = 1;
    }
    p.ast.phi_rereads = p.phi_rereads;
    p.ast.materialized = options->value_binding_count || merged_updates || selects || explicit ? p.materialized : NULL;
    p.ast.preserve_scalar_phis = display(&p);
    p.ast.collapse_constants = display(&p);
    p.ast.byte_swaps = p.options->byte_swap_macros;
    if (!ok) fail(&p, "cannot allocate shared source state", XDC_IR_NONE);
    if (ok)
        for (size_t i = 0; i <= g->node_count; i++) {
            if (i && g->nodes[i - 1].op != XDC_IR_CALL) continue;
            const char *identity = i ? g->nodes[i - 1].name : options->name;
            if (!identity) continue;
            char *safe = xdc_identifier(identity, XXDECOMPILER_C);
            if (!safe || runtime_name(&p, safe)) ok = fail(&p, "source identity conflicts with executable runtime", i ? (xdc_ir_id)(i - 1) : XDC_IR_NONE);
            if (ok && display(&p) && options->types)
                for (size_t j = 0; j < options->types->count; j++) {
                    const char *type_name = options->types->nodes[j].name;
                    if (type_name && !strcmp(type_name, safe)) {
                        ok = fail(&p, "source identity conflicts with a target type", i ? (xdc_ir_id)(i - 1) : XDC_IR_NONE);
                        break;
                    }
                }
            free(safe);
            if (!ok) break;
        }
    if (ok && display(&p)) ok = recover_load_types(&p) && parameter_slots(&p);
    if (ok) ok = prepare(&p) && coalesce_loop_phis(&p);
    if (ok && display(&p) && p.acyclic && !options->value_binding_count && !p.aggregate_parameters && !p.extra_phis) {
        const char *error = NULL;
        ok = xdc_fp_coalesce(real, &p.ast, &p.flow, p.needed, p.locals, p.phi_group, 0, &error);
        if (!ok) fail(&p, error ? error : "floating storage proof failed", XDC_IR_NONE);
    }
    if (ok && display(&p) && !options->value_binding_count && !p.aggregate_parameters && !p.extra_phis) {
        const char *error = NULL;
        ok = xdc_parameter_coalesce(real, &p.ast, &p.flow, p.needed, p.locals, p.phi_group, p.inline_load, options->private_stores, true, p.coalesced, 0, &error);
        if (!ok) fail(&p, error ? error : "parameter storage proof failed", XDC_IR_NONE);
        if (ok)
            for (size_t i = 0; i < g->node_count; i++)
                if (p.coalesced[i] != XDC_IR_NONE) p.locals[i] = g->nodes[p.coalesced[i]].type;
    }
    if (ok) default_byte_variables(&p);
    /* A render may be retried. Keep recovered names private to this round. */
    xdc_source_local_object renamed[64];
    xdc_source_print_options variable_view;
    if (ok && display(&p) && options->local_count && options->variable_options && options->variable_options->local_name) {
        variable_view = *options;
        memcpy(renamed, options->local_objects, options->local_count * sizeof(*renamed));
        variable_view.local_objects = renamed;
        p.options = options = &variable_view;
        for (size_t k = 0; k < options->local_count; ++k) {
            if (p.slot_parameter[k] || (options->explicit_locals & (UINT64_C(1) << k))) continue;
            xdc_source_local_object *object = renamed + k;
            const unsigned width = g->nodes[object->base].type.bits;
            const char *resolved = resolved_local(&p, options->first_access[k], "entry_sp", stack_displacement(object->offset, width), object->size, XDC_IR_NONE);
            if (resolved && strlen(resolved) < sizeof(object->name)) {
                memcpy(object->name, resolved, strlen(resolved) + 1);
                p.implicit_names[k][0] = 0;
            }
        }
    }
    if (ok) ok = source_names(&p);
    char *name = xdc_identifier(options->name, XXDECOMPILER_C);
    bool math = false, extended_load = false, memory_write = false;
    unsigned views = 0;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (display(&p) && options->exact_negation && options->standard_types && !options->cplusplus &&
            n->block < g->block_count && g->blocks[n->block].reachable &&
            ((n->op == XDC_IR_STORE && !private_store(&p, i)) || (n->op == XDC_IR_LOAD && p.needed[i]))) {
            xdc_ir_type view = n->op == XDC_IR_LOAD ? n->type : g->nodes[n->inputs[2]].type;
            /* Byte accesses can alias every object. The signed and unsigned
             * variants of an integer type can also alias one another. */
            if (view.bits > 8) {
                unsigned bit = view.bits == 16 ? 0 : view.bits == 32 ? 1 : 2;
                views |= 1u << (bit + (view.kind == XDC_IR_FLOAT ? 3 : 0));
                if (n->op == XDC_IR_STORE) memory_write = true;
            }
        }
        if (!p.needed[i]) continue;
        /* Floating operations can reinterpret an integer load or store
         * when the final expression is printed (e.g. FLOAT4_BITS). */
        if (fp_operation(n->op)) views |= 1u << 6;
        if (n->op == XDC_IR_FP_FUSED || fp_math_name(n->op)) math = true;
        if (display(&p) && !extended_load && n->op == XDC_IR_LOAD && n->type.kind == XDC_IR_FLOAT && n->type.bits == 80) {
            uint8_t bytes[10];
            extended_load = !xdc_readonly_x87(g, (xdc_ir_id)i, options->image_regions[1], options->image_counts[1], bytes);
        }
    }
    p.mixed_access = memory_write && (views & (views - 1));
    bool needs_stddef = memchr(options->pointer_kinds, 'w', sizeof(options->pointer_kinds)) != NULL;
    for (size_t i = 0; !needs_stddef && i < options->callee_count; ++i)
        for (size_t j = 0; j < options->callees[i].parameter_count && j < sizeof(options->callees[i].pointer_kinds); ++j)
            if (options->callees[i].pointer_kinds[j]) needs_stddef = true;
    if (ok && display(&p) && needs_stddef) ok = xdc_append(&p.text, "#include <stddef.h>\n");
    if (ok) ok = name && xdc_append(&p.text, math ? "#include <math.h>\n" : "") && xdc_append(&p.text, options->variadic ? "#include <stdarg.h>\n" : "") && xdc_append(&p.text, "#include <stdint.h>\n#include <stdbool.h>\n") &&
                 intrinsic_headers(&p) && xdc_append(&p.text, "\n");
    if (ok && g->address16) {
        uint8_t declared[INT16_MAX / 16 + 1] = {0}; /* One bit per even byte count. */
        for (size_t i = 0; ok && i <= options->callee_count; i++) {
            const uint16_t *sizes = i ? options->callees[i - 1].structure16_bytes : options->structure16_bytes;
            const size_t count = i ? options->callees[i - 1].parameter_count : options->stack_parameter_count;
            for (size_t j = 0; ok && sizes && j < count && j < 8; j++) {
                const unsigned size = sizes[j];
                const unsigned bit = 1u << (size / 2 % 8);
                if (size > INT16_MAX || size % 2) ok = false;
                else if (size && !(declared[size / 16] & bit)) {
                    ok = xdc_printf(&p.text, "typedef struct { uint8_t bytes[%u]; } xdc_arg_%u;\n", size, size);
                    declared[size / 16] |= bit;
                }
            }
        }
    }
    if (ok && extended_load)
        ok = xdc_append(&p.text, "/* x87 memory loads require an 80-bit long double with a 10-byte payload. MSVC long double is 64-bit. */\n");
    /* Functions, not macros: the operand may be a call. */
    bool fcvtzu[2] = {false, false};
    for (size_t i = 0; ok && display(&p) && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_FP_F_TO_I && n->immediate == 2) fcvtzu[n->type.bits == 64] = true;
    }
    /* The upper bound is the first unrepresentable power of two. In
     * particular, converting UINT64_MAX to double would round it up. */
    if (ok && fcvtzu[0]) ok = xdc_append(&p.text, "static inline uint32_t FCVTZU32(double x) { return !(x > 0) ? 0 : x >= 4294967296.0 ? UINT32_MAX : (uint32_t)x; }\n");
    if (ok && fcvtzu[1]) ok = xdc_append(&p.text, "static inline uint64_t FCVTZU64(double x) { return !(x > 0) ? 0 : x >= 18446744073709551616.0 ? UINT64_MAX : (uint64_t)x; }\n");
    bool popcount[65] = {false};
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_POPCOUNT || popcount[n->type.bits]) continue;
        const unsigned bits = n->type.bits;
        popcount[bits] = true;
        ok = xdc_printf(&p.text, "#ifndef XDC_DEFINED_POPCOUNT%u\n#define XDC_DEFINED_POPCOUNT%u\n"
                                 "static inline uint%u_t POPCOUNT%u(uint%u_t x)\n{\n    uint%u_t n = 0;\n"
                                 "    while (x) { x &= x - 1; ++n; }\n    return n;\n}\n#endif\n",
                        bits, bits, bits, bits, bits, bits);
    }
    bool swapped[2] = {false, false};
    for (size_t i = 0; ok && options->byte_swap_macros && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        const unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : n->op == XDC_IR_STORE ? g->nodes[n->inputs[2]].type.bits : 0;
        if (bits == 16 || bits == 32) swapped[bits == 32] = true;
    }
    if (ok && swapped[0]) ok = xdc_append(&p.text, "static inline uint16_t BE16(uint16_t v) { return (uint16_t)(v >> 8 | v << 8); }\n");
    if (ok && swapped[1]) ok = xdc_append(&p.text, "static inline uint32_t BE32(uint32_t v) { return v >> 24 | (v >> 8 & 0xff00U) | (v << 8 & 0xff0000U) | v << 24; }\n");
    bool reverse[2] = {false, false}, trailing[2] = {false, false};
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_RBIT) reverse[n->type.bits == 64] = true;
        if (n->op == XDC_IR_CLZ) trailing[n->type.bits == 64] = true;
    }
    for (unsigned bits = 32; ok && bits <= 64; bits *= 2) {
        if (reverse[bits == 64])
            ok = xdc_printf(&p.text, "#ifndef XDC_DEFINED_RBIT%u\n#define XDC_DEFINED_RBIT%u\n"
                                     "static inline uint%u_t RBIT%u(uint%u_t x) {\n"
                                     "    uint%u_t r = 0;\n"
                                     "    for (unsigned n = 0; n < %u; ++n) { r = (r << 1) | (x & 1); x >>= 1; }\n"
                                     "    return r;\n}\n#endif\n", bits, bits, bits, bits, bits, bits, bits);
        if (ok && reverse[bits == 64] && trailing[bits == 64])
            ok = xdc_printf(&p.text, "#ifndef XDC_DEFINED_CTZ%u\n#define XDC_DEFINED_CTZ%u\n"
                                     "static inline uint%u_t CTZ%u(uint%u_t x) {\n"
                                     "    unsigned n = 0;\n"
                                     "    if (!x) return %u;\n"
                                     "    while (!(x & 1)) { x >>= 1; ++n; }\n"
                                     "    return n;\n}\n#endif\n", bits, bits, bits, bits, bits, bits);
    }
    bool clz[2] = {false, false};
    for (size_t i = 0; ok && i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_CLZ) clz[g->nodes[i].type.bits == 64] = true;
    for (unsigned bits = 32; ok && bits <= 64; bits *= 2)
        if (clz[bits == 64])
            ok = xdc_printf(&p.text, "#ifndef XDC_DEFINED_CLZ%u\n#define XDC_DEFINED_CLZ%u\n"
                                     "static inline uint%u_t CLZ%u(uint%u_t x) {\n"
                                     "    unsigned n = %u;\n"
                                     "    while (x) { x >>= 1; --n; }\n"
                                     "    return n;\n}\n#endif\n", bits, bits, bits, bits, bits, bits);
    const size_t after_headers = p.text.size;
    if (ok) ok = (!(swapped[0] || swapped[1]) || xdc_append(&p.text, "\n")) && declarations(&p);
    for (size_t i = 0; ok && display(&p) && i < options->header_comment_count; i++)
        ok = xdc_printf(&p.text, "/* %s */\n", options->header_comments[i]) && (i + 1 < options->header_comment_count || xdc_append(&p.text, "\n"));
    if (ok && options->esi_first) ok = xdc_append(&p.text, "/* The first argument is passed in ESI. */\n");
    if (ok)
        ok = (display(&p) && options->types && options->result_type != XDC_TYPE_NONE ? graph_type(&p, options->result_type, false, 0) : type(&p, options->return_type)) &&
             xdc_printf(&p.text, " %s%s%s(", options->convention ? options->convention : "", options->convention ? " " : "", name);
    size_t formal_count = options->parameter_count + (display(&p) ? options->stack_parameter_count : 0);
    for (size_t i = 0; ok && i < formal_count; i++) {
        /* DISPLAY follows Ghidra: "," separators, wrapping before a formal
         * that would pass column 100. */
        size_t mark = p.text.size;
        if (i && !xdc_append(&p.text, display(&p) ? "," : ", ")) {
            ok = false;
            break;
        }
        size_t start = p.text.size;
        const char *string_type = display(&p) && i < sizeof(options->pointer_kinds) ? string_pointer_type(options->pointer_kinds[i]) : NULL;
        if (i < options->parameter_count) {
            xdc_ir_id id = options->parameters[i];
            if (id >= g->node_count || g->nodes[id].op != XDC_IR_PARAMETER) {
                ok = fail(&p, "invalid source parameter identity", id);
                break;
            }
            ok = string_type ? xdc_printf(&p.text, "%s%s", string_type, p.names[id]) : value_declaration(&p, id, g->nodes[id].type, p.names[id]);
        } else {
            size_t index = options->stack_parameters[i - options->parameter_count];
            const xdc_source_local_object *object = options->local_objects + index;
            ok = string_type ? xdc_printf(&p.text, "%s%s", string_type, object->name) : graph_declaration(&p, object->type, object->name);
        }
        if (ok && display(&p) && i && p.text.data) {
            size_t line = mark;
            while (line && p.text.data[line - 1] != '\n') line--;
            if (p.text.size - line + 1 > 100) {
                char *formal = malloc(p.text.size - start + 1);
                if (!formal) {
                    ok = fail(&p, "cannot allocate signature line", XDC_IR_NONE);
                    break;
                }
                memcpy(formal, p.text.data + start, p.text.size - start);
                formal[p.text.size - start] = 0;
                p.text.size = start;
                p.text.data[start] = 0;
                ok = xdc_append(&p.text, "\n    ") && xdc_append(&p.text, formal);
                free(formal);
            }
        }
    }
    if (ok && !formal_count) ok = xdc_append(&p.text, "void");
    if (ok && options->variadic) ok = xdc_append(&p.text, display(&p) ? ",..." : ", ...");
    if (ok) ok = xdc_append(&p.text, ")\n{\n");
    if (ok) {
        size_t start = p.text.size;
        ok = function_body(&p);
        for (unsigned round = 0; ok && round < 8; round++) {
            bool inline_changed = ok && select_inline_load(&p);
            if (p.inline_marked) {
                inline_changed = true;
                p.inline_marked = false;
            }
            if (ok && select_local_inline_loads(&p)) inline_changed = true;
            if (ok && select_inline_fp(&p)) inline_changed = true;
            if (!inline_changed) break;
            if (ok && inline_changed) {
                /* Regenerate from the same AST after a one-use, path and effect
                 * ordering proof. This is not a transformation of emitted text.
                 * DISPLAY renumbers automatic names without the inlined values. */
                if (display(&p)) {
                    for (size_t i = 0; i < g->node_count; i++)
                        if (p.needed[i] && g->nodes[i].op != XDC_IR_PARAMETER && !named_value(&p, (xdc_ir_id)i, NULL)) {
                            free(p.names[i]);
                            p.names[i] = NULL;
                            if (p.edge_names[i]) {
                                free(p.edge_names[i]);
                                p.edge_names[i] = NULL;
                            }
                        }
                    ok = source_names(&p);
                }
                p.text.size = start;
                p.text.data[start] = '\0';
                if (ok) ok = function_body(&p);
            }
        }
        if (ok) {
            /* Declarations consume the preceding render's storage plan. A
             * declined optional specialization can restore PHI storage, so
             * require an unchanged plan before accepting the final body. */
            unsigned char *storage = malloc(2 * g->node_count);
            if (!storage) ok = fail(&p, "cannot allocate source storage layout", XDC_IR_NONE);
            for (unsigned pass = 0; ok && pass < 3; pass++) {
                memcpy(storage, p.cloned_phi, g->node_count);
                memcpy(storage + g->node_count, p.edge_temp_used, g->node_count);
                p.text.size = start;
                p.text.data[start] = '\0';
                ok = function_body(&p);
                if (!ok || (!memcmp(storage, p.cloned_phi, g->node_count) && !memcmp(storage + g->node_count, p.edge_temp_used, g->node_count))) break;
                if (pass == 2) ok = fail(&p, "source storage layout did not stabilize", XDC_IR_NONE);
            }
            free(storage);
        }
        ok = ok && xdc_append(&p.text, "}\n");
    }
    free(name);
    uint64_t all_values = options->value_binding_count == 64 ? UINT64_MAX : (UINT64_C(1) << options->value_binding_count) - 1;
    /* A named PHI variable is rendered with its (declared) group. */
    for (size_t i = 0; ok && p.phi_group && i < options->value_binding_count; i++) {
        xdc_ir_id value = options->value_bindings[i].value;
        if (g->nodes[value].op == XDC_IR_PHI && p.phi_group[value] < g->node_count && p.needed[p.phi_group[value]]) p.used_values |= UINT64_C(1) << i;
    }
    if (ok && p.used_values != all_values) ok = fail(&p, "named source value was not materialized", XDC_IR_NONE);
    /* Two values merged at one place need two variables. */
    for (size_t i = 0; ok && display(&p) && i < g->node_count; i++) {
        const xdc_ir_node *merge = g->nodes + i;
        if (merge->op == XDC_IR_PHI && p.needed[i] && p.coalesced[i] != XDC_IR_NONE && g->nodes[p.coalesced[i]].op == XDC_IR_PARAMETER && parameter_in_slot(&p, p.coalesced[i]))
            ok = fail(&p, "two merged values share a variable", (xdc_ir_id)i);
        if (merge->op == XDC_IR_PHI && p.needed[i] && p.names[i] && merge->block < g->block_count && g->blocks[merge->block].reachable)
            for (size_t v = 0; ok && v < g->variable_count; v++) {
                const xdc_ir_id other = g->blocks[merge->block].entry[v];
                if (other <= i || other >= g->node_count || g->nodes[other].op != XDC_IR_PHI || !p.needed[other] || !p.names[other] || strcmp(p.names[i], p.names[other])) continue;
                bool same = g->nodes[other].input_count == merge->input_count;
                for (size_t k = 0; same && k < merge->input_count; k++) same = xdc_ir_resolve(g, merge->inputs[k]) == xdc_ir_resolve(g, g->nodes[other].inputs[k]);
                if (!same) ok = fail(&p, "two merged values share a variable", (xdc_ir_id)i);
            }
    }
    /* A value printed without ever having been marked has no declaration. */
    for (size_t i = 0; ok && late && strstr(p.text.data, "value_") && i < g->node_count; i++) {
        char generated[48];
        snprintf(generated, sizeof(generated), "value_%zu", i);
        if (!p.names[i] || strcmp(p.names[i], generated) || named_value(&p, (xdc_ir_id)i, NULL)) continue;
        size_t length = strlen(p.names[i]);
        for (const char *at = strstr(p.text.data, p.names[i]); at; at = strstr(at + length, p.names[i]))
            if ((at[length] < '0' || at[length] > '9') && (at == p.text.data || (at[-1] != '_' && !isalnum((unsigned char)at[-1])))) {
                if (late[i]) ok = fail(&p, "a printed value has no variable", (xdc_ir_id)i);
                late[i] = 2;
                p.late_found = true;
                break;
            }
    }
    if (ok && options->terminate_labels) ok = terminate_labels(&p.text);
    if (ok && !p.late_found && p.used_data) ok = data_declarations(&p, after_headers);
    if (ok && !p.late_found && display(&p) && options->standard_types && !options->cplusplus)
        ok = float_definitions(&p.text, after_headers);
    if (ok && !p.late_found && p.raw_types) ok = memory_declarations(&p, after_headers);
    *again = ok && p.late_found;
    if (*again) result->status = XXDECOMPILER_OK;
    else if (ok && !p.error && p.text.status == XXDECOMPILER_OK) {
        result->status = XXDECOMPILER_OK;
        result->source = p.text.data;
        result->source_size = p.text.size;
        p.text.data = NULL;
        result->source_global_used_mask = p.used_globals;
        result->source_callee_used_mask = p.used_callees;
        result->source_value_used_mask = p.used_values;
        result->source_local_used_mask = p.used_locals;
        for (size_t i = 0; i < options->comment_count && i < 64; i++)
            if (p.comment_done[i]) result->source_comment_used_mask |= UINT64_C(1) << i;
        result->source_label_used_mask = p.used_labels;
        result->source_facet_used_mask = p.used_facets;
        for (size_t i = 0; i < options->parameter_count && i < 64; i++) {
            xdc_ir_id id = options->parameters[i];
            if (!g->nodes[id].name || strcmp(p.names[id], g->nodes[id].name)) result->source_parameter_renamed_mask |= UINT64_C(1) << i;
        }
    } else {
        xxdecompiler_status status = p.text.status != XXDECOMPILER_OK ? p.text.status : XXDECOMPILER_UNSUPPORTED;
        xdc_fail(result, status, 0, "shared source: %s", p.error ? p.error : p.ast.error ? p.ast.error : "output allocation or limit");
        snprintf(result->detail.phase, sizeof(result->detail.phase), "source-lowering");
        snprintf(result->detail.category, sizeof(result->detail.category), "%s", p.error && strstr(p.error, "undefined") ? "undefined-input" : "rendering");
        if (p.failed_value < g->node_count) {
            result->detail.has_instruction = true;
            result->detail.instruction_address = g->nodes[p.failed_value].origin.address;
        }
    }
    if (p.names)
        for (size_t i = 0; i < g->node_count; i++) free(p.names[i]);
    if (p.edge_names)
        for (size_t i = 0; i < g->node_count; i++) free(p.edge_names[i]);
    for (size_t i = 0; i < p.aggregate_argument_count; i++) free(p.aggregate_arguments[i].name);
    free(p.register_inputs);
    free(p.register_input_order);
    free(p.load_types);
    free(p.merged);
    free(p.splits);
    free(p.strings);
    free(p.string_store);
    free(p.untyped_groups);
    free(p.cloned_phi);
    free(p.hoisted_rhs);
    free(p.phi_begin);
    free(p.phis);
    free(p.materialized);
    free(p.explicit_value);
    free(p.phi_rereads);
    free(p.signed_results);
    free(p.call_store);
    free(p.fused_store);
    free(p.frame_value);
    free(p.memory_for_init);
    free(p.memory_for_step);
    free(p.for_skip);
    free(p.memory_for_used);
    free(p.memory_for_banned);
    free(p.readbacks);
    free(p.load_forward);
    free(p.forward_keep);
    free(p.aggregate_arguments);
    free(p.aggregate_result_name);
    free(p.edge_temp_used);
    free(p.hoisted_phi);
    free(p.inline_fp);
    free(p.load_use_node);
    free(p.names);
    free(p.edge_names);
    free(p.needed);
    free(p.marking);
    free(p.reread);
    free(p.marked);
    free(p.marked_type);
    free(p.inline_load);
    free(p.locals);
    free(p.coalesced);
    free(p.phi_group);
    free(p.emitted);
    free(p.load_uses);
    free(p.load_use_block);
    free(p.load_conditional);
    free(p.reader_begin);
    free(p.readers);
    free(p.block_begin);
    free(p.block_nodes);
    xdc_ast_free(&p.ast);
    xdc_flow_free(&p.flow);
    xdc_loops_free(&p.loops);
    xdc_buffer_free(&p.text);
    if (p.shadowed) xdc_flow_free(&p.join_flow);
    goto_shadow_free(&shadow);
    return result->status;
}
/* Which values become variables is decided before anything is printed. A shape
 * chosen while printing can still read a join value that decision left out;
 * that variable is then marked and the function is printed again. */
xxdecompiler_status xdc_source_print(const xdc_ir_graph *g, const xdc_source_print_options *options, xxdecompiler_result *result)
{
    /* Naming repeated expressions can ask for more than using them does (a
     * value with bits that no use observes): then they are written out. */
    bool name_repeated = options && options->dialect == XDC_SOURCE_DISPLAY && options->exact_negation && !options->value_binding_count;
    const xxdecompiler_result before = *result;
    bool again = false;
    xxdecompiler_status status;
    for (;; name_repeated = false) {
        unsigned char *late = g && options && options->dialect == XDC_SOURCE_DISPLAY && g->node_count ? calloc(g->node_count, 1) : NULL;
        again = false;
        status = source_print_round(g, options, late, name_repeated, &again, result);
        for (unsigned round = 0; again && round < 16; round++) status = source_print_round(g, options, late, name_repeated, &again, result);
        free(late);
        if (!name_repeated || (status == XXDECOMPILER_OK && !again)) break;
        *result = before;
    }
    if (again) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "shared source: join variables did not settle");
    return status;
}
