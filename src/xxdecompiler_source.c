/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_source.h>
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_x86_decode.h"
#endif
#include "xxdecompiler_internal.h"
#include "xxdecompiler_assembly.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if XXDECOMPILER_ENABLE_X86
#include <cdisasm/cdisasm_x86.h>
#endif
#if XXDECOMPILER_ENABLE_ARM || XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_arm32.h"
#include "xxdecompiler_pseudoc_arm32_c.h"
#include "xxdecompiler_pseudoc_risc_callee.h"
#include "xxdecompiler_pseudoc_arm64.h"
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x64_calls.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include "xxdecompiler_pseudoc_arm64_calls.h"
#include "xxdecompiler_pseudoc_risc.h"
#include "xxdecompiler_pseudoc_arm32_calls.h"
#include "xxdecompiler_pseudoc_print.h"
#include "xxdecompiler_pseudoc_rawprint.h"
#include "xxdecompiler_pseudoc_returns.h"
#include "xxdecompiler_pseudoc_readonly.h"
#include "xxdecompiler_pseudoc_signature.h"
#include "xxdecompiler_pseudoc_fp_return.h"
#include "xxdecompiler_pseudoc_fp_unsigned.h"
#include "xxdecompiler_types_internal.h"
#include "xxdecompiler_pseudoc_private.h"
#include "xxdecompiler_pseudoc_summary.h"
#include "xxdecompiler_pseudoc_abi.h"
#include "xxdecompiler_pseudoc_named_values.h"
#include "xxdecompiler_source_machine.h"
#include "xxdecompiler_source_small8.h"
#endif

#if XXDECOMPILER_ENABLE_ARM || XXDECOMPILER_ENABLE_X86
static xxdecompiler_status source_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    r->source_callee_used_mask = 0;
    r->source_table_used_mask = 0;
    free(r->source_inferred_signature);
    r->source_inferred_signature = NULL;
    free(r->source_inferred_callees);
    r->source_inferred_callees = NULL;
    r->source_inferred_callee_count = 0;
    r->source_value_used_mask = 0;
    r->source_local_used_mask = 0;
    r->source_comment_used_mask = 0;
    r->source_label_used_mask = 0;
    r->source_facet_used_mask = 0;
    free(r->source_value_resolutions);
    r->source_value_resolutions = NULL;
    r->source_value_resolution_count = 0;
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    snprintf(r->detail.missing_contract, sizeof(r->detail.missing_contract), "%s", message);
    return status;
}
#if XXDECOMPILER_ENABLE_ARM || XXDECOMPILER_ENABLE_X86
static bool source_name(const char *name)
{
    if (!name || !*name) return false;
    size_t length = 0;
    while (length < 1025 && name[length]) length++;
    return length <= 1024;
}
static bool scalar_kind(xxdecompiler_type_kind kind, unsigned *bits, bool *sign)
{
    *sign = false;
    switch (kind) {
        case XXDECOMPILER_TYPE_VOID: *bits = 0; return true;
        case XXDECOMPILER_TYPE_BOOL: *bits = 1; return true;
        case XXDECOMPILER_TYPE_I1: *sign = true; /* fall through */
        case XXDECOMPILER_TYPE_U1: *bits = 8; return true;
        case XXDECOMPILER_TYPE_I2: *sign = true; /* fall through */
        case XXDECOMPILER_TYPE_U2: *bits = 16; return true;
        case XXDECOMPILER_TYPE_I4: *sign = true; /* fall through */
        case XXDECOMPILER_TYPE_U4: *bits = 32; return true;
        case XXDECOMPILER_TYPE_I8: *sign = true; /* fall through */
        case XXDECOMPILER_TYPE_U8: *bits = 64; return true;
        default: return false;
    }
}
static bool source_graph_type(const xdc_type_graph *types, xdc_type_id id, unsigned width, bool allow_void, xdc_ir_type *type, xxdecompiler_result *r)
{
    id = xdc_type_unalias(types, id);
    const xdc_type_node *n = xdc_type_get(types, id);
    if (!n) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid source type reference"), false;
    if (n->kind == XDC_TYPE_ENUM) n = xdc_type_get(types, xdc_type_unalias(types, n->element));
    if (n->kind == XDC_TYPE_VOID && allow_void) return true;
    if ((n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_BOOL) && n->value_bits <= width && (n->kind == XDC_TYPE_BOOL ? n->size == 1 : n->value_bits == n->size * 8)) {
        type->bits = n->value_bits;
        type->is_signed = n->is_signed;
        return true;
    }
    if (n->kind == XDC_TYPE_FLOAT && ((n->float_format == XDC_FLOAT_BINARY32 && n->value_bits == 32 && n->size == 4) ||
                                      (n->float_format == XDC_FLOAT_BINARY64 && n->value_bits == 64 && n->size == 8))) {
        type->kind = XDC_IR_FLOAT;
        type->bits = n->value_bits;
        return true;
    }
    /* x87 extended (float10): an 80-bit value in memory-class storage. */
    if (n->kind == XDC_TYPE_FLOAT && n->float_format == XDC_FLOAT_X87_80 && n->value_bits == 80 && width == 64) {
        type->kind = XDC_IR_FLOAT;
        type->bits = 80;
        return true;
    }
    if (n->kind == XDC_TYPE_POINTER && n->size == width / 8) {
        type->kind = XDC_IR_POINTER;
        type->bits = width;
        const xdc_type_node *pointee = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (pointee && (pointee->kind == XDC_TYPE_INTEGER || pointee->kind == XDC_TYPE_BOOL)) {
            type->pointee_bits = pointee->value_bits;
            type->pointee_signed = pointee->is_signed;
        }
        return true;
    }
    source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "type graph ABI representation");
    return false;
}
/* This first AAPCS64 aggregate class excludes homogeneous floating/vector
 * aggregates. A complete integer/pointer composite larger than sixteen bytes
 * uses the indirect result register X8. Layout comes from the target graph. */
static bool source_integer_composite(const xdc_type_graph *g, xdc_type_id id, unsigned depth)
{
    const xdc_type_node *n = xdc_type_get(g, xdc_type_unalias(g, id));
    if (!n || !n->sized || !n->size || depth > 32) return false;
    if (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_BOOL || n->kind == XDC_TYPE_POINTER || n->kind == XDC_TYPE_ENUM) return true;
    if (n->kind == XDC_TYPE_ARRAY) return source_integer_composite(g, n->element, depth + 1);
    if (n->kind != XDC_TYPE_STRUCT || !n->field_count) return false;
    for (size_t i = 0; i < n->field_count; i++)
        if (!source_integer_composite(g, n->fields[i].type, depth + 1)) return false;
    return true;
}
static bool source_hidden_result(const xdc_type_graph *types, xxdecompiler_source_type result, unsigned width, xdc_type_id *id)
{
    if (width != 64 || !types || !result.type_ref) return false;
    *id = result.type_ref - 1;
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, *id));
    return n && n->kind == XDC_TYPE_STRUCT && n->size > 16 && n->size <= 1048576 && n->alignment <= 16 && source_integer_composite(types, *id, 0);
}
static bool source_type(xxdecompiler_source_type source, const xdc_type_graph *types, unsigned width, bool allow_void, xdc_ir_type *type, xxdecompiler_result *r)
{
    memset(type, 0, sizeof(*type));
    type->kind = XDC_IR_INTEGER;
    if (source.type_ref) {
        if (source.kind != XXDECOMPILER_TYPE_VOID || source.is_pointer || source.pointee_kind != XXDECOMPILER_TYPE_VOID) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "mixed legacy and graph type descriptor");
            return false;
        }
        return source_graph_type(types, (xdc_type_id)(source.type_ref - 1), width, allow_void, type, r);
    }
    if ((unsigned)source.kind > XXDECOMPILER_TYPE_UNSUPPORTED || (unsigned)source.pointee_kind > XXDECOMPILER_TYPE_UNSUPPORTED ||
        (source.is_pointer ? source.kind != XXDECOMPILER_TYPE_VOID : source.pointee_kind != XXDECOMPILER_TYPE_VOID)) {
        source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid source type descriptor");
        return false;
    }
    if (!source.is_pointer && (source.kind == XXDECOMPILER_TYPE_F4 || source.kind == XXDECOMPILER_TYPE_F8)) {
        type->kind = XDC_IR_FLOAT;
        type->bits = source.kind == XXDECOMPILER_TYPE_F4 ? 32 : 64;
        return true;
    }
    if (source.is_pointer) {
        type->kind = XDC_IR_POINTER;
        type->bits = width;
        if (scalar_kind(source.pointee_kind, &type->pointee_bits, &type->pointee_signed)) return true;
    } else if (scalar_kind(source.kind, &type->bits, &type->is_signed)) {
        if (!type->bits && !allow_void) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "void parameter type");
            return false;
        }
        if (type->bits <= width) return true;
    }
    source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "scalar ABI type representation");
    return false;
}
static xxdecompiler_source_type source_inferred_type(xdc_ir_type type)
{
    xxdecompiler_type_kind kind = type.kind == XDC_IR_FLOAT ? (type.bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8)
                                  : type.bits == 1          ? XXDECOMPILER_TYPE_BOOL
                                  : type.bits == 8          ? (type.is_signed ? XXDECOMPILER_TYPE_I1 : XXDECOMPILER_TYPE_U1)
                                  : type.bits == 16         ? (type.is_signed ? XXDECOMPILER_TYPE_I2 : XXDECOMPILER_TYPE_U2)
                                  : type.bits == 32         ? (type.is_signed ? XXDECOMPILER_TYPE_I4 : XXDECOMPILER_TYPE_U4)
                                  : type.bits == 64         ? (type.is_signed ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_U8)
                                                            : XXDECOMPILER_TYPE_VOID;
    if (type.kind == XDC_IR_POINTER) {
        xdc_ir_type pointee = {type.pointee_bits, XDC_IR_INTEGER, type.pointee_signed, 0, false};
        return (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, source_inferred_type(pointee).kind, 0};
    }
    return (xxdecompiler_source_type){kind, false, XXDECOMPILER_TYPE_VOID, 0};
}
typedef union source_bindings {
    struct {
        xdc_x64_parameter parameters[31], call_parameters[64][31];
        xdc_x64_callee callees[64];
        xdc_x64_parameter indirect_parameters[64][31];
        xdc_x64_callee indirect[64];
        xdc_x64_dest_override dest[64];
    } x64;
    struct {
        xdc_arm32_parameter parameters[31], call_parameters[64][31];
        xdc_arm32_callee callees[64];
        xdc_arm32c_callee c_callees[64], indirect[64]; /* Code a C compiler made. */
        xdc_arm32_parameter indirect_parameters[64][8];
    } a32;
    struct {
        xdc_arm64_parameter parameters[31], call_parameters[64][31];
        xdc_arm64_callee callees[64];
        xdc_arm64_flow_override overrides[128];
        xdc_arm64_callee indirect[64];
        xdc_arm64_parameter indirect_parameters[64][8];
    } a64;
} source_bindings;
/* Real mode: a long, which is returned in DX:AX. */
static bool source_four_bytes(xxdecompiler_source_type t)
{
    return !t.type_ref && !t.is_pointer && (t.kind == XXDECOMPILER_TYPE_I4 || t.kind == XXDECOMPILER_TYPE_U4);
}
static bool source_eight_bytes(xxdecompiler_source_type t)
{
    return !t.type_ref && !t.is_pointer && (t.kind == XXDECOMPILER_TYPE_I8 || t.kind == XXDECOMPILER_TYPE_U8);
}
/* The argument registers of an x86-32 convention, in argument order. */
static const unsigned *source_x86_registers(xxdecompiler_source_abi abi, unsigned *count)
{
    static const unsigned microsoft[] = {1, 2}, borland[] = {0, 2, 1}, watcom[] = {0, 2, 3, 1};
    *count = abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM ? 4 : abi == XXDECOMPILER_SOURCE_ABI_X86_BORLAND ? 3 : 2;
    return *count == 4 ? watcom : *count == 3 ? borland : microsoft;
}
/* What a Watcom body hands back as it got it: all but EAX, its arguments and
 * the high half of a 64-bit result. */
static uint64_t source_watcom_preserved(const xdc_x86_callee_contract *own, bool real)
{
    uint64_t mask = real ? UINT64_C(0x1ee) : UINT64_C(0xee); /* Real mode: and DS (xxdecompiler_pseudoc_x86_win16.h). */
    for (unsigned i = 1; i < 4; i++)
        if (own->gpr_bits[i] || (i == 2 && own->result_bits == (real ? 32u : 64u))) mask &= ~(UINT64_C(1) << i);
    return mask;
}
static bool source_x86_is_argument(xxdecompiler_source_abi abi, unsigned reg)
{
    unsigned count;
    const unsigned *order = source_x86_registers(abi, &count);
    for (unsigned i = 0; i < count; i++)
        if (order[i] == reg) return true;
    return false;
}
/* How many of them the function takes: all up to the last one read, and all
 * there are when an integer argument went to the stack instead. Doubles go
 * there with registers to spare outside Microsoft's conventions. */
static unsigned source_x86_register_count(xxdecompiler_source_abi abi, const unsigned bits[16], const xdc_x86_callee_contract *contract)
{
    unsigned count, used = 0;
    const unsigned *order = source_x86_registers(abi, &count);
    const bool stacked = count == 2 ? contract->stack_slots != 0 : (contract->integer_slots & ~(contract->wide_slots | contract->wide_slots << 1)) != 0;
    for (unsigned i = 0; i < count; i++)
        if (bits[order[i]]) used = i + 1;
    return used && stacked ? count : used;
}
static bool source_parameters(const xxdecompiler_source_parameter *parameters, size_t count, const xdc_type_graph *types, unsigned width, bool callee,
                              bool integer8_arguments, bool microsoft, xdc_arm32_parameter *a32, xdc_arm64_parameter *a64, xdc_x64_parameter *x64, xxdecompiler_result *r)
{
    if (count > (width == 64 ? 31u : 14u) || (count && !parameters)) {
        source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid parameter array");
        return false;
    }
    bool sysv_aggregate = false;
    if (x64 && integer8_arguments)
        for (size_t i = 0; i < count; i++)
            if (parameters[i].type.type_ref) {
                const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, parameters[i].type.type_ref - 1));
                if (n && (n->kind == XDC_TYPE_STRUCT || n->kind == XDC_TYPE_UNION)) sysv_aggregate = true;
            }
    static const unsigned sysv_integer_registers[] = {7, 6, 2, 1, 8, 9};
    unsigned integer_position = 0, float_position = 0;
    uint64_t bound = 0;
    for (size_t i = 0; i < count; i++) {
        const xxdecompiler_source_parameter *p = parameters + i;
        xdc_ir_type type;
        bool xmm = p->register_index >= XXDECOMPILER_SOURCE_X64_XMM0 && (x64 || a32 ? p->register_index <= XXDECOMPILER_SOURCE_X64_XMM15 : a64 && p->register_index < XXDECOMPILER_SOURCE_X64_XMM0 + 8);
        /* Callee stack argument slot at the call's SP + 8k: Microsoft positions
         * 5.., SysV any slot (memory-class values, integers after six registers). */
        bool slot = (x64 || a32) && callee && p->register_index >= XXDECOMPILER_SOURCE_X64_STACK0 + (microsoft ? 4 : 0) && p->register_index <= XXDECOMPILER_SOURCE_X64_STACK15;
        if ((!xmm && !slot &&
             p->register_index >= (x64           ? 16u
                                   : a64         ? 31u
                                                 : 15u)) ||
            (x64 && p->register_index == 4) || (a32 && p->register_index == 13) || (x64 && width == 32 && !slot && !(xmm ? p->register_index < XXDECOMPILER_SOURCE_X64_XMM0 + 6 : p->register_index <= 3)) ||
            (!slot && (bound & (UINT64_C(1) << p->register_index))) || (!callee && !source_name(p->name))) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid physical parameter binding");
            return false;
        }
        if (!slot) bound |= UINT64_C(1) << p->register_index;
        if (x64 && integer8_arguments && p->type.type_ref &&
            (callee ? xdc_x64_sysv_integer8_result(types, p->type.type_ref - 1) : xdc_x64_sysv_integer8_parameter(types, p->type.type_ref - 1))) {
            if (p->type.kind != XXDECOMPILER_TYPE_VOID || p->type.is_pointer || p->type.pointee_kind != XXDECOMPILER_TYPE_VOID) {
                source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "mixed legacy and aggregate argument descriptor");
                return false;
            }
            type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
        } else if (!source_type(p->type, types, width, false, &type, r)) return false;
        if (sysv_aggregate && !slot) {
            bool floating = type.kind == XDC_IR_FLOAT;
            unsigned position = floating ? float_position++ : integer_position++;
            if (position >= (floating ? 8u : 6u)) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi",
                             callee ? "aggregate callee signature requires stack arguments" : "aggregate parameter signature requires stack arguments");
                return false;
            }
            unsigned expected = floating ? XXDECOMPILER_SOURCE_X64_XMM0 + position : sysv_integer_registers[position];
            if (p->register_index != expected) {
                source_error(
                    r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata",
                    callee ? "aggregate callee signature contradicts SysV register placement" : "aggregate parameter signature contradicts SysV register placement");
                return false;
            }
        }
        /* An x87 extended value is a memory-class stack argument, never XMM. */
        bool x87 = type.kind == XDC_IR_FLOAT && type.bits == 80;
        if (x87 ? !slot : (type.kind == XDC_IR_FLOAT) != xmm) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "floating-point parameter ABI placement");
            return false;
        }
        if (callee && type.bits == 1) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "Boolean callee argument canonical-byte proof");
            return false;
        }
        if (x64) x64[i] = (xdc_x64_parameter){xmm ? XDC_X64_XMM0 + p->register_index - XXDECOMPILER_SOURCE_X64_XMM0 : p->register_index, type, p->name};
        else if (a64) a64[i] = (xdc_arm64_parameter){xmm ? XDC_A64_V0 + p->register_index - XXDECOMPILER_SOURCE_X64_XMM0 : p->register_index, type, p->name};
        else a32[i] = (xdc_arm32_parameter){xmm    ? XDC_A32C_S0 + p->register_index - XXDECOMPILER_SOURCE_X64_XMM0
                                            : slot ? XDC_A32C_STACK + p->register_index - XXDECOMPILER_SOURCE_X64_STACK0
                                                   : p->register_index,
                                            type, p->name};
    }
    if (!callee)
        for (size_t i = 0; i < count; i++) {
            char *name = xdc_identifier(parameters[i].name, XXDECOMPILER_C);
            if (!name) {
                source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "parameter name allocation");
                return false;
            }
            for (size_t j = 0; j < i; j++) {
                char *previous = xdc_identifier(parameters[j].name, XXDECOMPILER_C);
                if (!previous) {
                    free(name);
                    source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "parameter name allocation");
                    return false;
                }
                bool equal = !strcmp(name, previous);
                free(previous);
                if (equal) {
                    free(name);
                    source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "duplicate escaped parameter name");
                    return false;
                }
            }
            free(name);
        }
    return true;
}
#if XXDECOMPILER_ENABLE_ARM
static bool source_body_summary(const xxdecompiler_source_function *function, const xxdecompiler_source_callee *body, const xdc_arm64_callee *callee, uint64_t bytes,
                                const xxdecompiler_options *limits, xdc_summary *summary)
{
    if (!body->code || !body->code_size) return false;
    xdc_arm64_parameter parameters[31];
    char names[31][24];
    for (size_t i = 0; i < callee->parameter_count; i++) {
        parameters[i] = callee->parameters[i];
        snprintf(names[i], sizeof(names[i]), "argument_%zu", i);
        parameters[i].name = names[i];
    }
    xdc_arm64_input input = {body->code, body->code_valid, body->code_size, body->address, parameters, callee->parameter_count, NULL, 0, NULL, 0, {0}};
    xdc_ir_graph graph = {0};
    xdc_stack_proof stack = {0};
    xxdecompiler_result diagnostic = {0};
    const char *error = NULL;
    bool ok = xdc_arm64_lift_instructions(&input, limits, &graph, &diagnostic) && xdc_ir_finalize(&graph) && xdc_ir_analyze(&graph, 0) &&
              xdc_readonly_apply(&graph, function->readonly_regions, function->readonly_count, 64, 0, &error);
    xdc_stack_contract contract = {XDC_A64_SP, XDC_A64_MEMORY, 64, UINT64_MAX, 0, 0, true, 0};
    if (ok) ok = xdc_stack_analyze(&graph, contract, &stack);
    xdc_ir_id formals[31];
    size_t count = 0;
    for (size_t i = 0; ok && i < graph.node_count; i++)
        if (graph.nodes[i].op == XDC_IR_PARAMETER) {
            if (count == 31) {
                ok = false;
                break;
            }
            formals[count++] = (xdc_ir_id)i;
        }
    if (ok && count != callee->parameter_count) ok = false;
    if (ok) {
        xdc_memory_binding hidden = {formals[0], 0, bytes, false, 0, true};
        xdc_ir_id failed;
        uint32_t block;
        ok = xdc_return_links_validate_with_frames(&graph, 30, stack.has_frame ? &stack.frame : NULL, stack.has_frame ? 1 : 0, &hidden, 1, &failed, &block, &error);
        if (ok)
            ok = xdc_registers_preserved_validate_with_frames(&graph, UINT64_C(0x3fffffff) & ~(uint64_t)callee->clobbered_registers, stack.has_frame ? &stack.frame : NULL,
                                                              stack.has_frame ? 1 : 0, &hidden, 1, &failed, &block, &error);
    }
    if (ok) {
        xdc_summary_contract body_contract = {formals, count, 0, bytes, &stack, 0};
        ok = xdc_summary_build(&graph, &body_contract, summary);
    }
    xdc_stack_free(&stack);
    xdc_ir_graph_free(&graph);
    xxdecompiler_result_free(&diagnostic);
    if (!ok) xdc_summary_free(summary);
    return ok;
}
#endif
/* Bytes [offset, offset+bytes) lie strictly inside one enum member. */
static bool enum_piece(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bytes, unsigned depth)
{
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, id));
    if (!n || depth > 16 || (n->kind != XDC_TYPE_STRUCT && n->kind != XDC_TYPE_UNION) || !bytes) return false;
    for (size_t i = 0; i < n->field_count; i++) {
        const xdc_type_field *f = n->fields + i;
        const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
        if (!field || f->bit_width || !field->sized || offset < f->offset || offset + bytes > f->offset + field->size) continue;
        if (field->kind == XDC_TYPE_ENUM) return bytes < field->size;
        if (enum_piece(types, f->type, offset - f->offset, bytes, depth + 1)) return true;
    }
    return false;
}
/* Bytes [offset, offset+bytes) of a record lie only in bitfield storage or
 * in integer members wholly inside the range, with at least one bitfield. */
static bool bitfield_storage(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bytes)
{
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, id));
    if (!n || n->kind != XDC_TYPE_STRUCT || !bytes) return false;
    bool any = false;
    for (uint64_t byte = offset; byte < offset + bytes; byte++) {
        bool covered = false;
        for (size_t i = 0; i < n->field_count && !covered; i++) {
            const xdc_type_field *f = n->fields + i;
            const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, f->type));
            if (!field) continue;
            if (field->kind == XDC_TYPE_ENUM) field = xdc_type_get(types, xdc_type_unalias(types, field->element));
            if (!field || (field->kind != XDC_TYPE_INTEGER && field->kind != XDC_TYPE_BOOL)) continue;
            uint64_t start = f->offset * 8 + f->bit_offset, size = f->bit_width ? f->bit_width : field->size * 8;
            if (start + size <= byte * 8 || start >= byte * 8 + 8) continue;
            if (f->bit_width) {
                covered = true;
                any = true;
            } else if (f->offset >= offset && f->offset + field->size <= offset + bytes) covered = true;
        }
        if (!covered) return false;
    }
    return any;
}
static xdc_type_id source_member(const xdc_type_graph *types, xdc_type_id id, uint64_t offset, unsigned bits, unsigned depth)
{
    xdc_type_id actual = xdc_type_unalias(types, id);
    const xdc_type_node *n = xdc_type_get(types, actual);
    if (!n || !n->sized || offset >= n->size || depth > 32) return XDC_TYPE_NONE;
    if (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_BOOL || n->kind == XDC_TYPE_ENUM || n->kind == XDC_TYPE_POINTER)
        return !offset && n->size * 8 == bits ? id : XDC_TYPE_NONE;
    if (n->kind == XDC_TYPE_ARRAY) {
        const xdc_type_node *element = xdc_type_get(types, xdc_type_unalias(types, n->element));
        return element && element->size ? source_member(types, n->element, offset % element->size, bits, depth + 1) : XDC_TYPE_NONE;
    }
    if (n->kind == XDC_TYPE_STRUCT)
        for (size_t i = 0; i < n->field_count; i++) {
            const xdc_type_field *field = n->fields + i;
            const xdc_type_node *member = xdc_type_get(types, xdc_type_unalias(types, field->type));
            if (member && offset >= field->offset && offset - field->offset < member->size)
                return source_member(types, field->type, offset - field->offset, bits, depth + 1);
        }
    /* A union access is representable when some alternative is an exact
     * integer scalar there; DISPLAY selects the member by use. */
    if (n->kind == XDC_TYPE_UNION)
        for (size_t i = 0; i < n->field_count; i++) {
            const xdc_type_field *field = n->fields + i;
            const xdc_type_node *member = xdc_type_get(types, xdc_type_unalias(types, field->type));
            if (!member || offset < field->offset || offset - field->offset >= member->size) continue;
            xdc_type_id found = source_member(types, field->type, offset - field->offset, bits, depth + 1);
            if (found != XDC_TYPE_NONE) return found;
        }
    return XDC_TYPE_NONE;
}
typedef struct source_objects {
    xdc_source_global_binding globals[64];
    xdc_source_type_binding *types;
    size_t type_count;
    xdc_memory_binding *memory;
    size_t memory_count;
    xdc_source_local_object locals[64];
    size_t local_count, explicit_count, exposable_count;
    xdc_ir_object exposable[64];
    unsigned char *retain_loads;
    size_t explicit_source[64]; /* Input index of each typed explicit local. */
} source_objects;
static void source_objects_free(source_objects *objects)
{
    free(objects->types);
    free(objects->memory);
    free(objects->retain_loads);
    memset(objects, 0, sizeof(*objects));
}
static bool source_address_object(const xdc_ir_graph *g, const xdc_type_graph *types, const source_objects *objects, size_t globals, xdc_ir_id id, xdc_type_id *target,
                                  uint64_t *offset, unsigned depth)
{
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 128) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (!xdc_ir_address_bits(g, n->type.bits)) return false;
    for (size_t i = 0; i < objects->type_count; i++)
        if (xdc_ir_resolve(g, objects->types[i].value) == id) {
            const xdc_source_type_binding *binding = objects->types + i;
            const xdc_type_node *type = xdc_type_get(types, xdc_type_unalias(types, binding->type));
            if (binding->indirect || (type && type->kind == XDC_TYPE_POINTER)) {
                *target = binding->indirect ? binding->type : type->element;
                *offset = 0;
                return true;
            }
        }
    if (xdc_pc_bits_constant(n->facts))
        for (size_t i = 0; i < globals; i++) {
            const xdc_source_global_binding *global = objects->globals + i;
            const xdc_type_node *type = xdc_type_get(types, xdc_type_unalias(types, global->type));
            if (n->facts.value >= global->address && n->facts.value - global->address < type->size) {
                *target = global->type;
                *offset = n->facts.value - global->address;
                return true;
            }
        }
    if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2) {
        xdc_ir_id base = n->inputs[0], constant = n->inputs[1];
        if (!xdc_pc_bits_constant(g->nodes[constant].facts) && n->op == XDC_IR_ADD) {
            constant = n->inputs[0];
            base = n->inputs[1];
        }
        if (xdc_pc_bits_constant(g->nodes[constant].facts) && source_address_object(g, types, objects, globals, base, target, offset, depth + 1)) {
            uint64_t delta = g->nodes[constant].facts.value;
            *offset = (n->op == XDC_IR_ADD ? *offset + delta : *offset - delta) & xdc_pc_width_mask(n->type.bits);
            return true;
        }
    }
    if ((n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && n->input_count == 1 &&
        g->nodes[n->inputs[0]].type.bits == n->type.bits)
        return source_address_object(g, types, objects, globals, n->inputs[0], target, offset, depth + 1);
    return false;
}
/* Value = base + constant through register-width carriers; base resolved. */
static xdc_ir_id source_offset_base(const xdc_ir_graph *g, xdc_ir_id id, uint64_t *offset, unsigned depth)
{
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 32) return XDC_IR_NONE;
    const xdc_ir_node *n = g->nodes + id;
    if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2 && n->type.bits == 64) {
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ir_node *c = g->nodes + xdc_ir_resolve(g, n->inputs[side]);
            if (!(c->op == XDC_IR_CONSTANT || (c->facts_reached && xdc_pc_bits_constant(c->facts))) || (side == 0 && n->op == XDC_IR_SUB)) continue;
            uint64_t k = c->op == XDC_IR_CONSTANT ? c->immediate : c->facts.value;
            xdc_ir_id base = source_offset_base(g, n->inputs[side ^ 1], offset, depth + 1);
            if (base != XDC_IR_NONE) *offset = n->op == XDC_IR_ADD ? *offset + k : *offset - k;
            return base;
        }
        return id;
    }
    if (n->op == XDC_IR_COPY && n->input_count == 1 && g->nodes[n->inputs[0]].type.bits == 64) return source_offset_base(g, n->inputs[0], offset, depth + 1);
    *offset = 0;
    return id;
}
static const xdc_type_node *source_pointee(const xdc_type_graph *types, xdc_type_id pointer)
{
    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, pointer));
    if (!n || n->kind != XDC_TYPE_POINTER || n->relative) return NULL;
    const xdc_type_node *e = xdc_type_get(types, xdc_type_unalias(types, n->element));
    return e && e->sized && e->size ? e : NULL;
}
/* An array pointee whose (nested) element is the other pointer's pointee:
 * Ghidra presents the narrower use as an element of the wider (`p[2]`). */
static bool source_decays_to(const xdc_type_graph *types, xdc_type_id wide, xdc_type_id narrow)
{
    const xdc_type_node *e = source_pointee(types, wide);
    const xdc_type_node *target = source_pointee(types, narrow);
    const xdc_type_node *wn = xdc_type_get(types, xdc_type_unalias(types, wide)), *nn = xdc_type_get(types, xdc_type_unalias(types, narrow));
    if (!e || !target || !wn || !nn) return false;
    xdc_type_id at = wn->element, goal = xdc_type_unalias(types, nn->element);
    for (unsigned depth = 0; depth < 16; depth++) {
        const xdc_type_node *a = xdc_type_get(types, xdc_type_unalias(types, at));
        if (!a || a->kind != XDC_TYPE_ARRAY) return false;
        at = a->element;
        if (xdc_type_unalias(types, at) == goal) return true;
    }
    return false;
}
/* DISPLAY type propagation (Ghidra): an untyped pointer-width formal passed,
 * plus whole elements, to a typed pointer parameter takes that type; PHIs of
 * such values and an untyped result returning one follow it. */
static void source_argument_types(source_objects *objects, xdc_ir_graph *g, const xxdecompiler_source_function *f, const xdc_type_graph *types,
                                  const xdc_source_callee_binding *callees, size_t callee_count, xdc_type_id *result)
{
    if (!types || f->dialect != XXDECOMPILER_SOURCE_DISPLAY) return;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *param = g->nodes + i;
        if (param->op != XDC_IR_PARAMETER || param->type.bits != 64 || param->type.kind == XDC_IR_FLOAT) continue;
        bool typed = false;
        for (size_t k = 0; k < objects->type_count; k++)
            if (objects->types[k].value == i) typed = true;
        if (typed) continue;
        xdc_type_id chosen = XDC_TYPE_NONE;
        bool conflict = false;
        for (size_t c = 0; c < g->node_count && !conflict; c++) {
            const xdc_ir_node *call = g->nodes + c;
            if (call->op != XDC_IR_CALL || call->block >= g->block_count || !g->blocks[call->block].reachable) continue;
            const xdc_source_callee_binding *binding = NULL;
            for (size_t k = 0; k < callee_count; k++)
                if (callees[k].address == call->immediate) binding = callees + k;
            for (size_t a = 1; binding && a < call->input_count && a - 1 < binding->parameter_count; a++) {
                xdc_type_id t = binding->parameter_types ? binding->parameter_types[a - 1] : XDC_TYPE_NONE;
                const xdc_type_node *e = t == XDC_TYPE_NONE ? NULL : source_pointee(types, t);
                uint64_t offset = 0;
                xdc_ir_id base = source_offset_base(g, call->inputs[a], &offset, 0);
                if (!e || base != i || offset % e->size) continue;
                if (chosen == XDC_TYPE_NONE || xdc_type_unalias(types, chosen) == xdc_type_unalias(types, t) || source_decays_to(types, chosen, t)) continue;
                if (source_decays_to(types, t, chosen)) {
                    chosen = t;
                    continue;
                }
                conflict = true;
            }
            /* First candidate. */
            for (size_t a = 1; !conflict && chosen == XDC_TYPE_NONE && binding && a < call->input_count && a - 1 < binding->parameter_count; a++) {
                xdc_type_id t = binding->parameter_types ? binding->parameter_types[a - 1] : XDC_TYPE_NONE;
                const xdc_type_node *e = t == XDC_TYPE_NONE ? NULL : source_pointee(types, t);
                uint64_t offset = 0;
                if (e && source_offset_base(g, call->inputs[a], &offset, 0) == i && !(offset % e->size)) chosen = t;
            }
        }
        if (conflict || chosen == XDC_TYPE_NONE || objects->type_count >= g->node_count) continue;
        objects->types[objects->type_count++] = (xdc_source_type_binding){(xdc_ir_id)i, chosen, false};
        const xdc_type_node *e = source_pointee(types, chosen);
        xdc_ir_type view = {64, XDC_IR_POINTER, false, (unsigned)(e->size * 8), false};
        g->nodes[i].type = view;
        /* PHIs whose inputs are this formal plus whole elements share its type. */
        for (unsigned pass = 0; pass < 8; pass++) {
            bool changed = false;
            for (size_t q = 0; q < g->node_count; q++) {
                const xdc_ir_node *phi = g->nodes + q;
                if (phi->op != XDC_IR_PHI || phi->type.bits != 64 || phi->block >= g->block_count || !g->blocks[phi->block].reachable ||
                    xdc_ir_resolve(g, (xdc_ir_id)q) != q)
                    continue;
                bool known = false, all = true;
                for (size_t k = 0; k < objects->type_count; k++)
                    if (objects->types[k].value == q) known = true;
                if (known) continue;
                for (size_t in = 0; in < phi->input_count && all; in++) {
                    uint64_t offset = 0;
                    xdc_ir_id base = source_offset_base(g, phi->inputs[in], &offset, 0);
                    bool same = base == i;
                    for (size_t k = 0; !same && k < objects->type_count; k++)
                        if (objects->types[k].value == base && objects->types[k].type == chosen && g->nodes[base].op == XDC_IR_PHI) same = true;
                    if (!same || offset % e->size) all = false;
                }
                if (all && objects->type_count < g->node_count) {
                    objects->types[objects->type_count++] = (xdc_source_type_binding){(xdc_ir_id)q, chosen, false};
                    g->nodes[q].type = view;
                    changed = true;
                }
            }
            if (!changed) break;
        }
        /* An untyped pointer-width result returning only such values. */
        if (result && *result == XDC_TYPE_NONE && f->return_type.type_ref == 0) {
            bool all = false;
            for (size_t b = 0; b < g->block_count; b++)
                if (g->blocks[b].reachable && g->blocks[b].terminator == XDC_IR_RETURN) {
                    xdc_ir_id value = g->blocks[b].result;
                    uint64_t offset = 0;
                    xdc_ir_id base = value == XDC_IR_NONE ? XDC_IR_NONE : source_offset_base(g, value, &offset, 0);
                    bool same = base == i;
                    for (size_t k = 0; !same && base != XDC_IR_NONE && k < objects->type_count; k++)
                        if (objects->types[k].value == base && objects->types[k].type == chosen) same = true;
                    if (!same || offset) {
                        all = false;
                        break;
                    }
                    all = true;
                }
            if (all) *result = chosen;
        }
    }
}
static bool source_objects_init(source_objects *objects, xdc_ir_graph *g, const xxdecompiler_source_function *f, const xdc_type_graph *types, unsigned width,
                                bool hidden_result, xdc_type_id hidden_type, xxdecompiler_result *r)
{
    memset(objects, 0, sizeof(*objects));
    objects->types = calloc(g->node_count, sizeof(*objects->types));
    objects->memory = calloc(g->node_count + 1, sizeof(*objects->memory));
    if (!objects->types || !objects->memory) {
        source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "memory-recovery", "resource-limit", "source object allocation");
        return false;
    }
    for (size_t i = 0; i < f->global_count; i++)
        objects->globals[i] = (xdc_source_global_binding){f->globals[i].address, f->globals[i].type_ref - 1, f->globals[i].name, f->globals[i].function_scope};
    size_t parameter = 0;
    for (size_t i = 0; i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_PARAMETER) {
            if (hidden_result && !parameter) {
                objects->types[objects->type_count++] = (xdc_source_type_binding){(xdc_ir_id)i, hidden_type, true};
                const xdc_type_node *type = xdc_type_get(types, xdc_type_unalias(types, hidden_type));
                objects->memory[objects->memory_count++] = (xdc_memory_binding){(xdc_ir_id)i, 0, type->size, false, 0, true};
            } else {
                if (parameter - (hidden_result ? 1 : 0) >= f->parameter_count)
                    return source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "signature", "parameter object identity mismatch"), false;
                xxdecompiler_type_ref ref = f->parameters[parameter - (hidden_result ? 1 : 0)].type.type_ref;
                if (ref) objects->types[objects->type_count++] = (xdc_source_type_binding){(xdc_ir_id)i, ref - 1, false};
            }
            parameter++;
        }
    for (size_t i = 0; i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_CALL)
            for (size_t j = 0; j < f->callee_count; j++)
                if (g->nodes[i].immediate == f->callees[j].address && f->callees[j].return_type.type_ref) {
                    xdc_type_id result;
                    if (f->family == XXDECOMPILER_FAMILY_ARM && source_hidden_result(types, f->callees[j].return_type, width, &result)) {
                        if (g->nodes[i].input_count < 2)
                            return source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "signature", "missing hidden call result argument"), false;
                        objects->types[objects->type_count++] = (xdc_source_type_binding){g->nodes[i].inputs[1], result, true};
                    } else objects->types[objects->type_count++] = (xdc_source_type_binding){(xdc_ir_id)i, f->callees[j].return_type.type_ref - 1, false};
                }
    for (size_t i = 0; i < g->node_count; i++)
        if (xdc_ir_resolve(g, (xdc_ir_id)i) == i && g->nodes[i].type.bits == width && xdc_pc_bits_constant(g->nodes[i].facts)) {
            /* RIP/PC-relative address arithmetic may remain an ADD in the graph.
             * Its full-width proven bits identify the same explicitly bound object. */
            uint64_t address = g->nodes[i].facts.value;
            for (size_t j = 0; j < f->global_count; j++) {
                const xdc_source_global_binding *global = objects->globals + j;
                const xdc_type_node *type = xdc_type_get(types, xdc_type_unalias(types, global->type));
                if (address >= global->address && address - global->address < type->size) {
                    objects->memory[objects->memory_count++] =
                        (xdc_memory_binding){(xdc_ir_id)i, (global->address - address) & xdc_pc_width_mask(width), type->size, true, 0, true};
                    break;
                }
            }
        }
    /* Recover typed pointer loads from exact target member intervals. Integer
     * addresses and casts do not manufacture a record or pointer identity. */
    for (unsigned pass = 0; pass < 64; pass++) {
        bool changed = false;
        for (size_t i = 0; i < g->node_count; i++)
            if (g->nodes[i].op == XDC_IR_LOAD && g->nodes[i].type.kind != XDC_IR_POINTER) {
                xdc_ir_node *n = g->nodes + i;
                xdc_type_id object;
                uint64_t offset;
                if (!source_address_object(g, types, objects, f->global_count, n->inputs[1], &object, &offset, 0)) continue;
                xdc_type_id member = source_member(types, object, offset, n->type.bits, 0);
                const xdc_type_node *target = xdc_type_get(types, xdc_type_unalias(types, member));
                if (target && target->kind == XDC_TYPE_INTEGER && n->type.kind == XDC_IR_INTEGER && n->type.is_signed != target->is_signed) {
                    n->type.is_signed = target->is_signed;
                    changed = true;
                }
                if (!target || target->kind != XDC_TYPE_POINTER) continue;
                xdc_ir_type value = {0};
                if (!source_graph_type(types, member, width, false, &value, r)) return false;
                n->type = value;
                objects->types[objects->type_count++] = (xdc_source_type_binding){(xdc_ir_id)i, member, false};
                changed = true;
            }
        if (!changed) return true;
    }
    return source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "resource-limit", "pointer type propagation limit"), false;
}
/* Frame storage addressed with a variable index, or filled by a callee and read
 * here at offsets above the address it was given, is one object whatever the
 * source called its parts. Its extent is taken up to the next thing that is
 * certainly not part of it: a register save, the stack cookie or the return
 * address. The object keeps the exact frame layout, so an access that lands on
 * a neighbouring variable still reaches the same bytes. */
static const char *source_frame_arrays(source_objects *objects, xdc_ir_graph *g, const xdc_type_graph *types, const xdc_stack_proof *stack, unsigned width,
                                       uint64_t cookie_store, uint64_t saves, bool whole, unsigned home)
{
    typedef struct frame_base {
        uint64_t depth; /* Bytes below the incoming SP. */
        unsigned element;
        bool indexed;
        uint64_t reach; /* The largest constant passed with it: it may be the size. */
    } frame_base;
    frame_base bases[64];
    uint64_t barriers[64];
    size_t saved_at[64]; /* The barrier of each preserved register, plus one. */
    size_t base_count = 0, barrier_count = 0;
    const uint64_t mask = xdc_pc_width_mask(width), sign = UINT64_C(1) << (width - 1);
    xdc_memory probe = {0};
    memset(saved_at, 0, sizeof(saved_at));
    if (!xdc_memory_init_with_frames(&probe, g, objects->memory, objects->memory_count, &stack->frame, 1, 0)) return probe.error;
    const char *error = NULL;
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_stack_access *access = stack->accesses + i;
        if ((n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) && access->indexed && !access->object_size && (access->object_offset & sign)) {
            unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
            if (base_count == 64) error = "indexed frame access limit";
            else bases[base_count++] = (frame_base){(0 - access->object_offset) & mask, bits / 8, true, 0};
        } else if (n->op == XDC_IR_STORE && access->allocated && (access->offset & sign)) {
            xdc_ir_id stored = xdc_ir_resolve(g, n->inputs[2]);
            bool save = n->origin.address == cookie_store && cookie_store;
            size_t reg = 64;
            for (size_t v = 0; !save && v < g->variable_count; v++)
                /* The registers a callee preserves; not a spilled argument. */
                if (v < 64 && saves >> v & 1 && g->variable_bits[v] == width && xdc_ir_resolve(g, g->initial[v]) == stored) save = true, reg = v;
            const uint64_t depth = (0 - access->offset) & mask;
            if (save && reg < 64 && saved_at[reg]) {
                /* GCC pushes a register again only to make room: the save is the first. */
                if (depth < barriers[saved_at[reg] - 1]) barriers[saved_at[reg] - 1] = depth;
            } else if (save && barrier_count < 64) {
                barriers[barrier_count++] = depth;
                if (reg < 64) saved_at[reg] = barrier_count;
            }
        } else if (n->op == XDC_IR_CALL)
            for (size_t j = 1; !error && j < n->input_count; j++) {
                xdc_ir_id argument = xdc_ir_resolve(g, n->inputs[j]);
                if (g->nodes[argument].type.bits != width) continue;
                xdc_memory_address address;
                if (g->nodes[argument].op == XDC_IR_LOAD) {
                    xdc_memory_proof pushed;
                    if (!xdc_memory_load(&probe, argument, &pushed)) {
                        error = probe.error;
                        break;
                    }
                    if (pushed.forwarded_value == XDC_IR_NONE || pushed.forwarded_bit_offset) continue;
                    argument = pushed.forwarded_value;
                }
                if (!xdc_memory_resolve_address(&probe, argument, &address)) {
                    error = probe.error;
                    break;
                }
                if (address.kind != XDC_MEMORY_STACK_RELATIVE || address.base != stack->root || !(address.offset & sign)) continue;
                if (base_count == 64) error = "frame address argument limit";
                else {
                    frame_base *given = bases + base_count++;
                    *given = (frame_base){(0 - address.offset) & mask, 0, false, 0};
                    for (size_t k = 1; whole && k < n->input_count; k++) {
                        const xdc_ir_node *size = g->nodes + xdc_ir_resolve(g, n->inputs[k]);
                        if (size->op == XDC_IR_CONSTANT && size->immediate <= given->depth && size->immediate > given->reach) given->reach = size->immediate;
                    }
                }
            }
    }
    xdc_memory_free(&probe);
    /* Deepest base first; an object absorbs every base inside it. */
    uint64_t top = UINT64_MAX;
    while (!error) {
        size_t pick = SIZE_MAX;
        for (size_t i = 0; i < base_count; i++)
            if (bases[i].depth < top && (pick == SIZE_MAX || bases[i].depth > bases[pick].depth || (bases[i].depth == bases[pick].depth && bases[i].indexed))) pick = i;
        if (pick == SIZE_MAX) break;
        const frame_base base = bases[pick];
        top = base.depth;
        /* No object starts at a register save: the index reaches below it. */
        for (size_t i = 0; base.indexed && i < barrier_count; i++)
            if (barriers[i] == base.depth) return "indexed frame access starts at a saved register";
        uint64_t end = 0; /* Depth of the first byte past the object. */
        for (size_t i = 0; i < barrier_count; i++)
            if (barriers[i] < base.depth && barriers[i] > end) end = barriers[i];
        bool indexed = false;
        for (size_t i = 0; i < base_count; i++) indexed = indexed || (bases[i].indexed && bases[i].depth <= base.depth && bases[i].depth > end);
        unsigned element = base.element, least = 2;
        /* No variable lives in the home area of the calls made here: such an
         * address stands for the whole frame (the /RTC1 guard check). */
        const bool frame = !base.indexed && home && ((0 - base.depth - stack->frame.offset) & mask) < home;
        if (frame) element = 4;
        if (!base.indexed && !frame) {
            /* Only an address handed out: reads above it that no other handed
             * out address starts belong to the same object, and so do writes:
             * the callee may read them. */
            uint64_t next = end;
            for (size_t i = 0; i < base_count; i++)
                if (bases[i].depth < base.depth && bases[i].depth > next) next = bases[i].depth;
            for (size_t i = 0; i < base_count; i++)
                if (bases[i].depth == base.depth && base.depth - bases[i].reach < next) next = base.depth - bases[i].reach > end ? base.depth - bases[i].reach : end;
            bool beyond = false;
            for (size_t i = 0; i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                const bool store = n->op == XDC_IR_STORE;
                if ((n->op != XDC_IR_LOAD && !store) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || !stack->accesses[i].allocated ||
                    !(stack->accesses[i].offset & sign))
                    continue;
                const unsigned bytes = (store ? g->nodes[n->inputs[2]].type.bits : n->type.bits) / 8;
                uint64_t depth = (0 - stack->accesses[i].offset) & mask;
                if (depth > base.depth || depth <= next) continue;
                if (depth < base.depth) beyond = true;
                if (!element || bytes < element) element = bytes;
            }
            /* 32-bit ARM: all of it is an object the callee may fill. */
            if (!beyond && !whole) continue;
            if (!element) element = base.depth & 3 ? 1 : 4, least = 1;
            if (!indexed) end = next;
        }
        if (whole && element == 8) element = 4; /* 64-bit integers are pairs of words there. */
        if (element != 1 && element != 2 && element != 4 && element != 8) continue;
        uint64_t offset = (0 - base.depth) & mask, size = (base.depth - end) / element * element;
        if (size < least * element || ((offset - stack->frame.offset) & mask) >= stack->frame.size) continue;
        bool overlap = false;
        for (size_t q = 0; q < objects->local_count; q++) {
            const xdc_source_local_object *previous = objects->locals + q;
            if (((offset - previous->offset) & mask) < previous->size || ((previous->offset - offset) & mask) < size) overlap = true;
        }
        if (overlap) continue;
        xdc_type_id type = XDC_TYPE_NONE;
        for (size_t t = 0; t < types->count && type == XDC_TYPE_NONE; t++)
            if (types->nodes[t].kind == XDC_TYPE_INTEGER && types->nodes[t].size == element && types->nodes[t].is_signed == (element > 1) && types->nodes[t].name)
                type = (xdc_type_id)t;
        if (type == XDC_TYPE_NONE) continue;
        if (objects->local_count == 64 || objects->exposable_count == 64) return "local object count limit";
        xdc_source_local_object *local = objects->locals + objects->local_count++;
        *local = (xdc_source_local_object){stack->root, offset, size, type, {0}, {0}, size / element};
        snprintf(local->name, sizeof(local->name), "a%cStack_%llx", element == 1 ? 'u' : element == 2 ? 's' : element == 4 ? 'i' : 'l', (unsigned long long)base.depth);
        objects->exposable[objects->exposable_count++] = (xdc_ir_object){stack->root, offset, size};
        top = end + 1;
    }
    return error;
}
static bool source_local_objects(source_objects *objects, xdc_ir_graph *g, const xxdecompiler_source_function *f, const xdc_type_graph *types,
                                 const xdc_stack_proof *stack, unsigned width, const xdc_source_local_object *hints, size_t hint_count, uint64_t cookie_store,
                                 xxdecompiler_result *r)
{
    const char *error = NULL;
    xdc_ir_type *recovered_types = NULL;
    uint64_t mask = xdc_pc_width_mask(width);
    /* Explicit declarations come first so their indices match the input. */
    for (size_t i = 0; !error && i < f->local_count; i++) {
        const xxdecompiler_source_local *declared = f->locals + i;
        /* Type ref 0 renames a recovered slot; applied after slot recovery. */
        if (!declared->type_ref) {
            if (f->dialect != XXDECOMPILER_SOURCE_DISPLAY || !source_name(declared->name)) {
                error = "invalid explicit local object";
                break;
            }
            continue;
        }
        const xdc_type_node *type = declared->type_ref && types ? xdc_type_get(types, xdc_type_unalias(types, declared->type_ref - 1)) : NULL;
        uint64_t offset = (uint64_t)declared->stack_offset & mask;
        if (!type || !type->sized || !type->size || !source_name(declared->name)) {
            error = "invalid explicit local object";
            break;
        }
        uint64_t delta = (offset - stack->frame.offset) & mask;
        if (!stack->has_frame || delta >= stack->frame.size || type->size > stack->frame.size - delta) {
            error = "explicit local object lies outside allocated frame storage";
            break;
        }
        char *safe = xdc_identifier(declared->name, XXDECOMPILER_C);
        bool same = safe && !strcmp(safe, declared->name);
        free(safe);
        if (!same) {
            error = "unsupported explicit local spelling";
            break;
        }
        for (size_t k = 0; k < objects->local_count; k++) {
            const xdc_source_local_object *previous = objects->locals + k;
            if (((offset - previous->offset) & mask) < previous->size || ((previous->offset - offset) & mask) < type->size || !strcmp(previous->name, declared->name)) {
                error = "overlapping or duplicate explicit local objects";
                break;
            }
        }
        for (size_t k = 0; !error && k < f->global_count; k++)
            if (!strcmp(f->globals[k].name, declared->name)) error = "explicit local collides with a global";
        for (size_t k = 0; !error && k < f->parameter_count; k++)
            if (f->parameters[k].name && !strcmp(f->parameters[k].name, declared->name)) error = "explicit local collides with a parameter";
        if (error) break;
        xdc_source_local_object *local = objects->locals + objects->local_count++;
        *local = (xdc_source_local_object){stack->root, offset, type->size, declared->type_ref - 1, {0}, {0}};
        snprintf(local->name, sizeof(local->name), "%s", declared->name);
        objects->explicit_source[objects->explicit_count] = i;
        objects->exposable[objects->explicit_count++] = (xdc_ir_object){stack->root, offset, type->size};
    }
    objects->exposable_count = objects->explicit_count;
    /* C object model: a frame address passed where the callee declares a
     * pointer to a complete record names an object of that record type
     * (Ghidra types such a stack object from the prototype). */
    if (!error && f->c_object_model && stack->has_frame && types) {
        xdc_memory probe = {0};
        if (!xdc_memory_init_with_frames(&probe, g, objects->memory, objects->memory_count, &stack->frame, 1, 0)) error = probe.error;
        for (size_t i = 0; !error && i < g->node_count; i++) {
            const xdc_ir_node *call = g->nodes + i;
            if (call->op != XDC_IR_CALL || call->block == XDC_IR_NONE || !g->blocks[call->block].reachable) continue;
            const xxdecompiler_source_callee *callee = NULL;
            for (size_t j = 0; j < f->callee_count; j++)
                if (f->callees[j].address == call->immediate) callee = f->callees + j;
            if (!callee) continue;
            for (size_t k = 0; !error && k < callee->parameter_count && k + 1 < call->input_count; k++) {
                xxdecompiler_type_ref ref = callee->parameters[k].type.type_ref;
                const xdc_type_node *pointer = ref ? xdc_type_get(types, xdc_type_unalias(types, ref - 1)) : NULL;
                if (!pointer || pointer->kind != XDC_TYPE_POINTER) continue;
                xdc_type_id element = xdc_type_unalias(types, pointer->element);
                const xdc_type_node *record = xdc_type_get(types, element);
                /* A character pointee names a buffer: Ghidra synthesizes an
                 * element array over the contiguous bytes stored from there. */
                unsigned character = 0;
                for (xdc_type_id walk = pointer->element, steps = 0; steps < 16; steps++) {
                    const xdc_type_node *w = xdc_type_get(types, walk);
                    if (!w) break;
                    if (w->name && !strcmp(w->name, "char")) character = 1;
                    else if (w->name && !strcmp(w->name, "wchar2")) character = 2;
                    else if (w->name && !strcmp(w->name, "wchar4")) character = 4;
                    if (character || w->kind != XDC_TYPE_ALIAS) break;
                    walk = w->element;
                }
                /* A scalar pointee names an element array only when indexed
                 * arithmetic strides it (checked below); otherwise the slot
                 * stays an ordinary scalar. */
                bool scalar =
                    !character && record && (record->kind == XDC_TYPE_INTEGER || record->kind == XDC_TYPE_FLOAT) && record->sized && record->size && record->size <= 8;
                if (!character && !scalar && (!record || (record->kind != XDC_TYPE_STRUCT && record->kind != XDC_TYPE_UNION) || !record->sized || !record->size))
                    continue;
                if (character && (!record || !record->sized || record->size != character)) continue;
                /* Argument registers follow the declared parameter order. */
                xdc_ir_id argument = XDC_IR_NONE;
                for (size_t a = 1; a < call->input_count; a++)
                    if (g->nodes[xdc_ir_resolve(g, call->inputs[a])].type.bits == width && a - 1 == k) argument = call->inputs[a];
                if (argument == XDC_IR_NONE) continue;
                xdc_memory_address address;
                if (!xdc_memory_resolve_address(&probe, argument, &address)) {
                    error = probe.error;
                    break;
                }
                if (address.kind != XDC_MEMORY_STACK_RELATIVE || address.base != stack->root) continue;
                uint64_t delta = (address.offset - stack->frame.offset) & mask;
                uint64_t object_size = record->size, count = 0;
                /* The incoming argument area above the return address: a
                 * scalar there is a stack parameter slot or caller-area local
                 * (Ghidra's iStack00000008), never part of this frame. */
                bool incoming = scalar && !(address.offset >> (width - 1)) && address.offset >= width / 8 && address.offset < 0x1000 && !(address.offset % (width / 8));
                if (!incoming && !character && f->c_object_model && stack->accesses) {
                    /* Index arithmetic striding whole records from this object:
                     * Ghidra types it as an array of the record, up to the next
                     * frame access above it. */
                    uint64_t upper = (stack->frame.offset + stack->frame.size - address.offset) & mask;
                    for (size_t s2 = 0; s2 < g->node_count; s2++)
                        if (stack->accesses[s2].allocated) {
                            uint64_t at = (stack->accesses[s2].offset - address.offset) & mask;
                            if (at >= record->size && at < upper) upper = at;
                        }
                    /* Another frame address handed to a call starts another object. */
                    for (size_t c2 = 0; c2 < g->node_count; c2++)
                        if (g->nodes[c2].op == XDC_IR_CALL && g->nodes[c2].block != XDC_IR_NONE && g->blocks[g->nodes[c2].block].reachable)
                            for (size_t a2 = 1; a2 < g->nodes[c2].input_count; a2++) {
                                xdc_memory_address other;
                                if (!xdc_memory_resolve_address(&probe, g->nodes[c2].inputs[a2], &other) || other.kind != XDC_MEMORY_STACK_RELATIVE ||
                                    other.base != stack->root)
                                    continue;
                                uint64_t at = (other.offset - address.offset) & mask;
                                if (at && at < upper) upper = at;
                            }
                    bool strided = false;
                    for (size_t s2 = 0; s2 < g->node_count && !strided; s2++) {
                        const xdc_ir_node *m = g->nodes + s2;
                        if ((m->op != XDC_IR_LOAD && m->op != XDC_IR_STORE) || m->block == XDC_IR_NONE || !g->blocks[m->block].reachable || stack->accesses[s2].allocated)
                            continue;
                        xdc_memory_address anchor;
                        uint64_t stride;
                        if (!xdc_memory_address_stride(&probe, m->inputs[1], &anchor, &stride) || xdc_ir_resolve(g, anchor.base) != xdc_ir_resolve(g, stack->root))
                            continue;
                        uint64_t from = (anchor.offset - address.offset) & mask;
                        /* A scalar array's index may carry a constant element
                         * adjustment: its anchor may sit up to one extent away. */
                        bool near = from < upper || (scalar && (from == upper || ((address.offset - anchor.offset) & mask) <= upper));
                        if (near && stride && stride % record->size == 0) strided = true;
                    }
                    if (strided && upper / record->size >= 2) {
                        count = upper / record->size;
                        object_size = count * record->size;
                    }
                    if (scalar && !count) continue;
                }
                if (scalar && !count && !incoming) continue;
                if (character) {
                    /* Contiguous stored extent starting at the argument. */
                    uint64_t extent = 0;
                    bool grew = true;
                    while (grew && extent < 4096) {
                        grew = false;
                        for (size_t s = 0; s < g->node_count; s++) {
                            const xdc_ir_node *st = g->nodes + s;
                            if (st->op != XDC_IR_STORE || st->block == XDC_IR_NONE || !g->blocks[st->block].reachable) continue;
                            /* A prologue spill of an incoming register is not buffer data. */
                            bool spill = false;
                            xdc_ir_id stored = xdc_ir_resolve(g, st->inputs[2]);
                            for (size_t v = 0; v < g->variable_count; v++)
                                if (g->variable_bits[v] && xdc_ir_resolve(g, g->initial[v]) == stored && !(v < 128 && g->argument_variables[v / 64] >> (v % 64) & 1)) spill = true;
                            if (spill) continue;
                            xdc_memory_address at;
                            if (!xdc_memory_resolve_address(&probe, st->inputs[1], &at)) {
                                error = probe.error;
                                break;
                            }
                            if (at.kind != XDC_MEMORY_STACK_RELATIVE || at.base != stack->root) continue;
                            uint64_t from = (at.offset - address.offset) & mask, bytes = g->nodes[st->inputs[2]].type.bits / 8;
                            if (from <= extent && from + bytes > extent) {
                                extent = from + bytes;
                                grew = true;
                            }
                        }
                        if (error) break;
                    }
                    if (error) break;
                    count = extent / character;
                    object_size = count * character;
                    if (!count) continue;
                }
                if (!incoming && (delta >= stack->frame.size || object_size > stack->frame.size - delta)) continue;
                bool overlap = false;
                for (size_t q = 0; q < objects->local_count; q++) {
                    const xdc_source_local_object *previous = objects->locals + q;
                    if (((address.offset - previous->offset) & mask) < previous->size || ((previous->offset - address.offset) & mask) < object_size) overlap = true;
                }
                if (overlap || objects->local_count == 64 || objects->exposable_count == 64) continue;
                xdc_source_local_object *local = objects->locals + objects->local_count++;
                *local = (xdc_source_local_object){stack->root, address.offset, object_size, element, {0}, {0}, count};
                if (character) snprintf(local->name, sizeof(local->name), "a%cStack_%llx", character == 1 ? 'c' : 'w', (unsigned long long)((0 - address.offset) & mask));
                else if (incoming) {
                    unsigned char initial = record->name ? (unsigned char)record->name[0] : 'u';
                    if (initial >= 'A' && initial <= 'Z') initial = (unsigned char)(initial - 'A' + 'a');
                    if (initial < 'a' || initial > 'z') initial = 'u';
                    snprintf(local->name, sizeof(local->name), "%cStack%08llx", initial, (unsigned long long)address.offset);
                } else {
                    unsigned char initial = record->name ? (unsigned char)record->name[0] : 'a';
                    if (initial >= 'A' && initial <= 'Z') initial = (unsigned char)(initial - 'A' + 'a');
                    if (initial < 'a' || initial > 'z') initial = 'a';
                    snprintf(local->name, sizeof(local->name), count ? "a%cStack_%llx" : "%cStack_%llx", initial, (unsigned long long)((0 - address.offset) & mask));
                }
                bool used = false;
                for (size_t q = 0; q < types->count; q++)
                    if (types->nodes[q].name && !strcmp(local->name, types->nodes[q].name)) used = true;
                for (size_t q = 0; q < f->global_count; q++)
                    if (!strcmp(local->name, f->globals[q].name)) used = true;
                for (size_t q = 0; q + 1 < objects->local_count; q++)
                    if (!strcmp(local->name, objects->locals[q].name)) used = true;
                if (used) {
                    objects->local_count--;
                    continue;
                }
                objects->exposable[objects->exposable_count++] = (xdc_ir_object){stack->root, address.offset, object_size};
            }
        }
        xdc_memory_free(&probe);
    }
    if (!error && f->msvc_c && f->c_object_model && stack->has_frame && types) {
        const bool a32 = f->family == XXDECOMPILER_FAMILY_ARM && width == 32;
        bool ebx_argument = false; /* Watcom: a spilled argument, not a save. */
        for (size_t i = 0; f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && i < f->parameter_count; i++) ebx_argument = ebx_argument || f->parameters[i].register_index == 3;
        /* The registers a function preserves; AArch64: X19-X30, and V8-V15 as the lifter numbers them. */
        uint64_t saves = a32 ? UINT64_C(0x4ff0) : f->family == XXDECOMPILER_FAMILY_ARM ? UINT64_C(0x7ff80000) | UINT64_C(0xff) << 45 : ebx_argument ? UINT64_C(0xf0e0) : f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV ? UINT64_C(0xf028) : UINT64_C(0xf0e8);
#if XXDECOMPILER_ENABLE_ARM
        const xdc_risc_target *risc = xdc_risc_target_of(f->family, f->mode);
        if (risc) saves = risc->preserved_general | UINT64_C(0x40000000) | (uint64_t)risc->preserved_float << XDC_A64_V0;
#endif
        error = source_frame_arrays(objects, g, types, stack, width, cookie_store, saves, a32, f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS ? 32 : 0);
    }
    if (!error && objects->exposable_count) {
        g->objects = objects->exposable;
        g->object_count = objects->exposable_count;
    }
    /* Implicit frame slots found by an earlier lowering stay memory variables:
     * their loads are retained rather than forwarded from earlier stores. */
    for (size_t i = 0; !error && i < hint_count; i++) {
        if (objects->local_count == 64) {
            error = "implicit frame slot count limit";
            break;
        }
        objects->locals[objects->local_count] = hints[i];
        objects->locals[objects->local_count].base = stack->root;
        objects->local_count++;
    }
    xdc_memory memory = {0};
    if (!error && !xdc_memory_init_with_frames(&memory, g, objects->memory, objects->memory_count, stack->has_frame ? &stack->frame : NULL, stack->has_frame ? 1 : 0, 0))
        error = memory.error;
    for (size_t i = 0; !error && f->family == XXDECOMPILER_FAMILY_ARM && i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_CALL)
            for (size_t j = 0; j < f->callee_count; j++)
                if (g->nodes[i].immediate == f->callees[j].address) {
                    xdc_type_id result;
                    if (!source_hidden_result(types, f->callees[j].return_type, width, &result)) continue;
                    const xdc_type_node *type = xdc_type_get(types, xdc_type_unalias(types, result));
                    const xdc_ir_node *call = g->nodes + i;
                    xdc_memory_address address;
                    if (!xdc_memory_resolve_address(&memory, call->inputs[1], &address)) {
                        error = memory.error;
                        break;
                    }
                    if (address.kind != XDC_MEMORY_STACK_RELATIVE || address.base != stack->root) continue;
                    uint64_t active = stack->entry_bytes[call->block], delta = (address.offset + active) & xdc_pc_width_mask(width);
                    if (!stack->has_frame || delta >= active || type->size > active - delta) {
                        error = "indirect result object is outside live stack allocation";
                        break;
                    }
                    bool found = false;
                    for (size_t k = 0; k < objects->local_count; k++) {
                        const xdc_source_local_object *previous = objects->locals + k;
                        uint64_t gap = (address.offset - previous->offset) & xdc_pc_width_mask(width);
                        bool overlaps = gap < previous->size || ((previous->offset - address.offset) & xdc_pc_width_mask(width)) < type->size;
                        if (!overlaps) continue;
                        if (address.offset != previous->offset || type->size != previous->size || result != previous->type) {
                            error = "overlapping local object identities require lifetime recovery";
                            break;
                        }
                        found = true;
                    }
                    if (error || found) continue;
                    if (objects->local_count == 64) {
                        error = "local object count limit";
                        break;
                    }
                    xdc_source_local_object *local = objects->locals + objects->local_count++;
                    *local = (xdc_source_local_object){address.base, address.offset, type->size, result, {0}, {0}};
                    unsigned char initial = type->name ? (unsigned char)type->name[0] : 'a';
                    if (initial >= 'A' && initial <= 'Z') initial = (unsigned char)(initial - 'A' + 'a');
                    if (initial < 'a' || initial > 'z') initial = 'a';
                    char base[40];
                    snprintf(base, sizeof(base), "%cStack_%llx", initial, (unsigned long long)((0 - address.offset) & xdc_pc_width_mask(width)));
                    for (size_t attempt = 0;; attempt++) {
                        if (attempt) snprintf(local->name, sizeof(local->name), "%s_%zu", base, attempt);
                        else snprintf(local->name, sizeof(local->name), "%s", base);
                        bool used = false;
                        for (size_t k = 0; k < types->count; k++)
                            if (types->nodes[k].name && !strcmp(local->name, types->nodes[k].name)) used = true;
                        for (size_t k = 0; k < f->global_count; k++)
                            if (!strcmp(local->name, f->globals[k].name)) used = true;
                        for (size_t k = 0; k + 1 < objects->local_count; k++)
                            if (!strcmp(local->name, objects->locals[k].name)) used = true;
                        for (size_t k = 0; k <= f->callee_count; k++) {
                            char *safe = xdc_identifier(k ? f->callees[k - 1].name : f->name, XXDECOMPILER_C);
                            if (!safe) {
                                error = "local object identity allocation";
                                break;
                            }
                            used = used || !strcmp(local->name, safe);
                            free(safe);
                        }
                        if (error || !used) break;
                        if (attempt > types->count + f->global_count + f->callee_count + objects->local_count) {
                            error = "local object identity limit";
                            break;
                        }
                    }
                }
    if (!error && objects->local_count) {
        objects->retain_loads = calloc(g->node_count, 1);
        recovered_types = calloc(g->node_count, sizeof(*recovered_types));
        if (!objects->retain_loads || !recovered_types) error = "local object load allocation";
    }
    for (size_t i = 0; !error && objects->local_count && i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_LOAD) {
            xdc_ir_node *n = g->nodes + i;
            xdc_memory_address address;
            if (!xdc_memory_resolve_address(&memory, n->inputs[1], &address)) {
                error = memory.error;
                break;
            }
            if (address.kind != XDC_MEMORY_STACK_RELATIVE) continue;
            for (size_t j = 0; j < objects->local_count; j++) {
                const xdc_source_local_object *local = objects->locals + j;
                uint64_t offset = (address.offset - local->offset) & xdc_pc_width_mask(width);
                if (address.base != local->base || offset >= local->size || n->type.bits / 8 > local->size - offset) continue;
                if (local->type == XDC_TYPE_NONE) {
                    if (offset || n->type.bits != local->size * 8) {
                        error = "implicit frame slot access changed extent";
                        break;
                    }
                    recovered_types[i] = local->scalar;
                    objects->retain_loads[i] = 2;
                    /* Float slots stay integer-carried in the graph; the printer
                     * applies the IEEE view of the slot. */
                    if (local->scalar.kind == XDC_IR_FLOAT) recovered_types[i] = (xdc_ir_type){local->scalar.bits, XDC_IR_INTEGER, false, 0, false};
                    continue;
                }
                if (!local->count && n->type.kind == XDC_IR_INTEGER && bitfield_storage(types, local->type, offset, n->type.bits / 8)) {
                    /* A bitfield storage-unit load; DISPLAY reads its fields. */
                    objects->retain_loads[i] = 3;
                    recovered_types[i] = n->type;
                    continue;
                }
                if (!local->count && n->type.kind == XDC_IR_INTEGER && enum_piece(types, local->type, offset, n->type.bits / 8, 0)) {
                    /* A partial read of an enum member (DISPLAY: Ghidra piece). */
                    objects->retain_loads[i] = 1;
                    recovered_types[i] = n->type;
                    continue;
                }
                const xdc_type_node *element_node = local->count ? xdc_type_get(types, xdc_type_unalias(types, local->type)) : NULL;
                xdc_type_id member = source_member(types, local->type, element_node && element_node->size ? offset % element_node->size : offset, n->type.bits, 0);
                const xdc_type_node *field = xdc_type_get(types, xdc_type_unalias(types, member));
                /* A part of a scalar local (Ghidra SUBPIECE: (int4)local, local._2_2_). */
                const xdc_type_node *whole = local->count ? NULL : xdc_type_get(types, xdc_type_unalias(types, local->type));
                if ((!field || field->size * 8 != n->type.bits) && whole &&
                    (whole->kind == XDC_TYPE_INTEGER || whole->kind == XDC_TYPE_POINTER || whole->kind == XDC_TYPE_ENUM) && n->type.kind == XDC_IR_INTEGER &&
                    n->type.bits < whole->size * 8 && offset + n->type.bits / 8 <= whole->size) {
                    objects->retain_loads[i] = 1;
                    recovered_types[i] = n->type;
                    continue;
                }
                if (!field || (field->kind != XDC_TYPE_INTEGER && field->kind != XDC_TYPE_ENUM && field->kind != XDC_TYPE_POINTER)) {
                    /* A wide load exactly covering consecutive scalar members is
                     * a partial-split copy; DISPLAY renders it member by member. */
                    bool covered = !field && n->type.kind == XDC_IR_INTEGER && n->type.bits > 8;
                    if (covered && local->count) {
                        /* Synthesized element array: a wide access spans whole elements. */
                        if (element_node && element_node->size && n->type.bits % (element_node->size * 8) == 0 && offset % element_node->size == 0 &&
                            n->type.bits / 8 > element_node->size) {
                            objects->retain_loads[i] = 1;
                            recovered_types[i] = n->type;
                            continue;
                        }
                        covered = false;
                    }
                    for (unsigned at = 0, bytes = n->type.bits / 8; covered && at < bytes;) {
                        unsigned found = 0;
                        for (unsigned c = 8; c && !found; c >>= 1)
                            if (c <= bytes - at) {
                                const xdc_type_node *piece = xdc_type_get(types, xdc_type_unalias(types, source_member(types, local->type, offset + at, c * 8, 0)));
                                if (piece && (piece->kind == XDC_TYPE_INTEGER || piece->kind == XDC_TYPE_ENUM || piece->kind == XDC_TYPE_POINTER)) found = c;
                            }
                        if (!found || found * 8 == n->type.bits) covered = false;
                        at += found;
                    }
                    if (!covered) {
                        error = "local aggregate load needs an exact scalar member";
                        break;
                    }
                    objects->retain_loads[i] = 1;
                    recovered_types[i] = n->type;
                    continue;
                }
                xdc_ir_type recovered = {0};
                if (!source_graph_type(types, member, width, false, &recovered, r) || recovered.bits != n->type.bits) {
                    error = "local aggregate load representation";
                    break;
                }
                recovered_types[i] = recovered;
                objects->retain_loads[i] = 1;
            }
        }
    xdc_memory_free(&memory);
    if (!error && recovered_types)
        for (size_t i = 0; i < g->node_count; i++)
            if (objects->retain_loads[i]) {
                g->nodes[i].type = recovered_types[i];
                /* An array filled in a loop: no proof that every element was
                 * written, but the C reads the same object where it was not. */
                if (f->msvc_c && objects->retain_loads[i] == 1) objects->retain_loads[i] = 2;
            }
    free(recovered_types);
    if (error) return source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "local-object", error), false;
    return true;
}
/* value = formal + c where the formal points to a record whose member at
 * offset c is an array of a scalar: the element pointer view. */
static bool member_array_address(const xdc_ir_graph *g, const xxdecompiler_source_function *f, const xdc_type_graph *types, xdc_ir_id value, xdc_ir_type *out)
{
    if (!types || !f->parameters) return false;
    const xdc_ir_node *n = g->nodes + value;
    if (n->op != XDC_IR_ADD || n->input_count != 2) return false;
    xdc_ir_id base = xdc_ir_resolve(g, n->inputs[0]), constant = xdc_ir_resolve(g, n->inputs[1]);
    if (g->nodes[base].op == XDC_IR_CONSTANT) {
        xdc_ir_id t = base;
        base = constant;
        constant = t;
    }
    if (g->nodes[base].op != XDC_IR_PARAMETER || g->nodes[constant].op != XDC_IR_CONSTANT || !g->nodes[base].name) return false;
    const xxdecompiler_source_parameter *formal = NULL;
    for (size_t i = 0; i < f->parameter_count; i++)
        if (f->parameters[i].name && !strcmp(f->parameters[i].name, g->nodes[base].name)) formal = f->parameters + i;
    if (!formal || !formal->type.type_ref) return false;
    const xdc_type_node *pointer = xdc_type_get(types, xdc_type_unalias(types, formal->type.type_ref - 1));
    if (!pointer || pointer->kind != XDC_TYPE_POINTER || pointer->relative) return false;
    const xdc_type_node *record = xdc_type_get(types, xdc_type_unalias(types, pointer->element));
    if (!record || (record->kind != XDC_TYPE_STRUCT && record->kind != XDC_TYPE_UNION)) return false;
    for (size_t i = 0; i < record->field_count; i++)
        if (record->fields[i].offset == g->nodes[constant].immediate && !record->fields[i].bit_width) {
            const xdc_type_node *array = xdc_type_get(types, xdc_type_unalias(types, record->fields[i].type));
            const xdc_type_node *element = array && array->kind == XDC_TYPE_ARRAY ? xdc_type_get(types, xdc_type_unalias(types, array->element)) : NULL;
            if (!element || element->kind != XDC_TYPE_INTEGER || !element->value_bits || element->value_bits > 64) return false;
            *out = (xdc_ir_type){g->nodes[value].type.bits, XDC_IR_POINTER, false, element->value_bits, element->is_signed};
            return true;
        }
    return false;
}
/* Frame slots that private lowering could not turn into values (for example a
 * loop-carried slot that is unwritten on a zero-trip path) remain memory. In
 * DISPLAY they become implicit scalar objects, provided every remaining access
 * to an overlapping range uses exactly the same offset and width. */
static bool source_implicit_slots(source_objects *objects, xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_private_lowering *lowering, unsigned width,
                                  const xxdecompiler_source_function *f, const xdc_type_graph *types, xxdecompiler_result *r)
{
    if (!stack->has_frame) return true;
    xdc_memory memory = {0};
    const char *error = NULL;
    uint64_t mask = xdc_pc_width_mask(width);
    if (!xdc_memory_init_with_frames(&memory, g, objects->memory, objects->memory_count, &stack->frame, 1, 0)) error = memory.error;
    size_t first = objects->local_count;
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        bool load = n->op == XDC_IR_LOAD, store = n->op == XDC_IR_STORE && !(lowering->private_store && lowering->private_store[i]);
        if (!load && !store) continue;
        unsigned bits = load ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
        xdc_memory_address address;
        if (!xdc_memory_resolve_address(&memory, n->inputs[1], &address)) {
            error = memory.error;
            break;
        }
        if (address.kind != XDC_MEMORY_STACK_RELATIVE || address.base != xdc_ir_resolve(g, stack->root) || !stack->accesses[i].allocated) continue;
        uint64_t delta = (address.offset - stack->frame.offset) & mask;
        if (delta >= stack->frame.size || bits / 8 > stack->frame.size - delta) continue;
        bool inside = false;
        for (size_t k = 0; k < first; k++) {
            const xdc_source_local_object *o = objects->locals + k;
            uint64_t d = (address.offset - o->offset) & mask;
            if (d < o->size || ((o->offset - address.offset) & mask) < bits / 8) inside = true;
        }
        if (inside) continue;
        if (bits != 8 && bits != 16 && bits != 32 && bits != 64) {
            error = "implicit frame slot has an unsupported width";
            break;
        }
        size_t found = SIZE_MAX;
        for (size_t k = first; k < objects->local_count; k++) {
            xdc_source_local_object *o = objects->locals + k;
            bool overlap = ((address.offset - o->offset) & mask) < o->size || ((o->offset - address.offset) & mask) < bits / 8;
            if (!overlap) continue;
            if (o->offset != address.offset) {
                error = "implicit frame slots overlap at different offsets";
                break;
            }
            /* One slot accessed at several widths is one object of the widest
             * extent: a narrower access is a piece of it. */
            if (o->size != bits / 8 && o->scalar.kind != XDC_IR_INTEGER) {
                error = "implicit frame slots overlap with different extents";
                break;
            }
            if (o->size < bits / 8) {
                o->size = bits / 8;
                o->scalar.bits = bits;
            }
            found = k;
        }
        if (error) break;
        bool is_signed = load ? false : g->nodes[n->inputs[2]].type.is_signed;
        if (found == SIZE_MAX) {
            if (objects->local_count == 64) {
                error = "implicit frame slot count limit";
                break;
            }
            found = objects->local_count++;
            objects->locals[found] = (xdc_source_local_object){stack->root, address.offset, bits / 8, XDC_TYPE_NONE, {0}, {bits, XDC_IR_INTEGER, false, 0, false}};
        }
        if (is_signed) objects->locals[found].scalar.is_signed = true;
        /* A slot holding a typed pointer (a spilled pointer argument) keeps
         * the pointer view; arithmetic updates of it stay pointers. */
        if (!load && bits == width) {
            xdc_ir_id stored = xdc_ir_resolve(g, n->inputs[2]);
            const xdc_ir_node *v = g->nodes + stored;
            if (v->type.kind == XDC_IR_POINTER && v->type.pointee_bits && objects->locals[found].scalar.kind == XDC_IR_INTEGER &&
                !objects->locals[found].scalar.is_signed)
                objects->locals[found].scalar = v->type;
            /* The address of a scalar-array member of a typed record formal
             * (ptr->arr) is a pointer to that element (Ghidra: char *). */
            xdc_ir_type element;
            if (objects->locals[found].scalar.kind == XDC_IR_INTEGER && member_array_address(g, f, types, stored, &element)) objects->locals[found].scalar = element;
        }
    }
    /* A slot whose address is passed where the callee declares a pointer to
     * a same-size integer takes that integer's signedness (Ghidra types it
     * from the prototype). */
    for (size_t i = 0; !error && types && i < g->node_count; i++) {
        const xdc_ir_node *call = g->nodes + i;
        if (call->op != XDC_IR_CALL || call->block == XDC_IR_NONE || !g->blocks[call->block].reachable) continue;
        const xxdecompiler_source_callee *callee = NULL;
        for (size_t j = 0; j < f->callee_count; j++)
            if (f->callees[j].address == call->immediate) callee = f->callees + j;
        for (size_t k = 0; callee && k < callee->parameter_count && k + 1 < call->input_count; k++) {
            xxdecompiler_type_ref ref = callee->parameters[k].type.type_ref;
            const xdc_type_node *pointer = ref ? xdc_type_get(types, xdc_type_unalias(types, ref - 1)) : NULL;
            const xdc_type_node *element = pointer && pointer->kind == XDC_TYPE_POINTER ? xdc_type_get(types, xdc_type_unalias(types, pointer->element)) : NULL;
            if (!element || element->kind != XDC_TYPE_INTEGER || !element->sized) continue;
            xdc_memory_address address;
            if (!xdc_memory_resolve_address(&memory, call->inputs[k + 1], &address)) {
                error = memory.error;
                break;
            }
            if (address.kind != XDC_MEMORY_STACK_RELATIVE) continue;
            for (size_t q = first; q < objects->local_count; q++)
                if (objects->locals[q].offset == address.offset && objects->locals[q].size == element->size && objects->locals[q].scalar.kind == XDC_IR_INTEGER)
                    objects->locals[q].scalar.is_signed = element->is_signed;
        }
    }
    /* DISPLAY: a 32/64-bit slot carrying IEEE values (stored from a float
     * reinterpretation, or loaded into one) is a floating variable. */
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        bool floating = false;
        if (n->op == XDC_IR_STORE) {
            /* Through register views (XMM low-lane truncation/insertion). */
            xdc_ir_id v = xdc_ir_resolve(g, n->inputs[2]);
            for (unsigned steps = 0; steps < 8 && v < g->node_count; steps++) {
                const xdc_ir_node *m = g->nodes + v;
                if (m->type.kind == XDC_IR_FLOAT || (m->op == XDC_IR_BITCAST && g->nodes[m->inputs[0]].type.kind == XDC_IR_FLOAT)) {
                    floating = true;
                    break;
                }
                if (m->op == XDC_IR_TRUNC || m->op == XDC_IR_COPY || m->op == XDC_IR_ZEXT || (m->op == XDC_IR_EXTRACT && !m->immediate))
                    v = xdc_ir_resolve(g, m->inputs[0]);
                else if (m->op == XDC_IR_INSERT && m->input_count == 2 && !m->immediate) v = xdc_ir_resolve(g, m->inputs[1]);
                else break;
            }
        } else {
            /* Forward through the same views to a float reinterpretation. */
            xdc_ir_id frontier[16];
            size_t count = 0;
            frontier[count++] = (xdc_ir_id)i;
            for (size_t head = 0; head < count && !floating; head++)
                for (size_t u = 0; u < g->node_count && !floating; u++) {
                    const xdc_ir_node *m = g->nodes + u;
                    bool uses = false;
                    for (size_t a2 = 0; a2 < m->input_count; a2++)
                        if (xdc_ir_resolve(g, m->inputs[a2]) == frontier[head]) uses = true;
                    if (!uses) continue;
                    if ((m->op == XDC_IR_BITCAST && m->type.kind == XDC_IR_FLOAT) || xdc_ir_is_fp_operation(m->op)) floating = true;
                    else if ((m->op == XDC_IR_TRUNC || m->op == XDC_IR_COPY || m->op == XDC_IR_ZEXT || m->op == XDC_IR_INSERT || m->op == XDC_IR_PHI) && count < 16)
                        frontier[count++] = (xdc_ir_id)u;
                }
        }
        if (!floating) continue;
        xdc_memory_address address;
        if (!xdc_memory_resolve_address(&memory, n->inputs[1], &address)) {
            error = memory.error;
            break;
        }
        for (size_t k = first; k < objects->local_count; k++) {
            xdc_source_local_object *o = objects->locals + k;
            if (address.kind == XDC_MEMORY_STACK_RELATIVE && address.offset == o->offset && (o->size == 4 || o->size == 8) && o->scalar.kind == XDC_IR_INTEGER)
                o->scalar = (xdc_ir_type){(unsigned)o->size * 8, XDC_IR_FLOAT, false, 0, false};
        }
    }
    /* A loaded value consumed by a signed operation prefers a signed view. */
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_SEXT && n->op != XDC_IR_SLT && n->op != XDC_IR_SLE && n->op != XDC_IR_ASHR && n->op != XDC_IR_SDIV && n->op != XDC_IR_SUB_OVERFLOW &&
            n->op != XDC_IR_ADD_OVERFLOW)
            continue;
        for (size_t p = 0; p < n->input_count; p++) {
            xdc_ir_id v = xdc_ir_resolve(g, n->inputs[p]);
            for (unsigned steps = 0; steps < 16 && v < g->node_count; steps++) {
                const xdc_ir_node *m = g->nodes + v;
                if (m->op == XDC_IR_TRUNC || m->op == XDC_IR_COPY || m->op == XDC_IR_ZEXT || (m->op == XDC_IR_EXTRACT && !m->immediate))
                    v = xdc_ir_resolve(g, m->inputs[0]);
                else if (m->op == XDC_IR_INSERT && m->input_count == 2 && !m->immediate) v = xdc_ir_resolve(g, m->inputs[1]);
                else break;
            }
            if (v >= g->node_count || g->nodes[v].op != XDC_IR_LOAD) continue;
            xdc_memory_address address;
            if (!xdc_memory_resolve_address(&memory, g->nodes[v].inputs[1], &address)) {
                error = memory.error;
                break;
            }
            for (size_t k = first; k < objects->local_count; k++)
                if (address.kind == XDC_MEMORY_STACK_RELATIVE && address.offset == objects->locals[k].offset) objects->locals[k].scalar.is_signed = true;
        }
    }
    xdc_memory_free(&memory);
    for (size_t k = first; !error && k < objects->local_count; k++) {
        xdc_source_local_object *o = objects->locals + k;
        const char *prefix = o->scalar.is_signed ? (o->size == 1 ? "c" : o->size == 2 ? "s" : o->size == 4 ? "i" : "l") : "u";
        if (o->scalar.kind == XDC_IR_FLOAT) prefix = o->size == 4 ? "f" : "d";
        if (o->scalar.kind == XDC_IR_POINTER)
            prefix = o->scalar.pointee_signed ? (o->scalar.pointee_bits == 8    ? "pc"
                                                 : o->scalar.pointee_bits == 16 ? "ps"
                                                 : o->scalar.pointee_bits == 32 ? "pi"
                                                                                : "pl")
                                              : "pu";
        uint64_t magnitude = (0 - o->offset) & mask;
        snprintf(o->name, sizeof(o->name), "%sStack_%llx", prefix, (unsigned long long)magnitude);
    }
    if (error) return source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "local-object", error), false;
    return true;
}
/* The runtime frame represents actual private bytes. Only reads whose whole
 * range is allocated and initialized may survive scalar/private forwarding.
 * A returned or captured frame address needs a separate lifetime contract. */
/* The value reaches an effect, condition or result through operations whose
 * results are not already known constants (xor r,r reads r for nothing):
 * DISPLAY drops an unused read (an argument-area cleanup pop) as dead code. */
/* Owned per-node liveness (NULL on allocation failure). */
static unsigned char *source_live(const xdc_ir_graph *g)
{
    unsigned char *live = calloc(g->node_count ? g->node_count : 1, 1);
    xdc_ir_id *work = malloc((g->node_count ? g->node_count : 1) * sizeof(*work));
    size_t tail = 0;
    if (!live || !work) {
        free(live);
        free(work);
        return NULL;
    }
#define SOURCE_MARK(x)                         \
    do {                                       \
        xdc_ir_id m_ = xdc_ir_resolve(g, (x)); \
        if (m_ < g->node_count && !live[m_]) { \
            live[m_] = 1;                      \
            work[tail++] = m_;                 \
        }                                      \
    } while (0)
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block < g->block_count && g->blocks[n->block].reachable && (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL)) SOURCE_MARK((xdc_ir_id)i);
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].condition != XDC_IR_NONE) SOURCE_MARK(g->blocks[b].condition);
            if (g->blocks[b].result != XDC_IR_NONE) SOURCE_MARK(g->blocks[b].result);
        }
    while (tail) {
        const xdc_ir_node *n = g->nodes + work[--tail];
        if (n->op != XDC_IR_STORE && n->op != XDC_IR_CALL && n->type.kind != XDC_IR_MEMORY && n->facts_reached && xdc_pc_bits_constant(n->facts)) continue;
        for (size_t a = 0; a < n->input_count; a++) SOURCE_MARK(n->inputs[a]);
    }
#undef SOURCE_MARK
    free(work);
    return live;
}
static bool source_value_used(const xdc_ir_graph *g, xdc_ir_id id)
{
    unsigned char *live = source_live(g);
    if (!live) return true;
    bool used = live[xdc_ir_resolve(g, id)] != 0;
    free(live);
    return used;
}
/* Read only to be handed to a call: the room before an argument, taken for one
 * more. The callee finds the same leftover there. */
static bool source_only_argument(const xdc_ir_graph *g, xdc_ir_id load)
{
    bool argument = false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (xdc_ir_resolve(g, (xdc_ir_id)i) != i || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        for (size_t k = 0; k < n->input_count; k++)
            if (xdc_ir_resolve(g, n->inputs[k]) == xdc_ir_resolve(g, load)) {
                if (n->op != XDC_IR_CALL || k < 2) return false;
                argument = true;
            }
    }
    for (uint32_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable && g->blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(g, g->blocks[b].result) == xdc_ir_resolve(g, load)) return false;
    return argument;
}
/* No path from the entry stores to these bytes of the frame before the read,
 * so it gives what earlier calls left there: C has no such value. */
/* Whether what the load gives goes nowhere but back to its own stack slot,
 * which no other load reads: Microsoft C 5.1 keeps a variable in a register,
 * loads it before its first use and stores it at the end. */
static bool source_only_stored_back(xdc_memory *memory, const xdc_ir_graph *g, xdc_ir_id load, const xdc_memory_proof *proof)
{
    const unsigned bytes = g->nodes[load].type.bits / 8;
    const uint64_t mask = xdc_pc_width_mask(proof->address.bits);
    unsigned char *carries = calloc(g->node_count, 1);
    bool only = carries != NULL, changed = true;
    if (only) carries[xdc_ir_resolve(g, load)] = 1;
    while (only && changed) {
        changed = false;
        for (size_t i = 0; only && i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (carries[i] || xdc_ir_resolve(g, (xdc_ir_id)i) != i || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            for (size_t k = 0; only && k < n->input_count; k++) {
                if (!carries[xdc_ir_resolve(g, n->inputs[k])]) continue;
                if (n->op == XDC_IR_PHI) carries[i] = 1, changed = true;
                else {
                    xdc_memory_address at;
                    only = n->op == XDC_IR_STORE && k == 2 && g->nodes[n->inputs[2]].type.bits / 8 == bytes && xdc_memory_resolve_address(memory, n->inputs[1], &at) &&
                           at.kind == XDC_MEMORY_STACK_RELATIVE && at.base == proof->address.base && ((at.offset - proof->address.offset) & mask) == 0;
                }
            }
        }
    }
    for (size_t i = 0; only && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        xdc_memory_address at;
        if (n->op != XDC_IR_LOAD || i == load || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        /* The slot is not exposed (source_unset_read): a pointer never reads it. */
        if (xdc_memory_resolve_address(memory, n->inputs[1], &at) && at.kind == XDC_MEMORY_STACK_RELATIVE)
            only = at.base == proof->address.base && ((at.offset - proof->address.offset) & mask) >= bytes && ((proof->address.offset - at.offset) & mask) >= n->type.bits / 8;
    }
    for (uint32_t b = 0; only && b < g->block_count; b++)
        if (g->blocks[b].reachable && ((g->blocks[b].result != XDC_IR_NONE && carries[xdc_ir_resolve(g, g->blocks[b].result)]) || (g->blocks[b].condition != XDC_IR_NONE && carries[xdc_ir_resolve(g, g->blocks[b].condition)]))) only = false;
    free(carries);
    return only;
}
static bool source_unset_read(xdc_memory *memory, const xdc_ir_graph *g, xdc_ir_id load, const xdc_memory_proof *proof)
{
    const unsigned bytes = g->nodes[load].type.bits / 8;
    const uint64_t mask = xdc_pc_width_mask(proof->address.bits);
    if (!proof->private_frame || proof->written_bytes || proof->stack_escaped || xdc_memory_exposed(memory, proof->address, bytes)) return false;
    unsigned char *seen = calloc(g->node_count, 1);
    xdc_ir_id *pending = calloc(g->node_count, sizeof(*pending));
    bool unset = seen && pending;
    size_t count = 0;
    if (unset) {
        pending[count++] = g->nodes[load].inputs[0];
        seen[pending[0]] = 1;
    }
    while (unset && count) {
        const xdc_ir_node *n = g->nodes + pending[--count];
        if (n->op == XDC_IR_STORE) {
            xdc_memory_address at;
            const unsigned stored = g->nodes[n->inputs[2]].type.bits / 8;
            if (!xdc_memory_resolve_address(memory, n->inputs[1], &at) || at.kind == XDC_MEMORY_UNKNOWN) unset = false;
            else if (at.kind == XDC_MEMORY_STACK_RELATIVE)
                unset = at.base == proof->address.base && ((at.offset - proof->address.offset) & mask) >= bytes && ((proof->address.offset - at.offset) & mask) >= stored;
        }
        size_t from = 0;
        for (size_t i = 0; unset && i < n->input_count; i++) {
            const xdc_ir_id input = n->inputs[i];
            if (g->nodes[input].type.kind != XDC_IR_MEMORY) continue;
            from++;
            if (!seen[input]) seen[input] = 1, pending[count++] = input;
        }
        if (!from && n->op != XDC_IR_MEMORY_ENTRY) unset = false;
    }
    free(seen);
    free(pending);
    return unset;
}
static bool source_local_storage(const source_objects *objects, const xdc_ir_graph *g, const xdc_stack_proof *stack, bool display, bool c_mode, xxdecompiler_result *r)
{
    if (!objects->local_count) return true;
    xdc_memory memory = {0};
    const char *error = NULL;
    if (!xdc_memory_init_with_frames(&memory, g, objects->memory, objects->memory_count, stack->has_frame ? &stack->frame : NULL, stack->has_frame ? 1 : 0, 0))
        error = memory.error ? memory.error : "local storage analysis";
    /* DISPLAY under the C object model presents a stored object address
     * (`paiGlob = &c;`); its use after return is the program's own concern. */
    if (!error && memory.stack_escaped && !(display && g->external_objects)) error = "local storage escapes its recovered lifetime";
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        xdc_memory_proof proof;
        if (!xdc_memory_load(&memory, (xdc_ir_id)i, &proof)) {
            error = memory.error;
            break;
        }
        /* A bitfield storage unit read may cover members never written. */
        bool implicit = objects->retain_loads && (objects->retain_loads[i] == 3 || objects->retain_loads[i] == 2);
        for (size_t k = 0; k < objects->local_count; k++)
            if (objects->locals[k].type == XDC_TYPE_NONE && proof.address.kind == XDC_MEMORY_STACK_RELATIVE && proof.address.offset == objects->locals[k].offset)
                implicit = true;
        /* A caller-area object (a stack formal) holds its incoming value. */
        bool caller_area = (stack->accesses[i].indexed && !(stack->accesses[i].object_offset >> (g->nodes[stack->root].type.bits - 1))) ||
                           (proof.address.kind == XDC_MEMORY_STACK_RELATIVE && !(proof.address.offset >> (g->nodes[stack->root].type.bits - 1)));
        if (proof.address.kind == XDC_MEMORY_STACK_RELATIVE && !caller_area &&
            (!stack->accesses[i].allocated || !proof.private_frame || (!proof.initialized && !implicit)))
            if (!display || source_value_used(g, (xdc_ir_id)i)) error = "remaining local storage read is not proven initialized";
        if (!error && c_mode && implicit && !caller_area && proof.address.kind == XDC_MEMORY_STACK_RELATIVE && source_unset_read(&memory, g, (xdc_ir_id)i, &proof) &&
            source_value_used(g, (xdc_ir_id)i) && !source_only_argument(g, (xdc_ir_id)i) && !source_only_stored_back(&memory, g, (xdc_ir_id)i, &proof))
            error = "read of a stack variable that nothing has set";
    }
    xdc_memory_free(&memory);
    return !error || (source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "local-object", error), false);
}
/* Pin the projected early COPY to an independently decoded ordinary memory
 * MOV. The graph resolver separately checks the complete LOAD candidate set. */
static bool source_named_mov(const xxdecompiler_source_function *f, uint64_t address)
{
#if XXDECOMPILER_ENABLE_X86
    if (address < f->address || address - f->address >= f->code_size) return false;
    size_t offset = (size_t)(address - f->address), available = f->code_size - offset;
    if (available > 15) available = 15;
    cdisasm_x86_decode_flags flags;
    cdisasm_instruction instruction;
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK) return false;
    uint32_t length = xdc_x86_decode64(f->code + offset, available, address, &flags, &instruction);
    if (!length || length > available || instruction.last_error_id || instruction.name_id != CDISASM_X86_NAME_MOV || instruction.operand_count != 2 ||
        instruction.opcode[0].type != CDISASM_OPERAND_REGISTER || instruction.opcode[1].type != CDISASM_OPERAND_MEMORY || instruction.opcode[0].size != 8 ||
        instruction.opcode[1].size != 8 || instruction.opcode[1].segment_reg)
        return false;
    for (uint32_t i = 0; f->code_valid && i < length; i++)
        if (!f->code_valid[offset + i]) return false;
    return true;
#else
    (void)f;
    (void)address;
    return false;
#endif
}
#endif
#if XXDECOMPILER_ENABLE_X86
/* Ghidra's direct (non-LOAD) scalar root: `mov reg, [rip+d]` or a stack slot
 * becomes `reg = COPY <ram|stack varnode>` after heritage. Its method-0 hash
 * covers the root size, that COPY, and the live p-code uses of the register
 * value. The uses are recovered here from an instruction-level def-use walk of
 * the one register definition; the CRC is then recomputed (xdc_value_resolve)
 * over that projection, so no hash bit selects anything. Unmodelled uses,
 * joins with another definition, live flags or implicit-operand instructions
 * leave the binding unsupported. */
typedef struct named_scalar_insn {
    uint64_t address;
    uint32_t length;
    cdisasm_instruction d;
    size_t succ[2];
    unsigned succ_count;
} named_scalar_insn;
/* GPR family 0..15 (rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8..r15) and bytes; -1 otherwise. */
static int named_scalar_gpr(cdisasm_x86_reg_id reg, unsigned *bytes)
{
    if (reg >= CDISASM_X86_REG_AX && reg <= CDISASM_X86_REG_R15) {
        unsigned k = (unsigned)(reg - CDISASM_X86_REG_AX);
        *bytes = k < 16 ? 2 : k < 32 ? 4 : 8;
        return (int)(k % 16);
    }
    if (reg >= CDISASM_X86_REG_AL && reg <= CDISASM_X86_REG_BL) {
        *bytes = 1;
        return (int)(reg - CDISASM_X86_REG_AL);
    }
    if (reg >= CDISASM_X86_REG_SPL && reg <= CDISASM_X86_REG_R15B) {
        *bytes = 1;
        return (int)(reg - CDISASM_X86_REG_SPL) + 4;
    }
    if (reg >= CDISASM_X86_REG_AH && reg <= CDISASM_X86_REG_BH) {
        *bytes = 0;
        return (int)(reg - CDISASM_X86_REG_AH);
    }
    return -1;
}
static bool named_scalar_direct(const cdisasm_opcode *o)
{
    if (o->type != CDISASM_OPERAND_MEMORY || o->segment_reg || o->index_reg) return false;
    return o->base_reg == CDISASM_X86_REG_RIP || o->base_reg == CDISASM_X86_REG_RSP || o->base_reg == CDISASM_X86_REG_RBP;
}
/* Instructions whose register data flow is exactly their explicit operands.
 * A relative branch (the decode loop already requires one immediate operand)
 * reads the flags only, and POP of a register writes that register and the
 * stack pointer, which this walk never tracks. */
static bool named_scalar_explicit(const cdisasm_instruction *d)
{
    if ((d->opcode_groups & CDISASM_GROUP_JUMP) && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE) return true;
    if (d->name_id == CDISASM_X86_NAME_POP) return d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_REGISTER;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVZX:
        case CDISASM_X86_NAME_MOVSX:
        case CDISASM_X86_NAME_MOVSXD:
        case CDISASM_X86_NAME_LEA:
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
        case CDISASM_X86_NAME_AND:
        case CDISASM_X86_NAME_OR:
        case CDISASM_X86_NAME_XOR:
        case CDISASM_X86_NAME_CMP:
        case CDISASM_X86_NAME_TEST:
        case CDISASM_X86_NAME_NOP:
        case CDISASM_X86_NAME_JMP:
        case CDISASM_X86_NAME_CALL:
        case CDISASM_X86_NAME_RET: return true;
        default: return false;
    }
}
static bool named_scalar_flag_writer(cdisasm_x86_name_id name)
{
    return name == CDISASM_X86_NAME_ADD || name == CDISASM_X86_NAME_SUB || name == CDISASM_X86_NAME_AND || name == CDISASM_X86_NAME_OR || name == CDISASM_X86_NAME_XOR ||
           name == CDISASM_X86_NAME_CMP || name == CDISASM_X86_NAME_TEST;
}
/* Callee-saved across a call under the function's ABI. */
static bool named_scalar_saved(const xxdecompiler_source_function *f, int family)
{
    return family == 3 || family == 5 || family >= 12 || (f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS && (family == 6 || family == 7));
}
static size_t named_scalar_find(const named_scalar_insn *v, size_t count, uint64_t address)
{
    for (size_t i = 0; i < count; i++)
        if (v[i].address == address) return i;
    return SIZE_MAX;
}
/* Flags written at index i are dead: the next flag access on the single
 * straight-line path is a full flag write or a return. */
static bool named_scalar_flags_dead(const named_scalar_insn *v, size_t count, size_t i)
{
    for (unsigned steps = 0; steps < 64; steps++) {
        if (v[i].succ_count != 1) return v[i].d.name_id == CDISASM_X86_NAME_RET && steps;
        i = v[i].succ[0];
        if (i >= count) return false;
        cdisasm_x86_name_id name = v[i].d.name_id;
        if (named_scalar_flag_writer(name)) return true;
        if (name == CDISASM_X86_NAME_RET) return true;
        if (name != CDISASM_X86_NAME_MOV && name != CDISASM_X86_NAME_MOVZX && name != CDISASM_X86_NAME_MOVSX && name != CDISASM_X86_NAME_MOVSXD &&
            name != CDISASM_X86_NAME_LEA && name != CDISASM_X86_NAME_NOP && name != CDISASM_X86_NAME_JMP)
            return false;
    }
    return false;
}
/* Bytes of a scalar integer named-value type (1, 2, 4 or 8), else 0 (a record lock). */
static unsigned source_named_scalar_bytes(const xdc_type_graph *types, const xxdecompiler_source_value_binding *binding)
{
    const xdc_type_node *n = binding->type_ref ? xdc_type_get(types, xdc_type_unalias(types, binding->type_ref - 1)) : NULL;
    if (!n || (n->kind != XDC_TYPE_INTEGER && n->kind != XDC_TYPE_BOOL) || !n->sized) return 0;
    return n->size == 1 || n->size == 2 || n->size == 4 || n->size == 8 ? (unsigned)n->size : 0;
}
/* A direct frame slot: Ghidra heritage turns such an access into a varnode. */
static bool named_scalar_frame(const cdisasm_opcode *o)
{
    if (o->type != CDISASM_OPERAND_MEMORY || o->segment_reg || o->index_reg) return false;
    return o->base_reg == CDISASM_X86_REG_RSP || o->base_reg == CDISASM_X86_REG_RBP;
}
/* One walk start: a definition of the root value and the register holding it. */
typedef struct named_scalar_site {
    size_t insn;
    int family;
} named_scalar_site;
/* True when the low `bits` bits of `value` are the low `bits` bits of `root`.
 * A 32-bit x86 register write is lifted here as a zero extension to the whole
 * 64-bit register and read back as a truncation of it, and Ghidra's heritage
 * does the same with its own 64-bit register export; the low bits a store
 * observes therefore have to be followed through those width adjustments,
 * every one of which preserves them, rather than compared for node identity.
 * Nothing else is peeled: an operation that may change the low bits is not
 * this value. */
static bool named_scalar_low_bits(const xdc_ir_graph *g, xdc_ir_id value, xdc_ir_id root, unsigned bits)
{
    value = xdc_ir_resolve(g, value);
    root = xdc_ir_resolve(g, root);
    if (value >= g->node_count || root >= g->node_count || !bits || g->nodes[root].type.bits < bits) return false;
    for (size_t step = 0; step <= g->node_count; step++) {
        if (value == root) return true;
        const xdc_ir_node *n = g->nodes + value;
        if (n->input_count != 1 || n->type.bits < bits || (n->op != XDC_IR_COPY && n->op != XDC_IR_TRUNC && n->op != XDC_IR_ZEXT && n->op != XDC_IR_SEXT)) return false;
        value = xdc_ir_resolve(g, n->inputs[0]);
        if (value >= g->node_count || g->nodes[value].type.bits < bits) return false;
    }
    return false;
}
/* Ghidra trims a spill through a private frame slot. Heritage turns the store
 * and every reload into varnode copies of one stack varnode, propagation
 * removes the round trip, and the root value then reaches the reloads' own
 * consumers directly; the fixture corpus names this effect "copy trim". That
 * is claimed here only where this library's own frame and memory proofs
 * establish it: the slot is private unescaped frame storage, this store is the
 * only one that reaches it, and every reachable read of it returns exactly the
 * root value, byte for byte, on every path. A declared local object is a
 * variable in its own right, so a slot that carries one is never trimmed.
 * Everything else is refused rather than guessed, because a store Ghidra kept
 * is a COPY edge of the root and a store it removed is not. */
static bool named_scalar_trim(const xxdecompiler_source_function *f, const xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_memory_binding *bindings,
                              size_t binding_count, xdc_ir_id root_load, uint64_t at, unsigned bytes, uint64_t *reloads, size_t *reload_count, size_t limit)
{
    *reload_count = 0;
    if (!g || !g->finalized || g->error || !stack || stack->graph != g || stack->error || !stack->has_frame || root_load >= g->node_count ||
        g->nodes[root_load].op != XDC_IR_LOAD)
        return false;
    xdc_ir_id store = XDC_IR_NONE;
    size_t at_address = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || n->block >= g->block_count || !g->blocks[n->block].reachable) continue;
        if (n->origin.address == at) {
            store = (xdc_ir_id)i;
            at_address++;
        }
    }
    if (at_address != 1 || g->nodes[store].input_count != 3 || g->nodes[store].effects != XDC_IR_EFFECT_WRITE ||
        g->nodes[g->nodes[store].inputs[2]].type.bits != bytes * 8 || !named_scalar_low_bits(g, g->nodes[store].inputs[2], root_load, bytes * 8))
        return false;
    xdc_memory memory = {0};
    if (!xdc_memory_init_with_frames(&memory, g, bindings, binding_count, &stack->frame, 1, 0)) {
        xdc_memory_free(&memory);
        return false;
    }
    xdc_memory_address slot = {0};
    bool ok = !memory.stack_escaped && xdc_memory_resolve_address(&memory, g->nodes[store].inputs[1], &slot) && slot.kind == XDC_MEMORY_STACK_RELATIVE &&
              slot.base == stack->root;
    for (size_t i = 0; ok && i < f->local_count; i++)
        if (((uint64_t)f->locals[i].stack_offset & xdc_pc_width_mask(64)) == slot.offset) ok = false;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block >= g->block_count || !g->blocks[n->block].reachable) continue;
        unsigned width = n->op == XDC_IR_LOAD ? n->type.bits : (n->input_count == 3 ? g->nodes[n->inputs[2]].type.bits : 0);
        xdc_memory_address other;
        if (n->input_count < 2 || !width || width % 8 || width > 64 || !xdc_memory_resolve_address(&memory, n->inputs[1], &other)) {
            ok = false;
            break;
        }
        if (other.kind != XDC_MEMORY_STACK_RELATIVE || other.base != stack->root) continue;
        width /= 8;
        /* Modular interval comparison: negative frame offsets must not wrap. */
        if (other.offset - slot.offset >= bytes && slot.offset - other.offset >= width) continue;
        if (other.offset != slot.offset || width != bytes) {
            ok = false;
            break;
        }
        if (n->op == XDC_IR_STORE) {
            if ((xdc_ir_id)i != store) ok = false;
            continue;
        }
        xdc_memory_proof proof;
        if (!xdc_memory_load(&memory, (xdc_ir_id)i, &proof) || !proof.initialized || !proof.private_frame || proof.stack_escaped ||
            proof.address.kind != XDC_MEMORY_STACK_RELATIVE || proof.address.base != stack->root || proof.address.offset != slot.offset) {
            ok = false;
            break;
        }
        for (unsigned b = 0; ok && b < bytes; b++)
            if (proof.bytes[b].source >= g->node_count || proof.bytes[b].byte_offset != b || !named_scalar_low_bits(g, proof.bytes[b].source, root_load, bytes * 8))
                ok = false;
        if (!ok) break;
        if (*reload_count >= limit) {
            ok = false;
            break;
        }
        reloads[(*reload_count)++] = n->origin.address;
    }
    xdc_memory_free(&memory);
    if (!ok) *reload_count = 0;
    return ok && *reload_count;
}
static bool source_named_scalar(const xxdecompiler_source_function *f, uint64_t address, uint64_t hash, unsigned bytes, const xdc_ir_graph *g,
                                const xdc_stack_proof *stack, const xdc_memory_binding *bindings, size_t binding_count, xdc_ir_id root_load, bool integer_result,
                                unsigned *root_opcode_out, const char **error)
{
    enum {
        LIMIT = 4096,
        USES = 32
    };
    *error = "named scalar root requires a decoded direct MOV register load";
    if (address < f->address || address - f->address >= f->code_size || f->flow_override_count) return false;
    cdisasm_x86_decode_flags flags;
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK) return false;
    named_scalar_insn *v = calloc(LIMIT, sizeof(*v));
    size_t count = 0, queue_head = 0;
    if (!v) {
        *error = "named scalar decode allocation failed";
        return false;
    }
    bool ok = true;
    /* Every reachable instruction (in discovery order), with successors. */
    uint64_t pending[LIMIT];
    size_t pending_count = 0;
    pending[pending_count++] = f->address;
    while (ok && queue_head < pending_count) {
        uint64_t at = pending[queue_head++];
        if (named_scalar_find(v, count, at) != SIZE_MAX) continue;
        if (count >= LIMIT || at < f->address || at - f->address >= f->code_size) {
            ok = false;
            break;
        }
        size_t offset = (size_t)(at - f->address), available = f->code_size - offset;
        if (available > 15) available = 15;
        named_scalar_insn *x = v + count;
        x->address = at;
        x->length = xdc_x86_decode64(f->code + offset, available, at, &flags, &x->d);
        if (!x->length || x->length > available || x->d.last_error_id) {
            ok = false;
            break;
        }
        for (uint32_t i = 0; f->code_valid && i < x->length; i++)
            if (!f->code_valid[offset + i]) ok = false;
        count++;
        bool jump = (x->d.opcode_groups & CDISASM_GROUP_JUMP) != 0, conditional = (x->d.opcode_groups & CDISASM_GROUP_CONDITIONAL) != 0;
        if (x->d.name_id == CDISASM_X86_NAME_RET) continue;
        if (jump) {
            if (x->d.operand_count != 1 || x->d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE) {
                ok = false;
                break;
            }
            if (pending_count >= LIMIT) {
                ok = false;
                break;
            }
            pending[pending_count++] = x->d.branch_target;
            if (!conditional) continue;
        }
        if (pending_count >= LIMIT) {
            ok = false;
            break;
        }
        pending[pending_count++] = at + x->length;
    }
    for (size_t i = 0; ok && i < count; i++) {
        named_scalar_insn *x = v + i;
        bool jump = (x->d.opcode_groups & CDISASM_GROUP_JUMP) != 0;
        if (x->d.name_id == CDISASM_X86_NAME_RET) continue;
        if (jump) x->succ[x->succ_count++] = named_scalar_find(v, count, x->d.branch_target);
        if (!jump || (x->d.opcode_groups & CDISASM_GROUP_CONDITIONAL)) x->succ[x->succ_count++] = named_scalar_find(v, count, x->address + x->length);
    }
    size_t root = ok ? named_scalar_find(v, count, address) : SIZE_MAX;
    unsigned root_bytes = 0, root_opcode = 0;
    int family = -1;
    /* Ghidra's heritage turns a direct frame or RIP-relative memory source into
     * a varnode COPY and leaves a computed one (an index register, or any other
     * base) a LOAD. The projected root operation therefore follows what the
     * decoded instruction does, never a fixed choice. */
    if (root != SIZE_MAX) {
        const cdisasm_instruction *d = &v[root].d;
        if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[1].type == CDISASM_OPERAND_MEMORY &&
            !d->opcode[1].segment_reg) {
            root_opcode = named_scalar_direct(d->opcode + 1) ? (unsigned)XDC_VALUE_COPY : (unsigned)XDC_VALUE_LOAD;
            family = named_scalar_gpr(d->opcode[0].reg, &root_bytes);
        }
    }
    if (family < 0 || family == 4 || root_bytes != bytes) {
        free(v);
        return false;
    }
    if (root_opcode_out) *root_opcode_out = root_opcode;
    /* Forward walk of every definition of the root value: the root instruction
     * and, after a proven frame-slot trim, each reload of the trimmed slot.
     * reads/kills feed a backward pass, so a merge that no use observes is a
     * dead MULTIEQUAL Ghidra removes rather than an unmodelled join. */
    unsigned char *live = calloc(count, 4);
    size_t *work = malloc(count * sizeof(*work));
    struct {
        uint64_t address;
        unsigned opcode, order;
        int slot;
        unsigned inputs;
    } uses[USES];
    size_t use_count = 0;
    named_scalar_site sites[USES + 1];
    size_t site_count = 0, site_head = 0;
    if (!live || !work) {
        free(live);
        free(work);
        free(v);
        *error = "named scalar walk allocation failed";
        return false;
    }
    unsigned char *reads_at = live + count, *kills_at = live + 2 * count, *needed = live + 3 * count;
    sites[site_count].insn = root;
    sites[site_count].family = family;
    site_count++;
    *error = "named scalar root has an unmodelled use";
    while (ok && site_head < site_count) {
        size_t start = sites[site_head].insn;
        int fam = sites[site_head].family;
        site_head++;
        size_t head = 0, tail = 0;
        memset(live, 0, count * 4);
        for (unsigned s = 0; s < v[start].succ_count; s++)
            if (v[start].succ[s] < count && !live[v[start].succ[s]]) {
                live[v[start].succ[s]] = 1;
                work[tail++] = v[start].succ[s];
            } else if (v[start].succ[s] >= count) ok = false;
        while (ok && head < tail) {
            size_t i = work[head++];
            const cdisasm_instruction *d = &v[i].d;
            bool kills = false, reads = false;
            int read_operand = -1;
            if (i == start) {
                kills = true;
            } else if (!named_scalar_explicit(d)) {
                ok = false;
                break;
            }
            for (unsigned k = 0; !kills && k < d->operand_count; k++) {
                const cdisasm_opcode *o = d->opcode + k;
                unsigned b;
                if (o->type == CDISASM_OPERAND_REGISTER && named_scalar_gpr(o->reg, &b) == fam) {
                    if (o->access & CDISASM_OPERAND_ACCESS_READ) {
                        if (b != root_bytes || read_operand >= 0) {
                            ok = false;
                            break;
                        }
                        reads = true;
                        read_operand = (int)k;
                    }
                    if (o->access & CDISASM_OPERAND_ACCESS_WRITE) {
                        if (b < 4 && b < root_bytes) {
                            ok = false;
                            break;
                        }
                        kills = true;
                    }
                } else if (o->type == CDISASM_OPERAND_MEMORY) {
                    unsigned bb;
                    if (named_scalar_gpr(o->base_reg, &bb) == fam || named_scalar_gpr(o->index_reg, &bb) == fam) {
                        ok = false;
                        break;
                    }
                }
            }
            if (!ok) break;
            if (reads) {
                reads_at[i] = 1;
                unsigned opcode = 0, order = 0, inputs = 2;
                int slot = read_operand;
                bool trimmed = false;
                switch (d->name_id) {
                    case CDISASM_X86_NAME_MOV:
                        if (read_operand != 1 || (d->opcode[0].type != CDISASM_OPERAND_REGISTER && !named_scalar_direct(d->opcode))) {
                            ok = false;
                            break;
                        }
                        /* A store into a direct frame slot is Ghidra's trimmed copy
                         * when, and only when, the proof above establishes it; the
                         * walk then continues at every reload of that slot. */
                        if (named_scalar_frame(d->opcode)) {
                            uint64_t reloads[USES];
                            size_t reload_count = 0;
                            if (!named_scalar_trim(f, g, stack, bindings, binding_count, root_load, v[i].address, root_bytes, reloads, &reload_count, USES)) {
                                *error = "named scalar root spills through an unproven frame slot";
                                ok = false;
                                break;
                            }
                            for (size_t q = 0; ok && q < reload_count; q++) {
                                size_t at = named_scalar_find(v, count, reloads[q]);
                                unsigned reload_bytes = 0;
                                int reload_family = -1;
                                if (at != SIZE_MAX && v[at].d.name_id == CDISASM_X86_NAME_MOV && v[at].d.operand_count == 2 &&
                                    v[at].d.opcode[0].type == CDISASM_OPERAND_REGISTER && named_scalar_frame(v[at].d.opcode + 1))
                                    reload_family = named_scalar_gpr(v[at].d.opcode[0].reg, &reload_bytes);
                                if (reload_family < 0 || reload_family == 4 || reload_bytes != root_bytes) {
                                    *error = "named scalar trimmed slot has an unmodelled reload";
                                    ok = false;
                                    break;
                                }
                                bool known = false;
                                for (size_t q2 = 0; q2 < site_count; q2++)
                                    if (sites[q2].insn == at && sites[q2].family == reload_family) known = true;
                                if (known) continue;
                                if (site_count > USES) {
                                    *error = "named scalar trimmed slot exceeds the reload capacity";
                                    ok = false;
                                    break;
                                }
                                sites[site_count].insn = at;
                                sites[site_count].family = reload_family;
                                site_count++;
                            }
                            if (!ok) break;
                            trimmed = true;
                            break;
                        }
                        opcode = XDC_VALUE_COPY;
                        slot = 0;
                        inputs = 1;
                        break;
                    case CDISASM_X86_NAME_ADD:
                        opcode = XDC_VALUE_INT_ADD;
                        order = 2;
                        break;
                    case CDISASM_X86_NAME_SUB:
                        opcode = XDC_VALUE_INT_SUB;
                        order = 2;
                        break;
                    case CDISASM_X86_NAME_AND:
                        opcode = 27;
                        order = 2;
                        break;
                    case CDISASM_X86_NAME_OR:
                        opcode = 28;
                        order = 2;
                        break;
                    case CDISASM_X86_NAME_XOR:
                        opcode = 26;
                        order = 2;
                        break;
                    default: ok = false; break;
                }
                if (!ok) break;
                if (!trimmed) {
                    if (use_count >= USES) {
                        ok = false;
                        break;
                    }
                    if (inputs == 2) {
                        const cdisasm_opcode *other = d->opcode + (read_operand ^ 1);
                        if (d->operand_count != 2 || read_operand > 1 ||
                            (other->type != CDISASM_OPERAND_REGISTER && other->type != CDISASM_OPERAND_IMMEDIATE && !named_scalar_direct(other)) ||
                            (read_operand == 0 && d->opcode[0].type != CDISASM_OPERAND_REGISTER) ||
                            (d->opcode[0].type == CDISASM_OPERAND_MEMORY && !named_scalar_direct(d->opcode)) || !named_scalar_flags_dead(v, count, i)) {
                            ok = false;
                            break;
                        }
                    }
                    for (size_t q = 0; q < use_count; q++)
                        if (uses[q].address == v[i].address && uses[q].slot == slot && uses[q].opcode == opcode) {
                            *error = "named scalar root has a repeated use edge";
                            ok = false;
                        }
                    if (!ok) break;
                    uses[use_count].address = v[i].address;
                    uses[use_count].opcode = opcode;
                    uses[use_count].order = order;
                    uses[use_count].slot = slot;
                    uses[use_count].inputs = inputs;
                    use_count++;
                }
            }
            if (kills) {
                kills_at[i] = 1;
                continue;
            }
            if (d->name_id == CDISASM_X86_NAME_RET) {
                /* With no ABI result the result register is dead at the return and
                 * the projection is complete. With one, this engine's own RETURN
                 * reads it, but whether Ghidra's RETURN does is a property of the
                 * prototype its own recovery chose, which the decoded instructions
                 * do not determine; the use set is therefore not establishable
                 * here and the binding is refused rather than guessed either way. */
                if (fam == 0 && integer_result) {
                    *error = "named scalar root reaches a return in the result register";
                    ok = false;
                    break;
                }
                continue;
            }
            if (d->name_id == CDISASM_X86_NAME_CALL) {
                bool saved = named_scalar_saved(f, fam);
                if (!saved && fam != 0 && fam != 10 && fam != 11) {
                    ok = false;
                    break;
                } /* A possible argument. */
                if (!saved) continue;
            }
            for (unsigned s = 0; s < v[i].succ_count; s++) {
                size_t next = v[i].succ[s];
                if (next >= count) {
                    ok = false;
                    break;
                }
                if (!live[next]) {
                    live[next] = 1;
                    work[tail++] = next;
                }
            }
        }
        /* Backward pass over the reached set: the value is needed at an
         * instruction that reads it, or that does not kill it and precedes one. */
        for (size_t round = 0; ok && round <= count; round++) {
            bool changed = false;
            for (size_t i = 0; i < count; i++) {
                if (!live[i] || needed[i]) continue;
                bool want = reads_at[i] != 0;
                for (unsigned s = 0; !want && !kills_at[i] && s < v[i].succ_count; s++) {
                    size_t next = v[i].succ[s];
                    if (next < count && live[next] && needed[next]) want = true;
                }
                if (want) {
                    needed[i] = 1;
                    changed = true;
                }
            }
            if (!changed) break;
        }
        /* No needed instruction may also be reached with another definition. */
        for (size_t i = 0; ok && i < count; i++)
            for (unsigned s = 0; s < v[i].succ_count; s++) {
                size_t next = v[i].succ[s];
                if (next >= count || !needed[next] || i == start) continue;
                bool carries = live[i] && i != start;
                if (carries) {
                    const cdisasm_instruction *d = &v[i].d;
                    for (unsigned k = 0; k < d->operand_count; k++) {
                        unsigned b;
                        if (d->opcode[k].type == CDISASM_OPERAND_REGISTER && named_scalar_gpr(d->opcode[k].reg, &b) == fam &&
                            (d->opcode[k].access & CDISASM_OPERAND_ACCESS_WRITE))
                            carries = false;
                    }
                    if (d->name_id == CDISASM_X86_NAME_CALL && !named_scalar_saved(f, fam)) carries = false;
                }
                if (!carries) {
                    *error = "named scalar root joins another definition";
                    ok = false;
                }
            }
    }
    free(live);
    free(work);
    if (!ok || !use_count) {
        free(v);
        if (ok) *error = "named scalar root has no live use";
        return false;
    }
    /* Projection: the decoded root operation -> root -> uses; one fresh value
     * per other input/output. A LOAD root's space and address operands lie
     * outside the hashed neighborhood, so they are carried as values whose
     * neighborhood is declared incomplete rather than invented: a method that
     * would traverse them then fails instead of matching something unproven. */
    xdc_value values[3 + 3 * USES];
    xdc_value_operation operations[1 + USES];
    xdc_value_id inputs[1 + USES][2];
    size_t value_count = 2;
    memset(values, 0, sizeof(values));
    bool load_root = root_opcode != XDC_VALUE_COPY;
    values[0] = (xdc_value){load_root ? 4u : bytes, false, 0, load_root};
    values[1] = (xdc_value){bytes, false, 0, false};
    inputs[0][0] = 0;
    size_t root_inputs = 1;
    if (load_root) {
        values[value_count] = (xdc_value){8, false, 0, true};
        inputs[0][1] = (xdc_value_id)value_count++;
        root_inputs = 2;
    }
    operations[0] = (xdc_value_operation){address, 0, 0, root_opcode, inputs[0], root_inputs, 1};
    for (size_t u = 0; u < use_count; u++) {
        xdc_value_id other = (xdc_value_id)value_count++, output = (xdc_value_id)value_count++;
        values[other] = (xdc_value){bytes, false, 0, false};
        values[output] = (xdc_value){bytes, false, 0, false};
        inputs[u + 1][0] = uses[u].slot == 0 ? 1 : other;
        inputs[u + 1][1] = uses[u].slot == 0 ? other : 1;
        operations[u + 1] = (xdc_value_operation){uses[u].address, (uint32_t)(u + 1), uses[u].order, uses[u].opcode, inputs[u + 1], uses[u].inputs, output};
    }
    free(v);
    xdc_value_graph projected = {values, value_count, operations, use_count + 1, 8, true};
    xdc_value_identity resolved;
    if (xdc_value_resolve(&projected, address, hash, &resolved) != XDC_VALUE_OK || resolved.value != 1 || resolved.operation != 0 || resolved.input_slot != -1) {
        *error = load_root ? "named scalar hash does not match the projected LOAD root" : "named scalar hash does not match the projected COPY root";
        return false;
    }
    *error = NULL;
    return true;
}
#endif
#if XXDECOMPILER_ENABLE_X86 || XXDECOMPILER_ENABLE_ARM
static unsigned source_kind_bits(const xxdecompiler_source_type *t, const xdc_type_graph *types, bool *floating)
{
    *floating = false;
    if (t->type_ref && types) {
        const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, t->type_ref - 1));
        if (n && n->kind == XDC_TYPE_ENUM) n = xdc_type_get(types, xdc_type_unalias(types, n->element));
        if (n && (n->kind == XDC_TYPE_INTEGER || n->kind == XDC_TYPE_BOOL) && n->size <= 8) return (unsigned)n->size * 8;
        if (n && n->kind == XDC_TYPE_FLOAT && (n->size == 4 || n->size == 8)) {
            *floating = true;
            return (unsigned)n->size * 8;
        }
        if (n && n->kind == XDC_TYPE_VOID) return 0;
    }
    if (t->is_pointer || t->type_ref) return 64;
    switch (t->kind) {
        case XXDECOMPILER_TYPE_BOOL:
        case XXDECOMPILER_TYPE_I1:
        case XXDECOMPILER_TYPE_U1: return 8;
        case XXDECOMPILER_TYPE_I2:
        case XXDECOMPILER_TYPE_U2: return 16;
        case XXDECOMPILER_TYPE_I4:
        case XXDECOMPILER_TYPE_U4: return 32;
        case XXDECOMPILER_TYPE_I8:
        case XXDECOMPILER_TYPE_U8: return 64;
        case XXDECOMPILER_TYPE_F4: *floating = true; return 32;
        case XXDECOMPILER_TYPE_F8: *floating = true; return 64;
        default: return 0;
    }
}
static xxdecompiler_type_kind source_unsigned_kind(unsigned bits)
{
    return bits == 8 ? XXDECOMPILER_TYPE_U1 : bits == 16 ? XXDECOMPILER_TYPE_U2 : bits == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8;
}
#if XXDECOMPILER_ENABLE_X86
/* The argument slots of a Microsoft x64 callee, from its own code: what the
 * body reads decides, and a register the caller handed on untouched is an
 * argument like one it wrote. */
static bool source_eax_free(const xxdecompiler_source_function *f)
{
    return f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS || (f->abi >= XXDECOMPILER_SOURCE_ABI_X86_CDECL && f->abi <= XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL);
}
static bool source_win64_contract(const xdc_x86_image *image, uint64_t caller, uint64_t callee, const xdc_x86_callee_contract *contract, xdc_x64_call_prototype *proto,
                                  const char **problem)
{
    static const unsigned order[4] = {1, 2, 8, 9};
    unsigned gpr[16], xmm[16], count = 0;
    if (!xdc_x86_written_before(image, caller, callee, gpr, xmm)) {
        *problem = "callee body scan allocation";
        return false;
    }
    /* A variadic body stores all four registers whatever it was passed. */
    bool homes = contract->frame_address;
    for (unsigned j = 0; j < 4; j++) homes = homes && contract->home_only[order[j]];
    for (unsigned j = 0; j < 4; j++) {
        const unsigned integer = contract->gpr_bits[order[j]], floating = contract->xmm_bits[j];
        if (!integer && !floating) continue;
        if (integer && floating) {
            *problem = "callee reads one argument slot as both classes";
            return false;
        }
        if (homes && j >= proto->slot_count && gpr[order[j]]) continue;
        if (floating > 64) {
            *problem = "callee takes a whole vector argument";
            return false;
        }
        count = j + 1;
        if (homes && j < proto->slot_count) continue;
        if (floating || integer != proto->slot_bits[j] || j >= proto->slot_count) proto->slot_pointer[j] = false;
        proto->slot_bits[j] = floating ? floating : integer;
        proto->slot_float[j] = floating != 0;
    }
    if (contract->stack_slots) count = 4;
    /* A body that leaves through an unread target (a jump to an import) says
     * nothing about the registers this function hands on as it got them. */
    if (contract->path_lost && count < 4 && proto->slot_count < 4) {
        const unsigned next = count > proto->slot_count ? count : proto->slot_count;
        if (!gpr[order[next]] && !contract->gpr_written && !contract->xmm_written) {
            *problem = "callee jumps to code outside the image, which may take the caller's own arguments";
            return false;
        }
    }
    if (!contract->complete && count < proto->slot_count) count = proto->slot_count;
    for (unsigned j = 0; j < count; j++)
        if (!proto->slot_bits[j]) proto->slot_bits[j] = 32;
    proto->slot_count = count;
    return true;
}
#endif
#if XXDECOMPILER_ENABLE_X86
/* The same for System V x64, whose integer and floating arguments are counted
 * apart: *stack_slots receives the words read past the registers. */
static bool source_sysv_contract(const xdc_x86_callee_contract *contract, xdc_x64_call_prototype *proto, unsigned *stack_slots, const char **problem)
{
    static const unsigned order[6] = {7, 6, 2, 1, 8, 9};
    unsigned integers = 0, floats = 0;
    for (unsigned j = 0; j < 16; j++) {
        bool argument = false;
        for (unsigned k = 0; k < 6; k++) argument = argument || order[k] == j;
        /* AL tells a variadic body how many vector registers are in use. */
        if (!argument && contract->complete && contract->gpr_bits[j]) {
            *problem = "callee takes an argument in a register no C calling convention uses";
            return false;
        }
    }
    if (contract->frame_address) {
        *problem = "variadic callee";
        return false;
    }
    for (unsigned j = 0; j < 6; j++)
        if (contract->gpr_bits[order[j]]) integers = j + 1;
    for (unsigned j = 0; j < 8; j++)
        if (contract->xmm_bits[j]) floats = j + 1;
    if (contract->stack_slots) integers = 6;
    if (contract->path_lost && integers < 6 && !contract->gpr_written && !contract->xmm_written) {
        *problem = "callee jumps to code outside the image, which may take the caller's own arguments";
        return false;
    }
    if (!contract->complete) {
        if (integers < proto->integer_count) integers = proto->integer_count;
        if (floats < proto->float_count) floats = proto->float_count;
    }
    for (unsigned j = 0; j < integers; j++) {
        const unsigned bits = contract->gpr_bits[order[j]];
        if (bits) {
            if (bits != 64 || j >= proto->integer_count) proto->integer_pointer[j] = false;
            proto->integer_bits[j] = bits < 32 ? 32 : bits;
        } else if (j >= proto->integer_count || contract->complete) proto->integer_bits[j] = 32, proto->integer_pointer[j] = false;
    }
    for (unsigned j = 0; j < floats; j++) {
        const unsigned bits = contract->xmm_bits[j];
        if (bits > 64) {
            *problem = "callee takes a whole vector argument";
            return false;
        }
        if (bits || j >= proto->float_count) proto->float_bits[j] = bits ? bits : 64;
    }
    proto->integer_count = integers;
    proto->float_count = floats;
    *stack_slots = contract->stack_slots;
    return true;
}
#endif
/* Replace opted-in callee placeholders, and optionally every undescribed
 * direct target, by caller-observed SysV prototypes; then analyze the
 * rewritten descriptor. Records are presentation evidence for this caller,
 * never a summary of the callee's behavior. */
#if XXDECOMPILER_ENABLE_X86
static uint32_t source_x86_decode(const xxdecompiler_source_function *f, size_t at, cdisasm_instruction *d)
{
    const xdc_x86_image body = {f->code, f->code_valid, f->code_size, f->address, f->mode == XXDECOMPILER_X86_16 ? 16u : f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, false, false, false, f->segment_base};
    return xdc_x86_decode_at(&body, f->address + at, d);
}
#endif
#if XXDECOMPILER_ENABLE_ARM
/* An AAPCS64 callee's prototype from its body, the call sites filling in what
 * an unread part of it may take. A message when it has none in C. */
static const char *source_a64_contract(const xdc_x86_callee_contract *contract, xdc_a64_call_prototype *proto, unsigned vectors[8], unsigned *vector_count, unsigned *float_result)
{
    unsigned integers = 0, floats = 0;
    if (contract->frame_address) return "variadic callee";
    if (contract->gpr_bits[8]) return "callee returns a structure in memory";
    for (unsigned j = 9; j < 16; j++)
        if (contract->complete && contract->gpr_bits[j]) return "callee takes an argument in a register no C calling convention uses";
    if (contract->stack_slots) return "callee takes arguments on the stack";
    if (contract->path_lost && !(contract->gpr_written & ~UINT32_C(0x30000)) && !contract->xmm_written)
        return "callee jumps to code outside the image, which may take the caller's own arguments";
    for (unsigned j = 0; j < 8; j++) {
        if (contract->gpr_bits[j]) integers = j + 1;
        if (contract->xmm_bits[j]) floats = j + 1;
        if (contract->xmm_bits[j] > 64) return "callee takes a whole vector argument";
    }
    if (!contract->complete && integers < proto->integer_count) integers = proto->integer_count;
    for (unsigned j = 0; j < integers; j++) {
        const unsigned bits = contract->gpr_bits[j];
        if (bits) proto->integer_bits[j] = bits < 32 ? 32 : bits;
        else if (contract->complete || j >= proto->integer_count) proto->integer_bits[j] = 32;
    }
    proto->integer_count = integers;
    for (unsigned j = 0; j < floats; j++) vectors[j] = contract->xmm_bits[j] == 32 ? 32 : 64;
    *vector_count = floats;
    /* X0 read after the call is then the caller's own. */
    if (contract->complete && !(contract->gpr_written & 1) && !contract->result_bits) proto->return_bits = 0;
    if (contract->result_bits > proto->return_bits) proto->return_bits = contract->result_bits;
    if (contract->float_bits && !contract->result_bits) {
        *float_result = contract->float_bits;
        proto->return_bits = 0;
    }
    return NULL;
}
#endif
#if XXDECOMPILER_ENABLE_ARM
/* The image as the 32-bit ARM reader takes it, with the runtime helpers the
 * caller knows by their symbols. */
static xdc_arm32_code source_a32_code(const xxdecompiler_source_function *f)
{
    xdc_arm32_code code = {{f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count}};
    code.thumb = f->mode == XXDECOMPILER_ARM_THUMB;
    code.windows = code.thumb; /* Its helpers are known by all their bytes. */
    for (size_t i = 0; f->callees && i < f->callee_count; i++) {
        static const uint8_t kinds[] = {XDC_A32_HELPER_SDIV, XDC_A32_HELPER_UDIV, XDC_A32_HELPER_SDIV64, XDC_A32_HELPER_UDIV64, XDC_A32_HELPER_ASR64, XDC_A32_HELPER_LSR64, XDC_A32_HELPER_LSL64};
        const uint32_t kind = f->callees[i].runtime_helper;
        if (!kind || kind > sizeof(kinds) || code.helper_count == sizeof(code.helpers) / sizeof(*code.helpers)) continue;
        code.helpers[code.helper_count].address = (uint32_t)f->callees[i].address;
        code.helpers[code.helper_count++].helper = kinds[kind - 1];
    }
    return code;
}
/* The floating arguments of a body, in the order C passes them again to the
 * same registers: an unread one is declared where a later one would otherwise
 * take its place. Returns how many; the S register and width of each. */
static size_t source_a32_floats(const unsigned bits[16], unsigned reg[16], unsigned width[16])
{
    int single = -1, wide = -1;
    size_t n = 0;
    for (int s = 0; s < 16; s++) {
        if (bits[s] >= 64 && !(s & 1)) wide = s, s++;
        else if (bits[s]) single = s;
    }
    for (int s = 0; s < 16; s++) {
        const bool pair = !(s & 1) && (bits[s] >= 64 || (!bits[s] && !bits[s + 1] && s > single && s < wide));
        if (!pair && !bits[s] && s > single) continue;
        reg[n] = (unsigned)s;
        width[n++] = pair ? 64 : 32;
        s += pair;
    }
    return n;
}
static bool source_a32_callee(const xxdecompiler_source_function *f, const xdc_arm32_code *code, const xdc_arm32_call *call, xxdecompiler_source_callee *c, xxdecompiler_source_parameter parameters[8],
                              xxdecompiler_source_inferred_callee *record, const char **problem)
{
    xdc_x86_callee_contract contract = {0};
    unsigned integers = 0, words = 0;
    if (!xdc_arm32_callee_scan(code, (uint32_t)c->address, &contract)) {
        *problem = "callee body scan allocation";
        return false;
    }
    if (contract.frame_address) {
        *problem = "variadic callee";
        return false;
    }
    for (unsigned j = 4; j < 13; j++)
        if (contract.complete && contract.gpr_bits[j]) {
            *problem = "callee takes an argument in a register no C calling convention uses";
            return false;
        }
    if (contract.path_lost && !(contract.gpr_written & ~UINT32_C(0x5000)) && !contract.xmm_written) {
        *problem = "callee jumps to code outside the image, which may take the caller's own arguments";
        return false;
    }
    for (unsigned j = 0; j < 4; j++)
        if (contract.gpr_bits[j]) integers = j + 1;
    words = contract.stack_slots;
    if (!contract.complete && call) {
        /* What an unread part of it may take: all the call site offers. */
        xdc_risc_site left;
        if (!xdc_arm32_site_scan(code, (uint32_t)f->address, call->site, &left)) {
            *problem = "call site scan allocation";
            return false;
        }
        if (left.floats) {
            *problem = "a call that may pass floating arguments to a body not read whole";
            return false;
        }
        integers = 4;
        if (call->words > words) words = call->words;
        while (!words && integers && !contract.gpr_bits[integers - 1] && left.left >> (integers - 1) & 1) integers--;
    }
    if (words) integers = 4;
    unsigned reg[16], width[16];
    const size_t floats = source_a32_floats(contract.xmm_bits, reg, width);
    if (integers + words + floats > 8) {
        *problem = "inferred callee prototype exceeds eight arguments";
        return false;
    }
    size_t n = 0;
    for (unsigned j = 0; j < integers; j++, n++) parameters[n] = (xxdecompiler_source_parameter){j, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}, NULL};
    for (unsigned j = 0; j < words; j++, n++) parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + j, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}, NULL};
    for (size_t j = 0; j < floats; j++, n++)
        parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + reg[j], {width[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8, false, XXDECOMPILER_TYPE_VOID, 0}, NULL};
    xxdecompiler_type_kind result = XXDECOMPILER_TYPE_VOID;
    if (c->does_not_return) result = XXDECOMPILER_TYPE_VOID;
    else if (contract.result_bits) result = contract.result_bits == 64 ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4;
    else if (contract.float_bits) result = contract.float_bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
    else if (!contract.complete || contract.gpr_written & 1) result = XXDECOMPILER_TYPE_U4;
    if (contract.complete) {
        for (unsigned j = 0; j < 13; j++)
            if (!(contract.gpr_written >> j & 1)) c->clobbered_registers &= ~(UINT64_C(1) << j);
        c->preserved_xmm = ~contract.xmm_written;
    }
    record->signature.model = XXDECOMPILER_SOURCE_INFERENCE_AAPCS32_V1;
    for (size_t j = 0; j < n; j++) record->signature.parameters[j] = (xxdecompiler_source_inferred_parameter){parameters[j].register_index, parameters[j].type};
    record->signature.parameter_count = n;
    record->signature.return_type = (xxdecompiler_source_type){result, false, XXDECOMPILER_TYPE_VOID, 0};
    c->name = record->name;
    c->parameters = n ? parameters : NULL;
    c->parameter_count = n;
    c->return_type = record->signature.return_type;
    c->infer_prototype = false;
    return true;
}
/* The words of a0..a3 that floating arguments in f12 and f14 stand for. */
static unsigned source_o32_words(const unsigned vectors[8], unsigned count)
{
    unsigned words = 0;
    for (unsigned i = 0; i < count; i++) words = vectors[i] == 64 ? (words + 1) / 2 * 2 + 2 : words + 1;
    return words;
}
static const char *source_o32_contract(const xdc_x86_callee_contract *contract, xdc_a64_call_prototype *proto, unsigned vectors[8], unsigned *vector_count, unsigned *float_result)
{
    unsigned integers = 0, floats = contract->xmm_bits[1] ? 2 : contract->xmm_bits[0] ? 1 : 0;
    if (contract->frame_address) return "variadic callee";
    if (contract->stack_slots) return "callee takes arguments on the stack";
    if (contract->path_lost && !contract->gpr_written && !contract->xmm_written) return "callee jumps to code outside the image, which may take the caller's own arguments";
    for (unsigned j = 4; contract->complete && j < 16; j++)
        if (contract->gpr_bits[j] || (j < 10 && contract->xmm_bits[j - 2])) return "callee takes an argument in a register no C calling convention uses";
    if (!contract->complete && floats) return "a floating argument of a callee that is not known whole";
    for (unsigned j = 0; j < 4; j++)
        if (contract->gpr_bits[j]) integers = j + 1;
    if (!contract->complete && integers < proto->integer_count) integers = proto->integer_count;
    for (unsigned j = 0; j < floats; j++) vectors[j] = contract->xmm_bits[j] ? (contract->xmm_bits[j] == 32 ? 32 : 64) : contract->xmm_bits[1] == 32 ? 32 : 64;
    const unsigned words = source_o32_words(vectors, floats);
    for (unsigned j = 0; j < words && j < 4; j++)
        if (contract->gpr_bits[j]) return "callee takes one argument in two places";
    for (unsigned j = 0; j < 4; j++) proto->integer_bits[j] = 32;
    proto->integer_count = integers > words ? integers : 0;
    *vector_count = floats;
    if (contract->complete && !(contract->gpr_written >> 9 & 1) && !contract->result_bits) proto->return_bits = 0;
    if (contract->result_bits > proto->return_bits) proto->return_bits = contract->result_bits;
    if (contract->float_bits && !contract->result_bits) {
        *float_result = contract->float_bits;
        proto->return_bits = 0;
    }
    return NULL;
}
/* The image of a RISC-V or MIPS function, for its own walks. */
static bool source_risc_image(const xxdecompiler_source_function *f, xdc_risc_image *image)
{
    const xdc_arm64_code code = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count};
    if (!xdc_risc_image_init(image, f->family, f->mode, &code)) return false;
    image->has_global = f->has_global_pointer;
    image->global = f->global_pointer;
    image->body = f->address;
    image->body_size = f->code_size;
    return true;
}
static bool source_risc_contract(const xxdecompiler_source_function *f, uint64_t entry, xdc_x86_callee_contract *contract)
{
    xdc_risc_image image;
    const bool ok = source_risc_image(f, &image) && xdc_risc_contract(&image, entry, contract);
    xdc_risc_image_free(&image);
    return ok;
}
static bool source_risc_call_targets(const xxdecompiler_source_function *f, uint64_t targets[64], size_t *count, const char **problem)
{
    xdc_risc_image image;
    const bool ok = source_risc_image(f, &image) && xdc_risc_call_targets(&image, f->address, f->code_size, targets, 64, count, problem);
    xdc_risc_image_free(&image);
    return ok;
}
static bool source_risc_prototype(const xxdecompiler_source_function *f, uint64_t target, unsigned return_bits, xdc_a64_call_prototype *proto, const char **problem)
{
    xdc_risc_image image;
    const bool ok = source_risc_image(f, &image) && xdc_risc_call_prototype(&image, f->address, f->code_size, target, return_bits, proto);
    xdc_risc_image_free(&image);
    if (!ok) *problem = "call site scan allocation";
    return ok;
}
#endif
static xxdecompiler_status source_inferred_callees(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (f->callee_count > 64 || (f->callee_count && !f->callees))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid function metadata");
    const xdc_risc_target *risc = XXDECOMPILER_ENABLE_ARM ? xdc_risc_target_of(f->family, f->mode) : NULL;
    bool a64 = (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64) || risc;
    bool a32 = f->family == XXDECOMPILER_FAMILY_ARM && (f->mode == XXDECOMPILER_ARM_32 || f->mode == XXDECOMPILER_ARM_THUMB);
    /* Real mode shares what x86-32 does, with 2-byte slots. */
    const bool real = f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_16;
    const unsigned slot_bytes = real ? 2 : 4;
    bool x86 = f->family == XXDECOMPILER_FAMILY_X86 && (f->mode == XXDECOMPILER_X86_32 || real);
    if (!((a64 || a32) && XXDECOMPILER_ENABLE_ARM) && (f->family != XXDECOMPILER_FAMILY_X86 || (f->mode != XXDECOMPILER_X86_64 && !x86) || !XXDECOMPILER_ENABLE_X86))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "callee prototype inference requires x64, AArch64 or ARM32 code");
    if (!f->code || !f->code_size) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "callee prototype inference requires code");
    unsigned parameter_bits[16] = {0};
    bool floating;
    const xdc_type_graph *types = f->types ? xdc_type_graph_from_public(f->types) : NULL;
    for (size_t i = 0; f->parameters && i < f->parameter_count; i++)
        if (f->parameters[i].register_index < 16) parameter_bits[f->parameters[i].register_index] = source_kind_bits(&f->parameters[i].type, types, &floating);
    unsigned return_bits = source_kind_bits(&f->return_type, types, &floating);
    uint64_t targets[64];
    size_t target_count = 0;
    const char *problem = NULL;
    uint64_t call_returns[64];
    size_t call_return_count = f->flow_override_count <= 64 ? f->flow_override_count : 0;
    for (size_t i = 0; i < call_return_count; i++) call_returns[i] = f->flow_overrides[i].address;
    /* The stated call destinations, so a site whose destination is stated is
     * read as a site of that callee. */
    uint64_t stated[128];
    size_t stated_count = 0;
    for (size_t i = 0; f->dest_overrides && i < f->dest_override_count && i < 64; i++)
        if (f->dest_overrides[i].kind == XXDECOMPILER_SOURCE_DEST_CALL_CALL) {
            stated[stated_count * 2] = f->dest_overrides[i].address;
            stated[stated_count * 2 + 1] = f->dest_overrides[i].target;
            stated_count++;
        }
#if XXDECOMPILER_ENABLE_ARM
    const bool a32c = a32 && f->msvc_c && f->image_code;
    xdc_arm32_code a32_code = {0};
    xdc_arm32_calls a32_calls = {0};
    if (a32c) {
        a32_code = source_a32_code(f);
        if (!xdc_arm32_find_calls(&a32_code, (uint32_t)f->address, f->code_size, &a32_calls))
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "call scan allocation");
        if (a32_calls.overflow) return source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", "inferred callee count exceeds sixty-four");
        for (size_t i = 0; f->infer_unknown_callees && i < a32_calls.direct_count; i++) targets[target_count++] = a32_calls.direct[i].address;
    }
#else
    const bool a32c = false;
#endif
    if (risc && (!f->msvc_c || !f->image_code)) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "RISC-V and MIPS callees require a C mode and the image");
    if (f->infer_unknown_callees && !a32c &&
        !(risc  ? source_risc_call_targets(f, targets, &target_count, &problem)
          : a64 ? xdc_a64_direct_call_targets(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem)
          : a32 ? xdc_a32_direct_call_targets(f->code, f->code_valid, f->code_size, (uint32_t)f->address, f->mode, call_returns, call_return_count, targets, 64,
                                              &target_count, &problem)
          : real ? xdc_x86_real_direct_call_targets(f->segment_base, f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem)
          : x86 ? xdc_x86_direct_call_targets(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem)
                : xdc_x64_direct_call_targets(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem)))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem ? problem : "direct call target scan");
    if (f->excluded_callee_count > 64 || (f->excluded_callee_count && !f->excluded_callees))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid excluded callee list");
    size_t total = f->callee_count;
    for (size_t t = 0; t < target_count; t++) {
        bool described = false;
        for (size_t i = 0; i < f->callee_count; i++)
            if (f->callees[i].address == targets[t]) described = true;
        for (size_t i = 0; i < f->excluded_callee_count; i++)
            if (f->excluded_callees[i] == targets[t]) described = true;
#if XXDECOMPILER_ENABLE_ARM
        if (a64 && !risc && f->msvc_c && f->image_code) {
            const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, NULL, 0};
            if (xdc_arm64_cookie(&image, targets[t])) described = true;
        }
#endif
        if (!described) targets[total++ - f->callee_count] = targets[t];
    }
    if (total > 64) return source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", "inferred callee count exceeds sixty-four");
    xxdecompiler_source_callee *callees = calloc(total ? total : 1, sizeof(*callees));
    xxdecompiler_source_parameter(*parameters)[8] = calloc(total ? total : 1, sizeof(*parameters));
    xxdecompiler_source_inferred_callee *records = calloc(total ? total : 1, sizeof(*records));
    if (!callees || !parameters || !records) {
        free(callees);
        free(parameters);
        free(records);
        return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee prototype inference allocation");
    }
    size_t record_count = 0;
    for (size_t i = 0; !problem && i < total; i++) {
        bool synthesized = i >= f->callee_count;
        if (synthesized) {
            xxdecompiler_source_callee *c = callees + i;
            c->address = targets[i - f->callee_count];
            /* Caller-saved registers: SysV RAX,RCX,RDX,RSI,RDI,R8-R11; AAPCS64 X0-X18, X30. */
            /* x86-32 cdecl: EAX, ECX, EDX. */
            /* Microsoft x64 preserves RSI and RDI, so claiming them destroyed
             * would refuse a function that legitimately keeps a value in one
             * across a call -- which MSVC code does constantly. */
            /* AAPCS32 caller-saved: R0-R3, R12, R14. */
            c->clobbered_registers = risc                                            ? risc->volatile_general
                                     : a64                                           ? UINT64_C(0x4007ffff)
                                     : a32                                           ? UINT64_C(0x500f)
                                     : real                                          ? UINT64_C(0xf)
                                     : x86                                           ? UINT64_C(0x7)
                                     : f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS ? UINT64_C(0xf07)
                                                                                     : UINT64_C(0xfc7);
            c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
            snprintf(records[record_count].name, sizeof(records[record_count].name), "func_0x%08" PRIx64, c->address);
        } else {
            callees[i] = f->callees[i];
            if (!f->callees[i].infer_prototype) continue;
            const xxdecompiler_source_callee *c = f->callees + i;
            if (c->parameter_count || c->parameters || c->code || c->code_size ||
                (!c->return_stack_offset && (c->return_type.kind || c->return_type.is_pointer || c->return_type.pointee_kind || c->return_type.type_ref))) {
                problem = "invalid inferred callee placeholder";
                break;
            }
            if (c->name) snprintf(records[record_count].name, sizeof(records[record_count].name), "%s", c->name);
        }
        if (a64) {
            xdc_a64_call_prototype proto;
            if (risc ? !source_risc_prototype(f, callees[i].address, return_bits, &proto, &problem)
                     : !xdc_a64_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address, return_bits, &proto,
                                              &problem))
                break;
            unsigned vectors[8] = {0}, vector_count = 0, float_result = 0;
#if XXDECOMPILER_ENABLE_ARM
            if (f->msvc_c && f->image_code) {
                /* The callee's own code says what it takes. */
                const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count};
                xdc_x86_callee_contract contract = {0};
                if (risc ? !source_risc_contract(f, callees[i].address, &contract) : !xdc_arm64_callee_scan(&image, callees[i].address, &contract)) {
                    problem = "callee body scan allocation";
                    break;
                }
                problem = risc && risc->pairs ? source_o32_contract(&contract, &proto, vectors, &vector_count, &float_result)
                                              : source_a64_contract(&contract, &proto, vectors, &vector_count, &float_result);
                if (problem) break;
                if (contract.complete) {
                    for (unsigned j = 0; j < (risc ? 30u : 19u); j++)
                        if (!(contract.gpr_written >> j & 1)) callees[i].clobbered_registers &= ~(UINT64_C(1) << j);
                    callees[i].preserved_xmm = ~contract.xmm_written;
                }
            }
#endif
            if (proto.integer_count + vector_count > 8) {
                problem = "inferred callee prototype exceeds eight arguments";
                break;
            }
            xxdecompiler_source_inferred_callee *record = records + record_count++;
            size_t n = 0;
            record->address = callees[i].address;
            record->descriptor_index = synthesized ? SIZE_MAX : i;
            record->signature.model = XXDECOMPILER_SOURCE_INFERENCE_AAPCS64_V1;
            /* o32 counts both classes together, and floating ones come first. */
            const unsigned skipped = risc && risc->pairs ? source_o32_words(vectors, vector_count) : 0;
            for (unsigned j = 0; skipped && j < vector_count; j++, n++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
                parameters[i][n].type.kind = vectors[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            }
            for (unsigned j = skipped; j < proto.integer_count; j++, n++) {
                parameters[i][n].register_index = j;
                parameters[i][n].type.kind = source_unsigned_kind(proto.integer_bits[j] ? proto.integer_bits[j] : 64);
                if (proto.integer_pointer[j]) parameters[i][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
            }
            for (unsigned j = 0; !skipped && j < vector_count; j++, n++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
                parameters[i][n].type.kind = vectors[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            }
            for (size_t j = 0; j < n; j++)
                record->signature.parameters[j] = (xxdecompiler_source_inferred_parameter){parameters[i][j].register_index, parameters[i][j].type};
            record->signature.parameter_count = n;
            if (callees[i].does_not_return) proto.return_bits = 0;
            if (proto.return_bits) record->signature.return_type.kind = source_unsigned_kind(proto.return_bits);
            /* A result only handed back keeps the caller's declared integer type. */
            if (proto.return_bits && proto.caller_result && !f->return_type.is_pointer && source_kind_bits(&f->return_type, types, &floating) == proto.return_bits &&
                !floating) {
                bool is_signed = false;
                if (f->return_type.type_ref && types) {
                    const xdc_type_node *n = xdc_type_get(types, xdc_type_unalias(types, f->return_type.type_ref - 1));
                    is_signed = n && n->kind == XDC_TYPE_INTEGER && n->is_signed;
                } else
                    is_signed = f->return_type.kind == XXDECOMPILER_TYPE_I1 || f->return_type.kind == XXDECOMPILER_TYPE_I2 ||
                                f->return_type.kind == XXDECOMPILER_TYPE_I4 || f->return_type.kind == XXDECOMPILER_TYPE_I8;
                if (is_signed)
                    record->signature.return_type.kind = proto.return_bits == 8    ? XXDECOMPILER_TYPE_I1
                                                         : proto.return_bits == 16 ? XXDECOMPILER_TYPE_I2
                                                         : proto.return_bits == 32 ? XXDECOMPILER_TYPE_I4
                                                                                   : XXDECOMPILER_TYPE_I8;
            }
            if (float_result && !callees[i].does_not_return)
                record->signature.return_type = (xxdecompiler_source_type){float_result == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8, false, XXDECOMPILER_TYPE_VOID, 0};
            callees[i].name = record->name;
            callees[i].parameters = n ? parameters[i] : NULL;
            callees[i].parameter_count = n;
            callees[i].return_type = record->signature.return_type;
            callees[i].infer_prototype = false;
            continue;
        }
#if XXDECOMPILER_ENABLE_ARM
        if (a32c) {
            const xdc_arm32_call *call = NULL;
            for (size_t j = 0; j < a32_calls.direct_count; j++)
                if (a32_calls.direct[j].address == callees[i].address) call = a32_calls.direct + j;
            if (!source_a32_callee(f, &a32_code, call, callees + i, parameters[i], records + record_count, &problem)) break;
            records[record_count].address = callees[i].address;
            records[record_count++].descriptor_index = synthesized ? SIZE_MAX : i;
            continue;
        }
#endif
        if (a32) {
            /* AAPCS32: the arguments are R0..R3, the result R0. Read from the
             * call sites, the same presentation model as the direct-callee
             * forms above; a site with a conditional argument write refuses,
             * so a predicate-dependent argument is never printed as certain. */
            xdc_a32_call_prototype proto;
            if (!xdc_a32_infer_call_prototype(f->code, f->code_valid, f->code_size, (uint32_t)f->address, f->mode, call_returns, call_return_count, callees[i].address,
                                              return_bits, &proto, &problem))
                break;
            xxdecompiler_source_inferred_callee *record = records + record_count++;
            size_t n = 0;
            record->address = callees[i].address;
            record->descriptor_index = synthesized ? SIZE_MAX : i;
            record->signature.model = XXDECOMPILER_SOURCE_INFERENCE_AAPCS32_V1;
            for (unsigned j = 0; j < proto.integer_count; j++, n++) {
                parameters[i][n].register_index = j;
                parameters[i][n].type.kind = source_unsigned_kind(32);
            }
            for (size_t j = 0; j < n; j++)
                record->signature.parameters[j] = (xxdecompiler_source_inferred_parameter){parameters[i][j].register_index, parameters[i][j].type};
            record->signature.parameter_count = n;
            if (callees[i].does_not_return) proto.return_bits = 0;
            if (proto.return_bits) record->signature.return_type.kind = source_unsigned_kind(proto.return_bits);
            /* A result only handed back keeps the caller's declared integer type. */
            if (proto.return_bits && proto.caller_result && !f->return_type.is_pointer && source_kind_bits(&f->return_type, types, &floating) == proto.return_bits &&
                !floating) {
                bool is_signed = f->return_type.kind == XXDECOMPILER_TYPE_I1 || f->return_type.kind == XXDECOMPILER_TYPE_I2 ||
                                 f->return_type.kind == XXDECOMPILER_TYPE_I4 || f->return_type.kind == XXDECOMPILER_TYPE_I8;
                if (f->return_type.type_ref && types) {
                    const xdc_type_node *tn = xdc_type_get(types, xdc_type_unalias(types, f->return_type.type_ref - 1));
                    is_signed = tn && tn->kind == XDC_TYPE_INTEGER && tn->is_signed;
                }
                if (is_signed)
                    record->signature.return_type.kind = proto.return_bits == 8    ? XXDECOMPILER_TYPE_I1
                                                         : proto.return_bits == 16 ? XXDECOMPILER_TYPE_I2
                                                         : proto.return_bits == 32 ? XXDECOMPILER_TYPE_I4
                                                                                   : XXDECOMPILER_TYPE_I8;
            }
            callees[i].name = record->name;
            callees[i].parameters = n ? parameters[i] : NULL;
            callees[i].parameter_count = n;
            callees[i].return_type = record->signature.return_type;
            callees[i].infer_prototype = false;
            continue;
        }
        /* The callee's own code, when the image has it. */
        xdc_x86_callee_contract contract = {0};
        bool body = f->image_code && callees[i].address >= f->image_address && callees[i].address - f->image_address < f->image_size;
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, real ? 16u : x86 ? 32u : 64u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, source_eax_free(f) || f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->segment_base};
        if (body && !xdc_x86_callee_scan(&image, callees[i].address, &contract)) {
            problem = "callee body scan allocation";
            break;
        }
        /* The compiler keeps values in volatile registers across a call of a
         * function it has seen not to write them. */
        if (body && f->msvc_c && contract.complete) {
            for (unsigned j = 0; j < 16; j++)
                if (!(contract.gpr_written >> j & 1)) callees[i].clobbered_registers &= ~(UINT64_C(1) << j);
            callees[i].preserved_xmm = ~contract.xmm_written & 0xffff;
        }
        if (x86) {
            xdc_x86_call_prototype proto;
            if (!(real ? xdc_x86_real_infer_call_prototype(f->segment_base, f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address,
                                                           return_bits, &proto, &problem)
                       : xdc_x86_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address, return_bits, &proto,
                                                      &problem)))
                break;
            /* The result is AX, or DX:AX where the callee's body leaves both. */
            if (real && proto.return_bits > 16) proto.return_bits = 16;
            if (real && !body) {
                problem = "a real-mode callee outside the image";
                break;
            }
            if (proto.gap && !(body && f->msvc_c && (contract.complete || (contract.stack_pop_known && contract.stack_pop)))) {
                problem = "x86-32 call arguments are not contiguous stack slots";
                break;
            }
            unsigned registers[4] = {0}, register_total = 0, register_limit;
            /* GCC gives a function only this file calls its arguments in EAX,
             * EDX and ECX, whatever convention the program is compiled with. */
            const bool regparm = !real && body && f->msvc_c && contract.complete && contract.gpr_bits[0] && !contract.gpr_bits[3] && !contract.stack_pop &&
                                 (f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC || f->abi == XXDECOMPILER_SOURCE_ABI_X86_STDCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_CDECL);
            const xxdecompiler_source_abi callee_abi = regparm ? XXDECOMPILER_SOURCE_ABI_X86_BORLAND : f->abi;
            const unsigned *const register_order = source_x86_registers(callee_abi, &register_limit);
            bool float_result = false;
            unsigned vectors = 0;
            if (body) {
                const bool vectorcall = f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL;
                for (unsigned j = 0; vectorcall && j < 6; j++)
                    if (contract.xmm_bits[j]) vectors = j + 1;
                if (vectorcall && contract.float_bits && contract.returns) callees[i].xmm_result = true;
                /* The compiler's own helpers (Microsoft's conversions) take one there. */
                for (unsigned j = 0; f->msvc_c && !vectorcall && !real && j < 8; j++)
                    if (contract.xmm_bits[j]) problem = "callee takes a floating argument in an XMM register";
                if (problem) break;
                callees[i].runtime_helper = f->msvc_c ? xdc_x86_runtime_helper(&image, callees[i].address) : 0;
                if (callees[i].runtime_helper) memset(contract.gpr_bits, 0, sizeof(contract.gpr_bits));
                /* In a partly read callee a register read may be of a leftover
                 * value (memcpy). Not in one of Tiny C, which begins with its
                 * own prologue and stores its register arguments at once: the
                 * bounds checker takes one in EAX. */
                static const uint8_t tcc_prologue[5] = {0x55, 0x89, 0xe5, 0x81, 0xec};
                const uint64_t callee_at = callees[i].address - f->image_address;
                const bool tcc_callee = f->image_size - callee_at >= sizeof(tcc_prologue) && !memcmp(f->image_code + callee_at, tcc_prologue, sizeof(tcc_prologue));
                for (unsigned j = 0; j < 8; j++)
                    if ((contract.complete || tcc_callee) && contract.gpr_bits[j] && !source_x86_is_argument(callee_abi, j)) problem = "callee takes an argument in a register no C calling convention uses";
                if (problem) break;
                for (unsigned j = 0; j < register_limit; j++) registers[j] = contract.gpr_bits[register_order[j]];
                /* What the walk could not see may read ECX or EDX -- but not in
                 * a callee that leaves its stack arguments to the caller: only
                 * __cdecl does, and it takes no register. */
                const bool leaves_arguments = contract.returns && contract.stack_pop_known && !contract.stack_pop && contract.stack_slots;
                if (f->msvc_c && !contract.complete && !leaves_arguments && !callees[i].runtime_helper && register_limit > 2) {
                    unsigned held[16], held_xmm[16];
                    if (!xdc_x86_written_before(&image, f->address, callees[i].address, held, held_xmm)) problem = "callee body scan allocation";
                    for (unsigned j = 0; !problem && j < register_limit; j++)
                        if (held[register_order[j]] && !registers[j]) problem = "callee may take a register argument its readable code does not show";
                    if (problem) break;
                } else if (f->msvc_c && !contract.complete && !leaves_arguments && !callees[i].runtime_helper && (!registers[0] || !registers[1])) {
                    unsigned held[16], held_xmm[16];
                    if (!xdc_x86_written_before(&image, f->address, callees[i].address, held, held_xmm)) problem = "callee body scan allocation";
                    else if (f->abi != XXDECOMPILER_SOURCE_ABI_X86_MSVC && f->abi != XXDECOMPILER_SOURCE_ABI_X86_STDCALL && ((held[1] && !registers[0]) || (held[2] && !registers[1])))
                        problem = "callee may take a register argument its readable code does not show";
                    if (problem) break;
                }
                /* A skipped register argument keeps its register. */
                register_total = source_x86_register_count(callee_abi, contract.gpr_bits, &contract);
                if (callees[i].runtime_helper) register_total = 0;
                for (unsigned j = 0; j < register_total; j++)
                    if (!registers[j]) registers[j] = slot_bytes * 8;
                /* Real mode: only Watcom passes anything in a register. */
                if (real && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM && register_total) {
                    problem = "callee takes an argument in a register no C calling convention uses";
                    break;
                }
                if (f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.complete) {
                    /* What Watcom's callee takes no argument in it preserves:
                     * the registers its prologue saves come back. */
                    uint64_t at = callees[i].address - f->image_address + xdc_x86_stack_check(&image, callees[i].address);
                    for (; at < f->image_size && f->image_code[at] >= 0x50 && f->image_code[at] <= 0x57; at++) {
                        const unsigned saved = f->image_code[at] - 0x50u;
                        if (saved && saved != 4 && !contract.gpr_bits[saved]) callees[i].clobbered_registers &= ~(UINT64_C(1) << saved);
                    }
                    for (unsigned j = 0; j < register_total; j++)
                        if (contract.gpr_written >> register_order[j] & 1 && contract.gpr_bits[register_order[j]]) callees[i].clobbered_registers |= UINT64_C(1) << register_order[j];
                    /* EDX read after the call is then the caller's own. */
                    if (!real && !(callees[i].clobbered_registers >> 2 & 1) && contract.result_bits < 64 && proto.return_bits > 32) proto.return_bits = 32;
                }
                /* Real mode: a body that removes fewer words than it reads
                 * works on its caller's stack (the long helpers of a stack
                 * machine leave their result there): no C function. */
                if (real && contract.stack_pop_known && (contract.stack_pop & 1)) {
                    problem = "callee removes an odd number of bytes: no C calling convention";
                    break;
                }
                if (real && !callees[i].runtime_helper && contract.stack_pop_known && contract.stack_pop && contract.stack_slots * slot_bytes > contract.stack_pop) {
                    problem = "callee works on its caller's stack past the arguments it removes";
                    break;
                }
                if (contract.stack_pop_known && contract.stack_pop) {
                    proto.integer_count = contract.stack_pop / slot_bytes;
                    callees[i].stack_pop = contract.stack_pop;
                } else if (contract.complete) proto.integer_count = contract.stack_slots;
                else if (contract.stack_slots > proto.integer_count) proto.integer_count = contract.stack_slots;
                float_result = contract.returns && (contract.x87_result == 1 || callees[i].xmm_result);
                /* EDX the body never changes is, after the call, the caller's own. */
                if (!real && f->msvc_c && contract.complete && !(contract.gpr_written >> 2 & 1) && contract.result_bits < 64 && proto.return_bits > 32) proto.return_bits = 32;
                /* EAX read after the call is the caller's own. */
                if (f->msvc_c && contract.complete && !(contract.gpr_written & 1) && !contract.result_bits) proto.return_bits = 0;
                if (float_result) proto.return_bits = 0;
                else if (contract.result_bits > proto.return_bits) proto.return_bits = contract.result_bits;
            }
            if (body && contract.stack_pop_known && contract.stack_pop == 4 && contract.stack_slots > 1 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC) {
                /* Linux: it removes the result's address and leaves the rest. */
                problem = "callee returns a structure in memory";
                break;
            }
            if (register_limit > 2 && register_total < register_limit && proto.integer_count) {
                /* Its __fastcall text would put these words in registers. */
                problem = "callee takes a stack argument with argument registers to spare";
                break;
            }
            if (proto.integer_count + register_total + vectors > 8) {
                problem = "inferred callee prototype exceeds eight arguments";
                break;
            }
            xxdecompiler_source_inferred_callee *record = records + record_count++;
            size_t n = 0;
            record->address = callees[i].address;
            record->descriptor_index = synthesized ? SIZE_MAX : i;
            record->signature.model = XXDECOMPILER_SOURCE_INFERENCE_X86_CDECL_V1;
            for (unsigned j = 0; j < vectors; j++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
                parameters[i][n++].type.kind = contract.xmm_bits[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            }
            for (unsigned j = 0; j < register_total; j++)
                if (registers[j]) {
                    parameters[i][n].register_index = register_order[j];
                    parameters[i][n++].type.kind = source_unsigned_kind(registers[j]);
                }
            for (unsigned j = 0; j < proto.integer_count; j++, n++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
                parameters[i][n].type.kind = source_unsigned_kind(slot_bytes * 8);
            }
            for (size_t j = 0; j < n; j++)
                record->signature.parameters[j] = (xxdecompiler_source_inferred_parameter){parameters[i][j].register_index, parameters[i][j].type};
            record->signature.parameter_count = n;
            if (callees[i].does_not_return) proto.return_bits = 0;
            if (proto.return_bits) record->signature.return_type.kind = source_unsigned_kind(proto.return_bits);
            if (float_result) record->signature.return_type.kind = callees[i].xmm_result && contract.float_bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            callees[i].name = record->name;
            callees[i].parameters = n ? parameters[i] : NULL;
            callees[i].parameter_count = n;
            callees[i].return_type = record->signature.return_type;
            callees[i].infer_prototype = false;
            continue;
        }
        xdc_x64_call_prototype proto;
        bool microsoft = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
        if (!xdc_x64_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address, return_bits, floating,
                                          parameter_bits, microsoft, stated, stated_count, &proto, &problem))
            break;
        if (body && microsoft && !source_win64_contract(&image, f->address, callees[i].address, &contract, &proto, &problem)) break;
        const bool contracted = body && f->msvc_c && !microsoft;
        unsigned sysv_slots = 0;
        if (contracted && !source_sysv_contract(&contract, &proto, &sysv_slots, &problem)) break;
        /* RAX read after the call is the caller's own. */
        if (body && f->msvc_c && contract.complete && !(contract.gpr_written & 1) && !contract.result_bits && !proto.return_float) proto.return_bits = 0;
        /* So is XMM0 where the callee never writes it. */
        if (body && f->msvc_c && contract.complete && proto.return_float && !(contract.xmm_written & 1)) proto.return_float = false, proto.return_bits = contract.result_bits;
        if (proto.integer_count + proto.float_count + sysv_slots > 8) {
            problem = "inferred callee prototype exceeds eight register arguments";
            break;
        }
        static const unsigned order[6] = {7, 6, 2, 1, 8, 9}, microsoft_order[4] = {1, 2, 8, 9};
        xxdecompiler_source_inferred_callee *record = records + record_count++;
        size_t n = 0;
        record->address = callees[i].address;
        record->descriptor_index = synthesized ? SIZE_MAX : i;
        record->signature.model = microsoft ? XXDECOMPILER_SOURCE_INFERENCE_WIN64_V1 : XXDECOMPILER_SOURCE_INFERENCE_SYSV_AMD64_V1;
        /* Microsoft x64 numbers slots, not classes: slot j is RCX/RDX/R8/R9
         * or XMMj, and a floating argument takes the slot its position names
         * rather than starting a sequence of its own. */
        for (unsigned j = 0; microsoft && j < proto.slot_count; j++, n++) {
            if (proto.slot_float[j]) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
                parameters[i][n].type.kind = proto.slot_bits[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            } else {
                parameters[i][n].register_index = microsoft_order[j];
                if (proto.slot_pointer[j]) parameters[i][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
                else parameters[i][n].type.kind = source_unsigned_kind(proto.slot_bits[j]);
            }
        }
        for (unsigned j = 0; body && microsoft && proto.slot_count == 4 && j < contract.stack_slots && n < 8; j++, n++) {
            parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + 4 + j;
            parameters[i][n].type.kind = source_unsigned_kind(contract.stack_bits[j] <= 8 ? 8 : contract.stack_bits[j] <= 16 ? 16 : contract.stack_bits[j] <= 32 ? 32 : 64);
        }
        for (unsigned j = 0; !microsoft && j < proto.integer_count; j++, n++) {
            parameters[i][n].register_index = order[j];
            if (proto.integer_pointer[j]) parameters[i][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
            else parameters[i][n].type.kind = source_unsigned_kind(proto.integer_bits[j]);
        }
        for (unsigned j = 0; !microsoft && j < proto.float_count; j++, n++) {
            parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
            parameters[i][n].type.kind = proto.float_bits[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
        }
        for (unsigned j = 0; j < sysv_slots; j++, n++) {
            parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
            parameters[i][n].type.kind = source_unsigned_kind(contract.stack_bits[j] <= 32 ? 32 : 64);
        }
        for (size_t j = 0; j < n; j++) record->signature.parameters[j] = (xxdecompiler_source_inferred_parameter){parameters[i][j].register_index, parameters[i][j].type};
        record->signature.parameter_count = n;
        /* A noreturn promise has no observable result; bytes after the call
         * belong to another path (often the next function). */
        if (body && (microsoft || contracted) && !proto.return_bits && (contract.result_bits || contract.float_bits)) {
            proto.return_float = !contract.result_bits;
            proto.return_bits = contract.result_bits ? contract.result_bits : contract.float_bits;
        }
        if (callees[i].does_not_return) proto.return_bits = 0;
        if (proto.return_bits)
            record->signature.return_type.kind =
                proto.return_float ? (proto.return_bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8) : source_unsigned_kind(proto.return_bits);
        /* A stack-returned result keeps its declared type (RAX is not it). */
        if (callees[i].return_stack_offset) record->signature.return_type = callees[i].return_type;
        callees[i].name = record->name;
        callees[i].parameters = n ? parameters[i] : NULL;
        callees[i].parameter_count = n;
        callees[i].return_type = record->signature.return_type;
        callees[i].infer_prototype = false;
    }
    /* AArch64: a call through a register, read the same way. An indirect
     * target has no declaration and no second site to merge with, so its
     * prototype comes from the one site -- the argument registers it prepares
     * and the result it reads back. Like the direct form this is a
     * presentation model and not a proof, so the clobbers and memory effects
     * it is given downstream stay conservative; and a site this cannot read
     * is left without a prototype, which the lowering refuses rather than
     * printing a call that passes nothing. */
    xxdecompiler_source_indirect_call sites[64];
    xxdecompiler_source_parameter site_parameters[64][8];
    size_t site_count = 0;
#if XXDECOMPILER_ENABLE_ARM
    if (!problem && risc && !f->indirect_call_count) {
        /* As for ARM64 below: every position the site does not show to be a
         * leftover is passed. */
        xdc_risc_image image;
        xdc_risc_indirect found[64];
        size_t found_count = 0;
        if (!source_risc_image(f, &image)) problem = "call site scan allocation";
        else if (!xdc_risc_indirect_sites(&image, f->address, f->code_size, found, 64, &found_count)) problem = "call site scan allocation";
        for (size_t i = 0; !problem && i < found_count; i++) {
            xdc_risc_site left;
            if (!xdc_risc_site_at(&image, f->address, found[i].address, &left)) {
                problem = "call site scan allocation";
                break;
            }
            if (!left.reached || left.floats) continue;
            size_t n = 0;
            for (; n < risc->arguments && n < 8 && n != found[i].slot; n++) {
                site_parameters[site_count][n].register_index = (unsigned)n;
                site_parameters[site_count][n].type = (xxdecompiler_source_type){image.bits == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0};
                if (left.frame >> n & 1) site_parameters[site_count][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
                site_parameters[site_count][n].name = NULL;
            }
            while (n && (left.left | left.spoiled) >> (n - 1) & 1) n--;
            sites[site_count] = (xxdecompiler_source_indirect_call){found[i].address, n ? site_parameters[site_count] : NULL, n, {image.bits == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
        xdc_risc_image_free(&image);
    } else if (!problem && a32c && !f->indirect_call_count) {
        /* The same for 32 bits; the words the site leaves at its stack
         * pointer are arguments too. */
        for (size_t k = 0; !problem && k < a32_calls.indirect_count; k++) {
            const xdc_arm32_call *call = a32_calls.indirect + k;
            xdc_risc_site left;
            if (!xdc_arm32_site_scan(&a32_code, (uint32_t)f->address, call->address, &left)) {
                problem = "call site scan allocation";
                break;
            }
            if (!left.reached || left.floats || call->words > 4) continue; /* No single reading. */
            size_t n = 0;
            /* Behind a register that holds the target come no others. */
            for (; n < 4u + call->words && n != call->target; n++)
                site_parameters[site_count][n] = (xxdecompiler_source_parameter){n < 4 ? (unsigned)n : XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)n - 4, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}, NULL};
            while (n && n < 5 && left.left >> (n - 1) & 1) n--;
            for (size_t j = 0; n < 5 && j < n; j++)
                if (left.lost >> j & 1) n = j;
            sites[site_count++] = (xxdecompiler_source_indirect_call){call->address, n ? site_parameters[site_count] : NULL, n, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}};
        }
    } else if (!problem && a64 && f->msvc_c && f->image_code && !f->indirect_call_count) {
        /* A register the caller passes straight through leaves no trace at
         * the site, so every position is passed; one the callee does not
         * take is ignored by it. The register holding the target is none. */
        const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count};
        for (size_t at = 0; !problem && at + 4 <= f->code_size && site_count < 64; at += 4) {
            const uint8_t *c = f->code + at;
            const uint32_t word = c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
            if ((word & 0xffdffc1fu) != 0xd61f0000u) continue; /* BR, BLR */
            const unsigned target = word >> 5 & 31;
            xdc_risc_site left;
            if (!(word >> 21 & 1)) {
                xdc_arm64_table *table = malloc(sizeof(*table));
                const int kind = table ? xdc_arm64_jump(&image, f->address + at, f->address, table) : -1;
                free(table);
                if (kind != 0 && kind != 2) continue;
            }
            if (!xdc_arm64_site_scan(&image, f->address, f->address + at, &left)) {
                problem = "call site scan allocation";
                break;
            }
            if (!left.reached || left.floats) continue; /* Another body's, or no single reading. */
            size_t n = 0;
            for (; n < 8 && n != target; n++) {
                site_parameters[site_count][n].register_index = (unsigned)n;
                site_parameters[site_count][n].type = (xxdecompiler_source_type){left.bits[n] && left.bits[n] <= 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0};
                site_parameters[site_count][n].name = NULL;
            }
            while (n && left.left >> (n - 1) & 1) n--;
            sites[site_count] = (xxdecompiler_source_indirect_call){f->address + at, n ? site_parameters[site_count] : NULL, n, {XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
    } else
#endif
    if (!problem && a64 && f->dialect == XXDECOMPILER_SOURCE_DISPLAY && !f->indirect_call_count) {
        uint64_t found[64];
        size_t found_count = 0;
        if (!xdc_a64_indirect_call_sites(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, found, 64, &found_count, &problem))
            found_count = 0;
        for (size_t i = 0; !problem && i < found_count; i++) {
            xdc_a64_call_prototype proto;
            if (!xdc_a64_infer_site_prototype(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, found[i], return_bits, &proto, &problem))
                break;
            if (!proto.sites) continue;
            size_t n = 0;
            for (unsigned j = 0; j < proto.integer_count && j < 8; j++, n++) {
                site_parameters[site_count][n].register_index = j;
                site_parameters[site_count][n].type =
                    (xxdecompiler_source_type){source_unsigned_kind(proto.integer_bits[j] ? proto.integer_bits[j] : 64), false, XXDECOMPILER_TYPE_VOID, 0};
                site_parameters[site_count][n].name = NULL;
            }
            sites[site_count] = (xxdecompiler_source_indirect_call){
                found[i],
                n ? site_parameters[site_count] : NULL,
                n,
                {proto.return_bits ? source_unsigned_kind(proto.return_bits) : XXDECOMPILER_TYPE_VOID, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
    }
#if XXDECOMPILER_ENABLE_X86
    /* Microsoft C sites. On x86-32 the caller's own ESP adjustment after the
     * call states the arguments. On x64 a register argument the caller passes
     * straight through leaves no trace at the site, so every position is
     * passed: one the callee does not take is ignored by it. */
    size_t pushed = 0; /* Since the last call, in address order. */
    uint64_t filled = 0; /* Slots above ESP written since then: not mere room. */
    bool room = false;
    const unsigned sp_register = real ? CDISASM_X86_REG_SP : CDISASM_X86_REG_ESP, cx_register = real ? CDISASM_X86_REG_CX : CDISASM_X86_REG_ECX;
    if (!problem && !a64 && !a32 && f->msvc_c && f->dialect == XXDECOMPILER_SOURCE_DISPLAY && !f->indirect_call_count)
        for (size_t at = 0; !problem && at < f->code_size && site_count < 64;) {
            cdisasm_instruction d;
            uint32_t length = source_x86_decode(f, at, &d);
            if (!length) {
                at++;
                continue;
            }
            const uint64_t address = f->address + at;
            at += length;
            const size_t pushed_before = pushed;
            const uint64_t filled_before = filled;
            const bool room_before = room;
            if (x86 && !real && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_ESP && !d.opcode[0].index_reg &&
                d.opcode[0].imm < 256)
                filled |= UINT64_C(1) << (d.opcode[0].imm / 4);
            if (d.name_id == CDISASM_X86_NAME_PUSH) pushed += slot_bytes, filled = filled << 1 | 1;
            else if (d.name_id == CDISASM_X86_NAME_SUB && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == sp_register &&
                     d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)
            {
                const unsigned slots = (unsigned)(d.opcode[1].imm & 0xffff) / slot_bytes;
                pushed += (size_t)(d.opcode[1].imm & 0xffff);
                filled = slots < 64 ? filled << slots : 0;
                room = true;
            } else if (d.name_id == CDISASM_X86_NAME_CALL) pushed = 0, filled = 0, room = false;
            if (d.name_id != CDISASM_X86_NAME_CALL || d.operand_count != 1 || d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE) continue;
            size_t n = 0;
            if (x86) {
                cdisasm_instruction after;
                if (!source_x86_decode(f, at, &after)) continue;
                if (after.name_id == CDISASM_X86_NAME_POP && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == cx_register) {
                    /* Turbo C removes two words with two of them. */
                    cdisasm_instruction second;
                    const uint32_t size = real ? source_x86_decode(f, at + after.opcode_size, &second) : 0;
                    n = size && second.name_id == CDISASM_X86_NAME_POP && second.opcode[0].type == CDISASM_OPERAND_REGISTER && second.opcode[0].reg == cx_register ? 2 : 1;
                } else if (after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                         after.opcode[0].reg == sp_register && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && after.opcode[1].imm <= 32 && !(after.opcode[1].imm & (slot_bytes - 1)))
                    n = (size_t)after.opcode[1].imm / slot_bytes;
                else continue; /* No argument, or a callee that removes them: not decidable here. */
                /* The adjustment may also clear the arguments of earlier calls. */
                if (n * slot_bytes > pushed_before) continue;
                /* GCC's alignment room is no argument. */
                for (size_t j = 0; room_before && j < n; j++)
                    if (!(filled_before >> j & 1)) n = j;
                /* A callee of a register convention removes its own stack
                 * arguments, so this adjustment proves a __cdecl one, except
                 * after GCC, whose registers may carry more. */
                if (f->abi >= XXDECOMPILER_SOURCE_ABI_X86_BORLAND && (room_before || !n)) {
                    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, real ? 16u : 32u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, false, false, f->segment_base};
                    xdc_x86_leftovers left = {0};
                    if (f->image_code && xdc_x86_leftovers_at(&image, f->address, address, &left) && !left.complete) continue; /* Another body's. */
                    problem = "an indirect call's register arguments are not proven";
                    break;
                }
                for (size_t j = 0; j < n; j++) {
                    site_parameters[site_count][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)j;
                    site_parameters[site_count][j].type = (xxdecompiler_source_type){real ? XXDECOMPILER_TYPE_U2 : XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0};
                }
            } else {
                static const unsigned windows_order[4] = {1, 2, 8, 9}, sysv_order[6] = {7, 6, 2, 1, 8, 9};
                const bool sysv = f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV;
                const unsigned *const order = sysv ? sysv_order : windows_order, limit = sysv ? 6 : 4;
                unsigned gpr[16], xmm[16];
                if (!xdc_x64_call_site_registers(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, address, gpr, xmm, &problem)) {
                    problem = NULL; /* Bytes past the body, or a site without a readable block. */
                    continue;
                }
                bool classes = true;
                for (unsigned j = 0; j < (sysv ? 8u : 4u); j++) classes = classes && !xmm[j];
                if (!classes) continue; /* Floating or mixed: no single reading. */
                const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, false, false, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV};
                xdc_x86_leftovers left = {0};
                if (f->image_code && !xdc_x86_leftovers_at(&image, f->address, address, &left)) {
                    problem = "call site scan allocation";
                    break;
                }
                for (n = 0; n < limit; n++) {
                    site_parameters[site_count][n].register_index = order[n];
                    site_parameters[site_count][n].type = (xxdecompiler_source_type){source_unsigned_kind(gpr[order[n]] == 32 ? 32 : 64), false, XXDECOMPILER_TYPE_VOID, 0};
                }
                /* Positions past the last prepared one that hold only what an
                 * earlier call left there carry nothing. */
                while (n && !gpr[order[n - 1]] && (left.gpr >> order[n - 1] & 1)) n--;
            }
            sites[site_count] = (xxdecompiler_source_indirect_call){address, n ? site_parameters[site_count] : NULL, n,
                                                                    {real ? XXDECOMPILER_TYPE_U2 : x86 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
#endif
    xxdecompiler_status status;
    if (problem) status = source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem);
    else {
        xxdecompiler_source_function rewritten = *f;
        rewritten.callees = callees;
        rewritten.callee_count = total;
        rewritten.infer_unknown_callees = false;
        if (site_count) {
            rewritten.indirect_calls = sites;
            rewritten.indirect_call_count = site_count;
        }
        status = xdc_decompile_source_function(&rewritten, options, r);
        if (status == XXDECOMPILER_OK) {
            uint64_t used = r->source_callee_used_mask;
            r->source_callee_used_mask = used & (f->callee_count < 64 ? (UINT64_C(1) << f->callee_count) - 1 : UINT64_MAX);
            for (size_t k = 0; k < record_count; k++) {
                size_t index = records[k].descriptor_index == SIZE_MAX ? SIZE_MAX : records[k].descriptor_index;
                if (index == SIZE_MAX)
                    for (size_t i = f->callee_count; i < total; i++)
                        if (callees[i].address == records[k].address) index = i;
                records[k].used = index < 64 && (used & (UINT64_C(1) << index));
            }
            r->source_inferred_callees = records;
            r->source_inferred_callee_count = record_count;
            records = NULL;
        }
    }
    free(callees);
    free(parameters);
    free(records);
    return status;
}
#endif
/* A stack formal's type graph identity: its reference, else (an inferred
 * scalar) the named integer type of exactly that width and signedness. */
static xdc_type_id source_formal_type(const xxdecompiler_source_parameter *formal, const xdc_type_graph *types, unsigned width)
{
    if (!types) return XDC_TYPE_NONE;
    if (formal->type.type_ref) return xdc_type_unalias(types, formal->type.type_ref - 1);
    xdc_ir_type t;
    xxdecompiler_result ignored = {0};
    if (!source_type(formal->type, types, width, false, &t, &ignored) || (t.kind != XDC_IR_INTEGER && t.kind != XDC_IR_FLOAT)) {
        xxdecompiler_result_free(&ignored);
        return XDC_TYPE_NONE;
    }
    for (size_t i = 0; i < types->count; i++) {
        const xdc_type_node *n = types->nodes + i;
        if (t.kind == XDC_IR_FLOAT && n->kind == XDC_TYPE_FLOAT && n->name && n->sized && n->size * 8 == t.bits) return (xdc_type_id)i;
        if (t.kind == XDC_IR_INTEGER && n->kind == XDC_TYPE_INTEGER && n->name && n->value_bits == t.bits && n->is_signed == t.is_signed && n->sized && n->size * 8 == t.bits) return (xdc_type_id)i;
    }
    return XDC_TYPE_NONE;
}
/* The Microsoft x86-32 convention keyword of a parameter placement; NULL for
 * __cdecl, which needs none. */
static const char *source_convention(xxdecompiler_source_abi abi, const xxdecompiler_source_parameter *parameters, size_t count, uint32_t stack_pop, bool xmm_result)
{
    bool registers = false, xmm = xmm_result;
    for (size_t i = 0; i < count; i++) {
        if (parameters[i].register_index < 16) registers = true;
        if (parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_XMM0 && parameters[i].register_index <= XXDECOMPILER_SOURCE_X64_XMM15) xmm = true;
    }
    if (registers && abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) return "__watcall";
    if (registers && abi != XXDECOMPILER_SOURCE_ABI_X86_BORLAND)
        for (size_t i = 0; i < count; i++)
            if (!parameters[i].register_index) return "__attribute__((regparm(3)))";
    return xmm ? "__vectorcall" : registers ? "__fastcall" : stack_pop ? "__stdcall" : NULL;
}
/* 32 or 64 when the incoming slot at `offset` is read only as a floating
 * value of that width, else 0. */
static unsigned source_floating_slot(const xdc_ir_graph *g, const xdc_stack_proof *stack, uint64_t offset)
{
    unsigned bits = 0;
    for (size_t q = 0; q < g->node_count; q++) {
        const xdc_ir_node *n = g->nodes + q;
        if (n->op != XDC_IR_LOAD || !stack->accesses[q].indexed || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (stack->accesses[q].object_offset != offset) continue;
        if ((n->type.bits != 32 && n->type.bits != 64) || (bits && bits != n->type.bits)) return 0;
        bits = n->type.bits;
        bool floating = false;
        /* Through the register it was loaded into, to a floating view. */
        xdc_ir_id pending[32];
        unsigned char seen[32];
        size_t count = 0;
        pending[count++] = (xdc_ir_id)q;
        (void)seen;
        for (size_t head = 0; head < count; head++)
            for (size_t u = 0; u < g->node_count; u++) {
                const xdc_ir_node *m = g->nodes + u;
                if (m->block == XDC_IR_NONE || !g->blocks[m->block].reachable) continue;
                for (size_t a = 0; a < m->input_count; a++) {
                    if (xdc_ir_resolve(g, m->inputs[a]) != pending[head]) continue;
                    if (m->op == XDC_IR_BITCAST && m->type.kind == XDC_IR_FLOAT) floating = m->type.bits == bits;
                    else if ((m->op == XDC_IR_INSERT || m->op == XDC_IR_TRUNC || m->op == XDC_IR_COPY || m->op == XDC_IR_PHI || m->op == XDC_IR_SELECT) && count < 32) {
                        bool known = false;
                        for (size_t k = 0; k < count; k++) known = known || pending[k] == u;
                        if (!known) pending[count++] = (xdc_ir_id)u;
                    } else if (m->op != XDC_IR_INSERT && m->op != XDC_IR_TRUNC && m->op != XDC_IR_STORE && m->op != XDC_IR_BITCAST) return 0;
                }
            }
        if (!floating) return 0;
    }
    return bits;
}
/* Explicit SysV stack formals of the function being decompiled, split from
 * its register parameters at entry. */
typedef struct source_stack_formals {
    const xxdecompiler_source_parameter *items[16];
    size_t count;
} source_stack_formals;
static xxdecompiler_status source_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                            const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals);
/* The scalar types an x86-32 function needs when its caller supplies no type
 * graph. Every x86-32 argument is a stack slot and a stack formal is bound by
 * its type's identity, so without a graph no function that takes an argument
 * could be bound at all. The names are the DISPLAY spellings. */
static xxdecompiler_type_graph *source_default_types(unsigned word)
{
    static const struct {
        const char *name;
        unsigned bytes;
        bool is_signed;
    } integers[] = {{"int1", 1, true}, {"uint1", 1, false}, {"int2", 2, true}, {"uint2", 2, false}, {"int4", 4, true}, {"uint4", 4, false}, {"int8", 8, true}, {"uint8", 8, false}};
    static const struct {
        const char *name;
        unsigned bytes;
        xxdecompiler_float_format format;
    } floats[] = {{"float4", 4, XXDECOMPILER_FLOAT_BINARY32}, {"float8", 8, XXDECOMPILER_FLOAT_BINARY64}};
    xxdecompiler_type_target target = {word, word, true, 1048576, 16};
    xxdecompiler_type_graph *graph = xxdecompiler_types_create(&target, 32, 32);
    bool ok = graph != NULL;
    for (size_t i = 0; ok && i < sizeof(integers) / sizeof(integers[0]); i++) {
        xxdecompiler_type_scalar scalar = {XXDECOMPILER_TYPE_NODE_INTEGER, integers[i].bytes * 8, integers[i].is_signed, integers[i].bytes, integers[i].bytes, XXDECOMPILER_FLOAT_NONE};
        ok = xxdecompiler_types_add_scalar(graph, integers[i].name, scalar) != XXDECOMPILER_TYPE_REF_NONE;
    }
    for (size_t i = 0; ok && i < 2; i++) {
        xxdecompiler_type_scalar scalar = {XXDECOMPILER_TYPE_NODE_FLOAT, floats[i].bytes * 8, false, floats[i].bytes, floats[i].bytes < word ? floats[i].bytes : word, floats[i].format};
        ok = xxdecompiler_types_add_scalar(graph, floats[i].name, scalar) != XXDECOMPILER_TYPE_REF_NONE;
    }
    if (ok) ok = xxdecompiler_types_finalize(graph, 4096);
    if (ok) return graph;
    xxdecompiler_types_free(graph);
    return NULL;
}
#if XXDECOMPILER_ENABLE_X86
/* GCC's -fstack-protector: the prologue copies the guard into a frame slot;
 * before each return the slot is compared with the guard, and a difference
 * calls the function that ends the program. Like the /GS cookie, the check
 * is the compiler's, not the program's, and is left out. */
typedef struct source_guard_check {
    size_t start, compared; /* MOV r,[slot]; SUB r,[guard], */
    size_t jump, branch;    /* perhaps one more instruction, JNE failed: */
    size_t call;
    unsigned slot_base;
    uint64_t slot, guard, failed;
    bool indirect;
} source_guard_check;
static void source_guard_operand(const cdisasm_instruction *d, const cdisasm_opcode *o, uint64_t *guard, bool *indirect)
{
    const bool rip = o->base_reg == CDISASM_X86_REG_RIP;
    *guard = o->imm + (rip ? d->address + d->opcode_size : 0);
    *indirect = o->base_reg && !rip;
}
static bool source_frame_slot(const cdisasm_opcode *o)
{
    return o->type == CDISASM_OPERAND_MEMORY && !o->index_reg &&
           (o->base_reg == CDISASM_X86_REG_ESP || o->base_reg == CDISASM_X86_REG_RSP || o->base_reg == CDISASM_X86_REG_EBP || o->base_reg == CDISASM_X86_REG_RBP);
}
static bool source_guard_check_at(const xdc_x86_image *image, size_t at, source_guard_check *out)
{
    const uint8_t *c = image->code;
    size_t size;
    int64_t away;
    if (at + 2 <= image->size && c[at] == 0x75) size = 2, away = (int8_t)c[at + 1];
    else if (at + 6 <= image->size && c[at] == 0x0f && c[at + 1] == 0x85)
        size = 6, away = (int32_t)((uint32_t)c[at + 2] | (uint32_t)c[at + 3] << 8 | (uint32_t)c[at + 4] << 16 | (uint32_t)c[at + 5] << 24);
    else return false;
    const int64_t block = (int64_t)(at + size) + away;
    if (block < 0 || (uint64_t)block + 5 > image->size || c[block] != 0xe8) return false;
    cdisasm_instruction sub, load, between;
    const size_t jump = at;
    /* The scheduler may put an instruction that leaves the flags alone here. */
    for (size_t gap = 0; gap <= 8 && gap < jump; gap++) {
    if (gap && (xdc_x86_decode_at(image, image->address + jump - gap, &between) != gap ||
                (between.name_id != CDISASM_X86_NAME_MOV && between.name_id != CDISASM_X86_NAME_LEA && between.name_id != CDISASM_X86_NAME_BSWAP && between.name_id != CDISASM_X86_NAME_NOT &&
                 between.name_id != CDISASM_X86_NAME_MOVZX && between.name_id != CDISASM_X86_NAME_MOVSX && between.name_id != CDISASM_X86_NAME_MOVSXD)))
        continue;
    at = jump - gap;
    for (size_t n = 2; n <= 8 && n <= at; n++) {
        if (xdc_x86_decode_at(image, image->address + at - n, &sub) != n || sub.name_id != CDISASM_X86_NAME_SUB || sub.operand_count != 2 ||
            sub.opcode[0].type != CDISASM_OPERAND_REGISTER || sub.opcode[1].type != CDISASM_OPERAND_MEMORY || sub.opcode[1].index_reg || source_frame_slot(sub.opcode + 1))
            continue;
        for (size_t m = 3; m <= 8 && m + n <= at; m++) {
            if (xdc_x86_decode_at(image, image->address + at - n - m, &load) != m || load.name_id != CDISASM_X86_NAME_MOV || load.operand_count != 2 ||
                load.opcode[0].type != CDISASM_OPERAND_REGISTER || load.opcode[0].reg != sub.opcode[0].reg || !source_frame_slot(load.opcode + 1))
                continue;
            const uint8_t *call = c + block;
            const uint32_t to = (uint32_t)call[1] | (uint32_t)call[2] << 8 | (uint32_t)call[3] << 16 | (uint32_t)call[4] << 24;
            out->failed = image->address + (uint64_t)block + 5 + (uint64_t)(int64_t)(int32_t)to;
            out->start = at - n - m;
            out->compared = at;
            out->jump = jump;
            out->branch = jump + size;
            out->call = (size_t)block;
            out->slot_base = (unsigned)load.opcode[1].base_reg;
            out->slot = load.opcode[1].imm;
            source_guard_operand(&sub, sub.opcode + 1, &out->guard, &out->indirect);
            if (image->mode == 32) out->guard = (uint32_t)out->guard;
            return true;
        }
    }
    }
    return false;
}
/* Clang compares the Microsoft cookie itself and calls the check only on a
 * difference: CMP r,r; JNE failed; ... failed: MOV; XOR; CALL check. */
static size_t source_cookie_jump_at(const xdc_x86_image *image, size_t at, uint64_t check)
{
    const uint8_t *c = image->code;
    size_t size;
    int64_t away;
    cdisasm_instruction d;
    if (at + 2 <= image->size && c[at] == 0x75) size = 2, away = (int8_t)c[at + 1];
    else if (at + 6 <= image->size && c[at] == 0x0f && c[at + 1] == 0x85)
        size = 6, away = (int32_t)((uint32_t)c[at + 2] | (uint32_t)c[at + 3] << 8 | (uint32_t)c[at + 4] << 16 | (uint32_t)c[at + 5] << 24);
    else return 0;
    uint64_t block = (uint64_t)((int64_t)(at + size) + away);
    if (block >= image->size) return 0;
    bool compared = false;
    for (size_t n = 2; n <= 7 && n <= at && !compared; n++)
        compared = xdc_x86_decode_at(image, image->address + at - n, &d) == n && (d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_SUB) && d.operand_count == 2 &&
                   d.opcode[0].type == CDISASM_OPERAND_REGISTER && (d.opcode[1].type == CDISASM_OPERAND_REGISTER || (d.opcode[1].type == CDISASM_OPERAND_MEMORY && !source_frame_slot(d.opcode + 1)));
    for (unsigned steps = 0; compared && steps < 3 && block + 5 <= image->size; steps++) {
        if (c[block] == 0xe8) {
            const uint32_t to = (uint32_t)c[block + 1] | (uint32_t)c[block + 2] << 8 | (uint32_t)c[block + 3] << 16 | (uint32_t)c[block + 4] << 24;
            const uint64_t target = image->address + block + 5 + (uint64_t)(int64_t)(int32_t)to;
            return (image->mode == 32 ? (uint32_t)target : target) == check ? size : 0;
        }
        const uint32_t n = xdc_x86_decode_at(image, image->address + block, &d);
        if (!n || (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_XOR)) return 0;
        block += n;
    }
    return 0;
}
static uint8_t *source_without_cookie_jumps(const xxdecompiler_source_function *f, const xdc_x86_image *image, bool *memory)
{
    uint64_t variable, check;
    uint8_t *copy = NULL;
    if (!xdc_x86_cookie(image, f->address, &variable, &check)) {
        *memory = false;
        return NULL;
    }
    for (size_t i = 0; check && i < f->image_size; i++) {
        if (f->image_code[i] != 0x75 && f->image_code[i] != 0x0f) continue;
        const size_t size = source_cookie_jump_at(image, i, check);
        if (!size) continue;
        if (!copy) {
            copy = (uint8_t *)malloc(f->image_size);
            if (!copy) {
                *memory = false;
                return NULL;
            }
            memcpy(copy, f->image_code, f->image_size);
        }
        memset(copy + i, 0x90, size);
    }
    return copy;
}
/* The bytes without the checks, or NULL when the body has no proven one. */
static uint8_t *source_without_guard(const xxdecompiler_source_function *f, bool *memory)
{
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, false};
    const size_t entry = (size_t)(f->address - f->image_address);
    source_guard_check check;
    cdisasm_instruction d, next;
    uint64_t failed = 0, at = f->address;
    size_t store = 0, store_size = 0;
    *memory = true;
    if (source_eax_free(f)) {
        uint8_t *plain = source_without_cookie_jumps(f, &image, memory);
        if (plain || !*memory) return plain;
    }
    for (size_t i = entry; !store_size && i < entry + f->code_size; i++) {
        if (!source_guard_check_at(&image, i, &check)) continue;
        at = f->address;
        for (unsigned steps = 0; steps < 48 && !store_size; steps++) {
            uint32_t n = xdc_x86_decode_at(&image, at, &d);
            if (!n || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_CALL) break;
            at += n;
            /* MOV EAX,[address] has a form of its own. */
            const uint8_t *bytes = f->image_code + (size_t)(d.address - f->image_address);
            const bool absolute = image.mode == 32 && n == 5 && bytes[0] == 0xa1;
            if (d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER ||
                (!absolute && (d.opcode[1].type != CDISASM_OPERAND_MEMORY || d.opcode[1].index_reg)))
                continue;
            uint64_t guard, after = at;
            bool indirect;
            source_guard_operand(&d, d.opcode + 1, &guard, &indirect);
            if (absolute) guard = (uint32_t)bytes[1] | (uint32_t)bytes[2] << 8 | (uint32_t)bytes[3] << 16 | (uint32_t)bytes[4] << 24, indirect = false;
            else if (image.mode == 32) guard = (uint32_t)guard;
            if (guard != check.guard || indirect != check.indirect) continue;
            for (unsigned k = 0; k < 4; k++) {
                n = xdc_x86_decode_at(&image, after, &next);
                if (!n) break;
                if (next.name_id == CDISASM_X86_NAME_MOV && next.operand_count == 2 && source_frame_slot(next.opcode) && next.opcode[1].type == CDISASM_OPERAND_REGISTER &&
                    next.opcode[1].reg == d.opcode[0].reg && (unsigned)next.opcode[0].base_reg == check.slot_base && next.opcode[0].imm == check.slot) {
                    store = (size_t)(after - f->image_address);
                    store_size = n;
                    failed = check.failed;
                    break;
                }
                if (next.operand_count && next.opcode[0].type == CDISASM_OPERAND_REGISTER && next.opcode[0].reg == d.opcode[0].reg) break;
                after += n;
            }
        }
    }
    if (!store_size) return NULL;
    uint8_t *copy = (uint8_t *)malloc(f->image_size);
    if (!copy) {
        *memory = false;
        return NULL;
    }
    memcpy(copy, f->image_code, f->image_size);
    memset(copy + store, 0x90, store_size);
    /* The callees' checks call the same function. */
    for (size_t i = 0; i < f->image_size; i++)
        if ((f->image_code[i] == 0x75 || f->image_code[i] == 0x0f) && source_guard_check_at(&image, i, &check) && check.failed == failed) {
            memset(copy + check.start, 0x90, check.compared - check.start);
            memset(copy + check.jump, 0x90, check.branch - check.jump);
            memcpy(copy + check.call, "\x0f\x0b\x90\x90\x90", 5); /* UD2: nothing comes here now. */
        }
    return copy;
}
#endif
static xxdecompiler_status source_decompile_entry(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
#if XXDECOMPILER_ENABLE_X86
    xxdecompiler_source_function past;
    if (f && f->msvc_c && f->code && f->image_code && f->abi >= XXDECOMPILER_SOURCE_ABI_X86_CDECL && f->address >= f->image_address) {
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->mode == XXDECOMPILER_X86_32 ? 32u : 64u};
        const unsigned check = f->mode == XXDECOMPILER_X86_32 ? xdc_x86_stack_check(&image, f->address) : 0;
        if (check && check < f->code_size) {
            /* The body starts after Watcom's stack check. */
            past = *f;
            past.code += check;
            if (past.code_valid) past.code_valid += check;
            past.code_size -= check;
            past.address += check;
            f = &past;
        }
    }
#endif
    /* So is an x64 argument past the registers. */
    bool stacked = f && f->msvc_c && f->family == XXDECOMPILER_FAMILY_X86;
    const bool arm32_c = f && f->msvc_c && f->image_code && f->family == XXDECOMPILER_FAMILY_ARM && f->mode != XXDECOMPILER_ARM_64;
    for (size_t i = 0; f && f->msvc_c && f->mode == XXDECOMPILER_X86_64 && f->parameters && i < f->parameter_count; i++)
        stacked = stacked || (f->parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_STACK0 && f->parameters[i].register_index <= XXDECOMPILER_SOURCE_X64_STACK15);
    const bool a64 = f && f->msvc_c && f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64;
    const bool risc = XXDECOMPILER_ENABLE_ARM && f && xdc_risc_target_of(f->family, f->mode);
    if (f && r && !f->types && (a64 || arm32_c || risc || (f->family == XXDECOMPILER_FAMILY_X86 && (f->mode == XXDECOMPILER_X86_32 || f->mode == XXDECOMPILER_X86_16 || stacked)))) {
        xxdecompiler_type_graph *graph = source_default_types(risc ? xdc_risc_bits(f->family, f->mode) / 8 : a64 ? 8 : arm32_c ? 4 : f->mode == XXDECOMPILER_X86_16 ? 2 : f->mode == XXDECOMPILER_X86_32 ? 4 : 8);
        if (!graph) {
            memset(r, 0, sizeof(*r));
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "scalar type graph");
        }
        xxdecompiler_source_function typed = *f;
        typed.types = graph;
        xxdecompiler_status status = xdc_decompile_source_function(&typed, options, r);
        xxdecompiler_types_free(graph);
        return status;
    }
    /* An explicit output syntax selects the dialect (PSEUDO_C also the
     * standard type spellings); CPU_STATE belongs to xxdecompiler_method. */
    xxdecompiler_source_function selected;
    if (f && options && options->syntax != XXDECOMPILER_SYNTAX_DEFAULT) {
        if (options->syntax == XXDECOMPILER_SYNTAX_CPU_STATE || options->syntax > XXDECOMPILER_SYNTAX_RAW_PCODE) {
            if (r) memset(r, 0, sizeof(*r));
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "the source API renders the C, GHIDRA, PSEUDO_C and RAW_PCODE syntaxes");
        }
        selected = *f;
        selected.dialect = options->syntax == XXDECOMPILER_SYNTAX_C ? XXDECOMPILER_SOURCE_EXECUTABLE : XXDECOMPILER_SOURCE_DISPLAY;
        if (options->syntax == XXDECOMPILER_SYNTAX_RAW_PCODE) selected.raw_pcode = true;
        f = &selected;
    }
    source_stack_formals stack_formals = {{0}, 0};
    size_t registers = 0;
    for (size_t i = 0; f && f->parameters && i < f->parameter_count; i++)
        if (f->parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_STACK0 && f->parameters[i].register_index <= XXDECOMPILER_SOURCE_X64_STACK15) {
            if (stack_formals.count == 16) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
            stack_formals.items[stack_formals.count++] = f->parameters + i;
        } else registers++;
    if (!stack_formals.count) return source_decompile(f, options, r, NULL, 0, &stack_formals);
    if (r) memset(r, 0, sizeof(*r));
    if (arm32_c || (f->family == XXDECOMPILER_FAMILY_X86 && (f->mode == XXDECOMPILER_X86_32 || f->mode == XXDECOMPILER_X86_16))) {
        /* x86-32 cdecl: every formal is a 4-byte-slot argument, contiguous from slot 0. Real mode: 2-byte slots. */
        const xdc_type_graph *types = f->types ? xdc_type_graph_from_public(f->types) : NULL;
        const unsigned slot_bytes = !arm32_c && f->mode == XXDECOMPILER_X86_16 ? 2 : 4; /* Thumb mode is 16 too. */
        unsigned next_slot = 0;
        const bool fast = arm32_c || (f->msvc_c && f->abi >= XXDECOMPILER_SOURCE_ABI_X86_STDCALL && f->abi <= XXDECOMPILER_SOURCE_ABI_X86_WATCOM);
        if ((registers && !fast) || registers > 8 || f->infer_signature || f->infer_return_type || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "x86-32 arguments are explicit DISPLAY stack slots");
        for (size_t k = 0; k < stack_formals.count; k++) {
            xdc_type_id t = source_formal_type(stack_formals.items[k], types, slot_bytes * 8);
            const xdc_type_node *n = t != XDC_TYPE_NONE ? xdc_type_get(types, t) : NULL;
            unsigned slot = stack_formals.items[k]->register_index - XXDECOMPILER_SOURCE_X64_STACK0;
            if (!n || !n->sized || !n->size || slot != next_slot || !source_name(stack_formals.items[k]->name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
            next_slot = slot + (unsigned)((n->size + slot_bytes - 1) / slot_bytes);
            if (next_slot > 16) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
        }
        xxdecompiler_source_function own = *f;
        /* The register arguments of __fastcall and __vectorcall come first. */
        xxdecompiler_source_parameter leading[8];
        size_t count = 0;
        for (size_t i = 0; registers && i < f->parameter_count; i++)
            if (f->parameters[i].register_index < XXDECOMPILER_SOURCE_X64_STACK0 || f->parameters[i].register_index > XXDECOMPILER_SOURCE_X64_STACK15)
                leading[count++] = f->parameters[i];
        own.parameters = count ? leading : NULL;
        own.parameter_count = count;
        return source_decompile(&own, options, r, NULL, 0, &stack_formals);
    }
    /* Stack slots follow every integer argument register, contiguously. */
    static const unsigned sysv_integer[6] = {7, 6, 2, 1, 8, 9};
    unsigned integers = 0;
    for (size_t i = 0; i < f->parameter_count; i++)
        for (unsigned k = 0; k < 6; k++)
            if (f->parameters[i].register_index == sysv_integer[k]) integers |= 1u << k;
    /* Microsoft x64: stack formals follow the four register positions. */
    bool windows = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    size_t first_slot = windows ? 4 : 0;
    /* SysV memory-class formals (x87 extended values, records) are always in
     * memory, 16-byte aligned when their type is, wherever the registers stand;
     * integer and pointer formals use the stack only after all six registers. */
    const xdc_type_graph *types = f->types ? xdc_type_graph_from_public(f->types) : NULL;
    bool memory_class_only = !windows;
    unsigned next_slot = (unsigned)first_slot;
    for (size_t k = 0; k < stack_formals.count; k++) {
        xdc_type_id t = source_formal_type(stack_formals.items[k], types, 64);
        const xdc_type_node *n = t != XDC_TYPE_NONE ? xdc_type_get(types, t) : NULL;
        bool memory = !windows && n && n->sized && n->size &&
                      ((n->kind == XDC_TYPE_FLOAT && n->float_format == XDC_FLOAT_X87_80) || n->kind == XDC_TYPE_STRUCT || n->kind == XDC_TYPE_UNION);
        if (!memory) memory_class_only = false;
        unsigned slot = stack_formals.items[k]->register_index - XXDECOMPILER_SOURCE_X64_STACK0;
        unsigned expected = next_slot;
        if (memory && n->alignment >= 16 && (expected & 1)) expected++;
        if (slot != expected || !source_name(stack_formals.items[k]->name))
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
        next_slot = slot + (memory ? (unsigned)((n->size + 7) / 8) : 1);
        if (next_slot > 16) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
    }
    bool after_registers = windows ? registers == 4 : (integers == 0x3f || memory_class_only);
    if (f->family != XXDECOMPILER_FAMILY_X86 || (f->abi != XXDECOMPILER_SOURCE_ABI_X64_SYSV && !windows) || f->dialect != XXDECOMPILER_SOURCE_DISPLAY ||
        f->infer_signature || f->infer_return_type || !after_registers)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi",
                            "stack parameters require an explicit DISPLAY signature after all argument registers");
    xxdecompiler_source_parameter filtered[31];
    size_t count = 0;
    for (size_t i = 0; i < f->parameter_count && count < 31; i++)
        if (f->parameters[i].register_index < XXDECOMPILER_SOURCE_X64_STACK0 || f->parameters[i].register_index > XXDECOMPILER_SOURCE_X64_STACK15)
            filtered[count++] = f->parameters[i];
    xxdecompiler_source_function own = *f;
    own.parameters = filtered;
    own.parameter_count = count;
    return source_decompile(&own, options, r, NULL, 0, &stack_formals);
}
xxdecompiler_status xdc_decompile_source_function(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result)
{
#if XXDECOMPILER_ENABLE_X86
    if (function && (function->family == XXDECOMPILER_FAMILY_M68K || function->family == XXDECOMPILER_FAMILY_Z80)) return xdc_source_machine_decompile(function, options, result);
    if (function && (function->family == XXDECOMPILER_FAMILY_AVR || function->family == XXDECOMPILER_FAMILY_MOS65XX || function->family == XXDECOMPILER_FAMILY_MCS51)) return xdc_source_small8_decompile(function, options, result);
    if (function && result && function->msvc_c && function->family == XXDECOMPILER_FAMILY_X86 && (function->mode == XXDECOMPILER_X86_32 || function->mode == XXDECOMPILER_X86_64) &&
        function->image_code && function->code && function->address >= function->image_address && function->address - function->image_address < function->image_size &&
        function->code_size <= function->image_size - (size_t)(function->address - function->image_address) &&
        !memcmp(function->code, function->image_code + (size_t)(function->address - function->image_address), function->code_size)) {
        bool memory;
        uint8_t *copy = source_without_guard(function, &memory);
        if (!memory) {
            memset(result, 0, sizeof(*result));
            return source_error(result, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "stack protector copy");
        }
        if (copy) {
            xxdecompiler_source_function plain = *function;
            plain.image_code = copy;
            plain.code = copy + (size_t)(function->address - function->image_address);
            const xxdecompiler_status status = source_decompile_entry(&plain, options, result);
            free(copy);
            return status;
        }
    }
#endif
    return source_decompile_entry(function, options, result);
}
static xxdecompiler_status source_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                            const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    if (!f) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor");
    bool x64 = f->family == XXDECOMPILER_FAMILY_X86;
    bool windows = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    /* The shared x86 lifter also serves 32-bit protected mode (x86_32). */
    /* And real mode (x86_16), which is x86_32 here with words of 16 bits. */
    const bool x86_16 = x64 && f->mode == XXDECOMPILER_X86_16;
    const unsigned narrow_slot = x86_16 ? 2 : 4;
    bool x86_32 = x64 && (f->mode == XXDECOMPILER_X86_32 || x86_16);
    bool x86_abi = f->abi == XXDECOMPILER_SOURCE_ABI_X86_CDECL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC ||
                   (f->msvc_c && f->abi >= XXDECOMPILER_SOURCE_ABI_X86_STDCALL && f->abi <= XXDECOMPILER_SOURCE_ABI_X86_WATCOM);
    /* RISC-V and MIPS travel the ARM64 path with registers of their own. */
    const xdc_risc_target *risc = XXDECOMPILER_ENABLE_ARM ? xdc_risc_target_of(f->family, f->mode) : NULL;
    if (!x64 && f->family != XXDECOMPILER_FAMILY_ARM && !risc) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "source architecture backend");
    if (risc && (!f->msvc_c || !f->image_code)) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "RISC-V and MIPS code requires a C mode and its image");
    if (x64 && f->mode != XXDECOMPILER_X86_64 && !x86_32)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "shared x86 source requires 64-bit or 32-bit mode");
    if (x86_32 != x86_abi || (x86_32 && f->dialect != XXDECOMPILER_SOURCE_DISPLAY))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi",
                            "x86-32 source requires an x86-32 ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!x64 && !risc && f->mode != XXDECOMPILER_ARM_THUMB && f->mode != XXDECOMPILER_ARM_32 && f->mode != XXDECOMPILER_ARM_64)
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "explicit ARM instruction mode");
    xxdecompiler_options limits = xdc_options(options);
    if (limits.max_instructions > 1000000 || limits.max_blocks > 65536 || limits.max_output_bytes > 256u * 1024u * 1024u)
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "resource-limit", "invalid resource limits");
#if XXDECOMPILER_ENABLE_X86 || XXDECOMPILER_ENABLE_ARM
    {
        bool infer = f->infer_unknown_callees;
        for (size_t i = 0; f->callees && i < f->callee_count && i <= 64; i++)
            if (f->callees[i].infer_prototype) infer = true;
        if (infer) {
            /* Callee inference re-enters with the complete parameter list. */
            if (!stack_formals || !stack_formals->count) return source_inferred_callees(f, options, r);
            xxdecompiler_source_parameter all[31];
            size_t count = 0;
            for (size_t i = 0; i < f->parameter_count && count < 31; i++) all[count++] = f->parameters[i];
            for (size_t k = 0; k < stack_formals->count && count < 31; k++) all[count++] = *stack_formals->items[k];
            xxdecompiler_source_function complete = *f;
            complete.parameters = all;
            complete.parameter_count = count;
            return source_inferred_callees(&complete, options, r);
        }
    }
#endif
#if !XXDECOMPILER_ENABLE_ARM && !XXDECOMPILER_ENABLE_X86
    return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "source backends are disabled");
#else
    if ((x64 && !XXDECOMPILER_ENABLE_X86) || (!x64 && !XXDECOMPILER_ENABLE_ARM))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "requested source backend is disabled");
    unsigned width = risc ? xdc_risc_bits(f->family, f->mode) : x86_16 ? 16 : (x64 && !x86_32) || (!x64 && f->mode == XXDECOMPILER_ARM_64) ? 64 : 32;
    const bool a64_path = !x64 && (width == 64 || risc);
    const unsigned region_width = x86_16 ? 32 : width; /* Real mode names no immutable region. */
    if (x86_16 && (f->readonly_count || f->table_count || !f->msvc_c || !f->image_code))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "real-mode source requires a C compiler mode, its image and no immutable regions");
    const xdc_type_graph *types = f->types ? xdc_type_graph_from_public(f->types) : NULL;
    if (f->types && (!types || types->target.pointer_bytes != width / 8 || !types->target.little_endian))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "source type graph target mismatch or incomplete graph");
    const char *region_error;
    if (!xdc_readonly_validate(f->readonly_regions, f->readonly_count, region_width, &region_error))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", region_error);
    if (f->table_count > 64 || (f->table_count && !x64))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "table-only immutable regions require x64 and at most 64 descriptors");
    if (!xdc_readonly_validate(f->table_regions, f->table_count, region_width, &region_error))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", region_error);
    if (!f->code || !f->code_size || f->code_size > 16u * 1024u * 1024u || !source_name(f->name) || f->parameter_count > 31 || (f->parameter_count && !f->parameters) ||
        f->callee_count > 64 || (f->callee_count && !f->callees) || f->global_count > 64 || (f->global_count && (!f->globals || !types)) || f->value_binding_count > 64 ||
        (f->value_binding_count && (!f->value_bindings || !types)) || f->union_facet_count > 64 || (f->union_facet_count && (!f->union_facets || !types)) ||
        f->register_lock_count > 16 || (f->register_lock_count && (!f->register_locks || !types)) || f->value_binding_count + f->register_lock_count > 64 ||
        f->local_count > 64 || (f->local_count && (!f->locals || !types)) || f->redzone_bytes > 128 || (f->redzone_bytes && (!x64 || x86_32)) ||
        (f->abi != XXDECOMPILER_SOURCE_ABI_EXPLICIT && f->abi != XXDECOMPILER_SOURCE_ABI_X64_SYSV && f->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS && !x86_abi) ||
        ((f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV || windows) && !x64) || (windows && (f->redzone_bytes || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)) ||
        f->flow_override_count > 128 || (f->flow_override_count && !f->flow_overrides) ||
        (f->dialect != XXDECOMPILER_SOURCE_EXECUTABLE && f->dialect != XXDECOMPILER_SOURCE_DISPLAY) || (width == 32 && f->address > UINT32_MAX))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid function metadata");
    if (f->label_count > 64 || (f->label_count && (!f->labels || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "labels require DISPLAY and at most 64 descriptors");
    for (size_t i = 0; i < f->label_count; i++) {
        bool valid = source_name(f->labels[i].name);
        for (size_t k = 0; valid && k < i; k++)
            if (f->labels[k].address == f->labels[i].address || !strcmp(f->labels[k].name, f->labels[i].name)) valid = false;
        if (!valid) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid code label");
    }
    if (f->comment_count > 64 || (f->comment_count && (!f->comments || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "comments require DISPLAY and at most 64 descriptors");
    for (size_t i = 0; i < f->comment_count; i++) {
        const char *text = f->comments[i].text;
        size_t length = text ? strlen(text) : 0;
        bool valid = length > 0 && length <= 1024;
        for (size_t k = 0; valid && k < length; k++) {
            unsigned char c = (unsigned char)text[k];
            if (c < 0x20 || c == 0x7f || (c == '*' && text[k + 1] == '/') || (c == '/' && text[k + 1] == '*')) valid = false;
        }
        for (size_t k = 0; valid && k < i; k++)
            if (f->comments[k].address == f->comments[i].address) valid = false;
        if (!valid) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid instruction comment");
    }
    /* Register varnode locks: x64/x86 DISPLAY, integer types, distinct names. */
    if (f->register_lock_count && (!x64 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "named-value", "register locks require x64 or x86 DISPLAY analysis");
    for (size_t i = 0; i < f->register_lock_count; i++) {
        const xxdecompiler_source_register_lock *lock = f->register_locks + i;
        const xdc_type_node *n = lock->type_ref ? xdc_type_get(types, xdc_type_unalias(types, lock->type_ref - 1)) : NULL;
        char *safe = lock->name ? xdc_identifier(lock->name, XXDECOMPILER_C) : NULL;
        bool same = safe && !strcmp(safe, lock->name);
        free(safe);
        if (!n || n->kind != XDC_TYPE_INTEGER || !n->sized || (n->size != 1 && n->size != 2 && n->size != 4 && n->size != 8) || n->size * 8 > width ||
            lock->register_index >= (x86_32 ? 8u : 16u) || lock->register_index == XDC_X64_SP || !same)
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "named-value", "invalid register lock");
        for (size_t j = 0; j < i; j++)
            if (!strcmp(f->register_locks[j].name, lock->name) ||
                (f->register_locks[j].address == lock->address && f->register_locks[j].register_index == lock->register_index))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "named-value", "duplicate register lock");
        for (size_t j = 0; j < f->value_binding_count; j++)
            if (!strcmp(f->value_bindings[j].name, lock->name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "named-value", "duplicate register lock");
    }
    /* Union facets: a write facet (operation output) selecting a field of a
     * union type that some global has exactly; one facet per instruction. */
    if (f->union_facet_count && (!x64 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "union-facet", "union facets require x64 DISPLAY analysis");
    for (size_t i = 0; i < f->union_facet_count; i++) {
        const xxdecompiler_source_union_facet *facet = f->union_facets + i;
        const xdc_type_node *n = facet->type_ref ? xdc_type_get(types, xdc_type_unalias(types, facet->type_ref - 1)) : NULL;
        bool global = false;
        for (size_t k = 0; n && k < f->global_count; k++)
            if (xdc_type_unalias(types, f->globals[k].type_ref - 1) == xdc_type_unalias(types, facet->type_ref - 1)) global = true;
        if (!n || n->kind != XDC_TYPE_UNION || facet->field >= n->field_count || !global || ((facet->hash >> 32) & 31) != 31 || ((facet->hash >> 52) & 15) == 0 ||
            ((facet->hash >> 48) & 15) >= ((facet->hash >> 52) & 15))
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "union-facet", "invalid union facet");
        for (size_t k = 0; k < i; k++)
            if (f->union_facets[k].address == facet->address)
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "union-facet", "duplicate union facet address");
    }
    bool record_values = false;
    for (size_t i = 0; i < f->value_binding_count; i++)
        if (!source_named_scalar_bytes(types, f->value_bindings + i)) record_values = true;
    if (f->value_binding_count && (!x64 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY ||
                                   (record_values && (f->abi != XXDECOMPILER_SOURCE_ABI_X64_SYSV || f->infer_signature || f->infer_return_type))))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "named-value", "named values require explicit SysV x64 DISPLAY analysis");
    for (size_t i = 0; i < f->value_binding_count; i++) {
        const xxdecompiler_source_value_binding *binding = f->value_bindings + i;
        if (!binding->type_ref || (!source_named_scalar_bytes(types, binding) && !xdc_x64_sysv_integer8_result(types, binding->type_ref - 1)) ||
            !source_name(binding->name))
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "named-value", "invalid named value record identity");
        char *safe = xdc_identifier(binding->name, XXDECOMPILER_C);
        bool same = safe && !strcmp(safe, binding->name);
        free(safe);
        if (!same) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "named-value", "unsupported locked value spelling");
        for (size_t j = 0; j < i; j++)
            if (!strcmp(binding->name, f->value_bindings[j].name) || (binding->address == f->value_bindings[j].address && binding->hash == f->value_bindings[j].hash))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "named-value", "duplicate named value identity");
    }
    for (size_t i = 0; i < f->global_count; i++) {
        const xxdecompiler_source_global *global = f->globals + i;
        const xdc_type_node *type = global->type_ref ? xdc_type_get(types, xdc_type_unalias(types, global->type_ref - 1)) : NULL;
        uint64_t mask = xdc_pc_width_mask(width);
        if (!type || !type->sized || !type->size || type->size > 1048576 || global->address > mask || type->size - 1 > mask - global->address ||
            !source_name(global->name))
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid global object binding");
        char *safe = xdc_identifier(global->name, XXDECOMPILER_C);
        bool same = safe && !strcmp(safe, global->name);
        free(safe);
        if (!same || !strcmp(global->name, f->name))
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "global source identity collision or unsupported spelling");
        if (global->function_scope && f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "function-scope static symbols require DISPLAY");
        for (size_t j = 0; j < f->parameter_count; j++)
            if (f->parameters && f->parameters[j].name && !strcmp(global->name, f->parameters[j].name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "global source identity collides with parameter");
        for (size_t j = 0; j < f->callee_count; j++)
            if (f->callees[j].name && !strcmp(global->name, f->callees[j].name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "global source identity collides with callee");
        for (size_t j = 0; j < i; j++) {
            const xxdecompiler_source_global *prior = f->globals + j;
            const xdc_type_node *previous = xdc_type_get(types, xdc_type_unalias(types, prior->type_ref - 1));
            bool overlaps = global->address >= prior->address ? global->address - prior->address < previous->size : prior->address - global->address < type->size;
            if (overlaps || !strcmp(global->name, prior->name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "overlapping or duplicate global object");
        }
    }
    if (!x64 && (width == 32 || risc) && f->flow_override_count)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "flow overrides require the ARM64 or x64 source backend");
    if (x64) {
        /* x64: each override is a direct call or tail jump that then returns. */
        if (f->flow_override_count > 64) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "x64 flow override count exceeds sixty-four");
        for (size_t i = 0; i < f->flow_override_count; i++) {
            if (f->flow_overrides[i].kind != XXDECOMPILER_SOURCE_CALL_RETURN || f->flow_overrides[i].address < f->address ||
                f->flow_overrides[i].address - f->address >= f->code_size)
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "unresolved flow override");
            for (size_t j = 0; j < i; j++)
                if (f->flow_overrides[j].address == f->flow_overrides[i].address)
                    return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "duplicate flow override");
        }
    }
    xdc_ir_type return_type = {0};
    bool hidden_result = false;
    /* 32-bit ARM code of a C compiler. */
    const bool a32_known = f->family == XXDECOMPILER_FAMILY_ARM && width == 32 && f->msvc_c && f->image_code;
    xdc_type_id hidden_type = XDC_TYPE_NONE;
    hidden_result = !x64 && source_hidden_result(types, f->return_type, width, &hidden_type);
    if (hidden_result) {
        if (f->return_type.kind != XXDECOMPILER_TYPE_VOID || f->return_type.is_pointer || f->return_type.pointee_kind != XXDECOMPILER_TYPE_VOID ||
            f->parameter_count >= 31)
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid hidden result contract");
        for (size_t i = 0; i < f->parameter_count; i++)
            if (f->parameters && f->parameters[i].register_index == 8)
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "hidden result register is already bound");
    } else if (x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && f->return_type.type_ref && xdc_x64_sysv_integer8_result(types, f->return_type.type_ref - 1)) {
        if (f->return_type.kind != XXDECOMPILER_TYPE_VOID || f->return_type.is_pointer || f->return_type.pointee_kind != XXDECOMPILER_TYPE_VOID)
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid register aggregate result contract");
        return_type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
    } else if (x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC && f->return_type.type_ref && xdc_x86_msvc_integer8_result(types, f->return_type.type_ref - 1)) {
        if (f->return_type.kind != XXDECOMPILER_TYPE_VOID || f->return_type.is_pointer || f->return_type.pointee_kind != XXDECOMPILER_TYPE_VOID)
            return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid register aggregate result contract");
        return_type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
    } else if (x86_16 && f->msvc_c && source_four_bytes(f->return_type)) {
        return_type = (xdc_ir_type){32, XDC_IR_INTEGER, f->return_type.kind == XXDECOMPILER_TYPE_I4, 0, false}; /* DX:AX. */
    } else if ((x86_32 || a32_known || (risc && width == 32)) && f->msvc_c && source_eight_bytes(f->return_type)) {
        return_type = (xdc_ir_type){64, XDC_IR_INTEGER, f->return_type.kind == XXDECOMPILER_TYPE_I8, 0, false};
    } else if (!source_type(f->return_type, types, width, true, &return_type, r)) return r->status;
    if (x86_32 && return_type.kind == XDC_IR_FLOAT && !f->msvc_c)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "x86-32 floating results are returned in ST0");
    if (return_type.kind == XDC_IR_FLOAT && !x64 && !((a64_path || a32_known) && f->msvc_c))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "floating-point return ABI requires the x64 source backend");
    if (f->infer_signature && (f->parameter_count || return_type.bits || f->return_type.type_ref))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "signature inference requires an empty parameter list and VOID result");
    if (f->infer_return_type && (!x64 || f->infer_signature || return_type.bits || f->return_type.type_ref))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata",
                            "floating return inference requires x64, a VOID placeholder and explicit parameter bindings");
    xdc_ir_type abi_return = return_type;
    /* What this body itself says about its incoming registers and result. */
    xdc_x86_callee_contract own = {0};
    uint64_t cookie_address = 0, cookie_check = 0, cookie_store = 0;
#if XXDECOMPILER_ENABLE_X86
    const bool own_known = f->msvc_c && x64 && f->image_code;
    if (own_known) {
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, x86_16 ? 16u : x86_32 ? 32u : 64u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, source_eax_free(f) || f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->segment_base};
        if (!xdc_x86_callee_scan(&image, f->address, &own) || !xdc_x86_cookie(&image, f->address, &cookie_address, &cookie_check))
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
    }
    /* A variadic body walks its caller's argument area past the parameters it
     * names: no fixed parameter list describes those reads. */
    if (own_known && f->infer_signature && own.frame_address)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
    /* Where the first stack argument is: past the return address, which a far return makes four bytes. */
    const unsigned narrow_first = x86_16 && own.far_return ? 4 : narrow_slot;
    if (x86_16 && own.stack_pop_known && (own.stack_pop & 1))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body's return removes an odd number of bytes: no C calling convention");
    if (x86_16 && own.far_mixed)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body's returns do not state one convention");
    const bool own_xmm = own_known && x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL && own.returns && own.float_bits && f->infer_signature;
    const bool own_x87 = own_known && x86_32 && own.returns && own.x87_result == 1 && f->infer_signature;
    if (own_x87) abi_return = (xdc_ir_type){64, XDC_IR_FLOAT, false, 0, false};
    /* Another processor's body, lifted into the x86-32 graph. */
    if (f->machine && (!x86_32 || !xdc_source_machine_own(f, &own)))
        return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
    if (f->machine && f->infer_signature && own.frame_address)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
#else
    const bool own_x87 = false, own_xmm = false, own_known = false;
#endif
#if XXDECOMPILER_ENABLE_ARM
    const bool a64_known = a64_path && f->msvc_c && f->image_code;
    const xdc_arm64_code a64_image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count};
    if (a64_known) {
        if (risc ? !source_risc_contract(f, f->address, &own) : !xdc_arm64_callee_scan(&a64_image, f->address, &own)) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        if (f->infer_signature && own.frame_address)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
        if (f->infer_signature && own.stack_slots) return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "an argument on the stack");
        if (f->infer_signature && own.gpr_bits[8] && !(risc && risc->pairs)) return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a structure result in memory");
    }
#else
    const bool a64_known = false;
#endif
#if XXDECOMPILER_ENABLE_ARM
    const xdc_arm32_code a32_image = a32_known ? source_a32_code(f) : (xdc_arm32_code){0};
    if (a32_known) {
        if (!xdc_arm32_callee_scan(&a32_image, (uint32_t)f->address, &own)) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        if (f->infer_signature && own.frame_address)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
    }
#endif
    if (abi_return.bits == 1) abi_return.bits = 8;
    source_bindings *bindings = calloc(1, sizeof(*bindings));
    if (!bindings) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "source binding allocation");
    bool ok = source_parameters(f->parameters, f->parameter_count, types, width, false, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, windows,
                                !x64 && !a64_path ? bindings->a32.parameters : NULL, a64_path ? bindings->a64.parameters + (hidden_result ? 1 : 0) : NULL,
                                x64 ? bindings->x64.parameters : NULL, r);
    char hidden_name[64] = "rethidden";
    if (ok && hidden_result) {
        for (unsigned suffix = 0; suffix <= f->parameter_count; suffix++) {
            bool used = false;
            for (size_t i = 0; i < f->parameter_count; i++)
                if (!strcmp(f->parameters[i].name, hidden_name)) used = true;
            if (!used) break;
            snprintf(hidden_name, sizeof(hidden_name), "rethidden_%u", suffix + 1);
        }
        bindings->a64.parameters[0] = (xdc_arm64_parameter){8, {64, XDC_IR_POINTER, false, 0, false}, hidden_name};
    }
    size_t parameter_count = f->infer_return_type ? 0 : f->parameter_count + (hidden_result ? 1 : 0);
    xdc_summary summaries[64] = {0};
    for (size_t i = 0; ok && i < f->callee_count; i++) {
        const xxdecompiler_source_callee *c = f->callees + i;
        xdc_ir_type result_type = {0};
        xdc_type_id aggregate = 0;
        bool indirect = !x64 && source_hidden_result(types, c->return_type, width, &aggregate);
        bool integer8 = x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && c->return_type.type_ref && xdc_x64_sysv_integer8_result(types, c->return_type.type_ref - 1);
        uint64_t allowed = x64 ? UINT64_C(0xffef) : a64_path ? UINT64_C(0x7fffffff) : UINT64_C(0x5fff);
        if (!source_name(c->name) || (width == 32 && c->address > UINT32_MAX) || (c->clobbered_registers & ~allowed) || (c->memory_effects & ~15u) ||
            c->code_size > 16u * 1024u * 1024u || ((c->code != NULL) != (c->code_size != 0)) || (c->code_valid && !c->code) ||
            (c->code_size && (c->address > xdc_pc_width_mask(width) || c->code_size - 1 > xdc_pc_width_mask(width) - c->address))) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid callee contract");
            ok = false;
            break;
        }
        for (size_t j = 0; j < i; j++)
            if (c->address != f->callees[j].address && !strcmp(c->name, f->callees[j].name)) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "distinct callees share a source identity");
                ok = false;
                break;
            }
        if (!ok) break;
        if (c->dispatch_register &&
            (!x64 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY || c->dispatch_register > (x86_32 ? 8u : 16u) || c->dispatch_register - 1 == XDC_X64_SP)) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "call fixups require x64 or x86 DISPLAY and a GPR");
            ok = false;
            break;
        }
        if (c->return_stack_offset && (!x64 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "stack-returning callees require x64 DISPLAY");
            ok = false;
            break;
        }
        if (c->inline_body && (!x64 || !c->code_size || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "inline callees require an x64 DISPLAY body");
            ok = false;
            break;
        }
        if (x64 && c->code_size && !c->inline_body) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "callee-body", "x64 callee body summaries are not implemented");
            ok = false;
            break;
        }
        if (indirect && (c->parameter_count >= 31 || c->does_not_return || c->return_type.kind || c->return_type.is_pointer || c->return_type.pointee_kind ||
                         !(c->memory_effects & (XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN)))) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid indirect callee result contract");
            ok = false;
            break;
        }
        if (integer8) {
            if (c->return_type.kind != XXDECOMPILER_TYPE_VOID || c->return_type.is_pointer || c->return_type.pointee_kind != XXDECOMPILER_TYPE_VOID ||
                c->does_not_return) {
                source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid register aggregate result contract");
                ok = false;
                break;
            }
            result_type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
        }
        const bool eight = (x86_32 || a32_known || (risc && width == 32)) && f->msvc_c && (x86_16 ? source_four_bytes(c->return_type) : source_eight_bytes(c->return_type));
        if (eight) result_type = (xdc_ir_type){x86_16 ? 32 : 64, XDC_IR_INTEGER, false, 0, false};
        if ((!indirect && !integer8 && !eight && !source_type(c->return_type, types, width, true, &result_type, r)) ||
            !source_parameters(c->parameters, c->parameter_count, types, width, true, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, windows,
                               !x64 && !a64_path ? bindings->a32.call_parameters[i] : NULL,
                               a64_path ? bindings->a64.call_parameters[i] + (indirect ? 1 : 0) : NULL, x64 ? bindings->x64.call_parameters[i] : NULL, r)) {
            ok = false;
            break;
        }
        if (result_type.kind == XDC_IR_FLOAT && !x64 && !((a64_path || a32_known) && f->msvc_c)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "floating-point callee return ABI requires the x64 source backend");
            ok = false;
            break;
        }
        if (indirect) {
            for (size_t j = 0; j < c->parameter_count; j++)
                if (c->parameters[j].register_index == 8) {
                    source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "indirect callee result register is already bound");
                    ok = false;
                    break;
                }
            if (!ok) break;
            bindings->a64.call_parameters[i][0] = (xdc_arm64_parameter){8, {64, XDC_IR_POINTER, false, 0, false}, "rethidden"};
        }
        if (c->variadic && !x64) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "variadic callees require the x64 source backend");
            ok = false;
            break;
        }
        if (x64)
            bindings->x64.callees[i] = (xdc_x64_callee){c->address,
                                                        c->name,
                                                        bindings->x64.call_parameters[i],
                                                        c->parameter_count,
                                                        result_type,
                                                        (uint32_t)c->clobbered_registers,
                                                        c->memory_effects,
                                                        c->does_not_return,
                                                        c->variadic,
                                                        c->inline_body ? c->code : NULL,
                                                        c->inline_body ? c->code_valid : NULL,
                                                        c->inline_body ? c->code_size : 0,
                                                        c->return_stack_offset,
                                                        c->dispatch_register,
                                                        c->stack_pop,
                                                        c->preserved_xmm,
                                                        c->runtime_helper,
                                                        c->xmm_result};
        else if (a64_path)
            bindings->a64.callees[i] = (xdc_arm64_callee){c->address,
                                                          c->name,
                                                          bindings->a64.call_parameters[i],
                                                          c->parameter_count + (indirect ? 1 : 0),
                                                          result_type,
                                                          (uint32_t)c->clobbered_registers,
                                                          c->memory_effects,
                                                          c->does_not_return,
                                                          NULL,
                                                          c->preserved_xmm};
        else if (a32_known) {
            const uint32_t untouched = c->preserved_xmm;
            bindings->a32.c_callees[i] = (xdc_arm32c_callee){(uint32_t)c->address, c->name, bindings->a32.call_parameters[i], c->parameter_count, result_type, (uint16_t)c->clobbered_registers,
                                                             c->memory_effects, c->does_not_return, untouched};
        } else
            bindings->a32.callees[i] = (xdc_arm32_callee){(uint32_t)c->address, c->name,           bindings->a32.call_parameters[i],
                                                          c->parameter_count,   result_type,       (uint16_t)c->clobbered_registers,
                                                          c->memory_effects,    c->does_not_return};
#if XXDECOMPILER_ENABLE_ARM
        if (indirect && c->code) {
            if ((c->memory_effects & XXDECOMPILER_SOURCE_MEMORY_VOLATILE) ||
                !source_body_summary(f, c, bindings->a64.callees + i, xdc_type_get(types, xdc_type_unalias(types, aggregate))->size, &limits, summaries + i)) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "callee-body", "supplied aggregate callee body has no checked summary");
                ok = false;
                break;
            }
            bindings->a64.callees[i].summary = summaries + i;
        }
#endif
    }
    if (ok && (f->dest_override_count > 64 || (f->dest_override_count && (!f->dest_overrides || !x64 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)))) {
        source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "destination overrides require x64 or x86 DISPLAY");
        ok = false;
    }
    for (size_t i = 0; ok && i < f->dest_override_count; i++) {
        const xxdecompiler_source_dest_override *o = f->dest_overrides + i;
        if (o->address < f->address || o->address - f->address >= f->code_size ||
            (o->kind != XXDECOMPILER_SOURCE_DEST_CALL_CALL && o->kind != XXDECOMPILER_SOURCE_DEST_CALLOTHER_CALL &&
             o->kind != XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH)) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid destination override");
            ok = false;
            break;
        }
        bindings->x64.dest[i] = (xdc_x64_dest_override){o->address, o->target, (xdc_x64_dest_kind)o->kind};
    }
    /* Indirect-site prototypes: callee placement, the ABI's volatile registers. */
    bool a64_backend = a64_path;
    if (ok && (f->indirect_call_count > 64 || (f->indirect_call_count && (!f->indirect_calls || !(x64 || a64_backend || a32_known) || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)))) {
        source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "indirect call prototypes require x64, x86 or AArch64 DISPLAY");
        ok = false;
    }
    for (size_t i = 0; ok && i < f->indirect_call_count; i++) {
        const xxdecompiler_source_indirect_call *c = f->indirect_calls + i;
        xdc_ir_type result_type = {0};
        if (c->address < f->address || c->address - f->address >= f->code_size || (c->parameter_count && !c->parameters)) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid indirect call prototype");
            ok = false;
            break;
        }
        if (!source_type(c->return_type, types, width, true, &result_type, r)) {
            ok = false;
            break;
        }
        if (a64_backend) {
            if (!source_parameters(c->parameters, c->parameter_count, types, width, true, false, false, NULL, bindings->a64.indirect_parameters[i], NULL, r)) {
                ok = false;
                break;
            }
            /* AAPCS64 caller-saved: X0..X18 and X30. */
            bindings->a64.indirect[i] = (xdc_arm64_callee){c->address,
                                                           NULL,
                                                           bindings->a64.indirect_parameters[i],
                                                           c->parameter_count,
                                                           result_type,
                                                           risc ? risc->volatile_general : UINT32_C(0x4007ffff),
                                                           XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN,
                                                           false,
                                                           NULL};
            continue;
        }
        if (a32_known) {
            if (c->parameter_count > 8 || !source_parameters(c->parameters, c->parameter_count, types, width, true, false, false, bindings->a32.indirect_parameters[i], NULL, NULL, r)) {
                ok = false;
                break;
            }
            /* AAPCS caller-saved: R0..R3, R12 and R14. */
            bindings->a32.indirect[i] = (xdc_arm32c_callee){(uint32_t)c->address, NULL, bindings->a32.indirect_parameters[i], c->parameter_count, result_type, 0x500f,
                                                            XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN, false, 0};
            continue;
        }
        if (!source_parameters(c->parameters, c->parameter_count, types, width, true, false, windows, NULL, NULL, bindings->x64.indirect_parameters[i], r)) {
            ok = false;
            break;
        }
        uint32_t volatile_gprs = x86_16 || (x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) ? UINT32_C(0xf) : x86_32 ? UINT32_C(0x7) : windows ? UINT32_C(0xf07) : UINT32_C(0xfc7);
        bindings->x64.indirect[i] = (xdc_x64_callee){c->address,
                                                     NULL,
                                                     bindings->x64.indirect_parameters[i],
                                                     c->parameter_count,
                                                     result_type,
                                                     volatile_gprs,
                                                     XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN,
                                                     false,
                                                     false,
                                                     NULL,
                                                     NULL,
                                                     0,
                                                     0,
                                                     0};
    }
    if (a64_path)
        for (size_t i = 0; ok && i < f->flow_override_count; i++)
            bindings->a64.overrides[i] = (xdc_arm64_flow_override){f->flow_overrides[i].address, (xdc_arm64_flow_kind)f->flow_overrides[i].kind};
#if XXDECOMPILER_ENABLE_ARM
    xdc_risc_image risc_image = {0};
#endif
    xdc_ir_graph graph = {0};
    uint64_t table_used_mask = 0;
    uint64_t inlined_callees = 0, refused_inline[64];
    size_t refused_inline_count = 0;
    xdc_x64_node_storage *raw_storage = NULL;
    size_t raw_storage_count = 0;
    if (ok && x64) {
#if XXDECOMPILER_ENABLE_X86
        xdc_x64_input input = {f->code,
                               f->code_valid,
                               f->code_size,
                               f->address,
                               bindings->x64.parameters,
                               parameter_count,
                               bindings->x64.callees,
                               f->callee_count,
                               abi_return,
                               f->readonly_regions,
                               f->readonly_count,
                               f->table_regions,
                               f->table_count,
                               &table_used_mask,
                               f->infer_signature || f->infer_return_type,
                               f->c_object_model,
                               NULL,
                               0};
        uint64_t call_returns[64];
        for (size_t i = 0; i < f->flow_override_count && i < 64; i++) call_returns[i] = f->flow_overrides[i].address;
        input.call_returns = call_returns;
        input.call_return_count = f->flow_override_count;
        input.microsoft_abi = windows;
        input.c_division = f->msvc_c;
        input.xmm_result = f->msvc_c && f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL;
        input.cookie_address = cookie_address;
        input.cookie_check = cookie_check;
        input.cookie_store = f->msvc_c ? &cookie_store : NULL;
        /* A register the body reads somewhere as an argument is one at the
         * push too: only an ABI-undefined register's push is mere room. */
        if (own_known && x86_32 && !own.gpr_bits[0] && !own.gpr_bits[1] && !own.gpr_bits[2]) {
            input.room = own.room;
            input.room_count = own.room_count;
        } else if (own_known && own.room_eax) {
            /* (R)AX carries no argument whatever the others do. */
            size_t kept = 0;
            for (unsigned i = 0; i < own.room_count; i++)
                if (own.room_eax >> i & 1) own.room[kept++] = own.room[i];
            input.room = own.room;
            input.room_count = kept;
        }
        if (own_known && x86_32)
            for (unsigned i = 0; i < 3; i++)
                if (!own.gpr_bits[i] && (!i || f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM)) input.undefined_registers |= 1u << i;
        if (own_known && x86_16 && !own.gpr_bits[3] && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM) input.undefined_registers |= 1u << 3;
        input.x86_32 = x86_32 && !x86_16;
        input.x86_16 = x86_16;
        input.segment_base = f->segment_base;
        if (f->msvc_c && f->image_code) {
            input.image_code = f->image_code;
            input.image_valid = f->image_valid;
            input.image_size = f->image_size;
            input.image_address = f->image_address;
        }
        input.indirect_calls = bindings->x64.indirect;
        input.indirect_call_count = f->indirect_call_count;
        input.dest_overrides = bindings->x64.dest;
        input.dest_override_count = f->dest_override_count;
        /* DISPLAY with types: other indirect sites are lifted opaque, for prototype discovery below. */
        input.opaque_indirect = f->dialect == XXDECOMPILER_SOURCE_DISPLAY && types != NULL;
        input.inlined_callees = &inlined_callees;
        input.refused_inline_sites = refused_inline;
        input.refused_inline_count = &refused_inline_count;
        if (f->raw_pcode) {
            input.node_storage = &raw_storage;
            input.node_storage_count = &raw_storage_count;
        }
        ok = f->machine ? xdc_source_machine_lift(f, &input, &limits, &graph, r) : xdc_x64_lift(&input, &limits, &graph, r);
#endif
    }
#if XXDECOMPILER_ENABLE_ARM
    else if (ok && a64_path) {
        xdc_arm64_input input = {
            f->code,         f->code_valid,           f->code_size,           f->address, bindings->a64.parameters, parameter_count, bindings->a64.callees,
            f->callee_count, bindings->a64.overrides, f->flow_override_count, abi_return};
        input.c_division = f->msvc_c;
        input.image = a64_known ? &a64_image : NULL;
        input.indirect_calls = bindings->a64.indirect;
        input.indirect_call_count = f->indirect_call_count;
        if (risc) {
            ok = source_risc_image(f, &risc_image) ? xdc_risc_lift(&input, &risc_image, &limits, &graph, r)
                                              : !source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "image map allocation");
        } else ok = xdc_arm64_lift_instructions(&input, &limits, &graph, r);
    } else if (ok && a32_known) {
        uint32_t a32_floats = 0;
        for (unsigned i = 0; i < 16; i++) a32_floats |= own.xmm_bits[i] ? (own.xmm_bits[i] == 32 ? 1u : 3u) << i : 0u;
        const xdc_arm32c_input input = {&a32_image,           (uint32_t)f->address, f->code_size,           bindings->a32.parameters, f->parameter_count, bindings->a32.c_callees,
                                        f->callee_count,      bindings->a32.indirect, f->indirect_call_count, abi_return, a32_floats};
        ok = xdc_arm32c_lift(&input, &limits, &graph, r);
    } else if (ok) {
        xdc_arm32_input input = {
            f->code,         f->code_valid, f->code_size, (uint32_t)f->address, f->mode, bindings->a32.parameters, f->parameter_count, bindings->a32.callees,
            f->callee_count, abi_return};
        ok = xdc_arm32_lift(&input, &limits, &graph, r);
    }
#endif
    /* The explicit C object model applies to every source backend. */
    if (ok) graph.external_objects = f->c_object_model;
    for (size_t i = 0; ok && f->parameters && i < f->parameter_count; i++) {
        const unsigned at = f->parameters[i].register_index;
        const bool vector = at >= XXDECOMPILER_SOURCE_X64_XMM0 && at <= XXDECOMPILER_SOURCE_X64_XMM15;
        const unsigned v = !vector ? at : at - XXDECOMPILER_SOURCE_X64_XMM0 + (x64 ? 22u : a64_path ? 37u : 64u); /* As each lifter numbers its registers. */
        if ((vector || at < 32) && v < 128 && (vector || at < XXDECOMPILER_SOURCE_X64_XMM0)) graph.argument_variables[v / 64] |= UINT64_C(1) << (v % 64);
    }
    for (size_t i = 0; i < 64; i++) xdc_summary_free(summaries + i);
    free(bindings);
    if (ok && (!xdc_ir_finalize(&graph) || !xdc_ir_analyze(&graph, 0))) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error ? graph.error : "source graph analysis");
        ok = false;
    }
#if XXDECOMPILER_ENABLE_ARM
    if (ok && risc && !xdc_risc_confirm(&risc_image, &graph)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "switch", "a switch entered below its range check");
        ok = false;
    }
    xdc_risc_image_free(&risc_image);
    /* Without a stated end the view runs on over other functions, and so may a
     * genuine table of them: Microsoft's, whose switches never keep addresses. */
    if (ok && !risc && (a64_known || a32_known) && f->code_size_stated) {
        const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count};
        if (xdc_risc_calls_case(&image, false, width, f->address, f->code_size, &graph)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "switch", "a jump through a table of places in this function");
            ok = false;
        }
    }
#endif
#if XXDECOMPILER_ENABLE_X86
    if (ok && x64 && f->msvc_c && f->c_object_model) {
        graph.fold_stack = XDC_X64_SP + 1;
        (void)xdc_stack_fold_phis(&graph, XDC_X64_SP, width);
        if (x86_16 && graph.stack_joins) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "stack-allocation", "a stack address joins paths without one proven form");
            ok = false;
        }
    }
#endif
    if (ok && a32_known && f->c_object_model) {
        graph.fold_stack = XDC_A32_SP + 1;
        (void)xdc_stack_fold_phis(&graph, XDC_A32_SP, width);
    }
    if (ok && !xdc_readonly_apply(&graph, f->readonly_regions, f->readonly_count, region_width, 0, &region_error)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "immutable-memory", region_error);
        ok = false;
    }
#if XXDECOMPILER_ENABLE_X86
    if (ok && x64 && f->raw_pcode) {
        /* The raw dump describes the analyzed flow before private-memory
         * lowering, which rewrites loads and discards their location. */
        static const char *const names64[16 * XDC_RAW_NAME_CLASSES] = {
            "RAX", "EAX",  "AX",   "AL",   "AH", "RCX", "ECX",  "CX",   "CL",   "CH", "RDX", "EDX",  "DX",   "DL",   "DH", "RBX", "EBX",  "BX",   "BL",   "BH",
            "RSP", "ESP",  "SP",   "SPL",  NULL, "RBP", "EBP",  "BP",   "BPL",  NULL, "RSI", "ESI",  "SI",   "SIL",  NULL, "RDI", "EDI",  "DI",   "DIL",  NULL,
            "R8",  "R8D",  "R8W",  "R8B",  NULL, "R9",  "R9D",  "R9W",  "R9B",  NULL, "R10", "R10D", "R10W", "R10B", NULL, "R11", "R11D", "R11W", "R11B", NULL,
            "R12", "R12D", "R12W", "R12B", NULL, "R13", "R13D", "R13W", "R13B", NULL, "R14", "R14D", "R14W", "R14B", NULL, "R15", "R15D", "R15W", "R15B", NULL};
        static const char *const names32[8 * XDC_RAW_NAME_CLASSES] = {"EAX", "EAX", "AX",  "AL",  "AH", "ECX", "ECX", "CX",  "CL",  "CH", "EDX", "EDX", "DX",  "DL",
                                                                      "DH",  "EBX", "EBX", "BX",  "BL", "BH",  "ESP", "ESP", "SP",  NULL, NULL,  "EBP", "EBP", "BP",
                                                                      NULL,  NULL,  "ESI", "ESI", "SI", NULL,  NULL,  "EDI", "EDI", "DI", NULL,  NULL};
        xdc_raw_storage *storage = NULL;
        if (raw_storage_count) {
            storage = calloc(raw_storage_count, sizeof(*storage));
            if (storage)
                for (size_t i = 0; i < raw_storage_count; i++)
                    storage[i] = (xdc_raw_storage){raw_storage[i].variable, raw_storage[i].shift, raw_storage[i].valid, raw_storage[i].bits};
        }
        xdc_raw_print_options raw;
        memset(&raw, 0, sizeof(raw));
        raw.address = f->address;
        raw.address_bits = width;
        raw.sp_variable = XDC_X64_SP;
        raw.memory_variable = XDC_X64_MEMORY;
        raw.output_limit = limits.max_output_bytes;
        raw.register_names = x86_32 ? names32 : names64;
        raw.register_variables = x86_32 ? 8 : 16;
        raw.storage = storage;
        raw.storage_count = storage ? raw_storage_count : 0;
        xdc_raw_print(&graph, &raw, r);
        free(storage);
        free(raw_storage);
        xdc_ir_graph_free(&graph);
        return r->status;
    }
#endif
    free(raw_storage);
    raw_storage = NULL;
    if (ok && f->raw_pcode) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "raw p-code output requires the x64 or x86 backend");
    source_objects objects = {0};
    if (ok) ok = source_objects_init(&objects, &graph, f, types, width, hidden_result, hidden_type, r);
    xdc_stack_proof stack = {0};
    xdc_private_lowering private_memory = {0};
    if (ok) {
        xdc_stack_contract contract = {x64           ? XDC_X64_SP
                                       : a64_path    ? XDC_A64_SP
                                                     : XDC_A32_SP,
                                       x64           ? XDC_X64_MEMORY
                                       : a64_path    ? XDC_A64_MEMORY
                                                     : XDC_A32_MEMORY,
                                       width,
                                       width == 64 ? UINT64_MAX : width == 16 ? UINT64_C(0xffff) : UINT32_MAX,
                                       0,
                                       0,
                                       true,
                                       f->redzone_bytes};
        /* Declared locals bound dynamic indexing under the C object model. */
        xdc_ir_object indexable[64];
        size_t indexable_count = 0;
        for (size_t i = 0; f->c_object_model && types && i < f->local_count && i < 64; i++) {
            const xdc_type_node *type = f->locals[i].type_ref ? xdc_type_get(types, xdc_type_unalias(types, f->locals[i].type_ref - 1)) : NULL;
            if (type && type->sized && type->size)
                indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, (uint64_t)f->locals[i].stack_offset & xdc_pc_width_mask(width), type->size};
        }
        /* Windows inference: the argument slots after the home area may be
         * read as stack formals; provisional objects bound those reads. */
        for (size_t j = 0; windows && f->infer_signature && j < 8 && indexable_count < 64; j++)
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, 0x28 + 8 * j, 8};
        /* x86-32 inference: every argument slot (incoming SP + 4 + 4j) may be a formal. */
        for (size_t j = 0; a32_known && f->infer_signature && j < 8 && indexable_count < 64; j++) indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, 4 * j, 4};
        for (size_t j = 0; x86_32 && f->infer_signature && j < 8 && indexable_count < 64; j++) {
            bool eight = own.wide_slots >> j & 1;
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, narrow_first + narrow_slot * j, eight ? 8 : narrow_slot};
            j += eight;
        }
        /* Explicit stack formals: caller-area objects at incoming SP + 8 + 8k. */
        for (size_t k = 0; stack_formals && k < stack_formals->count && indexable_count < 64; k++) {
            const xxdecompiler_source_parameter *formal = stack_formals->items[k];
            xdc_type_id formal_type = source_formal_type(formal, types, width);
            const xdc_type_node *type = formal_type != XDC_TYPE_NONE ? xdc_type_get(types, formal_type) : NULL;
            bool memory = !windows && !x86_32 && !a32_known && type && type->sized && type->size && type->size <= 256 &&
                          ((type->kind == XDC_TYPE_FLOAT && type->float_format == XDC_FLOAT_X87_80) || type->kind == XDC_TYPE_STRUCT || type->kind == XDC_TYPE_UNION);
            /* x86-32: any scalar or record fits whole 4-byte slots. */
            bool x86_formal = (x86_32 || a32_known) && type && type->sized && type->size && type->size <= 64 &&
                              (type->kind == XDC_TYPE_INTEGER || type->kind == XDC_TYPE_POINTER || type->kind == XDC_TYPE_ENUM ||
                               (type->kind == XDC_TYPE_FLOAT && (type->float_format == XDC_FLOAT_BINARY32 || type->float_format == XDC_FLOAT_BINARY64)) ||
                               type->kind == XDC_TYPE_STRUCT || type->kind == XDC_TYPE_UNION);
            if (!type || !type->sized || !type->size ||
                (!memory && !x86_formal &&
                 (x86_32 || a32_known || type->size > 8 || (type->kind != XDC_TYPE_INTEGER && type->kind != XDC_TYPE_POINTER && type->kind != XDC_TYPE_ENUM)))) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "stack parameter type");
                ok = false;
                break;
            }
            /* A stack formal owns its whole slot(s) (narrow values may be read with padding). */
            uint64_t slot_bytes = width / 8;
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, (a32_known ? 0 : x86_16 ? narrow_first : slot_bytes) + slot_bytes * (uint64_t)(formal->register_index - XXDECOMPILER_SOURCE_X64_STACK0),
                                                           (type->size + slot_bytes - 1) & ~(slot_bytes - 1)};
        }
        contract.objects = indexable;
        contract.object_count = indexable_count;
        contract.defer_indexed = f->c_object_model;
        contract.home_bytes = windows ? 32 : 0;
        contract.reuse_storage = (x64 || a64_known || a32_known) && f->msvc_c;
        contract.tail_calls = a32_known || (a64_known && !risc) || (own_known && !x86_32 && !windows);
        contract.unbalanced_returns = f->dialect == XXDECOMPILER_SOURCE_DISPLAY && !a32_known;
        if (!xdc_stack_analyze(&graph, contract, &stack)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "stack-allocation", stack.error ? stack.error : "stack allocation proof");
            ok = false;
        }
    }
    if (ok) ok = source_local_objects(&objects, &graph, f, types, &stack, width, hints, hint_count, cookie_store, r);
    /* Explicit stack formals become caller-area objects named by the formal. */
    size_t stack_formal_objects[16];
    size_t stack_formal_object_count = 0;
    for (size_t k = 0; ok && stack_formals && k < stack_formals->count; k++) {
        const xxdecompiler_source_parameter *formal = stack_formals->items[k];
        xdc_type_id formal_type = source_formal_type(formal, types, width);
        const xdc_type_node *type = xdc_type_get(types, formal_type);
        if (objects.local_count == 64 || objects.exposable_count == 64) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "local-object", "local object count limit");
            ok = false;
            break;
        }
        uint64_t slot = (a32_known ? 0 : x86_16 ? narrow_first : width / 8) + width / 8 * (uint64_t)(formal->register_index - XXDECOMPILER_SOURCE_X64_STACK0);
        for (size_t q = 0; q < objects.local_count; q++)
            if (objects.locals[q].offset == slot) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "local-object", "stack parameter overlaps a local object");
                ok = false;
            }
        if (!ok) break;
        xdc_source_local_object *local = objects.locals + objects.local_count;
        *local = (xdc_source_local_object){stack.root, slot, type->size, formal_type, {0}, {0}, 0};
        snprintf(local->name, sizeof(local->name), "%s", formal->name);
        stack_formal_objects[stack_formal_object_count++] = objects.local_count++;
        objects.exposable[objects.exposable_count++] = (xdc_ir_object){stack.root, slot, type->size};
        graph.objects = objects.exposable;
        graph.object_count = objects.exposable_count;
    }
    /* Every deferred dynamic frame access must lie within one local object. */
    for (size_t i = 0; ok && stack.accesses && i < graph.node_count; i++)
        if (stack.accesses[i].indexed && !stack.accesses[i].object_size) {
            bool found = false;
            uint64_t mask = xdc_pc_width_mask(width);
            for (size_t k = 0; k < objects.local_count && !found; k++) {
                const xdc_source_local_object *local = objects.locals + k;
                if (local->type == XDC_TYPE_NONE || ((stack.accesses[i].object_offset - local->offset) & mask) >= local->size) continue;
                stack.accesses[i].object_offset = local->offset;
                stack.accesses[i].object_size = local->size;
                found = true;
            }
            /* A base one past the end of an element array (constant index
             * adjustment, variable index) designates that array. */
            for (size_t k = 0; k < objects.local_count && !found; k++) {
                const xdc_source_local_object *local = objects.locals + k;
                if (local->type == XDC_TYPE_NONE || !local->count || ((stack.accesses[i].object_offset - local->offset) & mask) != local->size) continue;
                bool other = false;
                for (size_t q = 0; q < objects.local_count; q++)
                    if (q != k && objects.locals[q].offset == stack.accesses[i].object_offset) other = true;
                if (other) continue;
                stack.accesses[i].object_offset = local->offset;
                stack.accesses[i].object_size = local->size;
                found = true;
            }
            /* A base just below an object (negative constant, variable index)
             * designates the nearest object above it, within its extent. */
            for (size_t k = 0; k < objects.local_count && !found; k++) {
                const xdc_source_local_object *local = objects.locals + k;
                uint64_t gap = (local->offset - stack.accesses[i].object_offset) & mask;
                if (local->type == XDC_TYPE_NONE || !gap || gap >= local->size) continue;
                bool nearer = false;
                for (size_t q = 0; q < objects.local_count; q++)
                    if (q != k && objects.locals[q].type != XDC_TYPE_NONE && ((objects.locals[q].offset - stack.accesses[i].object_offset) & mask) < gap) nearer = true;
                if (nearer) continue;
                stack.accesses[i].object_offset = local->offset;
                stack.accesses[i].object_size = local->size;
                found = true;
            }
            if (!found) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "stack-allocation", "stack access has an unbounded or mixed incoming-SP address");
                ok = false;
            }
        }
    if (ok && (f->infer_signature || f->infer_return_type)) {
        static const unsigned arguments[] = {0, 1, 2, 3, 4, 5, 6, 7};
        static const unsigned x64_arguments[] = {7, 6, 2, 1, 8, 9};
        /* Inferred x64 signatures also consider scalar SSE arguments XMM0..7. */
        static const unsigned x64_mixed_arguments[] = {
            XDC_X64_XMM0, XDC_X64_XMM0 + 1, XDC_X64_XMM0 + 2, XDC_X64_XMM0 + 3, XDC_X64_XMM0 + 4, XDC_X64_XMM0 + 5, XDC_X64_XMM0 + 6, XDC_X64_XMM0 + 7, 7, 6, 2, 1, 8, 9};
        static const char *const names[] = {"param_1", "param_2", "param_3",  "param_4",  "param_5",  "param_6",  "param_7",
                                            "param_8", "param_9", "param_10", "param_11", "param_12", "param_13", "param_14"};
        xdc_signature_contract contract = {x64 ? x64_arguments : arguments,
                                           x64           ? 6u
                                           : a64_path    ? 8u
                                                         : 4u,
                                           0,
                                           x64           ? (f->msvc_c && windows ? UINT64_C(0xf0e8) : UINT64_C(0xf028))
                                           : risc        ? risc->preserved_general | UINT64_C(0x40000000)
                                           : width == 64 ? UINT64_C(0x7ff80000)
                                                         : UINT64_C(0x4ff0),
                                           stack.has_frame ? &stack.frame : NULL,
                                           stack.has_frame ? 1u : 0u,
                                           objects.memory,
                                           objects.memory_count,
                                           false};
        xdc_signature signature = {0};
        if (x64 && f->infer_signature && !f->infer_return_type) {
            contract.argument_registers = x64_mixed_arguments;
            contract.argument_count = 14;
        }
        contract.display_inputs = (x64 || a64_known || a32_known) && f->dialect == XXDECOMPILER_SOURCE_DISPLAY;
        static const unsigned a64_mixed_arguments[] = {XDC_A64_V0, XDC_A64_V0 + 1, XDC_A64_V0 + 2, XDC_A64_V0 + 3, XDC_A64_V0 + 4, XDC_A64_V0 + 5, XDC_A64_V0 + 6, XDC_A64_V0 + 7, 0, 1, 2, 3, 4, 5, 6, 7};
        static const unsigned o32_arguments[] = {XDC_A64_V0, XDC_A64_V0 + 1, 0, 1, 2, 3};
        if (a64_known) {
            contract.argument_registers = a64_mixed_arguments;
            contract.argument_count = 16;
            contract.preserved_registers |= (risc ? (uint64_t)risc->preserved_float : UINT64_C(0xff00)) << XDC_A64_V0;
            if (risc) contract.return_register = risc->result;
            contract.argument_result = risc && !risc->result;
            contract.neutral_result = risc != NULL;
            if (risc && width == 32 && own.result_bits == 64) contract.return_high = risc->result_high;
            if (risc && risc->pairs) contract.argument_registers = o32_arguments, contract.argument_count = 6;
        }
        static const unsigned a32_mixed_arguments[] = {XDC_A32C_D0, XDC_A32C_D0 + 1, XDC_A32C_D0 + 2, XDC_A32C_D0 + 3, XDC_A32C_D0 + 4, XDC_A32C_D0 + 5, XDC_A32C_D0 + 6, XDC_A32C_D0 + 7, 0, 1, 2, 3};
        xdc_ir_type a32_result;
        if (a32_known) {
            contract.argument_registers = a32_mixed_arguments;
            contract.argument_count = 12;
            contract.preserved_registers |= UINT64_C(0xff) << (XDC_A32C_D0 + 8);
            /* The callers read the body the same way. */
            const bool real = !own.result_bits && own.float_bits;
            a32_result = (xdc_ir_type){own.returns ? (real ? own.float_bits : own.result_bits) : 0, real ? XDC_IR_FLOAT : XDC_IR_INTEGER, false, 0, false};
            contract.settled = &a32_result;
            contract.return_register = real ? XDC_A32C_D0 : 0;
        }
        /* x86-32 cdecl: no argument registers; EBX, EBP, ESI, EDI preserved. */
        if (x86_32) {
            contract.argument_registers = arguments;
            contract.argument_count = 0;
            contract.preserved_registers = f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM ? source_watcom_preserved(&own, x86_16) : x86_16 ? UINT64_C(0x1e0) : UINT64_C(0xe8);
            if (f->machine) contract.preserved_registers = xdc_source_machine_preserved(f);
            if (own_x87) contract.return_register = XDC_X64_XMM0;
            /* __fastcall and __vectorcall: what the body itself reads. */
            static const unsigned fast_arguments[] = {1, 2, XDC_X64_XMM0, XDC_X64_XMM0 + 1, XDC_X64_XMM0 + 2, XDC_X64_XMM0 + 3, XDC_X64_XMM0 + 4, XDC_X64_XMM0 + 5};
            if (!x86_16 && (own.gpr_bits[1] || own.gpr_bits[2] || own.xmm_bits[0] || own.xmm_bits[1] || own.xmm_bits[2] || own.xmm_bits[3])) {
                contract.argument_registers = fast_arguments;
                contract.argument_count = f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL ? 8 : 2;
            }
            if (f->abi == XXDECOMPILER_SOURCE_ABI_X86_BORLAND || f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) {
                unsigned count;
                contract.argument_registers = source_x86_registers(f->abi, &count);
                contract.argument_count = source_x86_register_count(f->abi, own.gpr_bits, &own);
            }
        }
        /* System V: PUSH RAX only moves the stack pointer by a word. What the
         * caller left in RAX is no argument, so a slot holding it and never
         * read is like a saved register's. */
        if (own_known && !x86_32 && !windows) contract.preserved_registers |= 1;
        /* Microsoft x64: positions 1..4 in XMM0..3 or RCX, RDX, R8, R9. */
        static const unsigned windows_arguments[] = {XDC_X64_XMM0, XDC_X64_XMM0 + 1, XDC_X64_XMM0 + 2, XDC_X64_XMM0 + 3, 1, 2, 8, 9};
        if (windows) {
            contract.argument_registers = windows_arguments;
            contract.argument_count = 8;
            contract.preserved_registers = (UINT64_C(0xf0e8) | (UINT64_C(0x3ff) << (XDC_X64_XMM0 + 6)) | (UINT64_C(0x3ff) << (XDC_X64_XMM_HIGH0 + 6)));
        }
        signature.failed_value = XDC_IR_NONE;
        signature.failed_register = UINT32_MAX;
        if (f->infer_return_type) {
            xdc_memory memory = {0};
            xdc_ir_type inferred_fp = {0};
            const char *error = NULL;
            contract.return_register = XDC_X64_XMM0;
            ok = xdc_memory_init_with_frames(&memory, &graph, objects.memory, objects.memory_count, stack.has_frame ? &stack.frame : NULL, stack.has_frame ? 1u : 0u,
                                             1000000);
            if (ok) ok = xdc_fp_return_type(&graph, XDC_X64_XMM0, &memory, &inferred_fp, &error);
            if (!ok) signature.error = error ? error : memory.error ? memory.error : "floating return memory proof";
            xdc_memory_free(&memory);
            if (ok) ok = xdc_signature_infer_fp_return(&graph, &contract, inferred_fp, &signature);
            if (ok && signature.parameter_count != f->parameter_count) {
                signature.error = "mapped parameter list differs from complete inferred demand list";
                ok = false;
            }
            for (size_t i = 0; ok && i < f->parameter_count; i++) {
                xdc_ir_type supplied = {0};
                const xdc_signature_parameter *expected = signature.parameters + i;
                if (!source_type(f->parameters[i].type, types, width, false, &supplied, r) || supplied.kind != XDC_IR_INTEGER ||
                    (supplied.bits != 32 && supplied.bits != 64) || expected->type.kind != XDC_IR_INTEGER || expected->type.bits != supplied.bits ||
                    expected->reg != f->parameters[i].register_index) {
                    signature.error = "mapped parameter storage or carrier differs from inferred demand";
                    ok = false;
                }
            }
        } else {
            contract.keep_result = own.result_bits != 0;
            ok = xdc_signature_infer(&graph, &contract, &signature);
            if (!ok && (risc || a64_known || (own_known && !x86_32 && !windows)) && own.returns && own.float_bits && !own.result_bits) {
                /* The result is the floating one; a0 (X0, RAX) is scratch. */
                xdc_signature_contract plain = contract;
                xdc_signature floating = {0};
                plain.return_register = risc ? (risc->pairs && own.float_bits == 32 ? XDC_A64_HIGH0 : XDC_A64_V0) + risc->float_result : a64_known ? XDC_A64_V0 : XDC_X64_XMM0;
                plain.keep_result = true;
                floating.failed_value = XDC_IR_NONE;
                floating.failed_register = UINT32_MAX;
                if (xdc_signature_infer_fp_chosen(&graph, &plain, (xdc_ir_type){own.float_bits, XDC_IR_FLOAT, false, 0, false}, &floating)) signature = floating, ok = true;
            }
            if (ok && x86_32 && own.result_bits == 16 * narrow_slot && signature.return_type.bits) signature.return_type = (xdc_ir_type){16 * narrow_slot, XDC_IR_INTEGER, false, 0, false};
            if (ok && risc && width == 32 && own.result_bits == 64 && signature.return_type.bits) signature.return_type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
            /* Microsoft x64: with no integer result, a proven XMM0 floating
             * result is the return value. */
            /* RAX a floating result only passes through is none itself. */
            const bool own_float = (windows || !x86_32) && (own_known || a64_known) && own.returns && own.float_bits && !own.result_bits;
            const unsigned float_register = risc ? (risc->pairs && own.float_bits == 32 ? XDC_A64_HIGH0 : XDC_A64_V0) + risc->float_result : a64_known ? XDC_A64_V0 : XDC_X64_XMM0;
            if (ok && (windows || own_xmm || a64_known || (own_known && !x86_32)) && (!signature.return_type.bits || own_float)) {
                xdc_memory memory = {0};
                xdc_ir_type inferred_fp = {0};
                const char *error = NULL;
                bool proved = xdc_memory_init_with_frames(&memory, &graph, objects.memory, objects.memory_count, stack.has_frame ? &stack.frame : NULL,
                                                          stack.has_frame ? 1u : 0u, 1000000) &&
                              xdc_fp_return_type(&graph, float_register, &memory, &inferred_fp, &error) && inferred_fp.kind == XDC_IR_FLOAT;
                xdc_memory_free(&memory);
                if (!proved && own.float_bits) {
                    inferred_fp = (xdc_ir_type){own.float_bits, XDC_IR_FLOAT, false, 0, false};
                    proved = true;
                }
                if (proved) {
                    xdc_signature fp = {0};
                    fp.failed_value = XDC_IR_NONE;
                    fp.failed_register = UINT32_MAX;
                    xdc_signature_contract fp_contract = contract;
                    fp_contract.return_register = float_register;
                    fp_contract.keep_result = own.float_bits != 0;
                    if (xdc_signature_infer_fp_chosen(&graph, &fp_contract, inferred_fp, &fp)) signature = fp;
                }
            }
        }
        if (ok && own_x87) {
            /* ST0: a float where every return loads one, else a double. */
            unsigned width_bits = 32;
            for (size_t b = 0; b < graph.block_count; b++) {
                if (!graph.blocks[b].reachable || graph.blocks[b].terminator != XDC_IR_RETURN) continue;
                xdc_ir_id v = graph.blocks[b].result != XDC_IR_NONE ? xdc_ir_resolve(&graph, graph.blocks[b].result) : XDC_IR_NONE;
                for (unsigned step = 0; step < 2 && v != XDC_IR_NONE && graph.nodes[v].op == XDC_IR_FP_F_TO_F && graph.nodes[v].type.bits != 32; step++)
                    v = xdc_ir_resolve(&graph, graph.nodes[v].inputs[1]);
                if (v == XDC_IR_NONE || graph.nodes[v].type.bits != 32) width_bits = 64;
            }
            signature.return_type = (xdc_ir_type){width_bits, XDC_IR_FLOAT, false, 0, false};
        }
        if (!ok) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", signature.error ? signature.error : "scalar ABI demand proof");
            if (signature.failed_value < graph.node_count && graph.nodes[signature.failed_value].origin.address >= f->address &&
                graph.nodes[signature.failed_value].origin.address - f->address < f->code_size) {
                r->detail.has_instruction = true;
                r->detail.instruction_address = graph.nodes[signature.failed_value].origin.address;
                r->byte_offset = (uint32_t)(r->detail.instruction_address - f->address);
            }
            if (signature.failed_register != UINT32_MAX) {
                r->detail.has_input = true;
                r->detail.input_register = signature.failed_register;
                r->detail.required_bits = signature.required_bits;
                r->detail.missing_bits = signature.required_bits;
            }
        } else {
            if (signature.parameter_count > 8) {
                source_objects_free(&objects);
                xdc_stack_free(&stack);
                xdc_ir_graph_free(&graph);
                return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
            }
            xxdecompiler_source_parameter parameters[8];
            size_t parameter_total = signature.parameter_count;
            if (x86_32) {
                /* Arguments are the read slots at incoming SP + 4 + 4j, contiguous from the first. */
                size_t stack_count = 0;
                size_t registers = 0;
                int register_at[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
                unsigned limit;
                const unsigned *order = source_x86_registers(f->abi, &limit);
                for (size_t k = 0; ok && k < signature.parameter_count; k++) {
                    unsigned reg = signature.parameters[k].reg, position = 4 + reg - XDC_X64_XMM0;
                    if (reg < XDC_X64_XMM0) {
                        position = 0;
                        while (position < limit && order[position] != reg) position++;
                        if (position == limit) position = 10;
                    }
                    if (!f->msvc_c || position > 9 || (reg >= XDC_X64_XMM0 && signature.parameters[k].type.kind != XDC_IR_FLOAT)) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "x86-32 register argument demand");
                        ok = false;
                    } else register_at[position] = (int)k;
                }
                /* A register argument nothing reads still takes its register
                 * from the arguments after it, so it is declared. */
                unsigned demanded[16] = {0};
                for (size_t k = 0; k < limit; k++) demanded[order[k]] = register_at[k] >= 0;
                size_t integers = source_x86_register_count(f->abi, demanded, &own), floats = 0;
                for (size_t k = 4; k < 10; k++)
                    if (register_at[k] >= 0) floats = k - 3;
                for (size_t k = 0; ok && k < integers + floats && k < 8; k++, registers++) {
                    size_t position = k < integers ? k : 4 + k - integers;
                    xdc_ir_type t = {k < integers ? 8u * narrow_slot : 64u, k < integers ? XDC_IR_INTEGER : XDC_IR_FLOAT, k < integers, 0, false};
                    if (register_at[position] >= 0) t = signature.parameters[register_at[position]].type;
                    /* As on x64, a register read whole is an argument that wide. */
                    if (f->msvc_c && own_known && position < 4 && t.kind == XDC_IR_INTEGER && t.bits < 8 * narrow_slot && own.gpr_bits[order[position]] >= 16) t.bits = 8 * narrow_slot;
                    parameters[registers] = (xxdecompiler_source_parameter){position < 4 ? order[position] : XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)position - 4,
                                                                            source_inferred_type(t), names[registers]};
                }
                for (size_t j = 0; ok && j + registers < 8; j++) {
                    unsigned bits = 0;
                    if (f->msvc_c && j < own.stack_slots && own.stack_slots <= 8) bits = 8 * narrow_slot;
                    for (size_t q = 0; q < graph.node_count; q++)
                        if (graph.nodes[q].op == XDC_IR_LOAD && stack.accesses[q].indexed && stack.accesses[q].object_offset == narrow_first + narrow_slot * j &&
                            graph.nodes[q].block != XDC_IR_NONE && graph.blocks[graph.nodes[q].block].reachable && graph.nodes[q].type.bits > bits)
                            bits = graph.nodes[q].type.bits;
                    if (!bits) break;
                    if (stack_count != j && !f->msvc_c) {
                        ok = false;
                        break;
                    }
                    xdc_ir_type t = {8 * narrow_slot, XDC_IR_INTEGER, true, 0, false};
                    /* A slot read only as a floating value is one. */
                    unsigned floating = f->msvc_c && !x86_16 ? source_floating_slot(&graph, &stack, 4 + 4 * j) : 0;
                    if (!floating && f->msvc_c && (own.wide_slots >> j & 1)) floating = 64;
                    if (!floating && f->msvc_c && (own.float_slots & ~own.integer_slots) >> j & 1) floating = 32;
                    if (floating) t = (xdc_ir_type){floating, XDC_IR_FLOAT, false, 0, false};
                    parameters[registers + stack_count] =
                        (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)j, source_inferred_type(t), names[registers + stack_count]};
                    stack_count++;
                    if (floating == 64) j++;
                }
                parameter_total = registers + stack_count;
            } else if (windows && !f->infer_return_type) {
                /* Positional: each used position k has one register (XMMk or
                 * the kth GPR); positions are contiguous from the first. */
                int at[4] = {-1, -1, -1, -1};
                for (size_t i = 0; ok && i < signature.parameter_count; i++) {
                    unsigned reg = signature.parameters[i].reg;
                    int position = -1;
                    if (reg >= XDC_X64_XMM0 && reg < XDC_X64_XMM0 + 4) position = (int)(reg - XDC_X64_XMM0);
                    for (int k = 0; k < 4; k++)
                        if (windows_arguments[4 + k] == reg) position = k;
                    if (position < 0 || at[position] >= 0) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "Windows argument positions conflict");
                        ok = false;
                        break;
                    }
                    at[position] = (int)i;
                }
                size_t count = 0;
                while (count < 4 && at[count] >= 0) count++;
                if (f->msvc_c && own_known) {
                    if (own.stack_slots) count = 4;
                    for (size_t k = count; k < 4; k++)
                        if (at[k] >= 0) count = k + 1;
                }
                for (size_t k = count; ok && k < 4; k++)
                    if (at[k] >= 0) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "Windows argument positions are not contiguous");
                        ok = false;
                    }
                static const unsigned windows_gpr[4] = {1, 2, 8, 9};
                for (size_t k = 0; ok && k < count; k++) {
                    if (at[k] < 0) { /* Unused, but it takes this position. */
                        parameters[k] = (xxdecompiler_source_parameter){windows_gpr[k], source_inferred_type((xdc_ir_type){32, XDC_IR_INTEGER, true, 0, false}), names[k]};
                        continue;
                    }
                    xdc_signature_parameter widened = signature.parameters[at[k]];
                    const xdc_signature_parameter *sp = &widened;
                    if (f->msvc_c && own_known) {
                        /* The body reads the whole register although its result
                         * depends on some bits only: the argument is that wide. */
                        if (sp->type.kind == XDC_IR_INTEGER && sp->type.bits < 32 && sp->reg < 16 && own.gpr_bits[sp->reg] >= 32) widened.type.bits = 32;
                        if (sp->reg >= XDC_X64_XMM0 && sp->type.kind != XDC_IR_FLOAT && (own.xmm_bits[k] == 32 || own.xmm_bits[k] == 64))
                            widened.type = (xdc_ir_type){own.xmm_bits[k], XDC_IR_FLOAT, false, 0, false};
                    }
                    bool sse = sp->reg >= XDC_X64_XMM0;
                    if (sse && sp->type.kind != XDC_IR_FLOAT) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "SSE argument has no floating interpretation");
                        ok = false;
                        break;
                    }
                    parameters[k] =
                        (xxdecompiler_source_parameter){sse ? XXDECOMPILER_SOURCE_X64_XMM0 + sp->reg - XDC_X64_XMM0 : sp->reg, source_inferred_type(sp->type), names[k]};
                }
                /* With every register position in use, reads of the next stack
                 * slots (incoming SP + 0x28 + 8j) are further formals. */
                size_t stack_count = 0;
                for (size_t j = 0; ok && count == 4 && j < 4; j++) {
                    unsigned bits = 0;
                    for (size_t q = 0; q < graph.node_count; q++)
                        if (graph.nodes[q].op == XDC_IR_LOAD && stack.accesses[q].indexed && stack.accesses[q].object_offset == 0x28 + 8 * j &&
                            graph.nodes[q].block != XDC_IR_NONE && graph.blocks[graph.nodes[q].block].reachable && graph.nodes[q].type.bits > bits)
                            bits = graph.nodes[q].type.bits;
                    if (!bits) break;
                    if (stack_count != j) {
                        ok = false;
                        break;
                    }
                    xdc_ir_type t = {bits <= 32 ? 32 : 64, XDC_IR_INTEGER, true, 0, false};
                    parameters[4 + j] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + 4 + (unsigned)j, source_inferred_type(t), names[4 + j]};
                    stack_count++;
                }
                parameter_total = count + stack_count;
            } else if (a32_known) {
                /* R0.. up to the last one read, the stack's words, then the
                 * floating ones. What the body reads decides, as a caller
                 * sees it. */
                unsigned reg[16], bits[16];
                const size_t floats = source_a32_floats(own.xmm_bits, reg, bits);
                size_t integers = 0, n = 0;
                for (size_t k = 0; k < 4; k++)
                    if (own.gpr_bits[k]) integers = k + 1;
                /* A demand for another one is a push that only makes room: the
                 * proof with these parameters refuses any other. */
                if (own.stack_slots) integers = 4;
                if (integers + own.stack_slots + floats > 8) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
                    ok = false;
                }
                for (size_t k = 0; ok && k < integers; k++, n++) {
                    xdc_ir_type t = {32, XDC_IR_INTEGER, true, 0, false};
                    for (size_t i = 0; i < signature.parameter_count; i++)
                        if (signature.parameters[i].reg == k) t = signature.parameters[i].type;
                    if (t.kind == XDC_IR_INTEGER && t.bits < 32 && own.gpr_bits[k] >= 32) t.bits = 32;
                    parameters[n] = (xxdecompiler_source_parameter){(unsigned)k, source_inferred_type(t), names[n]};
                }
                for (size_t k = 0; ok && k < own.stack_slots; k++, n++)
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)k, source_inferred_type((xdc_ir_type){32, XDC_IR_INTEGER, true, 0, false}), names[n]};
                for (size_t k = 0; ok && k < floats; k++, n++)
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + reg[k], source_inferred_type((xdc_ir_type){bits[k], XDC_IR_FLOAT, false, 0, false}), names[n]};
                parameter_total = n;
            } else if (a64_known && risc && risc->pairs) {
                /* f12, f14, then what is left of a0..a3 up to the last read. */
                int at[6] = {-1, -1, -1, -1, -1, -1};
                unsigned vectors[8] = {0}, floats = 0, integers = 0;
                size_t n = 0;
                for (size_t i = 0; i < signature.parameter_count; i++)
                    for (unsigned k = 0; k < 6; k++)
                        if (o32_arguments[k] == signature.parameters[i].reg) {
                            at[k] = (int)i;
                            if (k < 2) floats = floats > k + 1 ? floats : k + 1;
                            else integers = integers > k - 1 ? integers : k - 1;
                        }
                for (unsigned k = 0; k < floats; k++) {
                    const xdc_ir_type t = at[k] >= 0 ? signature.parameters[at[k]].type : (xdc_ir_type){0};
                    vectors[k] = t.kind == XDC_IR_FLOAT ? t.bits : own.xmm_bits[k] ? (own.xmm_bits[k] == 32 ? 32 : 64) : own.xmm_bits[1] == 32 ? 32 : 64;
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + k, source_inferred_type((xdc_ir_type){vectors[k], XDC_IR_FLOAT, false, 0, false}), names[n]};
                    n++;
                }
                const unsigned words = source_o32_words(vectors, floats);
                for (unsigned k = 0; k < words && k < 4; k++)
                    if (at[2 + k] >= 0) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "an argument register behind a floating argument");
                        ok = false;
                    }
                for (unsigned k = words; ok && k < integers; k++, n++) {
                    xdc_ir_type t = {32, XDC_IR_INTEGER, true, 0, false};
                    if (at[2 + k] >= 0) t = signature.parameters[at[2 + k]].type;
                    if (t.kind == XDC_IR_FLOAT) t = (xdc_ir_type){32, XDC_IR_INTEGER, false, 0, false}; /* Behind an integer: its bits. */
                    if (t.kind == XDC_IR_INTEGER && t.bits < 32 && own.gpr_bits[k] >= 32) t.bits = 32;
                    parameters[n] = (xxdecompiler_source_parameter){k, source_inferred_type(t), names[n]};
                }
                parameter_total = n;
            } else if (a64_known) {
                /* X0.. up to the last one read, then V0.. likewise. */
                int at[16];
                size_t counts[2] = {0, 0}, n = 0;
                for (size_t k = 0; k < 16; k++) at[k] = -1;
                for (size_t i = 0; i < signature.parameter_count; i++)
                    for (size_t k = 0; k < 16; k++)
                        if (a64_mixed_arguments[k] == signature.parameters[i].reg) at[k] = (int)i, counts[k < 8] = counts[k < 8] > (k & 7) + 1 ? counts[k < 8] : (k & 7) + 1;
                if (counts[0] + counts[1] > 8) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
                    ok = false;
                }
                for (size_t k = 0; ok && k < counts[0]; k++, n++) {
                    xdc_ir_type t = {32, XDC_IR_INTEGER, true, 0, false};
                    if (at[8 + k] >= 0) t = signature.parameters[at[8 + k]].type;
                    if (t.kind == XDC_IR_INTEGER && t.bits < 32 && own.gpr_bits[k] >= 32) t.bits = 32;
                    parameters[n] = (xxdecompiler_source_parameter){(unsigned)k, source_inferred_type(t), names[n]};
                }
                for (size_t k = 0; ok && k < counts[1]; k++, n++) {
                    xdc_ir_type t = {64, XDC_IR_FLOAT, false, 0, false};
                    if (at[k] >= 0) t = signature.parameters[at[k]].type;
                    if (t.kind != XDC_IR_FLOAT && (own.xmm_bits[k] == 32 || own.xmm_bits[k] == 64)) t = (xdc_ir_type){own.xmm_bits[k], XDC_IR_FLOAT, false, 0, false};
                    if (t.kind != XDC_IR_FLOAT) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a vector argument has no floating interpretation");
                        ok = false;
                    }
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)k, source_inferred_type(t), names[n]};
                }
                parameter_total = n;
            } else if (x64 && f->msvc_c && own_known && !f->infer_return_type) {
                /* System V: integer arguments up to the last one read, those
                 * read from the stack, then the floating ones. An argument
                 * nothing reads is declared where a later one follows it. */
                int at[14];
                size_t integers = 0, floats = 0, n = 0;
                for (size_t k = 0; k < 14; k++) at[k] = -1;
                for (size_t i = 0; i < signature.parameter_count; i++) {
                    const unsigned reg = signature.parameters[i].reg;
                    for (size_t k = 0; k < 14; k++)
                        if (x64_mixed_arguments[k] == reg) at[k] = (int)i;
                }
                for (size_t k = 0; k < 6; k++)
                    if (at[8 + k] >= 0) integers = k + 1;
                for (size_t k = 0; k < 8; k++)
                    if (at[k] >= 0) floats = k + 1;
                if (own.stack_slots) integers = 6;
                if (integers + floats + own.stack_slots > 8) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
                    ok = false;
                }
                for (size_t k = 0; ok && k < integers; k++, n++) {
                    const unsigned reg = x64_mixed_arguments[8 + k];
                    xdc_ir_type t = {32, XDC_IR_INTEGER, true, 0, false};
                    if (at[8 + k] >= 0) t = signature.parameters[at[8 + k]].type;
                    if (t.kind == XDC_IR_INTEGER && t.bits < 32 && own.gpr_bits[reg] >= 32) t.bits = 32;
                    parameters[n] = (xxdecompiler_source_parameter){reg, source_inferred_type(t), names[n]};
                }
                for (size_t j = 0; ok && j < own.stack_slots; j++, n++) {
                    xdc_ir_type t = {own.stack_bits[j] > 32 ? 64 : 32, XDC_IR_INTEGER, true, 0, false};
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)j, source_inferred_type(t), names[n]};
                }
                for (size_t k = 0; ok && k < floats; k++, n++) {
                    xdc_ir_type t = {64, XDC_IR_FLOAT, false, 0, false};
                    if (at[k] >= 0) t = signature.parameters[at[k]].type;
                    if (t.kind != XDC_IR_FLOAT && (own.xmm_bits[k] == 32 || own.xmm_bits[k] == 64)) t = (xdc_ir_type){own.xmm_bits[k], XDC_IR_FLOAT, false, 0, false};
                    if (t.kind != XDC_IR_FLOAT) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "SSE argument has no floating interpretation");
                        ok = false;
                    }
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)k, source_inferred_type(t), names[n]};
                }
                parameter_total = n;
            } else {
                /* Ghidra numbers SSE parameters first, then GPRs by register position. */
                size_t floats = 0;
                for (size_t i = 0; i < signature.parameter_count; i++)
                    if (x64 && signature.parameters[i].reg >= XDC_X64_XMM0 && signature.parameters[i].reg < XDC_X64_XMM0 + 8) floats++;
                for (size_t i = 0; i < signature.parameter_count; i++) {
                    size_t position = 0;
                    while (position < contract.argument_count && contract.argument_registers[position] != signature.parameters[i].reg) position++;
                    unsigned reg = signature.parameters[i].reg;
                    bool sse = x64 && reg >= XDC_X64_XMM0 && reg < XDC_X64_XMM0 + 8;
                    size_t name = contract.argument_count == 14 ? (sse ? i : floats + position - 8) : position;
                    if (sse) reg = XXDECOMPILER_SOURCE_X64_XMM0 + reg - XDC_X64_XMM0;
                    xdc_ir_type inferred = signature.parameters[i].type;
                    if (sse && inferred.kind != XDC_IR_FLOAT) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "SSE argument has no floating interpretation");
                        ok = false;
                        break;
                    }
                    parameters[i] =
                        f->infer_return_type ? f->parameters[i] : (xxdecompiler_source_parameter){reg, source_inferred_type(inferred), names[name < 14 ? name : 13]};
                }
            }
            if (!ok) {
                source_objects_free(&objects);
                xdc_stack_free(&stack);
                xdc_ir_graph_free(&graph);
                return r->status;
            }
            xxdecompiler_source_function inferred = *f;
            inferred.infer_signature = false;
            inferred.infer_return_type = false;
            inferred.parameters = parameters;
            inferred.parameter_count = parameter_total;
            inferred.return_type = source_inferred_type(signature.return_type);
            source_objects_free(&objects);
            xdc_stack_free(&stack);
            xdc_ir_graph_free(&graph);
            xxdecompiler_status status = xdc_decompile_source_function(&inferred, options, r);
            if (status == XXDECOMPILER_OK && f->infer_return_type && r->source_parameter_renamed_mask) {
                xxdecompiler_result_free(r);
                return source_error(r, XXDECOMPILER_UNSUPPORTED, "source-lowering", "mapped-parameter-name", "locked mapped parameter name requires renaming");
            }
            if (status == XXDECOMPILER_OK && f->infer_return_type) r->source_inferred_return_type = inferred.return_type.kind;
            if (status == XXDECOMPILER_OK && f->infer_signature) {
                xxdecompiler_source_inferred_signature *proof = calloc(1, sizeof(*proof));
                if (!proof) {
                    xxdecompiler_result_free(r);
                    return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "cannot allocate inferred signature proof");
                }
                proof->model = windows       ? XXDECOMPILER_SOURCE_INFERENCE_WIN64_V1
                               : x86_32      ? XXDECOMPILER_SOURCE_INFERENCE_X86_CDECL_V1
                               : x64         ? XXDECOMPILER_SOURCE_INFERENCE_SYSV_AMD64_V1
                               : width == 64 ? XXDECOMPILER_SOURCE_INFERENCE_AAPCS64_V1
                                             : XXDECOMPILER_SOURCE_INFERENCE_AAPCS32_V1;
                proof->return_type = inferred.return_type;
                proof->parameter_count = inferred.parameter_count;
                for (size_t i = 0; i < inferred.parameter_count; i++) {
                    proof->parameters[i].register_index = parameters[i].register_index;
                    proof->parameters[i].type = parameters[i].type;
                }
                r->source_inferred_signature = proof;
            }
            return status;
        }
    }
    if (ok && x64) {
#if XXDECOMPILER_ENABLE_X86
        /* DISPLAY follows Ghidra: callee-saved registers are never outputs, so
         * a body that uses one as scratch without saving it is still
         * presented. A register whose incoming value is stored (a save) keeps
         * the restore proof: a corrupted save area is not a scratch use. */
        uint64_t preserved = windows  ? (UINT64_C(0xf0e8) | (UINT64_C(0x3ff) << (XDC_X64_XMM0 + 6)) | (UINT64_C(0x3ff) << (XDC_X64_XMM_HIGH0 + 6)))
                             : x86_32 ? (f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM ? source_watcom_preserved(&own, x86_16) : x86_16 ? UINT64_C(0x1e0) : UINT64_C(0xe8))
                                      : UINT64_C(0xf028);
        if (f->machine) preserved = xdc_source_machine_preserved(f);
        if (f->dialect == XXDECOMPILER_SOURCE_DISPLAY) {
            uint64_t saved = 0;
            for (size_t i = 0; i < graph.node_count; i++) {
                const xdc_ir_node *n = graph.nodes + i;
                if (n->op != XDC_IR_STORE || n->input_count < 3 || n->block >= graph.block_count || !graph.blocks[n->block].reachable) continue;
                xdc_ir_id value = xdc_ir_resolve(&graph, n->inputs[2]);
                for (unsigned reg = 0; reg < 64 && reg < graph.variable_count; reg++)
                    if ((preserved >> reg) & 1 && xdc_ir_resolve(&graph, graph.initial[reg]) == value) saved |= UINT64_C(1) << reg;
            }
            /* A save never reloaded at any return is a scratch use too
             * (the function does not attempt to restore it). */
            for (unsigned reg = 0; reg < 64 && reg < graph.variable_count; reg++)
                if ((saved >> reg) & 1) {
                    bool reloaded = false;
                    for (size_t b = 0; b < graph.block_count; b++)
                        if (graph.blocks[b].reachable && graph.blocks[b].terminator == XDC_IR_RETURN && graph.blocks[b].output) {
                            xdc_ir_id out = xdc_ir_resolve(&graph, graph.blocks[b].output[reg]);
                            if (out < graph.node_count && graph.nodes[out].op == XDC_IR_LOAD) reloaded = true;
                        }
                    if (!reloaded) saved &= ~(UINT64_C(1) << reg);
                }
            preserved &= saved;
        }
        ok = xdc_x64_returns_validate_abi(&graph, &stack, preserved, r);
#endif
    }
    if (ok && !x64) {
        xdc_ir_id failed;
        uint32_t block;
        const char *error;
        ok = xdc_return_links_validate_with_frames(&graph, a64_path ? 30 : XDC_A32_LR, stack.has_frame ? &stack.frame : NULL, stack.has_frame ? 1u : 0u,
                                                   objects.memory, objects.memory_count, &failed, &block, &error);
        /* Code of a C compiler gives its caller back R4..R11 and D8..D15. */
        if (ok && a32_known)
            ok = xdc_registers_preserved_validate_with_frames(&graph, UINT64_C(0xff0) | UINT64_C(0xff) << (XDC_A32C_D0 + 8), stack.has_frame ? &stack.frame : NULL, stack.has_frame ? 1u : 0u,
                                                              objects.memory, objects.memory_count, &failed, &block, &error);
        if (!ok) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "control-flow", "return-link", error ? error : "return-link proof failed");
            if (failed < graph.node_count && graph.nodes[failed].block != XDC_IR_NONE && graph.nodes[failed].origin.address >= f->address &&
                graph.nodes[failed].origin.address - f->address < f->code_size) {
                r->detail.has_instruction = true;
                r->detail.instruction_address = graph.nodes[failed].origin.address;
            } else if (block < graph.block_count && graph.blocks[block].address >= f->address && graph.blocks[block].address - f->address < f->code_size) {
                r->detail.has_instruction = true;
                r->detail.instruction_address = graph.blocks[block].address;
            }
            if (r->detail.has_instruction) r->byte_offset = (uint32_t)(r->detail.instruction_address - f->address);
        }
    }
    xdc_named_value_identity named_identities[64];
    xdc_source_value_binding named_values[80];
    xxdecompiler_source_value_resolution *named_resolutions = NULL;
    if (ok && f->value_binding_count) {
        named_resolutions = calloc(f->value_binding_count, sizeof(*named_resolutions));
        if (!named_resolutions) {
            source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "value-resolution", "resource-limit", "named value proof allocation");
            ok = false;
        }
        for (size_t i = 0; ok && i < f->value_binding_count; i++) {
            const xxdecompiler_source_value_binding *binding = f->value_bindings + i;
            const char *error = NULL;
            unsigned scalar = source_named_scalar_bytes(types, binding);
            if (scalar) {
                xdc_ir_id load = XDC_IR_NONE;
                size_t found = 0;
                for (size_t j = 0; j < graph.node_count; j++) {
                    const xdc_ir_node *n = graph.nodes + j;
                    if (n->op == XDC_IR_LOAD && n->origin.address == binding->address && n->block < graph.block_count && graph.blocks[n->block].reachable) {
                        load = (xdc_ir_id)j;
                        found++;
                    }
                }
                bool single = found == 1 && graph.nodes[load].type.bits == scalar * 8 && graph.nodes[load].type.kind == XDC_IR_INTEGER;
                /* An integer or pointer ABI result occupies the result register
                 * and is read at the return; a floating or absent one is not. */
                bool result_floating = false;
                unsigned result_bits = source_kind_bits(&f->return_type, types, &result_floating);
                unsigned root_opcode = XDC_VALUE_COPY;
                bool projected = source_named_scalar(f, binding->address, binding->hash, scalar, &graph, &stack, objects.memory, objects.memory_count,
                                                     single ? load : XDC_IR_NONE, result_bits != 0 && !result_floating, &root_opcode, &error);
                if (projected && !single) error = "named scalar root has no single matching LOAD";
                if (error) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "value-resolution", "named-value", error);
                    ok = false;
                    break;
                }
                named_values[i] = (xdc_source_value_binding){load, binding->type_ref - 1, binding->name};
                named_resolutions[i] = (xxdecompiler_source_value_resolution){i, binding->address, binding->hash, scalar * 8, root_opcode, -1};
                /* The retain mask promises a private frame LOAD, and only such
                 * a LOAD is lowered away; a global or computed one keeps its
                 * operation, identity and origin without being retained, and
                 * must not claim a frame it does not lie in. */
                bool frame_root = false;
                if (objects.retain_loads && stack.accesses && stack.accesses[load].allocated) {
                    xdc_memory probe = {0};
                    xdc_memory_proof root_proof;
                    if (xdc_memory_init_with_frames(&probe, &graph, objects.memory, objects.memory_count, stack.has_frame ? &stack.frame : NULL,
                                                    stack.has_frame ? 1u : 0u, 0) &&
                        xdc_memory_load(&probe, load, &root_proof))
                        frame_root = root_proof.private_frame;
                    xdc_memory_free(&probe);
                }
                if (frame_root && !objects.retain_loads[load]) objects.retain_loads[load] = 1;
                continue;
            }
            if (!source_named_mov(f, binding->address) ||
                !xdc_named_value_resolve(&graph, &stack, objects.memory, objects.memory_count, binding->address, binding->hash, named_identities + i, &error)) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "value-resolution", "named-value", error ? error : "named root requires one plain decoded MOV memory load");
                ok = false;
                break;
            }
            named_values[i] = (xdc_source_value_binding){named_identities[i].load, binding->type_ref - 1, binding->name};
            named_resolutions[i] = (xxdecompiler_source_value_resolution){i, binding->address, binding->hash, 64, 62, -1};
        }
    }
    if (ok && !xdc_private_lower_retaining(&graph, &stack, objects.memory, objects.memory_count, objects.retain_loads, &private_memory)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "private-memory", private_memory.error ? private_memory.error : "private memory proof");
        ok = false;
    }
    /* Opaque indirect calls: a target loaded from a pointer-to-function
     * member of a typed pointer parameter has that member's prototype. */
    {
        xxdecompiler_source_indirect_call derived[64];
        xxdecompiler_source_parameter derived_parameters[64][16];
        size_t derived_count = 0;
        bool opaque = false;
        for (size_t i = 0; ok && i < graph.node_count; i++) {
            const xdc_ir_node *n = graph.nodes + i;
            if (n->op != XDC_IR_CALL || !n->indirect_call || n->block == XDC_IR_NONE || !graph.blocks[n->block].reachable) continue;
            bool explicit_site = false;
            for (size_t k = 0; k < f->indirect_call_count; k++)
                if (f->indirect_calls[k].address == n->origin.address) explicit_site = true;
            if (explicit_site) continue;
            opaque = true;
            const xdc_type_node *function = NULL;
            xdc_ir_id target = xdc_ir_resolve(&graph, n->inputs[n->input_count - 1]);
            if (target < graph.node_count && graph.nodes[target].op == XDC_IR_LOAD) {
                xdc_ir_id address = xdc_ir_resolve(&graph, graph.nodes[target].inputs[1]);
                uint64_t offset = 0;
                if (address < graph.node_count && graph.nodes[address].op == XDC_IR_ADD) {
                    xdc_ir_id a = xdc_ir_resolve(&graph, graph.nodes[address].inputs[0]), b = xdc_ir_resolve(&graph, graph.nodes[address].inputs[1]);
                    if (graph.nodes[b].op == XDC_IR_CONSTANT) {
                        offset = graph.nodes[b].immediate;
                        address = a;
                    } else if (graph.nodes[a].op == XDC_IR_CONSTANT) {
                        offset = graph.nodes[a].immediate;
                        address = b;
                    }
                }
                const xdc_ir_node *base = address < graph.node_count ? graph.nodes + address : NULL;
                for (size_t k = 0; base && base->op == XDC_IR_PARAMETER && base->name && k < f->parameter_count; k++) {
                    if (!f->parameters[k].name || strcmp(f->parameters[k].name, base->name) || !f->parameters[k].type.type_ref) continue;
                    const xdc_type_node *pointer = xdc_type_get(types, xdc_type_unalias(types, f->parameters[k].type.type_ref - 1));
                    const xdc_type_node *record = pointer && pointer->kind == XDC_TYPE_POINTER ? xdc_type_get(types, xdc_type_unalias(types, pointer->element)) : NULL;
                    for (size_t q = 0; record && record->kind == XDC_TYPE_STRUCT && q < record->field_count; q++)
                        if (record->fields[q].offset == offset) {
                            const xdc_type_node *member = xdc_type_get(types, xdc_type_unalias(types, record->fields[q].type));
                            const xdc_type_node *callee =
                                member && member->kind == XDC_TYPE_POINTER ? xdc_type_get(types, xdc_type_unalias(types, member->element)) : NULL;
                            if (callee && callee->kind == XDC_TYPE_FUNCTION && !callee->variadic && callee->parameter_count <= 16 && member->size * 8 == width &&
                                graph.nodes[target].type.bits == width)
                                function = callee;
                        }
                }
            }
            if (!function || derived_count == 64) continue;
            /* Callee placement: x86-32 stack slots; Microsoft positions; SysV banks. */
            static const unsigned sysv[6] = {7, 6, 2, 1, 8, 9}, microsoft[4] = {1, 2, 8, 9};
            unsigned integers = 0, floats = 0, slot = 0;
            bool placed = true;
            for (size_t k = 0; k < function->parameter_count; k++) {
                const xdc_type_node *pn = xdc_type_get(types, xdc_type_unalias(types, function->parameters[k]));
                bool floating = pn && pn->kind == XDC_TYPE_FLOAT;
                unsigned reg;
                if (!pn || !pn->sized || pn->size > 8) {
                    placed = false;
                    break;
                }
                if (x86_32) {
                    reg = XXDECOMPILER_SOURCE_X64_STACK0 + slot;
                    slot += (unsigned)((pn->size + narrow_slot - 1) / narrow_slot);
                } else if (windows) {
                    if (k >= 4) {
                        placed = false;
                        break;
                    }
                    reg = floating ? XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)k : microsoft[k];
                } else if (floating) {
                    if (floats >= 8) {
                        placed = false;
                        break;
                    }
                    reg = XXDECOMPILER_SOURCE_X64_XMM0 + floats++;
                } else {
                    if (integers >= 6) {
                        placed = false;
                        break;
                    }
                    reg = sysv[integers++];
                }
                derived_parameters[derived_count][k] = (xxdecompiler_source_parameter){
                    reg, {XXDECOMPILER_TYPE_VOID, false, XXDECOMPILER_TYPE_VOID, (xxdecompiler_type_ref)(function->parameters[k] + 1)}, NULL};
            }
            if (!placed) continue;
            const xdc_type_node *result = xdc_type_get(types, xdc_type_unalias(types, function->element));
            derived[derived_count] = (xxdecompiler_source_indirect_call){
                n->origin.address,
                derived_parameters[derived_count],
                function->parameter_count,
                {XXDECOMPILER_TYPE_VOID, false, XXDECOMPILER_TYPE_VOID, result && result->kind == XDC_TYPE_VOID ? 0 : (xxdecompiler_type_ref)(function->element + 1)}};
            derived_count++;
        }
        if (ok && opaque) {
            size_t total = f->indirect_call_count + derived_count;
            bool complete = true;
            for (size_t i = 0; i < graph.node_count; i++) {
                const xdc_ir_node *n = graph.nodes + i;
                bool known = false;
                if (n->op != XDC_IR_CALL || !n->indirect_call || n->block == XDC_IR_NONE || !graph.blocks[n->block].reachable) continue;
                for (size_t k = 0; k < f->indirect_call_count; k++)
                    if (f->indirect_calls[k].address == n->origin.address) known = true;
                for (size_t k = 0; k < derived_count; k++)
                    if (derived[k].address == n->origin.address) known = true;
                if (!known) complete = false;
            }
            if (!complete || total > 64) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", "indirect call target has no prototype");
                ok = false;
            } else {
                xxdecompiler_source_indirect_call all[64];
                for (size_t k = 0; k < f->indirect_call_count; k++) all[k] = f->indirect_calls[k];
                for (size_t k = 0; k < derived_count; k++) all[f->indirect_call_count + k] = derived[k];
                xxdecompiler_source_function typed = *f;
                typed.indirect_calls = all;
                typed.indirect_call_count = total;
                free(named_resolutions);
                source_objects_free(&objects);
                xdc_private_lowering_free(&private_memory);
                xdc_stack_free(&stack);
                xdc_ir_graph_free(&graph);
                return source_decompile(&typed, options, r, hints, hint_count, stack_formals);
            }
        }
    }
    for (size_t i = 0; ok && i < f->value_binding_count; i++) {
        xdc_ir_id id = named_values[i].value;
        if (source_named_scalar_bytes(types, f->value_bindings + i)) {
            if (id >= graph.node_count || graph.nodes[id].op != XDC_IR_LOAD || graph.nodes[id].origin.address != f->value_bindings[i].address) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "value-resolution", "named-value", "resolved scalar LOAD was not retained");
                ok = false;
            }
            continue;
        }
        if (id >= graph.node_count || graph.nodes[id].op != XDC_IR_BYTE_JOIN || graph.nodes[id].type.bits != 64 ||
            graph.nodes[id].origin.address != f->value_bindings[i].address) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "value-resolution", "named-value", "resolved private LOAD did not retain its BYTE_JOIN identity");
            ok = false;
        }
    }
    size_t implicit_before = objects.local_count;
    if (ok && (x64 || a64_known || a32_known) && f->dialect == XXDECOMPILER_SOURCE_DISPLAY) ok = source_implicit_slots(&objects, &graph, &stack, &private_memory, width, f, types, r);
    /* Rename-only explicit locals name the recovered implicit slot there. */
    size_t renamed_object[64];
    for (size_t i = 0; i < f->local_count && i < 64; i++) {
        renamed_object[i] = SIZE_MAX;
        if (!ok || f->locals[i].type_ref) continue;
        uint64_t offset = (uint64_t)f->locals[i].stack_offset & xdc_pc_width_mask(width);
        for (size_t q = 0; q < objects.local_count; q++)
            if (objects.locals[q].type == XDC_TYPE_NONE && objects.locals[q].offset == offset) {
                snprintf(objects.locals[q].name, sizeof(objects.locals[q].name), "%s", f->locals[i].name);
                renamed_object[i] = q;
            }
    }
    if (ok && objects.local_count > implicit_before && !hints) {
        xdc_source_local_object found[64];
        size_t found_count = 0;
        for (size_t i = implicit_before; i < objects.local_count; i++) found[found_count++] = objects.locals[i];
        free(named_resolutions);
        source_objects_free(&objects);
        xdc_private_lowering_free(&private_memory);
        xdc_stack_free(&stack);
        xdc_ir_graph_free(&graph);
        return source_decompile(f, options, r, found, found_count, stack_formals);
    }
    if (ok && objects.explicit_count && !xdc_ir_merge_loads(&graph, NULL)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "local-object", graph.error ? graph.error : "redundant load merge");
        ok = false;
    }
    if (ok) ok = source_local_storage(&objects, &graph, &stack, f->dialect == XXDECOMPILER_SOURCE_DISPLAY, f->msvc_c, r);
    if (ok && (x64 || a64_known || a32_known)) {
        const char *error = NULL;
        if (!xdc_fp_unsigned_canonicalize(&graph, x64 ? XDC_X64_FP_STATE : a32_known ? XDC_A32C_FP_STATE : XDC_A64_FP_STATE, 0, NULL, &error)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "floating-idiom", error ? error : "unsigned floating conversion proof");
            ok = false;
        }
    }
    if (ok) {
        xdc_ir_id parameters[31];
        size_t count = 0;
        for (size_t i = 0; i < graph.node_count; i++)
            if (graph.nodes[i].op == XDC_IR_PARAMETER) {
                if (count >= parameter_count) {
                    ok = false;
                    break;
                }
                parameters[count++] = (xdc_ir_id)i;
            }
        if (count != parameter_count) ok = false;
        if (!ok) source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "signature", "source parameter identity mismatch");
        else {
            /* Register locks name the variable of the value the instruction
             * writes: that value, or the PHI it alone feeds (repeatedly). */
            unsigned char *live = f->register_lock_count ? source_live(&graph) : NULL;
            if (f->register_lock_count && !live) {
                source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "value-resolution", "resource-limit", "register lock liveness");
                ok = false;
            }
            for (size_t k = 0; ok && k < f->register_lock_count; k++) {
                const xxdecompiler_source_register_lock *lock = f->register_locks + k;
                const xdc_type_node *type = xdc_type_get(types, xdc_type_unalias(types, lock->type_ref - 1));
                xdc_ir_id value = XDC_IR_NONE;
                for (uint32_t b = 0; b < graph.block_count; b++)
                    if (graph.blocks[b].reachable && graph.blocks[b].address == lock->address && graph.blocks[b].output) {
                        xdc_ir_id out = xdc_ir_resolve(&graph, graph.blocks[b].output[lock->register_index]);
                        if (out < graph.node_count && graph.nodes[out].op != XDC_IR_PHI && graph.nodes[out].origin.address == lock->address) value = out;
                    }
                if (value < graph.node_count && graph.nodes[value].type.bits > type->size * 8 && graph.nodes[value].op == XDC_IR_ZEXT)
                    value = xdc_ir_resolve(&graph, graph.nodes[value].inputs[0]);
                for (unsigned step = 0; value < graph.node_count && step < 64; step++) {
                    size_t uses = 0;
                    xdc_ir_id user = XDC_IR_NONE;
                    for (size_t j = 0; j < graph.node_count; j++) {
                        const xdc_ir_node *n = graph.nodes + j;
                        if (xdc_ir_resolve(&graph, (xdc_ir_id)j) != j || n->block == XDC_IR_NONE || !graph.blocks[n->block].reachable || !live[j]) continue;
                        for (size_t q = 0; q < n->input_count; q++)
                            if (xdc_ir_resolve(&graph, n->inputs[q]) == value) {
                                uses++;
                                user = (xdc_ir_id)j;
                            }
                    }
                    for (uint32_t b = 0; b < graph.block_count; b++)
                        if (graph.blocks[b].reachable && graph.blocks[b].result != XDC_IR_NONE && xdc_ir_resolve(&graph, graph.blocks[b].result) == value) uses += 2;
                    if (uses != 1 || graph.nodes[user].op != XDC_IR_PHI || graph.nodes[user].type.bits != graph.nodes[value].type.bits) break;
                    value = user;
                }
                if (value >= graph.node_count || graph.nodes[value].type.kind != XDC_IR_INTEGER || graph.nodes[value].type.bits != type->size * 8) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "value-resolution", "named-value", "register lock has no written value of its width");
                    ok = false;
                    break;
                }
                named_values[f->value_binding_count + k] = (xdc_source_value_binding){value, lock->type_ref - 1, lock->name};
            }
            free(live);
            xdc_source_callee_binding typed_callees[64];
            xdc_type_id callee_parameters[64][31];
            for (size_t i = 0; i < f->callee_count; i++) {
                const xxdecompiler_source_callee *callee = f->callees + i;
                for (size_t j = 0; j < callee->parameter_count; j++)
                    callee_parameters[i][j] = callee->parameters[j].type.type_ref ? callee->parameters[j].type.type_ref - 1 : XDC_TYPE_NONE;
                xdc_type_id hidden_callee_type;
                bool indirect_callee = !x64 && source_hidden_result(types, callee->return_type, width, &hidden_callee_type);
                typed_callees[i] = (xdc_source_callee_binding){callee->address,      callee->return_type.type_ref ? callee->return_type.type_ref - 1 : XDC_TYPE_NONE,
                                                               callee_parameters[i], callee->parameter_count,
                                                               indirect_callee,      callee->variadic,
                                                               x86_32 && f->msvc_c ? source_convention(f->abi, callee->parameters, callee->parameter_count, callee->stack_pop, callee->xmm_result) : NULL};
            }
            xdc_type_id inferred_result = XDC_TYPE_NONE;
            if (!hidden_result && !f->return_type.type_ref) source_argument_types(&objects, &graph, f, types, typed_callees, f->callee_count, &inferred_result);
            xdc_source_print_options print = {f->name,
                                              return_type,
                                              parameters,
                                              count,
                                              f->dialect == XXDECOMPILER_SOURCE_DISPLAY ? XDC_SOURCE_DISPLAY : XDC_SOURCE_EXECUTABLE,
                                              limits.max_output_bytes,
                                              types,
                                              objects.types,
                                              objects.type_count,
                                              private_memory.private_store,
                                              !hidden_result && f->return_type.type_ref ? f->return_type.type_ref - 1 : inferred_result,
                                              objects.globals,
                                              f->global_count,
                                              objects.locals,
                                              objects.local_count,
                                              stack.uses_redzone ? stack.frame.size : stack.peak_bytes,
                                              typed_callees,
                                              f->callee_count,
                                              named_values,
                                              f->value_binding_count + f->register_lock_count,
                                              private_memory.phis,
                                              private_memory.phi_count,
                                              {f->table_regions, f->readonly_regions},
                                              {f->table_count, f->readonly_count},
                                              NULL,
                                              NULL,
                                              0};
            if (x86_32 && f->msvc_c) print.convention = source_convention(f->abi, f->parameters, f->parameter_count, own.stack_pop, own.float_bits && return_type.kind == XDC_IR_FLOAT && f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL);
            print.terminate_labels = f->msvc_c;
            print.exact_negation = f->msvc_c;
            print.arguments_at_stack = a32_known;
            if (f->msvc_c && x86_32 && (f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL || f->abi >= XXDECOMPILER_SOURCE_ABI_X86_BORLAND)) {
                unsigned count;
                const unsigned *order = source_x86_registers(f->abi, &count);
                for (unsigned i = 0; i < count; i++) print.argument_registers |= 1u << order[i];
            } else if (f->msvc_c && !x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS)
                print.argument_registers = 1u << 1 | 1u << 2 | 1u << 8 | 1u << 9;
            print.comments = f->comments;
            print.comment_count = f->comment_count;
            /* Inlining warnings (Ghidra): a header comment per inlined callee and
             * an instruction comment at each inline site left as a call. */
            const char *header_comments[64];
            char header_text[64][160];
            size_t header_count = 0;
            xxdecompiler_source_comment all_comments[128];
            size_t all_comment_count = 0;
            for (size_t i = 0; i < f->callee_count && i < 64; i++)
                if ((inlined_callees >> i) & 1) {
                    snprintf(header_text[header_count], sizeof(header_text[0]), "WARNING: Inlined function: %s", f->callees[i].name);
                    header_comments[header_count] = header_text[header_count];
                    header_count++;
                }
            if (refused_inline_count) {
                for (size_t i = 0; i < f->comment_count; i++) all_comments[all_comment_count++] = f->comments[i];
                for (size_t i = 0; i < refused_inline_count && all_comment_count < 64; i++)
                    all_comments[all_comment_count++] = (xxdecompiler_source_comment){refused_inline[i], "WARNING: Could not inline here"};
                print.comments = all_comments;
                print.comment_count = all_comment_count;
            }
            print.header_comments = header_comments;
            print.header_comment_count = header_count;
            print.standard_types = limits.syntax == XXDECOMPILER_SYNTAX_PSEUDO_C;
            static const char *const x64_names[16] = {"RAX", "RCX", "RDX", "RBX", "RSP", "RBP", "RSI", "RDI", "R8", "R9", "R10", "R11", "R12", "R13", "R14", "R15"};
            static const char *const x86_names[8] = {"EAX", "ECX", "EDX", "EBX", "ESP", "EBP", "ESI", "EDI"};
            if (x64) {
                print.register_names = x86_32 ? x86_names : x64_names;
                print.register_name_count = x86_32 ? 8 : 16;
                if (f->machine) print.register_names = xdc_source_machine_registers(f, &print.register_name_count);
                print.byte_swap_macros = f->machine && xdc_source_machine_big_endian(f);
            }
            xdc_source_union_facet facets[64];
            for (size_t i = 0; i < f->union_facet_count; i++)
                facets[i] = (xdc_source_union_facet){f->union_facets[i].address, xdc_type_unalias(types, f->union_facets[i].type_ref - 1), f->union_facets[i].field};
            print.union_facets = facets;
            print.union_facet_count = f->union_facet_count;
            print.labels = f->labels;
            print.label_count = f->label_count;
            /* SysV x64 DISPLAY: when every integer argument register is a
             * formal, contiguous caller-area objects from +8 are the next
             * parameters (Ghidra accepts a stack parameter only after all
             * earlier ones), named param_7, param_8, ... */
            size_t formal_objects[16];
            size_t stack_formal_count = 0;
            static const unsigned sysv_integer[6] = {7, 6, 2, 1, 8, 9};
            bool all_registers = !stack_formal_object_count && x64 && f->dialect == XXDECOMPILER_SOURCE_DISPLAY && f->parameters && f->parameter_count == 6 && count == 6;
            for (size_t i = 0; all_registers && i < 6; i++)
                if (f->parameters[i].register_index != sysv_integer[i]) all_registers = false;
            for (size_t k = 0; all_registers && k < 16; k++) {
                size_t found = SIZE_MAX;
                for (size_t q = 0; q < objects.local_count; q++)
                    if (objects.locals[q].type != XDC_TYPE_NONE && !objects.locals[q].count && objects.locals[q].offset == 8 + 8 * k && objects.locals[q].size <= 8)
                        found = q;
                if (found == SIZE_MAX) break;
                snprintf(objects.locals[found].name, sizeof(objects.locals[found].name), "param_%zu", 7 + k);
                formal_objects[stack_formal_count++] = found;
            }
            if (stack_formal_object_count) {
                memcpy(formal_objects, stack_formal_objects, stack_formal_object_count * sizeof(*formal_objects));
                stack_formal_count = stack_formal_object_count;
            }
            print.stack_parameters = formal_objects;
            print.stack_parameter_count = stack_formal_count;
            /* SLEIGH x86-64 register offsets: RAX..RDI at 8-byte steps, R8.. from
             * 0x80, XMM registers after every general register. */
            uint64_t keys[31];
            if (x64 && f->parameters && f->parameter_count == count) {
                for (size_t i = 0; i < count; i++) {
                    unsigned reg = f->parameters[i].register_index;
                    keys[i] = reg >= XXDECOMPILER_SOURCE_X64_XMM0 ? UINT64_C(0x1200) + (uint64_t)(reg - XXDECOMPILER_SOURCE_X64_XMM0) * 0x40
                              : reg < 8                           ? (uint64_t)reg * 8
                                                                  : UINT64_C(0x80) + (uint64_t)(reg - 8) * 8;
                }
                print.parameter_keys = keys;
            }
            (void)xdc_source_print(&graph, &print, r);
            /* Synthetic inlining warnings are not caller comments. */
            if (f->comment_count < 64) r->source_comment_used_mask &= (UINT64_C(1) << f->comment_count) - 1;
            /* Object indices back to input order (typed, then rename-only). */
            uint64_t used = r->source_local_used_mask, mapped = 0;
            for (size_t j = 0; j < objects.explicit_count && j < 64; j++)
                if (used & (UINT64_C(1) << j)) mapped |= UINT64_C(1) << objects.explicit_source[j];
            for (size_t i = 0; i < f->local_count && i < 64; i++)
                if (renamed_object[i] < 64 && (used & (UINT64_C(1) << renamed_object[i]))) mapped |= UINT64_C(1) << i;
            r->source_local_used_mask = mapped;
        }
    }
    if (r->status == XXDECOMPILER_OK && f->register_lock_count) {
        uint64_t locks = ((UINT64_C(1) << f->register_lock_count) - 1) << f->value_binding_count;
        if ((r->source_value_used_mask & locks) != locks) {
            xxdecompiler_result_free(r);
            source_error(r, XXDECOMPILER_UNSUPPORTED, "source-lowering", "named-value", "not every register lock named its variable");
        } else r->source_value_used_mask &= ~locks;
    }
    if (r->status == XXDECOMPILER_OK && f->value_binding_count) {
        uint64_t expected = f->value_binding_count == 64 ? UINT64_MAX : (UINT64_C(1) << f->value_binding_count) - 1;
        if (r->source_value_used_mask != expected) {
            xxdecompiler_result_free(r);
            source_error(r, XXDECOMPILER_UNSUPPORTED, "source-lowering", "named-value", "not every locked root was observably materialized");
        } else {
            r->source_value_resolutions = named_resolutions;
            r->source_value_resolution_count = f->value_binding_count;
            named_resolutions = NULL;
        }
    }
    if (r->status == XXDECOMPILER_OK && f->union_facet_count) {
        uint64_t expected = f->union_facet_count == 64 ? UINT64_MAX : (UINT64_C(1) << f->union_facet_count) - 1;
        if (r->source_facet_used_mask != expected) {
            xxdecompiler_result_free(r);
            source_error(r, XXDECOMPILER_UNSUPPORTED, "source-lowering", "union-facet", "not every union facet selected its field");
        }
    }
    if (r->status == XXDECOMPILER_OK) r->source_table_used_mask = table_used_mask;
    free(named_resolutions);
    source_objects_free(&objects);
    xdc_private_lowering_free(&private_memory);
    xdc_stack_free(&stack);
    xdc_ir_graph_free(&graph);
    return r->status;
#endif
}
#else
xxdecompiler_status xdc_decompile_source_function(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    (void)options;
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    return xdc_fail(result, function ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_INVALID_ARGUMENT, 0,
                    function ? "source backends are disabled" : "missing function descriptor");
}
#endif
