/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_JAVA_INITIALIZER_H
#define XXDECOMPILER_JAVA_INITIALIZER_H
#include "xxdecompiler_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The explicit constructor invocation precedes all declarations in Java.
 * Only argument expressions independent of generated locals can go here. */
typedef struct java_init_value {
    xxdecompiler_type type;
    const char *literal;
    size_t length;
    bool dex_zero;
    char expression[128];
} java_init_value;

static bool java_static_block(const xxdecompiler_method *m)
{
    return (m->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) && (m->flags & XXDECOMPILER_METHOD_STATIC);
}
static bool java_same_type(xxdecompiler_type a, xxdecompiler_type b)
{
    if (a.kind != b.kind) return false;
    return (a.kind != XXDECOMPILER_TYPE_OBJECT && a.kind != XXDECOMPILER_TYPE_ARRAY) ||
           (a.name && b.name && !strcmp(a.name, b.name));
}
static bool java_initializer_argument(xdc_buffer *out, const java_init_value *a, xxdecompiler_type target)
{
    if (a->type.kind == XXDECOMPILER_TYPE_VOID) return false;
    bool ref = target.kind >= XXDECOMPILER_TYPE_STRING && target.kind <= XXDECOMPILER_TYPE_ARRAY;
    const char *expr = a->expression;
    if (a->type.kind == XXDECOMPILER_TYPE_I4 && (!strcmp(expr, "0") || !strcmp(expr, "1"))) {
        if (target.kind == XXDECOMPILER_TYPE_BOOL) return xdc_append(out, expr[0] == '0' ? "false" : "true");
        if (ref && a->dex_zero) expr = "null"; /* DEX zero. */
    }
    if (!java_same_type(a->type, target)) {
        if (ref ? (a->type.kind < XXDECOMPILER_TYPE_STRING && strcmp(expr, "null")) :
                  (target.kind <= XXDECOMPILER_TYPE_BOOL || target.kind > XXDECOMPILER_TYPE_I4 ||
                   a->type.kind <= XXDECOMPILER_TYPE_BOOL || a->type.kind > XXDECOMPILER_TYPE_I4)) return false;
        char *type = xdc_type_name(target, XXDECOMPILER_JAVA);
        if (!type) return false;
        xdc_printf(out, "(%s)", type);
        free(type);
    }
    if (!a->literal) return *expr && xdc_append(out, expr);
    char *literal = xdc_string_literal(a->literal, a->length, XXDECOMPILER_JAVA);
    if (!literal) return false;
    bool ok = xdc_append(out, literal);
    free(literal);
    return ok;
}
static bool java_initializer_call(xdc_buffer *out, const xxdecompiler_method *m, const xxdecompiler_symbol *call,
                                  const java_init_value *const *values, size_t count)
{
    if (!call->name || strcmp(call->name, "<init>") || !call->owner || call->type.kind != XXDECOMPILER_TYPE_VOID ||
        (call->flags & (XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_UNSUPPORTED)) ||
        call->parameter_count != count || (count && !call->parameters)) return false;
    const bool self = !strcmp(call->owner, m->owner);
    if (!self && (!m->java_superclass || strcmp(call->owner, m->java_superclass))) return false;
    bool recursive = self && m->parameter_count == count;
    xdc_append(out, self ? "    this(" : "    super(");
    for (size_t i = 0; i < count; ++i) {
        if (recursive && !java_same_type(call->parameters[i], m->parameters[i].type)) recursive = false;
        if (i) xdc_append(out, ", ");
        if (!java_initializer_argument(out, values[i], call->parameters[i])) return false;
    }
    return !recursive && xdc_append(out, ");\n");
}
#endif
