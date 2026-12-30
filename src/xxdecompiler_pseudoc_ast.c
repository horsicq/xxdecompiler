/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_ast.h"
#include <stdlib.h>
#include <string.h>

static xdc_ast_id ast_error(xdc_ast *a, const char *message)
{
    if (!a->error) a->error = message;
    return XDC_IR_NONE;
}
static xdc_ir_type boolean_type(void)
{
    return (xdc_ir_type){1, XDC_IR_INTEGER, false, 0, false};
}
bool xdc_ast_init(xdc_ast *a, const xdc_ir_graph *g, size_t limit)
{
    if (!a) return false;
    memset(a, 0, sizeof(*a));
    a->graph = g;
    a->limit = limit ? limit : 100000;
    a->identity_work = 1000000;
    a->projection_work = 1000000;
    if (!g || !g->finalized || g->error || a->limit > UINT32_MAX) {
        a->error = "invalid analyzed graph";
        return false;
    }
    a->values = malloc(g->node_count * sizeof(*a->values));
    if (!a->values) {
        a->error = "cannot allocate AST value map";
        return false;
    }
    for (size_t i = 0; i < g->node_count; i++) a->values[i] = XDC_IR_NONE;
    return true;
}
void xdc_ast_free(xdc_ast *a)
{
    if (a) {
        free(a->expressions);
        free(a->values);
        free(a->select_values);
        free(a->materialized_dependencies);
        for (size_t i = 0; i < a->map_free; i++) free(a->maps[i]);
        free(a->maps);
        free(a->mapped);
        memset(a, 0, sizeof(*a));
    }
}
static bool same_type(xdc_ir_type x, xdc_ir_type y)
{
    return x.bits == y.bits && x.kind == y.kind && x.is_signed == y.is_signed && x.pointee_bits == y.pointee_bits && x.pointee_signed == y.pointee_signed;
}
static xdc_ast_id ast_raw(xdc_ast *a, unsigned op, xdc_ir_type type, const xdc_ast_id *inputs, unsigned count, uint64_t imm, xdc_ir_id source)
{
    if (a->error) return XDC_IR_NONE;
    if (count > XDC_AST_MAX_INPUTS || a->count >= a->limit) return ast_error(a, "AST expression limit exceeded");
    for (unsigned i = 0; i < count; i++)
        if (inputs[i] >= a->count) return ast_error(a, "invalid AST input");
    for (size_t i = 0; i < a->count; i++) {
        const xdc_ast_expression *e = a->expressions + i;
        if (e->op != op || !same_type(e->type, type) || e->immediate != imm || e->input_count != count ||
            ((op == XDC_AST_LEAF || op == XDC_IR_LOAD) && e->source != source))
            continue;
        bool same = true;
        for (unsigned j = 0; j < count; j++)
            if (e->inputs[j] != inputs[j]) same = false;
        if (same) return (xdc_ast_id)i;
    }
    if (a->count == a->capacity) {
        size_t cap = a->capacity ? a->capacity * 2 : 64;
        if (cap > a->limit) cap = a->limit;
        if (cap > SIZE_MAX / sizeof(*a->expressions)) return ast_error(a, "AST allocation limit");
        void *p = realloc(a->expressions, cap * sizeof(*a->expressions));
        if (!p) return ast_error(a, "cannot allocate AST expressions");
        a->expressions = p;
        a->capacity = cap;
    }
    xdc_ast_id id = (xdc_ast_id)a->count++;
    xdc_ast_expression *e = a->expressions + id;
    memset(e, 0, sizeof(*e));
    e->op = op;
    e->type = type;
    e->input_count = count;
    e->immediate = imm;
    e->source = source;
    for (unsigned i = 0; i < count; i++) e->inputs[i] = inputs[i];
    return id;
}
static xdc_ast_id literal(xdc_ast *a, xdc_ir_type type, uint64_t value)
{
    return ast_raw(a, XDC_IR_CONSTANT, type, NULL, 0, value & xdc_pc_width_mask(type.bits), XDC_IR_NONE);
}
static bool constant(const xdc_ast *a, xdc_ast_id id, uint64_t value)
{
    return id < a->count && a->expressions[id].op == XDC_IR_CONSTANT && a->expressions[id].immediate == value;
}
static xdc_ast_id make(xdc_ast *, unsigned, xdc_ir_type, const xdc_ast_id *, unsigned, uint64_t, xdc_ir_id, unsigned);
static xdc_ast_id binary(xdc_ast *a, unsigned op, xdc_ir_type t, xdc_ast_id x, xdc_ast_id y, unsigned depth)
{
    xdc_ast_id args[] = {x, y};
    return make(a, op, t, args, 2, 0, XDC_IR_NONE, depth + 1);
}
/* The value a comparison observes, and the constant it is displaced by. The
 * low bits are what the comparison reads, so an exact low slice or an
 * unsigned widening may be peeled, in the AST and through a leaf's own
 * definition; (x - c) is x displaced by c. Modular arithmetic makes the peel
 * exact, so `compared == k` is `observed == k + displacement`. */
/* A place of this frame, in a graph whose 16-bit numbers name such places: the object there is what is truncated, as a whole. */
static bool window_frame_address(const xdc_ast *a, xdc_ast_id id)
{
    for (unsigned depth = 0; a->graph->window16 && id < a->count && depth < 64; depth++) {
        const xdc_ast_expression *e = a->expressions + id;
        if (e->op == XDC_AST_LEAF) return e->source < a->graph->node_count && a->graph->nodes[e->source].op == XDC_IR_STACK_ADDRESS;
        if ((e->op != XDC_IR_ADD && e->op != XDC_IR_SUB) || e->input_count != 2 || a->expressions[e->inputs[1]].op != XDC_IR_CONSTANT) return false;
        id = e->inputs[0];
    }
    return false;
}
static xdc_ir_id compare_root_value(const xdc_ir_graph *g, xdc_ir_id id, unsigned depth)
{
    if (!g || depth > 8 || id == XDC_IR_NONE) return XDC_IR_NONE;
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count) return XDC_IR_NONE;
    const xdc_ir_node *n = g->nodes + id;
    if ((n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_COPY) && n->input_count == 1) return compare_root_value(g, n->inputs[0], depth + 1);
    if (n->op == XDC_IR_EXTRACT && n->input_count == 1 && !n->immediate) return compare_root_value(g, n->inputs[0], depth + 1);
    return id;
}
static xdc_ir_id compare_root(const xdc_ast *a, xdc_ast_id id, uint64_t *displacement, unsigned depth)
{
    if (id >= a->count || depth > 8) return XDC_IR_NONE;
    const xdc_ast_expression e = a->expressions[id];
    if ((e.op == XDC_IR_TRUNC || e.op == XDC_IR_ZEXT) && e.input_count == 1) return compare_root(a, e.inputs[0], displacement, depth + 1);
    if ((e.op == XDC_IR_SUB || e.op == XDC_IR_ADD) && e.input_count == 2 && a->expressions[e.inputs[1]].op == XDC_IR_CONSTANT) {
        uint64_t c = a->expressions[e.inputs[1]].immediate;
        *displacement += e.op == XDC_IR_SUB ? c : (uint64_t)0 - c;
        return compare_root(a, e.inputs[0], displacement, depth + 1);
    }
    if (e.op == XDC_AST_LEAF) return compare_root_value(a->graph, e.source, 0);
    return XDC_IR_NONE;
}
static bool boolean_encoding(const xdc_ast *a, xdc_ast_id id, unsigned depth)
{
    if (id >= a->count || depth > 512) return false;
    const xdc_ast_expression *e = a->expressions + id;
    if (e->type.bits == 1) return true;
    if (e->op == XDC_IR_CONSTANT) return e->immediate <= 1;
    if (e->op == XDC_IR_ZEXT || e->op == XDC_IR_TRUNC || e->op == XDC_IR_COPY) return boolean_encoding(a, e->inputs[0], depth + 1);
    return e->op == XDC_IR_SELECT && boolean_encoding(a, e->inputs[1], depth + 1) && boolean_encoding(a, e->inputs[2], depth + 1);
}
/* Recognize a single predicate encoded as either zero or a fixed nonzero
 * bit pattern. All arithmetic is modular at the expression's actual width;
 * losing the true pattern through a shift, multiply or truncation refuses
 * the proof. This is stronger than merely observing a nonzero constant. */
static bool predicate_pattern(const xdc_ast *a, xdc_ast_id id, xdc_ast_id *predicate, uint64_t *pattern, unsigned depth)
{
    if (id >= a->count || depth > 512) return false;
    const xdc_ast_expression *e = a->expressions + id;
    if (e->type.kind != XDC_IR_INTEGER || !e->type.bits || e->type.bits > 64) return false;
    if (e->type.bits == 1) {
        *predicate = id;
        *pattern = 1;
        return true;
    }
    xdc_ast_id child;
    uint64_t factor = 1;
    bool shift = false;
    if (e->input_count == 1 && (e->op == XDC_IR_COPY || e->op == XDC_IR_ZEXT || e->op == XDC_IR_SEXT || e->op == XDC_IR_TRUNC)) child = e->inputs[0];
    else if (e->input_count == 2 && e->op == XDC_IR_SHL) {
        const xdc_ast_expression *count = a->expressions + e->inputs[1];
        if (count->op != XDC_IR_CONSTANT || count->immediate >= e->type.bits) return false;
        child = e->inputs[0];
        factor = count->immediate;
        shift = true;
    } else if (e->input_count == 2 && e->op == XDC_IR_MUL) {
        unsigned side = a->expressions[e->inputs[0]].op == XDC_IR_CONSTANT ? 0 : 1;
        const xdc_ast_expression *constant = a->expressions + e->inputs[side];
        if (constant->op != XDC_IR_CONSTANT) return false;
        child = e->inputs[side ^ 1];
        factor = constant->immediate;
    } else return false;
    uint64_t value;
    if (!predicate_pattern(a, child, predicate, &value, depth + 1)) return false;
    if (e->op == XDC_IR_SEXT) {
        unsigned width = a->expressions[child].type.bits;
        if (value & (UINT64_C(1) << (width - 1))) value |= ~xdc_pc_width_mask(width);
    } else if (shift) value <<= factor;
    else if (e->op == XDC_IR_MUL) value *= factor;
    value &= xdc_pc_width_mask(e->type.bits);
    if (!value) return false;
    *pattern = value;
    return true;
}
bool xdc_ast_is_boolean(const xdc_ast *a, xdc_ast_id id)
{
    return a && boolean_encoding(a, id, 0);
}
xdc_ast_id xdc_ast_binary(xdc_ast *a, unsigned op, xdc_ir_type t, xdc_ast_id x, xdc_ast_id y)
{
    if (!a || x >= a->count || y >= a->count) return a ? ast_error(a, "invalid AST binary input") : XDC_IR_NONE;
    return binary(a, op, t, x, y, 0);
}
xdc_ast_id xdc_ast_literal(xdc_ast *a, xdc_ir_type t, uint64_t value)
{
    return a ? literal(a, t, value) : XDC_IR_NONE;
}
xdc_ast_id xdc_ast_narrow(xdc_ast *a, xdc_ast_id id, unsigned bits)
{
    if (!a || id >= a->count || !bits || bits > a->expressions[id].type.bits) return a ? ast_error(a, "invalid AST projection") : XDC_IR_NONE;
    xdc_ir_type t = a->expressions[id].type;
    t.bits = bits;
    t.kind = XDC_IR_INTEGER;
    return make(a, XDC_IR_TRUNC, t, &id, 1, 0, XDC_IR_NONE, 0);
}
static xdc_ir_type projection_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static bool storage_width(unsigned bits)
{
    return bits == 8 || bits == 16 || bits == 32 || bits == 64;
}
static unsigned projection_width(unsigned bits)
{
    return bits <= 8 ? 8 : bits <= 16 ? 16 : bits <= 32 ? 32 : 64;
}
/* Keep integer views explicit: an equal-width signed input still needs an
 * unsigned cast before a logical right shift in the DISPLAY dialect. */
static xdc_ast_id projection_resize(xdc_ast *a, xdc_ast_id id, unsigned bits)
{
    if (id >= a->count) return ast_error(a, "invalid AST projection input");
    xdc_ast_expression e = a->expressions[id];
    xdc_ir_type t = projection_type(bits);
    if (e.type.bits == bits && same_type(e.type, t)) return id;
    if (e.op == XDC_IR_CONSTANT) return literal(a, t, e.immediate);
    return ast_raw(a, e.type.bits < bits ? XDC_IR_ZEXT : XDC_IR_TRUNC, t, &id, 1, 0, XDC_IR_NONE);
}
static xdc_ast_id projection_binary(xdc_ast *a, unsigned op, unsigned bits, xdc_ast_id left, xdc_ast_id right, unsigned depth)
{
    if (left >= a->count || right >= a->count) return ast_error(a, "invalid AST projection operand");
    xdc_ir_type t = projection_type(bits);
    uint64_t mask = xdc_pc_width_mask(bits);
    if (op == XDC_IR_OR || op == XDC_IR_XOR) {
        if (constant(a, left, 0)) return right;
        if (constant(a, right, 0)) return left;
    }
    if (op == XDC_IR_AND) {
        if (constant(a, left, 0) || constant(a, right, 0)) return literal(a, t, 0);
        if (constant(a, left, mask)) return right;
        if (constant(a, right, mask)) return left;
    }
    if (a->expressions[left].op == XDC_IR_CONSTANT && a->expressions[right].op == XDC_IR_CONSTANT) {
        uint64_t x = a->expressions[left].immediate, y = a->expressions[right].immediate, result;
        switch (op) {
            case XDC_IR_AND: result = x & y; break;
            case XDC_IR_OR: result = x | y; break;
            case XDC_IR_XOR: result = x ^ y; break;
            case XDC_IR_ADD: result = x + y; break;
            case XDC_IR_SUB: result = x - y; break;
            case XDC_IR_MUL: result = x * y; break;
            default: return binary(a, op, t, left, right, depth);
        }
        return literal(a, t, result);
    }
    return binary(a, op, t, left, right, depth);
}
static xdc_ast_id projection_mask(xdc_ast *a, xdc_ast_id id, unsigned take, unsigned bits, unsigned depth)
{
    if (take == bits) return id;
    return projection_binary(a, XDC_IR_AND, bits, id, literal(a, projection_type(bits), xdc_pc_width_mask(take)), depth);
}
static xdc_ast_id projection_shift(xdc_ast *a, xdc_ast_id id, unsigned shift, unsigned bits)
{
    if (id >= a->count) return ast_error(a, "invalid AST projection shift input");
    if (!shift || constant(a, id, 0)) return id;
    if (shift >= bits) return ast_error(a, "invalid AST projection shift");
    if (a->expressions[id].op == XDC_IR_CONSTANT) return literal(a, projection_type(bits), a->expressions[id].immediate << shift);
    xdc_ast_id args[] = {id, literal(a, projection_type(bits), shift)};
    return ast_raw(a, XDC_IR_SHL, projection_type(bits), args, 2, 0, XDC_IR_NONE);
}
static xdc_ast_id project_range(xdc_ast *a, xdc_ast_id id, unsigned offset, unsigned take, unsigned bits, unsigned depth);
static xdc_ast_id projection_piece(xdc_ast *a, xdc_ast_id id, unsigned offset, unsigned take, unsigned position, unsigned bits, unsigned depth)
{
    if (!take) return literal(a, projection_type(bits), 0);
    return projection_shift(a, project_range(a, id, offset, take, bits, depth + 1), position, bits);
}
static xdc_ast_id projection_fill(xdc_ast *a, xdc_ast_id id, unsigned sign, unsigned position, unsigned take, unsigned bits, unsigned depth)
{
    if (!take) return literal(a, projection_type(bits), 0);
    xdc_ast_id bit = project_range(a, id, sign, 1, bits, depth + 1);
    xdc_ast_id all = projection_binary(a, XDC_IR_SUB, bits, literal(a, projection_type(bits), 0), bit, depth + 1);
    uint64_t mask = xdc_pc_width_mask(take) << position;
    return projection_binary(a, XDC_IR_AND, bits, all, literal(a, projection_type(bits), mask), depth + 1);
}
static xdc_ast_id project_range(xdc_ast *a, xdc_ast_id id, unsigned offset, unsigned take, unsigned bits, unsigned depth)
{
    if (a->error) return XDC_IR_NONE;
    if (depth > 512 || !a->projection_work) return ast_error(a, "AST projection work limit exceeded");
    a->projection_work--;
    if (id >= a->count || !take || take > bits || !storage_width(bits)) return ast_error(a, "invalid AST projection range");
    xdc_ast_expression e = a->expressions[id];
    unsigned width = e.type.bits, end = offset + take;
    if (e.type.kind != XDC_IR_INTEGER || !width || width > 64 || offset > width || take > width - offset) return ast_error(a, "invalid AST projection type or bounds");
    if (e.op == XDC_IR_CONSTANT) return literal(a, projection_type(bits), (e.immediate >> offset) & xdc_pc_width_mask(take));
    /* One flag of a self-compare (see make): ZF set, CF/PF the NaN test. */
    if (take == 1 && offset <= 2 && e.op == XDC_AST_LEAF && e.source < a->graph->node_count && a->graph->nodes[e.source].op == XDC_IR_FP_COMPARE &&
        a->graph->nodes[e.source].input_count == 3 && xdc_ir_same_fp_operand(a->graph, a->graph->nodes[e.source].inputs[1], a->graph->nodes[e.source].inputs[2])) {
        if (offset == 2) return literal(a, projection_type(bits), 1);
        xdc_ast_id flag = ast_raw(a, XDC_AST_FP_UNORDERED, (xdc_ir_type){1, XDC_IR_INTEGER, false, 0, false}, &id, 1, 0, e.source);
        return bits == 1 ? flag : make(a, XDC_IR_ZEXT, projection_type(bits), &flag, 1, 0, e.source, depth + 1);
    }
    /* One flag of any comparison stays that flag (a comparison predicate). */
    if (take == 1 && offset <= 2 && e.op == XDC_AST_LEAF && e.source < a->graph->node_count && a->graph->nodes[e.source].op == XDC_IR_FP_COMPARE &&
        a->graph->nodes[e.source].input_count == 3) {
        xdc_ast_id flag = make(a, XDC_IR_EXTRACT, (xdc_ir_type){1, XDC_IR_INTEGER, false, 0, false}, &id, 1, offset, XDC_IR_NONE, depth + 1);
        return bits == 1 || flag == XDC_IR_NONE ? flag : make(a, XDC_IR_ZEXT, projection_type(bits), &flag, 1, 0, XDC_IR_NONE, depth + 1);
    }
    if (e.op == XDC_IR_COPY || e.op == XDC_IR_TRUNC) return project_range(a, e.inputs[0], offset, take, bits, depth + 1);
    if (e.op == XDC_IR_EXTRACT) return project_range(a, e.inputs[0], offset + (unsigned)e.immediate, take, bits, depth + 1);
    if (e.op == XDC_IR_ZEXT || e.op == XDC_IR_SEXT) {
        unsigned child = a->expressions[e.inputs[0]].type.bits, low = offset < child ? (end < child ? end : child) - offset : 0;
        xdc_ast_id result = projection_piece(a, e.inputs[0], offset, low, 0, bits, depth + 1);
        if (e.op == XDC_IR_SEXT && low < take)
            result = projection_binary(a, XDC_IR_OR, bits, result, projection_fill(a, e.inputs[0], child - 1, low, take - low, bits, depth + 1), depth + 1);
        return result;
    }
    if (e.op == XDC_IR_INSERT) {
        unsigned start = (unsigned)e.immediate, finish = start + a->expressions[e.inputs[1]].type.bits;
        unsigned begin = offset > start ? offset : start, stop = end < finish ? end : finish;
        if (begin >= stop) return project_range(a, e.inputs[0], offset, take, bits, depth + 1);
        xdc_ast_id result = projection_piece(a, e.inputs[0], offset, begin - offset, 0, bits, depth + 1);
        result = projection_binary(a, XDC_IR_OR, bits, result, projection_piece(a, e.inputs[1], begin - start, stop - begin, begin - offset, bits, depth + 1), depth + 1);
        return projection_binary(a, XDC_IR_OR, bits, result, projection_piece(a, e.inputs[0], stop, end - stop, stop - offset, bits, depth + 1), depth + 1);
    }
    if ((e.op == XDC_IR_SHL || e.op == XDC_IR_LSHR || e.op == XDC_IR_ASHR) && e.input_count == 2) {
        xdc_ast_expression shift = a->expressions[e.inputs[1]];
        if (shift.op == XDC_IR_CONSTANT && shift.immediate < width) {
            unsigned amount = (unsigned)shift.immediate;
            if (e.op == XDC_IR_SHL) {
                unsigned begin = offset > amount ? offset : amount;
                if (begin >= end) return literal(a, projection_type(bits), 0);
                return projection_piece(a, e.inputs[0], begin - amount, end - begin, begin - offset, bits, depth + 1);
            }
            unsigned low = offset < width - amount ? (end < width - amount ? end : width - amount) - offset : 0;
            xdc_ast_id result = projection_piece(a, e.inputs[0], offset + amount, low, 0, bits, depth + 1);
            if (e.op == XDC_IR_ASHR && low < take)
                result = projection_binary(a, XDC_IR_OR, bits, result, projection_fill(a, e.inputs[0], width - 1, low, take - low, bits, depth + 1), depth + 1);
            return result;
        }
    }
    if (e.op == XDC_IR_AND || e.op == XDC_IR_OR || e.op == XDC_IR_XOR) {
        /* Constant masks can erase bits of an undefined carrier. Reconstruct
         * only the surviving runs, rather than retaining those dead inputs. */
        for (unsigned side = 0; side < 2; side++)
            if (a->expressions[e.inputs[side]].op == XDC_IR_CONSTANT && e.op != XDC_IR_XOR) {
                uint64_t value = (a->expressions[e.inputs[side]].immediate >> offset) & xdc_pc_width_mask(take);
                uint64_t demand = e.op == XDC_IR_AND ? value : (~value & xdc_pc_width_mask(take));
                xdc_ast_id result = literal(a, projection_type(bits), e.op == XDC_IR_OR ? value : 0);
                for (unsigned pos = 0; pos < take;) {
                    if (!((demand >> pos) & 1)) {
                        pos++;
                        continue;
                    }
                    unsigned start = pos;
                    while (pos < take && ((demand >> pos) & 1)) pos++;
                    result = projection_binary(a, XDC_IR_OR, bits, result, projection_piece(a, e.inputs[side ^ 1], offset + start, pos - start, start, bits, depth + 1),
                                               depth + 1);
                }
                return result;
            }
        xdc_ast_id left = project_range(a, e.inputs[0], offset, take, bits, depth + 1), right = project_range(a, e.inputs[1], offset, take, bits, depth + 1);
        return projection_binary(a, e.op, bits, left, right, depth + 1);
    }
    if (!offset && (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB || e.op == XDC_IR_MUL)) {
        xdc_ast_id left = project_range(a, e.inputs[0], 0, take, bits, depth + 1), right = project_range(a, e.inputs[1], 0, take, bits, depth + 1);
        return projection_mask(a, projection_binary(a, e.op, bits, left, right, depth + 1), take, bits, depth + 1);
    }
    if (e.op == XDC_IR_SELECT) {
        xdc_ast_id args[] = {e.inputs[0], project_range(a, e.inputs[1], offset, take, bits, depth + 1), project_range(a, e.inputs[2], offset, take, bits, depth + 1)};
        return make(a, XDC_IR_SELECT, projection_type(bits), args, 3, 0, XDC_IR_NONE, depth + 1);
    }
    /* Opaque leaves and non-distributive arithmetic retain their identity.
     * In particular high slices of ADD/SUB/MUL retain lower carry inputs. */
    unsigned carrier = projection_width(width);
    xdc_ast_id result = projection_resize(a, id, carrier);
    if (width < carrier) result = projection_mask(a, result, width, carrier, depth + 1);
    if (offset) {
        xdc_ast_id args[] = {result, literal(a, projection_type(carrier), offset)};
        result = ast_raw(a, XDC_IR_LSHR, projection_type(carrier), args, 2, 0, XDC_IR_NONE);
    }
    result = projection_resize(a, result, bits);
    return projection_mask(a, result, take, bits, depth + 1);
}
xdc_ast_id xdc_ast_extract(xdc_ast *a, xdc_ast_id id, unsigned offset, unsigned bits)
{
    if (!a) return XDC_IR_NONE;
    if (id >= a->count || !storage_width(bits) || offset > a->expressions[id].type.bits || bits > a->expressions[id].type.bits - offset)
        return ast_error(a, "invalid AST extraction");
    return project_range(a, id, offset, bits, bits, 0);
}
xdc_ast_id xdc_ast_reinterpret(xdc_ast *a, xdc_ast_id id, xdc_ir_type type)
{
    if (!a || id >= a->count || (type.bits != 32 && type.bits != 64) || type.bits != a->expressions[id].type.bits ||
        (type.kind != XDC_IR_INTEGER && type.kind != XDC_IR_FLOAT))
        return a ? ast_error(a, "invalid AST reinterpretation") : XDC_IR_NONE;
    if (same_type(type, a->expressions[id].type)) return id;
    if (type.kind == a->expressions[id].type.kind || (a->expressions[id].type.kind != XDC_IR_INTEGER && a->expressions[id].type.kind != XDC_IR_FLOAT))
        return ast_error(a, "invalid AST reinterpretation class");
    return make(a, XDC_IR_BITCAST, type, &id, 1, 0, XDC_IR_NONE, 0);
}
static bool comparison_flag(const xdc_ast *a, xdc_ast_expression e, xdc_ast_id *comparison, unsigned *bit, bool *negated)
{
    *negated = e.op == XDC_AST_NOT;
    if (*negated) e = a->expressions[e.inputs[0]];
    if (e.type.bits != 1) return false;
    if (e.op == XDC_IR_TRUNC) *bit = 0;
    else if (e.op == XDC_IR_EXTRACT && e.immediate < 3) *bit = (unsigned)e.immediate;
    else return false;
    const xdc_ast_expression *leaf = a->expressions + e.inputs[0];
    if (leaf->op != XDC_AST_LEAF || leaf->source >= a->graph->node_count || a->graph->nodes[leaf->source].op != XDC_IR_FP_COMPARE) return false;
    *comparison = e.inputs[0];
    return true;
}
static xdc_ast_id negate(xdc_ast *a, xdc_ast_id id, unsigned depth)
{
    if (depth > 512 || id >= a->count) return ast_error(a, "AST expression depth exceeded");
    xdc_ast_expression x = a->expressions[id];
    if (x.type.bits != 1) return ast_error(a, "non-Boolean AST negation");
    if (x.op == XDC_IR_CONSTANT) return literal(a, boolean_type(), !x.immediate);
    if (x.op == XDC_AST_NOT) return x.inputs[0];
    if (x.op == XDC_IR_EQ || x.op == XDC_IR_NE) return binary(a, x.op == XDC_IR_EQ ? XDC_IR_NE : XDC_IR_EQ, boolean_type(), x.inputs[0], x.inputs[1], depth);
    if (x.op == XDC_IR_SLT || x.op == XDC_IR_SLE || x.op == XDC_IR_ULT || x.op == XDC_IR_ULE) {
        unsigned opposite = x.op == XDC_IR_SLT ? XDC_IR_SLE : x.op == XDC_IR_SLE ? XDC_IR_SLT : x.op == XDC_IR_ULT ? XDC_IR_ULE : XDC_IR_ULT;
        return binary(a, opposite, boolean_type(), x.inputs[1], x.inputs[0], depth);
    }
    if (x.op == XDC_IR_SELECT) {
        xdc_ast_id args[] = {x.inputs[0], negate(a, x.inputs[1], depth + 1), negate(a, x.inputs[2], depth + 1)};
        return make(a, XDC_IR_SELECT, boolean_type(), args, 3, 0, XDC_IR_NONE, depth + 1);
    }
    if (x.op == XDC_IR_AND || x.op == XDC_IR_OR)
        return binary(a, x.op == XDC_IR_AND ? XDC_IR_OR : XDC_IR_AND, boolean_type(), negate(a, x.inputs[0], depth + 1), negate(a, x.inputs[1], depth + 1), depth);
    return ast_raw(a, XDC_AST_NOT, boolean_type(), &id, 1, 0, XDC_IR_NONE);
}
/* Recover signed ordering from a subtraction's sign and overflow values. */
static bool subtraction_flags(const xdc_ast *a, xdc_ast_expression sign, xdc_ast_expression overflow, xdc_ast_id *left, xdc_ast_id *right)
{
    if (sign.op != XDC_IR_EXTRACT || overflow.op != XDC_IR_SUB_OVERFLOW) return false;
    xdc_ast_expression difference = a->expressions[sign.inputs[0]];
    if (difference.op != XDC_IR_SUB || sign.immediate + 1 != difference.type.bits || sign.type.bits != 1 || difference.inputs[0] != overflow.inputs[0] ||
        difference.inputs[1] != overflow.inputs[1])
        return false;
    *left = difference.inputs[0];
    *right = difference.inputs[1];
    return true;
}
/* For every unsigned w-bit n=q*d+r, n*m=q*2^e+q*error+r*m,
 * where error=m*d-2^e >= 0. Bound this residual at the final complete
 * quotient interval and the final partial interval. Both must be strictly
 * below 2^e. The widened product fits 2w bits since m and n each fit w.
 * This proof uses checked 64-bit arithmetic for storage widths up to32. */
static uint64_t unsigned_reciprocal_divisor(unsigned bits, uint64_t multiplier, unsigned exponent)
{
    if ((bits != 8 && bits != 16 && bits != 32) || exponent < bits || exponent >= bits * 2 || !multiplier || multiplier > xdc_pc_width_mask(bits)) return 0;
    uint64_t power = UINT64_C(1) << exponent;
    uint64_t divisor = power / multiplier + (power % multiplier != 0), maximum = xdc_pc_width_mask(bits);
    if (divisor < 2 || divisor > maximum || multiplier > UINT64_MAX / divisor) return 0;
    uint64_t product = multiplier * divisor;
    if (product < power) return 0;
    uint64_t error = product - power, q = maximum / divisor, r = maximum % divisor;
    uint64_t tail = r * multiplier;
    if (tail >= power || (error && q > (power - 1 - tail) / error)) return 0;
    tail = (divisor - 1) * multiplier;
    if (q && (tail >= power || (error && q - 1 > (power - 1 - tail) / error))) return 0;
    return divisor;
}
static uint64_t unsigned_reciprocal_shift(const xdc_ast *a, xdc_ir_type type, xdc_ast_id input, xdc_ast_id amount, xdc_ast_id *numerator)
{
    if (type.kind != XDC_IR_INTEGER || (type.bits != 16 && type.bits != 32 && type.bits != 64)) return 0;
    xdc_ast_expression product = a->expressions[input], shift = a->expressions[amount];
    if (product.op != XDC_IR_MUL || product.type.bits != type.bits || product.type.kind != XDC_IR_INTEGER || shift.op != XDC_IR_CONSTANT || shift.immediate >= type.bits)
        return 0;
    for (unsigned side = 0; side < 2; side++) {
        xdc_ast_expression factor = a->expressions[product.inputs[side]], wide = a->expressions[product.inputs[side ^ 1]];
        if (factor.op != XDC_IR_CONSTANT || wide.op != XDC_IR_ZEXT || wide.type.kind != XDC_IR_INTEGER || wide.type.bits != type.bits) continue;
        const xdc_ast_expression *small = a->expressions + wide.inputs[0];
        if (small->type.kind != XDC_IR_INTEGER || small->type.bits != type.bits / 2) continue;
        uint64_t divisor = unsigned_reciprocal_divisor(small->type.bits, factor.immediate, (unsigned)shift.immediate);
        if (divisor) {
            *numerator = wide.inputs[0];
            return divisor;
        }
    }
    return 0;
}
/* Exact coefficient in the w-bit ring. Only a single identical canonical
 * quotient and literal zero may be variable leaves; no sampled equality,
 * unproved shift, width crossing or unrelated SSA source is accepted. */
static bool quotient_scale(const xdc_ast *a, xdc_ast_id id, xdc_ast_id quotient, unsigned bits, uint64_t *factor, size_t *work, unsigned depth)
{
    if (!*work || depth > 64 || id >= a->count) return false;
    --*work;
    const xdc_ast_expression e = a->expressions[id];
    uint64_t mask = xdc_pc_width_mask(bits);
    if (e.type.kind != XDC_IR_INTEGER || e.type.bits != bits) return false;
    if (id == quotient) {
        *factor = 1;
        return true;
    }
    if (e.op == XDC_IR_CONSTANT && !e.immediate) {
        *factor = 0;
        return true;
    }
    if (e.input_count != 2) return false;
    if (e.op == XDC_IR_ADD || e.op == XDC_IR_SUB) {
        uint64_t x, y;
        if (!quotient_scale(a, e.inputs[0], quotient, bits, &x, work, depth + 1) || !quotient_scale(a, e.inputs[1], quotient, bits, &y, work, depth + 1)) return false;
        *factor = (e.op == XDC_IR_ADD ? x + y : x - y) & mask;
        return true;
    }
    if (e.op == XDC_IR_MUL)
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *number = a->expressions + e.inputs[side];
            uint64_t x;
            if (number->op == XDC_IR_CONSTANT && quotient_scale(a, e.inputs[side ^ 1], quotient, bits, &x, work, depth + 1)) {
                *factor = (x * number->immediate) & mask;
                return true;
            }
        }
    if (e.op == XDC_IR_SHL) {
        const xdc_ast_expression *number = a->expressions + e.inputs[1];
        uint64_t x;
        if (number->op == XDC_IR_CONSTANT && number->immediate < bits && quotient_scale(a, e.inputs[0], quotient, bits, &x, work, depth + 1)) {
            *factor = (x << number->immediate) & mask;
            return true;
        }
    }
    return false;
}
static uint64_t remainder_quotient(const xdc_ast *a, xdc_ast_id id, xdc_ast_id numerator, xdc_ast_id scaled, unsigned bits, size_t *work, unsigned depth)
{
    if (!*work || depth > 64 || id >= a->count) return 0;
    --*work;
    const xdc_ast_expression e = a->expressions[id];
    if (e.type.kind != XDC_IR_INTEGER || e.type.bits != bits) return 0;
    if (e.op == XDC_AST_UDIV && e.input_count == 2 && e.inputs[0] == numerator) {
        const xdc_ast_expression *d = a->expressions + e.inputs[1];
        uint64_t coefficient;
        if (d->op == XDC_IR_CONSTANT && d->immediate && quotient_scale(a, scaled, id, bits, &coefficient, work, 0) && coefficient == d->immediate) return d->immediate;
        return 0;
    }
    if (e.op != XDC_IR_ADD && e.op != XDC_IR_SUB && e.op != XDC_IR_MUL && e.op != XDC_IR_SHL) return 0;
    for (unsigned i = 0; i < e.input_count; i++) {
        uint64_t d = remainder_quotient(a, e.inputs[i], numerator, scaled, bits, work, depth + 1);
        if (d) return d;
    }
    return 0;
}
/* Prove signed reciprocal division over the complete source domain. For
 * n=q*d+r >= 0, the excess numerator is q*(m*d-2^e)+r*m. Its maximum
 * occurs at either the last complete quotient interval or INT_MAX. For
 * negative n the arithmetic shift rounds down, so subtracting its sign
 * mask adds one: exclude exact nonzero products and check INT_MIN itself.
 * With 32 bits at most, no term here reaches 2^64: the multiplier is below 2^32,
 * the quotient and the divisor below 2^31, the error below the multiplier.
 * This proof never infers a divisor from sampled executions. */
static uint64_t signed_reciprocal_divisor(unsigned bits, uint64_t multiplier, unsigned exponent)
{
    if (bits < 2 || bits > 32 || exponent < bits || exponent >= bits * 2 || !multiplier || multiplier > xdc_pc_width_mask(bits)) return 0;
    uint64_t power = UINT64_C(1) << exponent, m = multiplier;
    uint64_t candidate = (power + m - 1) / m;
    uint64_t maximum = (UINT64_C(1) << (bits - 1)) - 1;
    if (candidate < 2 || candidate > maximum) return 0;
    uint64_t divisor = candidate, q = maximum / divisor, r = maximum % divisor;
    uint64_t error = m * divisor - power, tail = r * m;
    if (tail >= power || q * error >= power - tail) return 0;
    tail = (divisor - 1) * m;
    if (q && (tail >= power || (q - 1) * error >= power - tail)) return 0;
    uint64_t odd = multiplier;
    unsigned zeros = 0;
    while (!(odd & 1)) {
        zeros++;
        odd >>= 1;
    }
    if (exponent - zeros < bits - 1) return 0;
    uint64_t product = (UINT64_C(1) << (bits - 1)) * m;
    if ((product + power - 1) / power - 1 != (UINT64_C(1) << (bits - 1)) / divisor) return 0;
    return divisor;
}
/* (low_w(ashr_2w(sext_2w(x)*m,e)) - ashr_w(x,w-1)) is a signed
 * quotient only after the full-domain proof succeeds. Both occurrences of
 * x must be the identical canonical value, not merely similarly named SSA.
 * The doubled product cannot overflow its signed width because m fits w
 * positive bits. Keep every other multiply/shift sequence unchanged. */
static uint64_t reciprocal_subtract(const xdc_ast *a, xdc_ir_type type, xdc_ast_id left, xdc_ast_id right, xdc_ast_id *numerator)
{
    if (type.kind != XDC_IR_INTEGER || (type.bits != 8 && type.bits != 16 && type.bits != 32)) return 0;
    xdc_ast_expression sign = a->expressions[right], low = a->expressions[left];
    if (sign.op != XDC_IR_ASHR || sign.type.bits != type.bits || !constant(a, sign.inputs[1], type.bits - 1) || low.op != XDC_IR_TRUNC || low.type.bits != type.bits)
        return 0;
    xdc_ast_expression shift = a->expressions[low.inputs[0]];
    if (shift.op != XDC_IR_ASHR || shift.type.kind != XDC_IR_INTEGER || shift.type.bits != type.bits * 2) return 0;
    xdc_ast_expression amount = a->expressions[shift.inputs[1]], product = a->expressions[shift.inputs[0]];
    if (amount.op != XDC_IR_CONSTANT || amount.immediate >= type.bits * 2 || product.op != XDC_IR_MUL || product.type.kind != XDC_IR_INTEGER ||
        product.type.bits != type.bits * 2)
        return 0;
    for (unsigned side = 0; side < 2; side++) {
        xdc_ast_expression factor = a->expressions[product.inputs[side]], wide = a->expressions[product.inputs[side ^ 1]];
        if (factor.op != XDC_IR_CONSTANT || wide.op != XDC_IR_SEXT || wide.type.bits != type.bits * 2 || a->expressions[wide.inputs[0]].type.kind != XDC_IR_INTEGER ||
            a->expressions[wide.inputs[0]].type.bits != type.bits || wide.inputs[0] != sign.inputs[0])
            continue;
        uint64_t divisor = signed_reciprocal_divisor(type.bits, factor.immediate, (unsigned)amount.immediate);
        if (divisor) {
            *numerator = wide.inputs[0];
            return divisor;
        }
    }
    return 0;
}
/* Clang uses a negative signed multiplier when the reciprocal m would
 * occupy the sign bit. Adding x to the high word of x*(m - 2^w) gives
 * floor(x*m / 2^w) exactly. This fits a signed word and has the sign of
 * x because 0 < m < 2^w. The remaining shift and sign correction are
 * therefore covered by the same full-domain proof. */
static uint64_t adjusted_reciprocal(const xdc_ast *a, unsigned bits, const xdc_ast_expression *quotient, const xdc_ast_expression *sign, xdc_ast_id *numerator)
{
    if (quotient->op != XDC_IR_ASHR || sign->op != XDC_IR_LSHR || quotient->type.bits != bits || sign->type.bits != bits ||
        !constant(a, sign->inputs[1], bits - 1) || quotient->inputs[0] != sign->inputs[0]) return 0;
    const xdc_ast_expression *amount = a->expressions + quotient->inputs[1], *sum = a->expressions + quotient->inputs[0];
    if (amount->op != XDC_IR_CONSTANT || amount->immediate >= bits || sum->op != XDC_IR_ADD || sum->type.bits != bits) return 0;
    for (unsigned side = 0; side < 2; side++) {
        const xdc_ast_id x = sum->inputs[side];
        const xdc_ast_expression *high = a->expressions + sum->inputs[side ^ 1];
        if (high->op != XDC_IR_TRUNC || high->type.bits != bits || a->expressions[x].type.bits != bits || a->expressions[x].type.kind != XDC_IR_INTEGER) continue;
        const xdc_ast_expression *shift = a->expressions + high->inputs[0];
        if ((shift->op != XDC_IR_LSHR && shift->op != XDC_IR_ASHR) || shift->type.bits != bits * 2 || !constant(a, shift->inputs[1], bits)) continue;
        const xdc_ast_expression *product = a->expressions + shift->inputs[0];
        if (product->op != XDC_IR_MUL || product->type.bits != bits * 2 || product->type.kind != XDC_IR_INTEGER) continue;
        for (unsigned k = 0; k < 2; k++) {
            const xdc_ast_expression *factor = a->expressions + product->inputs[k], *wide = a->expressions + product->inputs[k ^ 1];
            if (wide->op != XDC_IR_SEXT || wide->type.bits != bits * 2 || wide->inputs[0] != x || factor->op != XDC_IR_CONSTANT ||
                factor->type.bits != bits * 2 || factor->immediate >> bits != xdc_pc_width_mask(bits)) continue;
            uint64_t divisor = signed_reciprocal_divisor(bits, factor->immediate & xdc_pc_width_mask(bits), bits + (unsigned)amount->immediate);
            if (divisor) {
                *numerator = x;
                return divisor;
            }
        }
    }
    return 0;
}
/* MSVC's form of the same quotient: low_w(shr_2w(p,e)) + low_w(shr_2w(p,2w-1))
 * with p=sext_2w(x)*m. With m positive the product's sign bit is x's, so the
 * second term adds one exactly for negative x, as subtracting ashr_w(x,w-1)
 * does; the same full-domain proof applies. */
static uint64_t reciprocal_add(const xdc_ast *a, xdc_ir_type type, xdc_ast_id left, xdc_ast_id right, xdc_ast_id *numerator)
{
    if (type.kind != XDC_IR_INTEGER || (type.bits != 8 && type.bits != 16 && type.bits != 32 && type.bits != 64)) return 0;
    for (unsigned order = 0; order < 2; order++) {
        xdc_ast_expression low = a->expressions[order ? right : left], sign = a->expressions[order ? left : right];
        if (low.type.bits != type.bits || sign.type.bits != type.bits) continue;
        if (type.bits <= 32) {
            const uint64_t adjusted = adjusted_reciprocal(a, type.bits, &low, &sign, numerator);
            if (adjusted) return adjusted;
        }
        const bool full = low.op == XDC_IR_ASHR && sign.op == XDC_IR_LSHR && low.inputs[0] == sign.inputs[0] &&
                          constant(a, sign.inputs[1], type.bits - 1);
        const unsigned bits = full ? type.bits / 2 : type.bits;
        if (bits != 8 && bits != 16 && bits != 32) continue;
        xdc_ast_expression shift = low;
        if (!full) {
            if (low.op != XDC_IR_TRUNC) continue;
            shift = a->expressions[low.inputs[0]];
            if (shift.type.bits != bits * 2 || (shift.op != XDC_IR_ASHR && shift.op != XDC_IR_LSHR)) continue;
            if (sign.op == XDC_IR_TRUNC) {
                const xdc_ast_expression top = a->expressions[sign.inputs[0]];
                if (top.op != XDC_IR_LSHR || top.type.bits != bits * 2 || !constant(a, top.inputs[1], bits * 2 - 1) ||
                    top.inputs[0] != shift.inputs[0]) continue;
            } else {
                /* AArch64 Clang extracts the sign from the narrow quotient
                 * itself. Arithmetic right shift preserves the product's sign
                 * and the proven quotient fits the destination width. */
                if (shift.op != XDC_IR_ASHR || sign.op != XDC_IR_LSHR || !constant(a, sign.inputs[1], bits - 1) ||
                    sign.inputs[0] != (order ? right : left)) continue;
            }
        }
        xdc_ast_expression amount = a->expressions[shift.inputs[1]], product = a->expressions[shift.inputs[0]];
        if (amount.op != XDC_IR_CONSTANT || amount.immediate < bits || amount.immediate >= bits * 2 || product.op != XDC_IR_MUL ||
            product.type.kind != XDC_IR_INTEGER || product.type.bits != bits * 2)
            continue;
        for (unsigned side = 0; side < 2; side++) {
            xdc_ast_expression factor = a->expressions[product.inputs[side]], wide = a->expressions[product.inputs[side ^ 1]];
            if (factor.op != XDC_IR_CONSTANT || wide.op != XDC_IR_SEXT || wide.type.bits != bits * 2 || a->expressions[wide.inputs[0]].type.kind != XDC_IR_INTEGER ||
                a->expressions[wide.inputs[0]].type.bits != bits || !factor.immediate || factor.immediate >= (UINT64_C(1) << (bits - 1)))
                continue;
            uint64_t divisor = signed_reciprocal_divisor(bits, factor.immediate, (unsigned)amount.immediate);
            if (divisor) {
                /* For the full-width AArch64 add both shifts operate
                 * directly on p. Keep the sign-extended dividend so the
                 * recovered division preserves every result bit. */
                *numerator = full ? product.inputs[side ^ 1] : wide.inputs[0];
                return divisor;
            }
        }
    }
    return 0;
}
/* An expression built from a pointer or stack-address leaf: its offset shape
 * stays as written (object and member recovery read the separate terms). */
static bool address_tree(const xdc_ast *a, xdc_ast_id id, unsigned depth)
{
    if (id >= a->count || depth > 16) return true;
    const xdc_ast_expression *e = a->expressions + id;
    if (e->type.kind == XDC_IR_POINTER) return true;
    if (e->op == XDC_AST_LEAF)
        return e->source < a->graph->node_count && (a->graph->nodes[e->source].op == XDC_IR_STACK_ADDRESS || a->graph->nodes[e->source].type.kind == XDC_IR_POINTER);
    if (e->op == XDC_IR_LOAD) return false;
    for (unsigned i = 0; i < e->input_count; i++)
        if (address_tree(a, e->inputs[i], depth + 1)) return true;
    return false;
}
/* Modular linear form atom*k + c over one repeated non-constant atom. The
 * atom is an exact AST identity; a different atom ends the decomposition. */
typedef struct linear_form {
    xdc_ast_id atom;
    uint64_t factor, offset;
    unsigned uses, constants;
} linear_form;
static bool linear(const xdc_ast *a, xdc_ast_id id, unsigned bits, linear_form *out, unsigned depth)
{
    if (id >= a->count || depth > 32) return false;
    const xdc_ast_expression *e = a->expressions + id;
    uint64_t mask = xdc_pc_width_mask(bits);
    if (e->type.kind != XDC_IR_INTEGER || e->type.bits != bits) return false;
    if (e->op == XDC_IR_CONSTANT) {
        *out = (linear_form){XDC_IR_NONE, 0, e->immediate & mask, 0, 1};
        return true;
    }
    if (e->input_count == 2 && (e->op == XDC_IR_ADD || e->op == XDC_IR_SUB)) {
        linear_form x, y;
        if (linear(a, e->inputs[0], bits, &x, depth + 1) && linear(a, e->inputs[1], bits, &y, depth + 1) &&
            (x.atom == XDC_IR_NONE || y.atom == XDC_IR_NONE || x.atom == y.atom)) {
            bool sub = e->op == XDC_IR_SUB;
            *out = (linear_form){x.atom != XDC_IR_NONE ? x.atom : y.atom, (sub ? x.factor - y.factor : x.factor + y.factor) & mask,
                                 (sub ? x.offset - y.offset : x.offset + y.offset) & mask, x.uses + y.uses, x.constants + y.constants};
            return true;
        }
    }
    if (e->input_count == 2 && (e->op == XDC_IR_MUL || e->op == XDC_IR_SHL)) {
        const xdc_ast_expression *k = a->expressions + e->inputs[1];
        unsigned side = 1;
        if (e->op == XDC_IR_MUL && k->op != XDC_IR_CONSTANT) {
            side = 0;
            k = a->expressions + e->inputs[0];
        }
        if (k->op == XDC_IR_CONSTANT && (e->op == XDC_IR_MUL || k->immediate < bits)) {
            uint64_t scale = e->op == XDC_IR_MUL ? k->immediate : UINT64_C(1) << k->immediate;
            linear_form x;
            if (linear(a, e->inputs[side ^ 1], bits, &x, depth + 1)) {
                *out = (linear_form){x.atom, (x.factor * scale) & mask, (x.offset * scale) & mask, x.uses, x.constants};
                return true;
            }
        }
    }
    *out = (linear_form){id, 1, 0, 1, 0};
    return true;
}
/* Bits proven zero in an integer expression (within its width). */
static uint64_t known_zero(const xdc_ast *a, xdc_ast_id id, unsigned depth)
{
    if (id >= a->count || depth > 16) return 0;
    const xdc_ast_expression *e = a->expressions + id;
    if (e->type.kind != XDC_IR_INTEGER || !e->type.bits || e->type.bits > 64) return 0;
    uint64_t mask = xdc_pc_width_mask(e->type.bits);
    switch (e->op) {
        case XDC_IR_CONSTANT: return ~e->immediate & mask;
        case XDC_IR_ZEXT: return (known_zero(a, e->inputs[0], depth + 1) | ~xdc_pc_width_mask(a->expressions[e->inputs[0]].type.bits)) & mask;
        case XDC_IR_TRUNC:
        case XDC_IR_COPY: return known_zero(a, e->inputs[0], depth + 1) & mask;
        case XDC_IR_AND: return (known_zero(a, e->inputs[0], depth + 1) | known_zero(a, e->inputs[1], depth + 1)) & mask;
        case XDC_IR_OR: return known_zero(a, e->inputs[0], depth + 1) & known_zero(a, e->inputs[1], depth + 1);
        case XDC_IR_LSHR:
        case XDC_IR_SHL: {
            const xdc_ast_expression *c = a->expressions + e->inputs[1];
            if (c->op != XDC_IR_CONSTANT || c->immediate >= e->type.bits) return 0;
            unsigned k = (unsigned)c->immediate;
            uint64_t z = known_zero(a, e->inputs[0], depth + 1);
            if (e->op == XDC_IR_SHL) return ((z << k) | xdc_pc_width_mask(k)) & mask;
            return ((z >> k) | ~(mask >> k)) & mask;
        }
        case XDC_IR_EQ:
        case XDC_IR_NE:
        case XDC_IR_SLT:
        case XDC_IR_SLE:
        case XDC_IR_ULT:
        case XDC_IR_ULE: return mask & ~UINT64_C(1);
        default: return 0;
    }
}
static xdc_ast_id make(xdc_ast *a, unsigned op, xdc_ir_type type, const xdc_ast_id *inputs, unsigned count, uint64_t immediate, xdc_ir_id source, unsigned depth)
{
    if (a->error) return XDC_IR_NONE;
    if (depth > 512) return ast_error(a, "AST rewrite depth exceeded");
    for (unsigned i = 0; i < count; i++)
        if (inputs[i] >= a->count) return ast_error(a, "invalid AST rewrite input");
    xdc_ast_expression x = {0}, y = {0};
    if (count) x = a->expressions[inputs[0]];
    if (count > 1) y = a->expressions[inputs[1]];
    /* An insert over a base whose only possibly-set bits it replaces is the
     * zero-extended (shifted) field. */
    if (op == XDC_IR_INSERT && count == 2 && type.kind == XDC_IR_INTEGER && y.type.kind == XDC_IR_INTEGER && y.type.bits + immediate <= type.bits && type.bits <= 64) {
        uint64_t mask = xdc_pc_width_mask(type.bits), inside = xdc_pc_width_mask(y.type.bits) << immediate;
        if (!(~known_zero(a, inputs[0], 0) & mask & ~inside)) {
            xdc_ir_type wide = projection_type(type.bits);
            xdc_ast_id field = make(a, XDC_IR_ZEXT, wide, inputs + 1, 1, 0, XDC_IR_NONE, depth + 1);
            if (field == XDC_IR_NONE || !immediate) return field;
            return binary(a, XDC_IR_SHL, wide, field, literal(a, projection_type(8), immediate), depth);
        }
    }
    /* A mask that clears only known-zero bits, or keeps none that may be set. */
    if (op == XDC_IR_AND && count == 2 && type.kind == XDC_IR_INTEGER && type.bits <= 64) {
        uint64_t mask = xdc_pc_width_mask(type.bits);
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *c = a->expressions + inputs[side];
            if (c->op != XDC_IR_CONSTANT) continue;
            uint64_t z = known_zero(a, inputs[side ^ 1], 0);
            if (!(~z & mask & c->immediate)) return literal(a, type, 0);
            if (!(~z & mask & ~c->immediate) && same_type(a->expressions[inputs[side ^ 1]].type, type)) return inputs[side ^ 1];
        }
        /* A constant mask over a slice of packed fields (an INSERT chain, for
         * example a status word) keeps only the fields under its bits. */
        for (unsigned side = 0; side < 2 && storage_width(type.bits); side++) {
            const xdc_ast_expression *c = a->expressions + inputs[side], *v = a->expressions + inputs[side ^ 1];
            if (c->op != XDC_IR_CONSTANT || v->type.kind != XDC_IR_INTEGER || v->type.bits != type.bits) continue;
            bool packed = v->op == XDC_IR_INSERT || (v->op == XDC_IR_EXTRACT && a->expressions[v->inputs[0]].op == XDC_IR_INSERT);
            if (!packed) continue;
            xdc_ast_id raw = ast_raw(a, XDC_IR_AND, projection_type(type.bits), inputs, 2, 0, source);
            if (raw == XDC_IR_NONE) return raw;
            xdc_ast_id result = project_range(a, raw, 0, type.bits, type.bits, depth + 1);
            if (result == XDC_IR_NONE || same_type(a->expressions[result].type, type)) return result;
            return ast_raw(a, XDC_IR_COPY, type, &result, 1, 0, source);
        }
    }
    /* A slice wholly inside an inserted field, or wholly outside it. */
    if (op == XDC_IR_EXTRACT && count == 1 && x.op == XDC_IR_INSERT && x.input_count == 2 && type.kind == XDC_IR_INTEGER) {
        unsigned start = (unsigned)x.immediate, finish = start + a->expressions[x.inputs[1]].type.bits;
        uint64_t end = immediate + type.bits;
        if (immediate >= start && end <= finish)
            return immediate == start && type.bits == a->expressions[x.inputs[1]].type.bits
                       ? x.inputs[1]
                       : make(a, XDC_IR_EXTRACT, type, x.inputs + 1, 1, immediate - start, source, depth + 1);
        if (end <= start || immediate >= finish) return make(a, XDC_IR_EXTRACT, type, x.inputs, 1, immediate, source, depth + 1);
    }
    if (op == XDC_IR_BITCAST) {
        if (x.op == XDC_IR_CONSTANT) return literal(a, type, x.immediate);
        if (x.op == XDC_IR_BITCAST && same_type(type, a->expressions[x.inputs[0]].type)) return x.inputs[0];
        if (type.kind == XDC_IR_FLOAT && (type.bits == 32 || type.bits == 64) && (x.op == XDC_IR_XOR || x.op == XDC_IR_AND)) {
            uint64_t sign = UINT64_C(1) << (type.bits - 1), mask = xdc_pc_width_mask(type.bits);
            for (unsigned side = 0; side < 2; side++)
                if (constant(a, x.inputs[side], x.op == XDC_IR_XOR ? sign : mask ^ sign)) {
                    xdc_ast_id child = make(a, XDC_IR_BITCAST, type, x.inputs + (1 - side), 1, 0, source, depth + 1);
                    return ast_raw(a, x.op == XDC_IR_XOR ? XDC_AST_F_NEG : XDC_AST_F_ABS, type, &child, 1, 0, source);
                }
        }
        return ast_raw(a, op, type, inputs, count, immediate, source);
    }
    if (op == XDC_IR_LSHR && count == 2 && source < a->graph->node_count && a->graph->nodes[source].op == XDC_IR_LSHR && a->graph->nodes[source].type.bits == type.bits) {
        xdc_ast_id numerator;
        uint64_t divisor = unsigned_reciprocal_shift(a, type, inputs[0], inputs[1], &numerator);
        if (divisor) {
            xdc_ir_type narrow = projection_type(type.bits / 2);
            xdc_ast_id args[] = {numerator, literal(a, narrow, divisor)};
            xdc_ast_id quotient = ast_raw(a, XDC_AST_UDIV, narrow, args, 2, 0, source);
            if (quotient == XDC_IR_NONE) return quotient;
            return ast_raw(a, XDC_IR_ZEXT, type, &quotient, 1, 0, source);
        }
    }
    if (op == XDC_IR_UDIV) return ast_raw(a, XDC_AST_UDIV, type, inputs, count, 0, source);
    /* x - x / y * y after a machine divide is its remainder. */
    if (op == XDC_IR_SUB && count == 2 && a->expressions[inputs[1]].op == XDC_IR_MUL && a->expressions[inputs[1]].input_count == 2)
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *q = a->expressions + a->expressions[inputs[1]].inputs[side];
            if (q->op != XDC_AST_UDIV || q->source >= a->graph->node_count || a->graph->nodes[q->source].op != XDC_IR_UDIV || q->inputs[0] != inputs[0] ||
                q->inputs[1] != a->expressions[inputs[1]].inputs[side ^ 1])
                continue;
            xdc_ast_id args[] = {inputs[0], q->inputs[1]};
            return ast_raw(a, XDC_AST_UREM, type, args, 2, 0, source);
        }
    if (op == XDC_IR_SUB && count == 2 && type.kind == XDC_IR_INTEGER && storage_width(type.bits) && source < a->graph->node_count &&
        a->graph->nodes[source].op == XDC_IR_SUB && a->graph->nodes[source].type.bits == type.bits) {
        size_t work = 512;
        uint64_t divisor = remainder_quotient(a, inputs[1], inputs[0], inputs[1], type.bits, &work, 0);
        if (divisor) {
            xdc_ir_type unsigned_type = projection_type(type.bits);
            xdc_ast_id args[] = {inputs[0], literal(a, unsigned_type, divisor)};
            return ast_raw(a, XDC_AST_UREM, unsigned_type, args, 2, 0, source);
        }
    }
    if (op == XDC_IR_ADD && count == 2) {
        xdc_ast_id numerator;
        uint64_t divisor = reciprocal_add(a, type, inputs[0], inputs[1], &numerator);
        if (divisor) {
            xdc_ast_id args[] = {numerator, literal(a, type, divisor)};
            return ast_raw(a, XDC_IR_SDIV, type, args, 2, 0, source);
        }
    }
    if (op == XDC_IR_SUB && count == 2) {
        xdc_ast_id numerator;
        uint64_t divisor = reciprocal_subtract(a, type, inputs[0], inputs[1], &numerator);
        if (divisor) {
            xdc_ast_id args[] = {numerator, literal(a, type, divisor)};
            return ast_raw(a, XDC_IR_SDIV, type, args, 2, 0, source);
        }
    }
    if (op == XDC_IR_SUB_BORROW && count == 2) return binary(a, XDC_IR_ULT, type, inputs[0], inputs[1], depth);
    if (count == 2 && type.kind == XDC_IR_INTEGER && (op == XDC_IR_AND || op == XDC_IR_OR) && inputs[0] == inputs[1]) return inputs[0];
    /* Adding an exact integer zero preserves every bit and the operand's
     * type. Keep pointer or signedness-changing views explicit. */
    if (op == XDC_IR_ADD && count == 2 && type.kind == XDC_IR_INTEGER) {
        if (constant(a, inputs[1], 0) && same_type(type, x.type)) return inputs[0];
        if (constant(a, inputs[0], 0) && same_type(type, y.type)) return inputs[1];
    }
    if (op == XDC_IR_ADD && count == 2 && type.kind == XDC_IR_INTEGER && type.bits > 1 && inputs[0] == inputs[1])
        return binary(a, XDC_IR_MUL, type, inputs[0], literal(a, type, 2), depth);
    /* Collect repeated uses of one atom: (x + x*4)*2 is x*10 modulo 2^w. */
    if (count == 2 && type.kind == XDC_IR_INTEGER && type.bits > 1 && type.bits <= 64 && (op == XDC_IR_ADD || op == XDC_IR_SUB || op == XDC_IR_MUL) &&
        inputs[0] < a->count && inputs[1] < a->count && x.type.bits == type.bits && y.type.bits == type.bits && x.type.kind == XDC_IR_INTEGER &&
        y.type.kind == XDC_IR_INTEGER) {
        linear_form l, r;
        uint64_t mask = xdc_pc_width_mask(type.bits);
        if (linear(a, inputs[0], type.bits, &l, 0) && linear(a, inputs[1], type.bits, &r, 0)) {
            linear_form t = {XDC_IR_NONE, 0, 0, 0, 0};
            bool ok = true;
            if (op == XDC_IR_MUL) {
                if (r.atom == XDC_IR_NONE) t = (linear_form){l.atom, (l.factor * r.offset) & mask, (l.offset * r.offset) & mask, l.uses, 0};
                else if (l.atom == XDC_IR_NONE) t = (linear_form){r.atom, (r.factor * l.offset) & mask, (r.offset * l.offset) & mask, r.uses, 0};
                else ok = false;
            } else if (l.atom == XDC_IR_NONE || r.atom == XDC_IR_NONE || l.atom == r.atom) {
                bool sub = op == XDC_IR_SUB;
                t = (linear_form){l.atom != XDC_IR_NONE ? l.atom : r.atom, (sub ? l.factor - r.factor : l.factor + r.factor) & mask,
                                  (sub ? l.offset - r.offset : l.offset + r.offset) & mask, l.uses + r.uses, l.constants + r.constants};
            } else ok = false;
            /* Ghidra's RuleAddMultCollapse: (V + c) + d is V + (c + d). */
            bool collapse = a->collapse_constants && op != XDC_IR_MUL && t.constants >= 2 && t.factor == 1 && t.atom != XDC_IR_NONE && !address_tree(a, t.atom, 0);
            /* A constant multiple of an already scaled atom also collapses. */
            bool nested = op == XDC_IR_MUL && !t.offset && inputs[0] != t.atom && inputs[1] != t.atom;
            /* Modular: the atom's signedness view does not change the result. */
            if (ok && t.atom != XDC_IR_NONE && (t.uses >= 2 || nested || collapse) && a->expressions[t.atom].type.kind == type.kind &&
                a->expressions[t.atom].type.bits == type.bits) {
                xdc_ast_id scaled = !t.factor ? literal(a, type, 0) : t.factor == 1 ? t.atom : binary(a, XDC_IR_MUL, type, t.atom, literal(a, type, t.factor), depth);
                if (!t.offset || scaled == XDC_IR_NONE) return scaled;
                return binary(a, XDC_IR_ADD, type, scaled, literal(a, type, t.offset), depth);
            }
        }
    }
    /* A bitwise update to the exact slice read from its destination is a
     * whole-value mask operation. All untouched bits retain their original
     * values; different bases or slice positions cannot satisfy the identity. */
    if (op == XDC_IR_INSERT && count == 2 && type.kind == XDC_IR_INTEGER && x.type.kind == XDC_IR_INTEGER && y.type.kind == XDC_IR_INTEGER && y.input_count == 2 &&
        (y.op == XDC_IR_AND || y.op == XDC_IR_OR || y.op == XDC_IR_XOR) && y.type.bits <= type.bits && immediate <= type.bits - y.type.bits) {
        for (unsigned side = 0; side < 2; side++) {
            xdc_ast_expression number = a->expressions[y.inputs[side]];
            if (number.op != XDC_IR_CONSTANT) continue;
            xdc_ast_id slice = make(a, XDC_IR_EXTRACT, y.type, inputs, 1, immediate, source, depth + 1);
            if (slice == XDC_IR_NONE) return slice;
            if (slice != y.inputs[side ^ 1]) continue;
            uint64_t field = xdc_pc_width_mask(y.type.bits) << immediate, mask = xdc_pc_width_mask(type.bits);
            uint64_t wide = number.immediate << immediate;
            if (y.op == XDC_IR_AND) wide |= mask ^ field;
            return binary(a, y.op, type, inputs[0], literal(a, type, wide), depth);
        }
    }
    if (op == XDC_IR_ADD && count == 2 && type.kind == XDC_IR_INTEGER && y.op == XDC_IR_CONSTANT && (y.immediate & (UINT64_C(1) << (type.bits - 1)))) {
        xdc_ast_id args[] = {inputs[0], literal(a, y.type, (~y.immediate + 1) & xdc_pc_width_mask(type.bits))};
        return make(a, XDC_IR_SUB, type, args, 2, 0, source, depth + 1);
    }
    /* A low-bit slice is exactly truncation, including its defined-bit
     * boundary. In particular a spill reload must not demand unspecified
     * upper ABI-register bits outside the extracted interval. */
    if (op == XDC_IR_EXTRACT && !immediate) return make(a, XDC_IR_TRUNC, type, inputs, 1, 0, source, depth + 1);
    if (op == XDC_IR_COPY || ((op == XDC_IR_TRUNC || op == XDC_IR_ZEXT || op == XDC_IR_SEXT) && type.bits == x.type.bits)) return inputs[0];
    if (op == XDC_IR_TRUNC && (x.op == XDC_IR_TRUNC || x.op == XDC_IR_ZEXT || x.op == XDC_IR_SEXT) && type.bits <= a->expressions[x.inputs[0]].type.bits)
        return make(a, XDC_IR_TRUNC, type, x.inputs, 1, 0, source, depth + 1);
    if (op == XDC_IR_TRUNC && x.op == XDC_IR_INSERT && x.immediate == 0 && type.bits <= a->expressions[x.inputs[1]].type.bits)
        return make(a, XDC_IR_TRUNC, type, x.inputs + 1, 1, 0, source, depth + 1);
    /* Low bits below an inserted field, or below a term shifted past them,
     * are the base's (lane 0 of a packed register). */
    if (op == XDC_IR_TRUNC && x.op == XDC_IR_INSERT && x.immediate >= type.bits) return make(a, XDC_IR_TRUNC, type, x.inputs, 1, 0, source, depth + 1);
    /* A narrow result assembled in pieces (AH and AL) only requires
     * those pieces. Project the retained bits through the nested inserts. */
    if (op == XDC_IR_TRUNC && type.kind == XDC_IR_INTEGER && type.bits == 16 && x.op == XDC_IR_INSERT &&
        a->expressions[x.inputs[0]].op == XDC_IR_INSERT && a->expressions[x.inputs[1]].type.bits == 8)
        return project_range(a, inputs[0], 0, 16, 16, depth + 1);
    if (op == XDC_IR_TRUNC && x.op == XDC_IR_OR && x.input_count == 2) {
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ast_expression *shifted = a->expressions + x.inputs[side];
            if (shifted->op == XDC_IR_SHL && shifted->input_count == 2 && a->expressions[shifted->inputs[1]].op == XDC_IR_CONSTANT &&
                a->expressions[shifted->inputs[1]].immediate >= type.bits)
                return make(a, XDC_IR_TRUNC, type, x.inputs + (side ^ 1), 1, 0, source, depth + 1);
        }
    }
    if (op == XDC_IR_TRUNC && x.op == XDC_IR_SELECT) {
        xdc_ast_id args[] = {x.inputs[0], make(a, XDC_IR_TRUNC, type, x.inputs + 1, 1, 0, source, depth + 1),
                             make(a, XDC_IR_TRUNC, type, x.inputs + 2, 1, 0, source, depth + 1)};
        return make(a, XDC_IR_SELECT, type, args, 3, 0, source, depth + 1);
    }
    /* These operations commute with low-bit projection in the bitvector
     * ring. Recover the demanded expression without demanding irrelevant
     * upper carrier bits or changing any flags in the analyzed graph. */
    if (op == XDC_IR_TRUNC && type.bits < x.type.bits && x.input_count == 2 && !window_frame_address(a, inputs[0]) &&
        (x.op == XDC_IR_ADD || x.op == XDC_IR_SUB || x.op == XDC_IR_MUL || x.op == XDC_IR_AND || x.op == XDC_IR_OR || x.op == XDC_IR_XOR)) {
        xdc_ast_id args[2];
        args[0] = make(a, XDC_IR_TRUNC, type, x.inputs, 1, 0, source, depth + 1);
        args[1] = make(a, XDC_IR_TRUNC, type, x.inputs + 1, 1, 0, source, depth + 1);
        return make(a, x.op, type, args, 2, 0, source, depth + 1);
    }
    /* Low bits of a left shift by a constant depend only on low bits. */
    if (op == XDC_IR_TRUNC && type.bits < x.type.bits && x.op == XDC_IR_SHL && x.input_count == 2 && a->expressions[x.inputs[1]].op == XDC_IR_CONSTANT &&
        a->expressions[x.inputs[1]].immediate < type.bits) {
        xdc_ast_id args[2] = {make(a, XDC_IR_TRUNC, type, x.inputs, 1, 0, source, depth + 1), x.inputs[1]};
        if (args[0] == XDC_IR_NONE) return XDC_IR_NONE;
        return make(a, XDC_IR_SHL, type, args, 2, 0, source, depth + 1);
    }
    if ((op == XDC_IR_TRUNC || op == XDC_IR_ZEXT) && x.op == XDC_IR_CONSTANT) return literal(a, type, x.immediate);
    /* Flags of an unordered compare of a value with itself: ZF is always set
     * and CF/PF report exactly whether the value is a NaN. */
    if (op == XDC_IR_EXTRACT && type.bits == 1 && count == 1 && x.op == XDC_AST_LEAF && x.source < a->graph->node_count &&
        a->graph->nodes[x.source].op == XDC_IR_FP_COMPARE && a->graph->nodes[x.source].input_count == 3 && immediate <= 2) {
        const xdc_ir_node *cmp = a->graph->nodes + x.source;
        if (xdc_ir_same_fp_operand(a->graph, cmp->inputs[1], cmp->inputs[2])) {
            if (immediate == 2) return literal(a, type, 1);
            return ast_raw(a, XDC_AST_FP_UNORDERED, type, inputs, 1, 0, source);
        }
    }
    if (op == XDC_IR_SELECT) {
        if (constant(a, inputs[0], 0)) return inputs[2];
        if (constant(a, inputs[0], 1)) return inputs[1];
        if (inputs[1] == inputs[2]) return inputs[1];
        if (type.bits == 1 && constant(a, inputs[1], 1) && constant(a, inputs[2], 0)) return inputs[0];
        if (type.bits == 1 && constant(a, inputs[1], 0) && constant(a, inputs[2], 1)) return negate(a, inputs[0], depth + 1);
    }
    if (count == 2 && type.bits == 1) {
        if (op == XDC_IR_AND) {
            xdc_ast_id left, right;
            unsigned lb, rb;
            bool ln, rn;
            if (comparison_flag(a, x, &left, &lb, &ln) && comparison_flag(a, y, &right, &rb, &rn) && left == right) {
                if (((lb == 0 && rb == 2) || (lb == 2 && rb == 0)) && ln && rn) return ast_raw(a, XDC_AST_FP_ORDERED_LT, type, &left, 1, 1, source);
                if ((lb == 0 && !ln && rb == 1 && rn) || (rb == 0 && !rn && lb == 1 && ln)) return ast_raw(a, XDC_AST_FP_ORDERED_LT, type, &left, 1, 0, source);
            }
        }
        if (op == XDC_IR_XOR && x.type.bits == 1 && y.type.bits == 1) {
            if (y.op == XDC_IR_CONSTANT) return y.immediate ? negate(a, inputs[0], depth + 1) : inputs[0];
            if (x.op == XDC_IR_CONSTANT) return x.immediate ? negate(a, inputs[1], depth + 1) : inputs[1];
        }
        /* Distribute only across the same select condition, keeping the select
         * until predicates have been combined. This avoids exponential trees. */
        if (x.op == XDC_IR_SELECT && y.op == XDC_IR_SELECT && x.inputs[0] == y.inputs[0]) {
            xdc_ast_id args[] = {x.inputs[0], binary(a, op, type, x.inputs[1], y.inputs[1], depth), binary(a, op, type, x.inputs[2], y.inputs[2], depth)};
            return make(a, XDC_IR_SELECT, type, args, 3, 0, source, depth + 1);
        }
        if (op == XDC_IR_EQ || op == XDC_IR_NE || op == XDC_IR_XOR) {
            xdc_ast_id left, right;
            if (subtraction_flags(a, x, y, &left, &right) || subtraction_flags(a, y, x, &left, &right))
                return binary(a, op == XDC_IR_EQ ? XDC_IR_SLE : XDC_IR_SLT, type, op == XDC_IR_EQ ? right : left, op == XDC_IR_EQ ? left : right, depth);
        }
        if (op == XDC_IR_EQ || op == XDC_IR_NE) {
            if (inputs[0] == inputs[1]) return literal(a, type, op == XDC_IR_EQ);
            if (x.op == XDC_IR_CONSTANT && y.op == XDC_IR_CONSTANT)
                return literal(a, type, op == XDC_IR_EQ ? (x.immediate == y.immediate) : (x.immediate != y.immediate));
            xdc_ast_expression expression = x, number = y;
            xdc_ast_id expression_id = inputs[0];
            if (expression.op == XDC_IR_CONSTANT) {
                expression = y;
                number = x;
                expression_id = inputs[1];
            }
            if (number.op == XDC_IR_CONSTANT && !number.immediate && expression.type.kind == XDC_IR_INTEGER) {
                if (expression.op == XDC_IR_OR && expression.input_count == 2) {
                    xdc_ast_id left = binary(a, op, type, expression.inputs[0], literal(a, a->expressions[expression.inputs[0]].type, 0), depth);
                    xdc_ast_id right = binary(a, op, type, expression.inputs[1], literal(a, a->expressions[expression.inputs[1]].type, 0), depth);
                    return binary(a, op == XDC_IR_EQ ? XDC_IR_AND : XDC_IR_OR, type, left, right, depth);
                }
                xdc_ast_id predicate;
                uint64_t pattern;
                if (expression.type.bits > 1 && predicate_pattern(a, expression_id, &predicate, &pattern, 0))
                    return op == XDC_IR_NE ? predicate : negate(a, predicate, depth + 1);
            }
            if (number.op == XDC_IR_CONSTANT && !number.immediate && (expression.op == XDC_IR_SUB || expression.op == XDC_IR_XOR) &&
                (expression.type.kind == XDC_IR_INTEGER || expression.type.kind == XDC_IR_POINTER))
                return binary(a, op, type, expression.inputs[0], expression.inputs[1], depth);
            /* A left shift that loses no possibly-set bit is zero exactly when its operand is. */
            if (number.op == XDC_IR_CONSTANT && !number.immediate && expression.op == XDC_IR_SHL && expression.input_count == 2 &&
                a->expressions[expression.inputs[1]].op == XDC_IR_CONSTANT && a->expressions[expression.inputs[1]].immediate < expression.type.bits) {
                unsigned amount = (unsigned)a->expressions[expression.inputs[1]].immediate;
                uint64_t mask = xdc_pc_width_mask(expression.type.bits), lost = mask & ~(mask >> amount);
                if (!(~known_zero(a, expression.inputs[0], 0) & lost))
                    return binary(a, op, type, expression.inputs[0], literal(a, a->expressions[expression.inputs[0]].type, 0), depth);
            }
            if (number.op == XDC_IR_CONSTANT && expression.op == XDC_IR_ZEXT) {
                xdc_ast_id base = expression.inputs[0];
                xdc_ir_type original = a->expressions[base].type;
                uint64_t mask = xdc_pc_width_mask(original.bits);
                if (number.immediate & ~mask) return literal(a, type, op == XDC_IR_NE);
                return binary(a, op, type, base, literal(a, original, number.immediate), depth);
            }
            if (x.type.bits == 1 && y.type.bits == 1) {
                if (y.op == XDC_IR_CONSTANT) return (y.immediate == 1) == (op == XDC_IR_EQ) ? inputs[0] : negate(a, inputs[0], depth + 1);
                if (x.op == XDC_IR_CONSTANT) return (x.immediate == 1) == (op == XDC_IR_EQ) ? inputs[1] : negate(a, inputs[1], depth + 1);
            }
        }
        if (op == XDC_IR_AND || op == XDC_IR_OR) {
            bool is_and = op == XDC_IR_AND;
            if (inputs[0] == inputs[1]) return inputs[0];
            if (constant(a, inputs[0], is_and ? 0 : 1) || constant(a, inputs[1], is_and ? 0 : 1)) return literal(a, type, is_and ? 0 : 1);
            if (constant(a, inputs[0], is_and ? 1 : 0)) return inputs[1];
            if (constant(a, inputs[1], is_and ? 1 : 0)) return inputs[0];
            if (is_and) {
                xdc_ast_expression ne = x, ge = y;
                if (ne.op != XDC_IR_NE) {
                    ne = y;
                    ge = x;
                }
                if (ne.op == XDC_IR_NE && (ge.op == XDC_IR_SLE || ge.op == XDC_IR_ULE) &&
                    ((ne.inputs[0] == ge.inputs[0] && ne.inputs[1] == ge.inputs[1]) || (ne.inputs[1] == ge.inputs[0] && ne.inputs[0] == ge.inputs[1])))
                    return binary(a, ge.op == XDC_IR_SLE ? XDC_IR_SLT : XDC_IR_ULT, type, ge.inputs[0], ge.inputs[1], depth);
            } else {
                xdc_ast_expression eq = x, lt = y;
                if (eq.op != XDC_IR_EQ) {
                    eq = y;
                    lt = x;
                }
                if (eq.op == XDC_IR_EQ && (lt.op == XDC_IR_SLT || lt.op == XDC_IR_ULT) &&
                    ((eq.inputs[0] == lt.inputs[0] && eq.inputs[1] == lt.inputs[1]) || (eq.inputs[1] == lt.inputs[0] && eq.inputs[0] == lt.inputs[1])))
                    return binary(a, lt.op == XDC_IR_SLT ? XDC_IR_SLE : XDC_IR_ULE, type, lt.inputs[0], lt.inputs[1], depth);
                /* The same pair with one of them taken on the zero-extended value. */
                if (eq.op == XDC_IR_EQ && lt.op == XDC_IR_ULT && a->expressions[lt.inputs[1]].op == XDC_IR_CONSTANT && a->expressions[eq.inputs[1]].op == XDC_IR_CONSTANT &&
                    a->expressions[lt.inputs[1]].immediate == a->expressions[eq.inputs[1]].immediate) {
                    xdc_ast_id below = lt.inputs[0], same = eq.inputs[0];
                    if (a->expressions[below].op == XDC_IR_ZEXT) below = a->expressions[below].inputs[0];
                    if (a->expressions[same].op == XDC_IR_ZEXT) same = a->expressions[same].inputs[0];
                    if (below == same) return binary(a, XDC_IR_ULE, type, lt.inputs[0], lt.inputs[1], depth);
                }
                /* The same pair where the equality was rewritten against the
                 * value the compared slice was taken from: an x86 compare
                 * sets carry and zero from one subtraction, and `jbe` reads
                 * both, so this is that one comparison. */
                if (eq.op == XDC_IR_EQ && (lt.op == XDC_IR_SLT || lt.op == XDC_IR_ULT) && a->expressions[lt.inputs[1]].op == XDC_IR_CONSTANT &&
                    a->expressions[eq.inputs[1]].op == XDC_IR_CONSTANT) {
                    uint64_t lt_displacement = 0, eq_displacement = 0;
                    xdc_ir_id lt_root = compare_root(a, lt.inputs[0], &lt_displacement, 0);
                    xdc_ir_id eq_root = compare_root(a, eq.inputs[0], &eq_displacement, 0);
                    uint64_t mask = xdc_pc_width_mask(a->expressions[eq.inputs[0]].type.bits);
                    if (lt_root != XDC_IR_NONE && lt_root == eq_root && a->expressions[lt.inputs[0]].type.bits == a->expressions[eq.inputs[0]].type.bits &&
                        ((a->expressions[lt.inputs[1]].immediate + lt_displacement) & mask) == ((a->expressions[eq.inputs[1]].immediate + eq_displacement) & mask))
                        return binary(a, lt.op == XDC_IR_SLT ? XDC_IR_SLE : XDC_IR_ULE, type, lt.inputs[0], lt.inputs[1], depth);
                }
            }
        }
    }
    return ast_raw(a, op, type, inputs, count, immediate, source);
}
typedef struct ast_context {
    xdc_flow *flow;
    uint32_t block, from, to;
    xdc_ast_id *values;
    xdc_ir_id definition;
} ast_context;
static xdc_ast_id value_context(xdc_ast *, xdc_ir_id, unsigned, ast_context *);
/* Identical pure expressions at a join need no assignment. Inspect global
 * facts only: equal expressions under different edge assumptions are not a
 * global identity. Effectful leaves retain their unique source identity and
 * must already be available before the join. Provisional self leaves break
 * recursion, while strict dominance prevents collapsing cyclic phi groups. */
static bool identity_available(xdc_ast *a, xdc_ast_id id, uint32_t join, unsigned depth)
{
    if (!a->identity_work || depth > 512 || id >= a->count) return false;
    --a->identity_work;
    const xdc_ast_expression e = a->expressions[id];
    if (e.op == XDC_AST_LEAF || e.op == XDC_IR_LOAD) {
        if (e.source >= a->graph->node_count) return false;
        uint32_t definition = a->graph->nodes[e.source].block;
        return definition == XDC_IR_NONE || (definition != join && xdc_ir_dominates(a->graph, definition, join));
    }
    for (unsigned i = 0; i < e.input_count; i++)
        if (!identity_available(a, e.inputs[i], join, depth + 1)) return false;
    return true;
}
static xdc_ast_id identical_phi(xdc_ast *a, xdc_ir_id id, unsigned depth)
{
    const xdc_ir_node *node = a->graph->nodes + id;
    if (a->values[id] != XDC_IR_NONE) return a->values[id];
    xdc_ast_id fallback = ast_raw(a, XDC_AST_LEAF, node->type, NULL, 0, 0, id);
    a->values[id] = fallback;
    if (fallback == XDC_IR_NONE || node->block >= a->graph->block_count) return fallback;
    const xdc_ir_block *block = a->graph->blocks + node->block;
    xdc_ast_id common = XDC_IR_NONE;
    for (size_t i = 0; i < node->input_count; i++) {
        if (!a->identity_work) return fallback;
        --a->identity_work;
        if (!(node->block == 0 && i == 0) && !a->graph->blocks[block->predecessors[i - (node->block == 0)]].reachable) continue;
        xdc_ast_id input = value_context(a, node->inputs[i], depth + 1, NULL);
        if (input == XDC_IR_NONE) return input;
        if (common == XDC_IR_NONE) common = input;
        else if (common != input) return fallback;
    }
    if (common != XDC_IR_NONE && identity_available(a, common, node->block, 0)) a->values[id] = common;
    return a->values[id];
}
static bool map_take(xdc_ast *a, ast_context *context)
{
    if (a->map_free) {
        context->values = a->maps[--a->map_free];
        return true;
    }
    if (a->map_count == a->map_room) {
        const size_t room = a->map_room ? a->map_room * 2 : 8;
        void *maps = realloc(a->maps, room * sizeof(*a->maps));
        if (!maps) return false;
        a->maps = maps;
        a->map_room = room;
    }
    context->values = malloc(a->graph->node_count * sizeof(*context->values));
    if (!context->values) return false;
    for (size_t i = 0; i < a->graph->node_count; i++) context->values[i] = XDC_IR_NONE;
    a->map_count++;
    return true;
}
/* Undo the entries set since `mapped` and keep the map for the next user. */
static void map_give(xdc_ast *a, ast_context *context, size_t mapped)
{
    while (a->mapped_count > mapped) context->values[a->mapped[--a->mapped_count]] = XDC_IR_NONE;
    a->maps[a->map_free++] = context->values;
}
static xdc_ast_id contextual(xdc_ast *a, xdc_flow *f, uint32_t block, uint32_t from, uint32_t to, xdc_ir_id id, unsigned depth)
{
    if (!f || f->graph != a->graph || f->error) return ast_error(a, "invalid AST flow context");
    ast_context context = {f, block, from, to, NULL, XDC_IR_NONE};
    const size_t mapped = a->mapped_count;
    if (!map_take(a, &context)) return ast_error(a, "cannot allocate contextual AST value map");
    xdc_ast_id result = value_context(a, id, depth, &context);
    map_give(a, &context, mapped);
    return result;
}
/* SSA replacements can flatten COPY(named) past the marked node. Retain the
 * original dependency path before consulting replacement/constant facts. This
 * fixed point is monotone even across phi cycles, and exhaustion is a refusal. */
static bool materialized_closure(xdc_ast *a)
{
    if (!a->materialized || a->materialized_dependencies) return true;
    const xdc_ir_graph *g = a->graph;
    size_t work = 1000000;
    unsigned char *needed = calloc(g->node_count, 1);
    if (!needed) {
        ast_error(a, "cannot allocate AST materialized dependencies");
        return false;
    }
    for (size_t i = 0; i < g->node_count; i++) needed[i] = !!a->materialized[i];
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            if (!work--) {
                free(needed);
                ast_error(a, "AST materialized dependency limit exceeded");
                return false;
            }
            if (needed[i]) continue;
            const xdc_ir_node *n = g->nodes + i;
            for (size_t j = 0; j < n->input_count; j++) {
                if (!work--) {
                    free(needed);
                    ast_error(a, "AST materialized dependency limit exceeded");
                    return false;
                }
                if (needed[n->inputs[j]]) {
                    needed[i] = 1;
                    changed = true;
                    break;
                }
            }
        }
    }
    a->materialized_dependencies = needed;
    return true;
}
/* Structural identity of two pure SSA values (resolved, bounded depth). */
static bool same_value(const xdc_ir_graph *g, xdc_ir_id x, xdc_ir_id y, unsigned depth)
{
    x = xdc_ir_resolve(g, x);
    y = xdc_ir_resolve(g, y);
    if (x == y) return true;
    if (x >= g->node_count || y >= g->node_count || depth > 6) return false;
    const xdc_ir_node *m = g->nodes + x, *n = g->nodes + y;
    if (m->op != n->op || m->input_count != n->input_count || m->immediate != n->immediate || m->type.bits != n->type.bits || m->type.kind != n->type.kind ||
        m->effects || n->effects || m->op == XDC_IR_PHI || m->op == XDC_IR_LOAD || m->op == XDC_IR_CALL || m->op == XDC_IR_UNDEFINED || m->op == XDC_IR_PARAMETER)
        return false;
    for (size_t i = 0; i < m->input_count; i++)
        if (!same_value(g, m->inputs[i], n->inputs[i], depth + 1)) return false;
    return true;
}
/* Which successor of branch reaches block alone (0/1), else -1. */
static int branch_side(const xdc_ir_graph *g, uint32_t branch, uint32_t block)
{
    const xdc_ir_block *b = g->blocks + branch;
    int side = -1;
    for (unsigned k = 0; k < 2; k++) {
        uint32_t s = b->successors[k];
        /* A block the other side enters as well is on neither. */
        bool via = g->blocks[s].predecessor_count == 1 && (s == block || xdc_ir_dominates(g, s, block));
        if (via) {
            if (side >= 0) return -1;
            side = (int)k;
        }
    }
    return side;
}
/* Conditional execution: a two-way phi joined after a branch on c, read in a
 * block that a later branch on the same condition guards, is the input of the
 * matching arm (Ghidra collapses such repeated predicates). */
static xdc_ir_id correlated_phi_input(const xdc_ast *a, uint32_t block, xdc_ir_id id)
{
    const xdc_ir_graph *g = a->graph;
    const xdc_ir_node *phi = g->nodes + id;
    uint32_t join = phi->block;
    if (join == XDC_IR_NONE || join >= g->block_count) return XDC_IR_NONE;
    const xdc_ir_block *j = g->blocks + join;
    if (j->predecessor_count != 2 || phi->input_count != 2u + (join == 0)) return XDC_IR_NONE;
    uint32_t decider = j->immediate_dominator;
    if (decider == XDC_IR_NONE || decider >= g->block_count) return XDC_IR_NONE;
    const xdc_ir_block *d = g->blocks + decider;
    if (d->terminator != XDC_IR_BRANCH || d->successor_count != 2 || d->condition == XDC_IR_NONE) return XDC_IR_NONE;
    int sides[2];
    for (unsigned k = 0; k < 2; k++) {
        uint32_t pred = j->predecessors[k];
        if (pred == decider) sides[k] = d->successors[0] == join ? 0 : d->successors[1] == join ? 1 : -1;
        else sides[k] = branch_side(g, decider, pred);
        if (sides[k] < 0) return XDC_IR_NONE;
    }
    if (sides[0] == sides[1]) return XDC_IR_NONE;
    /* A later branch on the same condition, after the join, guarding block. */
    for (uint32_t at = block, steps = 0; steps < 512 && at != XDC_IR_NONE && at < g->block_count; steps++) {
        uint32_t up = g->blocks[at].immediate_dominator;
        if (up == XDC_IR_NONE || up >= g->block_count || up == at) break;
        if (!xdc_ir_dominates(g, join, up)) break;
        const xdc_ir_block *guard = g->blocks + up;
        if (guard->terminator == XDC_IR_BRANCH && guard->successor_count == 2 && guard->condition != XDC_IR_NONE && same_value(g, guard->condition, d->condition, 0)) {
            int side = branch_side(g, up, block);
            if (side >= 0) return phi->inputs[(sides[0] == side ? 0 : 1) + (join == 0)];
        }
        at = up;
    }
    return XDC_IR_NONE;
}
/* The one value a BYTE_JOIN reverses the bytes of, or XDC_IR_NONE. */
static xdc_ir_id byte_swap_source(const xdc_ast *a, const xdc_ir_node *node)
{
    if (!a->byte_swaps || node->type.kind != XDC_IR_INTEGER || (node->type.bits != 16 && node->type.bits != 32) || node->input_count != node->type.bits / 8)
        return XDC_IR_NONE;
    for (unsigned i = 0; i < node->input_count; i++)
        if (node->inputs[i] != node->inputs[0] || ((node->immediate >> (i * 3)) & 7) != node->input_count - 1 - i) return XDC_IR_NONE;
    const xdc_ir_node *source = a->graph->nodes + xdc_ir_resolve(a->graph, node->inputs[0]);
    return source->type.kind == XDC_IR_INTEGER && source->type.bits == node->type.bits ? node->inputs[0] : XDC_IR_NONE;
}
static xdc_ast_id value_keep(xdc_ast *a, ast_context *context, xdc_ir_id id, xdc_ast_id value)
{
    if (!context) return a->values[id] = value;
    if (value == XDC_IR_NONE) return value;
    if (a->mapped_count == a->mapped_room) {
        const size_t room = a->mapped_room ? a->mapped_room * 2 : 256;
        void *mapped = realloc(a->mapped, room * sizeof(*a->mapped));
        if (!mapped) return ast_error(a, "cannot allocate contextual AST value map");
        a->mapped = mapped;
        a->mapped_room = room;
    }
    a->mapped[a->mapped_count++] = id;
    return context->values[id] = value;
}
/* A 64-bit addition carried out as ADD and ADC on two halves. Require
 * the carry of the exact low words and the matching high words before AST
 * truncation can distribute over a remainder. */
static const xdc_ir_node *sum_input(const xdc_ir_graph *g, const xdc_ir_node *n, unsigned index)
{
    return g->nodes + xdc_ir_resolve(g, n->inputs[index]);
}
static bool full_sum(const xdc_ir_graph *g, const xdc_ir_node *n, xdc_ir_id operands[2])
{
    if (n->type.bits != 64 || n->immediate != 32 || n->type.kind != XDC_IR_INTEGER) return false;
    const xdc_ir_node *low = sum_input(g, n, 0), *high = sum_input(g, n, 1);
    if (low->op != XDC_IR_ZEXT || high->op != XDC_IR_ADD || high->type.bits != 32) return false;
    low = sum_input(g, low, 0);
    const xdc_ir_node *upper = sum_input(g, high, 0), *carry = sum_input(g, high, 1);
    if (low->op != XDC_IR_ADD || low->type.bits != 32 || upper->op != XDC_IR_ADD || carry->op != XDC_IR_ZEXT) return false;
    carry = sum_input(g, carry, 0);
    if (carry->op != XDC_IR_ADD_CARRY) return false;
    for (unsigned i = 0; i < 2; i++) {
        const xdc_ir_node *lo = sum_input(g, low, i), *hi = sum_input(g, upper, i);
        if (lo != sum_input(g, carry, i) || lo->op != XDC_IR_TRUNC || hi->op != XDC_IR_TRUNC) return false;
        const xdc_ir_node *shift = sum_input(g, hi, 0);
        if (shift->op != XDC_IR_LSHR || shift->type.bits != 64 || sum_input(g, shift, 0) != sum_input(g, lo, 0)) return false;
        const xdc_ir_node *amount = sum_input(g, shift, 1);
        if (amount->op != XDC_IR_CONSTANT || amount->immediate != 32) return false;
        operands[i] = xdc_ir_resolve(g, lo->inputs[0]);
        if (g->nodes[operands[i]].type.kind != XDC_IR_INTEGER) return false;
    }
    return true;
}
static xdc_ast_id value_context(xdc_ast *a, xdc_ir_id id, unsigned depth, ast_context *context)
{
    if (a->error) return XDC_IR_NONE;
    if (depth > 512) return ast_error(a, "AST value depth exceeded");
    if (id >= a->graph->node_count) return ast_error(a, "invalid SSA value identity");
    if (!materialized_closure(a)) return XDC_IR_NONE;
    bool defining = context && depth == 0 && context->definition == id;
    bool preserve = a->materialized_dependencies && a->materialized_dependencies[id];
    if (defining) {
        preserve = false;
        const xdc_ir_node *root = a->graph->nodes + id;
        for (size_t i = 0; a->materialized_dependencies && i < root->input_count; i++)
            if (a->materialized_dependencies[root->inputs[i]]) preserve = true;
    }
    if (!defining && a->materialized && a->materialized[id]) {
        /* Conditional constants: a branch equality on an immutable incoming
         * parameter fixes its value in every block dominated by that edge. */
        const xdc_ir_node *leaf = a->graph->nodes + id;
        xdc_pc_bitvector facts;
        if (context && leaf->op == XDC_IR_PARAMETER && leaf->facts_reached && !xdc_pc_bits_constant(leaf->facts) &&
            (leaf->type.kind == XDC_IR_INTEGER || leaf->type.kind == XDC_IR_POINTER)) {
            bool ok = context->from == XDC_IR_NONE ? xdc_flow_facts(context->flow, context->block, id, &facts)
                                                   : xdc_flow_edge_facts(context->flow, context->from, context->to, id, &facts);
            if (!ok) return ast_error(a, context->flow->error ? context->flow->error : "AST flow facts unavailable");
            if (xdc_pc_bits_constant(facts)) return literal(a, leaf->type, facts.value);
        }
        return ast_raw(a, XDC_AST_LEAF, a->graph->nodes[id].type, NULL, 0, 0, id);
    }
    if (!defining && !preserve) id = xdc_ir_resolve(a->graph, id);
    else if (!defining && a->materialized && a->graph->nodes[id].op == XDC_IR_PHI) {
        /* A web of PHIs whose only outside input is one materialized value
         * (a loop-invariant carried around the loop) is that value. An
         * undefined input (a register not yet written on that path) may hold
         * any value, so choosing the materialized one refines it. */
        xdc_ir_id stack[64], seen[64], only = XDC_IR_NONE;
        size_t top = 0, count = 0;
        bool single = true;
        stack[top++] = id;
        seen[count++] = id;
        while (single && top) {
            const xdc_ir_node *phi = a->graph->nodes + stack[--top];
            for (size_t i = 0; single && i < phi->input_count; i++) {
                xdc_ir_id in = phi->inputs[i];
                while (in < a->graph->node_count && a->graph->nodes[in].op == XDC_IR_COPY && a->graph->nodes[in].input_count == 1 && !a->materialized[in])
                    in = a->graph->nodes[in].inputs[0];
                if (in >= a->graph->node_count) {
                    single = false;
                    break;
                }
                if (a->graph->nodes[in].op == XDC_IR_UNDEFINED) continue;
                if (a->materialized[in]) {
                    if (only != XDC_IR_NONE && only != in) single = false;
                    only = in;
                    continue;
                }
                if (a->graph->nodes[in].op != XDC_IR_PHI) {
                    single = false;
                    break;
                }
                bool known = false;
                for (size_t k = 0; k < count; k++)
                    if (seen[k] == in) known = true;
                if (known) continue;
                if (count == 64) {
                    single = false;
                    break;
                }
                seen[count++] = in;
                stack[top++] = in;
            }
        }
        if (single && only != XDC_IR_NONE) return ast_raw(a, XDC_AST_LEAF, a->graph->nodes[only].type, NULL, 0, 0, only);
    }
    if (id == XDC_IR_NONE) return ast_error(a, "invalid SSA value identity");
    if (!defining && a->materialized && a->materialized[id]) return ast_raw(a, XDC_AST_LEAF, a->graph->nodes[id].type, NULL, 0, 0, id);
    if (!defining && a->phi_rereads && a->phi_rereads[id] != XDC_IR_NONE && a->graph->nodes[id].op == XDC_IR_PHI)
        return value_context(a, a->phi_rereads[id], depth + 1, context);
    const xdc_ast_id *cache = context ? context->values : a->values;
    if (cache[id] != XDC_IR_NONE) return cache[id];
    const xdc_ir_node *node = a->graph->nodes + id;
    xdc_pc_bitvector facts = node->facts;
    if (context) {
        bool ok = context->from == XDC_IR_NONE ? xdc_flow_facts(context->flow, context->block, id, &facts)
                                               : xdc_flow_edge_facts(context->flow, context->from, context->to, id, &facts);
        if (!ok) return ast_error(a, context->flow->error ? context->flow->error : "AST flow facts unavailable");
    }
    if (!preserve && node->facts_reached && xdc_pc_bits_constant(facts)) return value_keep(a, context, id, literal(a, node->type, facts.value));
    if (node->op == XDC_IR_PHI && node->type.kind != XDC_IR_MEMORY) {
        xdc_ast_id identity = identical_phi(a, id, depth);
        if (identity == XDC_IR_NONE) return identity;
        const xdc_ast_expression *e = a->expressions + identity;
        if (e->op != XDC_AST_LEAF || e->source != id) return value_keep(a, context, id, identity);
    }
    if (context && context->from == XDC_IR_NONE && node->op == XDC_IR_PHI && node->type.kind != XDC_IR_MEMORY && !preserve && node->block != context->block) {
        xdc_ir_id chosen = correlated_phi_input(a, context->block, id);
        if (chosen != XDC_IR_NONE) return value_keep(a, context, id, value_context(a, chosen, depth + 1, context));
    }
    if (context && node->op == XDC_IR_PHI && (node->block == context->block || xdc_ir_dominates(a->graph, node->block, context->block))) {
        xdc_flow_select select;
        /* Only the PHI expansion has fixed inputs: its branch and its
         * two predecessor edges. Ordinary values and the checks above
         * must still see the requesting context. The flow facts, like
         * a->values, belong to the immutable graph for this AST. */
        if (!a->select_depth) a->select_work = 0;
        if (a->select_values && a->select_values[id] != XDC_IR_NONE)
            return value_keep(a, context, id, a->select_values[id]);
        if (a->select_work < 512 && xdc_flow_phi_select(context->flow, id, &select)) {
            if (!a->select_values) {
                a->select_values = malloc(a->graph->node_count * sizeof(*a->select_values));
                if (!a->select_values) return ast_error(a, "cannot allocate conditional value map");
                for (size_t i = 0; i < a->graph->node_count; ++i) a->select_values[i] = XDC_IR_NONE;
            }
            ++a->select_work;
            ++a->select_depth;
            xdc_ast_id args[] = {contextual(a, context->flow, select.branch, XDC_IR_NONE, XDC_IR_NONE, select.condition, depth + 1),
                                 contextual(a, context->flow, select.true_predecessor, select.true_predecessor, select.join, select.when_true, depth + 1),
                                 contextual(a, context->flow, select.false_predecessor, select.false_predecessor, select.join, select.when_false, depth + 1)};
            --a->select_depth;
            xdc_ast_id selected = make(a, XDC_IR_SELECT, node->type, args, 3, 0, id, depth + 1);
            if (selected != XDC_IR_NONE && args[1] != args[2] && a->preserve_scalar_phis && !boolean_encoding(a, selected, 0))
                selected = ast_raw(a, XDC_AST_LEAF, node->type, NULL, 0, 0, id);
            /* At the work cap a nested PHI may have fallen back to a
             * leaf. Give the next root its own full budget in that case. */
            if (selected != XDC_IR_NONE && a->select_work < 512) a->select_values[id] = selected;
            return value_keep(a, context, id, selected);
        }
        if (context->flow->error) return ast_error(a, context->flow->error);
    }
    if (node->op == XDC_IR_UNDEFINED || node->op == XDC_IR_PARAMETER || node->op == XDC_IR_PHI || node->op == XDC_IR_STACK_ADDRESS || node->op == XDC_IR_SEGMENT_BASE || node->op == XDC_IR_RETURN_ADDRESS ||
        node->op == XDC_IR_CALL || xdc_ir_is_fp_operation(node->op) || node->type.kind == XDC_IR_MEMORY)
        return value_keep(a, context, id, ast_raw(a, XDC_AST_LEAF, node->type, NULL, 0, 0, id));
    /* The two 16-bit variables of a dword register may still hold the
     * exact slices of one write. Never do this after a partial update. */
    if (!preserve && a->graph->address16 && node->op == XDC_IR_INSERT && node->type.bits == 32 && node->immediate == 16) {
        const xdc_ir_node *low = sum_input(a->graph, node, 0), *high = sum_input(a->graph, node, 1);
        if (low->op == XDC_IR_ZEXT && high->op == XDC_IR_EXTRACT && high->type.bits == 16 && high->immediate == 16) {
            low = sum_input(a->graph, low, 0);
            const xdc_ir_id whole = xdc_ir_resolve(a->graph, high->inputs[0]);
            if (low->op == XDC_IR_TRUNC && low->type.bits == 16 && xdc_ir_resolve(a->graph, low->inputs[0]) == whole &&
                same_type(node->type, a->graph->nodes[whole].type))
                return value_keep(a, context, id, value_context(a, whole, depth + 1, context));
        }
    }
    xdc_ir_id operands[2];
    if (!preserve && node->op == XDC_IR_INSERT && full_sum(a->graph, node, operands)) {
        xdc_ast_id parts[] = {value_context(a, operands[0], depth + 1, context), value_context(a, operands[1], depth + 1, context)};
        if (parts[0] == XDC_IR_NONE || parts[1] == XDC_IR_NONE) return XDC_IR_NONE;
        return value_keep(a, context, id, make(a, XDC_IR_ADD, node->type, parts, 2, 0, id, depth + 1));
    }
    if (node->op == XDC_IR_BYTE_JOIN && byte_swap_source(a, node) != XDC_IR_NONE) {
        xdc_ast_id source = value_context(a, byte_swap_source(a, node), depth + 1, context);
        if (source == XDC_IR_NONE) return value_keep(a, context, id, source);
        return value_keep(a, context, id, ast_raw(a, XDC_AST_BYTESWAP, projection_type(node->type.bits), &source, 1, 0, id));
    }
    if (node->op == XDC_IR_BYTE_JOIN) {
        xdc_ast_id result = literal(a, projection_type(node->type.bits), 0);
        for (unsigned at = 0; at < node->input_count;) {
            unsigned byte = (unsigned)((node->immediate >> (at * 3)) & 7), count = 1;
            while (at + count < node->input_count && node->inputs[at + count] == node->inputs[at] && ((node->immediate >> ((at + count) * 3)) & 7) == byte + count)
                count++;
            xdc_ast_id source = value_context(a, node->inputs[at], depth + 1, context);
            xdc_ast_id part = projection_piece(a, source, byte * 8, count * 8, at * 8, node->type.bits, depth + 1);
            result = projection_binary(a, XDC_IR_OR, node->type.bits, result, part, depth + 1);
            at += count;
        }
        return value_keep(a, context, id, result);
    }
    unsigned count = (unsigned)node->input_count;
    xdc_ast_id args[XDC_AST_MAX_INPUTS];
    if (node->op == XDC_IR_LOAD) {
        count = 1;
        args[0] = value_context(a, node->inputs[1], depth + 1, context);
    } else {
        if (count > XDC_AST_MAX_INPUTS) return ast_error(a, "unsupported AST operation arity");
        for (unsigned i = 0; i < count; i++) args[i] = value_context(a, node->inputs[i], depth + 1, context);
    }
    xdc_ir_type node_type = node->type;
    if (node->op == XDC_IR_LOAD && a->load_types && a->load_types[id].bits == node_type.bits && a->load_types[id].kind == node_type.kind) node_type = a->load_types[id];
    return value_keep(a, context, id, make(a, node->op, node_type, args, count, node->immediate, id, depth + 1));
}
xdc_ast_id xdc_ast_value(xdc_ast *a, xdc_ir_id id)
{
    return value_context(a, id, 0, NULL);
}
xdc_ast_id xdc_ast_value_at(xdc_ast *a, xdc_flow *f, uint32_t block, xdc_ir_id id)
{
    return contextual(a, f, block, XDC_IR_NONE, XDC_IR_NONE, id, 0);
}
xdc_ast_id xdc_ast_definition_at(xdc_ast *a, xdc_flow *f, uint32_t block, xdc_ir_id id)
{
    if (!a || !f || f->graph != a->graph || f->error || id >= a->graph->node_count) return a ? ast_error(a, "invalid AST definition context") : XDC_IR_NONE;
    ast_context context = {f, block, XDC_IR_NONE, XDC_IR_NONE, NULL, id};
    const size_t mapped = a->mapped_count;
    if (!map_take(a, &context)) return ast_error(a, "cannot allocate AST definition map");
    xdc_ast_id result = value_context(a, id, 0, &context);
    map_give(a, &context, mapped);
    return result;
}
xdc_ast_id xdc_ast_value_on_edge(xdc_ast *a, xdc_flow *f, uint32_t from, uint32_t to, xdc_ir_id id)
{
    return contextual(a, f, from, from, to, id, 0);
}
/* A selected edge is an environment for PHIs, not an identity of the
 * original graph. Keep this cache independent from global/contextual values
 * and inspect original input identities before any all-path replacement. */
typedef struct ast_linear_path {
    xdc_ast *ast;
    const uint32_t *path;
    size_t count, work;
    uint32_t *position;
    xdc_ir_id *selected;
    unsigned char *visited;
    xdc_ast_id *values;
} ast_linear_path;
static bool path_step(ast_linear_path *p)
{
    if (!p->work) return false;
    --p->work;
    return true;
}
static bool path_effect(const xdc_ir_node *n)
{
    return n->effects || n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_CALL || xdc_ir_is_fp_operation(n->op) || n->op == XDC_IR_MEMORY_CLOBBER ||
           n->op == XDC_IR_FP_STATE_AFTER || n->op == XDC_IR_FP_STATE_CLOBBER;
}
static bool path_available(ast_linear_path *p, const xdc_ir_node *n, size_t at)
{
    if (n->block == XDC_IR_NONE) return true;
    if (n->block >= p->ast->graph->block_count) return false;
    uint32_t position = p->position[n->block];
    return position != XDC_IR_NONE ? position <= at : xdc_ir_dominates(p->ast->graph, n->block, p->path[0]);
}
/* Validate even dependencies hidden by constant facts. This query must never
 * turn an event into an apparently pure cloned expression; a materialized
 * value stays its variable.
 * Undefined provenance inputs are not numeric dependencies and stay leaves. */
static bool path_dependency(ast_linear_path *p, xdc_ir_id id, size_t at, unsigned depth)
{
    const xdc_ir_graph *g = p->ast->graph;
    if (!path_step(p) || depth > 512 || id >= g->node_count) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (!path_available(p, n, at) || !n->type.bits || n->type.kind == XDC_IR_MEMORY) return false;
    /* A materialized value is read as its variable, never re-evaluated. */
    if (p->ast->materialized && p->ast->materialized[id]) return true;
    if (path_effect(n)) return false;
    if (p->visited[id]) return p->visited[id] == 2;
    p->visited[id] = 1;
    if (n->op == XDC_IR_PHI) {
        uint32_t position = n->block == XDC_IR_NONE ? XDC_IR_NONE : p->position[n->block];
        if (position != XDC_IR_NONE && position) {
            if (p->selected[id] == XDC_IR_NONE || !path_dependency(p, p->selected[id], position - 1, depth + 1)) return false;
        } else {
            /* Trivial entry/dominating PHIs may already resolve to their
             * single incoming value. Follow only that global identity, still
             * validating its dependencies; a nontrivial PHI remains a leaf. */
            xdc_ir_id resolved = xdc_ir_resolve(g, id);
            if (resolved == XDC_IR_NONE || (resolved != id && !path_dependency(p, resolved, 0, depth + 1))) return false;
        }
    } else if (n->op != XDC_IR_UNDEFINED && n->op != XDC_IR_PARAMETER && n->op != XDC_IR_CONSTANT && n->op != XDC_IR_STACK_ADDRESS && n->op != XDC_IR_SEGMENT_BASE && n->op != XDC_IR_RETURN_ADDRESS) {
        size_t next = n->block != XDC_IR_NONE && p->position[n->block] != XDC_IR_NONE ? p->position[n->block] : 0;
        for (size_t i = 0; i < n->input_count; i++)
            if (!path_dependency(p, n->inputs[i], next, depth + 1)) return false;
    }
    p->visited[id] = 2;
    return true;
}
static xdc_ast_id path_value(ast_linear_path *p, xdc_ir_id id, unsigned depth)
{
    if (!path_step(p) || depth > 512) return XDC_IR_NONE;
    xdc_ast *a = p->ast;
    const xdc_ir_node *n = a->graph->nodes + id;
    if (p->values[id] != XDC_IR_NONE) return p->values[id];
    if (a->materialized && a->materialized[id]) return p->values[id] = ast_raw(a, XDC_AST_LEAF, n->type, NULL, 0, 0, id);
    if (p->selected[id] != XDC_IR_NONE) return p->values[id] = path_value(p, p->selected[id], depth + 1);
    if (n->op == XDC_IR_PHI) {
        xdc_ir_id resolved = xdc_ir_resolve(a->graph, id);
        if (resolved != id) return p->values[id] = path_value(p, resolved, depth + 1);
    }
    /* Only facts valid on every incoming path can bypass pure construction. */
    if (n->facts_reached && xdc_pc_bits_constant(n->facts)) return p->values[id] = literal(a, n->type, n->facts.value);
    if (n->op == XDC_IR_UNDEFINED || n->op == XDC_IR_PARAMETER || n->op == XDC_IR_PHI || n->op == XDC_IR_STACK_ADDRESS || n->op == XDC_IR_SEGMENT_BASE || n->op == XDC_IR_RETURN_ADDRESS)
        return p->values[id] = ast_raw(a, XDC_AST_LEAF, n->type, NULL, 0, 0, id);
    if (n->op == XDC_IR_BYTE_JOIN && byte_swap_source(a, n) != XDC_IR_NONE) {
        xdc_ast_id source = path_value(p, byte_swap_source(a, n), depth + 1);
        if (source == XDC_IR_NONE) return source;
        return p->values[id] = ast_raw(a, XDC_AST_BYTESWAP, projection_type(n->type.bits), &source, 1, 0, id);
    }
    if (n->op == XDC_IR_BYTE_JOIN) {
        xdc_ast_id result = literal(a, projection_type(n->type.bits), 0);
        for (unsigned at = 0; at < n->input_count;) {
            unsigned byte = (unsigned)((n->immediate >> (at * 3)) & 7), count = 1;
            while (at + count < n->input_count && n->inputs[at + count] == n->inputs[at] && ((n->immediate >> ((at + count) * 3)) & 7) == byte + count) count++;
            xdc_ast_id source = path_value(p, n->inputs[at], depth + 1);
            if (source == XDC_IR_NONE) return source;
            xdc_ast_id part = projection_piece(a, source, byte * 8, count * 8, at * 8, n->type.bits, depth + 1);
            result = projection_binary(a, XDC_IR_OR, n->type.bits, result, part, depth + 1);
            at += count;
        }
        return p->values[id] = result;
    }
    if (n->input_count > XDC_AST_MAX_INPUTS) return XDC_IR_NONE;
    xdc_ast_id args[XDC_AST_MAX_INPUTS];
    for (unsigned i = 0; i < n->input_count; i++) {
        args[i] = path_value(p, n->inputs[i], depth + 1);
        if (args[i] == XDC_IR_NONE) return XDC_IR_NONE;
    }
    return p->values[id] = make(a, n->op, n->type, args, (unsigned)n->input_count, n->immediate, id, depth + 1);
}
xdc_ast_id xdc_ast_value_on_linear_path(xdc_ast *a, xdc_flow *flow, uint32_t root, const uint32_t *path, size_t count, xdc_ir_id value, size_t work_limit)
{
    if (!a || a->error || !flow || flow->error || flow->graph != a->graph || !path || count < 2) return XDC_IR_NONE;
    const xdc_ir_graph *g = a->graph;
    if (!g || !g->finalized || g->error || root >= g->block_count || value >= g->node_count || count > g->block_count) return XDC_IR_NONE;
    ast_linear_path p = {a, path, count, work_limit ? work_limit : 100000, NULL, NULL, NULL, NULL};
    /* Initializing and scanning the context are bounded too, before allocation. */
    if (g->node_count > p.work || g->block_count > p.work - g->node_count) return XDC_IR_NONE;
    if (!materialized_closure(a)) return XDC_IR_NONE;
    if (g->node_count > SIZE_MAX / sizeof(*p.values) || g->block_count > SIZE_MAX / sizeof(*p.position)) return XDC_IR_NONE;
    p.position = malloc(g->block_count * sizeof(*p.position));
    p.selected = malloc(g->node_count * sizeof(*p.selected));
    p.visited = calloc(g->node_count, 1);
    p.values = malloc(g->node_count * sizeof(*p.values));
    xdc_ast_id result = XDC_IR_NONE;
    if (!p.position || !p.selected || !p.visited || !p.values) {
        ast_error(a, "cannot allocate linear-path AST context");
        goto done;
    }
    for (size_t i = 0; i < g->block_count; i++) {
        if (!path_step(&p)) goto done;
        p.position[i] = XDC_IR_NONE;
    }
    for (size_t i = 0; i < g->node_count; i++) {
        if (!path_step(&p)) goto done;
        p.selected[i] = p.values[i] = XDC_IR_NONE;
    }
    for (size_t i = 0; i < count; i++) {
        if (!path_step(&p) || path[i] >= g->block_count || p.position[path[i]] != XDC_IR_NONE || !g->blocks[path[i]].reachable ||
            (!i && !xdc_ir_dominates(g, root, path[i])))
            goto done;
        /* Later path blocks need no dominance: an on-path value is selected by
         * position, and every off-path value must dominate the root. */
        const xdc_ir_block *b = g->blocks + path[i];
        p.position[path[i]] = (uint32_t)i;
        if (i) {
            const xdc_ir_block *before = g->blocks + path[i - 1];
            bool edge = false;
            for (unsigned j = 0; j < before->successor_count; j++)
                if (before->successors[j] == path[i]) edge = true;
            if (!edge) goto done;
        }
        if (i && i + 1 < count && (b->terminator != XDC_IR_JUMP || b->successor_count != 1 || b->successors[0] != path[i + 1])) goto done;
        if (i + 1 == count && (b->terminator != XDC_IR_RETURN || b->successor_count)) goto done;
    }
    for (size_t id = 0; id < g->node_count; id++) {
        if (!path_step(&p)) goto done;
        const xdc_ir_node *n = g->nodes + id;
        if (n->block == XDC_IR_NONE) continue;
        if (n->block >= g->block_count) goto done;
        uint32_t position = p.position[n->block];
        if (position == XDC_IR_NONE || !position) continue;
        if (path_effect(n) || (a->materialized && a->materialized[id])) goto done;
        if (n->op == XDC_IR_PHI && n->type.kind != XDC_IR_MEMORY) {
            const xdc_ir_block *b = g->blocks + n->block;
            size_t selected = SIZE_MAX;
            if (n->input_count != b->predecessor_count + (n->block == 0)) goto done;
            for (size_t j = 0; j < b->predecessor_count; j++) {
                if (!path_step(&p)) goto done;
                if (b->predecessors[j] == path[position - 1]) {
                    if (selected != SIZE_MAX) goto done;
                    selected = j + (n->block == 0);
                }
            }
            if (selected == SIZE_MAX) goto done;
            p.selected[id] = n->inputs[selected];
        }
    }
    if (path_dependency(&p, value, count - 1, 0)) result = path_value(&p, value, 0);
done:
    free(p.position);
    free(p.selected);
    free(p.visited);
    free(p.values);
    return result;
}
xdc_ast_id xdc_ast_not(xdc_ast *a, xdc_ast_id id)
{
    return negate(a, id, 0);
}
static xdc_ast_id normalize(xdc_ast *a, xdc_ast_id id, unsigned depth)
{
    if (a->error) return XDC_IR_NONE;
    if (id >= a->count || depth > 512) return ast_error(a, "AST condition normalization limit");
    xdc_ast_expression e = a->expressions[id];
    if (e.input_count > XDC_AST_MAX_INPUTS || (e.op == XDC_IR_SELECT && e.input_count != 3) ||
        ((e.op == XDC_IR_SLE || e.op == XDC_IR_ULE) && e.input_count != 2)) return ast_error(a, "AST condition arity");
    xdc_ast_id args[XDC_AST_MAX_INPUTS] = {XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE};
    for (unsigned i = 0; i < e.input_count; i++) args[i] = normalize(a, e.inputs[i], depth + 1);
    if (a->error) return XDC_IR_NONE;
    if (e.op == XDC_IR_SELECT && e.type.bits == 1) {
        if (constant(a, args[2], 0)) return binary(a, XDC_IR_AND, e.type, args[0], args[1], depth);
        if (constant(a, args[1], 0)) return binary(a, XDC_IR_AND, e.type, negate(a, args[0], depth + 1), args[2], depth);
        if (constant(a, args[2], 1)) return binary(a, XDC_IR_OR, e.type, negate(a, args[0], depth + 1), args[1], depth);
        if (constant(a, args[1], 1)) return binary(a, XDC_IR_OR, e.type, args[0], args[2], depth);
    }
    if ((e.op == XDC_IR_SLE || e.op == XDC_IR_ULE) && a->expressions[args[1]].op == XDC_IR_CONSTANT) {
        xdc_ast_expression c = a->expressions[args[1]];
        uint64_t maximum = e.op == XDC_IR_SLE ? (UINT64_C(1) << (c.type.bits - 1)) - 1 : xdc_pc_width_mask(c.type.bits);
        if (c.immediate != maximum) {
            xdc_ast_id next = literal(a, c.type, c.immediate + 1);
            return binary(a, e.op == XDC_IR_SLE ? XDC_IR_SLT : XDC_IR_ULT, e.type, args[0], next, depth);
        }
    }
    if (!e.input_count) return id;
    if (e.op == XDC_AST_NOT) return negate(a, args[0], depth + 1);
    return make(a, e.op, e.type, args, e.input_count, e.immediate, e.source, depth + 1);
}
xdc_ast_id xdc_ast_condition(xdc_ast *a, xdc_ir_id id, bool invert)
{
    xdc_ast_id expression = value_context(a, id, 0, NULL);
    if (expression == XDC_IR_NONE) return expression;
    if (invert) expression = negate(a, expression, 0);
    return expression == XDC_IR_NONE ? expression : normalize(a, expression, 0);
}
xdc_ast_id xdc_ast_condition_at(xdc_ast *a, xdc_flow *f, uint32_t block, xdc_ir_id id, bool invert)
{
    xdc_ast_id expression = xdc_ast_value_at(a, f, block, id);
    if (expression == XDC_IR_NONE) return expression;
    if (invert) expression = negate(a, expression, 0);
    return expression == XDC_IR_NONE ? expression : normalize(a, expression, 0);
}

/* Global interval of a few intrinsic scalar operations. These bounds are
 * independent of the contents/definedness of unknown input bits. Callers
 * must separately prove the original SSA selector and its dependencies. */
static bool unsigned_range(const xdc_ast *a, xdc_ast_id id, uint64_t *minimum, uint64_t *maximum, size_t *work, unsigned depth)
{
    if (!*work || depth > 64 || id >= a->count) return false;
    --*work;
    const xdc_ast_expression e = a->expressions[id];
    if (e.type.kind != XDC_IR_INTEGER || !e.type.bits || e.type.bits > 64) return false;
    uint64_t mask = xdc_pc_width_mask(e.type.bits), low, high;
    if (e.op == XDC_IR_CONSTANT) {
        *minimum = *maximum = e.immediate & mask;
        return true;
    }
    if ((e.op == XDC_AST_UREM || e.op == XDC_AST_UDIV) && e.input_count == 2) {
        const xdc_ast_expression *d = a->expressions + e.inputs[1];
        if (d->op != XDC_IR_CONSTANT || !d->immediate || d->immediate > mask) return false;
        *minimum = 0;
        *maximum = e.op == XDC_AST_UREM ? d->immediate - 1 : mask / d->immediate;
        return true;
    }
    if (e.op == XDC_IR_AND && e.input_count == 2)
        for (unsigned i = 0; i < 2; i++) {
            const xdc_ast_expression *number = a->expressions + e.inputs[i];
            if (number->op == XDC_IR_CONSTANT) {
                *minimum = 0;
                *maximum = number->immediate & mask;
                return true;
            }
        }
    if (e.input_count == 1 && (e.op == XDC_IR_ZEXT || e.op == XDC_IR_TRUNC || e.op == XDC_IR_COPY)) {
        if (!unsigned_range(a, e.inputs[0], &low, &high, work, depth + 1)) return false;
        if (high > mask) {
            low = 0;
            high = mask;
        }
        *minimum = low;
        *maximum = high;
        return true;
    }
    if (e.op == XDC_IR_SELECT && e.input_count == 3) {
        uint64_t l2, h2;
        if (!unsigned_range(a, e.inputs[1], &low, &high, work, depth + 1) || !unsigned_range(a, e.inputs[2], &l2, &h2, work, depth + 1)) return false;
        *minimum = low < l2 ? low : l2;
        *maximum = high > h2 ? high : h2;
        return true;
    }
    /* A preserved SSA leaf (for example a phi of masked values) keeps its
     * all-path known bits: unknown or undefined bits may take either value. */
    if (e.op == XDC_AST_LEAF && e.source < a->graph->node_count) {
        const xdc_ir_node *n = a->graph->nodes + e.source;
        if (!n->facts_reached || n->type.bits != e.type.bits || n->facts.width != e.type.bits) return false;
        *minimum = n->facts.value & n->facts.known & mask;
        *maximum = (n->facts.value | ~n->facts.known) & mask;
        return *maximum != mask;
    }
    return false;
}
bool xdc_ast_unsigned_range(const xdc_ast *a, xdc_ast_id id, uint64_t *minimum, uint64_t *maximum, size_t work_limit)
{
    uint64_t low, high;
    size_t work = work_limit ? work_limit : 100000;
    if (!a || a->error || !minimum || !maximum || !unsigned_range(a, id, &low, &high, &work, 0)) return false;
    *minimum = low;
    *maximum = high;
    return true;
}
