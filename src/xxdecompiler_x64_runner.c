/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_x64_runner.h>
#include "xxdecompiler_internal.h"
#include "xxdecompiler_types_internal.h"
#include "xxdecompiler_pseudoc_x64_machine.h"
#include "xxdecompiler_pseudoc_readonly.h"
#include "xxdecompiler_pseudoc_float_literal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status runner_error(xxdecompiler_result *r, xxdecompiler_status status, const char *message)
{
    xdc_fail(r, status, 0, "X64 runner: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "machine-source");
    snprintf(r->detail.category, sizeof(r->detail.category), "execution-model");
    snprintf(r->detail.missing_contract, sizeof(r->detail.missing_contract), "%s", message);
    return status;
}
#if XXDECOMPILER_ENABLE_X86
static bool runner_name(const char *name)
{
    if (!name || !*name) return false;
    static const char *const reserved[] = {
        "bool",          "true",          "false",         "size_t",         "ptrdiff_t",      "wchar_t",        "max_align_t", "offsetof",     "int8_t",
        "int16_t",       "int32_t",       "int64_t",       "uint8_t",        "uint16_t",       "uint32_t",       "uint64_t",    "int_least8_t", "int_least16_t",
        "int_least32_t", "int_least64_t", "uint_least8_t", "uint_least16_t", "uint_least32_t", "uint_least64_t", "int_fast8_t", "int_fast16_t", "int_fast32_t",
        "int_fast64_t",  "uint_fast8_t",  "uint_fast16_t", "uint_fast32_t",  "uint_fast64_t",  "intptr_t",       "uintptr_t",   "intmax_t",     "uintmax_t"};
    for (size_t i = 0; i < sizeof(reserved) / sizeof(*reserved); i++)
        if (!strcmp(name, reserved[i])) return false;
    if (name[0] == '_' || !strncmp(name, "INT", 3) || !strncmp(name, "UINT", 4)) return false;
    size_t length = 0;
    while (length < 1025 && name[length]) length++;
    if (length > 1024 || !strcmp(name, "machine") || !strcmp(name, "NAN") || !strcmp(name, "INFINITY") || !strncmp(name, "xdc_", 4) ||
        !strncmp(name, "xxdecompiler_", 13) || !strncmp(name, "X64_", 4) || !strncmp(name, "XXDECOMPILER_", 13) || !strncmp(name, "FLOAT", 5) ||
        !strcmp(name, "float4") || !strcmp(name, "float8") || !strcmp(name, "uint64_t") || !strcmp(name, "uint8_t") || !strcmp(name, "NULL"))
        return false;
    char *safe = xdc_identifier(name, XXDECOMPILER_C);
    bool ok = safe && !strcmp(safe, name);
    free(safe);
    return ok;
}
static bool runner_global_name(const char *name)
{
    if (!runner_name(name)) return false;
    static const char *const fields[] = {
        "kind",   "fault_code", "address", "target", "code",  "readonly_regions", "readonly_count", "model", "begin",  "bytes", "size", "user", "mxcsr",
        "rflags", "gpr",        "xmm",     "rip",    "event", "runtime",          "load",           "store", "divide", "ret"};
    for (size_t i = 0; i < sizeof(fields) / sizeof(*fields); i++)
        if (!strcmp(name, fields[i])) return false;
    return true;
}
typedef struct runner_print {
    const xxdecompiler_x64_runner *input;
    const xdc_type_graph *types;
    const xdc_ir_graph *graph, *facts;
    const xdc_x64_machine_program *program;
    unsigned char *needed;
    xdc_ir_id *work;
    xdc_buffer text;
    uint64_t globals;
    const char *error;
} runner_print;
static bool runner_fail(runner_print *p, const char *message)
{
    p->error = message;
    return false;
}
static xdc_ir_id rid(const runner_print *p, xdc_ir_id id)
{
    return xdc_ir_resolve(p->graph, id);
}
static bool mark(runner_print *p, xdc_ir_id id)
{
    id = rid(p, id);
    if (id == XDC_IR_NONE) return runner_fail(p, "invalid machine value");
    size_t count = 0;
    if (!p->needed[id]) {
        p->needed[id] = 1;
        p->work[count++] = id;
    }
    while (count) {
        const xdc_ir_node *n = p->graph->nodes + p->work[--count];
        if (n->type.bits && (!n->facts_reached || n->facts.defined != xdc_pc_width_mask(n->type.bits))) return runner_fail(p, "undefined machine result bits");
        for (size_t i = 0; i < n->input_count; i++) {
            xdc_ir_id at = rid(p, n->inputs[i]);
            if (at == XDC_IR_NONE) return runner_fail(p, "invalid machine input");
            if (!p->graph->nodes[at].type.bits || p->needed[at]) continue;
            p->needed[at] = 1;
            p->work[count++] = at;
        }
    }
    return true;
}
static bool different(runner_print *p, xdc_ir_id a, xdc_ir_id b)
{
    return rid(p, a) != rid(p, b);
}
static bool mark_state(runner_print *p, const xdc_x64_machine_step *s)
{
    for (unsigned i = 0; i < 16; i++) {
        if (different(p, s->before.gpr[i], s->after.gpr[i]) && !mark(p, s->after.gpr[i])) return false;
        if (different(p, s->before.xmm_low[i], s->after.xmm_low[i]) && !mark(p, s->after.xmm_low[i])) return false;
        if (different(p, s->before.xmm_high[i], s->after.xmm_high[i]) && !mark(p, s->after.xmm_high[i])) return false;
    }
    return !different(p, s->before.rflags, s->after.rflags) || mark(p, s->after.rflags);
}
static bool value(runner_print *p, xdc_ir_id id)
{
    id = rid(p, id);
    if (id == XDC_IR_NONE) return runner_fail(p, "unresolved machine expression");
    const xdc_ir_node *n = p->graph->nodes + id;
    if (n->op == XDC_IR_CONSTANT) return xdc_printf(&p->text, "UINT64_C(0x%" PRIx64 ")", n->immediate);
    return xdc_printf(&p->text, "xdc_v%u", id);
}
static bool binary(runner_print *p, const xdc_ir_node *n, const char *op)
{
    return xdc_append(&p->text, "(") && value(p, n->inputs[0]) && xdc_printf(&p->text, " %s ", op) && value(p, n->inputs[1]) && xdc_append(&p->text, ")");
}
static bool pure(runner_print *p, const xdc_ir_node *n)
{
    switch (n->op) {
        case XDC_IR_COPY:
        case XDC_IR_TRUNC:
        case XDC_IR_ZEXT:
        case XDC_IR_BITCAST: return value(p, n->inputs[0]);
        case XDC_IR_ADD: return binary(p, n, "+");
        case XDC_IR_SUB: return binary(p, n, "-");
        case XDC_IR_MUL: return binary(p, n, "*");
        case XDC_IR_AND: return binary(p, n, "&");
        case XDC_IR_OR: return binary(p, n, "|");
        case XDC_IR_XOR: return binary(p, n, "^");
        case XDC_IR_SHL:
        case XDC_IR_LSHR: {
            const xdc_ir_node *count = p->graph->nodes + rid(p, n->inputs[1]);
            if (!xdc_pc_bits_constant(count->facts) || count->facts.value >= n->type.bits) return runner_fail(p, "unproved machine shift count");
            return binary(p, n, n->op == XDC_IR_SHL ? "<<" : ">>");
        }
        case XDC_IR_EXTRACT: return n->immediate < 64 && xdc_append(&p->text, "(") && value(p, n->inputs[0]) && xdc_printf(&p->text, " >> %u)", (unsigned)n->immediate);
        case XDC_IR_INSERT: {
            unsigned bits = p->graph->nodes[n->inputs[1]].type.bits;
            if (n->immediate >= 64 || bits > 64 - n->immediate) return runner_fail(p, "invalid machine insertion");
            uint64_t mask = xdc_pc_width_mask(bits) << n->immediate;
            return xdc_append(&p->text, "((") && value(p, n->inputs[0]) && xdc_printf(&p->text, " & UINT64_C(0x%" PRIx64 ")) | (", ~mask) && value(p, n->inputs[1]) &&
                   xdc_printf(&p->text, " << %u))", (unsigned)n->immediate);
        }
        default: return runner_fail(p, "unsupported pure machine expression");
    }
}
static int store_global(runner_print *p, const xdc_ir_node *n)
{
    if (n->op != XDC_IR_STORE) return -1;
    const xdc_ir_node *address = p->graph->nodes + n->inputs[1];
    if (!xdc_pc_bits_constant(address->facts)) return -1;
    unsigned bits = p->graph->nodes[n->inputs[2]].type.bits;
    for (size_t i = 0; i < p->input->global_count; i++) {
        const xxdecompiler_source_global *g = p->input->globals + i;
        const xdc_type_node *t = xdc_type_get(p->types, xdc_type_unalias(p->types, g->type_ref - 1));
        if (g->address == address->facts.value && t->kind == XDC_TYPE_FLOAT && t->value_bits == bits && t->size == bits / 8 &&
            (t->float_format == XDC_FLOAT_BINARY32 || t->float_format == XDC_FLOAT_BINARY64))
            return (int)i;
    }
    return -1;
}
static bool float_value(runner_print *p, xdc_ir_id id, unsigned bits)
{
    const xdc_ir_node *n = p->facts->nodes + id;
    if (xdc_pc_bits_constant(n->facts)) {
        uint64_t raw = n->facts.value, abs = raw & xdc_pc_width_mask(bits - 1), sign = raw >> (bits - 1);
        uint64_t infinity = bits == 32 ? UINT64_C(0x7f800000) : UINT64_C(0x7ff0000000000000);
        uint64_t canonical = bits == 32 ? UINT64_C(0x7fc00000) : UINT64_C(0x7ff8000000000000);
        if (abs == infinity || abs == canonical) return xdc_printf(&p->text, "%s%s", sign ? "-" : "", abs == infinity ? "INFINITY" : "NAN");
        char literal[96];
        if (!xdc_float_literal(raw, bits, literal, sizeof(literal))) return runner_fail(p, "unrepresentable target float literal");
        return xdc_append(&p->text, literal);
    }
    return xdc_printf(&p->text, "FLOAT%u_BITS(", bits / 8) && value(p, id) && xdc_append(&p->text, ")");
}
static bool emit_node(runner_print *p, size_t id)
{
    const xdc_ir_node *n = p->graph->nodes + id;
    if (n->op == XDC_IR_STORE) {
        int global = store_global(p, n);
        if (global >= 0) p->globals |= UINT64_C(1) << (unsigned)global;
        if (global >= 0 && p->input->dialect == XXDECOMPILER_SOURCE_DISPLAY) {
            unsigned bits = p->graph->nodes[n->inputs[2]].type.bits;
            return xdc_printf(&p->text, "    %s = ", p->input->globals[global].name) && float_value(p, n->inputs[2], bits) && xdc_append(&p->text, ";\n");
        }
        return xdc_append(&p->text, "    if (!machine->runtime->store(machine, ") && value(p, n->inputs[1]) &&
               xdc_printf(&p->text, ", %u, ", p->graph->nodes[n->inputs[2]].type.bits / 8) && value(p, n->inputs[2]) &&
               xdc_append(&p->text, ")) return machine->event;\n");
    }
    if (n->op == XDC_IR_LOAD || n->op == XDC_IR_FP_DIV) {
        if (!xdc_printf(&p->text, "    uint64_t xdc_v%zu;\n    if (!machine->runtime->%s(machine, ", id, n->op == XDC_IR_LOAD ? "load" : "divide")) return false;
        if (n->op == XDC_IR_LOAD) {
            if (!value(p, n->inputs[1]) || !xdc_printf(&p->text, ", %u", n->type.bits / 8)) return false;
        } else if (!xdc_printf(&p->text, "%u, ", n->type.bits) || !value(p, n->inputs[1]) || !xdc_append(&p->text, ", ") || !value(p, n->inputs[2])) return false;
        if (!xdc_printf(&p->text, ", &xdc_v%zu)) return machine->event;\n", id)) return false;
        return n->type.bits == 64 || xdc_printf(&p->text, "    xdc_v%zu &= UINT64_C(0x%" PRIx64 ");\n", id, xdc_pc_width_mask(n->type.bits));
    }
    if (!p->needed[id] || !n->type.bits || n->op == XDC_IR_CONSTANT || n->op == XDC_IR_PARAMETER || rid(p, (xdc_ir_id)id) != id) return true;
    if (!xdc_printf(&p->text, "    uint64_t xdc_v%zu = ", id)) return false;
    if (n->type.bits < 64 && !xdc_append(&p->text, "(")) return false;
    if (!pure(p, n)) return false;
    if (n->type.bits < 64 && !xdc_printf(&p->text, ") & UINT64_C(0x%" PRIx64 ")", xdc_pc_width_mask(n->type.bits))) return false;
    return xdc_append(&p->text, ";\n");
}
static bool snapshot(runner_print *p, xdc_ir_id id, const char *field, unsigned index, unsigned lane)
{
    if (!p->needed[id]) return true;
    if (!xdc_printf(&p->text, "    uint64_t xdc_v%u = machine->%s", id, field)) return false;
    if (!strcmp(field, "gpr") && !xdc_printf(&p->text, "[%u]", index)) return false;
    if (!strcmp(field, "xmm") && !xdc_printf(&p->text, "[%u][%u]", index, lane)) return false;
    return xdc_append(&p->text, ";\n");
}
static bool commit(runner_print *p, xdc_ir_id before, xdc_ir_id after, const char *field, unsigned index, unsigned lane)
{
    if (!different(p, before, after)) return true;
    if (!xdc_printf(&p->text, "    machine->%s", field)) return false;
    if (!strcmp(field, "gpr") && !xdc_printf(&p->text, "[%u]", index)) return false;
    if (!strcmp(field, "xmm") && !xdc_printf(&p->text, "[%u][%u]", index, lane)) return false;
    return xdc_append(&p->text, " = ") && value(p, after) && xdc_append(&p->text, ";\n");
}
static bool byte_array(runner_print *p, const char *name, const uint8_t *bytes, size_t size)
{
    if (!xdc_printf(&p->text, "    static const uint8_t %s[] = {", name)) return false;
    for (size_t i = 0; i < size; i++)
        if (!xdc_printf(&p->text, "%s0x%02x", i ? "," : "", bytes[i])) return false;
    return xdc_append(&p->text, "};\n");
}
static bool emit(runner_print *p, size_t code_size)
{
    const xxdecompiler_x64_runner *f = p->input;
    bool display = f->dialect == XXDECOMPILER_SOURCE_DISPLAY;
    for (size_t s = 0; s < p->program->step_count; s++) {
        const xdc_x64_machine_step *step = p->program->steps + s;
        if (!step->returns && !mark_state(p, step)) return false;
        for (size_t i = step->node_begin; i < step->node_end; i++) {
            const xdc_ir_node *n = p->graph->nodes + i;
            if (n->op == XDC_IR_STORE && display && store_global(p, n) >= 0) {
                /* A bound target lvalue supplies its proved address directly.
                 * Literal spelling uses conditional post-effect facts only;
                 * earlier LOAD/DIV events and register commits stay live. */
                if (!xdc_pc_bits_constant(p->facts->nodes[n->inputs[2]].facts) && !mark(p, n->inputs[2])) return false;
            } else if ((n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE || n->op == XDC_IR_FP_DIV) && !mark(p, (xdc_ir_id)i)) return false;
        }
    }
    if (!xdc_append(&p->text, "#include <xxdecompiler/xxdecompiler_x64_runtime.h>\n")) return false;

    if (!xdc_printf(&p->text, "xxdecompiler_x64_exit %s(xxdecompiler_x64_context *machine)\n{\n", f->name) ||
        !xdc_printf(&p->text, "    const xxdecompiler_x64_exit xdc_rejected = {XXDECOMPILER_X64_REJECTED, 0, UINT64_C(0x%" PRIx64 "), 0};\n", f->address) ||
        !xdc_printf(&p->text, "    if (!machine || !machine->runtime || machine->rip != UINT64_C(0x%" PRIx64 ") ||\n", f->address) ||
        !xdc_append(&p->text,
                    "        !machine->runtime->begin || !machine->runtime->load || !machine->runtime->store ||\n        !machine->runtime->divide || "
                    "!machine->runtime->ret) return xdc_rejected;\n"))
        return false;
    if (!byte_array(p, "xdc_code", f->code, code_size)) return false;
    for (size_t i = 0; i < f->readonly_count; i++) {
        char name[48];
        snprintf(name, sizeof(name), "xdc_readonly_%zu", i);
        if (!byte_array(p, name, f->readonly_regions[i].data, f->readonly_regions[i].size)) return false;
    }
    if (f->readonly_count) {
        if (!xdc_append(&p->text, "    static const xxdecompiler_x64_span xdc_readonly[] = {\n")) return false;
        for (size_t i = 0; i < f->readonly_count; i++)
            if (!xdc_printf(&p->text, "        {UINT64_C(0x%" PRIx64 "), xdc_readonly_%zu, sizeof(xdc_readonly_%zu)}%s\n", f->readonly_regions[i].address, i, i,
                            i + 1 < f->readonly_count ? "," : ""))
                return false;
        if (!xdc_append(&p->text, "    };\n")) return false;
    }
    if (!xdc_printf(&p->text, "    const xxdecompiler_x64_image xdc_image = {1, {UINT64_C(0x%" PRIx64 "), xdc_code, sizeof(xdc_code)}, %s, %zu};\n", f->address,
                    f->readonly_count ? "xdc_readonly" : "NULL", f->readonly_count) ||
        !xdc_append(&p->text,
                    "    machine->event = (xxdecompiler_x64_exit){XXDECOMPILER_X64_NONE, 0, 0, 0};\n    if (!machine->runtime->begin(machine, &xdc_image)) return "
                    "machine->event;\n"))
        return false;
    if (display)
        for (size_t i = 0; i < f->global_count; i++) {
            bool used = false;
            for (size_t n = 0; n < p->graph->node_count; n++)
                if (store_global(p, p->graph->nodes + n) == (int)i) {
                    used = true;
                    break;
                }
            if (used) {
                const xdc_type_node *t = xdc_type_get(p->types, xdc_type_unalias(p->types, f->globals[i].type_ref - 1));
                if (!xdc_printf(&p->text, "#define %s (*(float%u *)X64_GLOBAL(machine, UINT64_C(0x%" PRIx64 "), %u))\n", f->globals[i].name, t->value_bits / 8,
                                f->globals[i].address, t->value_bits / 8))
                    return false;
            }
        }
    for (unsigned i = 0; i < 16; i++)
        if (!snapshot(p, p->program->entry.gpr[i], "gpr", i, 0) || !snapshot(p, p->program->entry.xmm_low[i], "xmm", i, 0) ||
            !snapshot(p, p->program->entry.xmm_high[i], "xmm", i, 1))
            return false;
    if (!snapshot(p, p->program->entry.rflags, "rflags", 0, 0)) return false;
    for (size_t s = 0; s < p->program->step_count; s++) {
        const xdc_x64_machine_step *step = p->program->steps + s;
        if (!xdc_printf(&p->text, "    machine->rip = UINT64_C(0x%" PRIx64 ");\n", step->address)) return false;
        if (step->returns) {
            if (!xdc_append(&p->text, "    return machine->runtime->ret(machine);\n")) return false;
            continue;
        }
        for (size_t i = step->node_begin; i < step->node_end; i++)
            if (!emit_node(p, i)) return false;
        for (unsigned i = 0; i < 16; i++)
            if (!commit(p, step->before.gpr[i], step->after.gpr[i], "gpr", i, 0) || !commit(p, step->before.xmm_low[i], step->after.xmm_low[i], "xmm", i, 0) ||
                !commit(p, step->before.xmm_high[i], step->after.xmm_high[i], "xmm", i, 1))
                return false;
        if (!commit(p, step->before.rflags, step->after.rflags, "rflags", 0, 0) ||
            !xdc_printf(&p->text, "    machine->rip = UINT64_C(0x%" PRIx64 ");\n", step->next_address))
            return false;
    }
    if (display)
        for (size_t i = 0; i < f->global_count; i++)
            if (p->globals & (UINT64_C(1) << i))
                if (!xdc_printf(&p->text, "#undef %s\n", f->globals[i].name)) return false;
    return xdc_append(&p->text, "}\n");
}
#endif
xxdecompiler_status xxdecompiler_decompile_x64_runner(const xxdecompiler_x64_runner *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
#if !XXDECOMPILER_ENABLE_X86
    (void)f;
    (void)options;
    return runner_error(r, XXDECOMPILER_UNSUPPORTED, "x86 source backend is disabled");
#else
    xxdecompiler_options limits = xdc_options(options);
    if (!f || !f->code || !f->code_size || f->code_size > 16u * 1024u * 1024u || !runner_name(f->name) || f->global_count > 64 ||
        (f->global_count && (!f->globals || !f->types)) || (f->dialect != XXDECOMPILER_SOURCE_EXECUTABLE && f->dialect != XXDECOMPILER_SOURCE_DISPLAY) ||
        limits.max_instructions > 1000000 || limits.max_blocks > 65536 || limits.max_output_bytes > 256u * 1024u * 1024u)
        return runner_error(r, XXDECOMPILER_INVALID_ARGUMENT, "invalid runner descriptor or limits");
    const xdc_type_graph *types = f->types ? xdc_type_graph_from_public(f->types) : NULL;
    if (f->types && (!types || types->target.pointer_bytes != 8 || !types->target.little_endian))
        return runner_error(r, XXDECOMPILER_INVALID_ARGUMENT, "incomplete or mismatched type graph");
    const char *error = NULL;
    if (!xdc_readonly_validate(f->readonly_regions, f->readonly_count, 64, &error)) return runner_error(r, XXDECOMPILER_INVALID_ARGUMENT, error);
    for (size_t i = 0; i < f->global_count; i++) {
        const xxdecompiler_source_global *global = f->globals + i;
        const xdc_type_node *type = global->type_ref ? xdc_type_get(types, xdc_type_unalias(types, global->type_ref - 1)) : NULL;
        if (!type || !type->sized || !type->size || type->size > 1048576 || type->size - 1 > UINT64_MAX - global->address || !runner_global_name(global->name) ||
            !strcmp(global->name, f->name))
            return runner_error(r, XXDECOMPILER_INVALID_ARGUMENT, "invalid global descriptor");
        for (size_t j = 0; j < i; j++) {
            const xxdecompiler_source_global *prior = f->globals + j;
            const xdc_type_node *pt = xdc_type_get(types, xdc_type_unalias(types, prior->type_ref - 1));
            bool overlaps = global->address >= prior->address ? global->address - prior->address < pt->size : prior->address - global->address < type->size;
            if (overlaps || !strcmp(global->name, prior->name)) return runner_error(r, XXDECOMPILER_INVALID_ARGUMENT, "overlapping or duplicate global descriptor");
        }
    }
    xdc_ir_graph graph = {0}, facts = {0};
    xdc_x64_machine_program program = {0}, fact_program = {0};
    xdc_x64_machine_input input = {f->code, f->code_valid, f->code_size, f->address};
    if (!xdc_x64_machine_lift(&input, &limits, &graph, &program, r)) {
        xdc_ir_graph_free(&graph);
        return r->status;
    }
    size_t code_size = (size_t)(program.steps[program.step_count - 1].next_address - f->address);
    for (size_t i = 0; i < f->readonly_count; i++)
        for (size_t b = 0; b < code_size; b++) {
            uint64_t address = f->address + b;
            const xxdecompiler_pseudoc_readonly *ro = f->readonly_regions + i;
            if (address >= ro->address && address - ro->address < ro->size && ro->data[address - ro->address] != f->code[b]) {
                xdc_x64_machine_program_free(&program);
                xdc_ir_graph_free(&graph);
                return runner_error(r, XXDECOMPILER_INVALID_ARGUMENT, "contradictory immutable instruction bytes");
            }
        }
    const xdc_ir_graph *display_facts = &graph;
    if (f->dialect == XXDECOMPILER_SOURCE_DISPLAY && f->readonly_count) {
        xxdecompiler_result diagnostic = {0};
        if (xdc_x64_machine_lift(&input, &limits, &facts, &fact_program, &diagnostic) && facts.node_count == graph.node_count &&
            xdc_readonly_apply(&facts, f->readonly_regions, f->readonly_count, 64, 0, &error))
            display_facts = &facts;
        xxdecompiler_result_free(&diagnostic);
    }
    runner_print p = {0};
    p.input = f;
    p.types = types;
    p.graph = &graph;
    p.facts = display_facts;
    p.program = &program;
    p.needed = calloc(graph.node_count, 1);
    p.work = calloc(graph.node_count, sizeof(*p.work));
    xdc_buffer_init(&p.text, limits.max_output_bytes);
    bool ok = p.needed && p.work && emit(&p, code_size);
    if (ok) {
        r->source = p.text.data;
        r->source_size = p.text.size;
        p.text.data = NULL;
        r->status = XXDECOMPILER_OK;
        r->source_machine_model = XXDECOMPILER_X64_MACHINE_CONTEXT_V1;
        r->source_machine_code_size = code_size;
        r->source_global_used_mask = p.globals;
    } else
        runner_error(r,
                     p.text.status != XXDECOMPILER_OK ? p.text.status
                     : (!p.needed || !p.work)         ? XXDECOMPILER_OUT_OF_MEMORY
                                                      : XXDECOMPILER_UNSUPPORTED,
                     p.error ? p.error : "runner output resource limit");
    xdc_buffer_free(&p.text);
    free(p.needed);
    free(p.work);
    xdc_x64_machine_program_free(&fact_program);
    xdc_ir_graph_free(&facts);
    xdc_x64_machine_program_free(&program);
    xdc_ir_graph_free(&graph);
    return r->status;
#endif
}
