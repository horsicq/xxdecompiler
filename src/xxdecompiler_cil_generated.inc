/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * Roslyn delegate factories and iterator state machines. These are file
 * patterns: a raw method does not have the other bodies, field owners and
 * nested type identities needed to verify them. */
typedef struct xdi_generated_op {
    uint32_t op, arg, offset, size;
} xdi_generated_op;
typedef struct xdi_generated {
    const xxdecompiler_program *program;
    const xdi_net_program *net;
    const xdi_net_signature *factory_signature;
    xxdecompiler_method outer;
    uint32_t owner, helper;
    struct { uint32_t field, parameter; } captures[32];
    size_t count, remaining;
    const xxdecompiler_options *limits;
    xdc_buffer out;
} xdi_generated;

static bool xdi_generated_decode(xdi_generated *g, const xxdecompiler_method *m, xdi_generated_op *ops, size_t capacity, size_t *count)
{
    size_t offset = 0;
    *count = 0;
    if (!m->code || !m->code_size || m->exception_handler_count) return false;
    while (offset < m->code_size) {
        xxbyte_instruction ins;
        if (*count == capacity || !g->remaining ||
            xxbyte_decode(XXBYTE_FAMILY_DOTNET, m->mode, m->code + offset, m->code_size - offset, offset, &ins) != XXBYTE_STATUS_OK || !ins.size)
            return false;
        --g->remaining;
        ops[(*count)++] = (xdi_generated_op){ins.opcode, ins.operand_count ? (uint32_t)ins.operands[0].value : 0, (uint32_t)offset, ins.size};
        offset += ins.size;
    }
    return true;
}

static const xdi_net_field *xdi_generated_field(const xdi_generated *g, uint32_t token)
{
    uint32_t rid = token & 0xffffffu;
    return token >> 24 == 4 && rid && rid <= g->net->field_count ? g->net->fields + rid - 1 : NULL;
}

static bool xdi_generated_nested(const xdi_generated *g, uint32_t token)
{
    size_t i = dn_type_index(g->net, token);
    return i < g->net->type_def_count && g->net->types[i].resolution_scope == g->owner;
}

static bool xdi_generated_number(const xdi_generated_op *x, int32_t n)
{
    if (x->op >= 0x15 && x->op <= 0x1e) return (int32_t)x->op - 0x16 == n;
    return (x->op == 0x1f && (int8_t)x->arg == n) || (x->op == 0x20 && (int32_t)x->arg == n);
}

static uint32_t xdi_generated_argument(const xdi_generated_op *x)
{
    if (x->op >= 2 && x->op <= 5) return x->op - 2;
    return x->op == 0x0e || x->op == 0xfe09 ? x->arg : UINT32_MAX;
}

/* The object left by newobj is initialized from outer parameters. There
 * must be exactly one assignment per captured field. */
static bool xdi_generated_capture(xdi_generated *g, const xdi_generated_op *ops, size_t end, size_t *at)
{
    while (*at + 3 <= end && ops[*at].op == 0x25) {
        const xdi_generated_op *x = ops + *at;
        uint32_t slot = xdi_generated_argument(x + 1);
        uint32_t first = (g->outer.flags & XXDECOMPILER_METHOD_STATIC) ? 0 : 1;
        const xdi_net_field *field = xdi_generated_field(g, x[2].arg);
        if (!field || x[2].op != 0x7d || field->owner_token != g->helper || (field->flags & 0x10) ||
            slot < first || slot - first >= g->outer.parameter_count || g->count == 32 ||
            strcmp(field->type.name, g->factory_signature->parameters[slot - first].name)) return false;
        for (size_t j = 0; j < g->count; ++j)
            if (g->captures[j].field == field->token) return false;
        g->captures[g->count].field = field->token;
        g->captures[g->count++].parameter = slot - first;
        *at += 3;
    }
    return true;
}

/* Project a straight-line expression/body onto a static method. Replace
 * loads of the hidden receiver's verified fields by the original arguments,
 * then let the CIL backend check the evaluation stack and generate C#. */
static bool xdi_generated_body(xdi_generated *g, const xxdecompiler_method *inner, const xdi_generated_op *ops, size_t n,
                               const xxdecompiler_type *yield_type)
{
    xxdecompiler_method m = *inner;
    xxdecompiler_parameter params[64];
    char names[64][64];
    xxdecompiler_result result = {0};
    xxdecompiler_options options = *g->limits;
    xdc_buffer code;
    bool ok = false;
    if (g->outer.parameter_count > 32 || m.parameter_count > 32 || !n || m.generic_parameter_count) return false;
    /* A non-generic IEnumerable boxes scalar values at the current
     * store. C# supplies the same conversion at yield return. */
    if (yield_type && yield_type->kind == XXDECOMPILER_TYPE_OBJECT && yield_type->name && !strcmp(yield_type->name, "object") &&
        n > 1 && ops[n - 1].op == 0x8c) {
        size_t token = dn_type_index(g->net, ops[n - 1].arg);
        if (token >= g->net->type_count) return false;
        yield_type = &g->program->net_types[token].type;
        if (yield_type->kind < XXDECOMPILER_TYPE_BOOL || yield_type->kind > XXDECOMPILER_TYPE_F8) return false;
        --n;
    }
    for (size_t i = 0; i < g->outer.parameter_count; ++i) {
        char *name = xdc_parameter_name(&g->outer, i);
        if (!name || strlen(name) >= sizeof(names[i]) || *name == '@') { free(name); return false; }
        memcpy(names[i], name, strlen(name) + 1);
        free(name);
        params[i] = (xxdecompiler_parameter){g->outer.parameters[i].type, names[i]};
    }
    if (!yield_type) {
        xdc_append(&g->out, "    return (");
        for (size_t i = 0; i < m.parameter_count; ++i) {
            size_t slot = g->outer.parameter_count + i;
            snprintf(names[slot], sizeof(names[slot]), "item%zu", i);
            for (size_t j = 0; j < slot; ++j) if (!strcmp(names[slot], names[j])) return false;
            params[slot] = (xxdecompiler_parameter){m.parameters[i].type, names[slot]};
            xdc_printf(&g->out, "%s%s", i ? ", " : "", names[slot]);
        }
        xdc_append(&g->out, ") =>\n    {\n");
    }
    xdc_buffer_init(&code, 65536);
    for (size_t i = 0; i < n; ++i) {
        const xdi_generated_op *x = ops + i;
        uint32_t slot = xdi_generated_argument(x);
        if (slot != UINT32_MAX) {
            if (!(inner->flags & XXDECOMPILER_METHOD_STATIC) && !slot) {
                if (++i >= n || ops[i].op != 0x7b) goto done;
                size_t j = 0;
                while (j < g->count && g->captures[j].field != ops[i].arg) ++j;
                if (j == g->count) goto done;
                slot = g->captures[j].parameter;
            } else {
                if (!(inner->flags & XXDECOMPILER_METHOD_STATIC)) --slot;
                if (slot >= inner->parameter_count) goto done;
                slot += (uint32_t)g->outer.parameter_count;
            }
            const char load[] = {0x0e, (char)slot};
            xdc_append_n(&code, load, 2);
        } else {
            /* No branch offsets or stores through an aliased argument may
             * survive instruction replacement. The final ret is supplied
             * below, including for a yield expression ending at stfld. */
            if ((x->op >= 0x2a && x->op <= 0x45) || x->op == 0x0f || x->op == 0x10 || x->op == 0xfe0a ||
                x->op == 0xfe0b || x->op == 0xdd || x->op == 0xde || x->op == 0x27) goto done;
            xdc_append_n(&code, (const char *)inner->code + x->offset, x->size);
        }
    }
    xdc_append_n(&code, "\x2a", 1);
    if (code.status) goto done;
    m.owner = g->outer.owner;
    m.name = "GeneratedBody";
    m.flags = XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_NAMED_PARAMETERS | (m.flags & XXDECOMPILER_METHOD_INIT_LOCALS);
    m.parameters = params;
    m.parameter_count += g->outer.parameter_count;
    m.parameter_metadata = NULL;
    m.code = (const uint8_t *)code.data;
    m.code_size = code.size;
    if (yield_type) {
        m.return_type = *yield_type;
        m.locals = NULL;
        m.local_count = 0;
    }
    options.syntax = XXDECOMPILER_SYNTAX_ILSPY;
    if (xxdecompiler_decompile_method(&m, &options, &result) != XXDECOMPILER_OK) goto done;
    if (result.source_size < 2) goto done;
    const char *line = strstr(result.source, "\n{\n"), *end = result.source + result.source_size - 2;
    if (!line || strcmp(end, "}\n")) goto done;
    line += 3;
    bool yielded = false;
    while (line < end) {
        const char *next = memchr(line, '\n', (size_t)(end - line));
        if (!next) goto done;
        if (yield_type) {
            if (strncmp(line, "    return ", 11) || next + 1 != end) goto done;
            xdc_append(&g->out, "    yield ");
            line += 4;
            yielded = true;
        } else xdc_append(&g->out, "    ");
        xdc_append_n(&g->out, line, (size_t)(next - line) + 1);
        line = next + 1;
    }
    if (!yield_type) xdc_append(&g->out, "    };\n");
    ok = !yield_type || yielded;
done:
    xxdecompiler_result_free(&result);
    xdc_buffer_free(&code);
    return ok;
}

static bool xdi_generated_member(const xdi_generated *g, uint32_t token, const char *owner, const char *name)
{
    size_t index = xdi_net_resolve_token(g->net, token);
    if (index >= g->net->method_count) return false;
    const xdi_net_method *m = g->net->methods + index;
    size_t type = dn_type_index(g->net, m->owner_token);
    return type < g->net->type_count && g->net->types[type].is_framework_reference &&
           !m->signature.parameter_count && !strcmp(m->info.type_name, owner) && !strcmp(m->info.name, name);
}

/* Never discard arbitrary code just because a class has a compiler-like
 * name. An empty display-class constructor calls Object and returns. */
static bool xdi_generated_init(xdi_generated *g, size_t index, uint32_t state)
{
    xdi_generated_op ops[9];
    size_t n;
    if (index >= g->net->method_def_count || g->net->methods[index].owner_token != g->helper ||
        strcmp(g->net->methods[index].info.name, ".ctor") ||
        !xdi_generated_decode(g, &g->program->views[index].method, ops, 9, &n) || n < 3 || ops[0].op != 2 || ops[1].op != 0x28 ||
        !xdi_generated_member(g, ops[1].arg, "System.Object", ".ctor") || ops[n - 1].op != 0x2a) return false;
    if (!state) return n == 3 && !g->net->methods[index].signature.parameter_count;
    if ((n != 6 && n != 9) || ops[2].op != 2 || ops[3].op != 3 || ops[4].op != 0x7d || ops[4].arg != state) return false;
    if (n == 6) return true;
    const xdi_net_field *thread = xdi_generated_field(g, ops[7].arg);
    return ops[5].op == 2 && ops[6].op == 0x28 && ops[7].op == 0x7d && thread && thread->owner_token == g->helper &&
           !strcmp(thread->name, "<>l__initialThreadId") &&
           xdi_generated_member(g, ops[6].arg, "System.Environment", "get_CurrentManagedThreadId");
}

static bool xdi_generated_singleton(xdi_generated *g, uint32_t field)
{
    size_t index = dn_type_index(g->net, g->helper), n;
    if (index >= g->net->type_def_count) return false;
    const xdi_net_class *helper = g->net->types + index;
    for (uint32_t rid = helper->method_begin; rid < helper->method_end; ++rid) {
        if (!rid || rid > g->net->method_def_count) return false;
        const xdi_net_method *m = g->net->methods + rid - 1;
        if (m->owner_token != g->helper || strcmp(m->info.name, ".cctor")) continue;
        xdi_generated_op ops[3];
        return xdi_generated_decode(g, &g->program->views[rid - 1].method, ops, 3, &n) && n == 3 &&
               ops[0].op == 0x73 && ops[1].op == 0x80 && ops[1].arg == field && ops[2].op == 0x2a &&
               xdi_generated_init(g, xdi_net_resolve_token(g->net, ops[0].arg), 0);
    }
    return false;
}

static bool xdi_delegate_signature(const xdi_generated *g, const xdi_net_method *make, const xdi_net_method *target)
{
    size_t index = dn_type_index(g->net, make->owner_token);
    if (index >= g->net->type_count) return false;
    const xdi_net_class *owner = g->net->types + index;
    const xdi_net_signature *s = &target->signature;
    if (index < g->net->type_def_count) {
        const char *parent = xdi_net_type_name(g->net, owner->extends_token);
        if (!parent || strcmp(parent, "System.MulticastDelegate")) return false;
        for (uint32_t rid = owner->method_begin; rid < owner->method_end; ++rid) {
            if (!rid || rid > g->net->method_def_count) return false;
            const xdi_net_method *invoke = g->net->methods + rid - 1;
            if (invoke->owner_token == owner->token && !strcmp(invoke->info.name, "Invoke"))
                return !strcmp(invoke->info.signature, target->info.signature);
        }
        return false;
    }
    if (owner->generic_definition) index = dn_type_index(g->net, owner->generic_definition);
    if (index >= g->net->type_count || !g->net->types[index].is_framework_reference) return false;
    const char *name = g->net->types[index].name;
    bool returns = s->return_type.element_type != 1;
    if (returns ? strncmp(name, "System.Func`", 12) : strcmp(name, "System.Action") && strncmp(name, "System.Action`", 14))
        return false;
    if (owner->generics.count != s->parameter_count + (returns ? 1u : 0u)) return false;
    for (size_t j = 0; j < owner->generics.count; ++j) {
        const xdi_net_type *arg = j < s->parameter_count ? s->parameters + j : &s->return_type;
        if (strcmp(owner->generics.names[j], arg->name)) return false;
    }
    return true;
}

static bool xdi_delegate_factory(xdi_generated *g, const xdi_generated_op *ops, size_t n, size_t function)
{
    size_t i = 0, end = n - 1;
    const bool cached = ops[0].op == 0x7e && ops[1].op == 0x25;
    if (ops[end].op != 0x2a || function + 2 >= n || ops[function + 1].op != 0x73) return false;
    size_t fn = xdi_net_resolve_token(g->net, ops[function].arg);
    size_t ctor = xdi_net_resolve_token(g->net, ops[function + 1].arg);
    if (fn >= g->net->method_count || ctor >= g->net->method_count) return false;
    const xdi_net_method *target = g->net->methods + fn, *make = g->net->methods + ctor;
    const xxdecompiler_method *body = &g->program->views[fn].method;
    const char *delegate = g->program->views[ctor].method.owner;
    if (!delegate || strcmp(delegate, g->outer.return_type.name) || strcmp(make->info.name, ".ctor") ||
        !make->signature.has_this || make->signature.parameter_count != 2 || make->signature.parameters[0].element_type != 0x1c ||
        make->signature.parameters[1].element_type != 0x18 || target->signature.generic || !target->signature.supported ||
        !xdi_delegate_signature(g, make, target))
        return false;
    if (cached) {
        if (g->limits->max_blocks < 3) { g->out.status = XXDECOMPILER_LIMIT_REACHED; return false; }
        const xdi_net_field *cache = xdi_generated_field(g, ops[0].arg);
        if (n < 10 || !cache || !(cache->flags & 0x10) || !xdi_generated_nested(g, cache->owner_token) ||
            strcmp(cache->type.name, make->info.type_name) || (ops[2].op != 0x2d && ops[2].op != 0x3a) ||
            ops[2].arg != ops[end].offset || ops[3].op != 0x26 || ops[end - 2].op != 0x25 ||
            ops[end - 1].op != 0x80 || ops[end - 1].arg != cache->token) return false;
        i = 4;
        end -= 2;
    }
    if (function + 2 != end || i >= function) return false;
    g->helper = target->owner_token;
    if (target->info.name[0] == '<' && strstr(target->info.name, ">b__")) {
        bool direct = g->helper == g->owner && !target->signature.has_this;
        if (!direct && !xdi_generated_nested(g, g->helper)) return false;
        /* Either a singleton holding no captures or a freshly allocated
         * display class initialized from this factory's arguments. */
        const xdi_generated_op *receiver = ops + i++;
        if (direct) {
            if (receiver->op != 0x14) return false;
        } else if (receiver->op == 0x7e) {
            const xdi_net_field *singleton = xdi_generated_field(g, receiver->arg);
            if (!singleton || singleton->owner_token != g->helper || !(singleton->flags & 0x10) ||
                singleton->type.token != g->helper || !xdi_generated_singleton(g, singleton->token)) return false;
        } else if (receiver->op == 0x73) {
            size_t init = xdi_net_resolve_token(g->net, receiver->arg);
            if (!xdi_generated_init(g, init, 0) || !xdi_generated_capture(g, ops, function, &i)) return false;
        } else return false;
        xdi_generated_op code[256];
        size_t count;
        return i == function && ops[function].op == 0xfe06 && target->info.is_executable && (direct || target->signature.has_this) &&
               xdi_generated_decode(g, body, code, 256, &count) && count >= 2 && code[count - 1].op == 0x2a &&
               xdi_generated_body(g, body, code, count - 1, NULL);
    }

    /* A method group refers to its original method; do not inline it. */
    char *receiver = NULL;
    if (!target->signature.has_this) {
        if (ops[i++].op != 0x14 || ops[function].op != 0xfe06) return false;
        receiver = xdc_type_name((xxdecompiler_type){XXDECOMPILER_TYPE_OBJECT, body->owner}, XXDECOMPILER_CSHARP);
    } else {
        uint32_t slot = xdi_generated_argument(ops + i++);
        uint32_t first = (g->outer.flags & XXDECOMPILER_METHOD_STATIC) ? 0 : 1;
        if (ops[function].op == 0xfe07 && (i >= function || ops[i++].op != 0x25)) return false;
        if (slot < first) receiver = xdi_net_initializer_copy("this");
        else if (slot - first < g->outer.parameter_count) receiver = xdc_parameter_name(&g->outer, slot - first);
    }
    char *name = xdc_identifier(body->name, XXDECOMPILER_CSHARP);
    bool ok = i == function && receiver && name && !(body->flags & XXDECOMPILER_METHOD_CONSTRUCTOR);
    if (ok) xdc_printf(&g->out, "    return %s.%s;\n", receiver, name);
    free(receiver);
    free(name);
    return ok;
}

/* The parameter copy made by GetEnumerator has the same name without
 * the <>3__ prefix. Match the precise source and destination field tokens. */
static bool xdi_iterator_copies(xdi_generated *g, const xxdecompiler_method *get)
{
    if (!g->count) return true;
    xdi_generated_op ops[256];
    size_t n;
    if (!get || !xdi_generated_decode(g, get, ops, 256, &n)) return false;
    for (size_t j = 0; j < g->count; ++j) {
        const xdi_net_field *from = xdi_generated_field(g, g->captures[j].field);
        if (!from || strncmp(from->name, "<>3__", 5)) return false;
        size_t i;
        for (i = 0; i + 2 < n; ++i) {
            if (ops[i].op != 2 || ops[i + 1].op != 0x7b || ops[i + 1].arg != from->token || ops[i + 2].op != 0x7d) continue;
            const xdi_net_field *to = xdi_generated_field(g, ops[i + 2].arg);
            if (!to || to->owner_token != g->helper || strcmp(to->name, from->name + 5) || strcmp(to->type.name, from->type.name)) return false;
            g->captures[j].field = to->token;
            break;
        }
        if (i + 2 >= n) return false;
    }
    return true;
}

static bool xdi_iterator_factory(xdi_generated *g, const xdi_generated_op *factory, size_t count)
{
    size_t i = 2, n, index = dn_type_index(g->net, g->helper);
    const xxdecompiler_method *move = NULL, *get = NULL, *dispose = NULL;
    if (index >= g->net->type_def_count || factory[count - 1].op != 0x2a ||
        !xdi_generated_capture(g, factory, count - 1, &i) || i != count - 1) return false;
    const xdi_net_class *helper = g->net->types + index;
    for (uint32_t rid = helper->method_begin; rid < helper->method_end; ++rid) {
        if (!rid || rid > g->net->method_def_count) return false;
        const xdi_net_method *candidate = g->net->methods + rid - 1;
        const xxdecompiler_method *method = &g->program->views[rid - 1].method;
        if (candidate->owner_token != g->helper || !candidate->signature.has_this || method->parameter_count) continue;
        if (!strcmp(method->name, "MoveNext") && method->return_type.kind == XXDECOMPILER_TYPE_BOOL) move = method;
        else if (!strcmp(method->name, "System.IDisposable.Dispose")) dispose = method;
        else if (strstr(method->name, "Generic.IEnumerable<") && strstr(method->name, ">.GetEnumerator")) get = method;
    }
    if (!move || !dispose || !xdi_iterator_copies(g, get)) return false;
    xdi_generated_op code[1024], cleanup[4];
    size_t cleanup_count;
    if (!xdi_generated_decode(g, move, code, 1024, &n) || n < 12 ||
        !xdi_generated_decode(g, dispose, cleanup, 4, &cleanup_count)) return false;
    if (code[0].op != 2 || code[1].op != 0x7b || code[2].op != 0x0a || code[3].op != 6) return false;
    const xdi_net_field *state = xdi_generated_field(g, code[1].arg);
    if (!state || state->owner_token != g->helper || strcmp(state->name, "<>1__state") || state->type.element_type != 8) return false;
    if (!xdi_generated_init(g, xdi_net_resolve_token(g->net, factory[1].arg), state->token)) return false;
    /* A cleanup with side effects needs a finally region and must not be dropped. */
    if (!(cleanup_count == 1 && cleanup[0].op == 0x2a) &&
        !(cleanup_count == 4 && cleanup[0].op == 2 && xdi_generated_number(cleanup + 1, -2) &&
          cleanup[2].op == 0x7d && cleanup[2].arg == state->token && cleanup[3].op == 0x2a)) return false;
    uint32_t targets[128];
    size_t states;
    i = 5;
    if (code[4].op == 0x45) {
        xxbyte_instruction dispatch;
        if (xxbyte_decode(XXBYTE_FAMILY_DOTNET, move->mode, move->code + code[4].offset, code[4].size,
                          code[4].offset, &dispatch) != XXBYTE_STATUS_OK || !dispatch.table_count || dispatch.table_count > 128) return false;
        states = dispatch.table_count;
        for (size_t j = 0; j < states; ++j) {
            int64_t key, target;
            if (xxbyte_switch_entry(&dispatch, (uint32_t)j, &key, &target) != XXBYTE_STATUS_OK ||
                key != (int64_t)j || target < 0 || (uint64_t)target >= move->code_size) return false;
            targets[j] = (uint32_t)target;
        }
    } else {
        /* Zero or one yield uses a test chain instead of switch. */
        if (code[4].op != 0x2c && code[4].op != 0x39) return false;
        targets[0] = code[4].arg;
        states = 1;
        if (code[i].op == 6 && xdi_generated_number(code + i + 1, 1) &&
            (code[i + 2].op == 0x2e || code[i + 2].op == 0x3b)) {
            targets[states++] = code[i + 2].arg;
            i += 3;
        }
    }
    if (!xdi_generated_number(code + i, 0) || code[i + 1].op != 0x2a) return false;
    i += 2;
    if (states + 2 > g->limits->max_blocks) { g->out.status = XXDECOMPILER_LIMIT_REACHED; return false; }
    uint32_t current = 0;
    for (size_t j = 0; j < states; ++j) {
        /* Every resumption starts with the same transition to running.
         * Targets must account for the complete body in source order. */
        if (i + 5 > n || code[i].offset != targets[j] || code[i].op != 2 || !xdi_generated_number(code + i + 1, -1) ||
            code[i + 2].op != 0x7d || code[i + 2].arg != state->token) return false;
        i += 3;
        if (j + 1 == states) {
            if (i + 2 != n || !xdi_generated_number(code + i, 0) || code[i + 1].op != 0x2a) return false;
            if (states == 1) xdc_append(&g->out, "    yield break;\n");
            return true;
        }
        if (code[i++].op != 2) return false;
        size_t first = i;
        while (i < n && code[i].op != 0x7d) ++i;
        if (i + 6 > n || i == first) return false;
        const xdi_net_field *field = xdi_generated_field(g, code[i].arg);
        if (!field || field->owner_token != g->helper || strcmp(field->name, "<>2__current") ||
            (current && current != field->token)) return false;
        current = field->token;
        const xxdecompiler_type *type = &g->program->net_fields[(current & 0xffffffu) - 1].type;
        if (code[i + 1].op != 2 || !xdi_generated_number(code + i + 2, (int32_t)j + 1) ||
            code[i + 3].op != 0x7d || code[i + 3].arg != state->token ||
            !xdi_generated_number(code + i + 4, 1) || code[i + 5].op != 0x2a ||
            !xdi_generated_body(g, move, code + first, i - first, type)) return false;
        i += 6;
    }
    return false;
}

static xxdecompiler_status xdi_generated_factory(const xxdecompiler_program *program, size_t index,
                                                 const xxdecompiler_options *limits, xxdecompiler_result *result, bool *handled)
{
    xdi_generated g = {0};
    xdi_generated_op factory[128];
    size_t n, function = SIZE_MAX;
    g.program = program;
    g.net = program->net;
    g.factory_signature = &g.net->methods[index].signature;
    g.outer = program->views[index].method;
    g.owner = g.net->methods[index].owner_token;
    g.limits = limits;
    g.remaining = limits->max_instructions;
    if (!result || g.outer.return_type.kind != XXDECOMPILER_TYPE_OBJECT || !g.outer.return_type.name ||
        (g.outer.flags & XXDECOMPILER_METHOD_CONSTRUCTOR) ||
        limits->max_instructions > XDC_METHOD_MAX_INSTRUCTIONS || limits->max_blocks > 65536 ||
        limits->max_output_bytes > 256u * 1024u * 1024u ||
        !xdi_generated_decode(&g, &g.outer, factory, 128, &n) || n < 3) return XXDECOMPILER_OK;
    bool iterator = false;
    if (xdi_generated_number(factory, -2) && factory[1].op == 0x73) {
        size_t ctor = xdi_net_resolve_token(g.net, factory[1].arg);
        if (ctor < g.net->method_def_count) {
            const xdi_net_method *make = g.net->methods + ctor;
            g.helper = make->owner_token;
            iterator = xdi_generated_nested(&g, g.helper) && !strcmp(make->info.name, ".ctor") &&
                       strstr(make->info.type_name, ">d__") && make->signature.parameter_count == 1 &&
                       make->signature.parameters[0].element_type == 8 &&
                       (!strcmp(g.outer.return_type.name, "System.Collections.IEnumerable") ||
                        !strncmp(g.outer.return_type.name, "System.Collections.Generic.IEnumerable<",
                                 sizeof("System.Collections.Generic.IEnumerable<") - 1));
        }
    }
    for (size_t i = 1; !iterator && i + 1 < n; ++i)
        if ((factory[i].op == 0xfe06 || factory[i].op == 0xfe07) && factory[i + 1].op == 0x73) { function = i; break; }
    if (!iterator && function == SIZE_MAX) return XXDECOMPILER_OK;
    *handled = true;
    memset(result, 0, sizeof(*result));
    if (limits->syntax == XXDECOMPILER_SYNTAX_DEFAULT) {
        g.outer.flags &= ~XXDECOMPILER_METHOD_NAMED_PARAMETERS;
        if (!(g.outer.flags & XXDECOMPILER_METHOD_VIRTUAL)) g.outer.flags &= ~XXDECOMPILER_METHOD_ACCESS_MASK;
    }
    xdc_buffer_init(&g.out, limits->max_output_bytes);
    bool ok = !(g.outer.flags & XXDECOMPILER_METHOD_UNSUPPORTED) && xdc_method_declaration(&g.out, &g.outer) && xdc_append(&g.out, "\n{\n") &&
              (iterator ? xdi_iterator_factory(&g, factory, n) : xdi_delegate_factory(&g, factory, n, function)) &&
              xdc_append(&g.out, "}\n");
    if (!ok || g.out.status) {
        xxdecompiler_status status = g.out.status ? g.out.status : !g.remaining ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED;
        xdc_buffer_free(&g.out);
        return xdc_fail(result, status, 0, "CIL %s is outside the supported factory shapes",
                        iterator ? "iterator state machine" : "delegate or lambda");
    }
    result->source = g.out.data;
    result->source_size = g.out.size;
    return result->status = XXDECOMPILER_OK;
}
