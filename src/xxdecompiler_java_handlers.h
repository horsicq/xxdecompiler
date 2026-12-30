/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_JAVA_HANDLERS_H
#define XXDECOMPILER_JAVA_HANDLERS_H
#include "xxdecompiler_java_flow.h"
#include <stdlib.h>
#include <string.h>

/* JVM and DEX agree on ordered, half-open protected ranges. Internally
 * use instruction indexes so neither backend can land inside an operand. */
typedef struct java_clause {
    size_t first, end, handler, state;
    char *type;
    bool reached;
} java_clause;

typedef struct java_handlers {
    enum { JAVA_NO_HANDLERS, JAVA_CATCH, JAVA_FINALLY, JAVA_SYNCHRONIZED, JAVA_DISPATCH } kind;
    java_clause *clauses;
    size_t count, cleanup_end, enter, leave;
    size_t open_text, close_text;
} java_handlers;

static void java_handlers_free(java_handlers *h)
{
    for (size_t i = 0; i < h->count; ++i) free(h->clauses[i].type);
    free(h->clauses);
}

static bool java_exception_edges(const java_handlers *h)
{
    return h->kind == JAVA_CATCH || h->kind == JAVA_DISPATCH;
}

static size_t java_reference_slot(const xxbyte_instruction *d, bool store)
{
    unsigned op = d->opcode & 255, first = store ? 0x4b : 0x2a;
    if (op == (store ? 0x3a : 0x19)) return (size_t)d->operands[0].value;
    if (op >= first && op < first + 4) return op - first;
    return SIZE_MAX;
}

/* A lexical cleanup must not read or overwrite the catch temporary. */
static bool java_uses_slot(const xxbyte_instruction *d, bool dex, size_t slot)
{
    if (!dex) {
        unsigned op = d->opcode & 255;
        if (op >= 0x1a && op <= 0x2d) return (op - 0x1a) % 4 == slot;
        if (op >= 0x3b && op <= 0x4e) return (op - 0x3b) % 4 == slot;
        return ((op >= 0x15 && op <= 0x19) || (op >= 0x36 && op <= 0x3a) || op == 0x84) && (size_t)d->operands[0].value == slot;
    }
    for (uint32_t j = 0; j < d->operand_count; ++j) {
        const xxbyte_operand *o = d->operands + j;
        if (o->type == XXBYTE_OPERAND_REGISTER && (size_t)o->value == slot) return true;
        if (o->type == XXBYTE_OPERAND_REGISTER_RANGE && slot >= (size_t)o->value && slot - (size_t)o->value < o->extra) return true;
    }
    return false;
}

static bool java_return_op(const xxbyte_instruction *d, bool dex)
{
    return dex ? d->opcode >= 0x0e && d->opcode <= 0x11 : d->opcode >= 0xac && d->opcode <= 0xb1;
}

/* D8 starts protection at the first potentially throwing instruction.
 * Only cross scalar moves, constants and integer arithmetic that cannot
 * throw when finding the corresponding monitor-enter. */
static bool java_dex_monitor_prefix(unsigned op)
{
    if (op == 0 || (op >= 1 && op <= 9) || (op >= 0x12 && op <= 0x19)) return true;
    if (op >= 0xb0 && op <= 0xba) op -= 0x20; /* /2addr */
    if (op >= 0xd8 && op <= 0xe2) op -= 0x48; /* /lit8 */
    if (op >= 0xd0 && op <= 0xd7) op -= 0x40; /* /lit16 */
    return op >= 0x90 && op <= 0x9a && op != 0x93 && op != 0x94;
}

/* Prefer lexical syntax for straight, terminating arms. For a finally
 * require exactly the same cleanup on the normal and exceptional paths.
 * A monitor needs matching enter/exit operands and a catch-all cleanup
 * that releases that same lock and rethrows the original exception. */
static void java_handler_shape(java_handlers *h, const xxdecompiler_method *m, const xxbyte_instruction *const *ins, size_t n, bool dex)
{
    const java_clause *t = h->clauses;
    size_t target = t->handler;
    if (!target || !java_return_op(ins[target - 1], dex)) return;
    /* D8 can coalesce the two monitor-exit ranges across the return
     * and move-exception. The final throw must remain outside. */
    bool merged_monitor = dex && h->count == 1 && !t->type && target >= 3 && t->first <= target - 2 &&
                          t->end == target + 2 && n == target + 3;
    if (t->end > target && !merged_monitor) return;
    for (size_t i = 0; i < n; ++i) {
        const xxbyte_instruction *d = ins[i];
        if (d->group & (XXBYTE_GROUP_JUMP | XXBYTE_GROUP_CONDITIONAL | XXBYTE_GROUP_SWITCH | XXBYTE_GROUP_PAYLOAD)) return;
        if (i + 1 != target && i + 1 != n && (java_return_op(d, dex) || d->opcode == (dex ? 0x27 : 0xbf))) return;
    }
    if (t->type) {
        if (h->count == 1 && !t->first && (t->end == target || t->end + 1 == target) && java_return_op(ins[n - 1], dex))
            h->kind = JAVA_CATCH;
        return;
    }
    if (target + (dex ? 3 : 4) > n || ins[n - 1]->opcode != (dex ? 0x27 : 0xbf)) return;
    size_t caught;
    if (dex) {
        if (ins[target]->opcode != 0x0d) return;
        caught = (size_t)ins[target]->operands[0].value;
        if (caught != (size_t)ins[n - 1]->operands[0].value) return;
    } else {
        caught = java_reference_slot(ins[target], true);
        if (caught >= m->local_count || java_reference_slot(ins[n - 2], false) != caught) return;
    }
    size_t cleanup = n - target - (dex ? 2 : 3);
    size_t first = t->first;
    if (merged_monitor) {
        while (first && java_dex_monitor_prefix(ins[first - 1]->opcode)) --first;
        if (!first || ins[first - 1]->opcode != 0x1d) return;
    }
    if (first && ins[first - 1]->opcode == (dex ? 0x1d : 0xc2)) {
        if (h->count > 2 || cleanup != (dex ? 1u : 2u)) return;
        if (h->count == 2 && (t[1].type || t[1].handler != target || t[1].first != target || t[1].end > target + cleanup + 1)) return;
        size_t enter = first - 1, leave = merged_monitor ? target - 2 : t->end;
        if (!merged_monitor && ins[leave - 1]->opcode == (dex ? 0x1e : 0xc3)) --leave;
        if (leave >= target || leave <= enter || ins[leave]->opcode != (dex ? 0x1e : 0xc3)) return;
        size_t lock;
        if (dex) {
            lock = (size_t)ins[enter]->operands[0].value;
            if ((size_t)ins[leave]->operands[0].value != lock || ins[target + 1]->opcode != 0x1e ||
                (size_t)ins[target + 1]->operands[0].value != lock) return;
        } else {
            if (enter < 2 || ins[enter - 2]->opcode != 0x59 || ins[target + 2]->opcode != 0xc3) return;
            lock = java_reference_slot(ins[enter - 1], true);
            if (lock >= m->local_count || java_reference_slot(ins[leave - 1], false) != lock ||
                java_reference_slot(ins[target + 1], false) != lock) return;
        }
        if (lock == caught) return;
        for (size_t j = 0; j < target; ++j) {
            const xxbyte_instruction *d = ins[j];
            if (j != enter && j != leave && (d->opcode == (dex ? 0x1d : 0xc2) || d->opcode == (dex ? 0x1e : 0xc3))) return;
            if (j > enter && j < leave) {
                if (!dex && java_reference_slot(d, true) == lock) return;
                if (dex && d->operand_count && (size_t)d->operands[0].value == lock &&
                    !(d->group & XXBYTE_GROUP_CALL) && d->opcode != 0x1f && !(d->opcode >= 0x59 && d->opcode <= 0x6d)) return;
            }
        }
        h->kind = JAVA_SYNCHRONIZED;
        h->enter = enter;
        h->leave = leave;
        return;
    }
    if (h->count != 1 || t->end + cleanup >= target) return;
    for (size_t j = 0; j < cleanup; ++j) {
        const xxbyte_instruction *a = ins[t->end + j], *b = ins[target + 1 + j];
        if (a->size != b->size || memcmp(m->code + a->address, m->code + b->address, a->size) || java_uses_slot(a, dex, caught)) return;
    }
    h->kind = JAVA_FINALLY;
    h->cleanup_end = t->end + cleanup;
}

static xxdecompiler_status java_handlers_init(java_handlers *h, const xxdecompiler_method *m, const void *instructions, size_t stride,
                                               size_t n, const uint32_t *map, bool dex)
{
    size_t unit = dex ? 2 : 1;
    if (!m->exception_handler_count) return XXDECOMPILER_OK;
    if (m->flags & XXDECOMPILER_METHOD_CONSTRUCTOR) return XXDECOMPILER_UNSUPPORTED;
    if (m->exception_handler_count > UINT16_MAX || n > 16777216 / m->exception_handler_count) return XXDECOMPILER_LIMIT_REACHED;
    h->clauses = calloc(m->exception_handler_count, sizeof(*h->clauses));
    if (!h->clauses) return XXDECOMPILER_OUT_OF_MEMORY;
    h->count = m->exception_handler_count;
    h->kind = JAVA_DISPATCH;
    for (size_t i = 0; i < h->count; ++i) {
        java_clause *clause = h->clauses + i;
        const xxdecompiler_exception_handler *raw = m->exception_handlers + i;
        size_t start = raw->try_offset, length = raw->try_length, target = raw->handler_offset;
        if (raw->flags || raw->handler_length || !length || start >= m->code_size || length > m->code_size - start || target >= m->code_size ||
            start % unit || length % unit || target % unit) return XXDECOMPILER_INVALID_IMAGE;
        clause->first = map[start / unit];
        clause->end = start + length == m->code_size ? n : map[(start + length) / unit];
        clause->handler = map[target / unit];
        if (clause->first >= n || clause->end > n || clause->handler >= n) return XXDECOMPILER_INVALID_IMAGE;
        clause->state = target;
        if (raw->class_token_or_filter_offset != UINT32_MAX) {
            xxdecompiler_symbol symbol = {0};
            if (!m->resolve || !m->resolve(m->resolve_context, XXDECOMPILER_SYMBOL_TYPE, raw->class_token_or_filter_offset, &symbol) ||
                symbol.type.kind != XXDECOMPILER_TYPE_OBJECT || !symbol.type.name || !*symbol.type.name) return XXDECOMPILER_INVALID_IMAGE;
            clause->type = xdc_type_name(symbol.type, XXDECOMPILER_JAVA);
            if (!clause->type) return XXDECOMPILER_OUT_OF_MEMORY;
        }
    }
    const xxbyte_instruction **ins = calloc(n, sizeof(*ins));
    if (!ins) return XXDECOMPILER_OUT_OF_MEMORY;
    for (size_t i = 0; i < n; ++i) ins[i] = (const xxbyte_instruction *)((const uint8_t *)instructions + stride * i);
    java_handler_shape(h, m, ins, n, dex);
    free(ins);
    return XXDECOMPILER_OK;
}

static void java_handler_boundary(java_handlers *h, xdc_buffer *out, size_t index, bool leader, bool dex)
{
    if (h->kind == JAVA_DISPATCH) {
        /* Membership changes only at an endpoint or on a control edge. */
        for (size_t i = 0; !leader && i < h->count; ++i)
            leader = h->clauses[i].first == index || h->clauses[i].end == index;
        if (leader) xdc_printf(out, "            __xdc_ip = %zu;\n", index);
    } else if (h->kind == JAVA_FINALLY) {
        const char *indent = dex ? "    " : "        ";
        if (index == h->clauses->first) {
            h->open_text = out->size;
            xdc_printf(out, "%stry {\n", indent);
        }
        if (index == h->clauses->end) xdc_printf(out, "%s} finally {\n", indent);
        if (index == h->cleanup_end) {
            xdc_printf(out, "%s}\n", indent);
            h->close_text = out->size;
        }
    } else if (h->kind == JAVA_SYNCHRONIZED) {
        if (index == h->enter) h->open_text = out->size;
        if (index == h->leave + 1) h->close_text = out->size;
    }
}

static void java_lexical_statements(xdc_buffer *out, const xdc_buffer *body, const java_handlers *h, size_t begin, unsigned margin)
{
    java_block span = {.text = body, .begin = begin, .end = h->open_text};
    java_statements(out, &span, 1, margin);
    span.begin = h->open_text;
    span.end = h->close_text;
    java_statements(out, &span, 1, margin - 4);
    span.begin = h->close_text;
    span.end = body->size;
    java_statements(out, &span, 1, margin);
}

/* Re-throw the exact object, including a checked exception caught by an
 * enclosing protected range. No RuntimeException cast or wrapper object. */
static void java_dispatch_declarations(xdc_buffer *out, bool dex)
{
    xdc_append(out, "    class __xdc_Throw {\n"
                    "        @SuppressWarnings(\"unchecked\")\n"
                    "        <E extends java.lang.Throwable> java.lang.RuntimeException pass(java.lang.Throwable e) throws E { throw (E)e; }\n"
                    "    }\n"
                    "    int __xdc_ip = -1;\n");
    if (dex) xdc_append(out, "    java.lang.Throwable __xdc_caught = null;\n");
}

static void java_dispatch_catch(const java_handlers *h, xdc_buffer *out, bool dex)
{
    xdc_append(out, "        } catch (java.lang.Throwable __xdc_e) {\n");
    for (size_t i = 0; i < h->count; ++i) {
        const java_clause *t = h->clauses + i;
        if (!t->reached) continue;
        xdc_printf(out, "            if (__xdc_ip >= %zu && __xdc_ip < %zu", t->first, t->end);
        if (t->type) xdc_printf(out, " && __xdc_e instanceof %s", t->type);
        xdc_append(out, ") {\n");
        if (dex) xdc_printf(out, "                __xdc_caught = __xdc_e; __xdc_pc = %zu; continue;\n", t->state);
        else xdc_printf(out, "                __xdc_b%zu_s0 = __xdc_e; __xdc_state = %zu; continue __xdc_flow;\n", t->state, t->state);
        xdc_append(out, "            }\n");
    }
    xdc_append(out, "            throw new __xdc_Throw().pass(__xdc_e);\n        }\n");
}

#endif
