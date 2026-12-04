/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Admission for the forms enabled by phase 5. CPython 2.7 allocates fast
 * slots on first emitted use, after parameters. Tuple-parameter cell leaves
 * also retain a parameter slot. A reordered/duplicate table is not source.
 * Constant operators and constructed constant tuples need a folding proof;
 * do not infer one from a stack maximum or a permutation count. */
static bool history_expr(p27_source *s, size_t index, p27_value *v, unsigned depth)
{
    if (!v) return true;
    if (!s->work || depth > 64) return defs_fail(s, index, 0, "expression history work/depth limit");
    --s->work;
    p27_code *c = s->codes + index;
    /* Import alias nodes point back to their import owner. They are checked
     * by the existing import protocol; V_ITEM owns statement-list plumbing. */
    if (v->kind == V_IMPORT || v->kind == V_FROM || v->kind == V_ITEM) return true;
    if (v->kind == V_CONST) {
        xxbyte_python_object_desc object;
        if (xxbyte_python_object_info(s->file, v->object, &object) != XXBYTE_STATUS_OK) return false;
        if (c->unoptimized && object.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
            return defs_fail(s, index, v->extra, "tuple constant lacks an enabled folding pass");
        return true;
    }
    if (!c->unoptimized && ((v->kind == V_TUPLE && constant_items(v))
        || (v->kind == V_UNARY && v->a && v->a->kind == V_CONST)
        || (v->kind == V_BINARY && v->a && v->b && v->a->kind == V_CONST && v->b->kind == V_CONST)))
        return defs_fail(s, index, 0, "constant operator/display folding history is not proven");
    if (!history_expr(s, index, v->a, depth + 1) || !history_expr(s, index, v->b, depth + 1)
        || !history_expr(s, index, v->c, depth + 1)) return false;
    for (p27_link *p = v->items; p; p = p->next)
        if (!history_expr(s, index, p->value, depth + 1)) return false;
    return true;
}
static bool history_local_use(p27_source *s, size_t index, size_t pc, size_t slot,
                              uint8_t *seen, size_t *next)
{
    p27_code *c = s->codes + index;
    if (slot >= c->view.metadata.local_count) return defs_fail(s, index, pc, "fast-local operand outside table");
    if (!seen[slot]) {
        if (slot != *next) return defs_fail(s, index, pc, "fast-local first-use allocation order is not proven");
        seen[slot] = 1; ++*next;
    }
    return true;
}
static bool history_names(p27_source *s, size_t index, xxbyte_python_code_field field,
                          size_t count, const char ***result_names, uint32_t **result_lengths)
{
    p27_code *c = s->codes + index;
    size_t capacity = 8;
    if (count > 65535) return defs_fail(s, index, 0, "fast-local history table limit");
    while (capacity < count * 2) capacity *= 2;
    if (capacity + count > s->work) return defs_fail(s, index, 0, "fast-local history work limit");
    s->work -= capacity + count;
    const char **names = xdc_arena_alloc(&s->arena, (count + 1) * sizeof(*names));
    uint32_t *hashes = xdc_arena_alloc(&s->arena, (count + 1) * sizeof(*hashes));
    uint32_t *lengths = xdc_arena_alloc(&s->arena, (count + 1) * sizeof(*lengths));
    uint32_t *table = xdc_arena_alloc(&s->arena, capacity * sizeof(*table));
    if (!names || !hashes || !lengths || !table) return defs_fail(s, index, 0, "name history allocation limit");
    memset(table, 0, capacity * sizeof(*table));
    for (size_t i = 0; i < count; i++) {
        names[i] = text(s, member(s, c, field, (uint32_t)i));
        if (!names[i]) return defs_fail(s, index, 0, "fast-local history name is not text");
        uint32_t hash = 2166136261u, length = 0;
        for (const unsigned char *p = (const unsigned char *)names[i]; *p; p++, length++) {
            if (!s->work) return defs_fail(s, index, 0, "fast-local name hashing work limit");
            --s->work; hash = (hash ^ *p) * 16777619u;
        }
        hashes[i] = hash; lengths[i] = length;
        size_t at = hash & (capacity - 1);
        while (table[at]) {
            if (!s->work) return defs_fail(s, index, 0, "fast-local name collision work limit");
            --s->work;
            size_t prior = table[at] - 1;
            if (hashes[prior] == hash) {
                size_t compare = (lengths[prior] < length ? lengths[prior] : length) + 1u;
                if (compare > s->work) return defs_fail(s, index, 0, "fast-local name comparison work limit");
                s->work -= compare;
                if (!strcmp(names[prior], names[i])) return defs_fail(s, index, 0, "compiler name table has duplicate names");
            }
            at = (at + 1) & (capacity - 1);
        }
        table[at] = (uint32_t)i + 1;
    }
    if (result_names) *result_names = names;
    if (result_lengths) *result_lengths = lengths;
    return true;
}
static bool p27_defs_history(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index;
    if (!c->defs || !c->defs->new_forms || c->defs->history_done) return true;
    size_t count = c->view.metadata.local_count;
    const char **names = NULL;
    uint32_t *lengths = NULL;
    if (!history_names(s, index, F(VARNAMES), count, &names, &lengths)
        || !history_names(s, index, F(NAMES), c->view.metadata.name_count, NULL, NULL)) return false;
    uint8_t *seen = xdc_arena_alloc(&s->arena, count + 1);
    if (!seen) return defs_fail(s, index, 0, "fast-local history allocation limit");
    memset(seen, 0, count + 1);
    size_t next = (size_t)c->view.metadata.argcount + !!(c->view.metadata.flags & 4u) + !!(c->view.metadata.flags & 8u);
    if (next > count) return defs_fail(s, index, 0, "fast-local parameter prefix exceeds table");
    memset(seen, 1, next);
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) return defs_fail(s, index, pc, "fast-local use history work limit");
        --s->work;
        const xxbyte_instruction *op = c->ops + pc;
        if (op->id == OP(LOAD_FAST) || op->id == OP(STORE_FAST) || op->id == OP(DELETE_FAST)) {
            if (!history_local_use(s, index, pc, (size_t)op->operands[0].extra, seen, &next)) return false;
        } else if (pc < c->defs->prologue && op->id == OP(STORE_DEREF)) {
            const char *leaf = defs_deref(s, c, (uint32_t)op->operands[0].extra);
            if (!leaf) return false;
            bool found = false;
            for (size_t i = 0; i < count; i++) {
                size_t compare = (size_t)lengths[i] + 1;
                if (compare > s->work) return defs_fail(s, index, pc, "tuple-cell local history work limit");
                s->work -= compare;
                if (!strcmp(leaf, names[i])) {
                    if (!history_local_use(s, index, pc, i, seen, &next)) return false;
                    found = true; break;
                }
            }
            if (!found) return defs_fail(s, index, pc, "tuple-cell leaf lacks its parameter-local slot");
        }
    }
    if (next != count) return defs_fail(s, index, 0, "fast-local table contains an unallocated slot");
    for (p27_value *st = c->flat ? c->flat : c->first; st; st = c->flat ? st->literal_next : st->next)
        if (!history_expr(s, index, st, 0)) return false;
    c->defs->history_done = true;
    return true;
}
