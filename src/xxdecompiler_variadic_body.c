/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_variadic_body.h"
#include <stdlib.h>
#include <string.h>

enum { AT_UNREACHED, AT_KNOWN, AT_OTHER };
typedef struct place {
    unsigned char state;
    int64_t offset; /* From the incoming stack pointer. */
} place;
#define LOWEST INT64_MIN
#define NOWHERE INT64_MAX
typedef struct body {
    xdc_ir_graph *g;
    xdc_variadic *v;
    place *at;
    unsigned char *live;
    int64_t *low; /* How far below the area's start a value derived from it may point. */
    xdc_ir_id *stack;
    size_t count;
    const char *problem;
    xdc_ir_id *first_new; /* Of index_joined: the first of the nodes this one needs before it. */
} body;

/* Registers saved in the frame, as offsets from the incoming stack pointer. */
typedef struct saved_area {
    int64_t start, used, end; /* [used, end) is filled; the first register's place would be `start`. */
    int64_t base;             /* Where the va_list member points. */
    int64_t reach;            /* How far below that the registers go. */
    xdc_ir_id id;
} saved_area;
#define NEW_NODE 4 /* In live: index_joined made it. */
#define VECTOR_AREA 4096 /* Tells the places of ARM64's two areas apart. */

static bool refuse(body *b, const char *problem)
{
    if (!b->problem) b->problem = problem;
    return false;
}
static int64_t signed_value(uint64_t v, unsigned bits)
{
    return bits == 64 ? (int64_t)v : (int64_t)((v & xdc_pc_width_mask(bits)) ^ (UINT64_C(1) << (bits - 1))) - (int64_t)(UINT64_C(1) << (bits - 1));
}
static bool reached(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    return n->block == XDC_IR_NONE || (n->block < g->block_count && g->blocks[n->block].reachable);
}
static bool from_reached(const xdc_ir_graph *g, const xdc_ir_node *n, size_t i)
{
    if (n->op != XDC_IR_PHI) return true;
    const xdc_ir_block *k = g->blocks + n->block;
    if (n->block == 0 && i == 0) return true;
    return g->blocks[k->predecessors[i - (n->block == 0)]].reachable;
}
static bool constant(const xdc_ir_graph *g, xdc_ir_id id, int64_t *value)
{
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_CONSTANT) return *value = signed_value(n->immediate, n->type.bits), true;
    if (!n->facts_reached || !xdc_pc_bits_constant(n->facts)) return false;
    return *value = signed_value(n->facts.value, n->type.bits), true;
}
static place place_of(const body *b, const xdc_ir_node *n)
{
    const xdc_ir_graph *g = b->g;
    const place other = {AT_OTHER, 0};
    int64_t c;
    if (n->op == XDC_IR_STACK_ADDRESS) return (place){AT_KNOWN, 0};
    if (n->type.bits != b->v->width || n->type.kind == XDC_IR_FLOAT) return other;
    if (n->op == XDC_IR_PHI) {
        place out = {AT_UNREACHED, 0};
        for (size_t i = 0; i < n->input_count; i++) {
            const place p = b->at[n->inputs[i]];
            if (!from_reached(g, n, i) || p.state == AT_UNREACHED) continue;
            if (out.state == AT_UNREACHED) out = p;
            else if (p.state != AT_KNOWN || out.state != AT_KNOWN || p.offset != out.offset) return other;
        }
        return out;
    }
    if ((n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && g->nodes[n->inputs[0]].type.bits == n->type.bits) return b->at[n->inputs[0]];
    if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2) {
        place p = b->at[n->inputs[0]];
        if (n->op == XDC_IR_ADD && b->at[n->inputs[1]].state == AT_KNOWN && constant(g, n->inputs[0], &c)) p = b->at[n->inputs[1]];
        else if (!constant(g, n->inputs[1], &c)) return p.state == AT_UNREACHED ? p : other;
        if (p.state == AT_KNOWN) p.offset = signed_value((uint64_t)p.offset + (n->op == XDC_IR_ADD ? (uint64_t)c : 0 - (uint64_t)c), b->v->width);
        return p;
    }
    if ((n->op == XDC_IR_OR || n->op == XDC_IR_AND) && b->v->aligned && constant(g, n->inputs[1], &c)) {
        /* Offsets keep the low four bits: an OR of zero bits adds, an AND rounds down. */
        place p = b->at[n->inputs[0]];
        if (p.state != AT_KNOWN) return p.state == AT_UNREACHED ? p : other;
        if (n->op == XDC_IR_OR && c >= 0 && c < 16 && !(p.offset & c)) p.offset += c;
        else if (n->op == XDC_IR_AND && (c == -16 || c == -8 || c == -4)) p.offset &= c;
        else return other;
        return p;
    }
    return other;
}
static void find_places(body *b)
{
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < b->count; i++) {
            if (b->at[i].state == AT_OTHER || !reached(b->g, b->g->nodes + i)) continue;
            const place p = place_of(b, b->g->nodes + i);
            if (p.state == b->at[i].state && p.offset == b->at[i].offset) continue;
            /* Only ever unreached, known, other: this ends. */
            b->at[i] = b->at[i].state == AT_KNOWN ? (place){AT_OTHER, 0} : p;
            changed = true;
        }
    }
}
static void mark(body *b, xdc_ir_id id)
{
    size_t top = 0;
    if (id >= b->count || b->live[id]) return;
    b->live[id] = 1;
    b->stack[top++] = id;
    while (top) {
        const xdc_ir_node *n = b->g->nodes + b->stack[--top];
        for (size_t i = 0; i < n->input_count; i++)
            if (from_reached(b->g, n, i) && !b->live[n->inputs[i]]) {
                b->live[n->inputs[i]] = 1;
                b->stack[top++] = n->inputs[i];
            }
    }
}
/* What the function does or gives back, and what that is computed from. A
 * register that merely still holds something is none of it. */
static void find_live(body *b)
{
    const xdc_ir_graph *g = b->g;
    memset(b->live, 0, b->count);
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_op op = g->nodes[i].op;
        if (g->nodes[i].block != XDC_IR_NONE && reached(g, g->nodes + i) &&
            (op == XDC_IR_LOAD || op == XDC_IR_STORE || op == XDC_IR_CALL || op == XDC_IR_MEMORY_CLOBBER || xdc_ir_is_fp_operation(op)))
            mark(b, (xdc_ir_id)i);
    }
    for (size_t k = 0; k < g->block_count; k++) {
        const xdc_ir_block *block = g->blocks + k;
        if (!block->reachable) continue;
        if (block->terminator == XDC_IR_BRANCH) mark(b, block->condition);
        if (block->terminator != XDC_IR_RETURN) continue;
        if (block->result != XDC_IR_NONE) mark(b, block->result);
        for (unsigned r = 0; r < b->v->result_count; r++) mark(b, block->output[b->v->result_variables[r]]);
    }
}
/* Whether something else in the body takes the value: then a register that
 * holds it at a return may be no more than a leftover. */
static bool used_elsewhere(const body *b, xdc_ir_id value)
{
    const xdc_ir_graph *g = b->g;
    value = xdc_ir_resolve(g, value);
    while (g->nodes[value].op == XDC_IR_ZEXT || g->nodes[value].op == XDC_IR_SEXT) value = xdc_ir_resolve(g, g->nodes[value].inputs[0]);
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!b->live[i] || !reached(g, n) || n->op == XDC_IR_PHI || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) continue;
        for (size_t k = 0; k < n->input_count; k++) {
            xdc_ir_id in = xdc_ir_resolve(g, n->inputs[k]);
            while (g->nodes[in].op == XDC_IR_TRUNC || g->nodes[in].op == XDC_IR_ZEXT || g->nodes[in].op == XDC_IR_SEXT) in = xdc_ir_resolve(g, g->nodes[in].inputs[0]);
            if (in == value) return true;
        }
    }
    return false;
}
static bool is_address(const xdc_ir_node *n, size_t i)
{
    return (n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) && i == 1;
}
static unsigned access_bytes(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    return (n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits) / 8;
}
/* The node takes the place itself, not what is stored there. */
static bool takes(const body *b, size_t id, size_t i)
{
    const xdc_ir_node *n = b->g->nodes + id;
    return b->live[id] && reached(b->g, n) && from_reached(b->g, n, i) && b->at[n->inputs[i]].state == AT_KNOWN && b->at[id].state != AT_KNOWN && !is_address(n, i) &&
           n->op != XDC_IR_CALL;
}
static bool passes(const body *b, size_t id, size_t i)
{
    const xdc_ir_node *n = b->g->nodes + id;
    return n->op == XDC_IR_CALL && b->live[id] && reached(b->g, n) && b->at[n->inputs[i]].state == AT_KNOWN;
}
/* A place plus an index: the constants added to that later belong to the
 * place. Its lowest and highest use, or false where there is none. */
static bool indexed_uses(const body *b, xdc_ir_id id, int64_t offset, int64_t *low, int64_t *high, unsigned depth)
{
    const xdc_ir_graph *g = b->g;
    bool found = false;
    int64_t c;
    if (depth > 6) return false;
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!b->live[i] || !reached(g, n)) continue;
        for (size_t k = 0; k < n->input_count; k++) {
            if (n->inputs[k] != id || !from_reached(g, n, k)) continue;
            int64_t at = offset;
            if ((n->op == XDC_IR_ADD && constant(g, n->inputs[1 - k], &c)) || (n->op == XDC_IR_SUB && !k && constant(g, n->inputs[1], &c) && (c = -c, true))) {
                if (indexed_uses(b, (xdc_ir_id)i, offset + c, low, high, depth + 1)) found = true;
                continue;
            }
            if (n->op == XDC_IR_COPY || (n->op == XDC_IR_ADD && b->at[i].state != AT_KNOWN)) {
                if (indexed_uses(b, (xdc_ir_id)i, offset, low, high, depth + 1)) found = true;
                continue;
            }
            if (!found && *low == NOWHERE) *high = at;
            if (at < *low) *low = at;
            if (at > *high) *high = at;
            found = true;
        }
    }
    return found;
}
/* Where the node uses the place it takes: at that place, or, with an index
 * and more constants added, where those end. */
static int64_t used_at(const body *b, size_t id, size_t i)
{
    const xdc_ir_node *n = b->g->nodes + id;
    const int64_t offset = b->at[n->inputs[i]].offset;
    int64_t low = NOWHERE, high = 0;
    if (n->op != XDC_IR_ADD || n->block == XDC_IR_NONE || !indexed_uses(b, (xdc_ir_id)id, offset, &low, &high, 0)) return offset;
    return low == NOWHERE ? offset : low;
}
/* The store of an argument register's incoming value where the arguments in
 * memory continue. */
static int home_store(const body *b, size_t id)
{
    const xdc_ir_graph *g = b->g;
    const xdc_ir_node *n = g->nodes + id;
    const int64_t bytes = b->v->width / 8;
    /* An address made since the places were found is one of the area. */
    if (n->op != XDC_IR_STORE || !reached(g, n) || n->inputs[1] >= b->count || b->at[n->inputs[1]].state != AT_KNOWN || g->nodes[n->inputs[2]].type.bits != b->v->width) return -1;
    const int64_t offset = b->at[n->inputs[1]].offset - b->v->home;
    if (offset < 0 || offset % bytes || offset / bytes >= b->v->register_count) return -1;
    const unsigned k = (unsigned)(offset / bytes);
    return xdc_ir_resolve(g, n->inputs[2]) == xdc_ir_resolve(g, g->initial[b->v->registers[k]]) ? (int)k : -1;
}

/* The incoming register a stored value is, whatever type it is seen as. */
static bool incoming(const xdc_ir_graph *g, xdc_ir_id value, unsigned variable)
{
    value = xdc_ir_resolve(g, value);
    while (g->nodes[value].op == XDC_IR_BITCAST) value = xdc_ir_resolve(g, g->nodes[value].inputs[0]);
    xdc_ir_id initial = xdc_ir_resolve(g, g->initial[variable]);
    while (g->nodes[initial].op == XDC_IR_BITCAST) initial = xdc_ir_resolve(g, g->nodes[initial].inputs[0]);
    return value == initial;
}
/* The store of an argument register, and where its place among those of its
 * area is. System V x64 has one area, six general registers and then the
 * vector ones, 16 bytes each. ARM64 has one for each kind. */
static bool saves_register(const body *b, size_t id, int64_t *within)
{
    const xdc_ir_graph *g = b->g;
    const xdc_ir_node *n = g->nodes + id;
    const int64_t vectors = b->v->kind == XDC_VARIADIC_X64 ? 48 : VECTOR_AREA;
    if (n->op != XDC_IR_STORE || !b->live[id] || !reached(g, n) || n->inputs[1] >= b->count || b->at[n->inputs[1]].state != AT_KNOWN || g->nodes[n->inputs[2]].type.bits != 64) return false;
    for (unsigned k = 0; k < b->v->register_count; k++)
        if (incoming(g, n->inputs[2], b->v->registers[k])) return *within = 8 * k, true;
    for (unsigned k = 0; k < 8; k++) {
        if (incoming(g, n->inputs[2], b->v->first_vector + k)) return *within = vectors + 16 * k, true;
        if (incoming(g, n->inputs[2], b->v->vector_high + k)) return *within = vectors + 8 + 16 * k, true;
    }
    return false;
}
/* A variable argument's register the body also uses is that argument, which
 * va_start put into memory: a read at the function's entry stands for it. */
enum { USE_NONE, USE_LATER, USE_AT_ENTRY };
static int other_uses(const body *b, unsigned variable)
{
    const xdc_ir_graph *g = b->g;
    const xdc_ir_id value = xdc_ir_resolve(g, g->initial[variable]);
    int64_t within;
    int out = USE_NONE;
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!b->live[i] || !reached(g, n) || xdc_ir_resolve(g, (xdc_ir_id)i) == value) continue;
        if (b->v->kind == XDC_VARIADIC_ONE_AREA ? home_store(b, i) >= 0 && xdc_ir_resolve(g, n->inputs[2]) == value : b->live[i] == 2 && saves_register(b, i, &within)) continue;
        for (size_t k = 0; k < n->input_count; k++) {
            if (!from_reached(g, n, k) || xdc_ir_resolve(g, n->inputs[k]) != value) continue;
            if (n->block == XDC_IR_NONE || (!n->block && (n->op != XDC_IR_PHI || !k))) return USE_AT_ENTRY;
            out = USE_LATER;
        }
    }
    return out;
}
static bool read_at_entry(body *b, unsigned variable, xdc_ir_id address)
{
    xdc_ir_graph *g = b->g;
    xdc_ir_block *entry = g->blocks;
    const xdc_ir_id value = xdc_ir_resolve(g, g->initial[variable]);
    const xdc_ir_type type = g->nodes[g->initial[variable]].type;
    const xdc_ir_terminator end = entry->terminator;
    if (address == XDC_IR_NONE || type.bits != b->v->width || type.kind == XDC_IR_MEMORY || other_uses(b, variable) == USE_AT_ENTRY) return refuse(b, "an argument register is used before it is stored");
    const xdc_ir_id in[2] = {entry->entry[b->v->memory_variable], address};
    g->current_block = 0;
    entry->terminator = XDC_IR_OPEN;
    const xdc_ir_id load = xdc_ir_make(g, XDC_IR_LOAD, type, in, 2, 0, (xdc_ir_origin){entry->address, 0, 0});
    entry->terminator = end;
    g->current_block = XDC_IR_NONE;
    if (load == XDC_IR_NONE) return refuse(b, "variable argument node limit");
    for (size_t i = 0; i < b->count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_PHI || n->block == XDC_IR_NONE || !n->block || !reached(g, n)) continue;
        for (size_t k = 0; k < n->input_count; k++)
            if (n->inputs[k] < b->count && xdc_ir_resolve(g, n->inputs[k]) == value) n->inputs[k] = load;
    }
    /* Joins are wired from the blocks' ends. */
    for (uint32_t k = 0; k < g->block_count; k++)
        for (size_t v = 0; g->blocks[k].reachable && v < g->variable_count; v++)
            if (g->blocks[k].output[v] < b->count && xdc_ir_resolve(g, g->blocks[k].output[v]) == value) g->blocks[k].output[v] = load;
    return true;
}
/* Registers from this one on are stored next to the arguments in memory: the
 * variable arguments start at or before it. */
static unsigned first_homed(const body *b)
{
    unsigned first = b->v->register_count;
    while (first > 1) {
        bool stored = false;
        for (size_t i = 0; i < b->count && !stored; i++)
            if (b->live[i] && home_store(b, i) == (int)first - 1 && other_uses(b, b->v->registers[first - 1]) != USE_AT_ENTRY) stored = true;
        if (!stored) break;
        first--;
    }
    return first;
}
/* Windows x64: a function with "..." saves every argument register behind the
 * last named one before it takes the address of the first of them, because
 * what the address is given to may read them all. Where one of them is never
 * saved, the address is that of a variable the compiler keeps in the room the
 * caller leaves for them. But a loop that steps its pointer before each read
 * starts one word before that first one: where only a join takes the word
 * before, and all behind it are saved, check_low decides. */
static bool own_variable(const body *b)
{
    const xdc_variadic *const v = b->v;
    const int64_t bytes = v->width / 8;
    int64_t lowest = NOWHERE;
    bool joins = true; /* Only joins take the lowest one. */
    for (size_t i = 0; i < b->count; i++)
        for (size_t k = 0; k < b->g->nodes[i].input_count; k++)
            if (takes(b, i, k) || passes(b, i, k)) {
                const int64_t used = used_at(b, i, k);
                if (used >= 0 && used < lowest) lowest = used, joins = true;
                if (used == lowest && b->g->nodes[i].op != XDC_IR_PHI) joins = false;
            }
    if (lowest < v->home || lowest >= v->first) return false;
    /* A smaller local may start inside a slot. Check the containing
     * register's save too. Only a whole-slot step can skip it at a join. */
    int64_t from = (lowest - v->home) / bytes;
    if (joins && (lowest - v->home) % bytes == 0 && from < v->register_count) from++;
    for (int64_t k = from; k < v->register_count; k++) {
        bool saved = false;
        for (size_t i = 0; i < b->count && !saved; i++) saved = home_store(b, i) == (int)k;
        if (!saved) return true;
    }
    return false;
}
/* On x86 two named parameters can have their addresses selected by a
 * CMOV. Require fixed, aligned alternatives that the body also loads
 * directly and no other incoming address use suggesting a va_list. A
 * writable pointer may also start at an earlier fixed parameter. */
static bool selected_parameters(const body *b)
{
    if (!b->v->named_in_memory || b->v->width != 32 || b->v->first != 4) return false;
    const xdc_ir_graph *g = b->g;
    unsigned read = 0, selected = 0, link = 0;
    bool indirect_store = false;
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!b->live[i] || !reached(g, n)) continue;
        if (n->op == XDC_IR_STORE && access_bytes(g, n) == 4 && b->at[n->inputs[1]].state == AT_OTHER) indirect_store = true;
        if (n->op == XDC_IR_LOAD && n->type.bits == 32 && b->at[n->inputs[1]].state == AT_KNOWN) {
            const int64_t at = b->at[n->inputs[1]].offset;
            if (at >= 4 && at <= 64 && !(at % 4)) read |= 1u << (at / 4);
        }
        for (size_t k = 0; k < n->input_count; k++) {
            if (!(takes(b, i, k) || passes(b, i, k)) || b->at[n->inputs[k]].offset < 0) continue;
            /* An address kept in a pointer variable or carried around a
             * loop can designate a fixed argument before another fixed
             * argument. That is not the start of the variable arguments. */
            if (n->op == XDC_IR_PHI || (n->op == XDC_IR_STORE && k == 2 && b->at[n->inputs[1]].state == AT_KNOWN && b->at[n->inputs[1]].offset < 0)) {
                const int64_t at = b->at[n->inputs[k]].offset;
                if (at < 4 || at > 60 || at % 4) return false;
                link |= 1u << (at / 4);
                continue;
            }
            if (n->op != XDC_IR_SELECT || !k || n->input_count != 3) return false;
            for (size_t j = 1; j <= 2; j++) {
                const int64_t at = b->at[n->inputs[j]].offset;
                if (b->at[n->inputs[j]].state != AT_KNOWN || at < 4 || at > 64 || at % 4) return false;
                selected |= 1u << (at / 4);
            }
        }
    }
    if (link && (!indirect_store || (link & (link - 1)) || !(read & link) || read < 2 * link)) return false;
    return (selected || link) && !(selected & ~read);
}
/* A store is taken out: what came after it now comes after its predecessor. */
static void remove_store(xdc_ir_graph *g, xdc_ir_id id)
{
    xdc_ir_node *n = g->nodes + id;
    const xdc_ir_id before = n->inputs[0];
    for (size_t i = 0; i < g->node_count; i++)
        for (size_t k = 0; k < g->nodes[i].input_count; k++)
            if (g->nodes[i].inputs[k] == id) g->nodes[i].inputs[k] = before;
    for (size_t b = 0; b < g->block_count; b++)
        for (size_t v = 0; v < g->variable_count; v++)
            if (g->blocks[b].output[v] == id) g->blocks[b].output[v] = before;
    n->op = XDC_IR_COPY;
    n->input_count = 1;
    n->effects = 0;
    n->immediate = 0;
}
/* base + offset as a value of the function's entry. */
static xdc_ir_id entry_address(xdc_ir_graph *g, xdc_ir_id base, int64_t offset)
{
    const xdc_ir_type type = g->nodes[base].type;
    if (!offset) return base;
    const xdc_ir_id in[2] = {base, xdc_ir_constant(g, type.bits, (uint64_t)offset & xdc_pc_width_mask(type.bits))};
    return in[1] == XDC_IR_NONE ? XDC_IR_NONE : xdc_ir_make(g, XDC_IR_ADD, type, in, 2, 0, (xdc_ir_origin){0});
}
/* The lowest place, from the area's start, each value may point to, any
 * index left out: an index added to a place inside the area stays inside
 * it, as in C. */
static int64_t low_of(const body *b, const int64_t *low, const xdc_ir_node *n)
{
    const xdc_ir_graph *g = b->g;
    int64_t out = NOWHERE, c;
    switch (n->op) {
        case XDC_IR_PHI:
            for (size_t i = 0; i < n->input_count; i++)
                if (from_reached(g, n, i) && low[n->inputs[i]] < out) out = low[n->inputs[i]];
            return out;
        case XDC_IR_SELECT: return low[n->inputs[1]] < low[n->inputs[2]] ? low[n->inputs[1]] : low[n->inputs[2]];
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT: return low[n->inputs[0]];
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_AND: {
            size_t from = low[n->inputs[0]] == NOWHERE ? 1 : 0;
            const int64_t base = low[n->inputs[from]];
            if (base == NOWHERE) return NOWHERE;
            if (n->op == XDC_IR_SUB && (from || low[n->inputs[1]] != NOWHERE)) return from ? LOWEST : NOWHERE; /* A distance. */
            if (n->op == XDC_IR_AND && !constant(g, n->inputs[1 - from], &c)) return LOWEST;
            if (n->op == XDC_IR_AND && c >= 0) return NOWHERE; /* Low bits. */
            if (n->op == XDC_IR_AND) c = c + 1; /* Rounding down. */
            else if (!constant(g, n->inputs[1 - from], &c)) return base;
            else if (n->op == XDC_IR_SUB) c = c == INT64_MIN ? c : -c;
            if (base == LOWEST || c < -0x100000 || base < -0x100000) return LOWEST;
            return c > 0x100000 ? base : base + c > 0x100000 ? 0x100000 : base + c;
        }
        default: return NOWHERE;
    }
}
static bool check_low(body *b, xdc_ir_id area, const saved_area *areas)
{
    const xdc_ir_graph *g = b->g;
    const size_t count = g->node_count;
    int64_t *low = malloc(count * sizeof(*low));
    bool ok = low != NULL;
    if (!ok) return refuse(b, "variable argument list allocation");
    for (size_t i = 0; i < count; i++) low[i] = NOWHERE;
    low[area] = 0;
    for (unsigned k = 0; k < 2; k++)
        if (areas[k].id != XDC_IR_NONE) low[areas[k].id] = areas[k].reach;
    for (unsigned round = 0; ok; round++) {
        bool changed = false;
        for (size_t i = 0; i < count; i++) {
            if (i == area || i == areas[0].id || i == areas[1].id || !reached(g, g->nodes + i) || !g->nodes[i].input_count || (i < b->count && !b->live[i])) continue;
            const int64_t now = low_of(b, low, g->nodes + i);
            if (now >= low[i]) continue;
            low[i] = round < 32 ? now : LOWEST;
            changed = true;
        }
        if (!changed) break;
    }
    for (size_t i = 0; ok && i < count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !reached(g, n) || (i < b->count && !b->live[i])) continue;
        if (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE && n->op != XDC_IR_CALL) continue;
        for (size_t k = 0; ok && k < n->input_count; k++)
            if (low[n->inputs[k]] != NOWHERE && low[n->inputs[k]] < 0) ok = refuse(b, "an address before the variable arguments is used as one of them");
    }
    for (size_t k = 0; ok && b->v->result_count && k < g->block_count; k++) {
        if (!g->blocks[k].reachable || g->blocks[k].terminator != XDC_IR_RETURN) continue;
        xdc_ir_id out = g->blocks[k].output[b->v->result_variables[0]];
        if (low[out] != NOWHERE) b->v->result_is_area = true;
    }
    free(low);
    return ok;
}
/* Finds one save area in the frame and marks its stores with 2: the places of
 * saves_register from `low` to `high`. */
static bool find_area(body *b, saved_area *a, int64_t low, int64_t high)
{
    size_t most = 0;
    int64_t within;
    for (size_t i = 0; i < b->count; i++) {
        if (!saves_register(b, i, &within) || within < low || within >= high) continue;
        const int64_t at = b->at[b->g->nodes[i].inputs[1]].offset - (within - low);
        size_t same = 0;
        for (size_t k = 0; k < b->count; k++) same += saves_register(b, k, &within) && within >= low && within < high && b->at[b->g->nodes[k].inputs[1]].offset - (within - low) == at;
        if (same > most) most = same, a->start = at;
    }
    if (!most) return false;
    a->used = a->start + high - low;
    a->end = a->used;
    for (size_t i = 0; i < b->count; i++) {
        if (!saves_register(b, i, &within) || within < low || within >= high || b->at[b->g->nodes[i].inputs[1]].offset - (within - low) != a->start) continue;
        if (a->start + within - low < a->used) a->used = a->start + within - low;
        b->live[i] = 2;
    }
    return true;
}
/* Nothing else may be where registers are saved: a store there, or a use of
 * what no store fills, would be of another object. */
static bool only_area(body *b, const saved_area *a)
{
    const xdc_ir_graph *g = b->g;
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!b->live[i] || b->live[i] >= 2 || !reached(g, n)) continue;
        for (size_t k = 0; k < n->input_count; k++) {
            const place p = b->at[n->inputs[k]];
            if (p.state != AT_KNOWN) continue;
            const int64_t from = a->base == a->start ? a->start : a->used; /* ARM64 has nothing before the first one saved. */
            if (is_address(n, k)) {
                if (p.offset >= a->end || p.offset + (int64_t)access_bytes(g, n) <= from) continue;
                if (n->op == XDC_IR_STORE || p.offset < a->used) return refuse(b, "the register save area has another use");
            } else if (p.offset > from && p.offset < a->used && takes(b, i, k)) return refuse(b, "the register save area has another use");
            else if (p.offset >= from && p.offset < a->end && passes(b, i, k)) return refuse(b, "the register save area is passed on");
        }
    }
    return true;
}
static bool find_saved_x64(body *b, saved_area *a)
{
    int64_t within;
    bool vectors = false;
    if (!find_area(b, a, 0, 176)) return refuse(b, "no register save area");
    b->v->general = 6, b->v->vectors = 8;
    for (size_t i = 0; i < b->count; i++) {
        if (b->live[i] != 2 || !saves_register(b, i, &within)) continue;
        if (within < 48 && (unsigned)(within / 8) < b->v->general) b->v->general = (unsigned)(within / 8);
        if (within >= 48) vectors = true;
        if (within >= 48 && (unsigned)((within - 48) / 16) < b->v->vectors) b->v->vectors = (unsigned)((within - 48) / 16);
    }
    if (!vectors) a->end = a->start + 48;
    a->base = a->start;
    a->reach = 0;
    return only_area(b, a);
}
/* Where the straight run of code a block belongs to begins. */
static uint32_t run_of(const xdc_ir_graph *g, uint32_t block)
{
    for (size_t step = 0; step < g->block_count && block && g->blocks[block].predecessor_count == 1; step++) {
        const uint32_t before = g->blocks[block].predecessors[0];
        if (g->blocks[before].successor_count != 1) break;
        block = before;
    }
    return block;
}
/* What the run of code at this block stores at a known place, or NONE. */
static xdc_ir_id stored_at(const body *b, uint32_t block, int64_t offset, unsigned bytes)
{
    const xdc_ir_graph *g = b->g;
    const uint32_t run = run_of(g, block);
    xdc_ir_id found = XDC_IR_NONE;
    for (size_t i = 0; i < b->count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || !reached(g, n) || b->at[n->inputs[1]].state != AT_KNOWN || b->at[n->inputs[1]].offset != offset || access_bytes(g, n) < bytes || run_of(g, n->block) != run) continue;
        if (found != XDC_IR_NONE && xdc_ir_resolve(g, found) != xdc_ir_resolve(g, n->inputs[2])) return XDC_IR_NONE;
        found = n->inputs[2];
    }
    return found;
}
/* ARM64 (AAPCS64): va_list points behind each area, where another object may
 * start: with GCC the caller's stack does. What an address is shows where
 * va_start writes it: a va_list has the stack's address first, then the two
 * ends, then minus what is left. 1 and 2 are the ends, 3 the stack. */
static unsigned list_member(const body *b, size_t id, const saved_area *areas)
{
    const xdc_ir_graph *g = b->g;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op != XDC_IR_STORE || b->at[n->inputs[1]].state != AT_KNOWN || b->at[n->inputs[2]].state != AT_KNOWN) return 0;
    for (unsigned member = 0; member < 3; member++) {
        const int64_t list = b->at[n->inputs[1]].offset - 8 * member;
        const xdc_ir_id stack = stored_at(b, n->block, list, 8);
        if (member ? b->at[n->inputs[2]].offset != areas[member - 1].end : b->at[n->inputs[2]].offset < 0) continue;
        if (stack == XDC_IR_NONE || b->at[stack].state != AT_KNOWN || b->at[stack].offset < 0) continue;
        for (unsigned k = 0; k < 2; k++) {
            if (areas[k].end == NOWHERE || (member && k != member - 1)) continue;
            const xdc_ir_id top = stored_at(b, n->block, list + 8 + 8 * k, 8), left = stored_at(b, n->block, list + 24 + 4 * k, 4), both = stored_at(b, n->block, list + 24, 8);
            int64_t value;
            if (top == XDC_IR_NONE || b->at[top].state != AT_KNOWN || b->at[top].offset != areas[k].end) continue;
            if (both != XDC_IR_NONE && constant(g, both, &value)) value = signed_value((uint64_t)value >> (32 * k), 32);
            else if (left == XDC_IR_NONE || !constant(g, left, &value)) continue;
            else value = signed_value((uint64_t)value, 32);
            if (value == areas[k].used - areas[k].end) return member ? member : 3;
        }
    }
    return 0;
}
/* The saved registers end where the caller's stack begins: at offset 0. */
static const saved_area *joined(const saved_area *areas)
{
    return areas[0].end == 0 ? areas : areas[1].end == 0 ? areas + 1 : NULL;
}
/* An index from there is one of the registers if negative, else the stack. */
static bool index_joined(body *b, xdc_ir_id id, size_t k, xdc_ir_id area, const saved_area *in)
{
    xdc_ir_graph *g = b->g;
    xdc_ir_block *block = g->blocks + g->nodes[id].block;
    const xdc_ir_type type = g->nodes[id].type, truth = {1, XDC_IR_INTEGER, false, 0, false};
    const xdc_ir_terminator end = block->terminator;
    const uint32_t before = g->current_block;
    const xdc_ir_origin origin = g->nodes[id].origin;
    xdc_ir_id in3[3], total[2] = {g->nodes[id].inputs[1 - k], xdc_ir_constant(g, type.bits, (uint64_t)b->at[g->nodes[id].inputs[k]].offset)};
    const xdc_ir_id zero = xdc_ir_constant(g, type.bits, 0);
    if (!b->first_new) {
        b->first_new = malloc(b->count * sizeof(*b->first_new));
        if (!b->first_new) return refuse(b, "variable argument list allocation");
        for (size_t i = 0; i < b->count; i++) b->first_new[i] = XDC_IR_NONE;
    }
    b->first_new[id] = (xdc_ir_id)g->node_count;
    g->current_block = g->nodes[id].block;
    block->terminator = XDC_IR_OPEN;
    if (b->at[g->nodes[id].inputs[k]].offset) total[0] = xdc_ir_make(g, XDC_IR_ADD, type, total, 2, 0, origin);
    in3[0] = total[0], in3[1] = zero;
    in3[0] = xdc_ir_make(g, XDC_IR_SLT, truth, in3, 2, 0, origin);
    in3[1] = in->id, in3[2] = area;
    const xdc_ir_id base = xdc_ir_make(g, XDC_IR_SELECT, type, in3, 3, 0, origin);
    block->terminator = end;
    g->current_block = before;
    if (base == XDC_IR_NONE) return refuse(b, "variable argument node limit");
    g->nodes[id].inputs[k] = base;
    g->nodes[id].inputs[1 - k] = total[0];
    return true;
}
/* A block's nodes are in order: moves the new ones to where they are used. */
static bool order_new(body *b, xdc_ir_id *area, saved_area *areas)
{
    xdc_ir_graph *g = b->g;
    const size_t count = g->node_count;
    xdc_ir_node *nodes = calloc(g->node_capacity, sizeof(*nodes));
    xdc_ir_id *to = malloc(count * sizeof(*to));
    unsigned char *live = malloc(count);
    size_t next = 0;
    if (!nodes || !to || !live) {
        free(nodes);
        free(to);
        free(live);
        return refuse(b, "variable argument list allocation");
    }
    for (size_t i = 0; i < count; i++) to[i] = XDC_IR_NONE;
    for (size_t i = 0; i < count; i++) {
        if (i < b->count && b->first_new[i] != XDC_IR_NONE)
            /* index_joined ends with its choice. */
            for (size_t k = b->first_new[i];; k++) {
                live[next] = NEW_NODE;
                to[k] = (xdc_ir_id)next++;
                if (g->nodes[k].op == XDC_IR_SELECT) break;
            }
        if (to[i] != XDC_IR_NONE) continue;
        live[next] = i < b->count ? b->live[i] : 1;
        to[i] = (xdc_ir_id)next++;
    }
    for (size_t i = 0; i < count; i++) {
        xdc_ir_node *n = nodes + to[i];
        *n = g->nodes[i];
        for (size_t k = 0; k < n->input_count; k++) n->inputs[k] = to[n->inputs[k]];
        if (n->replacement != XDC_IR_NONE) n->replacement = to[n->replacement];
    }
    free(g->nodes);
    g->nodes = nodes;
    for (size_t k = 0; k < g->block_count; k++) {
        xdc_ir_block *block = g->blocks + k;
        for (size_t v = 0; v < g->variable_count; v++) {
            if (block->entry[v] != XDC_IR_NONE) block->entry[v] = to[block->entry[v]];
            if (block->output[v] != XDC_IR_NONE) block->output[v] = to[block->output[v]];
        }
        if (block->condition != XDC_IR_NONE) block->condition = to[block->condition];
        if (block->result != XDC_IR_NONE) block->result = to[block->result];
    }
    for (size_t v = 0; v < g->variable_count; v++) g->initial[v] = to[g->initial[v]];
    for (size_t k = 0; k < g->call_summary_count; k++) {
        xdc_ir_call_summary *s = g->call_summaries + k;
        s->call = to[s->call];
        for (size_t w = 0; w < s->write_count; w++) s->writes[w].address = to[s->writes[w].address], s->writes[w].value = to[s->writes[w].value];
    }
    *area = to[*area];
    for (unsigned k = 0; k < 2; k++)
        if (areas[k].id != XDC_IR_NONE) areas[k].id = to[areas[k].id];
    free(b->live);
    b->live = live;
    b->count = count;
    free(to);
    return true;
}
/* Any other index, from a pointer that may be either, says nothing. */
static bool check_joined(body *b, xdc_ir_id area)
{
    const xdc_ir_graph *g = b->g;
    unsigned char *from = calloc(g->node_count, 1);
    int64_t c;
    bool ok = from != NULL;
    if (!ok) return refuse(b, "variable argument list allocation");
    from[area] = 1;
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (from[i] || !reached(g, n) || (n->op != XDC_IR_PHI && n->op != XDC_IR_SELECT && n->op != XDC_IR_COPY && n->op != XDC_IR_ADD && n->op != XDC_IR_SUB)) continue;
            /* index_joined's own choice. */
            if (n->op == XDC_IR_SELECT && i < b->count && b->live[i] == NEW_NODE) continue;
            for (size_t k = n->op == XDC_IR_SELECT; k < n->input_count; k++)
                if (from_reached(g, n, k) && from[n->inputs[k]]) from[i] = 1, changed = true;
        }
    }
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || !reached(g, n) || (i < b->count && !b->live[i])) continue;
        if ((from[n->inputs[0]] && !constant(g, n->inputs[1], &c)) || (from[n->inputs[1]] && !constant(g, n->inputs[0], &c))) ok = refuse(b, "an index from where the saved registers end and the caller's stack begins");
    }
    free(from);
    return ok;
}
static bool find_saved_arm64(body *b, saved_area *areas)
{
    for (unsigned k = 0; k < 2; k++) {
        const int64_t low = k ? VECTOR_AREA : 0, high = k ? VECTOR_AREA + 128 : 64;
        unsigned *first = k ? &b->v->vectors : &b->v->general;
        *first = 8;
        if (!find_area(b, areas + k, low, high)) {
            areas[k].start = areas[k].used = areas[k].end = NOWHERE;
            continue;
        }
        *first = (unsigned)((areas[k].used - areas[k].start) / (k ? 16 : 8));
        areas[k].base = areas[k].end;
        areas[k].reach = areas[k].end - areas[k].used;
    }
    if (areas[0].end == NOWHERE && areas[1].end == NOWHERE) return refuse(b, "no register save area");
    return (areas[0].end == NOWHERE || only_area(b, areas)) && (areas[1].end == NOWHERE || only_area(b, areas + 1));
}
static bool depends(const xdc_ir_graph *g, xdc_ir_id id, xdc_ir_id on, unsigned depth)
{
    id = xdc_ir_resolve(g, id);
    if (id == on) return true;
    const xdc_ir_node *n = g->nodes + id;
    if (depth > 16 || n->op == XDC_IR_PHI || n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL) return false;
    for (size_t i = 0; i < n->input_count; i++)
        if (depends(g, n->inputs[i], on, depth + 1)) return true;
    return false;
}
/* Whether what starts at `at` does nothing but save registers until `join`. */
static bool only_saves(const body *b, uint32_t at, uint32_t join)
{
    const xdc_ir_graph *g = b->g;
    for (size_t step = 0; step < g->block_count && at != join; step++) {
        const xdc_ir_block *k = g->blocks + at;
        if (k->predecessor_count != 1 || k->successor_count != 1 || k->terminator != XDC_IR_JUMP) return false;
        for (size_t i = 0; i < b->count; i++)
            if (g->nodes[i].block == at && b->live[i] == 1 && g->nodes[i].effects) return false;
        for (size_t v = 0; v < g->variable_count; v++)
            if (v != b->v->memory_variable && xdc_ir_resolve(g, k->output[v]) != xdc_ir_resolve(g, k->entry[v])) return false;
        at = k->successors[0];
    }
    return at == join;
}
/* AL says whether the caller used vector registers: the test only guards
 * their saves, which va_start does itself. */
static bool drop_vector_test(body *b)
{
    xdc_ir_graph *g = b->g;
    const xdc_ir_id count = xdc_ir_resolve(g, g->initial[b->v->count_variable]);
    for (size_t k = 0; k < g->block_count; k++) {
        xdc_ir_block *block = g->blocks + k;
        if (!block->reachable || block->terminator != XDC_IR_BRANCH || !depends(g, block->condition, count, 0)) continue;
        const bool yes = only_saves(b, block->successors[0], block->successors[1]), no = only_saves(b, block->successors[1], block->successors[0]);
        if (!yes && !no) return refuse(b, "RAX decides more than which registers are saved");
        const xdc_ir_id skip = xdc_ir_constant(g, 1, yes ? 0 : 1);
        if (skip == XDC_IR_NONE) return refuse(b, "variable argument node limit");
        block->condition = skip;
    }
    return true;
}
static const saved_area *area_of(const saved_area *areas, int64_t offset)
{
    for (unsigned k = 0; k < 2; k++)
        if (areas[k].end != NOWHERE && offset >= (areas[k].base == areas[k].start ? areas[k].start : areas[k].used) && offset < areas[k].end) return areas + k;
    return NULL;
}
bool xdc_variadic_apply(xdc_ir_graph *g, xdc_variadic *v, const char **problem)
{
    body b = {.g = g, .v = v, .count = g->node_count};
    const int64_t bytes = v->width / 8;
    const bool split = v->kind != XDC_VARIADIC_ONE_AREA;
    int64_t lowest_named = 0;
    saved_area areas[2] = {{NOWHERE, NOWHERE, NOWHERE, 0, 0, XDC_IR_NONE}, {NOWHERE, NOWHERE, NOWHERE, 0, 0, XDC_IR_NONE}};
    bool ok = true, any = false;
    b.at = calloc(b.count, sizeof(*b.at));
    b.live = malloc(b.count);
    b.stack = malloc(b.count * sizeof(*b.stack));
    if (!b.at || !b.live || !b.stack) ok = refuse(&b, "variable argument list allocation");
    if (ok) {
        find_places(&b);
        find_live(&b);
        v->result_used = v->result_count != 0;
        for (size_t k = 0; v->result_used && k < g->block_count; k++)
            if (g->blocks[k].reachable && g->blocks[k].terminator == XDC_IR_RETURN && !used_elsewhere(&b, g->blocks[k].output[v->result_variables[0]])) v->result_used = false;
        if (selected_parameters(&b)) {
            v->none = true;
            free(b.at), free(b.live), free(b.stack);
            return true;
        }
        v->area = v->first;
        if (split) ok = v->kind == XDC_VARIADIC_X64 ? find_saved_x64(&b, areas) : find_saved_arm64(&b, areas);
        else if (v->register_count) {
            const unsigned homed = first_homed(&b);
            if (v->shared_home && own_variable(&b)) {
                v->none = true;
                free(b.at), free(b.live), free(b.stack);
                return true;
            }
            if (homed < v->register_count) v->area = v->home + bytes * homed;
            /* What lies before the lowest address the body takes is a named
             * argument, stored there like the others in unoptimized code. */
            int64_t lowest = NOWHERE;
            for (size_t i = 0; i < b.count; i++)
                for (size_t k = 0; k < g->nodes[i].input_count; k++)
                    if (takes(&b, i, k) || passes(&b, i, k)) {
                        const int64_t used = used_at(&b, i, k);
                        if (used >= v->area && used < lowest) lowest = used;
                    }
            if (lowest != NOWHERE && lowest < v->first && lowest % bytes == 0) v->area = lowest;
        }
        /* x86-32: nothing in C is where the return address lies, so that an
         * address there is one an increment has yet to move. */
        lowest_named = v->register_count && !split ? v->home : v->named_in_memory ? 0 : v->first;
        if (v->named_in_memory) {
            /* The lowest place that is not just read, but not the first
             * argument: "..." follows a named one. A named argument read
             * through the area is the same memory. */
            int64_t lowest = NOWHERE;
            for (size_t i = 0; i < b.count; i++)
                for (size_t k = 0; k < g->nodes[i].input_count; k++)
                    if (takes(&b, i, k) || passes(&b, i, k)) {
                        const int64_t used = used_at(&b, i, k);
                        if (used >= lowest_named && used < lowest) lowest = used;
                    }
            /* A direct load of an unnamed stack argument needs no
             * address arithmetic once va_start has been optimized out. */
            if (lowest == NOWHERE && v->stated_area > v->first && !(v->stated_area % bytes))
                v->area = v->stated_area;
            else if (lowest == NOWHERE) ok = refuse(&b, "no address of an argument is used");
            else if (lowest % bytes) ok = refuse(&b, "an address inside an argument is used");
            else v->area = lowest > v->first ? lowest : v->first + bytes;
        }
    }
    /* Every place at or past the area's start, and every address that is used
     * as a value, becomes one of the area. */
    xdc_ir_id area = XDC_IR_NONE;
    if (ok) {
        g->finalized = false;
        g->current_block = XDC_IR_NONE;
        area = xdc_ir_make(g, XDC_IR_SEGMENT_BASE, (xdc_ir_type){v->width, XDC_IR_INTEGER, false, 0, false}, NULL, 0, XDC_VARIADIC_AREA, (xdc_ir_origin){0});
        for (unsigned k = 0; k < 2; k++)
            if (areas[k].end != NOWHERE) {
                areas[k].id = xdc_ir_make(g, XDC_IR_SEGMENT_BASE, (xdc_ir_type){v->width, XDC_IR_INTEGER, false, 0, false}, NULL, 0, XDC_VARIADIC_GENERAL + k, (xdc_ir_origin){0});
                if (areas[k].id == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
            }
        if (area == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
        any = split;
    }
    for (size_t i = 0; ok && !split && i < b.count; i++) {
        const int k = home_store(&b, i);
        if (k >= 0 && v->home + bytes * k >= v->area) b.live[i] = 2; /* What va_start does. */
    }
    unsigned char *tops = ok ? calloc(b.count, 1) : NULL;
    if (ok && !tops) ok = refuse(&b, "variable argument list allocation");
    for (size_t i = 0; ok && v->kind == XDC_VARIADIC_ARM64 && i < b.count; i++)
        if (b.live[i] == 1 && reached(g, g->nodes + i)) tops[i] = (unsigned char)list_member(&b, i, areas);
    for (size_t i = 0; ok && i < b.count; i++) {
        if (!b.live[i] || b.live[i] >= 2 || !reached(g, g->nodes + i)) continue;
        for (size_t k = 0; ok && k < g->nodes[i].input_count; k++) {
            const xdc_ir_node *n = g->nodes + i;
            const place p = b.at[n->inputs[k]];
            if (p.state != AT_KNOWN) continue;
            /* Clang tests the local va_list cursor against the variable
             * argument range before vectorizing. On i386, Win64 and AAPCS32
             * va_start supplies a single contiguous area at a known
             * displacement from the incoming SP. Express the frame side
             * of the unsigned comparison in that coordinate system. Keep
             * the actual comparison, including wrap of the computed end.
             * This is integer arithmetic only, never a memory access. */
            if (!split && (v->width == 32 || v->shared_home) && p.offset >= -0x100000 && p.offset < 0 && p.offset < v->area && v->area < 0x100000 &&
                (n->op == XDC_IR_SUB_BORROW || n->op == XDC_IR_ULT || n->op == XDC_IR_ULE) &&
                n->input_count == 2 && g->nodes[n->inputs[k]].type.bits == v->width) {
                const xdc_ir_id now = entry_address(g, area, p.offset - v->area);
                if (now == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
                else g->nodes[i].inputs[k] = now;
                continue;
            }
            const saved_area *in = split ? area_of(areas, p.offset) : NULL;
            /* Decided before the operands change: list_member reads the originals. */
            if (split && !in && k == 2 && (tops[i] == 1 || tops[i] == 2)) in = areas + tops[i] - 1;
            const saved_area *const next = split && !is_address(n, k) && (in == NULL ? p.offset >= 0 : in->end == 0) ? joined(areas) : NULL;
            if (next && takes(&b, i, k) && n->op == XDC_IR_ADD && b.at[n->inputs[1 - k]].state != AT_KNOWN) {
                ok = index_joined(&b, (xdc_ir_id)i, k, area, next);
                break;
            }
            if (next && !p.offset && (takes(&b, i, k) || passes(&b, i, k)) && n->op != XDC_IR_PHI && !tops[i]) {
                ok = refuse(&b, "an address where the saved registers end and the caller's stack begins");
                break;
            }
            if (v->kind == XDC_VARIADIC_ARM64 && !in && p.offset < 0 && (p.offset == areas[0].end || p.offset == areas[1].end) && (takes(&b, i, k) || passes(&b, i, k))) {
                ok = refuse(&b, "an address where the saved registers end");
                break;
            }
            if (in) {
                if (!is_address(n, k) && !takes(&b, i, k)) continue;
                const xdc_ir_id now = entry_address(g, in->id, p.offset - in->base);
                if (now == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
                else g->nodes[i].inputs[k] = now;
                continue;
            }
            if (is_address(n, k)) {
                if (p.offset < v->area && p.offset + (int64_t)access_bytes(g, n) > v->area) ok = refuse(&b, "an access across the start of the variable arguments");
                if (p.offset < v->area) continue;
                if (v->stated_area && n->op == XDC_IR_LOAD) any = true;
            } else {
                if (!takes(&b, i, k) && !passes(&b, i, k)) continue;
                if (p.offset < lowest_named && used_at(&b, i, k) < lowest_named) continue;
                any = true;
            }
            const xdc_ir_id now = ok ? entry_address(g, area, p.offset - v->area) : XDC_IR_NONE;
            if (ok && now == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
            if (ok) g->nodes[i].inputs[k] = now;
        }
    }
    /* A register at a block's end feeds the joins after it. */
    for (size_t k = 0; ok && k < g->block_count; k++)
        for (size_t r = 0; ok && r < g->variable_count; r++) {
            const xdc_ir_id out = g->blocks[k].output[r];
            /* A join of one and the same place that something uses stays what
             * it was: those uses have their own addresses by now. */
            bool needed = g->blocks[k].terminator == XDC_IR_RETURN;
            for (size_t q = 0; q < g->blocks[k].successor_count; q++) {
                const xdc_ir_id join = g->blocks[g->blocks[k].successors[q]].entry[r];
                needed = needed || !b.live[join] || b.at[join].state != AT_KNOWN;
            }
            if (!needed) continue;
            const saved_area *in = split && r != v->sp_variable && out < b.count && b.at[out].state == AT_KNOWN ? area_of(areas, b.at[out].offset) : NULL;
            if (in) {
                const xdc_ir_id now = entry_address(g, in->id, b.at[out].offset - in->base);
                if (now == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
                else g->blocks[k].output[r] = now;
                continue;
            }
            if (r == v->sp_variable || out >= b.count || b.at[out].state != AT_KNOWN || b.at[out].offset < lowest_named || b.at[out].offset >= 0x100000) continue;
            const xdc_ir_id now = entry_address(g, area, b.at[out].offset - v->area);
            if (now == XDC_IR_NONE) ok = refuse(&b, "variable argument node limit");
            else g->blocks[k].output[r] = now;
        }
    if (v->register_count && !split && v->area < v->first) any = true; /* Only a function with "..." stores them all. */
    if (!v->register_count && !v->named_in_memory) any = true; /* Whatever is there came from the caller's stack. */
    if (ok && !any) ok = refuse(&b, "no address of an argument is used");
    if (ok && v->kind == XDC_VARIADIC_X64) ok = drop_vector_test(&b);
    /* The variable arguments the body also uses straight from their registers. */
    for (unsigned k = 0; ok && k < v->register_count; k++)
        if (split ? k >= v->general : v->home + bytes * k >= v->area && v->area < v->first)
            if (other_uses(&b, v->registers[k]) != USE_NONE)
                ok = read_at_entry(&b, v->registers[k], split ? entry_address(g, areas[0].id, areas[0].start + 8 * k - areas[0].base) : entry_address(g, area, v->home + bytes * k - v->area));
    for (unsigned k = v->vectors; ok && split && k < 8; k++)
        if (other_uses(&b, v->first_vector + k) != USE_NONE) {
            const saved_area *in = v->kind == XDC_VARIADIC_X64 ? areas : areas + 1;
            ok = read_at_entry(&b, v->first_vector + k, entry_address(g, in->id, in->start + (v->kind == XDC_VARIADIC_X64 ? 48 : 0) + 16 * k - in->base));
        }
    g->finalized = true;
    for (size_t i = 0; ok && i < b.count; i++)
        if (b.live[i] == 2) remove_store(g, (xdc_ir_id)i);
    free(tops);
    if (ok && b.first_new) ok = order_new(&b, &area, areas); /* The places are the old nodes': no more of them. */
    if (ok && !xdc_ir_refresh(g)) ok = refuse(&b, g->error ? g->error : "variable argument graph");
    if (ok) ok = check_low(&b, area, areas); /* With the joins as they are now. */
    if (ok && split && joined(areas)) ok = check_joined(&b, area);
    free(b.at);
    free(b.live);
    free(b.stack);
    free(b.first_new);
    if (!ok) *problem = b.problem;
    return ok;
}
