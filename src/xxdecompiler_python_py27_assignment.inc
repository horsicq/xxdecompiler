/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Release-local assignment targets. Pending leaves are stack identities, never
 * expressions. The ordinary expression walker evaluates each target address;
 * only its matching store may consume a leaf. No instruction is transformed. */
enum { V_TARGET27 = 400 };
struct p27_assignment {
    p27_value *left, *right;
    size_t base, pending, start, begin, width;
    bool advanced;
};
static bool assign_fail(p27_source *s, size_t index, size_t pc, const char *why)
{
    char message[240]; snprintf(message, sizeof(message), "2.7 assignment: %s", why);
    reason(s, index, pc, message); return false;
}
/* The existing protected walker does not reproduce the compiler's residual
 * stack history across multiple WITH_CLEANUP suites. Do not let a newly
 * printable target borrow a lowered, hand-built co_stacksize from that
 * approximation. Existing simple target protocols retain their own gate. */
static bool assign_with_history(p27_source *s, size_t index, size_t pc)
{
    unsigned shape = p27_manager_shape(s, index);
    if (shape == 4) return false;
    if (shape == 3) return assign_fail(s, index, pc, "nonlinear with compiler stack history is not proven");
    return true;
}
static size_t assign_store_inputs(uint32_t id)
{
    if (id == OP(STORE_FAST) || id == OP(STORE_NAME) || id == OP(STORE_GLOBAL) || id == OP(STORE_DEREF)) return 1;
    if (id == OP(STORE_ATTR)) return 2;
    if (id == OP(STORE_SUBSCR)) return 3;
    if (id >= OP(STORE_SLICE_0) && id <= OP(STORE_SLICE_3)) {
        unsigned bounds = id - OP(STORE_SLICE_0);
        return 2u + !!(bounds & 1u) + !!(bounds & 2u);
    }
    return 0;
}
static bool p27_assign_guard(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; struct p27_assignment *a = c->assignment;
    if (!a) return true;
    size_t pc = *io.pc, top = *io.top;
    if (a->base > top || a->pending > top - a->base) return assign_fail(s, index, pc, "pending target stack was consumed");
    const xxbyte_instruction *op = c->ops + pc;
    uint32_t id = op->id; size_t inputs = assign_store_inputs(id), extra = top - a->base - a->pending;
    if (inputs) {
        if (extra != inputs - 1 || !a->pending || io.stack[a->base + a->pending - 1]->kind != V_TARGET27)
            return assign_fail(s, index, pc, "store does not consume its exact target leaf");
        return true;
    }
    if (id == OP(UNPACK_SEQUENCE)) return !extra || assign_fail(s, index, pc, "nested unpack consumes a target expression");
    /* Only expression operations can run above pending leaves. A jump or a
     * block operation would require an independent path/stack merge proof. */
    bool allowed = id == OP(LOAD_CONST) || id == OP(LOAD_NAME) || id == OP(LOAD_GLOBAL) || id == OP(LOAD_FAST)
        || id == OP(LOAD_DEREF) || id == OP(LOAD_CLOSURE) || id == OP(LOAD_ATTR)
        || id == OP(UNARY_POSITIVE) || id == OP(UNARY_NEGATIVE) || id == OP(UNARY_NOT)
        || id == OP(UNARY_INVERT) || id == OP(UNARY_CONVERT) || id == OP(COMPARE_OP)
        || id == OP(BINARY_SUBSCR) || id == OP(BUILD_SLICE) || id == OP(BUILD_TUPLE) || id == OP(BUILD_LIST)
        || id == OP(BUILD_SET) || id == OP(BUILD_MAP) || id == OP(STORE_MAP)
        || id == OP(CALL_FUNCTION) || id == OP(CALL_FUNCTION_VAR) || id == OP(CALL_FUNCTION_KW) || id == OP(CALL_FUNCTION_VAR_KW)
        || id == OP(MAKE_FUNCTION) || id == OP(MAKE_CLOSURE) || id == OP(YIELD_VALUE)
        || (id >= OP(SLICE_0) && id <= OP(SLICE_3));
#define ASSIGN_BINARY(n) allowed = allowed || id == OP(BINARY_##n);
    ASSIGN_BINARY(ADD) ASSIGN_BINARY(SUBTRACT) ASSIGN_BINARY(MULTIPLY) ASSIGN_BINARY(DIVIDE)
    ASSIGN_BINARY(TRUE_DIVIDE) ASSIGN_BINARY(FLOOR_DIVIDE) ASSIGN_BINARY(MODULO) ASSIGN_BINARY(POWER)
    ASSIGN_BINARY(LSHIFT) ASSIGN_BINARY(RSHIFT) ASSIGN_BINARY(AND) ASSIGN_BINARY(OR) ASSIGN_BINARY(XOR)
#undef ASSIGN_BINARY
    xxbyte_python_stack_info effect;
    if (!allowed || xxbyte_python_stack_effect(c->view.mode, op, 0, &effect) != XXBYTE_STATUS_OK
        || effect.minimum_depth > extra)
        return assign_fail(s, index, pc, "target expression crosses a pending leaf or control boundary");
    return true;
}
static bool assign_targets(p27_source *s, p27_code *c, p27_flow_io io, p27_value *tuple, size_t count, unsigned depth)
{
    if (depth > 64 || !count || count > 65535u || *io.top > (size_t)c->view.metadata.stacksize
        || count > (size_t)c->view.metadata.stacksize - *io.top) return false;
    tuple->kind = V_TUPLE;
    for (size_t i = 0; i < count; i++) {
        p27_value *leaf = value(s, V_TARGET27);
        if (!leaf || !append(s, tuple, leaf)) return false;
        leaf->depth = depth;
        io.stack[*io.top + count - i - 1] = leaf;
    }
    *io.top += count;
    if (*io.top > *io.deepest) *io.deepest = *io.top;
    return true;
}
static bool p27_assign_unpack(p27_source *s, size_t index, p27_flow_io io, uint32_t count)
{
    p27_code *c = s->codes + index; struct p27_assignment *a = c->assignment;
    size_t pc = *io.pc;
    if (!*io.top || count > c->count - pc - 1)
        return assign_fail(s, index, pc, "empty or oversized unpack target is not proven");
    p27_value *input = io.stack[--*io.top], *tuple;
    unsigned depth = 0;
    if (!count) {
        if (!a && !assign_with_history(s, index, pc)) return false;
        p27_value *empty = value(s, V_LIST);
        return empty && p27_assign_store(s, index, io, empty, input);
    }
    if (a) {
        if (!a->pending || input->kind != V_TARGET27 || *io.top != a->base + a->pending - 1)
            return assign_fail(s, index, pc, "nested unpack does not consume its leaf");
        depth = (unsigned)input->depth + 1; tuple = input; --a->pending; c->defs->new_forms = true; a->advanced = true;
    } else {
        a = xdc_arena_alloc(&s->arena, sizeof(*a)); tuple = value(s, V_TUPLE);
        if (!a || !tuple) return false;
        memset(a, 0, sizeof(*a)); a->left = tuple; a->right = input;
        a->base = *io.top; a->start = pc; a->begin = *io.begin; c->assignment = a;
    }
    if (count > 65535u - a->pending || !assign_targets(s, c, io, tuple, count, depth))
        return assign_fail(s, index, pc, "unpack target depth, stack or allocation limit");
    a->pending += count;
    return true;
}
static bool assign_entries(p27_source *s, size_t index, size_t first, size_t last)
{
    p27_code *c = s->codes + index;
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) return false;
        --s->work; size_t target = flow_target(c, pc);
        if (target > first && target <= last)
            return assign_fail(s, index, pc, "incoming edge enters a target interior");
    }
    return true;
}
static bool p27_assign_store(p27_source *s, size_t index, p27_flow_io io, p27_value *target, p27_value *input)
{
    p27_code *c = s->codes + index; struct p27_assignment *a = c->assignment;
    size_t start = *io.begin, pc = *io.pc; size_t width = 0;
    if (!target || !input) return false;
    if (a) {
        if (!a->pending || input->kind != V_TARGET27 || *io.top != a->base + a->pending - 1
            || (target->kind != V_NAME && target->kind != V_ATTR && target->kind != V_SUB
                && !(target->kind == V_LIST && !target->count)))
            return assign_fail(s, index, pc, "store cannot bind the pending target");
        if (target->kind != V_NAME) c->defs->new_forms = true;
        if (target->kind != V_NAME || c->ops[pc].id == OP(STORE_DEREF)) a->advanced = true;
        /* Retain the arena/value allocation links; only target semantics move. */
        input->kind = target->kind; input->text = target->text;
        input->a = target->a; input->b = target->b; input->c = target->c; input->flags = target->flags;
        --a->pending;
        if (a->pending) return true;
        if (a->advanced && !assign_with_history(s, index, pc)) return false;
        if (!assign_entries(s, index, a->start, pc)) return false;
        target = a->left; input = a->right; start = a->begin; width = a->width;
        c->assignment = NULL;
    }
    uint32_t store_id = c->ops[pc].id;
    bool newly_chained = !a && (*io.chained || (*io.top && io.stack[*io.top - 1] == input))
        && (store_id == OP(STORE_DEREF) || (store_id >= OP(STORE_SLICE_0) && store_id <= OP(STORE_SLICE_3)));
    if (newly_chained && !assign_with_history(s, index, pc)) return false;
    p27_value *st = *io.chained;
    if (st) {
        if (input != st->b || !append(s, st, target)) return false;
        if (*io.top && io.stack[*io.top - 1] == input) return true;
        *io.chained = NULL;
    } else if (*io.top && io.stack[*io.top - 1] == input) {
        st = pair(s, S_STORE, NULL, input);
        if (!st || !append(s, st, target)) return false;
        *io.chained = st; return true;
    } else st = pair(s, S_STORE, target, input);
    if (!st || !p27_flow_statement_base(c, st, *io.top))
        return assign_fail(s, index, pc, "completed target crosses an unrelated pending expression");
    if (width) { st->flags = 0x10000u; st->extra = width; }
    st->start = start; *io.printing = NULL;
    return statement(c, st);
}
static int p27_assign_rotate(p27_source *s, size_t index, p27_flow_io io)
{
    p27_code *c = s->codes + index; size_t pc = *io.pc, top = *io.top;
    uint32_t id = c->ops[pc].id;
    if (id != OP(ROT_TWO) && id != OP(ROT_THREE)) return 0;
    size_t width = id == OP(ROT_TWO) ? 2 : 3, stores = pc + 1;
    if (width == 3) {
        if (stores >= c->count || c->ops[stores].id != OP(ROT_TWO)) return 0;
        ++stores;
    }
    if (c->assignment || c->unoptimized || top < width || stores >= c->count || *io.chained) return 0;
    p27_value check = {0}; check.kind = S_STORE;
    if (!p27_flow_statement_base(c, &check, top - width)) return 0;
    /* An augmented target's final rotation is immediately followed by its
     * attribute/subscript store. It belongs to the existing inplace proof. */
    uint32_t next = c->ops[stores].id;
    if (next != OP(STORE_FAST) && next != OP(STORE_NAME) && next != OP(STORE_GLOBAL) && next != OP(STORE_DEREF)
        && next != OP(LOAD_FAST) && next != OP(LOAD_NAME) && next != OP(LOAD_GLOBAL) && next != OP(LOAD_DEREF)) return 0;
    bool constant = true;
    p27_value *rhs = value(s, V_TUPLE), *lhs = value(s, V_TUPLE);
    for (size_t i = top - width; i < top; i++) {
        if (!append(s, rhs, io.stack[i])) return -1;
        constant &= io.stack[i]->kind == V_CONST;
    }
    if (constant) return 0;
    struct p27_assignment *a = xdc_arena_alloc(&s->arena, sizeof(*a));
    if (!a || !lhs) return -1;
    memset(a, 0, sizeof(*a)); a->left = lhs; a->right = rhs; a->start = pc; a->begin = *io.begin;
    a->base = top - width; a->pending = width; a->width = width;
    *io.top -= width;
    if (!assign_targets(s, c, io, lhs, width, 0)) return -1;
    c->assignment = a; c->defs->new_forms = true;
    c->defs->shift[stores] += width == 2 ? 5 : 4;
    *io.pc = stores - 1; *io.printing = NULL;
    return 1;
}
