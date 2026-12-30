/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_graph.h"
#include "xxdecompiler_pseudoc_stack.h"
#include "xxdecompiler_variadic_body.h"
#include <stdlib.h>
#include <string.h>

static bool ir_error(xdc_ir_graph *g, const char *text)
{
    if (!g->error) g->error = text;
    return false;
}
static bool ir_valid_type(xdc_ir_type t)
{
    if (t.kind == XDC_IR_FLOAT) return t.bits == 32 || t.bits == 64 || t.bits == 80; /* 80: x87 extended, never integer-carried. */
    return t.kind == XDC_IR_MEMORY ? t.bits == 0 : (unsigned)t.kind <= XDC_IR_POINTER && t.bits && t.bits <= 64;
}
static bool ir_global(xdc_ir_op op)
{
    return op == XDC_IR_UNDEFINED || op == XDC_IR_PARAMETER || op == XDC_IR_CONSTANT || op == XDC_IR_MEMORY_ENTRY || op == XDC_IR_FP_STATE_ENTRY ||
           op == XDC_IR_STACK_ADDRESS || op == XDC_IR_SEGMENT_BASE;
}
static bool ir_grow(void **data, size_t *capacity, size_t count, size_t limit, size_t size)
{
    if (count <= *capacity) return true;
    size_t n = *capacity ? *capacity : 16;
    while (n < count) {
        if (n > limit / 2) {
            n = limit;
            break;
        }
        n *= 2;
    }
    if (n < count || n > SIZE_MAX / size) return false;
    void *p = realloc(*data, n * size);
    if (!p) return false;
    *data = p;
    *capacity = n;
    return true;
}
void xdc_ir_graph_free(xdc_ir_graph *g)
{
    if (!g) return;
    for (size_t i = 0; i < g->node_count; i++) {
        free(g->nodes[i].inputs);
        free(g->nodes[i].name);
    }
    for (size_t i = 0; i < g->block_count; i++) {
        free(g->blocks[i].entry);
        free(g->blocks[i].output);
        free(g->blocks[i].predecessors);
    }
    for (size_t i = 0; i < g->call_summary_count; i++) free(g->call_summaries[i].writes);
    free(g->call_summaries);
    free(g->nodes);
    free(g->blocks);
    free(g->variable_bits);
    free(g->initial);
    free(g->dominators);
    memset(g, 0, sizeof(*g));
    g->current_block = XDC_IR_NONE;
}
bool xdc_ir_same_fp_operand(const xdc_ir_graph *g, xdc_ir_id a, xdc_ir_id b)
{
    a = xdc_ir_resolve(g, a);
    b = xdc_ir_resolve(g, b);
    if (a == b) return true;
    if (a >= g->node_count || b >= g->node_count) return false;
    const xdc_ir_node *x = g->nodes + a, *y = g->nodes + b;
    return x->op == XDC_IR_BITCAST && y->op == XDC_IR_BITCAST && x->input_count == 1 && y->input_count == 1 && x->type.bits == y->type.bits &&
           x->type.kind == y->type.kind && xdc_ir_same_fp_operand(g, x->inputs[0], y->inputs[0]);
}
bool xdc_ir_is_fp_operation(xdc_ir_op op)
{
    return op == XDC_IR_FP_I_TO_F || op == XDC_IR_FP_U_TO_F || op == XDC_IR_FP_MUL || op == XDC_IR_FP_ADD || op == XDC_IR_FP_SUB || op == XDC_IR_FP_DIV ||
           op == XDC_IR_FP_F_TO_I || op == XDC_IR_FP_F_TO_F || op == XDC_IR_FP_COMPARE || op == XDC_IR_FP_FUSED ||
           op == XDC_IR_FP_SQRT || op == XDC_IR_FP_FLOOR || op == XDC_IR_FP_SIN || op == XDC_IR_FP_COS ||
           op == XDC_IR_FP_TAN || op == XDC_IR_FP_ATAN2;
}
xdc_ir_id xdc_ir_make(xdc_ir_graph *g, xdc_ir_op op, xdc_ir_type type, const xdc_ir_id *inputs, size_t count, uint64_t immediate, xdc_ir_origin origin)
{
    if (!g || g->error) return XDC_IR_NONE;
    bool global = ir_global(op) && !(op == XDC_IR_UNDEFINED && count);
    bool entry_expression = !global && g->current_block == XDC_IR_NONE && op != XDC_IR_PHI && (op < XDC_IR_STACK_ADDRESS || op == XDC_IR_BITCAST);
    if (g->finalized || (unsigned)op > XDC_IR_UREM128 || !ir_valid_type(type) || (count && !inputs) || count > g->node_limit ||
        (!global && !entry_expression && g->current_block >= g->block_count)) {
        ir_error(g, "invalid SSA node");
        return XDC_IR_NONE;
    }
    for (size_t i = 0; i < count; i++)
        if (inputs[i] >= g->node_count) {
            ir_error(g, "invalid SSA operand");
            return XDC_IR_NONE;
        }
    if (entry_expression)
        for (size_t i = 0; i < count; i++)
            if (g->nodes[inputs[i]].block != XDC_IR_NONE) {
                ir_error(g, "non-entry SSA initial expression");
                return XDC_IR_NONE;
            }
    if (!global && !entry_expression && g->blocks[g->current_block].terminator != XDC_IR_OPEN) {
        ir_error(g, "SSA instruction follows terminator");
        return XDC_IR_NONE;
    }
    if (g->node_count >= g->node_limit || g->node_count >= UINT32_MAX) {
        ir_error(g, "SSA node limit exceeded");
        return XDC_IR_NONE;
    }
    if (!ir_grow((void **)&g->nodes, &g->node_capacity, g->node_count + 1, g->node_limit, sizeof(*g->nodes))) {
        ir_error(g, "cannot allocate SSA nodes");
        return XDC_IR_NONE;
    }
    xdc_ir_id *copy = NULL;
    if (count) {
        if (count > SIZE_MAX / sizeof(*copy) || !(copy = malloc(count * sizeof(*copy)))) {
            ir_error(g, "cannot allocate SSA operands");
            return XDC_IR_NONE;
        }
        memcpy(copy, inputs, count * sizeof(*copy));
    }
    xdc_ir_id id = (xdc_ir_id)g->node_count++;
    xdc_ir_node *n = g->nodes + id;
    memset(n, 0, sizeof(*n));
    n->op = op;
    n->type = type;
    n->inputs = copy;
    n->input_count = count;
    n->immediate = immediate;
    n->origin = origin;
    n->block = global || entry_expression ? XDC_IR_NONE : g->current_block;
    n->replacement = XDC_IR_NONE;
    if (op == XDC_IR_LOAD) n->effects = XDC_IR_EFFECT_READ;
    if (op == XDC_IR_STORE) n->effects = XDC_IR_EFFECT_WRITE;
    if (op == XDC_IR_CALL || op == XDC_IR_MEMORY_CLOBBER) n->effects = XDC_IR_EFFECT_UNKNOWN;
    if (xdc_ir_is_fp_operation(op) || op == XDC_IR_FP_STATE_CLOBBER) n->effects = XDC_IR_EFFECT_FP_STATE;
    return id;
}
const xdc_ir_call_summary *xdc_ir_get_call_summary(const xdc_ir_graph *g, xdc_ir_id call)
{
    if (g)
        for (size_t i = 0; i < g->call_summary_count; i++)
            if (g->call_summaries[i].call == call) return g->call_summaries + i;
    return NULL;
}
static bool ir_summary_shape(xdc_ir_graph *g, const xdc_ir_call_summary *s)
{
    if (s->call >= g->node_count || g->nodes[s->call].op != XDC_IR_CALL || !g->nodes[s->call].name || !*g->nodes[s->call].name ||
        (g->nodes[s->call].effects & XDC_IR_EFFECT_VOLATILE) || (s->write_count && !s->writes) || s->write_count > g->node_limit ||
        (s->write_count && !(g->nodes[s->call].effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN))))
        return ir_error(g, "invalid call memory summary");
    for (size_t i = 0; i < s->write_count; i++) {
        const xdc_ir_call_write *w = s->writes + i;
        if (w->address >= g->node_count || w->value >= g->node_count || !xdc_ir_address_bits(g, g->nodes[w->address].type.bits) ||
            (g->nodes[w->address].type.kind != XDC_IR_INTEGER && g->nodes[w->address].type.kind != XDC_IR_POINTER) || !w->bits || w->bits > 64 || w->bits % 8 ||
            g->nodes[w->value].type.bits != w->bits || (g->nodes[w->value].type.kind != XDC_IR_INTEGER && g->nodes[w->value].type.kind != XDC_IR_POINTER))
            return ir_error(g, "invalid call memory write");
    }
    return true;
}
bool xdc_ir_set_call_summary(xdc_ir_graph *g, xdc_ir_id call, bool preserves, bool noncapturing, bool reads_memory, const xdc_ir_call_write *writes, size_t count)
{
    if (!g || g->error) return false;
    if (g->finalized || xdc_ir_get_call_summary(g, call) || g->call_summary_count >= g->node_limit) return ir_error(g, "duplicate or late call memory summary");
    xdc_ir_call_summary s = {call, preserves, noncapturing, reads_memory, (xdc_ir_call_write *)writes, count};
    if (!ir_summary_shape(g, &s)) return false;
    if (count > SIZE_MAX / sizeof(*writes) || g->call_summary_count >= SIZE_MAX / sizeof(s) - 1) return ir_error(g, "call memory summary size overflow");
    s.writes = count ? malloc(count * sizeof(*writes)) : NULL;
    if (count && !s.writes) return ir_error(g, "call memory summary allocation failed");
    if (count) memcpy(s.writes, writes, count * sizeof(*writes));
    xdc_ir_call_summary *items = realloc(g->call_summaries, (g->call_summary_count + 1) * sizeof(s));
    if (!items) {
        free(s.writes);
        return ir_error(g, "call memory summary allocation failed");
    }
    g->call_summaries = items;
    items[g->call_summary_count++] = s;
    return true;
}
bool xdc_ir_graph_init(xdc_ir_graph *g, const unsigned *widths, size_t variables, size_t node_limit, size_t block_limit)
{
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    g->current_block = XDC_IR_NONE;
    g->node_limit = node_limit ? node_limit : 100000;
    g->block_limit = block_limit ? block_limit : 4096;
    if (!variables || variables > 4096 || !widths || g->node_limit > UINT32_MAX || g->block_limit > 65536) return ir_error(g, "invalid SSA graph limits");
    g->variable_bits = malloc(variables * sizeof(*widths));
    g->initial = malloc(variables * sizeof(*g->initial));
    if (!g->variable_bits || !g->initial) return ir_error(g, "cannot allocate SSA variables");
    memcpy(g->variable_bits, widths, variables * sizeof(*widths));
    g->variable_count = variables;
    for (size_t i = 0; i < variables; i++) {
        if (widths[i] > 64 && widths[i] != 80) return ir_error(g, "unsupported SSA storage width");
        xdc_ir_type type = {widths[i], widths[i] == 80 ? XDC_IR_FLOAT : widths[i] ? XDC_IR_INTEGER : XDC_IR_MEMORY, false, 0, false};
        g->initial[i] = xdc_ir_make(g, widths[i] ? XDC_IR_UNDEFINED : XDC_IR_MEMORY_ENTRY, type, NULL, 0, 0, (xdc_ir_origin){0});
        if (g->initial[i] == XDC_IR_NONE) return false;
    }
    return true;
}
xdc_ir_id xdc_ir_constant(xdc_ir_graph *g, unsigned bits, uint64_t value)
{
    return xdc_ir_make(g, XDC_IR_CONSTANT, (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false}, NULL, 0, value & xdc_pc_width_mask(bits), (xdc_ir_origin){0});
}
bool xdc_ir_name(xdc_ir_graph *g, xdc_ir_id id, const char *name)
{
    if (!g || id >= g->node_count || !name) return g ? ir_error(g, "invalid SSA name") : false;
    size_t size = strlen(name);
    if (size > 4096) return ir_error(g, "SSA name limit exceeded");
    char *copy = malloc(size + 1);
    if (!copy) return ir_error(g, "cannot allocate SSA name");
    memcpy(copy, name, size + 1);
    free(g->nodes[id].name);
    g->nodes[id].name = copy;
    return true;
}
xdc_ir_id xdc_ir_parameter(xdc_ir_graph *g, xdc_ir_type type, const char *name)
{
    xdc_ir_id id = xdc_ir_make(g, XDC_IR_PARAMETER, type, NULL, 0, 0, (xdc_ir_origin){0});
    return id != XDC_IR_NONE && xdc_ir_name(g, id, name) ? id : XDC_IR_NONE;
}
static uint32_t ir_add_block(xdc_ir_graph *g, uint64_t address, uint32_t parent)
{
    if (!g || g->error) return XDC_IR_NONE;
    if (g->finalized) {
        ir_error(g, "cannot add a block to a finalized graph");
        return XDC_IR_NONE;
    }
    if (g->block_count >= g->block_limit) {
        g->block_limit_hit = true;
        ir_error(g, "SSA block limit exceeded");
        return XDC_IR_NONE;
    }
    for (size_t i = 0; parent == XDC_IR_NONE && i < g->block_count; i++)
        if (g->blocks[i].address == address) {
            ir_error(g, "duplicate SSA block address");
            return XDC_IR_NONE;
        }
    if (!ir_grow((void **)&g->blocks, &g->block_capacity, g->block_count + 1, g->block_limit, sizeof(*g->blocks))) {
        ir_error(g, "cannot allocate SSA blocks");
        return XDC_IR_NONE;
    }
    uint32_t id = (uint32_t)g->block_count++;
    xdc_ir_block *b = g->blocks + id;
    memset(b, 0, sizeof(*b));
    b->address = address;
    b->condition = b->result = b->immediate_dominator = XDC_IR_NONE;
    b->synthetic_parent = parent;
    b->entry = malloc(g->variable_count * sizeof(*b->entry));
    b->output = malloc(g->variable_count * sizeof(*b->output));
    if (!b->entry || !b->output) {
        ir_error(g, "cannot allocate SSA block variables");
        return XDC_IR_NONE;
    }
    return id;
}
uint32_t xdc_ir_add_block(xdc_ir_graph *g, uint64_t address)
{
    return ir_add_block(g, address, XDC_IR_NONE);
}
uint32_t xdc_ir_add_control_block(xdc_ir_graph *g, uint32_t parent)
{
    if (!g || g->error) return XDC_IR_NONE;
    if (parent >= g->block_count || g->blocks[parent].synthetic_parent != XDC_IR_NONE) {
        ir_error(g, "invalid synthetic control parent");
        return XDC_IR_NONE;
    }
    return ir_add_block(g, g->blocks[parent].address, parent);
}
bool xdc_ir_begin_block(xdc_ir_graph *g, uint32_t block)
{
    if (!g || g->error) return false;
    if (g->finalized || block >= g->block_count || g->blocks[block].started) return ir_error(g, "invalid SSA block start");
    g->current_block = block;
    g->blocks[block].started = true;
    for (size_t i = 0; i < g->variable_count; i++) {
        unsigned bits = g->variable_bits[i];
        xdc_ir_type type = {bits, bits == 80 ? XDC_IR_FLOAT : bits ? XDC_IR_INTEGER : XDC_IR_MEMORY, false, 0, false};
        xdc_ir_id id = xdc_ir_make(g, XDC_IR_PHI, type, NULL, 0, i, (xdc_ir_origin){g->blocks[block].address, 0, 0});
        if (id == XDC_IR_NONE) return false;
        g->blocks[block].entry[i] = g->blocks[block].output[i] = id;
    }
    return true;
}
static bool ir_storage(const xdc_ir_graph *g, unsigned variable, xdc_ir_id value)
{
    return variable < g->variable_count && value < g->node_count && g->variable_bits[variable] == g->nodes[value].type.bits &&
           (!g->variable_bits[variable]) == (g->nodes[value].type.kind == XDC_IR_MEMORY);
}
bool xdc_ir_set_initial(xdc_ir_graph *g, unsigned variable, xdc_ir_id value)
{
    if (!g || g->error) return false;
    if (g->finalized || !ir_storage(g, variable, value) || g->nodes[value].block != XDC_IR_NONE) return ir_error(g, "invalid SSA entry binding");
    g->initial[variable] = value;
    return true;
}
xdc_ir_id xdc_ir_read(const xdc_ir_graph *g, unsigned variable)
{
    if (!g || g->error || g->current_block >= g->block_count || variable >= g->variable_count) return XDC_IR_NONE;
    return g->blocks[g->current_block].output[variable];
}
bool xdc_ir_write(xdc_ir_graph *g, unsigned variable, xdc_ir_id value)
{
    if (!g || g->error) return false;
    if (g->finalized || g->current_block >= g->block_count || g->blocks[g->current_block].terminator != XDC_IR_OPEN || !ir_storage(g, variable, value))
        return ir_error(g, "invalid SSA storage write");
    g->blocks[g->current_block].output[variable] = value;
    return true;
}
static xdc_ir_block *ir_open(xdc_ir_graph *g)
{
    if (!g || g->error) return NULL;
    if (g->finalized || g->current_block >= g->block_count || g->blocks[g->current_block].terminator != XDC_IR_OPEN) {
        ir_error(g, "invalid SSA terminator");
        return NULL;
    }
    return g->blocks + g->current_block;
}
bool xdc_ir_jump(xdc_ir_graph *g, uint32_t target)
{
    xdc_ir_block *b = ir_open(g);
    if (!b) return false;
    if (target >= g->block_count) return ir_error(g, "invalid SSA branch target");
    b->terminator = XDC_IR_JUMP;
    b->successor_count = 1;
    b->successors[0] = target;
    return true;
}
bool xdc_ir_branch(xdc_ir_graph *g, xdc_ir_id condition, uint32_t yes, uint32_t no)
{
    xdc_ir_block *b = ir_open(g);
    if (!b) return false;
    if (condition >= g->node_count || g->nodes[condition].type.bits != 1 || yes >= g->block_count || no >= g->block_count)
        return ir_error(g, "invalid SSA conditional branch");
    b->terminator = XDC_IR_BRANCH;
    b->condition = condition;
    b->successor_count = yes == no ? 1 : 2;
    b->successors[0] = yes;
    b->successors[1] = no;
    return true;
}
bool xdc_ir_return(xdc_ir_graph *g, xdc_ir_id value)
{
    xdc_ir_block *b = ir_open(g);
    if (!b) return false;
    if (value != XDC_IR_NONE && value >= g->node_count) return ir_error(g, "invalid SSA return value");
    b->terminator = XDC_IR_RETURN;
    b->result = value;
    return true;
}
bool xdc_ir_noreturn(xdc_ir_graph *g)
{
    xdc_ir_block *b = ir_open(g);
    if (!b) return false;
    b->terminator = XDC_IR_NORETURN;
    return true;
}
bool xdc_ir_trap(xdc_ir_graph *g)
{
    const uint32_t block = g->current_block;
    if (!xdc_ir_noreturn(g)) return false;
    g->blocks[block].trap = true;
    return true;
}
bool xdc_ir_dominates(const xdc_ir_graph *g, uint32_t dominator, uint32_t block)
{
    return g && g->dominators && dominator < g->block_count && block < g->block_count && g->blocks[block].reachable &&
           (g->dominators[(size_t)block * g->dominator_words + dominator / 64] & (UINT64_C(1) << (dominator % 64))) != 0;
}
static bool ir_available(const xdc_ir_graph *g, xdc_ir_id value, uint32_t block, xdc_ir_id before)
{
    if (value >= g->node_count) return false;
    uint32_t definition = g->nodes[value].block;
    return definition == XDC_IR_NONE || (definition == block ? value < before : xdc_ir_dominates(g, definition, block));
}
/* Verified memory promotion can add PHIs outside physical storage entries.
 * Validate their exact topology before any predecessor indexing. */
static bool ir_phi_topology(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    if (n->op != XDC_IR_PHI) return true;
    if (n->block >= g->block_count) return false;
    size_t predecessors = g->blocks[n->block].predecessor_count;
    return (n->block || predecessors < SIZE_MAX) && n->input_count == predecessors + (n->block == 0);
}
static bool ir_control_blocks(xdc_ir_graph *g)
{
    for (size_t i = 0; i < g->block_count; i++) {
        const xdc_ir_block *b = g->blocks + i;
        uint32_t parent = b->synthetic_parent;
        if (parent == XDC_IR_NONE) continue;
        if (parent >= g->block_count || parent == i || g->blocks[parent].synthetic_parent != XDC_IR_NONE || b->address != g->blocks[parent].address ||
            (b->reachable && !xdc_ir_dominates(g, parent, (uint32_t)i)) || (b->terminator != XDC_IR_JUMP && b->terminator != XDC_IR_BRANCH &&
            !(b->terminator == XDC_IR_RETURN && !b->instruction_step && g->blocks[parent].terminator == XDC_IR_BRANCH)))
            return ir_error(g, "invalid synthetic control origin");
        for (size_t v = 0; !b->instruction_step && v < g->variable_count; v++)
            if (b->entry[v] != b->output[v]) return ir_error(g, "synthetic control changes physical storage");
        for (size_t p = 0; p < b->predecessor_count; p++) {
            uint32_t from = b->predecessors[p];
            if (from != parent && g->blocks[from].synthetic_parent != parent) return ir_error(g, "outside edge into synthetic control");
        }
    }
    for (size_t n = 0; n < g->node_count; n++) {
        const xdc_ir_node *node = g->nodes + n;
        if (node->block == XDC_IR_NONE || g->blocks[node->block].synthetic_parent == XDC_IR_NONE || node->op == XDC_IR_PHI || g->blocks[node->block].instruction_step) continue;
        if (node->origin.address != g->blocks[node->block].address || node->effects || !node->type.bits || node->op == XDC_IR_LOAD || node->op == XDC_IR_STORE ||
            node->op == XDC_IR_CALL || xdc_ir_is_fp_operation(node->op))
            return ir_error(g, "effect in synthetic control block");
    }
    return true;
}
bool xdc_ir_finalize(xdc_ir_graph *g)
{
    if (!g || g->error) return false;
    if (g->finalized || !g->block_count) return ir_error(g, "invalid SSA finalization");
    for (size_t i = 0; i < g->block_count; i++) {
        xdc_ir_block *b = g->blocks + i;
        if (!b->started || b->terminator == XDC_IR_OPEN) return ir_error(g, "unterminated SSA block");
        for (unsigned edge = 0; edge < b->successor_count; edge++) g->blocks[b->successors[edge]].predecessor_count++;
    }
    for (size_t i = 0; i < g->block_count; i++) {
        xdc_ir_block *b = g->blocks + i;
        if (b->predecessor_count && !(b->predecessors = malloc(b->predecessor_count * sizeof(*b->predecessors)))) return ir_error(g, "cannot allocate SSA predecessors");
        b->predecessor_count = 0;
    }
    for (size_t i = 0; i < g->block_count; i++)
        for (unsigned edge = 0; edge < g->blocks[i].successor_count; edge++) {
            xdc_ir_block *next = g->blocks + g->blocks[i].successors[edge];
            next->predecessors[next->predecessor_count++] = (uint32_t)i;
        }
    uint32_t *queue = malloc(g->block_count * sizeof(*queue));
    if (!queue) return ir_error(g, "cannot allocate SSA reachability queue");
    size_t head = 0, tail = 1;
    queue[0] = 0;
    g->blocks[0].reachable = true;
    while (head < tail) {
        xdc_ir_block *b = g->blocks + queue[head++];
        for (unsigned edge = 0; edge < b->successor_count; edge++) {
            uint32_t next = b->successors[edge];
            if (!g->blocks[next].reachable) {
                g->blocks[next].reachable = true;
                queue[tail++] = next;
            }
        }
    }
    free(queue);
    g->dominator_words = (g->block_count + 63) / 64;
    size_t words = g->dominator_words;
    if (g->block_count > SIZE_MAX / words / sizeof(uint64_t)) return ir_error(g, "SSA dominance size limit");
    g->dominators = calloc(g->block_count * words, sizeof(*g->dominators));
    uint64_t *work = malloc(words * sizeof(*work));
    if (!g->dominators || !work) {
        free(work);
        return ir_error(g, "cannot allocate SSA dominance");
    }
    for (size_t i = 0; i < g->block_count; i++)
        if (g->blocks[i].reachable) {
            uint64_t *dom = g->dominators + i * words;
            if (i == 0) dom[0] = 1;
            else
                for (size_t j = 0; j < g->block_count; j++)
                    if (g->blocks[j].reachable) dom[j / 64] |= UINT64_C(1) << (j % 64);
        }
    bool changed;
    do {
        changed = false;
        for (size_t i = 1; i < g->block_count; i++)
            if (g->blocks[i].reachable) {
                xdc_ir_block *b = g->blocks + i;
                bool first = true;
                for (size_t p = 0; p < b->predecessor_count; p++) {
                    uint32_t pred = b->predecessors[p];
                    if (!g->blocks[pred].reachable) continue;
                    const uint64_t *from = g->dominators + (size_t)pred * words;
                    for (size_t w = 0; w < words; w++) work[w] = first ? from[w] : work[w] & from[w];
                    first = false;
                }
                if (first) memset(work, 0, words * sizeof(*work));
                work[i / 64] |= UINT64_C(1) << (i % 64);
                uint64_t *dom = g->dominators + i * words;
                if (memcmp(work, dom, words * sizeof(*work))) {
                    memcpy(dom, work, words * sizeof(*work));
                    changed = true;
                }
            }
    } while (changed);
    free(work);
    /* The strict dominators of a block form a chain, so the nearest one is
     * the one with the most dominators of its own: the one every other
     * dominator of the block dominates. (Testing each pair of dominators is
     * cubic in the blocks of long straight-line code.) */
    uint32_t *depth = malloc((g->block_count ? g->block_count : 1) * sizeof(*depth));
    if (!depth) return ir_error(g, "cannot allocate SSA dominance");
    for (size_t i = 0; i < g->block_count; i++) {
        const uint64_t *dom = g->dominators + i * words;
        depth[i] = 0;
        for (size_t w = 0; w < words; w++)
            for (uint64_t bits = dom[w]; bits; bits &= bits - 1) depth[i]++;
    }
    for (size_t i = 0; i < g->block_count; i++) {
        xdc_ir_block *b = g->blocks + i;
        if (b->reachable && i) {
            /* The sole predecessor is also the immediate dominator. */
            if (b->predecessor_count == 1) {
                b->immediate_dominator = b->predecessors[0];
                continue;
            }
            const uint64_t *dom = g->dominators + i * words;
            size_t nearest = SIZE_MAX;
            for (size_t w = 0; w < words; w++)
                for (uint64_t bits = dom[w]; bits; bits &= bits - 1) {
                    size_t candidate = w * 64;
                    for (uint64_t low = bits & (~bits + 1); low > 1; low >>= 1) candidate++;
                    if (candidate != i && candidate < g->block_count && (nearest == SIZE_MAX || depth[candidate] > depth[nearest])) nearest = candidate;
                }
            if (nearest != SIZE_MAX) b->immediate_dominator = (uint32_t)nearest;
        }
    }
    free(depth);
    for (size_t i = 0; i < g->block_count; i++) {
        xdc_ir_block *b = g->blocks + i;
        size_t count = b->predecessor_count + (i == 0);
        for (size_t v = 0; v < g->variable_count; v++) {
            xdc_ir_node *phi = g->nodes + b->entry[v];
            if (count && !(phi->inputs = malloc(count * sizeof(*phi->inputs)))) return ir_error(g, "cannot allocate SSA phi inputs");
            phi->input_count = count;
            size_t n = 0;
            if (i == 0) phi->inputs[n++] = g->initial[v];
            for (size_t p = 0; p < b->predecessor_count; p++) phi->inputs[n++] = g->blocks[b->predecessors[p]].output[v];
        }
    }
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if (!ir_phi_topology(g, n)) return ir_error(g, "SSA phi predecessor count differs");
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        for (size_t p = 0; p < n->input_count; p++) {
            uint32_t use = n->block;
            xdc_ir_id before = (xdc_ir_id)i;
            if (n->op == XDC_IR_PHI) {
                if (n->block == 0 && p == 0) {
                    if (g->nodes[n->inputs[p]].block != XDC_IR_NONE) return ir_error(g, "non-entry SSA initial value");
                    continue;
                }
                use = g->blocks[n->block].predecessors[p - (n->block == 0)];
                before = (xdc_ir_id)g->node_count;
                if (!g->blocks[use].reachable) continue;
            }
            if (!ir_available(g, n->inputs[p], use, before)) return ir_error(g, "SSA operand does not dominate its use");
        }
    }
    for (size_t i = 0; i < g->block_count; i++)
        if (g->blocks[i].reachable) {
            xdc_ir_block *b = g->blocks + i;
            if ((b->condition != XDC_IR_NONE && !ir_available(g, b->condition, (uint32_t)i, (xdc_ir_id)g->node_count)) ||
                (b->result != XDC_IR_NONE && !ir_available(g, b->result, (uint32_t)i, (xdc_ir_id)g->node_count)))
                return ir_error(g, "SSA terminator value does not dominate its use");
        }
    if (!ir_control_blocks(g)) return false;
    for (size_t i = 0; i < g->call_summary_count; i++) {
        const xdc_ir_call_summary *s = g->call_summaries + i;
        if (!ir_summary_shape(g, s)) return false;
        const xdc_ir_node *call = g->nodes + s->call;
        if (call->block == XDC_IR_NONE) return ir_error(g, "call summary has no execution block");
        if (!g->blocks[call->block].reachable) continue;
        for (size_t j = 0; j < s->write_count; j++)
            if (!ir_available(g, s->writes[j].address, call->block, s->call) || !ir_available(g, s->writes[j].value, call->block, s->call))
                return ir_error(g, "call summary value does not dominate call");
    }
    g->finalized = true;
    g->current_block = XDC_IR_NONE;
    return true;
}
static bool ir_full(xdc_pc_bitvector a)
{
    return a.width && a.defined == xdc_pc_width_mask(a.width);
}
static bool ir_constant(xdc_pc_bitvector a)
{
    return xdc_pc_bits_constant(a);
}
static uint64_t ir_signed_key(xdc_pc_bitvector a)
{
    return a.value ^ (UINT64_C(1) << (a.width - 1));
}
static xdc_pc_bitvector ir_eval(const xdc_ir_node *n, const xdc_pc_bitvector *a)
{
    unsigned width = n->type.bits;
    uint64_t mask = xdc_pc_width_mask(width), defined = 0, known = 0, value = 0;
    xdc_pc_bitvector x = a[0], y = a[1];
    switch (n->op) {
        case XDC_IR_UNDEFINED: break;
        case XDC_IR_PARAMETER:
        case XDC_IR_STACK_ADDRESS:
        case XDC_IR_RETURN_ADDRESS:
        case XDC_IR_SEGMENT_BASE: defined = mask; break;
        case XDC_IR_POPCOUNT:
            if (ir_full(x)) defined = mask;
            if (ir_constant(x)) {
                known = mask;
                for (uint64_t v = x.value; v; v &= v - 1) ++value;
            }
            break;
        case XDC_IR_CONSTANT:
            defined = known = mask;
            value = n->immediate;
            break;
        case XDC_IR_COPY:
        case XDC_IR_BITCAST:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT:
            defined = x.defined;
            known = x.known;
            value = x.value;
            if (width > x.width) {
                uint64_t high = mask & ~xdc_pc_width_mask(x.width);
                defined |= high;
                known |= high;
            }
            break;
        case XDC_IR_SEXT: {
            defined = x.defined;
            known = x.known;
            value = x.value;
            uint64_t sign = UINT64_C(1) << (x.width - 1), high = mask & ~xdc_pc_width_mask(x.width);
            if (x.defined & sign) defined |= high;
            if (x.known & sign) {
                known |= high;
                if (x.value & sign) value |= high;
            }
            break;
        }
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR: return xdc_pc_bits_logic(x, y, n->op == XDC_IR_AND ? '&' : n->op == XDC_IR_OR ? '|' : '^');
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
            if (ir_full(x) && ir_full(y)) defined = mask;
            else {
                /* Low k bits of addition, subtraction, and multiplication depend
                 * only on the same low k bits of both inputs. Unknown high carrier
                 * bits therefore do not erase a proved low result prefix. */
                uint64_t both = x.defined & y.defined;
                for (unsigned bit = 0; bit < width && (both & (UINT64_C(1) << bit)); bit++) defined |= UINT64_C(1) << bit;
            }
            if (ir_constant(x) && ir_constant(y)) {
                known = mask;
                value = n->op == XDC_IR_ADD ? x.value + y.value : n->op == XDC_IR_SUB ? x.value - y.value : x.value * y.value;
            }
            else if (n->op == XDC_IR_SUB && ir_constant(x) && ir_full(y) && !((y.value | ~y.known) & mask & ~x.value)) {
                /* Every bit y may have is one of x: nothing is borrowed. */
                known = y.known & mask;
                value = (x.value ^ y.value) & known;
            }
            if (n->op == XDC_IR_MUL && ((ir_constant(x) && !x.value) || (ir_constant(y) && !y.value))) defined = known = mask;
            break;
        case XDC_IR_SDIV: return n->immediate ? xdc_pc_bits_checked_div(x, y, true) : xdc_pc_bits_sdiv(x, y);
        case XDC_IR_UDIV: return xdc_pc_bits_checked_div(x, y, false);
        case XDC_IR_UMULH:
        case XDC_IR_UREM128: return xdc_pc_bits_wide_unsigned(a, (unsigned)n->input_count);
        case XDC_IR_BYTE_JOIN: return xdc_pc_bits_byte_join(width, a, (unsigned)n->input_count, n->immediate);
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR:
            if (ir_constant(y) && y.value < width) {
                unsigned shift = (unsigned)y.value;
                if (!shift) return x;
                if (n->op == XDC_IR_SHL) {
                    uint64_t zero = xdc_pc_width_mask(shift);
                    defined = (x.defined << shift) | zero;
                    known = (x.known << shift) | zero;
                    value = x.value << shift;
                } else {
                    uint64_t high = mask & ~xdc_pc_width_mask(width - shift);
                    defined = x.defined >> shift;
                    known = x.known >> shift;
                    value = x.value >> shift;
                    if (n->op == XDC_IR_LSHR) {
                        defined |= high;
                        known |= high;
                    } else {
                        uint64_t sign = UINT64_C(1) << (width - 1);
                        if (x.defined & sign) defined |= high;
                        if (x.known & sign) {
                            known |= high;
                            if (x.value & sign) value |= high;
                        }
                    }
                }
            } else if (ir_full(x) && ir_full(y) && (((~y.known) | y.value) & xdc_pc_width_mask(y.width)) < width) defined = mask;
            break;
        case XDC_IR_EQ:
        case XDC_IR_NE:
        case XDC_IR_ULT:
        case XDC_IR_ULE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
            if (ir_full(x) && ir_full(y)) defined = 1;
            if (ir_constant(x) && ir_constant(y)) {
                known = 1;
                switch (n->op) {
                    case XDC_IR_EQ: value = x.value == y.value; break;
                    case XDC_IR_NE: value = x.value != y.value; break;
                    case XDC_IR_ULT: value = x.value < y.value; break;
                    case XDC_IR_ULE: value = x.value <= y.value; break;
                    case XDC_IR_SLT: value = ir_signed_key(x) < ir_signed_key(y); break;
                    default: value = ir_signed_key(x) <= ir_signed_key(y); break;
                }
            }
            break;
        case XDC_IR_ADD_CARRY:
        case XDC_IR_ADD_OVERFLOW:
        case XDC_IR_SUB_BORROW:
        case XDC_IR_SUB_OVERFLOW:
            if (ir_full(x) && ir_full(y)) defined = 1;
            if (ir_constant(x) && ir_constant(y)) {
                known = 1;
                uint64_t sum = (x.value + y.value) & xdc_pc_width_mask(x.width), difference = x.value - y.value;
                if (n->op == XDC_IR_ADD_CARRY) value = sum < x.value;
                else if (n->op == XDC_IR_SUB_BORROW) value = x.value < y.value;
                else if (n->op == XDC_IR_ADD_OVERFLOW) value = ((~(x.value ^ y.value) & (x.value ^ sum)) >> (x.width - 1)) & 1;
                else value = (((x.value ^ y.value) & (x.value ^ difference)) >> (x.width - 1)) & 1;
            }
            break;
        case XDC_IR_SELECT:
            if (ir_constant(x)) return x.value ? a[1] : a[2];
            if (ir_full(x)) return xdc_pc_bits_join(a[1], a[2]);
            break;
        case XDC_IR_EXTRACT:
            if (n->immediate < 64) {
                defined = x.defined >> n->immediate;
                known = x.known >> n->immediate;
                value = x.value >> n->immediate;
            }
            break;
        case XDC_IR_INSERT: {
            uint64_t field = xdc_pc_width_mask(y.width) << n->immediate;
            defined = (x.defined & ~field) | (y.defined << n->immediate);
            known = (x.known & ~field) | (y.known << n->immediate);
            value = (x.value & ~field) | (y.value << n->immediate);
            break;
        }
        case XDC_IR_RBIT:
            if (ir_full(x)) defined = mask;
            break;
        case XDC_IR_CLZ:
            if (ir_full(x)) {
                defined = mask;
                known = mask & ~(uint64_t)(width * 2 - 1);
            }
            break;
        case XDC_IR_LOAD:
            if (ir_full(y)) defined = mask;
            break;
        case XDC_IR_FP_I_TO_F:
        case XDC_IR_FP_U_TO_F:
        case XDC_IR_FP_F_TO_F:
        case XDC_IR_FP_SQRT:
        case XDC_IR_FP_SIN:
        case XDC_IR_FP_COS:
        case XDC_IR_FP_TAN:
        case XDC_IR_FP_FLOOR:
        case XDC_IR_FP_F_TO_I:
            if (ir_full(y)) defined = mask;
            break;
        case XDC_IR_FP_MUL:
        case XDC_IR_FP_ADD:
        case XDC_IR_FP_SUB:
        case XDC_IR_FP_ATAN2:
            if (ir_full(y) && ir_full(a[2])) defined = mask;
            break;
        case XDC_IR_FP_DIV: return xdc_pc_bits_x86_fp_div(y, a[2]);
        case XDC_IR_FP_COMPARE:
            defined = known = UINT64_C(0xf8);
            if (ir_full(y) && ir_full(a[2])) defined = mask;
            break;
        case XDC_IR_CALL:
            /* The lifter supplies a name only with a validated complete call
             * signature. Unknown memory effects invalidate memory versions, not
             * the declared return carrier. Unresolved signatures remain undefined. */
            if ((n->name && *n->name) || !(n->effects & XDC_IR_EFFECT_UNKNOWN)) defined = mask;
            break;
        default: break;
    }
    return xdc_pc_bits(width, defined, known, value);
}
static bool ir_shape(xdc_ir_graph *g, const xdc_ir_node *n)
{
    size_t count = n->input_count;
    unsigned w = n->type.bits;
    unsigned x = count ? g->nodes[n->inputs[0]].type.bits : 0, y = count > 1 ? g->nodes[n->inputs[1]].type.bits : 0;
    /* IEEE encodings may be manipulated as integers only through an explicit
     * bitcast; FLOAT-tagged arithmetic must never use the integer evaluator. */
    if (n->op >= XDC_IR_TRUNC && n->op <= XDC_IR_SUB_OVERFLOW) {
        if (n->type.kind == XDC_IR_FLOAT) return false;
        for (size_t i = 0; i < count; i++)
            if (g->nodes[n->inputs[i]].type.kind == XDC_IR_FLOAT) return false;
    }
    if (n->op == XDC_IR_EXTRACT || n->op == XDC_IR_INSERT) {
        if (n->type.kind == XDC_IR_FLOAT) return false;
        for (size_t i = 0; i < count; i++)
            if (g->nodes[n->inputs[i]].type.kind == XDC_IR_FLOAT) return false;
    }
    switch (n->op) {
        case XDC_IR_UNDEFINED: return w > 0 && (count == 0 || (count == 1 && x == w && g->nodes[n->inputs[0]].type.kind != XDC_IR_MEMORY));
        case XDC_IR_PARAMETER:
        case XDC_IR_CONSTANT:
        case XDC_IR_STACK_ADDRESS: return count == 0 && w > 0;
        case XDC_IR_RETURN_ADDRESS: return !count && (w == 32 || w == 64) && n->type.kind == XDC_IR_INTEGER;
        case XDC_IR_SEGMENT_BASE:
            /* In real mode only the variadic argument area has a 16-bit base. */
            return count == 0 && (((w == 64 || w == 32) && n->immediate < 6) || (w == 16 && n->immediate == XDC_VARIADIC_AREA));
        case XDC_IR_MEMORY_ENTRY:
        case XDC_IR_FP_STATE_ENTRY: return count == 0 && n->type.kind == XDC_IR_MEMORY;
        case XDC_IR_PHI:
            if (!ir_phi_topology(g, n)) return false;
            for (size_t i = 0; i < count; i++)
                if (g->nodes[n->inputs[i]].type.bits != w) return false;
            return true;
        case XDC_IR_COPY: return count == 1 && w == x && ((n->type.kind == XDC_IR_FLOAT) == (g->nodes[n->inputs[0]].type.kind == XDC_IR_FLOAT));
        case XDC_IR_POPCOUNT:
            return count == 1 && w == x && (w == 8 || w == 16 || w == 32 || w == 64) && n->immediate == 0 &&
                   n->type.kind == XDC_IR_INTEGER && g->nodes[n->inputs[0]].type.kind == XDC_IR_INTEGER;
        case XDC_IR_BITCAST:
            return count == 1 && w == x && (w == 32 || w == 64) &&
                   ((n->type.kind == XDC_IR_FLOAT && g->nodes[n->inputs[0]].type.kind == XDC_IR_INTEGER) ||
                    (n->type.kind == XDC_IR_INTEGER && g->nodes[n->inputs[0]].type.kind == XDC_IR_FLOAT));
        case XDC_IR_TRUNC: return count == 1 && w <= x;
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT: return count == 1 && w >= x && x > 0;
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR: return count == 2 && w == x && x == y && w > 0;
        case XDC_IR_SDIV:
        case XDC_IR_UDIV:
            return count == 2 && w == x && x == y && w > 0 && n->type.kind == XDC_IR_INTEGER && g->nodes[n->inputs[0]].type.kind == XDC_IR_INTEGER &&
                   g->nodes[n->inputs[1]].type.kind == XDC_IR_INTEGER;
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR: return count == 2 && w == x && y > 0;
        case XDC_IR_EQ:
        case XDC_IR_NE:
        case XDC_IR_ULT:
        case XDC_IR_ULE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
        case XDC_IR_ADD_CARRY:
        case XDC_IR_ADD_OVERFLOW:
        case XDC_IR_SUB_BORROW:
        case XDC_IR_SUB_OVERFLOW: return count == 2 && w == 1 && x == y && x > 0;
        case XDC_IR_SELECT: return count == 3 && x == 1 && y == w && g->nodes[n->inputs[2]].type.bits == w;
        case XDC_IR_RBIT:
        case XDC_IR_CLZ:
            return count == 1 && (w == 32 || w == 64) && x == w && !n->immediate &&
                   n->type.kind == XDC_IR_INTEGER && g->nodes[n->inputs[0]].type.kind == XDC_IR_INTEGER;
        case XDC_IR_EXTRACT: return count == 1 && w > 0 && n->immediate < x && w <= x - n->immediate;
        case XDC_IR_INSERT: return count == 2 && w == x && y > 0 && n->immediate < w && y <= w - n->immediate;
        case XDC_IR_UMULH:
        case XDC_IR_UREM128:
            if (w != 64 || n->type.kind != XDC_IR_INTEGER || n->effects ||
                (n->op == XDC_IR_UMULH ? count != 2 || n->immediate : count != 4 || n->immediate > 1)) return false;
            for (size_t i = 0; i < count; i++) {
                xdc_ir_type t = g->nodes[n->inputs[i]].type;
                if (t.bits != 64 || t.kind != XDC_IR_INTEGER) return false;
            }
            return true;
        case XDC_IR_BYTE_JOIN:
            if (n->type.kind != XDC_IR_INTEGER || (w != 8 && w != 16 && w != 32 && w != 64) || count != w / 8 || (n->immediate >> (count * 3)) || n->effects)
                return false;
            for (size_t i = 0; i < count; i++) {
                xdc_ir_type t = g->nodes[n->inputs[i]].type;
                unsigned offset = (unsigned)((n->immediate >> (i * 3)) & 7) * 8;
                if ((t.kind != XDC_IR_INTEGER && t.kind != XDC_IR_POINTER) || t.bits < 8 || offset > t.bits - 8) return false;
            }
            return true;
        case XDC_IR_LOAD: return count == 2 && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && y > 0 && w > 0;
        case XDC_IR_STORE:
            return count == 3 && n->type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && y > 0 && g->nodes[n->inputs[2]].type.bits > 0;
        case XDC_IR_CALL: return true; /* Effect/signature validation belongs to call recovery. */
        case XDC_IR_MEMORY_CLOBBER: return count >= 1 && n->type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY;
        case XDC_IR_FP_I_TO_F:
        case XDC_IR_FP_U_TO_F:
            return count == 2 && n->type.kind == XDC_IR_FLOAT && (w == 32 || w == 64 || (w == 80 && n->op == XDC_IR_FP_I_TO_F)) && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY &&
                   g->nodes[n->inputs[1]].type.kind == XDC_IR_INTEGER && (y == 32 || y == 64) &&
                   (n->op == XDC_IR_FP_U_TO_F ? y == 64 && !g->nodes[n->inputs[1]].type.is_signed : g->nodes[n->inputs[1]].type.is_signed);
        case XDC_IR_FP_F_TO_F:
            return count == 2 && n->type.kind == XDC_IR_FLOAT && (w == 32 || w == 64 || w == 80) && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY &&
                   g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT && (y == 32 || y == 64 || y == 80) && y != w;
        case XDC_IR_FP_ATAN2:
            return count == 3 && n->type.kind == XDC_IR_FLOAT && !n->immediate && w == 80 &&
                   g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT && y == w &&
                   g->nodes[n->inputs[2]].type.kind == XDC_IR_FLOAT && g->nodes[n->inputs[2]].type.bits == w;
        case XDC_IR_FP_SIN:
        case XDC_IR_FP_COS:
        case XDC_IR_FP_TAN:
        case XDC_IR_FP_SQRT:
        case XDC_IR_FP_FLOOR:
            return count == 2 && n->type.kind == XDC_IR_FLOAT && !n->immediate &&
                   (w == 80 ? n->op != XDC_IR_FP_FLOOR : ((w == 32 || w == 64) && (n->op == XDC_IR_FP_SQRT || n->op == XDC_IR_FP_FLOOR))) &&
                   g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT && y == w;
        case XDC_IR_FP_F_TO_I:
            return count == 2 && n->type.kind == XDC_IR_INTEGER && (w == 32 || w == 64 || (g->address16 && w == 16 && y == 80)) &&
                   (n->type.is_signed ? n->immediate == 1 : (n->immediate == 2 || (w == 64 && n->immediate == 1)) && y != 80) &&
                   g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT && (y == 32 || y == 64 || y == 80);
        case XDC_IR_FP_COMPARE:
            return count == 3 && n->type.kind == XDC_IR_INTEGER && w == 8 && !n->type.is_signed && n->immediate <= 1 &&
                   g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT && (y == 32 || y == 64 || y == 80) &&
                   g->nodes[n->inputs[2]].type.kind == XDC_IR_FLOAT && g->nodes[n->inputs[2]].type.bits == y;
        case XDC_IR_FP_MUL:
        case XDC_IR_FP_ADD:
        case XDC_IR_FP_SUB:
        case XDC_IR_FP_DIV:
            return count == 3 && (n->op != XDC_IR_FP_DIV || !n->immediate) && n->type.kind == XDC_IR_FLOAT && (w == 32 || w == 64 || w == 80) &&
                   g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT && y == w &&
                   g->nodes[n->inputs[2]].type.kind == XDC_IR_FLOAT && g->nodes[n->inputs[2]].type.bits == w;
        case XDC_IR_FP_FUSED:
            return count == 4 && n->type.kind == XDC_IR_FLOAT && (w == 32 || w == 64) && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].type.kind == XDC_IR_FLOAT &&
                   y == w && g->nodes[n->inputs[2]].type.kind == XDC_IR_FLOAT && g->nodes[n->inputs[2]].type.bits == w && g->nodes[n->inputs[3]].type.kind == XDC_IR_FLOAT &&
                   g->nodes[n->inputs[3]].type.bits == w;
        case XDC_IR_FP_STATE_AFTER:
            return count == 2 && n->type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY &&
                   xdc_ir_is_fp_operation(g->nodes[n->inputs[1]].op) && g->nodes[n->inputs[1]].inputs[0] == n->inputs[0];
        case XDC_IR_FP_STATE_CLOBBER:
            return count == 2 && n->type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[0]].type.kind == XDC_IR_MEMORY && g->nodes[n->inputs[1]].op == XDC_IR_CALL;
    }
    return false;
}
/* The shared width-zero representation does not grant interchangeability:
 * guest-memory and FP-environment versions have distinct roots. A monotone
 * domain union through phi cycles rejects every cross-domain dependency. */
static bool ir_token_domains(xdc_ir_graph *g)
{
    unsigned char *domains = calloc(g->node_count, 1);
    if (!domains) return ir_error(g, "cannot allocate SSA token domains");
    bool changed = true, ok = true;
    for (size_t iteration = 0; changed; iteration++) {
        if (iteration > g->node_count) {
            ok = false;
            break;
        }
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->type.kind != XDC_IR_MEMORY) continue;
            unsigned char domain = 0;
            if (n->op == XDC_IR_FP_STATE_ENTRY || n->op == XDC_IR_FP_STATE_AFTER || n->op == XDC_IR_FP_STATE_CLOBBER) domain = 2;
            else if (n->op == XDC_IR_MEMORY_ENTRY || n->op == XDC_IR_STORE || n->op == XDC_IR_MEMORY_CLOBBER || n->op == XDC_IR_CALL) domain = 1;
            else if (n->op == XDC_IR_PHI || n->op == XDC_IR_COPY)
                for (size_t p = 0; p < n->input_count; p++) domain |= domains[n->inputs[p]];
            domain |= domains[i];
            if (domain != domains[i]) {
                domains[i] = domain;
                changed = true;
            }
        }
    }
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
        if (n->type.kind == XDC_IR_MEMORY && domains[i] != 1 && domains[i] != 2) {
            ok = false;
            break;
        }
        unsigned expected = 0;
        if (n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_MEMORY_CLOBBER) expected = 1;
        if (xdc_ir_is_fp_operation(n->op) || n->op == XDC_IR_FP_STATE_AFTER || n->op == XDC_IR_FP_STATE_CLOBBER) expected = 2;
        if (expected && domains[n->inputs[0]] != expected) {
            ok = false;
            break;
        }
        if (n->op == XDC_IR_CALL)
            for (size_t p = 0; p < n->input_count; p++)
                if (g->nodes[n->inputs[p]].type.kind == XDC_IR_MEMORY && domains[n->inputs[p]] != 1) {
                    ok = false;
                    break;
                }
    }
    free(domains);
    return ok || ir_error(g, "invalid or mixed SSA token domain");
}
static bool ir_same_facts(xdc_pc_bitvector a, xdc_pc_bitvector b)
{
    return a.width == b.width && a.defined == b.defined && a.known == b.known && a.value == b.value;
}
/* A web of unresolved scalar phis connected through phi inputs whose only
 * non-phi source is one value is that value: per-phi identity misses such
 * cycles (for example a register carried through an irreducible loop). */
static bool ir_collapse_phi_webs(xdc_ir_graph *g)
{
    size_t n_count = g->node_count ? g->node_count : 1;
    bool changed = false;
    uint32_t *seen = calloc(n_count, sizeof(*seen)), number = 0; /* The web each phi was found in. */
    xdc_ir_id *stack = malloc(n_count * sizeof(*stack)), *web = malloc(n_count * sizeof(*web));
    if (!seen || !stack || !web) {
        free(seen);
        free(stack);
        free(web);
        ir_error(g, "phi web allocation");
        return false;
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *root = g->nodes + i;
        if (root->op != XDC_IR_PHI || seen[i] || root->replacement != XDC_IR_NONE || root->type.kind == XDC_IR_MEMORY || root->block == XDC_IR_NONE ||
            !g->blocks[root->block].reachable)
            continue;
        size_t top = 0, members = 0;
        xdc_ir_id source = XDC_IR_NONE;
        bool single = true;
        stack[top++] = (xdc_ir_id)i;
        seen[i] = ++number;
        while (top) {
            xdc_ir_id id = stack[--top];
            web[members++] = id;
            const xdc_ir_node *n = g->nodes + id;
            const xdc_ir_block *b = g->blocks + n->block;
            for (size_t k = 0; k < n->input_count; k++) {
                if (!(n->block == 0 && k == 0)) {
                    size_t p = k - (n->block == 0);
                    if (p >= b->predecessor_count || !g->blocks[b->predecessors[p]].reachable) continue;
                }
                xdc_ir_id input = xdc_ir_resolve(g, n->inputs[k]);
                if (input >= g->node_count) {
                    single = false;
                    continue;
                }
                const xdc_ir_node *m = g->nodes + input;
                /* A phi of an earlier web that kept its own value is a source
                 * like any other: nothing it reaches is left for this web. */
                if (m->op == XDC_IR_PHI && m->replacement == XDC_IR_NONE && m->block != XDC_IR_NONE && (!seen[input] || seen[input] == number)) {
                    if (!seen[input]) {
                        seen[input] = number;
                        stack[top++] = input;
                    }
                } else if (source == XDC_IR_NONE) source = input;
                else if (source != input) single = false;
            }
        }
        if (!single || source == XDC_IR_NONE || members < 2) continue;
        for (size_t k = 0; k < members; k++)
            if (web[k] != source) {
                g->nodes[web[k]].replacement = source;
                changed = true;
            }
    }
    free(seen);
    free(stack);
    free(web);
    return changed;
}
/* Nodes looked at over all rounds: compiled code needs a few rounds. */
#define IR_WORK_LIMIT ((size_t)20000000)
bool xdc_ir_analyze(xdc_ir_graph *g, size_t limit)
{
    if (!g || g->error) return false;
    if (!g->finalized) return ir_error(g, "SSA graph is not finalized");
    for (size_t i = 0; i < g->call_summary_count; i++)
        if (!ir_summary_shape(g, g->call_summaries + i)) return false;
    for (size_t i = 0; i < g->node_count; i++)
        if (!ir_shape(g, g->nodes + i)) return ir_error(g, "invalid SSA operation shape");
    if (!ir_token_domains(g)) return false;
    if (!limit) limit = g->node_count * 2 + 64;
    /* A node whose inputs have not changed since it was evaluated gives what it
     * gave then: only its turn is skipped, so the order and the number of
     * iterations are those of evaluating every node. */
    uint64_t *changed_at = calloc(g->node_count * 2, sizeof(*changed_at)), *evaluated_at = changed_at + g->node_count, now = 0;
    if (!changed_at) return ir_error(g, "cannot allocate SSA propagation");
    bool changed = true;
    for (size_t iteration = 0; changed; iteration++) {
        if (iteration >= limit || iteration * g->node_count > IR_WORK_LIMIT) {
            free(changed_at);
            return ir_error(g, "SSA propagation iteration limit exceeded");
        }
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_node *n = g->nodes + i;
            if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
            if (evaluated_at[i]) {
                bool due = n->op == XDC_IR_CALL; /* Its summary names more values. */
                for (size_t p = 0; !due && p < n->input_count; p++) due = changed_at[n->inputs[p]] >= evaluated_at[i];
                if (!due) continue;
            }
            evaluated_at[i] = ++now;
            bool reached = false;
            xdc_pc_bitvector facts = {0};
            if (n->op == XDC_IR_PHI) {
                const xdc_ir_block *block = g->blocks + n->block;
                for (size_t p = 0; p < n->input_count; p++) {
                    if (!(n->block == 0 && p == 0) && !g->blocks[block->predecessors[p - (n->block == 0)]].reachable) continue;
                    const xdc_ir_node *from = g->nodes + n->inputs[p];
                    if (!from->facts_reached) continue;
                    facts = reached ? xdc_pc_bits_join(facts, from->facts) : from->facts;
                    reached = true;
                }
            } else {
                xdc_pc_bitvector args[8] = {{0}};
                reached = true;
                for (size_t p = 0; p < n->input_count; p++) {
                    const xdc_ir_node *from = g->nodes + n->inputs[p];
                    if (!from->facts_reached) reached = false;
                    if (p < 8) args[p] = from->facts;
                }
                if (n->op == XDC_IR_CALL) {
                    const xdc_ir_call_summary *summary = xdc_ir_get_call_summary(g, (xdc_ir_id)i);
                    if (summary)
                        for (size_t w = 0; w < summary->write_count; w++)
                            if (!g->nodes[summary->writes[w].address].facts_reached || !g->nodes[summary->writes[w].value].facts_reached) reached = false;
                }
                if (reached) facts = ir_eval(n, args);
            }
            if (reached && (!n->facts_reached || !ir_same_facts(n->facts, facts))) {
                n->facts = facts;
                n->facts_reached = true;
                changed_at[i] = now;
                changed = true;
            }
        }
    }
    free(changed_at);
    /* Remove only identity nodes. Algebraic/condition rewrites are separately
     * checked by the AST layer; no textual rendering drives this analysis. */
    changed = true;
    for (size_t round = 0; changed; round++) {
        if (round * g->node_count > IR_WORK_LIMIT) return ir_error(g, "SSA identity work limit exceeded");
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_node *n = g->nodes + i;
            if (n->replacement != XDC_IR_NONE) continue;
            xdc_ir_id replacement = XDC_IR_NONE;
            if (n->op == XDC_IR_COPY || ((n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && n->type.bits == g->nodes[n->inputs[0]].type.bits))
                replacement = xdc_ir_resolve(g, n->inputs[0]);
            else if (n->op == XDC_IR_SELECT && ir_constant(g->nodes[n->inputs[0]].facts))
                replacement = xdc_ir_resolve(g, n->inputs[g->nodes[n->inputs[0]].facts.value ? 1 : 2]);
            else if (n->op == XDC_IR_PHI && g->blocks[n->block].reachable) {
                bool different = false;
                const xdc_ir_block *b = g->blocks + n->block;
                for (size_t p = 0; p < n->input_count; p++) {
                    if (!(n->block == 0 && p == 0) && !g->blocks[b->predecessors[p - (n->block == 0)]].reachable) continue;
                    xdc_ir_id input = xdc_ir_resolve(g, n->inputs[p]);
                    if (input == i) continue;
                    if (replacement == XDC_IR_NONE) replacement = input;
                    else if (replacement != input) {
                        different = true;
                        break;
                    }
                }
                if (different) replacement = XDC_IR_NONE;
            }
            if (replacement != XDC_IR_NONE && replacement != i) {
                n->replacement = replacement;
                changed = true;
            }
        }
        if (!changed) changed = ir_collapse_phi_webs(g);
    }
    if (g->fold_stack && !g->error) (void)xdc_stack_fold_phis(g, g->fold_stack - 1, g->variable_bits[g->fold_stack - 1]);
    return !g->error;
}
static bool ir_same_type(xdc_ir_type a, xdc_ir_type b)
{
    return a.bits == b.bits && a.kind == b.kind && a.is_signed == b.is_signed && a.pointee_bits == b.pointee_bits && a.pointee_signed == b.pointee_signed;
}
/* Pure address arithmetic over identical operands computes one address. */
static bool ir_same_address(const xdc_ir_graph *g, xdc_ir_id a, xdc_ir_id b, unsigned depth)
{
    a = xdc_ir_resolve(g, a);
    b = xdc_ir_resolve(g, b);
    if (a == b) return a != XDC_IR_NONE;
    if (a == XDC_IR_NONE || b == XDC_IR_NONE || depth > 16) return false;
    const xdc_ir_node *x = g->nodes + a, *y = g->nodes + b;
    if (x->op != y->op || x->input_count != y->input_count || x->immediate != y->immediate || !ir_same_type(x->type, y->type)) return false;
    if (x->op == XDC_IR_CONSTANT) return true;
    if (x->op != XDC_IR_ADD && x->op != XDC_IR_SUB && x->op != XDC_IR_COPY && x->op != XDC_IR_ZEXT && x->op != XDC_IR_SEXT && x->op != XDC_IR_TRUNC &&
        x->op != XDC_IR_EXTRACT)
        return false;
    for (size_t i = 0; i < x->input_count; i++)
        if (!ir_same_address(g, x->inputs[i], y->inputs[i], depth + 1)) return false;
    return true;
}
bool xdc_ir_merge_loads(xdc_ir_graph *g, size_t *merged)
{
    if (merged) *merged = 0;
    if (!g || g->error || !g->finalized) return false;
    size_t count = 0, work = 4000000;
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || n->input_count != 2 || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || (n->effects & XDC_IR_EFFECT_VOLATILE)) continue;
        xdc_ir_id memory = xdc_ir_resolve(g, n->inputs[0]), address = xdc_ir_resolve(g, n->inputs[1]);
        for (size_t j = 0; j < i; j++) {
            if (!work--) return ir_error(g, "load merge work limit");
            const xdc_ir_node *m = g->nodes + j;
            if (m->op != XDC_IR_LOAD || m->input_count != 2 || m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || (m->effects & XDC_IR_EFFECT_VOLATILE) ||
                !ir_same_type(m->type, n->type) || xdc_ir_resolve(g, m->inputs[0]) != memory || !ir_same_address(g, m->inputs[1], address, 0))
                continue;
            if (m->block != n->block && !xdc_ir_dominates(g, m->block, n->block)) continue;
            xdc_ir_id *input = malloc(sizeof(*input));
            if (!input) return ir_error(g, "load merge allocation");
            free(n->inputs);
            n->inputs = input;
            n->inputs[0] = (xdc_ir_id)j;
            n->input_count = 1;
            n->op = XDC_IR_COPY;
            n->effects = 0;
            count++;
            break;
        }
    }
    if (merged) *merged = count;
    return !count || xdc_ir_refresh(g);
}
bool xdc_ir_refresh(xdc_ir_graph *g)
{
    if (!g || g->error) return false;
    if (!g->finalized) return ir_error(g, "SSA refresh requires finalized graph");
    /* A rewrite may change nodes but cannot smuggle invalid identifiers past
     * shape checks, which inspect operand types directly. Check every node,
     * including unreachable and entry nodes, before following dependencies. */
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if ((n->block != XDC_IR_NONE && n->block >= g->block_count) || (n->input_count && !n->inputs)) return ir_error(g, "SSA refresh invalid node storage");
        if (!ir_phi_topology(g, n)) return ir_error(g, "SSA refresh phi predecessor count differs");
        for (size_t p = 0; p < n->input_count; p++)
            if (n->inputs[p] >= g->node_count) return ir_error(g, "SSA refresh invalid operand");
    }
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->entry || !block->output || (block->predecessor_count && !block->predecessors)) return ir_error(g, "SSA refresh invalid block storage");
        for (size_t p = 0; p < block->predecessor_count; p++)
            if (block->predecessors[p] >= g->block_count) return ir_error(g, "SSA refresh invalid predecessor");
        for (size_t v = 0; v < g->variable_count; v++)
            if (block->entry[v] >= g->node_count || block->output[v] >= g->node_count || g->initial[v] >= g->node_count)
                return ir_error(g, "SSA refresh invalid variable binding");
    }
    for (size_t b = 0; b < g->block_count; b++)
        for (size_t v = 0; v < g->variable_count; v++) {
            const xdc_ir_block *block = g->blocks + b;
            xdc_ir_node *phi = g->nodes + block->entry[v];
            if (phi->op != XDC_IR_PHI || phi->block != b || phi->type.bits != g->variable_bits[v] || phi->input_count != block->predecessor_count + (b == 0))
                return ir_error(g, "SSA refresh changed phi topology");
            size_t p = 0;
            if (!b) phi->inputs[p++] = g->initial[v];
            for (size_t e = 0; e < block->predecessor_count; e++) phi->inputs[p++] = g->blocks[block->predecessors[e]].output[v];
        }
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        n->replacement = XDC_IR_NONE;
        n->facts_reached = false;
        memset(&n->facts, 0, sizeof(n->facts));
        if (n->block == XDC_IR_NONE) {
            for (size_t p = 0; p < n->input_count; p++)
                if (g->nodes[n->inputs[p]].block != XDC_IR_NONE || n->inputs[p] >= i) return ir_error(g, "SSA refresh invalid entry dependency");
            continue;
        }
        if (!g->blocks[n->block].reachable) continue;
        for (size_t p = 0; p < n->input_count; p++) {
            uint32_t use = n->block;
            xdc_ir_id before = (xdc_ir_id)i;
            if (n->op == XDC_IR_PHI) {
                if (!n->block && !p) {
                    if (n->inputs[p] >= g->node_count || g->nodes[n->inputs[p]].block != XDC_IR_NONE) return ir_error(g, "SSA refresh non-entry initial value");
                    continue;
                }
                use = g->blocks[n->block].predecessors[p - (n->block == 0)];
                before = (xdc_ir_id)g->node_count;
                if (!g->blocks[use].reachable) continue;
            }
            if (!ir_available(g, n->inputs[p], use, before)) return ir_error(g, "SSA rewrite operand does not dominate use");
        }
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            const xdc_ir_block *block = g->blocks + b;
            if ((block->condition != XDC_IR_NONE && !ir_available(g, block->condition, (uint32_t)b, (xdc_ir_id)g->node_count)) ||
                (block->result != XDC_IR_NONE && !ir_available(g, block->result, (uint32_t)b, (xdc_ir_id)g->node_count)))
                return ir_error(g, "SSA rewrite terminator does not dominate use");
        }
    for (size_t i = 0; i < g->call_summary_count; i++) {
        const xdc_ir_call_summary *s = g->call_summaries + i;
        if (!ir_summary_shape(g, s)) return false;
        const xdc_ir_node *call = g->nodes + s->call;
        for (size_t j = 0; j < s->write_count; j++)
            if (!ir_available(g, s->writes[j].address, call->block, s->call) || !ir_available(g, s->writes[j].value, call->block, s->call))
                return ir_error(g, "SSA rewrite invalidates call summary dominance");
    }
    if (!ir_control_blocks(g)) return false;
    return xdc_ir_analyze(g, 0);
}
