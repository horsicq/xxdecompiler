/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * Optional typed expression scheduling for ILSpy syntax. The ordinary CIL
 * lowering has already validated this method. This second, transactional pass
 * retains exact C# expression types separately from CLI evaluation types.
 * Pending operands form an immutable expression DAG in original stack order.
 * An effect/exception barrier freezes all older, unconsumed values, and dup
 * freezes the entire stack. Thus neither calls nor mutable snapshots travel
 * across an intervening operation. Unsupported cases discard this candidate.
 */
typedef struct cil_compact_value {
    const char *text;
    xxdecompiler_type type;
    cil_kind kind;
    size_t id;
    bool materialized, is_null, is_this, effects, statement_expression;
} cil_compact_value;
typedef struct cil_compact {
    cil_context c;
    cil_compact_value *stack;
    size_t depth, bytes, count, capacity;
    char **strings;
    bool failed;
} cil_compact;
static xxdecompiler_type cil_compact_kind_type(cil_kind kind)
{
    xxdecompiler_type type = {XXDECOMPILER_TYPE_OBJECT, NULL};
    if (kind == CIL_I4) type.kind = XXDECOMPILER_TYPE_I4;
    else if (kind == CIL_I8) type.kind = XXDECOMPILER_TYPE_I8;
    else if (kind == CIL_F4) type.kind = XXDECOMPILER_TYPE_F4;
    else if (kind == CIL_F) type.kind = XXDECOMPILER_TYPE_F8;
    return type;
}
static const char *cil_compact_save(cil_compact *p, xdc_buffer *text)
{
    char **strings;
    const char *result;
    if (text->status || !text->data || p->bytes > p->c.options->max_output_bytes ||
        text->size + 1 > p->c.options->max_output_bytes - p->bytes) { p->failed = true; return ""; }
    if (p->count == p->capacity) {
        size_t capacity = p->capacity ? p->capacity * 2 : 64;
        strings = (char **)realloc(p->strings, capacity * sizeof(*strings));
        if (!strings) { p->failed = true; return ""; }
        p->strings = strings; p->capacity = capacity;
    }
    result = text->data;
    p->strings[p->count++] = text->data;
    p->bytes += text->size + 1;
    text->data = NULL;
    return result;
}
static const char *cil_compact_format(cil_compact *p, const char *format, ...)
{
    va_list args;
    int size;
    char *data;
    xdc_buffer text;
    va_start(args, format);
    size = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (size < 0 || (size_t)size >= p->c.options->max_output_bytes) { p->failed = true; return ""; }
    data = (char *)malloc((size_t)size + 1);
    if (!data) { p->failed = true; return ""; }
    va_start(args, format);
    (void)vsnprintf(data, (size_t)size + 1, format, args);
    va_end(args);
    memset(&text, 0, sizeof(text)); text.data = data; text.size = (size_t)size;
    { const char *result = cil_compact_save(p, &text); free(text.data); return result; }
}
static cil_compact_value cil_compact_value_new(cil_compact *p, xxdecompiler_type type, const char *text, bool effects)
{
    cil_compact_value value;
    memset(&value, 0, sizeof(value));
    value.text = text; value.type = type; value.kind = cil_type_kind(type);
    value.id = p->c.current; value.effects = effects;
    return value;
}
static const char *cil_compact_eval(cil_compact *p, cil_compact_value value)
{
    if (value.type.kind == XXDECOMPILER_TYPE_BOOL) return cil_compact_format(p, "(%s ? 1 : 0)", value.text);
    if (value.type.kind == XXDECOMPILER_TYPE_U4) return cil_compact_format(p, "unchecked((int)(%s))", value.text);
    if (value.type.kind == XXDECOMPILER_TYPE_U8) return cil_compact_format(p, "unchecked((long)(%s))", value.text);
    return value.text;
}
static const char *cil_compact_storage(cil_compact *p, xxdecompiler_type type, cil_compact_value value)
{
    char *name;
    const char *result;
    /* Exact types preserve overload resolution and member hiding. In
     * particular byte/int, unsigned/signed and object/string are not merged. */
    if (cil_same_type(type, value.type) && !value.is_null) return value.text;
    if ((type.kind == XXDECOMPILER_TYPE_I4 && value.type.kind == XXDECOMPILER_TYPE_U4) ||
        (type.kind == XXDECOMPILER_TYPE_I8 && value.type.kind == XXDECOMPILER_TYPE_U8)) return cil_compact_eval(p, value);
    if (type.kind == XXDECOMPILER_TYPE_BOOL) return cil_compact_format(p, "(%s != 0)", cil_compact_eval(p, value));
    name = xdc_type_name(type, XXDECOMPILER_CSHARP);
    if (!name) { p->failed = true; return ""; }
    if (value.kind == CIL_O) result = cil_compact_format(p, "((%s)(object)(%s))", name, value.text);
    else result = cil_compact_format(p, "unchecked((%s)(%s))", name, cil_compact_eval(p, value));
    free(name);
    return result;
}
static bool cil_compact_push(cil_compact *p, cil_compact_value value)
{
    if (p->depth >= p->c.method->max_stack) return false;
    p->stack[p->depth++] = value;
    return !p->failed;
}
static cil_compact_value cil_compact_pop(cil_compact *p)
{
    cil_compact_value empty;
    memset(&empty, 0, sizeof(empty));
    if (!p->depth) { p->failed = true; return empty; }
    return p->stack[--p->depth];
}
static bool cil_compact_freeze(cil_compact *p, size_t count)
{
    size_t i, j;
    for (i = 0; i < count; ++i) if (!p->stack[i].materialized) {
        cil_compact_value value = p->stack[i];
        const char *name = cil_compact_format(p, "__xdc_t%zu", value.id);
        char *type = xdc_type_name(value.type, XXDECOMPILER_CSHARP);
        if (!type) return false;
        xdc_printf(&p->c.declarations, "    %s %s = default(%s);\n", type, name, type);
        xdc_printf(p->c.body, "    %s = %s;\n", name, value.text);
        free(type);
        for (j = i; j < p->depth; ++j) if (p->stack[j].id == value.id) {
            p->stack[j].text = name; p->stack[j].materialized = true; p->stack[j].effects = false;
        }
    }
    return !p->failed && !p->c.body->status && !p->c.declarations.status;
}
static bool cil_compact_barrier(cil_compact *p, size_t consumed)
{
    return consumed <= p->depth && cil_compact_freeze(p, p->depth - consumed);
}
static const char *cil_compact_compare(cil_compact *p, cil_compact_value a, cil_compact_value b, unsigned comparison)
{
    static const char *const operators[] = {"==", ">=", ">", "<=", "<", "!=", ">=", ">", "<=", "<"};
    const char *left = cil_compact_eval(p, a), *right = cil_compact_eval(p, b);
    if (comparison > 9 || !cil_compatible(a.kind, b.kind)) { p->failed = true; return ""; }
    if (a.kind == CIL_O) {
        if (comparison == 0 || comparison == 5) {
            if (a.is_null || b.is_null) return cil_compact_format(p, "%sSystem.Object.ReferenceEquals(%s, null)", comparison == 0 ? "" : "!", a.is_null ? b.text : a.text);
            return cil_compact_format(p, "%sSystem.Object.ReferenceEquals(%s, %s)", comparison == 5 ? "!" : "", a.text, b.text);
        }
        if (comparison == 7 && b.is_null) return cil_compact_format(p, "!System.Object.ReferenceEquals(%s, null)", a.text);
        p->failed = true; return "";
    }
    if (comparison >= 6 && cil_integer(a.kind)) {
        const char *type = a.kind == CIL_I4 ? "uint" : "ulong";
        return cil_compact_format(p, "(unchecked((%s)(%s)) %s unchecked((%s)(%s)))", type, left, operators[comparison], type, right);
    }
    if (comparison >= 6 && cil_floating(a.kind)) {
        static const char *const inverse[] = {"<", "<=", ">", ">="};
        return cil_compact_format(p, "!((%s) %s (%s))", left, inverse[comparison - 6], right);
    }
    return cil_compact_format(p, "((%s) %s (%s))", left, operators[comparison], right);
}
static bool cil_compact_call(cil_compact *p, uint32_t opcode)
{
    xxdecompiler_symbol symbol;
    cil_compact_value value, receiver;
    bool construct = opcode == 0x73, is_static, get, set, indexer;
    size_t i, base, consumed;
    char *owner, *name;
    xdc_buffer text;
    if (!cil_resolve(&p->c, XXDECOMPILER_SYMBOL_METHOD, &symbol)) return false;
    is_static = !construct && (symbol.flags & XXDECOMPILER_METHOD_STATIC) != 0;
    consumed = symbol.parameter_count + (construct || is_static ? 0u : 1u);
    if (!cil_compact_barrier(p, consumed)) return false;
    base = p->depth - symbol.parameter_count;
    memset(&receiver, 0, sizeof(receiver));
    if (!construct && !is_static) receiver = p->stack[base - 1];
    owner = cil_owner(&p->c, symbol.owner);
    get = !construct && (symbol.flags & XXDECOMPILER_SYMBOL_PROPERTY_GET) != 0;
    set = !construct && (symbol.flags & XXDECOMPILER_SYMBOL_PROPERTY_SET) != 0;
    indexer = (symbol.flags & XXDECOMPILER_SYMBOL_INDEXER) != 0;
    name = xdc_identifier(get || set ? symbol.property_name : symbol.name, XXDECOMPILER_CSHARP);
    if (!owner || !name) { free(owner); free(name); return false; }
    xdc_buffer_init(&text, p->c.options->max_output_bytes);
    if (construct) xdc_printf(&text, "new %s(", owner);
    else if (is_static) xdc_printf(&text, "%s.%s", owner, name);
    else if (opcode == 0x28 && receiver.is_this && (symbol.flags & XXDECOMPILER_SYMBOL_BASE_MEMBER))
        xdc_printf(&text, "base%s%s", indexer ? "" : ".", indexer ? "" : name);
    else {
        xxdecompiler_type owner_type = {XXDECOMPILER_TYPE_OBJECT, symbol.owner};
        const char *object = cil_compact_storage(p, owner_type, receiver);
        xdc_printf(&text, indexer ? "%s" : "%s.%s", object, name);
    }
    if (!construct) {
        if (indexer) xdc_append(&text, "[");
        else if (!(get || set)) xdc_append(&text, "(");
    }
    for (i = 0; i < symbol.parameter_count - (set ? 1u : 0u); ++i) {
        if (i) xdc_append(&text, ", ");
        xdc_append(&text, cil_compact_storage(p, symbol.parameters[i], p->stack[base + i]));
    }
    if (construct || !(get || set)) xdc_append(&text, ")");
    else if (indexer) xdc_append(&text, "]");
    if (set) {
        xdc_append(&text, " = ");
        xdc_append(&text, cil_compact_storage(p, symbol.parameters[i], p->stack[base + i]));
    }
    p->depth -= consumed;
    if (construct || symbol.type.kind != XXDECOMPILER_TYPE_VOID) {
        xxdecompiler_type type = symbol.type;
        if (construct) { type.kind = XXDECOMPILER_TYPE_OBJECT; type.name = symbol.owner; }
        value = cil_compact_value_new(p, type, cil_compact_save(p, &text), true);
        value.statement_expression = construct || !(get || set);
        free(owner); free(name); xdc_buffer_free(&text);
        return cil_compact_push(p, value);
    }
    xdc_printf(p->c.body, "    %s;\n", text.data ? text.data : "");
    free(owner); free(name); xdc_buffer_free(&text);
    return !p->failed && !p->c.body->status;
}
static bool cil_compact_binary(cil_compact *p, uint32_t op)
{
    static const char *const operators[] = {"+", "-", "*", "/", "/", "%", "%", "&", "|", "^", "<<", ">>", ">>"};
    cil_compact_value a, b, value;
    bool checked = op >= 0xd6, unsigned_op = op == 0x5c || op == 0x5e || op == 0x64 || op == 0xd7 || op == 0xd9 || op == 0xdb;
    bool shift = op >= 0x62 && op <= 0x64;
    const char *operator_text, *left, *right, *expression;
    if ((checked || (op >= 0x5b && op <= 0x5e)) && !cil_compact_barrier(p, 2)) return false;
    b = cil_compact_pop(p); a = cil_compact_pop(p);
    operator_text = checked ? (op <= 0xd7 ? "+" : op <= 0xd9 ? "*" : "-") : operators[op - 0x58];
    left = cil_compact_eval(p, a); right = cil_compact_eval(p, b);
    if (unsigned_op) {
        const char *type = a.kind == CIL_I4 ? "uint" : "ulong";
        const char *rhs = shift ? right : cil_compact_format(p, "unchecked((%s)(%s))", type, right);
        expression = cil_compact_format(p, "unchecked((%s)%s(unchecked((%s)(%s)) %s %s))", cil_kind_name(a.kind),
                                        checked ? "checked" : "unchecked", type, left, operator_text, rhs);
    } else if (a.kind == CIL_F4 && b.kind == CIL_F4)
        expression = cil_compact_format(p, "(float)((%s) %s (%s))", left, operator_text, right);
    else expression = cil_compact_format(p, "%s((%s) %s (%s))", checked ? "checked" : "unchecked", left, operator_text, right);
    value = cil_compact_value_new(p, cil_compact_kind_type(b.kind == CIL_F ? CIL_F : a.kind), expression, a.effects || b.effects || checked || (op >= 0x5b && op <= 0x5e));
    return cil_compact_push(p, value);
}
static bool cil_compact_convert(cil_compact *p, uint32_t op)
{
    xxdecompiler_type type = {XXDECOMPILER_TYPE_I4, NULL};
    bool checked = false, unsigned_source = false;
    cil_compact_value input, value;
    const char *source, *expression;
    char *target;
    switch (op) {
        case 0x67: type.kind = XXDECOMPILER_TYPE_I1; break;
        case 0x68: type.kind = XXDECOMPILER_TYPE_I2; break;
        case 0x69: type.kind = XXDECOMPILER_TYPE_I4; break;
        case 0x6a: type.kind = XXDECOMPILER_TYPE_I8; break;
        case 0x6b: type.kind = XXDECOMPILER_TYPE_F4; break;
        case 0x6c: type.kind = XXDECOMPILER_TYPE_F8; break;
        case 0x6d: type.kind = XXDECOMPILER_TYPE_U4; break;
        case 0x6e: type.kind = XXDECOMPILER_TYPE_U8; break;
        case 0xd1: type.kind = XXDECOMPILER_TYPE_U2; break;
        case 0xd2: type.kind = XXDECOMPILER_TYPE_U1; break;
        case 0x76: type.kind = XXDECOMPILER_TYPE_F8; unsigned_source = true; break;
        case 0x82: case 0xb3: type.kind = XXDECOMPILER_TYPE_I1; checked = true; unsigned_source = op == 0x82; break;
        case 0x83: case 0xb5: type.kind = XXDECOMPILER_TYPE_I2; checked = true; unsigned_source = op == 0x83; break;
        case 0x84: case 0xb7: type.kind = XXDECOMPILER_TYPE_I4; checked = true; unsigned_source = op == 0x84; break;
        case 0x85: case 0xb9: type.kind = XXDECOMPILER_TYPE_I8; checked = true; unsigned_source = op == 0x85; break;
        case 0x86: case 0xb4: type.kind = XXDECOMPILER_TYPE_U1; checked = true; unsigned_source = op == 0x86; break;
        case 0x87: case 0xb6: type.kind = XXDECOMPILER_TYPE_U2; checked = true; unsigned_source = op == 0x87; break;
        case 0x88: case 0xb8: type.kind = XXDECOMPILER_TYPE_U4; checked = true; unsigned_source = op == 0x88; break;
        case 0x89: case 0xba: type.kind = XXDECOMPILER_TYPE_U8; checked = true; unsigned_source = op == 0x89; break;
        default: return false;
    }
    if (checked && !cil_compact_barrier(p, 1)) return false;
    input = cil_compact_pop(p);
    source = cil_compact_eval(p, input);
    if ((unsigned_source && cil_integer(input.kind)) || (op == 0x6e && input.kind == CIL_I4))
        source = cil_compact_format(p, "unchecked((%s)(%s))", input.kind == CIL_I4 ? "uint" : "ulong", source);
    target = xdc_type_name(type, XXDECOMPILER_CSHARP);
    if (!target) return false;
    if (!checked && cil_same_type(type, input.type)) expression = input.text;
    else expression = cil_compact_format(p, "%s((%s)(%s))", checked ? "checked" : "unchecked", target, source);
    free(target);
    value = cil_compact_value_new(p, type, expression, input.effects || checked);
    return cil_compact_push(p, value);
}
static bool cil_compact_field(cil_compact *p, uint32_t op)
{
    xxdecompiler_symbol symbol;
    cil_compact_value input, receiver, output;
    bool store = op == 0x7d || op == 0x80, is_static = op == 0x7e || op == 0x80;
    char *owner, *name;
    const char *text;
    if (!cil_resolve(&p->c, XXDECOMPILER_SYMBOL_FIELD, &symbol) || !cil_compact_barrier(p, (store ? 1u : 0u) + (is_static ? 0u : 1u))) return false;
    memset(&input, 0, sizeof(input)); memset(&receiver, 0, sizeof(receiver));
    if (store) input = cil_compact_pop(p);
    if (!is_static) receiver = cil_compact_pop(p);
    owner = cil_owner(&p->c, symbol.owner); name = xdc_identifier(symbol.name, XXDECOMPILER_CSHARP);
    if (!owner || !name) { free(owner); free(name); return false; }
    if (is_static) text = cil_compact_format(p, "%s.%s", owner, name);
    else {
        xxdecompiler_type type = {XXDECOMPILER_TYPE_OBJECT, symbol.owner};
        text = cil_compact_format(p, "%s.%s", cil_compact_storage(p, type, receiver), name);
    }
    free(owner); free(name);
    if (store) { xdc_printf(p->c.body, "    %s = %s;\n", text, cil_compact_storage(p, symbol.type, input)); return !p->failed; }
    output = cil_compact_value_new(p, symbol.type, text, true);
    return cil_compact_push(p, output);
}
static bool cil_compact_edge(cil_compact *p, cil_block *block, size_t target)
{
    size_t i;
    cil_cfg_edge *edge;
    if (block->edge_count == 2) return false;
    edge = block->edges + block->edge_count++;
    edge->target = target;
    edge->copies_start = block->body.size;
    for (i = 0; i < p->depth; ++i) xdc_printf(&block->body, "    __xdc_b%zu_s%zu = %s;\n", target, i, cil_compact_eval(p, p->stack[i]));
    edge->copies_end = block->body.size;
    return !p->failed && !block->body.status;
}
static bool cil_compact_instruction(cil_compact *p, cil_block *block, bool *terminated)
{
    const xxbyte_instruction *ins = &p->c.instructions[p->c.current].decoded;
    uint32_t op = ins->opcode;
    size_t index, target;
    xxdecompiler_type type;
    cil_compact_value a, b, value;
    const char *text;
    char name[64];
    *terminated = false;
    if (!op) return true;
    if ((op >= 0x02 && op <= 0x05) || op == 0x0e || op == 0xfe09) {
        index = op <= 0x05 ? op - 0x02 : (size_t)ins->operands[0].value;
        if (!cil_argument(&p->c, index, &type, name, sizeof(name))) return false;
        value = cil_compact_value_new(p, type, cil_compact_format(p, "%s", name), false);
        value.is_this = !index && !(p->c.method->flags & XXDECOMPILER_METHOD_STATIC);
        return cil_compact_push(p, value);
    }
    if ((op >= 0x06 && op <= 0x09) || op == 0x11 || op == 0xfe0c) {
        index = op <= 0x09 ? op - 0x06 : (size_t)ins->operands[0].value;
        type = cil_local_type(p->c.method->locals[index]);
        return cil_compact_push(p, cil_compact_value_new(p, type, cil_compact_format(p, "__xdc_l%zu", index), false));
    }
    if ((op >= 0x0a && op <= 0x0d) || op == 0x13 || op == 0xfe0e || op == 0x10 || op == 0xfe0b) {
        if (!cil_compact_barrier(p, 1)) return false;
        value = cil_compact_pop(p);
        if (op == 0x10 || op == 0xfe0b) {
            index = (size_t)ins->operands[0].value;
            if (!cil_argument(&p->c, index, &type, name, sizeof(name))) return false;
            text = name;
        } else {
            index = op <= 0x0d ? op - 0x0a : (size_t)ins->operands[0].value;
            type = cil_local_type(p->c.method->locals[index]);
            text = cil_compact_format(p, "__xdc_l%zu", index);
        }
        xdc_printf(p->c.body, "    %s = %s;\n", text, cil_compact_storage(p, type, value));
        return !p->failed;
    }
    if (op == 0x14) {
        type.kind = XXDECOMPILER_TYPE_OBJECT; type.name = NULL;
        value = cil_compact_value_new(p, type, "null", false); value.is_null = true;
        return cil_compact_push(p, value);
    }
    if (op >= 0x15 && op <= 0x20) {
        int64_t integer = op <= 0x1e ? (int64_t)op - 0x16 : ins->operands[0].value;
        type.kind = XXDECOMPILER_TYPE_I4; type.name = NULL;
        return cil_compact_push(p, cil_compact_value_new(p, type, cil_compact_format(p, "%" PRId32, (int32_t)integer), false));
    }
    if (op == 0x21) {
        type.kind = XXDECOMPILER_TYPE_I8; type.name = NULL;
        return cil_compact_push(p, cil_compact_value_new(p, type, cil_compact_format(p, "unchecked((long)0x%016" PRIx64 "UL)", (uint64_t)ins->operands[0].value), false));
    }
    if (op == 0x22 || op == 0x23) {
        type.kind = op == 0x22 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8; type.name = NULL;
        text = op == 0x22 ? cil_compact_format(p, "System.BitConverter.ToSingle(System.BitConverter.GetBytes(unchecked((int)0x%08" PRIx32 "u)), 0)", (uint32_t)ins->operands[0].value) :
            cil_compact_format(p, "System.BitConverter.Int64BitsToDouble(unchecked((long)0x%016" PRIx64 "UL))", (uint64_t)ins->operands[0].value);
        return cil_compact_push(p, cil_compact_value_new(p, type, text, false));
    }
    if (op == 0x25) {
        if (!cil_compact_freeze(p, p->depth)) return false;
        return cil_compact_push(p, p->stack[p->depth - 1]);
    }
    if (op == 0x26) {
        if (p->stack[p->depth - 1].effects && p->stack[p->depth - 1].statement_expression) {
            if (!cil_compact_barrier(p, 1)) return false;
            value = cil_compact_pop(p);
            xdc_printf(p->c.body, "    %s;\n", value.text);
            return !p->failed;
        }
        if (p->stack[p->depth - 1].effects && !cil_compact_freeze(p, p->depth)) return false;
        (void)cil_compact_pop(p); return !p->failed;
    }
    if (op == 0x28 || op == 0x6f || op == 0x73) return cil_compact_call(p, op);
    if ((op >= 0x58 && op <= 0x64) || (op >= 0xd6 && op <= 0xdb)) return cil_compact_binary(p, op);
    if (op == 0x65 || op == 0x66) {
        a = cil_compact_pop(p);
        value = cil_compact_value_new(p, cil_compact_kind_type(a.kind), cil_compact_format(p, "unchecked(%s(%s))", op == 0x65 ? "-" : "~", cil_compact_eval(p, a)), a.effects);
        return cil_compact_push(p, value);
    }
    if ((op >= 0x67 && op <= 0x6e) || op == 0x76 || (op >= 0x82 && op <= 0x8b) || (op >= 0xb3 && op <= 0xba) || (op >= 0xd1 && op <= 0xd5) || op == 0xe0)
        return cil_compact_convert(p, op);
    if (op >= 0xfe01 && op <= 0xfe05) {
        b = cil_compact_pop(p); a = cil_compact_pop(p);
        type.kind = XXDECOMPILER_TYPE_BOOL; type.name = NULL;
        text = cil_compact_compare(p, a, b, op == 0xfe01 ? 0 : op == 0xfe02 ? 2 : op == 0xfe03 ? 7 : op == 0xfe04 ? 4 : 9);
        return cil_compact_push(p, cil_compact_value_new(p, type, text, a.effects || b.effects));
    }
    if (op == 0x72) {
        xxdecompiler_symbol symbol;
        char *literal;
        if (!cil_resolve(&p->c, XXDECOMPILER_SYMBOL_STRING, &symbol)) return false;
        literal = xdc_string_literal(symbol.text, symbol.text_size, XXDECOMPILER_CSHARP);
        if (!literal) return false;
        text = cil_compact_format(p, "%s", literal); free(literal);
        type.kind = XXDECOMPILER_TYPE_STRING; type.name = NULL;
        return cil_compact_push(p, cil_compact_value_new(p, type, text, false));
    }
    if (op == 0x7b || op == 0x7d || op == 0x7e || op == 0x80) return cil_compact_field(p, op);
    if (op == 0x8e || op == 0x9a) {
        if (!cil_compact_barrier(p, op == 0x8e ? 1u : 2u)) return false;
        memset(&b, 0, sizeof(b));
        if (op == 0x9a) b = cil_compact_pop(p);
        a = cil_compact_pop(p);
        if (a.type.kind != XXDECOMPILER_TYPE_ARRAY || !a.type.name) return false;
        if (op == 0x8e) { type.kind = XXDECOMPILER_TYPE_I4; type.name = NULL; text = cil_compact_format(p, "%s.Length", a.text); }
        else {
            type.kind = XXDECOMPILER_TYPE_OBJECT; type.name = NULL;
            if (a.type.kind == XXDECOMPILER_TYPE_ARRAY && a.type.name) {
                size_t length = strlen(a.type.name);
                if (length >= 2 && !strcmp(a.type.name + length - 2, "[]")) {
                    type.name = cil_compact_format(p, "%.*s", (int)(length - 2), a.type.name);
                    if (!strcmp(type.name, "System.String") || !strcmp(type.name, "string")) { type.kind = XXDECOMPILER_TYPE_STRING; type.name = NULL; }
                }
            }
            text = cil_compact_format(p, "%s[%s]", a.text, cil_compact_eval(p, b));
        }
        return cil_compact_push(p, cil_compact_value_new(p, type, text, true));
    }
    if (op == 0x74 || op == 0x75) {
        xxdecompiler_symbol symbol; char *target_type;
        if (!cil_resolve(&p->c, XXDECOMPILER_SYMBOL_TYPE, &symbol) || !cil_compact_barrier(p, 1)) return false;
        a = cil_compact_pop(p); target_type = xdc_type_name(symbol.type, XXDECOMPILER_CSHARP);
        if (!target_type) return false;
        text = op == 0x75 ? cil_compact_format(p, "((object)(%s) as %s)", a.text, target_type) : cil_compact_format(p, "((%s)(object)(%s))", target_type, a.text);
        free(target_type);
        return cil_compact_push(p, cil_compact_value_new(p, symbol.type, text, true));
    }
    if (op == 0x2a) {
        if (p->c.method->return_type.kind == XXDECOMPILER_TYPE_VOID) xdc_append(p->c.body, "    return;\n");
        else { value = cil_compact_pop(p); xdc_printf(p->c.body, "    return %s;\n", cil_compact_storage(p, p->c.method->return_type, value)); }
        *terminated = true; return !p->failed;
    }
    if (cil_branch(op)) {
        unsigned branch = cil_branch_kind(op);
        if (!cil_target(&p->c, ins->operands[0].value, &target)) return false;
        *terminated = true;
        if (branch) {
            b = cil_compact_pop(p); memset(&a, 0, sizeof(a));
            if (branch >= 3) a = cil_compact_pop(p);
            if (!cil_compact_freeze(p, p->depth)) return false;
            block->source_end = block->body.size;
            block->condition_start = block->body.size;
            block->condition_effects = a.effects || b.effects;
            if (branch <= 2) {
                if (b.type.kind == XXDECOMPILER_TYPE_BOOL) text = branch == 1 ? cil_compact_format(p, "!(%s)", b.text) : b.text;
                else if (b.kind == CIL_O) text = cil_compact_format(p, "%sSystem.Object.ReferenceEquals(%s, null)", branch == 1 ? "" : "!", b.text);
                else text = cil_compact_format(p, "(%s %s 0)", cil_compact_eval(p, b), branch == 1 ? "==" : "!=");
            } else text = cil_compact_compare(p, a, b, branch == 3 ? 0 : branch - 3);
            xdc_append(&block->body, text);
            block->condition_end = block->body.size;
            if (!cil_compact_edge(p, block, p->c.instructions[target].block)) return false;
            return cil_compact_edge(p, block, p->c.instructions[p->c.current + 1].block);
        }
        if (!cil_compact_freeze(p, p->depth)) return false;
        block->source_end = block->body.size;
        return cil_compact_edge(p, block, p->c.instructions[target].block);
    }
    return false;
}
static bool cil_compact_body(cil_context *original, xdc_buffer *output)
{
    cil_compact p;
    xdc_buffer body;
    xxdecompiler_result diagnostic;
    size_t node, i;
    bool success = false;
    if (original->options->syntax != XXDECOMPILER_SYNTAX_ILSPY || original->method->exception_handler_count || original->block_count > 512 || original->compact_cache_failed) return false;
    memset(&p, 0, sizeof(p)); memset(&diagnostic, 0, sizeof(diagnostic));
    p.c = *original;
    p.c.compact = true;
    p.c.result = &diagnostic;
    p.c.status = XXDECOMPILER_OK;
    p.c.blocks = (cil_block *)calloc(original->block_count, sizeof(*p.c.blocks));
    p.c.instructions = (cil_ins *)malloc(original->instruction_count * sizeof(*p.c.instructions));
    p.stack = (cil_compact_value *)calloc(original->method->max_stack ? original->method->max_stack : 1, sizeof(*p.stack));
    xdc_buffer_init(&p.c.declarations, original->options->max_output_bytes);
    xdc_buffer_init(&body, original->options->max_output_bytes);
    if (!p.c.blocks || !p.c.instructions || !p.stack) goto done;
    memcpy(p.c.instructions, original->instructions, original->instruction_count * sizeof(*p.c.instructions));
    for (i = 0; i < original->method->local_count; ++i) {
        char *type = xdc_type_name(cil_local_type(original->method->locals[i]), XXDECOMPILER_CSHARP);
        if (!type) goto done;
        xdc_printf(&p.c.declarations, "    %s __xdc_l%zu = default(%s);\n", type, i, type); free(type);
    }
    for (node = 0; node < original->block_count; ++node) {
        cil_block *block = p.c.blocks + node;
        const cil_block *source = original->blocks + node;
        bool terminated = false;
        block->first = source->first; block->end = source->end; block->depth = source->depth; block->entry = source->entry; block->reached = source->reached;
        xdc_buffer_init(&block->body, original->options->max_output_bytes);
        if (!block->reached) continue;
        p.c.body = &block->body; p.depth = block->depth;
        for (i = 0; i < block->depth; ++i) {
            xxdecompiler_type type = cil_compact_kind_type(block->entry[i]);
            const char *name = cil_compact_format(&p, "__xdc_v%zu_s%zu", node, i);
            p.stack[i] = cil_compact_value_new(&p, type, name, false);
            p.stack[i].id = SIZE_MAX - i; p.stack[i].materialized = true;
            xdc_printf(&p.c.declarations, "    %s __xdc_b%zu_s%zu = default(%s);\n    %s %s = default(%s);\n", cil_kind_name(block->entry[i]), node, i,
                       cil_kind_name(block->entry[i]), cil_kind_name(block->entry[i]), name, cil_kind_name(block->entry[i]));
            xdc_printf(&block->body, "    %s = __xdc_b%zu_s%zu;\n", name, node, i);
        }
        for (i = block->first; i < block->end; ++i) {
            cil_ins *ins = p.c.instructions + i;
            p.c.current = i; p.c.pc = (uint32_t)ins->decoded.address;
            ins->source_start = block->body.size; ins->stack_before = p.depth;
            ins->expression_start = ins->expression_end = 0;
            if (!cil_compact_instruction(&p, block, &terminated) || p.failed || p.c.status || block->body.status || p.c.declarations.status) goto done;
            ins->source_end = block->body.size;
            if (!terminated || !cil_branch(ins->decoded.opcode)) block->source_end = block->body.size;
        }
        if (!terminated) {
            if (!cil_compact_freeze(&p, p.depth)) goto done;
            block->source_end = block->body.size;
            if (!cil_compact_edge(&p, block, p.c.instructions[block->end].block)) goto done;
        }
    }
    if (!cil_structured_body(&p.c, &body) || body.status || p.failed || p.c.declarations.status) goto done;
    xdc_append_n(output, p.c.declarations.data, p.c.declarations.size);
    xdc_append_n(output, body.data, body.size);
    success = !output->status;
done:
    if (p.c.blocks) for (i = 0; i < original->block_count; ++i) xdc_buffer_free(&p.c.blocks[i].body);
    for (i = 0; i < p.count; ++i) free(p.strings[i]);
    free(p.strings); free(p.stack); free(p.c.blocks); free(p.c.instructions);
    xdc_buffer_free(&p.c.declarations); xdc_buffer_free(&body);
    return success;
}
