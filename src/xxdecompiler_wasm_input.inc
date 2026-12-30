/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * WebAssembly core module. The function index space includes imports, but
 * only functions with a code body have an entry in the public inventory. */
typedef struct xdi_wasm {
    xxdecompiler_symbol *functions, *globals;
    size_t function_count, global_count;
} xdi_wasm;

static bool xdi_wasm_resolve(void *context, xxdecompiler_symbol_kind kind, uint32_t index, xxdecompiler_symbol *symbol)
{
    const xdi_wasm *wasm = context;
    if (kind == XXDECOMPILER_SYMBOL_METHOD && index < wasm->function_count) *symbol = wasm->functions[index];
    else if (kind == XXDECOMPILER_SYMBOL_FIELD && index < wasm->global_count) *symbol = wasm->globals[index];
    else return false;
    return true;
}

static const char *xdi_wasm_name(xxdecompiler_program *p, const xxbyte_wasm_module *module, xxbyte_wasm_string s)
{
    const char *text = (const char *)module->data + s.offset;
    return xdi_module_name(text, s.size) ? xdi_copy(p, text, s.size) : NULL;
}

static xxdecompiler_type xdi_wasm_type(xxbyte_operand type, unsigned *flags)
{
    if (type.kind == XXBYTE_WASM_INDEX_VALTYPE) {
        if (type.value == XXBYTE_WASM_TYPE_I32) return (xxdecompiler_type){XXDECOMPILER_TYPE_I4, "i32"};
        if (type.value == XXBYTE_WASM_TYPE_I64) return (xxdecompiler_type){XXDECOMPILER_TYPE_I8, "i64"};
        *flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        if (type.value == XXBYTE_WASM_TYPE_F32) return (xxdecompiler_type){XXDECOMPILER_TYPE_F4, "f32"};
        if (type.value == XXBYTE_WASM_TYPE_F64) return (xxdecompiler_type){XXDECOMPILER_TYPE_F8, "f64"};
        return (xxdecompiler_type){XXDECOMPILER_TYPE_UNSUPPORTED, "v128"};
    }
    *flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    return (xxdecompiler_type){XXDECOMPILER_TYPE_UNSUPPORTED, "ref"};
}

static bool xdi_wasm_signature(xxdecompiler_program *p, const xxbyte_wasm_module *module, const xxbyte_wasm_type *t, xxdecompiler_symbol *s)
{
    xxbyte_operand op;
    if (t->form != XXBYTE_WASM_FORM_FUNC) return true;
    s->flags = XXDECOMPILER_METHOD_STATIC;
    s->parameter_count = t->param_count;
    xxdecompiler_type *params = xdi_allocate(p, s->parameter_count, sizeof(*params));
    if (s->parameter_count && !params) return false;
    uint32_t offset = t->params_offset;
    for (size_t j = 0; j < s->parameter_count; ++j) {
        if (xxbyte_wasm_module_value_type(module, &offset, &op) != XXBYTE_STATUS_OK) return false;
        params[j] = xdi_wasm_type(op, &s->flags);
    }
    s->parameters = params;
    s->type = (xxdecompiler_type){XXDECOMPILER_TYPE_VOID, "void"};
    if (t->result_count == 1) {
        offset = t->results_offset;
        if (xxbyte_wasm_module_value_type(module, &offset, &op) != XXBYTE_STATUS_OK) return false;
        s->type = xdi_wasm_type(op, &s->flags);
    } else if (t->result_count > 1) {
        s->flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        s->type = (xxdecompiler_type){XXDECOMPILER_TYPE_UNSUPPORTED, "multiple"};
    }
    return true;
}

static bool xdi_wasm_body(xxdecompiler_program *p, const xxbyte_wasm_module *module, xdi_wasm *w, uint32_t i)
{
    const xxbyte_wasm_func *f = &module->functions[i];
    const uint8_t *start = module->data + f->body_offset;
    const xxdecompiler_symbol *s = &w->functions[i];
    xxbyte_wasm_function_body body;
    if (!f->body_size || xxbyte_wasm_parse_function_body(start, f->body_size, &body) != XXBYTE_STATUS_OK ||
        !body.code_size || start[f->body_size - 1] != 0x0b) return false;
    xxdecompiler_method m = {0};
    m.family = XXDECOMPILER_FAMILY_WASM;
    m.resolve = xdi_wasm_resolve;
    m.resolve_context = w;
    m.name = s->name;
    m.flags = s->flags;
    m.return_type = s->type;
    m.parameter_count = s->parameter_count;
    xxdecompiler_parameter *params = xdi_allocate(p, m.parameter_count, sizeof(*params));
    if (m.parameter_count && !params) return false;
    m.parameters = params;
    for (uint32_t j = 0; j < m.parameter_count; ++j) {
        xxbyte_wasm_string text;
        params[j].type = s->parameters[j];
        if (xxbyte_wasm_module_raw_name(module, XXBYTE_WASM_NAME_LOCAL, i, j, &text))
            params[j].name = xdi_wasm_name(p, module, text);
        if (!params[j].name) params[j].name = xdi_argument_name(p, j);
    }
    m.local_count = body.local_count;
    xxdecompiler_type *types = xdi_allocate(p, m.local_count, sizeof(*types));
    if (m.local_count && !types) return false;
    m.locals = types;
    uint32_t offset = body.locals_offset, written = 0;
    for (size_t j = 0; j < body.local_group_count; ++j) {
        uint32_t count;
        xxbyte_operand op;
        if (xxbyte_wasm_local_group_next(start, f->body_size, &body, &offset, &count, &op) != XXBYTE_STATUS_OK ||
            count > body.local_count - written) return false;
        xxdecompiler_type type = xdi_wasm_type(op, &m.flags);
        for (size_t k = 0; k < count; ++k) types[written++] = type;
    }
    m.code = start + body.code_offset;
    m.code_size = body.code_size;
    return written == body.local_count && xdi_module_method(p, i - module->imported_function_count, module->data, &m, false, false);
}

/* A generated C function gets memory and global parameters for its
 * transitive callees too. Propagate both requirements back along direct
 * calls, including cycles. Imports retain their declared signatures. */
typedef struct xdi_wasm_edge {
    struct xdi_wasm_edge *next;
    uint32_t caller;
} xdi_wasm_edge;

static bool xdi_wasm_state(xxdecompiler_program *p, xdi_wasm *w, uint32_t imports)
{
    xdi_wasm_edge **users = xdi_allocate(p, w->function_count, sizeof(*users));
    uint32_t *queue = xdi_allocate(p, p->count, sizeof(*queue));
    if (p->status != XXDECOMPILER_OK) return false;
    for (uint32_t i = imports; i < w->function_count; ++i) {
        xxdecompiler_method *m = &p->views[i - imports].method;
        for (size_t offset = 0; offset < m->code_size;) {
            xxbyte_instruction d;
            if (xxbyte_decode(XXBYTE_FAMILY_WASM, 0, m->code + offset, m->code_size - offset, offset, &d) != XXBYTE_STATUS_OK || !d.size) {
                w->functions[i].flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
                break;
            }
            if (d.opcode >= 0x28 && d.opcode <= 0x3f) w->functions[i].flags |= XDC_WASM_MEMORY;
            if (d.opcode == 0x23 || d.opcode == 0x24) {
                if ((uint64_t)d.operands[0].value >= w->global_count) return false;
                w->functions[i].flags |= XDC_WASM_GLOBALS;
            }
            if (d.opcode == 0x10) {
                uint32_t target = (uint32_t)d.operands[0].value;
                if (target >= w->function_count) return false;
                if (target >= imports) {
                    xdi_wasm_edge *edge = xdi_allocate(p, 1, sizeof(*edge));
                    if (!edge) return false;
                    edge->next = users[target];
                    edge->caller = i;
                    users[target] = edge;
                }
            }
            offset += d.size;
        }
    }
    for (unsigned bit = XDC_WASM_MEMORY; bit <= XDC_WASM_GLOBALS; bit <<= 1) {
        size_t n = 0;
        for (uint32_t i = imports; i < w->function_count; ++i)
            if (w->functions[i].flags & bit) queue[n++] = i;
        for (size_t j = 0; j < n; ++j)
            for (xdi_wasm_edge *e = users[queue[j]]; e; e = e->next)
                if (!(w->functions[e->caller].flags & bit)) {
                    w->functions[e->caller].flags |= bit;
                    queue[n++] = e->caller;
                }
    }
    for (uint32_t i = imports; i < w->function_count; ++i)
        p->views[i - imports].method.flags |= w->functions[i].flags;
    return true;
}

static bool xdi_wasm_views(xxdecompiler_program *p, const xxbyte_wasm_module *module)
{
    if (module->function_count < module->imported_function_count ||
        module->body_count != module->function_count - module->imported_function_count) return false;
    xdi_wasm *w = xdi_allocate(p, 1, sizeof(*w));
    xxdecompiler_symbol *types = xdi_allocate(p, module->type_count, sizeof(*types));
    if (!w || (module->type_count && !types)) return false;
    w->function_count = module->function_count;
    w->global_count = module->global_count;
    w->functions = xdi_allocate(p, w->function_count, sizeof(*w->functions));
    w->globals = xdi_allocate(p, w->global_count, sizeof(*w->globals));
    if (p->status != XXDECOMPILER_OK || !xdi_module_views(p, module->body_count)) return false;
    for (uint32_t i = 0; i < module->type_count; ++i)
        if (!xdi_wasm_signature(p, module, &module->types[i], &types[i])) return false;
    for (uint32_t i = 0; i < w->function_count; ++i) {
        const xxbyte_wasm_func *f = module->functions + i;
        if (f->type >= module->type_count || module->types[f->type].form != XXBYTE_WASM_FORM_FUNC) return false;
        w->functions[i] = types[f->type];
        if (f->import != XXBYTE_WASM_NONE) {
            if (f->import >= module->import_count) return false;
            w->functions[i].name = xdi_wasm_name(p, module, module->imports[f->import].field_name);
        }
    }
    for (uint32_t i = 0; i < w->global_count; ++i) {
        uint32_t offset = module->globals[i].type_offset;
        xxbyte_operand op;
        if (xxbyte_wasm_module_value_type(module, &offset, &op) != XXBYTE_STATUS_OK) return false;
        w->globals[i].type = xdi_wasm_type(op, &w->globals[i].flags);
    }
    for (uint32_t i = 0; i < module->export_count; ++i) {
        const xxbyte_wasm_export *e = &module->exports[i];
        if (e->kind == XXBYTE_WASM_EXTERNAL_FUNC) {
            if (e->index >= w->function_count) return false;
            if (!w->functions[e->index].name) w->functions[e->index].name = xdi_wasm_name(p, module, e->name);
        } else if (e->kind == XXBYTE_WASM_EXTERNAL_GLOBAL) {
            if (e->index >= w->global_count) return false;
            w->globals[e->index].name = xdi_wasm_name(p, module, e->name);
        }
    }
    for (uint32_t i = 0; i < w->function_count; ++i) {
        xxbyte_wasm_string text;
        if (!w->functions[i].name && xxbyte_wasm_module_raw_name(module, XXBYTE_WASM_NAME_FUNCTION, 0, i, &text))
            w->functions[i].name = xdi_wasm_name(p, module, text);
        if (!w->functions[i].name) w->functions[i].name = xdi_function_name(p, i);
    }
    for (uint32_t i = module->imported_function_count; i < w->function_count; ++i)
        if (!xdi_wasm_body(p, module, w, i)) return false;
    return xdi_wasm_state(p, w, module->imported_function_count);
}

static bool xdi_read_wasm(xxdecompiler_program *p, const uint8_t *base, size_t size)
{
    xxbyte_wasm_module module;
    xxbyte_status status = xxbyte_wasm_module_parse(base, size, &module);
    bool ok = status == XXBYTE_STATUS_OK && xdi_wasm_views(p, &module);
    if (status == XXBYTE_STATUS_OUT_OF_MEMORY) p->status = XXDECOMPILER_OUT_OF_MEMORY;
    xxbyte_wasm_module_free(&module);
    return ok;
}
