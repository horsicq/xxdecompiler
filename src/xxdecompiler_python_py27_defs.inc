/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Release-local phase 5. Included after the phase-3 walker. All inputs have
 * already passed damaged-input, whole-code and operand admission. This file
 * proves the additional compiler scope, creation and suspension contracts. */
enum { V_CELL27 = 300, V_YIELD27 };
struct p27_defs {
    p27_value **params;
    uint8_t *captured;
    uint64_t *shift;
    size_t prologue, prologue_depth;
    p27_value *lambda_value;
    p27_value *comprehension;
    uint8_t *parameter_locals;
    xxbyte_python_object *site_keys;
    uint32_t *site_counts;
    size_t site_capacity;
    bool new_forms, history_done;
};

static const char *defs_deref(p27_source *s, p27_code *c, uint32_t slot)
{
    uint32_t cells = c->view.metadata.cell_count;
    if (slot < cells) return text(s, member(s, c, F(CELLVARS), slot));
    slot -= cells;
    return slot < c->view.metadata.free_count ? text(s, member(s, c, F(FREEVARS), slot)) : NULL;
}
static bool defs_fail(p27_source *s, size_t index, size_t pc, const char *why)
{
    char message[240]; snprintf(message, sizeof(message), "2.7 definitions: %s", why);
    reason(s, index, pc, message); return false;
}
/* Impossible headers cannot be represented even by an opaque child's
 * interface. Refuse the input before publishing a structured parent. */
static bool p27_defs_headers(p27_source *s)
{
    for (size_t i = 0; i < s->count; i++) {
        p27_code *c = s->codes + i;
        const xxbyte_python_code_object *m = &c->view.metadata;
        bool nested = false;
        for (size_t up = c->parent, steps = 0; up < s->count; up = s->codes[up].parent) {
            if (++steps > 64 || !s->work) return false;
            --s->work;
            if (up && !s->codes[up].class_body) nested = true;
        }
        if ((m->flags & ~0x3e07fu) || (!i && (m->flags & 0x3fu))
            || (c->class_body && (m->flags & 0x3fu) != 2u)
            || (i && !c->class_body && (!(m->flags & 2u) || !!(m->flags & 0x10u) != nested))
            || !!(m->flags & 0x40u) != !(m->cell_count || m->free_count))
            return defs_fail(s, i, 0, "compiler scope/NOFREE flags cannot be printed at this lexical site");
    }
    return true;
}
/* Publication and layout interact: making a closure opaque can add enough
 * disassembly lines to change an ancestor's peephole history. The caller
 * reruns the ordinary body/layout proofs until these monotone refusals stop. */
static bool p27_defs_invalidate(p27_source *s)
{
    bool changed = false;
    for (size_t i = s->count; i-- > 1;) {
        p27_code *c = s->codes + i;
        if (c->state != 2 && c->view.metadata.free_count && c->parent < s->count
            && s->codes[c->parent].state == 2) {
            s->codes[c->parent].state = 1; changed = true;
            reason(s, c->parent, 0, "2.7 closure child lost its printable capture proof");
        }
    }
    for (size_t i = 1; i < s->count; i++) {
        p27_code *c = s->codes + i;
        if (c->state == 2 && c->view.metadata.free_count && c->parent < s->count
            && s->codes[c->parent].state != 2) {
            c->state = 1; changed = true;
            reason(s, i, 0, "2.7 enclosing closure binding fallback; creation site unknown");
        }
    }
    return changed;
}
/* Tuple parameters are a compiler prologue, in positional-argument order.
 * Recursion mirrors UNPACK's live stack, including siblings still pending.
 * Only parameter leaves may bind here; no arbitrary body store is erased. */
static p27_value *defs_unpack(p27_source *s, size_t index, size_t *pc, size_t pending,
                              uint8_t *bound, unsigned depth)
{
    p27_code *c = s->codes + index;
    if (depth > 64 || *pc >= c->count || !s->work) return NULL;
    --s->work;
    const xxbyte_instruction *op = c->ops + (*pc)++;
    uint32_t arg = op->operand_count ? (uint32_t)op->operands[0].extra : 0;
    if (op->id == OP(UNPACK_SEQUENCE)) {
        if (!arg || arg > 255 || pending > 65535u - arg) return NULL;
        size_t live = pending + arg;
        if (live > c->defs->prologue_depth) c->defs->prologue_depth = live;
        p27_value *tuple = value(s, V_TUPLE);
        for (uint32_t i = 0; i < arg; i++)
            if (!append(s, tuple, defs_unpack(s, index, pc, pending + arg - i - 1, bound, depth + 1))) return NULL;
        return tuple;
    }
    const char *n = NULL;
    if (op->id == OP(STORE_FAST) && arg < c->view.metadata.local_count) {
        if ((size_t)arg < (size_t)c->view.metadata.argcount + !!(c->view.metadata.flags & 4) + !!(c->view.metadata.flags & 8) || bound[arg]) return NULL;
        bound[arg] = 1; n = text(s, member(s, c, F(VARNAMES), arg));
    } else if (op->id == OP(STORE_DEREF) && arg < c->view.metadata.cell_count) {
        n = defs_deref(s, c, arg);
        bool found = false;
        for (uint32_t j = 0; j < c->view.metadata.local_count; j++) {
            if (!s->work) return NULL;
            --s->work;
            const char *local = text(s, member(s, c, F(VARNAMES), j));
            if (n && local && !strcmp(n, local)) {
                if (bound[j] || (size_t)j < (size_t)c->view.metadata.argcount) return NULL;
                bound[j] = 1; found = true;
            }
        }
        if (!found) return NULL;
    } else return NULL;
    if (!identifier(n, c->view.metadata.flags) || !parameter_spelling(s, index, n)) return NULL;
    p27_value *v = value(s, V_NAME); if (v) v->text = n;
    return v;
}
static bool p27_defs_prepare(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index;
    const xxbyte_python_code_object *m = &c->view.metadata;
    const char *code_name = text(s, c->view.members[F(NAME)]);
    if (code_name) c->comp_kind = !strcmp(code_name, "<genexpr>") ? 1
        : !strcmp(code_name, "<setcomp>") ? 2 : !strcmp(code_name, "<dictcomp>") ? 3 : 0;
    size_t total = m->argcount + !!(m->flags & 4) + !!(m->flags & 8);
    if (m->argcount > 255 || total > m->local_count) return defs_fail(s, index, 0, "argument layout");
    bool nested = false;
    for (size_t up = c->parent, steps = 0; up < s->count; up = s->codes[up].parent) {
        if (++steps > 64 || !s->work) return false;
        --s->work;
        if (up && !s->codes[up].class_body) nested = true;
    }
    if ((m->flags & ~0x3e07fu) || (!index && (m->flags & 0x3fu))
        || (c->class_body && (m->flags & 0x3fu) != 2u)
        || (index && !c->class_body && !!(m->flags & 0x10u) != nested))
        return defs_fail(s, index, 0, "function/class flags disagree with lexical nesting");
    if ((!index && (m->cell_count || m->free_count)) || (c->class_body && m->cell_count))
        return defs_fail(s, index, 0, "module/class cannot own these closure cells");
    struct p27_defs *d = xdc_arena_alloc(&s->arena, sizeof(*d));
    if (!d) return false;
    memset(d, 0, sizeof(*d)); c->defs = d;
    d->new_forms = m->cell_count || m->free_count || (m->flags & 0x20u) || c->comp_kind
        || (code_name && !strcmp(code_name, "<lambda>"));
    d->params = xdc_arena_alloc(&s->arena, (total + 1) * sizeof(*d->params));
    d->captured = xdc_arena_alloc(&s->arena, (size_t)m->cell_count + 1);
    d->shift = xdc_arena_alloc(&s->arena, (c->count + 1) * sizeof(*d->shift));
    uint8_t *bound = xdc_arena_alloc(&s->arena, (size_t)m->local_count + 1);
    if (!d->params || !d->captured || !d->shift || !bound) return false;
    memset(d->params, 0, (total + 1) * sizeof(*d->params));
    memset(d->captured, 0, (size_t)m->cell_count + 1);
    memset(d->shift, 0, (c->count + 1) * sizeof(*d->shift));
    memset(bound, 0, (size_t)m->local_count + 1);
    d->parameter_locals = bound;
    bool yields = false;
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) return false;
        --s->work;
        uint32_t id = c->ops[pc].id;
        yields |= id == OP(YIELD_VALUE);
        if (index && !c->class_body && (m->flags & 1u) && (id == OP(EXEC_STMT) || id == OP(IMPORT_STAR)))
            return defs_fail(s, index, pc, "exec/import-star requires an unoptimized function scope");
        if (id == OP(STORE_DEREF) && c->ops[pc].operands[0].extra >= m->cell_count)
            return defs_fail(s, index, pc, "STORE_DEREF cannot assign a Python 2 free variable");
    }
    if (yields != !!(m->flags & 0x20u) || (yields && (!index || c->class_body)))
        return defs_fail(s, index, 0, "generator flag has no matching suspension body");
    const char *arg0 = m->local_count ? text(s, member(s, c, F(VARNAMES), 0)) : NULL;
    if (c->comp_kind && (m->argcount != 1 || total != 1 || !(m->flags & 1u)
        || !!(m->flags & 0x20u) != (c->comp_kind == 1) || !arg0 || strcmp(arg0, ".0") || c->class_body
        || c->unoptimized || (c->comp_kind == 2 && (c->ops[0].id != OP(BUILD_SET) || c->ops[0].operands[0].extra))
        || (c->comp_kind == 3 && (c->ops[0].id != OP(BUILD_MAP) || c->ops[0].operands[0].extra))))
        return defs_fail(s, index, 0, "scoped comprehension header/allocation protocol");
    if (!!(m->flags & 0x40u) != !(m->cell_count || m->free_count))
        return defs_fail(s, index, 0, "NOFREE flag disagrees with closure layout");
    for (unsigned field = 0; field < 2; field++) {
        uint32_t count = field ? m->free_count : m->cell_count;
        for (uint32_t i = 0; i < count; i++) {
            const char *n = text(s, member(s, c, field ? F(FREEVARS) : F(CELLVARS), i));
            if (!identifier(n, m->flags) || !parameter_spelling(s, index, n))
                return defs_fail(s, index, 0, "closure names are not distinct identifiers");
            for (uint32_t j = 0; j < i; j++) {
                const char *other = text(s, member(s, c, field ? F(FREEVARS) : F(CELLVARS), j));
                if (!other || !strcmp(n, other))
                    return defs_fail(s, index, 0, "closure names are not distinct identifiers");
            }
            for (size_t j = 0; j < m->local_count; j++) {
                if (!s->work) return false;
                --s->work;
                const char *local = text(s, member(s, c, F(VARNAMES), (uint32_t)j));
                if (!local) return false;
                if (!strcmp(n, local) && field)
                    return defs_fail(s, index, 0, "closure variable conflicts with fast-local layout");
            }
            for (size_t pc = 0; pc < c->count; pc++) {
                if (!s->work) return false;
                --s->work;
                const xxbyte_instruction *op = c->ops + pc;
                xxbyte_python_code_field f;
                if (op->id == OP(LOAD_FAST) || op->id == OP(STORE_FAST) || op->id == OP(DELETE_FAST)) f = F(VARNAMES);
                else if (op->id == OP(LOAD_NAME) || op->id == OP(STORE_NAME) || op->id == OP(DELETE_NAME)
                    || op->id == OP(LOAD_GLOBAL) || op->id == OP(STORE_GLOBAL) || op->id == OP(DELETE_GLOBAL)) f = F(NAMES);
                else continue;
                const char *used = text(s, member(s, c, f, (uint32_t)op->operands[0].extra));
                if (!used || !strcmp(n, used)) return defs_fail(s, index, pc, "closure name has conflicting access kind");
            }
            if (field) for (uint32_t j = 0; j < m->cell_count; j++) {
                if (!s->work) return false;
                --s->work;
                const char *cell = text(s, member(s, c, F(CELLVARS), j));
                if (!cell || !strcmp(cell, n)) return defs_fail(s, index, 0, "cell/free name overlap");
            }
        }
    }
    size_t pc = 0;
    for (size_t i = 0; i < total; i++) {
        const char *n = text(s, member(s, c, F(VARNAMES), (uint32_t)i));
        if (n && n[0] == '.' && i < (size_t)m->argcount && !c->comp_kind) {
            d->new_forms = true;
            char synthetic[24]; snprintf(synthetic, sizeof(synthetic), ".%zu", i);
            if (strcmp(n, synthetic) || pc >= c->count || c->ops[pc].id != OP(LOAD_FAST)
                || c->ops[pc].operands[0].extra != i) return defs_fail(s, index, pc, "tuple parameter lacks its ordered LOAD_FAST prologue");
            ++pc;
            if (pc >= c->count || c->ops[pc].id != OP(UNPACK_SEQUENCE)
                || !(d->params[i] = defs_unpack(s, index, &pc, 0, bound, 0)))
                return defs_fail(s, index, pc, "tuple parameter unpack tree is not a compiler prologue");
        }
    }
    d->prologue = pc;
    for (uint32_t i = 0; i < m->cell_count; i++)
        for (size_t j = total; j < m->local_count; j++) {
            if (!s->work) return false;
            --s->work;
            const char *cell = defs_deref(s, c, i), *local = text(s, member(s, c, F(VARNAMES), (uint32_t)j));
            if (cell && local && !strcmp(cell, local) && !bound[j])
                return defs_fail(s, index, 0, "non-argument cell has no tuple-parameter local provenance");
        }
    /* No branch may enter the middle of removed parameter plumbing. */
    for (size_t i = 0; i < c->count && pc; i++) {
        if (!s->work) return false;
        --s->work;
        size_t target = flow_target(c, i);
        if (target < pc) return defs_fail(s, index, i, "jump enters tuple parameter prologue");
    }
    return true;
}
/* A compiler code constant belongs to one physical creation site. In
 * particular, printing two class/def statements from one reused object adds
 * a second code constant. Cache all LOAD_CONST code uses once per parent. */
static size_t defs_creation_sites(p27_source *s, size_t index, xxbyte_python_object wanted)
{
    p27_code *c = s->codes + index;
    struct p27_defs *d = c->defs;
    if (!d->site_capacity) {
        size_t bound = c->view.metadata.const_count, capacity = 8;
        if (bound > c->count) bound = c->count;
        if (bound > P27_MAX) return SIZE_MAX;
        while (capacity < bound * 2) capacity *= 2;
        if (capacity > s->work) return SIZE_MAX;
        s->work -= capacity;
        d->site_keys = xdc_arena_alloc(&s->arena, capacity * sizeof(*d->site_keys));
        d->site_counts = xdc_arena_alloc(&s->arena, capacity * sizeof(*d->site_counts));
        if (!d->site_keys || !d->site_counts) return SIZE_MAX;
        memset(d->site_keys, 0, capacity * sizeof(*d->site_keys));
        memset(d->site_counts, 0, capacity * sizeof(*d->site_counts));
        for (size_t i = 0; i < c->count; i++) {
            if (!s->work) return SIZE_MAX;
            --s->work;
            if (c->ops[i].id != OP(LOAD_CONST)) continue;
            xxbyte_python_object key = member(s, c, F(CONSTS), (uint32_t)c->ops[i].operands[0].extra);
            xxbyte_python_object_desc object;
            if (!key || xxbyte_python_object_info(s->file, key, &object) != XXBYTE_STATUS_OK) return SIZE_MAX;
            if (object.kind != XXBYTE_PYTHON_OBJECT_CODE) continue;
            size_t at = ((uint32_t)key * 2654435761u) & (capacity - 1);
            while (d->site_keys[at] && d->site_keys[at] != key) {
                if (!s->work) return SIZE_MAX;
                --s->work; at = (at + 1) & (capacity - 1);
            }
            d->site_keys[at] = key; ++d->site_counts[at];
        }
        d->site_capacity = capacity;
    }
    size_t at = ((uint32_t)wanted * 2654435761u) & (d->site_capacity - 1);
    while (d->site_keys[at] && d->site_keys[at] != wanted) {
        if (!s->work) return SIZE_MAX;
        --s->work; at = (at + 1) & (d->site_capacity - 1);
    }
    return d->site_counts[at];
}
static bool p27_defs_closure(p27_source *s, size_t index, size_t child, p27_value *tuple, bool closure, size_t pc)
{
    p27_code *c = s->codes + index, *body = s->codes + child;
    size_t count = body->view.metadata.free_count;
    const char *child_name = text(s, body->view.members[F(NAME)]);
    if (child_name && child_name[0] == '<') c->defs->new_forms = true;
    if (defs_creation_sites(s, index, body->view.object) != 1)
        return defs_fail(s, index, pc, "code constant reused or creation-site history limit");
    if (!pc || c->ops[pc - 1].id != OP(LOAD_CONST)
        || member(s, c, F(CONSTS), (uint32_t)c->ops[pc - 1].operands[0].extra) != body->view.object)
        return defs_fail(s, index, pc, "function code operand lacks its immediate LOAD_CONST origin");
    if (closure != !!count || (closure && (!tuple || tuple->kind != V_TUPLE || tuple->count != count)))
        return defs_fail(s, index, 0, "MAKE_FUNCTION/MAKE_CLOSURE free-variable arity");
    p27_link *p = tuple ? tuple->items : NULL;
    if (closure && (pc < count + 2 || tuple->start != pc - 2
        || c->ops[pc - 2].id != OP(BUILD_TUPLE) || c->ops[pc - 2].operands[0].extra != count))
        return defs_fail(s, index, pc, "closure tuple lacks its immediate BUILD_TUPLE origin");
    for (size_t i = 0; i < count; i++, p = p->next) {
        if (!s->work || !p || p->value->kind != V_CELL27) return defs_fail(s, index, 0, "closure tuple is not LOAD_CLOSURE values");
        --s->work;
        if (p->value->start != pc - count - 2 + i || c->ops[p->value->start].id != OP(LOAD_CLOSURE)
            || c->ops[p->value->start].operands[0].extra != p->value->code)
            return defs_fail(s, index, pc, "closure captures are not consecutive LOAD_CLOSURE operands");
        const char *wanted = text(s, member(s, body, F(FREEVARS), (uint32_t)i));
        if (!wanted || strcmp(wanted, p->value->text)) return defs_fail(s, index, p->value->start, "closure tuple order/name differs from child freevars");
        if (p->value->code < c->view.metadata.cell_count) c->defs->captured[p->value->code] = 1;
    }
    return true;
}
static bool p27_defs_finish(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index;
    if (c->comp_kind && (!c->defs->comprehension
        || (uint64_t)c->view.metadata.code_size + c->shift[c->count] > 32700u))
        return defs_fail(s, index, 0, "scoped comprehension has no complete compiler proof");
    for (uint32_t i = 0; i < c->view.metadata.free_count; i++) {
        bool mentioned = false;
        for (size_t pc = 0; pc < c->count; pc++) {
            if (!s->work) return false;
            --s->work;
            const xxbyte_instruction *op = c->ops + pc;
            if ((op->id == OP(LOAD_DEREF) || op->id == OP(LOAD_CLOSURE))
                && op->operands[0].extra == (uint64_t)c->view.metadata.cell_count + i) mentioned = true;
        }
        if (!mentioned) return defs_fail(s, index, 0, "free variable lacks a surviving load or child capture");
    }
    if (index && !c->class_body && (c->view.metadata.cell_count || c->view.metadata.free_count))
        for (p27_value *st = c->flat ? c->flat : c->first; st; st = c->flat ? st->literal_next : st->next) {
            if (!s->work) return false;
            --s->work;
            if (st->kind == S_EXEC && st->b == st->c && none(s, st->b) && !(st->b->flags & N_TOKEN))
                return defs_fail(s, index, st->start, "unqualified exec cannot reproduce a closure symbol table");
        }
    for (uint32_t i = 0; i < c->view.metadata.cell_count; i++) {
        const char *cell = defs_deref(s, c, i); bool bound = false;
        size_t total = c->view.metadata.argcount + !!(c->view.metadata.flags & 4) + !!(c->view.metadata.flags & 8);
        for (size_t j = 0; j < total; j++) {
            if (!s->work) return false;
            --s->work;
            const char *n = text(s, member(s, c, F(VARNAMES), (uint32_t)j));
            if (cell && n && !strcmp(cell, n)) bound = true;
        }
        for (size_t pc = 0; pc < c->count; pc++) {
            if (!s->work) return false;
            --s->work;
            if (c->ops[pc].id == OP(STORE_DEREF) && c->ops[pc].operands[0].extra == i) bound = true;
        }
        if (!bound || !c->defs->captured[i]) return defs_fail(s, index, 0, "cell lacks surviving binding and child capture");
    }
    return p27_defs_history(s, index);
}
static p27_value *defs_lambda_tree(p27_source *s, p27_value *st, p27_value *tail, unsigned depth)
{
    if (!st) return tail;
    if (depth > 64 || !s->work) return NULL;
    --s->work;
    if ((st->kind == S_RETURN || st->kind == S_RETURNX) && !st->next) {
        /* A lambda always spells a result expression. An implicit function
         * return cannot turn into a None token with a new name-pool slot. */
        if (none(s, st->a) && (st->a->flags & N_OPTIONAL) && !(st->a->flags & N_TOKEN)) return NULL;
        return st->a;
    }
    if (st->kind == S_EXPR && st->a && st->a->kind == V_YIELD27 && st->next
        && (st->next->kind == S_RETURN || st->next->kind == S_RETURNX) && !st->next->next
        && none(s, st->next->a) && (st->next->a->flags & N_OPTIONAL)
        && !(st->next->a->flags & N_TOKEN)) return st->a;
    if (st->kind != S_IF || !st->b || st->b->kind != V_ITEM) return NULL;
    p27_value *following = st->next ? defs_lambda_tree(s, st->next, tail, depth + 1) : tail;
    p27_value *yes = defs_lambda_tree(s, st->b->next, following, depth + 1);
    p27_value *no = st->c && st->c->kind == V_ITEM ? defs_lambda_tree(s, st->c->next, following, depth + 1) : following;
    if (!yes || !no) return NULL;
    p27_value *v = pair(s, V_IFEXP, st->a, yes); if (v) v->c = no;
    return v;
}
static bool p27_defs_named(p27_source *s, const p27_value *v)
{
    const char *n = text(s, s->codes[v->code].view.members[F(NAME)]);
    return n && strcmp(n, "<lambda>") && !s->codes[v->code].comp_kind;
}
static int p27_defs_step(p27_source *s, size_t index, p27_flow_io io, uint8_t *locals, size_t *deepest)
{
    p27_code *c = s->codes + index; size_t pc = *io.pc, top = *io.top;
    const xxbyte_instruction *op = c->ops + pc;
    uint32_t id = op->id, arg = op->operand_count ? (uint32_t)op->operands[0].extra : 0;
    if (*io.terminal) return 0;
    int scoped = p27_defs_comp_step(s, index, io);
    if (scoped) return scoped;
    if (!pc && c->defs->prologue) {
        if (top) return -1;
        for (uint32_t i = 0; i < c->view.metadata.local_count; i++)
            if (c->defs->parameter_locals[i]) locals[i] = 1;
        if (c->defs->prologue_depth > *deepest) *deepest = c->defs->prologue_depth;
        *io.pc = c->defs->prologue - 1; *io.begin = c->defs->prologue;
        return 1;
    }
    if (id == OP(LOAD_CLOSURE) || id == OP(LOAD_DEREF)) {
        const char *n = defs_deref(s, c, arg);
        if (!identifier(n, c->view.metadata.flags) || top >= (size_t)c->view.metadata.stacksize) return -1;
        p27_value *v = value(s, id == OP(LOAD_CLOSURE) ? V_CELL27 : V_NAME);
        if (!v) return -1;
        v->text = n; v->code = arg; v->start = pc;
        io.stack[(*io.top)++] = v; return 1;
    }
    if (id == OP(STORE_DEREF)) {
        if (!top || arg >= c->view.metadata.cell_count) return -1;
        p27_value *n = value(s, V_NAME); if (!n) return -1;
        n->text = defs_deref(s, c, arg);
        p27_value *input = io.stack[--*io.top];
        return p27_assign_store(s, index, io, n, input) ? 1 : -1;
    }
    if (id == OP(YIELD_VALUE)) {
        if (c->comp_kind) return 0;
        if (!top || !(c->view.metadata.flags & 0x20u)) return -1;
        p27_value *v = pair(s, V_YIELD27, io.stack[top - 1], NULL); if (!v) return -1;
        if (none(s, v->a)) v->a->flags |= N_OPTIONAL;
        io.stack[top - 1] = v; return 1;
    }
    if (id == OP(RETURN_VALUE) && (c->view.metadata.flags & 0x20u)) {
        if (!top || !none(s, io.stack[top - 1])) return defs_fail(s, index, pc, "generator returns a value") ? 1 : -1;
        io.stack[top - 1]->flags |= N_IGNORE;
    }
    /* One target protocol owns both unpacking and peephole rotations. */
    int assignment = p27_assign_rotate(s, index, io);
    if (assignment) return assignment;
    return 0;
}
static void p27_defs_shifts(p27_code *c)
{
    if (c->defs) for (size_t i = 0; i <= c->count; i++) c->shift[i] += c->defs->shift[i];
}
/* Parameter names across tuple trees and ordinary arguments must be unique. */
static bool defs_parameter(p27_source *s, xdc_writer *w, size_t index, p27_value *v,
                           const char **seen, size_t *count, unsigned depth)
{
    if (!v || depth > 64 || !s->print_work) return false;
    --s->print_work;
    if (v->kind == V_TUPLE) {
        if (!wr(w, "(")) return false;
        for (p27_link *p = v->items; p; p = p->next)
            if ((p != v->items && !wr(w, ", ")) || !defs_parameter(s, w, index, p->value, seen, count, depth + 1)) return false;
        return (v->count != 1 || wr(w, ",")) && wr(w, ")");
    }
    if (v->kind != V_NAME || !identifier(v->text, s->codes[index].view.metadata.flags)
        || !parameter_spelling(s, index, v->text)
        || *count >= (size_t)s->codes[index].view.metadata.local_count + s->codes[index].view.metadata.cell_count) return false;
    for (size_t i = 0; i < *count; i++) {
        if (!s->print_work) return false;
        --s->print_work;
        if (!strcmp(seen[i], v->text)) return false;
    }
    seen[(*count)++] = v->text; return wr(w, v->text);
}
static bool p27_defs_parameters(p27_source *s, xdc_writer *w, size_t index, p27_value *fn, unsigned depth)
{
    p27_code *c = s->codes + index; const xxbyte_python_code_object *m = &c->view.metadata;
    size_t args = m->argcount, defaults = fn ? fn->count : 0;
    size_t total = args + !!(m->flags & 4) + !!(m->flags & 8), count = 0;
    if (args > 255 || defaults > args || m->local_count > 65535) return false;
    const char **seen = xdc_arena_alloc(&s->arena, ((size_t)m->local_count + m->cell_count + 1) * sizeof(*seen));
    if (!seen) return false;
    p27_link *item = fn ? fn->items : NULL;
    for (size_t i = 0; i < total; i++) {
        p27_value n = {0}; n.kind = V_NAME; n.text = text(s, member(s, c, F(VARNAMES), (uint32_t)i));
        p27_value *parameter = c->defs && c->defs->params && c->defs->params[i] ? c->defs->params[i] : &n;
        if ((i && !wr(w, ", ")) || (i == args && (m->flags & 4) && !wr(w, "*"))
            || (i == args + !!(m->flags & 4) && (m->flags & 8) && !wr(w, "**"))
            || !defs_parameter(s, w, index, parameter, seen, &count, depth + 1)) return false;
        if (i < args && i >= args - defaults) {
            if (!item || !wr(w, "=") || !expression(s, w, item->value, depth + 1)) return false;
            item = item->next;
        }
    }
    return !item;
}
static bool p27_defs_expression(p27_source *s, xdc_writer *w, p27_value *v, unsigned depth)
{
    if (v->kind == V_YIELD27) {
        if (!wr(w, "(yield")) return false;
        if (!none(s, v->a) || (v->a->flags & N_TOKEN))
            if (!wr(w, " ") || !expression(s, w, v->a, depth + 1)) return false;
        return wr(w, ")");
    }
    if (v->kind == V_FN) {
        p27_code *c = s->codes + v->code;
        if (c->state != 2 || !c->defs) return false;
        const char *n = text(s, c->view.members[F(NAME)]);
        if (!c->defs->lambda_value) c->defs->lambda_value = defs_lambda_tree(s, c->first, NULL, 0);
        if (!n || strcmp(n, "<lambda>") || c->state != 2 || !c->defs->lambda_value || c->unoptimized || c->pad
            || !none(s, &(p27_value){ .kind = V_CONST, .object = member(s, c, F(CONSTS), 0) })) {
            reason(s, s->current, 0, "2.7 definitions: lambda body is not a single recovered return expression"); return false;
        }
        size_t saved = s->current;
        /* Python 2 compares code constants using line metadata. Distinct
         * anonymous children need distinct source lines or equal bodies can
         * collapse to one constant and change their creation operands. */
        if (!wr(w, "(\nlambda ") || !p27_defs_parameters(s, w, v->code, v, depth + 1) || !wr(w, ": ")) return false;
        s->current = v->code;
        bool ok = expression(s, w, c->defs->lambda_value, depth + 1) && wr(w, ")");
        s->current = saved;
        if (ok) c->published = s->epoch;
        return ok;
    }
    return p27_flow_expression(s, w, v, depth);
}
static bool defs_dotted(p27_source *s, xdc_writer *w, p27_value *v, unsigned depth)
{
    if (!v || depth > 64 || !s->print_work || v->used == s->epoch) return false;
    v->used = s->epoch;
    --s->print_work;
    if (v->kind == V_NAME) return wr(w, v->text);
    return v->kind == V_ATTR && defs_dotted(s, w, v->a, depth + 1) && wr(w, ".") && wr(w, v->text);
}
static bool defs_decorator(p27_source *s, xdc_writer *w, p27_value *v, unsigned depth)
{
    if (!v || depth > 64) return false;
    if (v->kind != V_CALL) return defs_dotted(s, w, v, depth + 1);
    if (v->used == s->epoch) return false;
    v->used = s->epoch;
    xdc_writer dotted; xdc_writer_init(&dotted, w->text.limit);
    bool ok = defs_dotted(s, &dotted, v->a, depth + 1);
    if (ok && dotted.text.data) {
        p27_value n = {0}, call = *v; n.kind = V_NAME; n.text = dotted.text.data; call.a = &n; call.used = 0;
        ok = expression(s, w, &call, depth + 1);
    } else ok = false;
    xdc_writer_free(&dotted); return ok;
}
static int p27_defs_decorators(p27_source *s, xdc_writer *w, p27_value **body, unsigned depth)
{
    p27_value *v = *body, *decorators[64]; size_t count = 0;
    while (v && v->kind == V_CALL && v->count == 1 && v->flags == 1 && !v->b && !v->c) {
        if (count == 64) return -1;
        decorators[count++] = v->a; v = v->items->value;
    }
    if (!count || !v || (v->kind != V_FN && v->kind != V_CLASS)) return 0;
    const char *n = text(s, s->codes[v->code].view.members[F(NAME)]);
    if (!identifier(n, s->codes[v->code].view.metadata.flags)) return 0;
    s->codes[s->current].defs->new_forms = true;
    if (!p27_defs_history(s, s->current)) return -1;
    for (size_t i = 0; i < count; i++)
        if (!wr(w, "@") || !defs_decorator(s, w, decorators[i], depth + 1) || !wr(w, "\n")) return -1;
    *body = v; return 1;
}
