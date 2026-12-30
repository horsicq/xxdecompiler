/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * PUC Lua chunks. Constant indexes and prototype numbers are local to
 * each function, while the public inventory uses preorder numbering. */
typedef struct xdi_lua_pool {
    const uint8_t *base;
    xxbyte_lua_constant *constants;
    size_t count;
    bool integral;
    uint32_t *children;
    const char *name;
} xdi_lua_pool;

static bool xdi_lua_resolve(void *context, xxdecompiler_symbol_kind kind, uint32_t index, xxdecompiler_symbol *s)
{
    const xdi_lua_pool *pool = context;
    if (kind != XXDECOMPILER_SYMBOL_CONSTANT || index >= pool->count) return false;
    const xxbyte_lua_constant *k = &pool->constants[index];
    memset(s, 0, sizeof(*s));
    s->value_bits = (uint64_t)k->value;
    switch (k->type) {
        case XXBYTE_LUA_CONSTANT_NIL: s->type.kind = XXDECOMPILER_TYPE_OBJECT; break;
        case XXBYTE_LUA_CONSTANT_BOOLEAN: s->type.kind = XXDECOMPILER_TYPE_BOOL; break;
        case XXBYTE_LUA_CONSTANT_INTEGER: s->type.kind = XXDECOMPILER_TYPE_I8; break;
        case XXBYTE_LUA_CONSTANT_NUMBER:
            s->type.kind = pool->integral ? XXDECOMPILER_TYPE_I8 : k->size == 4 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            break;
        case XXBYTE_LUA_CONSTANT_STRING:
            s->type.kind = XXDECOMPILER_TYPE_STRING;
            s->text = (const char *)pool->base + k->string_offset;
            s->text_size = (size_t)k->string_length;
            break;
        default: return false;
    }
    return true;
}

static const char *xdi_lua_local(xxdecompiler_program *p, const uint8_t *base, const xxbyte_lua_local *local)
{
    if (!local->present) return NULL;
    const char *name = (const char *)base + local->name_offset;
    size_t n = (size_t)local->name_length;
    return xdi_module_name(name, n) ? xdi_copy(p, name, n) : NULL;
}

/* The prototype has no function name. Use the binding of its CLOSURE
 * when the compiler stores it directly into a named table slot or starts
 * a named local at that instruction. Stripped anonymous closures stay
 * selectable by index. */
static void xdi_lua_bindings(xxdecompiler_program *p, const xxbyte_lua_header *h, const xxbyte_lua_function *f,
                             const xxbyte_lua_local *locals, xdi_lua_pool *pools, const xxdecompiler_method *m)
{
    const xdi_lua_pool *pool = pools + f->index;
    uint32_t local = 0;
    for (size_t offset = 0; offset < m->code_size;) {
        xxbyte_instruction d, store;
        if (xxbyte_decode(XXBYTE_FAMILY_LUA, h->mode, m->code + offset, m->code_size - offset, offset, &d) != XXBYTE_STATUS_OK || !d.size) break;
        offset += d.size;
        if (d.id != XXBYTE_LUA_ID_CLOSURE || (uint64_t)d.operands[1].value >= f->prototype_count) continue;
        xdi_lua_pool *child = &pools[pool->children[d.operands[1].value]];
        if (child->name) continue;
        if (offset < m->code_size && xxbyte_decode(XXBYTE_FAMILY_LUA, h->mode, m->code + offset, m->code_size - offset, offset, &store) == XXBYTE_STATUS_OK &&
            (store.id == XXBYTE_LUA_ID_SETGLOBAL || store.id == XXBYTE_LUA_ID_SETTABUP)) {
            const xxbyte_operand *source = store.operands + (store.id == XXBYTE_LUA_ID_SETGLOBAL ? 0 : 2);
            const xxbyte_operand *key = store.operands + 1;
            xxdecompiler_symbol s;
            if (source->type == XXBYTE_OPERAND_REGISTER && source->value == d.operands[0].value &&
                key->type == XXBYTE_OPERAND_INDEX && key->kind == XXBYTE_INDEX_CONSTANT &&
                xdi_lua_resolve(m->resolve_context, XXDECOMPILER_SYMBOL_CONSTANT, (uint32_t)key->value, &s) &&
                s.type.kind == XXDECOMPILER_TYPE_STRING && xdi_module_name(s.text, s.text_size))
                child->name = xdi_copy(p, s.text, s.text_size);
        }
        uint32_t pc = (uint32_t)(offset / h->instruction_size);
        while (local < f->local_count && locals[local].start_pc < pc) ++local;
        if (!child->name && local < f->local_count && locals[local].start_pc == pc &&
            (local + 1 == f->local_count || locals[local + 1].start_pc != pc))
            child->name = xdi_lua_local(p, pool->base, &locals[local]);
    }
}

static bool xdi_read_lua(xxdecompiler_program *p, const uint8_t *base, size_t size)
{
    xxbyte_lua_header h;
    size_t count = 0, saved_count = 0;
    if (xxbyte_lua_parse_header(base, size, &h) != XXBYTE_STATUS_OK || !h.mode ||
        xxbyte_lua_find_functions(base, size, &h, NULL, 0, &count) != XXBYTE_STATUS_OK || !count ||
        !xdi_module_views(p, count)) return false;
    xxbyte_lua_function *functions = xdi_allocate(p, count, sizeof(*functions));
    xdi_lua_pool *pools = xdi_allocate(p, count, sizeof(*pools));
    if (!pools || !functions || xxbyte_lua_find_functions(base, size, &h, functions, count, &count) != XXBYTE_STATUS_OK ||
        functions[0].end_offset != size) return false;
    xxbyte_lua_string *saved = NULL;
    if (h.version >= 0x55) {
        if (xxbyte_lua_get_saved_strings(base, size, &h, NULL, 0, &saved_count) != XXBYTE_STATUS_OK) return false;
        saved = xdi_allocate(p, saved_count, sizeof(*saved));
        if (saved_count && (!saved || xxbyte_lua_get_saved_strings(base, size, &h, saved, saved_count, &saved_count) != XXBYTE_STATUS_OK)) return false;
    }
    pools[0].name = "LuaMain";
    for (size_t i = 0; i < count; ++i) {
        const xxbyte_lua_function *f = &functions[i];
        pools[i].children = xdi_allocate(p, f->prototype_count, sizeof(*pools[i].children));
        if (f->prototype_count && !pools[i].children) return false;
        if (i) {
            if (f->parent >= i || f->child >= functions[f->parent].prototype_count) return false;
            pools[f->parent].children[f->child] = (uint32_t)i;
        }
    }
    for (size_t i = 0; i < count; ++i) {
        const xxbyte_lua_function *f = &functions[i];
        xdi_lua_pool *pool = &pools[i];
        pool->base = base;
        pool->integral = h.number_integral != 0;
        pool->count = f->constant_count;
        pool->constants = xdi_allocate(p, pool->count, sizeof(*pool->constants));
        xxbyte_lua_local *locals = xdi_allocate(p, f->local_count, sizeof(*locals));
        xxdecompiler_parameter *params = xdi_allocate(p, f->num_params, sizeof(*params));
        if (p->status != XXDECOMPILER_OK || f->max_stack_size < f->num_params ||
            xxbyte_lua_get_constants_ex(base, size, &h, f, 0, pool->constants, pool->count, saved, saved_count) != XXBYTE_STATUS_OK ||
            xxbyte_lua_get_locals(base, size, &h, f, 0, locals, f->local_count, saved, saved_count) != XXBYTE_STATUS_OK) return false;
        xxdecompiler_method m = {0};
        m.family = XXDECOMPILER_FAMILY_LUA;
        m.mode = h.mode;
        m.name = pool->name;
        m.return_type = (xxdecompiler_type){XXDECOMPILER_TYPE_OBJECT, "object"};
        m.parameter_count = f->num_params;
        m.parameters = params;
        for (size_t j = 0; j < m.parameter_count; ++j) {
            params[j].type = m.return_type;
            if (j < f->local_count && !locals[j].start_pc) params[j].name = xdi_lua_local(p, base, &locals[j]);
            if (!params[j].name) params[j].name = xdi_argument_name(p, j);
        }
        m.code = base + f->code_offset;
        m.code_size = (size_t)f->code_count * h.instruction_size;
        m.max_stack = m.registers_size = f->max_stack_size;
        m.resolve_context = pool;
        m.resolve = xdi_lua_resolve;
        if (f->prototype_count) xdi_lua_bindings(p, &h, f, locals, pools, &m);
        if (!xdi_module_method(p, i, base, &m, f->is_vararg != 0, false)) return false;
    }
    return true;
}
