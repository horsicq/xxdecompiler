/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_source.h>
#include <xxdecompiler/xxdecompiler_eh.h>
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_x86_decode.h"
#endif
#include "xxdecompiler_internal.h"
#include <xxdecompiler/xxdecompiler_prototypes.h>
#include "xxdecompiler_assembly.h"
#include <inttypes.h>
#include <limits.h>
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
#include "xxdecompiler_call_arguments.h"
#include "xxdecompiler_variadic_body.h"
#include "xxdecompiler_pseudoc_x64_calls.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include "xxdecompiler_pseudoc_x86_handler.h"
#include "xxdecompiler_pseudoc_arm64_calls.h"
#include "xxdecompiler_pseudoc_risc.h"
#include "xxdecompiler_pseudoc_arm32_calls.h"
#include "xxdecompiler_pseudoc_demand.h"
#include "xxdecompiler_pseudoc_print.h"
#include "xxdecompiler_pseudoc_rawprint.h"
#include "xxdecompiler_pseudoc_returns.h"
#include "xxdecompiler_pseudoc_readonly.h"
#include "xxdecompiler_pseudoc_signature.h"
#include "xxdecompiler_pseudoc_intrinsic.h"
#include "xxdecompiler_pseudoc_narrow.h"
#include "xxdecompiler_pseudoc_fp_return.h"
#include "xxdecompiler_pseudoc_fp_unsigned.h"
#include "xxdecompiler_types_internal.h"
#include "xxdecompiler_pseudoc_private.h"
#include "xxdecompiler_pseudoc_summary.h"
#include "xxdecompiler_pseudoc_abi.h"
#include "xxdecompiler_pseudoc_named_values.h"
#include "xxdecompiler_source_machine.h"
#include "xxdecompiler_source_small8.h"
#include "xxdecompiler_source_cpp.h"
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
static bool source_name_with_limit(const char *name, size_t limit)
{
    if (!name || !*name) return false;
    size_t length = 0;
    while (length <= limit && name[length]) length++;
    return length <= limit;
}
static bool source_name(const char *name)
{
    return source_name_with_limit(name, 1024);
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
    xxdecompiler_type_kind kind = type.kind == XDC_IR_FLOAT ? (type.bits == 80 ? XXDECOMPILER_TYPE_F10 : type.bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8)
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
        xdc_x64_callee indirect[64], call_sites[64];
        xdc_x64_parameter site_parameters[64][31];
    } x64;
    struct {
        xdc_arm32_parameter parameters[31], call_parameters[64][31];
        xdc_arm32_callee callees[64];
        xdc_arm32c_callee c_callees[64], indirect[64]; /* Code a C compiler made. */
        xdc_arm32_parameter indirect_parameters[64][8], site_parameters[64][31];
        xdc_arm32c_callee call_sites[64];
    } a32;
    struct {
        xdc_arm64_parameter parameters[31], call_parameters[64][31];
        xdc_arm64_callee callees[64];
        xdc_arm64_flow_override overrides[128];
        xdc_arm64_callee indirect[64], call_sites[64];
        uint64_t direct_sites[64][2];
        xdc_arm64_parameter indirect_parameters[64][31], site_parameters[64][31];
    } a64;
} source_bindings;
/* Real mode: a long, which is returned in DX:AX. */
static bool source_four_bytes(xxdecompiler_source_type t)
{
    return !t.type_ref && !t.is_pointer && (t.kind == XXDECOMPILER_TYPE_I4 || t.kind == XXDECOMPILER_TYPE_U4);
}
static const char source_half_text[] = "prototype assumed: a value used after this call may be the upper half of its result";
static const char source_stack_text[] = "prototype assumed: contiguous stack stores are integer arguments";
static const char source_assumed_text[] = "prototype assumed: an unused argument of this function may be missing in this call";
static bool source_wider_type(xxdecompiler_source_type *t)
{
    if (t->is_pointer || t->type_ref || (t->kind != XXDECOMPILER_TYPE_I4 && t->kind != XXDECOMPILER_TYPE_U4)) return false;
    t->kind = t->kind == XXDECOMPILER_TYPE_I4 ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_U8;
    return true;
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
    /* The scanner sees a read even when the body later discards every
     * bit. A proven save alone does not demand an argument. Any use
     * beyond preservation still contributes to the inferred signature. */
    for (unsigned i = 1; i < 4; i++)
        if ((own->gpr_bits[i] && (real || !(own->saved >> i & 1))) || (i == 2 && own->result_bits == (real ? 32u : 64u))) mask &= ~(UINT64_C(1) << i);
    return mask;
}
/* 32-bit Watcom hands the address of a structure result over in ESI, beside
 * the convention's own arguments, and gets it back in EAX. A body whose every
 * path is read and that takes the incoming ESI has that argument, whatever it
 * is: it is the first one here, and the text says where it is passed. */
enum { SOURCE_X86_ESI = 6 };
static bool source_x86_takes_esi(xxdecompiler_source_abi abi, const xdc_x86_callee_contract *contract)
{
    return contract->complete && contract->gpr_bits[SOURCE_X86_ESI] == 32 &&
           (abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM || abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC || abi == XXDECOMPILER_SOURCE_ABI_X86_CDECL);
}
static bool source_x86_is_argument(xxdecompiler_source_abi abi, unsigned reg)
{
    unsigned count;
    const unsigned *order = source_x86_registers(abi, &count);
    for (unsigned i = 0; i < count; i++)
        if (order[i] == reg) return true;
    return false;
}
/* GCC gives a function only its file calls the arguments in EAX, EDX and ECX,
 * whatever convention the program is compiled with. */
static bool source_x86_regparm(xxdecompiler_source_abi abi, const xdc_x86_callee_contract *body)
{
    if (abi != XXDECOMPILER_SOURCE_ABI_X86_MSVC && abi != XXDECOMPILER_SOURCE_ABI_X86_STDCALL && abi != XXDECOMPILER_SOURCE_ABI_X86_CDECL) return false;
    return body->gpr_bits[0] && !body->gpr_bits[3] && !body->stack_pop;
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
#if XXDECOMPILER_ENABLE_X86
/* What the body itself says about its registers, for the lifter. */
/* /Gr and /Gv: the first two words that fit go in ECX and EDX. */
static bool source_takes_ecx(const xxdecompiler_source_function *f)
{
    return f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL;
}
static void source_own_inputs(const xxdecompiler_source_function *f, xdc_x86_callee_contract *own, bool x86_32, bool x86_16, xdc_x64_input *input)
{
    input->room = NULL;
    input->room_count = 0;
    input->undefined_registers = 0;
    input->saved_registers = 0;
    /* A byte argument whose register the body fills in further is the whole
     * register: the bytes in between stay what the caller had there. */
    for (unsigned i = 0; f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !x86_16 && f->msvc_c && i < 4; i++)
        if ((own->patched >> i & 1) && own->gpr_bits[i]) own->gpr_bits[i] = 32;
    /* A register the body reads somewhere as an argument is one at the
     * push too: only an ABI-undefined register's push is mere room. */
    if (x86_32 && !own->gpr_bits[0] && !own->gpr_bits[1] && !own->gpr_bits[2]) {
        input->room = own->room;
        input->room_count = own->room_count;
    } else if (own->room_eax || own->room_output) {
        /* Calls fill output words even when ECX itself is an argument. */
        size_t kept = 0;
        for (unsigned i = 0; i < own->room_count; i++)
            if ((own->room_eax | own->room_output) >> i & 1) own->room[kept++] = own->room[i];
        input->room = own->room;
        input->room_count = kept;
    }
    if (x86_32)
        for (unsigned i = 0; i < 3; i++) {
            /* What an unused argument leaves in the result is its value. */
            bool parameter = false;
            for (size_t k = 0; f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !f->infer_signature && k < f->parameter_count; k++) parameter = parameter || f->parameters[k].register_index == i;
            if (!own->gpr_bits[i] && !parameter && (!i || f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM)) input->undefined_registers |= 1u << i;
        }
    if (x86_16 && !own->gpr_bits[3] && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM) input->undefined_registers |= 1u << 3;
    /* The inference above this pass proved that no result, store or call
     * depends on what such a register held. */
    if (x86_32 && !x86_16 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !f->infer_signature && !f->machine)
        for (unsigned i = 0; i < 4; i++) {
            bool parameter = own->gpr_bits[i] != 0;
            for (size_t k = 0; k < f->parameter_count; k++) parameter = parameter || f->parameters[k].register_index == i;
            if (!parameter && (own->saved >> i & 1)) input->saved_registers |= 1u << i;
        }
}
#endif
/* C calls on x86-32 can bind sixteen entries to as many as 32 stack words.
 * ARM32's limit of fourteen register parameters does not apply to them. */
enum { SOURCE_X86_CALL_PARAMETERS = 16 };
static bool source_parameters(const xxdecompiler_source_parameter *parameters, size_t count, const xdc_type_graph *types, unsigned width, bool callee,
                              bool integer8_arguments, bool microsoft, xdc_arm32_parameter *a32, xdc_arm64_parameter *a64, xdc_x64_parameter *x64, xxdecompiler_result *r)
{
    const unsigned limit = width == 64 ? 31u : x64 && callee ? SOURCE_X86_CALL_PARAMETERS : 14u;
    if (count > limit || (count && !parameters)) {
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
        bool slot = (x64 || a32 || a64) && callee && p->register_index >= XXDECOMPILER_SOURCE_X64_STACK0 + (microsoft ? 4 : 0) &&
                    p->register_index <= (x64 && width == 32 ? XXDECOMPILER_SOURCE_X86_STACK31 : XXDECOMPILER_SOURCE_X64_STACK15);
        if ((!xmm && !slot &&
             p->register_index >= (x64           ? 16u
                                   : a64         ? 31u
                                                 : 15u)) ||
            (x64 && p->register_index == 4) || (a32 && p->register_index == 13) || (x64 && width == 32 && !slot && !(xmm ? p->register_index < XXDECOMPILER_SOURCE_X64_XMM0 + 6 : p->register_index <= 3 || p->register_index == 6 || (callee && p->register_index == 7))) ||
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
        } else if (x64 && callee && slot && width == 16 && source_four_bytes(p->type) && p->register_index < XXDECOMPILER_SOURCE_X64_STACK15) {
            type = (xdc_ir_type){32, XDC_IR_INTEGER, p->type.kind == XXDECOMPILER_TYPE_I4, 0, false};
        } else if (x64 && callee && slot && width == 32 && source_eight_bytes(p->type)) {
            type = (xdc_ir_type){64, XDC_IR_INTEGER, p->type.kind == XXDECOMPILER_TYPE_I8, 0, false}; /* Two words of the stack. */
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
        /* A callee's floating argument may also be a word of the stack or, for
         * the variable ones of ARM64 and RISC-V, a general register. */
        const bool elsewhere = callee && type.kind == XDC_IR_FLOAT && !xmm && (slot || a64);
        if (x87 ? !slot : !elsewhere && (type.kind == XDC_IR_FLOAT) != xmm) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-type", "floating-point parameter ABI placement");
            return false;
        }
        if (callee && type.bits == 1) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "Boolean callee argument canonical-byte proof");
            return false;
        }
        const uint16_t structure = x64 && callee && width == 16 ? p->structure16_bytes : 0;
        if (structure && (i >= 8 || p->register_index != XXDECOMPILER_SOURCE_X64_STACK0 + i ||
                          structure > INT16_MAX || structure % 2 || type.kind != XDC_IR_INTEGER || type.bits != 16)) {
            source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid 16-bit structure argument");
            return false;
        }
        if (x64) x64[i] = (xdc_x64_parameter){xmm ? XDC_X64_XMM0 + p->register_index - XXDECOMPILER_SOURCE_X64_XMM0 : p->register_index, type, p->name, callee && !xmm && p->unread, structure};
        else if (a64) a64[i] = (xdc_arm64_parameter){xmm ? XDC_A64_V0 + p->register_index - XXDECOMPILER_SOURCE_X64_XMM0 : slot ? XDC_A64_STACK + p->register_index - XXDECOMPILER_SOURCE_X64_STACK0 : p->register_index, type, p->name};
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
              xdc_readonly_apply_slots(&graph, function->readonly_regions, function->readonly_count, 64, 0, function->function_slot, function->data_context, &error);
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
    uint64_t ends[64]; /* Addresses handed out where no variable may begin. */
    size_t end_count;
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
static xdc_ir_id source_offset_width(const xdc_ir_graph *g, xdc_ir_id id, uint64_t *offset, unsigned depth, unsigned bits)
{
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 32) return XDC_IR_NONE;
    const xdc_ir_node *n = g->nodes + id;
    if ((n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) && n->input_count == 2 && n->type.bits == bits) {
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ir_node *c = g->nodes + xdc_ir_resolve(g, n->inputs[side]);
            if (!(c->op == XDC_IR_CONSTANT || (c->facts_reached && xdc_pc_bits_constant(c->facts))) || (side == 0 && n->op == XDC_IR_SUB)) continue;
            uint64_t k = c->op == XDC_IR_CONSTANT ? c->immediate : c->facts.value;
            xdc_ir_id base = source_offset_width(g, n->inputs[side ^ 1], offset, depth + 1, bits);
            if (base != XDC_IR_NONE) *offset = n->op == XDC_IR_ADD ? *offset + k : *offset - k;
            return base;
        }
        return id;
    }
    if (n->op == XDC_IR_COPY && n->input_count == 1 && g->nodes[n->inputs[0]].type.bits == bits) return source_offset_width(g, n->inputs[0], offset, depth + 1, bits);
    *offset = 0;
    return id;
}
static xdc_ir_id source_offset_base(const xdc_ir_graph *g, xdc_ir_id id, uint64_t *offset, unsigned depth)
{
    return source_offset_width(g, id, offset, depth, 64);
}
#if XXDECOMPILER_ENABLE_X86
/* The caller's return PC is an incoming value, never a local or a formal.
 * Recognize only exact native-word reads from entry SP. Leave every write
 * to the stack proof, where the return slot remains outside the frame. */
static bool source_return_address(xdc_ir_graph *g, unsigned bits)
{
    const xdc_ir_id sp = xdc_ir_resolve(g, g->initial[XDC_X64_SP]);
    bool changed = false;
    for (size_t i = 0; i < g->node_count; ++i) {
        xdc_ir_node *n = g->nodes + i;
        uint64_t offset = 0;
        if (n->op != XDC_IR_LOAD || n->type.kind != XDC_IR_INTEGER || n->type.bits != bits ||
            n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || (n->effects & XDC_IR_EFFECT_VOLATILE) ||
            source_offset_width(g, n->inputs[1], &offset, 0, bits) != sp || (offset & xdc_pc_width_mask(bits))) continue;
        n->op = XDC_IR_RETURN_ADDRESS;
        n->effects = 0;
        free(n->inputs);
        n->inputs = NULL;
        n->input_count = 0;
        changed = true;
    }
    return !changed || xdc_ir_refresh(g);
}
#endif
/* A caller-formed dynamic object passed unchanged supplies a
 * pointer even if the register scan could only see its width. */
static void source_dynamic_calls(const xxdecompiler_source_function *f, xdc_ir_graph *g, xdc_ir_id allocation)
{
    for (size_t j = 0; j < f->callee_count; ++j) {
        const xxdecompiler_source_callee *c = f->callees + j;
        if (!c->require_prepared_arguments) continue;
        uint32_t aliases = UINT32_MAX;
        for (size_t k = 0; k < g->node_count; k++) {
            const xdc_ir_node *call = g->nodes + k;
            if (call->op != XDC_IR_CALL || call->indirect_call || call->immediate != c->address) continue;
            for (size_t a = 1; a < call->input_count && a <= 32; a++)
                if (xdc_ir_resolve(g, call->inputs[a]) != allocation) aliases &= ~(1u << (a - 1));
        }
        for (size_t k = 0; k < g->node_count; k++) {
            xdc_ir_node *call = g->nodes + k;
            if (call->op != XDC_IR_CALL || call->indirect_call || call->immediate != c->address) continue;
            for (size_t a = 1; a < call->input_count && a <= 32; a++)
                if (aliases >> (a - 1) & 1) call->inputs[a] = allocation;
        }
    }
}
/* A longjmp resumes at this call with a new result and potentially
 * changed memory. Ordinary SSA is sufficient only when the continuation
 * cannot read stale memory. Keep the call as a memory barrier, require a
 * private frame and refuse changed slots or external loads on either path. */
static bool source_context_returns(const xdc_ir_graph *g, const xdc_stack_proof *stack)
{
    uint32_t start = XDC_IR_NONE;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->intrinsic != XDC_INTRINSIC_SETJMP || n->block >= g->block_count || !g->blocks[n->block].reachable) continue;
        if (start != XDC_IR_NONE || n->input_count != 2 || n->indirect_call) return false;
        start = n->block;
    }
    if (start == XDC_IR_NONE) return true;
    xdc_memory memory = {0};
    unsigned char *seen = calloc(g->block_count, 1);
    uint32_t *queue = calloc(g->block_count, sizeof(*queue));
    bool ok = seen && queue && xdc_memory_init_with_frames(&memory, g, NULL, 0, stack->has_frame ? &stack->frame : NULL, stack->has_frame ? 1 : 0, 0) &&
              !memory.stack_escaped;
    size_t count = 0;
    if (ok) queue[count++] = start;
    for (size_t i = 0; ok && i < count; i++) {
        const xdc_ir_block *block = g->blocks + queue[i];
        for (unsigned j = 0; j < block->successor_count; j++) {
            const uint32_t next = block->successors[j];
            if (next == start) { ok = false; break; }
            if (!seen[next]) seen[next] = 1, queue[count++] = next;
        }
    }
    xdc_ir_id stores[32];
    unsigned writes = 0;
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || n->block >= g->block_count || !seen[n->block]) continue;
        if (writes == 32 || !xdc_stack_get_access(stack, (xdc_ir_id)i)) ok = false;
        else stores[writes++] = (xdc_ir_id)i;
    }
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD || n->block >= g->block_count || !seen[n->block]) continue;
        const xdc_stack_access *load = xdc_stack_get_access(stack, (xdc_ir_id)i);
        if (!load) {
            ok = false;
            break;
        }
        /* Spilling the result is harmless if the spill is repeated before
         * every read, including the second time through the continuation. */
        for (unsigned j = 0; j < writes; j++) {
            const xdc_stack_access *store = xdc_stack_get_access(stack, stores[j]);
            if (store->offset - load->offset >= load->bytes && load->offset - store->offset >= store->bytes) continue;
            const uint32_t writer = g->nodes[stores[j]].block;
            if (writer == n->block || !xdc_ir_dominates(g, start, writer) || !xdc_ir_dominates(g, writer, n->block)) ok = false;
        }
    }
    xdc_memory_free(&memory);
    free(seen);
    free(queue);
    return ok;
}

/* A reload of a saved local address can feed a write back to the same
 * loop. Prove the slot invariant without assuming that write is disjoint:
 * one dominating definition, every other write either static storage,
 * another stack slot, or through this very pointer to a separate slot. */
static bool source_local_pointer(xdc_ir_graph *g, const xdc_stack_proof *stack)
{
    const unsigned bits = stack->address_bits;
    const uint64_t mask = xdc_pc_width_mask(bits);
    uint64_t through_bytes = 0;
    const xdc_stack_access *slot = NULL;
    const xdc_ir_node *definition = NULL;
    for (size_t i = 0; i < g->node_count; ++i) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (n->op == XDC_IR_CALL || (n->effects & XDC_IR_EFFECT_UNKNOWN)) return false;
        if (n->op != XDC_IR_STORE || stack->accesses[i].allocated) continue;
        const xdc_ir_node *address = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
        if (address->op == XDC_IR_CONSTANT || xdc_pc_bits_constant(address->facts)) continue;
        uint64_t delta = 0;
        xdc_ir_id load = source_offset_width(g, n->inputs[1], &delta, 0, bits);
        if (load >= g->node_count || g->nodes[load].op != XDC_IR_LOAD || g->nodes[load].type.kind != XDC_IR_INTEGER ||
            (g->nodes[load].effects & ~XDC_IR_EFFECT_READ)) return false;
        const unsigned width = g->nodes[n->inputs[2]].type.bits;
        /* x86 may write a doubleword in two halves, [p] and [p+4]. */
        if (!width || width % 8 || delta > (mask >> 1) - width / 8) return false;
        if (delta + width / 8 > through_bytes) through_bytes = delta + width / 8;
        const xdc_stack_access *a = stack->accesses + load;
        if (!a->allocated || a->bytes != bits / 8 || (slot && slot->offset != a->offset)) return false;
        slot = a;
    }
    if (!slot) return false;
    for (size_t i = 0; i < g->node_count; ++i) {
        const xdc_ir_node *n = g->nodes + i;
        const xdc_stack_access *a = stack->accesses + i;
        if (n->op != XDC_IR_STORE || !a->allocated) continue;
        if (((a->offset - slot->offset) & mask) >= slot->bytes && ((slot->offset - a->offset) & mask) >= a->bytes) continue;
        if (definition || a->offset != slot->offset || a->bytes != slot->bytes || (n->effects & ~XDC_IR_EFFECT_WRITE)) return false;
        definition = n;
    }
    if (!definition || g->nodes[definition->inputs[2]].type.kind != XDC_IR_INTEGER) return false;
    uint64_t offset = 0;
    if (source_offset_width(g, definition->inputs[2], &offset, 0, bits) != stack->root) return false;
    offset &= mask;
    if (!(offset >> (bits - 1)) || through_bytes > ((0 - offset) & mask) ||
        ((offset - slot->offset) & mask) < slot->bytes || ((slot->offset - offset) & mask) < through_bytes) return false;
    for (size_t i = 0; i < g->node_count; ++i) {
        const xdc_ir_node *n = g->nodes + i;
        const xdc_stack_access *a = stack->accesses + i;
        if (n->op == XDC_IR_LOAD && a->allocated && a->offset == slot->offset && a->bytes == slot->bytes &&
            (n->block == definition->block || !xdc_ir_dominates(g, definition->block, n->block))) return false;
    }
    for (size_t i = 0; i < g->node_count; ++i) {
        xdc_ir_node *n = g->nodes + i;
        const xdc_stack_access *a = stack->accesses + i;
        if (n->op != XDC_IR_LOAD || !a->allocated || a->offset != slot->offset || a->bytes != slot->bytes ||
            n->type.kind != XDC_IR_INTEGER || (n->effects & ~XDC_IR_EFFECT_READ)) continue;
        n->op = XDC_IR_COPY;
        n->inputs[0] = definition->inputs[2];
        n->input_count = 1;
        n->effects = 0;
    }
    return true;
}
/* Both ABIs align the incoming frame to at least four bytes. A compiler
 * may OR the two low index bits into such an address instead of adding.
 * SPARC has already removed the register bias in the lifter. */
static void source_stack_or_index(xdc_ir_graph *g, unsigned bits)
{
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_OR || n->input_count != 2 || n->type.bits != bits) continue;
        for (unsigned side = 0; side < 2; side++) {
            const xdc_ir_node *index = g->nodes + xdc_ir_resolve(g, n->inputs[side]);
            if (index->op != XDC_IR_AND || index->input_count != 2) continue;
            uint64_t offset = 0;
            const xdc_ir_id base = source_offset_width(g, n->inputs[side ^ 1], &offset, 0, bits);
            if (base >= g->node_count || g->nodes[base].op != XDC_IR_STACK_ADDRESS) continue;
            for (unsigned k = 0; k < 2; ++k) {
                const xdc_ir_node *mask = g->nodes + xdc_ir_resolve(g, index->inputs[k]);
                if (mask->op == XDC_IR_CONSTANT && mask->immediate <= 3 && !(mask->immediate & offset)) n->op = XDC_IR_ADD;
            }
        }
    }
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
    for (size_t i = 0; i < f->global_count; i++) {
        objects->globals[i] = (xdc_source_global_binding){f->globals[i].address, f->globals[i].type_ref - 1, f->globals[i].name, f->globals[i].function_scope, false};
        for (size_t j = 0; j < f->tls_literal_count; ++j)
            if (f->tls_literals[j].object == f->globals[i].address) objects->globals[i].tls = true;
    }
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
 * a neighbouring variable still reaches the same bytes.
 *
 * origin: how far above the incoming stack pointer the body has variables of
 * its own (Windows x64: 0x28, the end of the room for the register arguments;
 * the return address, at 0, is part of no object). Depths count from there. */
static unsigned char *source_live(const xdc_ir_graph *g);
/* A direct load or store in this function's own frame: how far below the origin it begins, and its size. */
static bool source_own_access(const xdc_ir_graph *g, const xdc_stack_proof *stack, size_t i, uint64_t origin, unsigned width, uint64_t *depth, uint64_t *bytes)
{
    const xdc_ir_node *n = g->nodes + i;
    if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || !stack->accesses[i].allocated) return false;
    const uint64_t at = stack->accesses[i].offset;
    if (!(at >> (width - 1) & 1) && !(origin && at >= width / 8 && at < origin)) return false;
    *depth = (origin - at) & xdc_pc_width_mask(width);
    *bytes = (n->op == XDC_IR_STORE ? g->nodes[n->inputs[2]].type.bits : n->type.bits) / 8;
    return true;
}
/* How an access goes on from a pointer this function got back from memory or
 * a call, which may be one it handed out itself: not at all, further up only
 * (SOURCE_BEYOND), or perhaps down as well (SOURCE_BEFORE). The address handed
 * out is then not where its object begins, or the next one not where it ends. */
enum { SOURCE_BEYOND = 1, SOURCE_BEFORE = 2 };
/* How far below the frame address in ADDRESS its index begins: (k * 4 - 8) + (ESP + 8). */
static bool source_index_has_frame(const xdc_ir_graph *g, xdc_ir_id id, unsigned depth)
{
    const xdc_ir_node *const n = g->nodes + (id = xdc_ir_resolve(g, id));
    if (n->op == XDC_IR_STACK_ADDRESS) return true;
    if (n->op == XDC_IR_PHI && depth <= 8) { /* A pointer that begins in the frame and steps by constants. */
        bool begins = false;
        for (size_t i = 0; i < n->input_count; i++) {
            xdc_ir_id from = xdc_ir_resolve(g, n->inputs[i]);
            for (unsigned hops = 0; hops < 8 && from != id && g->nodes[from].op != XDC_IR_STACK_ADDRESS; hops++) {
                const xdc_ir_node *const step = g->nodes + from;
                if (step->op != XDC_IR_ADD && step->op != XDC_IR_SUB) return false;
                const bool constant = xdc_pc_bits_constant(g->nodes[xdc_ir_resolve(g, step->inputs[1])].facts);
                if (!constant && step->op == XDC_IR_SUB) return false;
                if (!constant && !xdc_pc_bits_constant(g->nodes[xdc_ir_resolve(g, step->inputs[0])].facts)) return false;
                from = xdc_ir_resolve(g, step->inputs[constant ? 0 : 1]);
            }
            if (from != id && g->nodes[from].op != XDC_IR_STACK_ADDRESS) return false;
            begins = begins || from != id;
        }
        return begins;
    }
    if (depth > 8 || (n->op != XDC_IR_ADD && n->op != XDC_IR_SUB)) return false;
    return source_index_has_frame(g, n->inputs[0], depth + 1) || (n->op == XDC_IR_ADD && source_index_has_frame(g, n->inputs[1], depth + 1));
}
/* What a number may be, as far as its bits show it and it is small. */
static bool source_number_range(const xdc_ir_graph *g, xdc_ir_id id, unsigned depth, int64_t *low, int64_t *high)
{
    const int64_t most = 0x10000;
    const xdc_ir_node *const n = g->nodes + (id = xdc_ir_resolve(g, id));
    const unsigned bits = n->type.bits;
    if (depth > 8 || n->type.kind != XDC_IR_INTEGER || !bits || bits > 64) return false;
    const uint64_t mask = xdc_pc_width_mask(bits), sign = (mask >> 1) + 1;
    if (n->op == XDC_IR_CONSTANT) {
        *low = *high = (int64_t)(((n->immediate & mask) ^ sign) - sign);
        return *low >= -most && *low <= most;
    }
    const uint64_t top = (~n->facts.known | n->facts.value) & mask;
    if (top <= (uint64_t)most) {
        *low = (int64_t)(n->facts.value & n->facts.known & mask), *high = (int64_t)top;
        return true;
    }
    if (n->op == XDC_IR_COPY || n->op == XDC_IR_SEXT || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT) return source_number_range(g, n->inputs[0], depth + 1, low, high) && (n->op != XDC_IR_ZEXT || *low >= 0);
    if (n->input_count != 2) return false;
    int64_t a[2], b[2];
    if (!source_number_range(g, n->inputs[0], depth + 1, a, a + 1) || !source_number_range(g, n->inputs[1], depth + 1, b, b + 1)) return false;
    if (n->op == XDC_IR_ADD) *low = a[0] + b[0], *high = a[1] + b[1];
    else if (n->op == XDC_IR_SUB) *low = a[0] - b[1], *high = a[1] - b[0];
    else if (n->op == XDC_IR_XOR && b[0] == -1 && b[1] == -1) *low = -1 - a[1], *high = -1 - a[0];
    else if ((n->op == XDC_IR_SHL && b[0] == b[1] && b[0] >= 0 && b[0] < 16) || (n->op == XDC_IR_MUL && b[0] == b[1] && b[0] > 0)) {
        const int64_t by = n->op == XDC_IR_SHL ? INT64_C(1) << b[0] : b[0];
        *low = a[0] * by, *high = a[1] * by;
    } else return false;
    return *low >= -most && *high <= most;
}
static uint64_t source_index_below(const xdc_ir_graph *g, xdc_ir_id address, unsigned depth)
{
    const xdc_ir_node *n = g->nodes + (address = xdc_ir_resolve(g, address));
    if (depth > 8 || n->op != XDC_IR_ADD) return 0;
    const bool left = source_index_has_frame(g, n->inputs[0], 0), right = source_index_has_frame(g, n->inputs[1], 0);
    if (left && !right) { /* A loop's pointer plus constants: their sum counts. */
        uint64_t total = 0;
        xdc_ir_id at = address;
        for (unsigned hops = 0; hops < 8 && g->nodes[at].op == XDC_IR_ADD && xdc_pc_bits_constant(g->nodes[xdc_ir_resolve(g, g->nodes[at].inputs[1])].facts); hops++) {
            const uint64_t mask = xdc_pc_width_mask(n->type.bits), sign = (mask >> 1) + 1;
            total += ((g->nodes[xdc_ir_resolve(g, g->nodes[at].inputs[1])].facts.value & mask) ^ sign) - sign;
            at = xdc_ir_resolve(g, g->nodes[at].inputs[0]);
        }
        const int64_t sum = (int64_t)total;
        if (g->nodes[at].op == XDC_IR_PHI) return sum < 0 && sum > -0x10000 ? (uint64_t)-sum : 0;
    }
    if (left == right) return 0;
    const uint64_t further = source_index_below(g, n->inputs[left ? 0 : 1], depth + 1);
    int64_t low, high;
    if (xdc_pc_bits_constant(g->nodes[xdc_ir_resolve(g, n->inputs[left ? 1 : 0])].facts)) {
        /* A displacement right beside the frame address is part of the place already; one behind an index is not. */
        xdc_ir_id place = xdc_ir_resolve(g, n->inputs[left ? 0 : 1]);
        for (unsigned hops = 0; hops < 32 && (g->nodes[place].op == XDC_IR_ADD || g->nodes[place].op == XDC_IR_SUB) && xdc_pc_bits_constant(g->nodes[xdc_ir_resolve(g, g->nodes[place].inputs[1])].facts); hops++)
            place = xdc_ir_resolve(g, g->nodes[place].inputs[0]);
        if (g->nodes[place].op == XDC_IR_STACK_ADDRESS) return further;
    }
    if (source_number_range(g, n->inputs[left ? 1 : 0], 0, &low, &high)) return further + (low < 0 ? (uint64_t)-low : 0);
    n = g->nodes + xdc_ir_resolve(g, n->inputs[left ? 1 : 0]);
    if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || !n->type.bits) return further;
    const xdc_ir_node *by = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
    if (by->op != XDC_IR_CONSTANT && n->op == XDC_IR_ADD) by = g->nodes + xdc_ir_resolve(g, n->inputs[0]);
    if (by->op != XDC_IR_CONSTANT) return further;
    const uint64_t mask = xdc_pc_width_mask(n->type.bits), below = (n->op == XDC_IR_SUB ? by->immediate : 0 - by->immediate) & mask;
    return below && below < 0x10000 ? further + below : further;
}
/* What the body itself put last into the variable of its frame it reads here. */
static bool source_kept_value(xdc_memory *memory, const xdc_ir_graph *g, const xdc_ir_node *load, xdc_ir_id *value)
{
    xdc_memory_address at, to;
    if (!xdc_memory_resolve_address(memory, load->inputs[1], &at) || at.kind != XDC_MEMORY_STACK_RELATIVE) return false;
    xdc_ir_id id = load->inputs[0];
    for (unsigned hops = 0; hops < 16; hops++) {
        const xdc_ir_node *const n = g->nodes + (id = xdc_ir_resolve(g, id));
        if (n->op != XDC_IR_STORE || !xdc_memory_resolve_address(memory, n->inputs[1], &to) || to.kind != at.kind || to.base != at.base) return false;
        const uint64_t bytes = g->nodes[n->inputs[2]].type.bits / 8;
        if (to.offset == at.offset && bytes * 8 == load->type.bits) return *value = n->inputs[2], true;
        if (to.offset - at.offset < load->type.bits / 8 || at.offset - to.offset < bytes) return false;
        id = n->inputs[0];
    }
    return false;
}
/* The call got an address of this frame, and may hand it back. */
static bool source_given_frame(const xdc_ir_graph *g, const xdc_ir_node *call)
{
    for (size_t i = 1; i < call->input_count; i++) {
        xdc_ir_id id = xdc_ir_resolve(g, call->inputs[i]);
        for (unsigned hops = 0; hops < 4 && g->nodes[id].op == XDC_IR_ADD; hops++) id = xdc_ir_resolve(g, g->nodes[id].inputs[0]);
        if (g->nodes[id].op == XDC_IR_STACK_ADDRESS) return true;
    }
    return false;
}
#if XXDECOMPILER_ENABLE_ARM
static bool source_risc_image(const xxdecompiler_source_function *f, xdc_risc_image *image);
static bool source_joined_frame(xdc_ir_graph *g);
#endif
/* A number times an element's size, or its negative: no address. */
static bool source_scaled(const xdc_ir_graph *g, xdc_ir_id id)
{
    for (unsigned hops = 0; hops < 4; hops++) {
        const xdc_ir_node *const n = g->nodes + (id = xdc_ir_resolve(g, id));
        if (n->op == XDC_IR_SHL || n->op == XDC_IR_MUL || n->op == XDC_IR_AND) return true;
        if (n->op == XDC_IR_SUB && xdc_pc_bits_constant(g->nodes[xdc_ir_resolve(g, n->inputs[0])].facts)) return true; /* 0 - x */
        if (n->op != XDC_IR_SEXT && n->op != XDC_IR_ZEXT && n->op != XDC_IR_COPY && n->op != XDC_IR_TRUNC) return false;
        id = n->inputs[0];
    }
    return false;
}
static unsigned source_goes_on(xdc_memory *memory, const xdc_ir_graph *g, xdc_ir_id address)
{
    const uint64_t mask = xdc_pc_width_mask(g->nodes[address].type.bits), sign = (mask >> 1) + 1;
    uint64_t at = 0;
    bool varies = false, down = false, got = false, stack = false;
    xdc_ir_id seen[32], open[32];
    size_t seen_count = 0, count = 0;
    open[count++] = address;
    while (count) {
        const xdc_ir_id id = xdc_ir_resolve(g, open[--count]);
        const xdc_ir_node *n = g->nodes + id;
        size_t k = 0;
        while (k < seen_count && seen[k] != id) k++;
        if (k < seen_count) {
            varies = true; /* It steps in a loop, or two ways lead there. */
            continue;
        }
        if (seen_count == 32) return SOURCE_BEYOND | SOURCE_BEFORE;
        seen[seen_count++] = id;
        if (n->op == XDC_IR_ADD || n->op == XDC_IR_SUB) {
            xdc_ir_id left = xdc_ir_resolve(g, n->inputs[0]), right = xdc_ir_resolve(g, n->inputs[1]);
            if (n->op == XDC_IR_ADD && xdc_pc_bits_constant(g->nodes[left].facts)) {
                const xdc_ir_id constant = left;
                left = right, right = constant;
            }
            if (xdc_pc_bits_constant(g->nodes[right].facts)) at += n->op == XDC_IR_ADD ? g->nodes[right].facts.value : 0 - g->nodes[right].facts.value;
            else {
                /* The pointer is the side that may be of this frame. */
                bool pointer[2] = {false, false};
                if (!xdc_memory_may_be_stack(memory, left, pointer) || !xdc_memory_may_be_stack(memory, right, pointer + 1)) {
                    /* p - k and p + k * 4: P is the pointer. */
                    const bool scaled = source_scaled(g, right), other = source_scaled(g, left);
                    if (n->op != XDC_IR_SUB && scaled == other) return 0;
                    pointer[0] = false, pointer[1] = n->op == XDC_IR_ADD && other;
                }
                if (n->op == XDC_IR_ADD && !pointer[0] && !pointer[1]) pointer[1] = source_scaled(g, left) && !source_scaled(g, right);
                varies = true;
                down = down || n->op == XDC_IR_SUB;
                if (n->op == XDC_IR_ADD && pointer[1] && !pointer[0]) {
                    open[count++] = right;
                    continue;
                }
            }
            open[count++] = left;
        } else if (n->op == XDC_IR_PHI || n->op == XDC_IR_SELECT) {
            for (size_t i = n->op == XDC_IR_SELECT; i < n->input_count; i++) {
                if (count == 32) return SOURCE_BEYOND | SOURCE_BEFORE;
                open[count++] = n->inputs[i];
            }
        } else if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT || (n->op == XDC_IR_EXTRACT && !n->immediate)) open[count++] = n->inputs[0];
        else if (n->op == XDC_IR_LOAD && count < 32 && source_kept_value(memory, g, n, open + count)) count++;
        else if (n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL) {
            bool may = false;
            got = true;
            if ((xdc_memory_may_be_stack(memory, id, &may) ? may : n->op == XDC_IR_CALL) || (n->op == XDC_IR_CALL && source_given_frame(g, n))) stack = true;
        } else if (n->op == XDC_IR_STACK_ADDRESS) return 0; /* Known where it is, or an index into an object. */
    }
    at &= mask;
    if (!got) return 0;
    if ((stack && varies) || (at & sign) || down) return SOURCE_BEYOND | SOURCE_BEFORE;
    return stack && at ? SOURCE_BEYOND : 0;
}
/* A pointer that a loop moves towards lower addresses (p--). */
static bool source_steps_down(const xdc_ir_graph *g, xdc_ir_id address)
{
    for (unsigned hops = 0; hops < 4; hops++) {
        address = xdc_ir_resolve(g, address);
        const xdc_ir_node *const n = g->nodes + address;
        if (n->op == XDC_IR_PHI) {
            for (size_t i = 0; i < n->input_count; i++) {
                const xdc_ir_node *const next = g->nodes + xdc_ir_resolve(g, n->inputs[i]);
                if ((next->op != XDC_IR_ADD && next->op != XDC_IR_SUB) || next->input_count != 2) continue;
                const xdc_ir_node *const by = g->nodes + xdc_ir_resolve(g, next->inputs[1]);
                if (xdc_ir_resolve(g, next->inputs[0]) != address || by->op != XDC_IR_CONSTANT || !by->type.bits) continue;
                const bool negative = by->immediate >> (by->type.bits - 1) & 1;
                if (negative == (next->op == XDC_IR_ADD)) return true;
            }
            return false;
        }
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || n->input_count != 2) return false;
        address = n->inputs[0];
    }
    return false;
}
/* Whether the call gets a number that may be below zero. */
static bool source_any_number(const xdc_ir_graph *g, const xdc_ir_node *site)
{
    for (size_t i = 1; i < site->input_count; i++) {
        const xdc_ir_node *const n = g->nodes + xdc_ir_resolve(g, site->inputs[i]);
        if (n->type.kind != XDC_IR_INTEGER || !n->type.bits || n->op == XDC_IR_STACK_ADDRESS) continue;
        const uint64_t sign = UINT64_C(1) << ((n->type.bits < 32 ? n->type.bits : 32) - 1);
        if (xdc_pc_bits_constant(n->facts) ? (n->facts.value & sign) != 0 : !((n->facts.known & sign) && !(n->facts.value & sign))) return true;
    }
    return false;
}
/* Whether code from `target` on steps down from a pointer that is not the
 * stack's: an address it is handed may then be the end of an array, whose
 * elements lie below it. Read straight on, calls in it included. */
#if XXDECOMPILER_ENABLE_X86
/* Whether a jump behind AT leads back to it or before it, within the body. */
static bool source_loops_over(const xdc_x86_image *image, uint64_t target, uint64_t at)
{
    uint64_t last = at;
    for (unsigned steps = 0; steps < 1024; steps++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) return false;
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) {
            const uint64_t to = d.opcode[0].imm;
            if (to >= target && to <= at) return true;
            if (to > last && to - target < 0x1000) last = to;
            else if (d.name_id == CDISASM_X86_NAME_JMP && at >= last) return false;
        } else if (d.name_id == CDISASM_X86_NAME_RET && at >= last) return false;
        at += length;
    }
    return false;
}
#endif
/* What shows it: a register that is stepped down, which may be a counter; an
 * index the caller hands it, which may be below zero or not; an access below
 * where a register points. */
enum { SOURCE_STEPS = 1, SOURCE_INDEXES = 2, SOURCE_REACHES = 4 };
static unsigned source_goes_below(const xxdecompiler_source_function *f, uint64_t target, unsigned depth)
{
    uint64_t at = target, last = target;
    unsigned how = 0;
    bool back = false; /* It loops: what it indexes with counts up. */
    if (!f->image_code || target < f->image_address || target - f->image_address >= f->image_size) return 0;
#if XXDECOMPILER_ENABLE_X86
    if (f->family == XXDECOMPILER_FAMILY_X86 && f->mode != XXDECOMPILER_X86_16) {
        const bool wide = f->mode == XXDECOMPILER_X86_64;
        bool looped = false;
        unsigned summed = 0, stepped = 0; /* A register with the sum of two, maybe p + k; one just made smaller. */
        unsigned slot_base = 0, loaded = 0; /* Unoptimized: the pointer made smaller stands in the frame; the register it was read into. */
        int64_t slot_at = 0;
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, wide ? 64u : 32u, .cache = f->code_cache};
        for (unsigned steps = 0; steps < 1024; steps++) {
            cdisasm_instruction d;
            const uint32_t length = xdc_x86_decode_at(&image, at, &d);
            if (!length) break;
            const cdisasm_opcode *const o = d.opcode;
            const bool general = d.operand_count && o[0].type == CDISASM_OPERAND_REGISTER && o[0].size == (wide ? 8u : 4u) && o[0].reg != CDISASM_X86_REG_ESP && o[0].reg != CDISASM_X86_REG_RSP;
            const bool number = d.operand_count == 2 && o[1].type == CDISASM_OPERAND_IMMEDIATE;
            const int64_t by = number ? (int64_t)(int32_t)o[1].imm : 0;
            if (general && (d.name_id == CDISASM_X86_NAME_DEC || (d.name_id == CDISASM_X86_NAME_SUB && (!number || by > 0)) || (d.name_id == CDISASM_X86_NAME_ADD && number && by < 0))) how |= SOURCE_STEPS;
            for (unsigned k = 0; k < d.operand_count; k++)
                if (o[k].type == CDISASM_OPERAND_MEMORY && o[k].base_reg && (int32_t)o[k].imm < 0 && (int32_t)o[k].imm > -0x10000 && o[k].base_reg != CDISASM_X86_REG_ESP && o[k].base_reg != CDISASM_X86_REG_RSP &&
                    o[k].base_reg != CDISASM_X86_REG_EBP && o[k].base_reg != CDISASM_X86_REG_RBP && o[k].base_reg != CDISASM_X86_REG_RIP)
                    how |= d.name_id == CDISASM_X86_NAME_LEA ? SOURCE_STEPS : SOURCE_REACHES;
            /* Unoptimized: the address is summed first. */
            for (unsigned k = 0; summed && last == target && d.name_id != CDISASM_X86_NAME_LEA && k < d.operand_count; k++)
                if (o[k].type == CDISASM_OPERAND_MEMORY && o[k].base_reg == summed && !(o[k].flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) && !source_loops_over(&image, target, at)) how |= SOURCE_INDEXES;
            for (unsigned k = 0; stepped && d.name_id != CDISASM_X86_NAME_LEA && k < d.operand_count; k++)
                if (o[k].type == CDISASM_OPERAND_MEMORY && o[k].base_reg == stepped && !(o[k].flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY)) how |= SOURCE_REACHES;
            const unsigned held = d.operand_count && o[0].type == CDISASM_OPERAND_MEMORY && !o[0].index_reg && o[0].size == (wide ? 8u : 4u) &&
                                          (o[0].base_reg == CDISASM_X86_REG_EBP || o[0].base_reg == CDISASM_X86_REG_RBP || o[0].base_reg == CDISASM_X86_REG_ESP || o[0].base_reg == CDISASM_X86_REG_RSP)
                                      ? (unsigned)o[0].base_reg
                                      : 0;
            for (unsigned k = 0; loaded && d.name_id != CDISASM_X86_NAME_LEA && k < d.operand_count; k++)
                if (o[k].type == CDISASM_OPERAND_MEMORY && o[k].base_reg == loaded && !(o[k].flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY)) how |= SOURCE_REACHES;
            if (held && (d.name_id == CDISASM_X86_NAME_DEC || (d.name_id == CDISASM_X86_NAME_SUB && number && by > 0) || (d.name_id == CDISASM_X86_NAME_ADD && number && by < 0) ||
                         (d.name_id == CDISASM_X86_NAME_MOV && stepped && d.operand_count == 2 && o[1].type == CDISASM_OPERAND_REGISTER && o[1].reg == stepped)))
                slot_base = held, slot_at = (int64_t)o[0].imm;
            if (general && d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && slot_base && o[1].type == CDISASM_OPERAND_MEMORY && o[1].base_reg == slot_base && !o[1].index_reg && (int64_t)o[1].imm == slot_at)
                loaded = o[0].reg;
            else if (general && o[0].reg == loaded && d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) loaded = 0;
            if (general && number && ((d.name_id == CDISASM_X86_NAME_SUB && by > 0) || (d.name_id == CDISASM_X86_NAME_ADD && by < 0)) && !source_loops_over(&image, target, at)) stepped = o[0].reg;
            else if (general && o[0].reg == stepped && d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) stepped = 0;
            if (general && d.name_id == CDISASM_X86_NAME_ADD && d.operand_count == 2 && !number) summed = o[0].reg;
            else if (general && o[0].reg == summed && d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) summed = 0;
            /* p[k] = v: what k is only its caller knows. In a loop it counts up, or something above shows that it does not. */
            if (last == target && !looped && d.name_id != CDISASM_X86_NAME_LEA)
                for (unsigned k = 0; k < d.operand_count; k++)
                    if (o[k].type == CDISASM_OPERAND_MEMORY && o[k].base_reg && o[k].index_reg && !(o[k].flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY)) {
                        looped = source_loops_over(&image, target, at);
                        if (!looped) how |= SOURCE_INDEXES;
                    }
            const bool direct = d.operand_count == 1 && o[0].type == CDISASM_OPERAND_IMMEDIATE && (o[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE);
            if (d.name_id == CDISASM_X86_NAME_CALL) {
                if (direct && depth) how |= source_goes_below(f, o[0].imm, depth - 1);
            } else if (d.opcode_groups & CDISASM_GROUP_JUMP) {
                if (direct && o[0].imm > last && o[0].imm - target < 0x1000) last = o[0].imm;
                if (d.name_id == CDISASM_X86_NAME_JMP && at >= last) return how | (direct && depth && (o[0].imm < target || o[0].imm > at) ? source_goes_below(f, o[0].imm, depth - 1) : 0);
            } else if (d.name_id == CDISASM_X86_NAME_RET && at >= last) break;
            at += length;
        }
        return back ? how & ~(unsigned)SOURCE_INDEXES : how;
    }
#endif
    if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_THUMB) {
        at = last = target &= ~UINT64_C(1);
        for (unsigned steps = 0; steps < 1024 && at - f->image_address + 4 <= f->image_size; steps++) {
            const uint8_t *const b = f->image_code + (at - f->image_address);
            if (f->image_valid && !f->image_valid[at - f->image_address]) break;
            const uint32_t w = b[0] | (uint32_t)b[1] << 8, x = b[2] | (uint32_t)b[3] << 8;
            const bool wide = (w & 0xe000) == 0xe000 && (w & 0x1800);
            uint64_t to = 0;
            bool leaves = false;
            if (!wide) {
                if (((w & 0xf800) == 0x3800 && (w & 0xff)) || ((w & 0xfe00) == 0x1e00 && (w & 0x1c0))) how |= SOURCE_STEPS; /* SUBS */
                if ((w & 0xf000) == 0xd000 && (w & 0xe00) != 0xe00) to = at + 4 + (uint64_t)((int64_t)(int8_t)(w & 0xff) * 2);
                else if ((w & 0xf500) == 0xb100) to = at + 4 + ((w >> 3 & 31) | (w >> 9 & 1) << 5) * 2;
                else if ((w & 0xf800) == 0xe000) to = at + 4 + (uint64_t)((int64_t)((int32_t)(w << 21) >> 21) * 2), leaves = true;
                else if (w == 0x4770 || (w & 0xff00) == 0xbd00) leaves = true;
            } else {
                const unsigned rn = w & 15, rd = x >> 8 & 15;
                if (((w & 0xfbe0) == 0xf1a0 || (w & 0xfbf0) == 0xf2a0) && !(x & 0x8000) && rn != 13 && rn != 15 && rd != 15) how |= SOURCE_STEPS; /* SUB.W, SUBW */
                if ((w & 0xfe80) == 0xf800 && (x & 0xa00) == 0x800 && rn != 13 && rn != 15) how |= SOURCE_REACHES;                                 /* [r, #-n] and its updates */
                const int64_t s = w >> 10 & 1;
                if ((w & 0xf800) == 0xf000 && (x & 0x9000) == 0x9000) { /* B.W, BL */
                    const uint32_t i1 = !((x >> 13 & 1) ^ (uint32_t)s), i2 = !((x >> 11 & 1) ^ (uint32_t)s);
                    to = at + 4 + (uint64_t)(((int64_t)(i1 << 23 | i2 << 22 | (w & 0x3ff) << 12 | (x & 0x7ff) << 1)) - s * (INT64_C(1) << 24));
                    if (x & 0x4000) {
                        if (depth) how |= source_goes_below(f, to, depth - 1);
                        to = 0;
                    } else leaves = true;
                } else if ((w & 0xf800) == 0xf000 && (x & 0xd000) == 0x8000 && (w >> 7 & 7) != 7) /* B<c>.W */
                    to = at + 4 + (uint64_t)(((int64_t)((x >> 11 & 1) << 19 | (x >> 13 & 1) << 18 | (w & 0x3f) << 12 | (x & 0x7ff) << 1)) - s * (INT64_C(1) << 20));
                else if ((w == 0xe8bd && (x & 0x8000)) || (w == 0xf85d && (x >> 12) == 15)) leaves = true;
            }
            const bool inside = to > at && to - target < 0x1000;
            back = back || (to >= target && to <= at);
            if (!wide ? (w & 0xf000) == 0x5000 : (w & 0xfe80) == 0xf800 && !(x & 0xfc0) && (w & 15) != 13 && (w & 15) != 15) how |= SOURCE_INDEXES;
            if (inside && to > last) last = to;
            if (leaves && at >= last) return (back ? how & ~(unsigned)SOURCE_INDEXES : how) | (to && !inside && depth && to < target ? source_goes_below(f, to, depth - 1) : 0);
            at += wide ? 4 : 2;
        }
        return back ? how & ~(unsigned)SOURCE_INDEXES : how;
    }
    if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_32) {
        for (unsigned steps = 0; steps < 1024 && !(at & 3) && at - f->image_address + 4 <= f->image_size; steps++, at += 4) {
            const uint8_t *const b = f->image_code + (at - f->image_address);
            if (f->image_valid && !f->image_valid[at - f->image_address]) break;
            const uint32_t w = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
            const unsigned rn = w >> 16 & 15;
            const bool other = rn != 13 && rn != 11 && rn != 15, always = w >> 28 == 14;
            if (w >> 28 == 15) continue;
            if ((w & UINT32_C(0x0fe00000)) == UINT32_C(0x02400000) && other && (w >> 12 & 15) != 15) how |= SOURCE_STEPS;              /* SUB #n */
            if ((w & UINT32_C(0x0e800000)) == UINT32_C(0x04000000) && other && (w & 0xfff)) how |= SOURCE_REACHES;                      /* [r, #-n] and its updates */
            if ((w & UINT32_C(0x0e800000)) == UINT32_C(0x08000000) && other) how |= SOURCE_REACHES;                                       /* LDMDB, STMDB */
            if ((w & UINT32_C(0x0e000010)) == UINT32_C(0x06000000) && other) how |= SOURCE_INDEXES;
            if ((w & UINT32_C(0x0e000000)) == UINT32_C(0x0a000000)) {
                const uint64_t to = at + 8 + (uint64_t)((int64_t)((int32_t)(w << 8) >> 8) * 4);
                if (w >> 24 & 1) {
                    if (depth) how |= source_goes_below(f, to, depth - 1);
                } else if (to >= target && to <= at) back = true;
                else if (to > at && to - target < 0x1000) last = to > last ? to : last;
                else if (always && at >= last) return (back ? how & ~(unsigned)SOURCE_INDEXES : how) | (depth && to < target ? source_goes_below(f, to, depth - 1) : 0);
            } else if (always && at >= last && ((w & UINT32_C(0x0fffffff)) == UINT32_C(0x012fff1e) || (w & UINT32_C(0x0fff8000)) == UINT32_C(0x08bd8000) || (w & UINT32_C(0x0fffffff)) == UINT32_C(0x049df004) ||
                                                (w & UINT32_C(0x0fffffff)) == UINT32_C(0x01a0f00e)))
                break;
        }
        return back ? how & ~(unsigned)SOURCE_INDEXES : how;
    }
#if XXDECOMPILER_ENABLE_ARM
    if (f->family != XXDECOMPILER_FAMILY_ARM && xdc_risc_target_of(f->family, f->mode)) {
        xdc_risc_image image;
        uint64_t summed = 0; /* Registers with the sum of two: maybe p + k. */
        const bool ready = source_risc_image(f, &image);
        for (unsigned steps = 0; ready && steps < 1024 && at - f->image_address < f->image_size; steps++) {
            xdc_risc_instruction d;
            memset(&d, 0, sizeof(d));
            if ((f->image_valid && !f->image_valid[at - f->image_address]) || !image.target->decode(&image, at, &d) || !d.size) break;
            for (unsigned k = 0; k < d.count && k < 4; k++) {
                const xdc_rop *const p = d.op + k;
                const bool own = p->rs == XDC_A64_SP || p->rs == 29 || p->rs == XDC_ROP_ZERO, memory = p->kind == XDC_ROP_LOAD || p->kind == XDC_ROP_STORE;
                if (memory) {
                    if (!own && p->imm < 0 && p->imm > -0x10000) how |= SOURCE_REACHES;
                    if (!own && (p->ru != XDC_ROP_ZERO || (p->rs < 64 && summed >> p->rs & 1))) how |= SOURCE_INDEXES;
                } else if ((p->kind == XDC_ROP_ALU || p->kind == XDC_ROP_SUM) && !own && p->rd != XDC_A64_SP) {
                    if (p->kind == XDC_ROP_ALU && p->ir == XDC_IR_ADD && p->constant && p->imm < 0 && p->imm > -0x10000) how |= SOURCE_STEPS;
                    if (p->kind == XDC_ROP_SUM ? p->sign : p->ir == XDC_IR_SUB) how |= SOURCE_STEPS;
                }
                if (p->kind != XDC_ROP_STORE && p->rd < 64) {
                    const uint64_t bit = UINT64_C(1) << p->rd;
                    if (p->kind == XDC_ROP_ALU && p->ir == XDC_IR_ADD && !p->constant && !own) summed |= bit;
                    else if (!(p->kind == XDC_ROP_ALU && p->ir == XDC_IR_ADD && p->constant && p->rs == p->rd)) summed &= ~bit;
                }
            }
            const uint64_t to = d.target;
            if (d.end == XDC_END_CALL) {
                if (depth) how |= source_goes_below(f, to, depth - 1);
            } else if (d.end == XDC_END_BRANCH || d.end == XDC_END_JUMP) {
                if (to >= target && to <= at) back = true;
                else if (to > at && to - target < 0x1000) last = to > last ? to : last;
                if (d.end == XDC_END_JUMP && at >= last) {
                    if (depth && (to < target || to > at)) how |= source_goes_below(f, to, depth - 1);
                    break;
                }
            } else if ((d.end == XDC_END_RETURN || d.end == XDC_END_JUMP_REG || d.end == XDC_END_TRAP) && at >= last) break;
            at += d.size;
        }
        if (ready) xdc_risc_image_free(&image);
        return back ? how & ~(unsigned)SOURCE_INDEXES : how;
    }
#endif
    if (f->family != XXDECOMPILER_FAMILY_ARM || f->mode != XXDECOMPILER_ARM_64) return 0;
    for (unsigned steps = 0; steps < 1024 && !(at & 3) && at - f->image_address + 4 <= f->image_size; steps++, at += 4) {
        const uint8_t *const b = f->image_code + (at - f->image_address);
        if (f->image_valid && !f->image_valid[at - f->image_address]) break;
        const uint32_t w = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        const unsigned rd = w & 31, rn = w >> 5 & 31;
        if ((w & UINT32_C(0xdf800000)) == UINT32_C(0xd1000000) && rd != 31 && rn != 31 && rn != 29) how |= SOURCE_STEPS;                /* SUB, SUBS #n */
        if ((w & UINT32_C(0x3b200000)) == UINT32_C(0x38000000) && (w >> 20 & 1) && rn != 31 && rn != 29) how |= SOURCE_REACHES;           /* [x, #-n] and its updates */
        if ((w & UINT32_C(0x3a000000)) == UINT32_C(0x28000000) && (w >> 21 & 1) && rn != 31 && rn != 29) how |= SOURCE_REACHES;           /* LDP, STP */
        if ((w & UINT32_C(0xdf200000)) == UINT32_C(0xcb000000) && rd != 31 && rn != 31) how |= SOURCE_STEPS;                            /* SUB x, x, x */
        if ((w & UINT32_C(0xff800000)) == UINT32_C(0x92800000)) how |= SOURCE_STEPS;                                                    /* MOVN: a negative step */
        if ((w & UINT32_C(0x3b200c00)) == UINT32_C(0x38200800) && rn != 31) how |= SOURCE_INDEXES;
        if ((w & UINT32_C(0xfc000000)) == UINT32_C(0x94000000) || (w & UINT32_C(0xfc000000)) == UINT32_C(0x14000000)) {
            const uint64_t to = at + (uint64_t)((int64_t)((int32_t)(w << 6) >> 6) * 4);
            if (w >> 31) {
                if (depth) how |= source_goes_below(f, to, depth - 1);
            } else if (to >= target && to <= at) back = true;
            else if (at >= last && !(to > at && to - target < 0x1000)) return (back ? how & ~(unsigned)SOURCE_INDEXES : how) | (depth && to < target ? source_goes_below(f, to, depth - 1) : 0);
            else if (to > last && to - target < 0x1000) last = to;
        } else if ((w & UINT32_C(0xff000010)) == UINT32_C(0x54000000) || (w & UINT32_C(0x7e000000)) == UINT32_C(0x34000000)) {
            const uint64_t to = at + (uint64_t)((int64_t)((int32_t)(w << 8) >> 13) * 4);
            back = back || (to >= target && to <= at);
            if (to > last && to - target < 0x1000) last = to;
        } else if (xdc_a64_return_word(w) && at >= last) break;
    }
    return back ? how & ~(unsigned)SOURCE_INDEXES : how;
}
/* The address in this frame that is one part of a wider value: two words that
 * one store writes where the next call reads them (Clang). NONE: no such. */
static xdc_ir_id source_address_in(xdc_memory *memory, const xdc_ir_graph *g, xdc_ir_id value, xdc_ir_id root, unsigned width, unsigned depth)
{
    const xdc_ir_id id = xdc_ir_resolve(g, value);
    const xdc_ir_node *const n = g->nodes + id;
    if (n->type.bits == width) {
        xdc_memory_address address;
        return xdc_memory_resolve_address(memory, id, &address) && address.kind == XDC_MEMORY_STACK_RELATIVE && address.base == root ? id : XDC_IR_NONE;
    }
    if (n->op == XDC_IR_LOAD || n->op == XDC_IR_PHI || n->op == XDC_IR_CALL) return XDC_IR_NONE;
    for (size_t i = 0; depth < 6 && i < n->input_count; i++) {
        const xdc_ir_id found = source_address_in(memory, g, n->inputs[i], root, width, depth + 1);
        if (found != XDC_IR_NONE) return found;
    }
    return XDC_IR_NONE;
}
/* Older MSVC x86 can schedule INC before storing buf[i++] and compensate
 * with a displacement of -1. Recover the zero-based induction variable
 * and its actual frame base before looking for a reverse read below. */
static void source_incremented_byte(xdc_ir_graph *g, xdc_memory *probe, const xdc_stack_proof *stack, size_t store)
{
    const xdc_ir_node *write = g->nodes + store;
    xdc_ir_node *address = g->nodes + xdc_ir_resolve(g, write->inputs[1]);
    if (address->op != XDC_IR_ADD || address->block != write->block) return;
    const xdc_ir_id index = xdc_ir_resolve(g, address->inputs[1]);
    const xdc_ir_node *step = g->nodes + index;
    if (step->op != XDC_IR_ADD) return;
    const xdc_ir_id before = xdc_ir_resolve(g, step->inputs[0]);
    const xdc_ir_node *phi = g->nodes + before, *one = g->nodes + xdc_ir_resolve(g, step->inputs[1]);
    if (one->op != XDC_IR_CONSTANT || one->immediate != 1 || phi->op != XDC_IR_PHI || phi->input_count != 2) return;
    const xdc_ir_id first = xdc_ir_resolve(g, phi->inputs[0]), second = xdc_ir_resolve(g, phi->inputs[1]);
    if (first != index && second != index) return;
    const xdc_ir_node *initial = g->nodes + (first == index ? second : first);
    if (initial->op != XDC_IR_CONSTANT || initial->immediate) return;
    xdc_ir_id place = xdc_ir_resolve(g, address->inputs[0]);
    xdc_memory_address at;
    if (!xdc_memory_resolve_address(probe, place, &at) || at.kind != XDC_MEMORY_STACK_RELATIVE ||
        at.base != stack->root || at.offset != stack->accesses[store].object_offset) return;
    const uint64_t start = (at.offset + 1) & UINT32_MAX;
    /* Walk back through pushes to the stack pointer after allocation. */
    for (unsigned hops = 0; hops < 16; hops++) {
        const xdc_ir_node *n = g->nodes + place;
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) ||
            g->nodes[xdc_ir_resolve(g, n->inputs[1])].op != XDC_IR_CONSTANT) return;
        place = xdc_ir_resolve(g, n->inputs[0]);
        if (!xdc_memory_resolve_address(probe, place, &at) || at.kind != XDC_MEMORY_STACK_RELATIVE || at.base != stack->root) return;
        if (at.offset != start) continue;
        address->inputs[0] = place;
        address->inputs[1] = before;
        stack->accesses[store].object_offset = start;
        return;
    }
}
/* Borland computes p = buf + count once and walks back with --count,
 * *--p. On the same two incoming edges, p and count must start that far
 * apart and each must step down by one. Express the byte load address
 * as buf + the decremented count before proving the frame accesses. */
static bool source_paired_countdown(xdc_ir_graph *g)
{
    bool changed = false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *load = g->nodes + i;
        if (load->op != XDC_IR_LOAD || load->type.bits != 8 || load->block >= g->block_count || !g->blocks[load->block].reachable) continue;
        xdc_ir_node *add = g->nodes + xdc_ir_resolve(g, load->inputs[1]);
        if (add->op != XDC_IR_ADD || add->block != load->block || add->type.bits != 32) continue;
        const xdc_ir_node *offset = g->nodes + xdc_ir_resolve(g, add->inputs[1]);
        if (offset->op != XDC_IR_CONSTANT || offset->immediate) continue;
        const xdc_ir_id address = xdc_ir_resolve(g, add->inputs[0]);
        const xdc_ir_node *dec = g->nodes + address;
        if (dec->op != XDC_IR_SUB) continue;
        const xdc_ir_node *pointer = g->nodes + xdc_ir_resolve(g, dec->inputs[0]);
        const xdc_ir_node *one = g->nodes + xdc_ir_resolve(g, dec->inputs[1]);
        if (one->op != XDC_IR_CONSTANT || one->immediate != 1 || pointer->op != XDC_IR_PHI || pointer->input_count != 2) continue;
        const unsigned back = xdc_ir_resolve(g, pointer->inputs[0]) == address ? 0 : 1;
        if (xdc_ir_resolve(g, pointer->inputs[back]) != address) continue;
        const xdc_ir_node *start = g->nodes + xdc_ir_resolve(g, pointer->inputs[1 - back]);
        if (start->op != XDC_IR_ADD || start->block == pointer->block || !xdc_ir_dominates(g, start->block, pointer->block) ||
            !source_index_has_frame(g, start->inputs[0], 0)) continue;
        const xdc_ir_id length = xdc_ir_resolve(g, start->inputs[1]);
        const xdc_ir_block *header = g->blocks + pointer->block;
        for (size_t j = 0; j < g->variable_count; j++) {
            const xdc_ir_id count = xdc_ir_resolve(g, header->entry[j]);
            const xdc_ir_node *phi = g->nodes + count;
            if (phi->op != XDC_IR_PHI || phi->block != pointer->block || phi->input_count != 2 ||
                xdc_ir_resolve(g, phi->inputs[1 - back]) != length) continue;
            const xdc_ir_id index = xdc_ir_resolve(g, phi->inputs[back]);
            const xdc_ir_node *step = g->nodes + index;
            if (step->op != XDC_IR_SUB || xdc_ir_resolve(g, step->inputs[0]) != count || step->block != phi->block ||
                !xdc_ir_dominates(g, step->block, dec->block) || (step->block == dec->block && index >= address)) continue;
            const xdc_ir_node *by = g->nodes + xdc_ir_resolve(g, step->inputs[1]);
            if (by->op != XDC_IR_CONSTANT || by->immediate != 1 || !xdc_x86_nonzero_at(g, count, phi->block)) continue;
            add->inputs[0] = xdc_ir_resolve(g, start->inputs[0]);
            add->inputs[1] = index;
            changed = true;
            break;
        }
    }
    return !changed || xdc_ir_refresh(g);
}
/* MSVC x86 folds the decrement in buf[--count] into the displacement:
 * [frame + count + (buf - 1)]. The apparent first byte may be part of a
 * saved register. Restore the index only if both the entry and the back
 * edge exclude zero and a dominating byte store establishes the real base. */
static bool source_reverse_byte(xdc_ir_graph *g, xdc_memory *probe, const xdc_stack_proof *stack, size_t load)
{
    const xdc_ir_node *read = g->nodes + load;
    const xdc_ir_id address = xdc_ir_resolve(g, read->inputs[1]);
    xdc_ir_node *add = g->nodes + address;
    if (add->op != XDC_IR_ADD || add->block != read->block) return false;
    const xdc_ir_id place = xdc_ir_resolve(g, add->inputs[0]), index = xdc_ir_resolve(g, add->inputs[1]);
    const xdc_ir_node *sub = g->nodes[index].op == XDC_IR_SUB ? g->nodes + index : NULL;
    const xdc_ir_id count = sub ? xdc_ir_resolve(g, sub->inputs[0]) : index;
    const xdc_ir_node *phi = g->nodes + count;
    if (phi->op != XDC_IR_PHI || phi->input_count != 2 || phi->block != (sub ? sub->block : read->block) ||
        !xdc_x86_nonzero_at(g, count, phi->block)) return false;
    const xdc_ir_node *step = NULL;
    for (unsigned k = 0; k < 2; k++) {
        const xdc_ir_node *in = g->nodes + xdc_ir_resolve(g, phi->inputs[k]);
        if (in->op == XDC_IR_SUB && xdc_ir_resolve(g, in->inputs[0]) == count) step = in;
    }
    if (!step) return false;
    const xdc_ir_id one = xdc_ir_resolve(g, step->inputs[1]);
    if (g->nodes[one].op != XDC_IR_CONSTANT || g->nodes[one].immediate != 1) return false;
    xdc_memory_address at;
    if (!xdc_memory_resolve_address(probe, place, &at) || at.kind != XDC_MEMORY_STACK_RELATIVE ||
        at.base != stack->root || at.offset != stack->accesses[load].object_offset) return false;
    /* Digital Mars emits the DEC before the load, so its displacement is
     * already the array base. If the subscript is the very decrement fed
     * back into the guarded loop, it cannot access the byte below the
     * array. Keep an adjacent spill slot separate and the address intact. */
    if (sub) return step == sub;
    xdc_ir_node *disp = g->nodes + place;
    if (disp->op != XDC_IR_ADD || disp->block != read->block) return false;
    const uint64_t start = (at.offset + 1) & UINT32_MAX;
    xdc_ir_id base = XDC_IR_NONE;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        /* Reuse only a private displacement expression, keeping the node
         * indices stable for the stack and type proofs. */
        for (size_t j = 0; j < n->input_count; j++)
            if (xdc_ir_resolve(g, n->inputs[j]) == place && i != address) return false;
        if (n->op != XDC_IR_STORE || !stack->accesses[i].indexed || stack->accesses[i].object_offset != start ||
            g->nodes[n->inputs[2]].type.bits != 8 || n->block == read->block || !xdc_ir_dominates(g, n->block, read->block)) continue;
        const xdc_ir_node *dest = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
        if (dest->op != XDC_IR_ADD) continue;
        const xdc_ir_id candidate = xdc_ir_resolve(g, dest->inputs[0]);
        if (xdc_memory_resolve_address(probe, candidate, &at) && at.kind == XDC_MEMORY_STACK_RELATIVE &&
            at.base == stack->root && at.offset == start) base = candidate;
    }
    if (base == XDC_IR_NONE) return false;
    for (size_t i = 0; i < g->block_count; i++)
        if (xdc_ir_resolve(g, g->blocks[i].condition) == place || xdc_ir_resolve(g, g->blocks[i].result) == place) return false;
    disp->op = XDC_IR_SUB;
    disp->inputs[0] = count;
    disp->inputs[1] = one;
    disp->facts = step->facts;
    add->inputs[0] = base;
    add->inputs[1] = place;
    stack->accesses[load].object_offset = start;
    return true;
}
static const char *source_frame_arrays(const xxdecompiler_source_function *f, source_objects *objects, xdc_ir_graph *g, const xdc_type_graph *types, const xdc_stack_proof *stack, unsigned width,
                                       uint64_t cookie_store, uint64_t saves, bool whole, unsigned home, uint64_t origin, bool returns_on_stack)
{
    typedef struct frame_base {
        uint64_t depth; /* Bytes below the origin. */
        unsigned element;
        bool indexed;
        uint64_t reach; /* The largest constant passed with it: it may be the size. */
        bool kept;      /* Only written where a callee may find it. */
        bool idle;      /* The body itself has nothing there: a place to fill, or the end of what lies below. */
        bool last;      /* The slot of the cookie or a saved register: nothing but the end of what lies below. */
        size_t call;    /* The call it is passed to, plus one. */
        uint64_t constants[4]; /* Passed with it: one may be how much of it there is. */
        uint64_t from;  /* An index: where it counts from, if it may begin lower. */
    } frame_base;
    frame_base bases[64];
    uint64_t barriers[64];
    struct {
        uint64_t at, value;
    } stored_at[64]; /* Frame addresses written into the frame, and where. */
    size_t stored_count = 0;
    size_t saved_at[64]; /* The barrier of each preserved register, plus one. */
    uint64_t down = 0; /* Bases an access starts at and goes below. */
    size_t base_count = 0, barrier_count = 0, cookie_barrier = 0; /* That of the cookie, plus one. */
    uint64_t outgoing = UINT64_MAX; /* No variable lies deeper: the arguments of calls do. */
    const uint64_t mask = xdc_pc_width_mask(width), sign = UINT64_C(1) << (width - 1);
    /* The lowest bytes of the frame belong to the calls made here: Microsoft's home area, or PowerPC's back chain and LR slot. */
    const uint64_t reserved = f->family == XXDECOMPILER_FAMILY_PPC ? (width == 64 ? 32 : 8) : home;
    /* The record is no longer written in the normalized code. A pointer
     * passed to a constructor below it still cannot designate its bytes. */
    const uint32_t registration = f->eh ? f->eh->x86_registration_depth : f->x86_registration_depth;
    if (f->family == XXDECOMPILER_FAMILY_X86 && width == 32 && registration && registration <= stack->frame.size)
        barriers[barrier_count++] = registration;
#define SOURCE_OWN(at) (((at) & sign) || (origin && (at) >= width / 8 && (at) < origin))
    xdc_memory probe = {0};
    memset(saved_at, 0, sizeof(saved_at));
    if (!xdc_memory_init_with_frames(&probe, g, objects->memory, objects->memory_count, &stack->frame, 1, 0)) return probe.error;
    const char *error = NULL;
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_stack_access *access = stack->accesses + i;
        if ((n->op == XDC_IR_LOAD || n->op == XDC_IR_STORE) && access->indexed && !access->object_size && SOURCE_OWN(access->object_offset)) {
            unsigned bits = n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits;
            if (base_count == 64) error = "indexed frame access limit";
            else {
                const bool msvc_byte = width == 32 && f->family == XXDECOMPILER_FAMILY_X86 && f->msvc_c && bits == 8;
                if (msvc_byte && n->op == XDC_IR_STORE) source_incremented_byte(g, &probe, stack, i);
                const bool reverse = msvc_byte && n->op == XDC_IR_LOAD && source_reverse_byte(g, &probe, stack, i);
                if (source_steps_down(g, n->inputs[1])) down |= UINT64_C(1) << base_count;
                /* An index that is made smaller first need not reach there: nothing begins below the frame. */
                const uint64_t from = (origin - access->object_offset) & mask, least = (origin - stack->frame.offset) & mask;
                uint64_t depth = from + (reverse ? 0 : source_index_below(g, n->inputs[1], 0));
                if (depth > least) depth = from > least ? from : least;
                bases[base_count++] = (frame_base){.depth = depth, .element = bits / 8, .indexed = true, .from = from};
            }
        } else if (n->op == XDC_IR_STORE && access->allocated && SOURCE_OWN(access->offset)) {
            xdc_ir_id stored = xdc_ir_resolve(g, n->inputs[2]);
            bool save = n->origin.address == cookie_store && cookie_store;
            size_t reg = 64;
            for (size_t v = 0; !save && v < g->variable_count; v++)
                /* The registers a callee preserves; not a spilled argument. */
                if (v < 64 && saves >> v & 1 && g->variable_bits[v] == width && xdc_ir_resolve(g, g->initial[v]) == stored) save = true, reg = v;
            const uint64_t depth = (origin - access->offset) & mask;
            if (save && reg < 64 && saved_at[reg]) {
                /* GCC pushes a register again only to make room: the save is the first. */
                if (depth < barriers[saved_at[reg] - 1]) barriers[saved_at[reg] - 1] = depth;
            } else if (save && barrier_count < 64) {
                barriers[barrier_count++] = depth;
                if (reg == 64) cookie_barrier = barrier_count;
                if (reg < 64) saved_at[reg] = barrier_count;
            }
            xdc_memory_address value;
            if (save || g->nodes[stored].type.bits != width) continue;
            if (!xdc_memory_resolve_address(&probe, stored, &value)) error = probe.error;
            else if (value.kind == XDC_MEMORY_STACK_RELATIVE && value.base == stack->root && SOURCE_OWN(value.offset)) {
                if (stored_count == 64) error = "stored frame address limit";
                else stored_at[stored_count].at = depth, stored_at[stored_count++].value = (origin - value.offset) & mask;
            }
        } else if (n->op == XDC_IR_CALL) {
            /* Its stack arguments: slots one after another, which the call itself reads. */
            uint64_t area = 0;
            for (bool more = true; more;) {
                more = false;
                for (size_t j = 1; j < n->input_count - (n->indirect_call ? 1u : 0u); j++) {
                    const xdc_ir_id pushed = xdc_ir_resolve(g, n->inputs[j]);
                    if (g->nodes[pushed].op != XDC_IR_LOAD || g->nodes[pushed].origin.address != n->origin.address || !stack->accesses[pushed].allocated || !SOURCE_OWN(stack->accesses[pushed].offset)) continue;
                    const uint64_t depth = (origin - stack->accesses[pushed].offset) & mask;
                    if (depth < width / 8 || (area && depth != area)) continue;
                    /* From the deepest one up. */
                    uint64_t deepest = depth;
                    for (size_t k = 1; !area && k < n->input_count - (n->indirect_call ? 1u : 0u); k++) {
                        const xdc_ir_id other = xdc_ir_resolve(g, n->inputs[k]);
                        if (g->nodes[other].op != XDC_IR_LOAD || g->nodes[other].origin.address != n->origin.address || !stack->accesses[other].allocated || !SOURCE_OWN(stack->accesses[other].offset)) continue;
                        if (((origin - stack->accesses[other].offset) & mask) > deepest) deepest = (origin - stack->accesses[other].offset) & mask;
                    }
                    area = deepest - width / 8;
                    more = area != 0;
                    break;
                }
            }
            if (area && area < outgoing) outgoing = area;
            for (size_t j = 1; !error && j < n->input_count; j++) {
                xdc_ir_id argument = xdc_ir_resolve(g, xdc_ir_window_address(g, n->inputs[j]));
                if (g->nodes[argument].type.bits != width) continue;
                xdc_memory_address address;
                if (g->nodes[argument].op == XDC_IR_LOAD) {
                    xdc_memory_proof pushed;
                    if (!xdc_memory_load(&probe, argument, &pushed)) {
                        error = probe.error;
                        break;
                    }
                    if (f->cplusplus && pushed.forwarded_value != XDC_IR_NONE && g->nodes[xdc_ir_resolve(g, pushed.forwarded_value)].type.bits > width) argument = source_address_in(&probe, g, pushed.forwarded_value, stack->root, width, 0);
                    else if (pushed.forwarded_value == XDC_IR_NONE || pushed.forwarded_bit_offset) continue;
                    else argument = pushed.forwarded_value;
                    if (argument == XDC_IR_NONE) continue;
                }
                if (!xdc_memory_resolve_address(&probe, argument, &address)) {
                    error = probe.error;
                    break;
                }
                if (address.kind != XDC_MEMORY_STACK_RELATIVE || address.base != stack->root || (!SOURCE_OWN(address.offset) && (address.offset || origin || !returns_on_stack))) continue;
                if (base_count == 64) error = "frame address argument limit";
                else {
                    frame_base *given = bases + base_count++;
                    *given = (frame_base){(origin - address.offset) & mask, 0, false, 0, false, false, false, i + 1};
                    for (size_t k = 1; whole && k < n->input_count; k++) {
                        const xdc_ir_node *size = g->nodes + xdc_ir_resolve(g, n->inputs[k]);
                        if (size->op == XDC_IR_CONSTANT && size->immediate <= given->depth && size->immediate > given->reach) given->reach = size->immediate;
                    }
                    for (size_t k = 1, count = 0; count < 4 && k < n->input_count; k++) {
                        xdc_ir_id size = xdc_ir_resolve(g, n->inputs[k]);
                        xdc_memory_proof pushed;
                        if (g->nodes[size].op == XDC_IR_LOAD && xdc_memory_load(&probe, size, &pushed) && pushed.forwarded_value != XDC_IR_NONE && !pushed.forwarded_bit_offset) size = xdc_ir_resolve(g, pushed.forwarded_value);
                        if (g->nodes[size].op == XDC_IR_CONSTANT && g->nodes[size].immediate > 1 && g->nodes[size].immediate <= given->depth) given->constants[count++] = g->nodes[size].immediate;
                    }
                }
            }
        }
    }
    /* Nor does such an index reach the registers saved below. */
    for (size_t i = 0; i < base_count; i++)
        for (size_t j = 0; bases[i].indexed && bases[i].from && j < barrier_count; j++) {
            const uint64_t above = barriers[j] - width / 8;
            if (above >= bases[i].from && above < bases[i].depth) bases[i].depth = above;
        }
    /* An address written where others may read it: what lies above it is
     * reached from there as well. It may point into the middle of an object. */
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || g->nodes[n->inputs[2]].type.bits != width) continue;
        xdc_memory_address address, target;
        if (!xdc_memory_resolve_address(&probe, n->inputs[2], &address) || !xdc_memory_resolve_address(&probe, n->inputs[1], &target)) {
            error = probe.error;
            break;
        }
        if (address.kind != XDC_MEMORY_STACK_RELATIVE || address.base != stack->root || !SOURCE_OWN(address.offset)) continue;
        if (target.kind == XDC_MEMORY_STACK_RELATIVE && !probe.stack_escaped && !xdc_memory_exposed(&probe, target, width / 8)) continue;
        bool known = false;
        for (size_t j = 0; j < base_count; j++) known = known || (!bases[j].indexed && bases[j].depth == ((origin - address.offset) & mask));
        if (known) continue;
        if (base_count == 64) error = "frame address argument limit";
        else bases[base_count++] = (frame_base){(origin - address.offset) & mask, 0, false, 0, true};
    }
    /* What was handed out and comes back may be used beyond the part it names. */
    unsigned goes_on = 0;
    for (size_t i = 0; !error && base_count && g->placed_by_bytes && !g->window16 && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || stack->accesses[i].allocated || stack->accesses[i].indexed) continue;
        goes_on |= source_goes_on(&probe, g, n->inputs[1]);
        error = probe.error;
    }
    xdc_memory_free(&probe);
    if (!error && goes_on & SOURCE_BEFORE) {
        /* All the body has below the deepest address handed out belongs to it,
         * down to a saved register or the arguments of calls. */
        frame_base all = {0, 0, true, 0};
        uint64_t deepest = 0;
        for (size_t j = 0; j < base_count; j++)
            if (!bases[j].indexed && bases[j].depth > deepest) deepest = bases[j].depth;
        for (size_t i = 0; deepest && i < g->node_count; i++) {
            uint64_t depth, bytes;
            if (!source_own_access(g, stack, i, origin, width, &depth, &bytes) || depth <= deepest || depth - bytes >= outgoing) continue;
            bool apart = false;
            for (size_t k = 0; k < barrier_count; k++) apart = apart || (barriers[k] > deepest && depth >= barriers[k]);
            if (apart) continue;
            if (!all.element || bytes < all.element) all.element = (unsigned)bytes;
            if (depth > all.depth) all.depth = depth;
        }
        if (all.depth) {
            if (base_count == 64) error = "frame address argument limit";
            else bases[base_count++] = all;
        }
    }
    if (!error && g->window16) {
        /* A number of the program carries an address of this frame (that is what the flag says), and what is reached through a
         * number is not known: all that is no register save is one object, from the lowest byte of the frame up. */
        frame_base all = {(0 - stack->frame.offset) & mask, 0, true, 0};
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            const bool store = n->op == XDC_IR_STORE;
            if ((n->op != XDC_IR_LOAD && !store) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || !(stack->accesses[i].allocated || stack->accesses[i].indexed)) continue;
            const uint64_t at = stack->accesses[i].indexed ? stack->accesses[i].object_offset : stack->accesses[i].offset;
            unsigned bytes = (store ? g->nodes[n->inputs[2]].type.bits : n->type.bits) / 8;
            if (!(at & sign)) continue;
            if (bytes != 1 && ((at - stack->frame.offset) & 1)) bytes = 1;
            if (!all.element || bytes < all.element) all.element = bytes;
        }
        if (all.element != 2 && all.element != 4) all.element = 1;
        bases[0] = all;
        base_count = 1;
    }
    /* An address stored in what a callee gets is handed out as well. */
    for (bool more = true; more && !error;) {
        more = false;
        for (size_t i = 0; !error && i < stored_count; i++) {
            bool given = false, known = false;
            for (size_t j = 0; j < base_count; j++) {
                given = given || (!bases[j].indexed && bases[j].depth >= stored_at[i].at);
                known = known || (!bases[j].indexed && bases[j].depth == stored_at[i].value);
            }
            if (!given || known) continue;
            if (base_count == 64) error = "frame address argument limit";
            else bases[base_count++] = (frame_base){stored_at[i].value, 0, false, 0}, more = true;
        }
    }
    /* What the body only hands out may be the end of the object below it, or an
     * object of its own: both hold when the one below has it too. */
    for (size_t j = 0; !error && !g->window16 && j < base_count; j++) {
        uint64_t end = bases[j].depth > origin ? origin : 0;
        for (size_t i = 0; i < barrier_count; i++) {
            if (barriers[i] < bases[j].depth && barriers[i] > end) end = barriers[i];
            bases[j].last = bases[j].last || (!bases[j].indexed && barriers[i] == bases[j].depth);
        }
        bases[j].last = bases[j].last || !bases[j].depth; /* Where the return address is. */
        bool idle = !bases[j].kept && !bases[j].last;
        for (size_t i = 0; i < base_count; i++) {
            if (bases[i].indexed && bases[i].depth <= bases[j].depth && bases[i].depth > end) idle = false;
            if (!bases[i].kept && bases[i].depth < bases[j].depth && bases[i].depth > end) end = bases[i].depth;
        }
        for (size_t i = 0; idle && i < g->node_count; i++) {
            uint64_t depth, bytes;
            if (source_own_access(g, stack, i, origin, width, &depth, &bytes) && depth > end && (depth <= bases[j].depth || depth - bytes < bases[j].depth)) idle = false;
        }
        bases[j].idle = idle;
        if (bases[j].last) objects->ends[objects->end_count++] = (origin - bases[j].depth) & mask;
    }
    /* Handed to a callee that steps down from pointers, with room below that
     * nothing here touches: the end of an array, or an object of its own. One
     * object of everything from the lowest place up has both. */
    for (size_t j = 0, given = base_count; !error && !g->window16 && j < given; j++) {
        const frame_base *const base = bases + j;
        const bool falls = down >> j & 1;
        if (!falls && (base->indexed || base->kept || base->last || base->idle || !base->call || !base->depth)) continue;
        if (origin && base->depth <= origin) continue; /* A register argument's home. */
        const xdc_ir_node *const site = falls ? NULL : g->nodes + base->call - 1;
        uint64_t low = (origin - stack->frame.offset) & mask;
        low = low >= reserved ? low - reserved : 0;
        if (outgoing < low) low = outgoing;
        for (size_t i = 0; i < barrier_count; i++)
            if (barriers[i] > base->depth && barriers[i] - width / 8 < low) low = barriers[i] - width / 8;
        if (low < base->depth + (falls ? 1 : 4)) continue;
        bool room = true, arrays = false;
        unsigned element = 4;
        for (size_t i = 0; i < g->node_count; i++) {
            uint64_t depth, bytes;
            if (!source_own_access(g, stack, i, origin, width, &depth, &bytes)) continue;
            if (depth > base->depth && depth - bytes < base->depth + 4 && !falls) room = false;
            if (depth <= low && bytes < element) element = (unsigned)bytes;
        }
        for (size_t i = 0; i < given; i++) {
            if (bases[i].depth <= base->depth || (falls ? bases[i].kept || bases[i].last || bases[i].idle : !bases[i].indexed)) continue;
            bool between = false;
            for (size_t k = 0; k < barrier_count; k++) between = between || (barriers[k] > base->depth && barriers[k] < bases[i].depth);
            if (!between) room = false, arrays = true; /* One object already. */
        }
        for (size_t i = 0; i < given; i++)
            if (bases[i].element && bases[i].element < element) element = bases[i].element;
        const unsigned how = falls || site->indirect_call ? 0 : source_goes_below(f, site->immediate, 3);
        if (falls ? !room : !how) continue;
        if (!room && !falls && !(how & SOURCE_REACHES) && (arrays || !(how & SOURCE_INDEXES) || !source_any_number(g, site))) continue;
        if (base_count == 64) error = "frame address argument limit";
        else bases[base_count++] = (frame_base){low, element, true, 0, false};
        if (!falls) break;
    }
    /* Deepest base first; an object absorbs every base inside it. */
    uint64_t top = UINT64_MAX;
    while (!error) {
        size_t pick = SIZE_MAX;
        for (size_t i = 0; i < base_count; i++)
            if (bases[i].depth < top && (pick == SIZE_MAX || bases[i].depth > bases[pick].depth || (bases[i].depth == bases[pick].depth && bases[i].indexed))) pick = i;
        if (pick == SIZE_MAX) break;
        frame_base base = bases[pick];
        top = base.depth;
        /* No object starts at a register save: the index reaches below it. */
        for (size_t i = 0; base.indexed && i < barrier_count; i++)
            if (barriers[i] == base.depth) return "indexed frame access starts at a saved register";
        uint64_t end = base.depth > origin ? origin : 0; /* Depth of the first byte past the object. */
        for (size_t i = 0; i < barrier_count; i++)
            if (barriers[i] < base.depth && barriers[i] > end) end = barriers[i];
        bool indexed = false;
        for (size_t i = 0; i < base_count; i++) indexed = indexed || (bases[i].indexed && bases[i].depth <= base.depth && bases[i].depth > end);
        /* A Windows x64 object placed in an incoming home slot lives above
         * the return address. It cannot be the end of a buffer below it. */
        const bool in_home = width == 64 && origin == 0x28 && home == 32 && base.depth && base.depth <= home && !indexed && !base.last;
        bool done = false;
        for (size_t q = 0; base.last && q < objects->local_count; q++) /* The end of an object there is. */
            if (((objects->locals[q].offset + objects->locals[q].size) & mask) == ((origin - base.depth) & mask)) objects->locals[q].ended = objects->locals[q].count != 0, done = true;
        if (done) continue;
        unsigned element = base.element, least = 2;
        /* No variable lives in the home area of the calls made here: such an
         * address stands for the whole frame (the /RTC1 guard check). */
        const bool frame = !base.indexed && !base.last && home && ((origin - base.depth - stack->frame.offset) & mask) < home;
        if (frame || base.last) element = 4;
        if (!base.indexed && !frame && !base.last) {
            /* Only an address handed out: reads above it that no other handed
             * out address starts belong to the same object, and so do writes:
             * the callee may read them. */
            uint64_t next = end;
            for (size_t i = 0; i < base_count; i++)
                if (!bases[i].kept && !bases[i].idle && bases[i].depth < base.depth && bases[i].depth > next) next = bases[i].depth;
            for (size_t i = 0; i < base_count; i++)
                if (bases[i].depth == base.depth && base.depth - bases[i].reach < next) next = base.depth - bases[i].reach > end ? base.depth - bases[i].reach : end;
            /* An address further up may be one of its elements, wherever it
             * goes (strcat(buffer + 3, ...)): only what the body itself has as
             * one value, up to there, is a variable of its own. Nor is it one
             * where the next address handed out begins: that may be the second
             * member of a structure whose first one this is. */
            unsigned own = 0, part = UINT_MAX;
            for (size_t i = 0; i < g->node_count; i++) {
                uint64_t depth, bytes;
                if (!source_own_access(g, stack, i, origin, width, &depth, &bytes) || depth > base.depth || depth <= next) continue;
                if (depth == base.depth && bytes > own) own = (unsigned)bytes;
                if (bytes < part) part = (unsigned)bytes;
            }
            bool all = !own || goes_on || next > end || base.depth - next > own || part < own; /* MOVQ fills two elements. */
            for (size_t i = 0; !all && i < base_count; i++)
                for (unsigned k = 0; bases[i].depth == base.depth && k < 4 && bases[i].constants[k]; k++) {
                    const uint64_t bytes = bases[i].constants[k], room = base.depth - end;
                    all = all || (bytes > own && bytes <= room) || (bytes * own > base.depth - next && bytes * own <= room);
                }
            if (all) next = end;
            /* The room for the register arguments: Microsoft's compiler puts nothing there that is larger than a slot. */
            if (in_home && next < (base.depth - 1) / 8 * 8) next = (base.depth - 1) / 8 * 8;
            bool beyond = false;
            unsigned filled = 0; /* What the body itself has of it. */
            for (size_t i = 0; i < g->node_count; i++) {
                const xdc_ir_node *n = g->nodes + i;
                const bool store = n->op == XDC_IR_STORE;
                if ((n->op != XDC_IR_LOAD && !store) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || !stack->accesses[i].allocated ||
                    !SOURCE_OWN(stack->accesses[i].offset))
                    continue;
                const unsigned bytes = (store ? g->nodes[n->inputs[2]].type.bits : n->type.bits) / 8;
                uint64_t depth = (origin - stack->accesses[i].offset) & mask;
                if (depth > base.depth || depth <= next) continue;
                if (depth < base.depth) beyond = true;
                else if (bytes > filled) filled = bytes;
                if (!element || bytes < element) element = bytes;
            }
            /* All of it is an object the callee may fill, whatever little the
             * body reads of it. */
            if (!beyond && !whole && !base.idle && (!filled || base.depth - next <= filled)) continue;
            if (!element) element = base.depth & 3 ? 1 : 4, least = 1;
            if (!indexed) end = next;
        }
        if (whole && element == 8) element = 4; /* 64-bit integers are pairs of words there. */
        if (element != 1 && element != 2 && element != 4 && element != 8) continue;
        if ((base.idle && !indexed) || base.last) {
            /* The end of a buffer that is filled from there down looks the same.
             * So the object has all below that may belong to it, down to the
             * next one, a saved register or the arguments of calls. */
            uint64_t low = (origin - stack->frame.offset) & mask;
            low = low >= reserved ? low - reserved : 0;
            if (outgoing < low) low = outgoing;
            for (size_t i = 0; i < barrier_count; i++)
                if (barriers[i] - width / 8 >= base.depth && barriers[i] - width / 8 < low) low = barriers[i] - width / 8;
            for (size_t q = 0; q < objects->local_count; q++) {
                const uint64_t depth = (origin - objects->locals[q].offset) & mask;
                if (SOURCE_OWN(objects->locals[q].offset) && depth >= objects->locals[q].size && depth - objects->locals[q].size >= base.depth && depth - objects->locals[q].size < low) low = depth - objects->locals[q].size;
            }
            /* Saved registers can bound another part of the object in the
             * home area. A bound beyond the return address cannot. */
            if (in_home && low > home) low = base.depth;
            if (base.last) end = base.depth;
            if (low <= end) continue;
            if (low > base.depth) base.depth = low;
            element = (base.depth | end) & 3 ? 1 : 4, least = 1;
            for (size_t i = 0; i < g->node_count; i++) {
                uint64_t depth, bytes;
                if (!source_own_access(g, stack, i, origin, width, &depth, &bytes) || depth > base.depth || depth <= end) continue;
                if (bytes < element) element = (unsigned)bytes;
            }
        }
        /* Elements that do not fill the object leave its last bytes out: what
         * is read or written there needs smaller ones. */
        for (size_t i = 0; (base.depth - end) % element && i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || !stack->accesses[i].allocated || !SOURCE_OWN(stack->accesses[i].offset)) continue;
            const uint64_t depth = (origin - stack->accesses[i].offset) & mask, bytes = (n->op == XDC_IR_LOAD ? n->type.bits : g->nodes[n->inputs[2]].type.bits) / 8;
            const uint64_t kept = base.depth - (base.depth - end) / element * element;
            if (depth > base.depth || depth <= end || depth - end < bytes || depth >= kept + bytes) continue;
            while ((base.depth - end) % element) element /= 2;
        }
        uint64_t offset = (origin - base.depth) & mask, size = (base.depth - end) / element * element;
        if (size < least * element || (!in_home && ((offset - stack->frame.offset) & mask) >= stack->frame.size)) continue;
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
        local->ended = base.last;
        /* One narrow field can make the whole frame object an array of
         * smaller integers. Preserve the alignment needed to read or write
         * wider fields through their own types at natural byte offsets. */
        for (size_t i = 0; i < g->node_count; i++) {
            uint64_t depth, bytes;
            if (!source_own_access(g, stack, i, origin, width, &depth, &bytes) || depth > base.depth || bytes > size ||
                (bytes != 2 && bytes != 4 && bytes != 8) || bytes <= element || bytes <= local->alignment) continue;
            const uint64_t delta = base.depth - depth;
            if (delta <= size - bytes && !(delta % bytes)) local->alignment = (unsigned)bytes;
        }
        snprintf(local->name, sizeof(local->name), base.depth > origin ? "a%cStack_%llx" : "a%cHome_%llx", element == 1 ? 'u' : element == 2 ? 's' : element == 4 ? 'i' : 'l', (unsigned long long)(base.depth > origin ? base.depth - origin : offset));
        objects->exposable[objects->exposable_count++] = (xdc_ir_object){stack->root, offset, size};
        top = end + 1;
    }
    /* The cookie is no variable, and its slot is where the array before it ends. */
    for (size_t j = 0; !error && cookie_barrier && j < base_count; j++) {
        if (bases[j].indexed || bases[j].kept || bases[j].depth != barriers[cookie_barrier - 1]) continue;
        const uint64_t slot = (origin - bases[j].depth) & mask;
        unsigned char *live = source_live(g);
        if (!live) return "local object allocation failed";
        bool read = false;
        for (size_t i = 0; i < g->node_count; i++)
            if (live[i] && g->nodes[i].op == XDC_IR_LOAD && g->nodes[i].block != XDC_IR_NONE && g->blocks[g->nodes[i].block].reachable && stack->accesses[i].allocated && stack->accesses[i].offset == slot) read = true;
        free(live);
        if (read) return "the slot of the stack cookie is read";
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_node *n = g->nodes + i;
            if (!stack->accesses[i].allocated || stack->accesses[i].offset != slot) continue;
            if (n->op == XDC_IR_LOAD) { /* The check at the end, which is gone. */
                n->op = XDC_IR_UNDEFINED;
                n->input_count = 0;
                n->effects = 0;
            }
            if (n->op != XDC_IR_STORE || n->origin.address != cookie_store) continue;
            n->op = XDC_IR_COPY;
            n->input_count = 1;
            n->effects = 0;
        }
        if (!xdc_ir_refresh(g)) error = "local object allocation failed";
        break;
    }
    /* The one object has everything a number may reach, or the function is refused. */
    for (size_t i = 0; !error && g->window16 && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        const xdc_stack_access *access = stack->accesses + i;
        if ((n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || !(access->allocated || access->indexed)) continue;
        const uint64_t at = access->indexed ? access->object_offset : access->offset, depth = (0 - at) & mask;
        bool inside = !(at & sign);
        for (size_t k = 0; k < barrier_count; k++) inside = inside || barriers[k] == depth;
        for (size_t k = 0; k < objects->local_count; k++) inside = inside || (objects->locals[k].count && ((at - objects->locals[k].offset) & mask) < objects->locals[k].size);
        if (!inside) error = "a frame whose address is a number is not one object";
    }
    return error;
}
/* The unsigned integer type of that many bytes. */
static xdc_type_id source_integer_of(const xdc_type_graph *types, uint64_t size)
{
    for (size_t t = 0; types && t < types->count; t++)
        if (types->nodes[t].kind == XDC_TYPE_INTEGER && types->nodes[t].sized && types->nodes[t].size == size && !types->nodes[t].is_signed && types->nodes[t].name) return (xdc_type_id)t;
    return XDC_TYPE_NONE;
}
/* C modes: a frame variable that is also read in part (its low byte, one half
 * of a double) is an integer object: C reads the part out of it, or through
 * its address, and either way gets the bytes the machine reads. */
static const char *source_mixed_slots(source_objects *objects, xdc_ir_graph *g, const xdc_type_graph *types, unsigned width)
{
    xdc_memory memory = {0};
    if (!xdc_memory_init_with_frames(&memory, g, objects->memory, objects->memory_count, NULL, 0, 0)) return memory.error;
    const char *error = NULL;
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        xdc_memory_address address;
        if (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) continue;
        const xdc_ir_type type = n->op == XDC_IR_LOAD ? n->type : g->nodes[n->inputs[2]].type;
        if (!xdc_memory_resolve_address(&memory, n->inputs[1], &address)) error = memory.error;
        for (size_t j = 0; !error && address.kind == XDC_MEMORY_STACK_RELATIVE && j < objects->local_count; j++) {
            xdc_source_local_object *local = objects->locals + j;
            const uint64_t offset = (address.offset - local->offset) & xdc_pc_width_mask(width);
            if (local->type != XDC_TYPE_NONE || address.base != local->base || offset >= local->size || type.bits / 8 > local->size - offset) continue;
            /* A store at either end of the slot is written as it is. */
            if (n->op == XDC_IR_LOAD ? (offset || type.bits != local->size * 8) && type.kind == XDC_IR_INTEGER : offset && offset + type.bits / 8 != local->size) local->type = source_integer_of(types, local->size);
        }
    }
    xdc_memory_free(&memory);
#undef SOURCE_OWN
    return error;
}
/* A frame scalar reached by a choice of addresses must survive in C.
 * Publishing its exact range also prevents private-memory propagation
 * from assuming an indirect update cannot touch a later direct load. */
static const char *source_addressed_scalar(source_objects *objects, const xdc_stack_proof *stack, const xdc_type_graph *types, unsigned width, uint64_t offset)
{
    const unsigned bytes = width / 8;
    const uint64_t mask = xdc_pc_width_mask(width);
    if (!stack->has_frame || stack->frame.size < bytes || ((offset - stack->frame.offset) & mask) > stack->frame.size - bytes)
        return "addressed scalar outside the common frame";
    for (size_t q = 0; q < objects->local_count; q++) {
        const xdc_source_local_object *prev = objects->locals + q;
        if (prev->offset == offset && prev->size == bytes) return NULL;
        if (((offset - prev->offset) & mask) < prev->size || ((prev->offset - offset) & mask) < bytes)
            return "overlap with addressed scalar";
    }
    if (objects->local_count == 64 || objects->exposable_count == 64) return "local object count limit";
    xdc_type_id type = XDC_TYPE_NONE;
    for (size_t i = 0; types && i < types->count; i++)
        if (types->nodes[i].kind == XDC_TYPE_INTEGER && !types->nodes[i].is_signed && types->nodes[i].size == bytes && types->nodes[i].name) {
            type = (xdc_type_id)i;
            break;
        }
    if (type == XDC_TYPE_NONE) return "addressed scalar type";
    xdc_source_local_object *local = objects->locals + objects->local_count++;
    *local = (xdc_source_local_object){stack->root, offset, bytes, type, {0}, {0}};
    if (offset >> (width - 1)) snprintf(local->name, sizeof(local->name), "uStack_%llx", (unsigned long long)((0 - offset) & mask));
    else snprintf(local->name, sizeof(local->name), "uHome_%llx", (unsigned long long)offset);
    objects->exposable[objects->exposable_count++] = (xdc_ir_object){stack->root, offset, bytes};
    return NULL;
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
    for (size_t i = 0; !error && stack->accesses && i < g->node_count; i++)
        if (stack->accesses[i].addressed_scalar)
            error = source_addressed_scalar(objects, stack, types, width, stack->accesses[i].object_offset);
    /* C object model: a frame address passed where the callee declares a
     * pointer to a complete record names an object of that record type
     * (Ghidra types such a stack object from the prototype). */
    if (!error && f->c_object_model && stack->has_frame && types) {
        xdc_memory probe = {0};
        if (!xdc_memory_init_with_frames(&probe, g, objects->memory, objects->memory_count, &stack->frame, 1, 0)) error = probe.error;
        uint64_t *alloc_offsets = NULL, *call_offsets = NULL;
        size_t alloc_count = 0, alloc_cap = 0, call_count = 0, call_cap = 0;
        typedef struct {
            uint64_t offset, stride;
        } strided_access;
        strided_access *strided_list = NULL;
        size_t strided_count = 0, strided_cap = 0;
        bool stride_lists_built = false;
        typedef struct {
            uint64_t offset, bytes;
        } char_store;
        char_store *char_stores = NULL;
        size_t char_store_count = 0, char_store_cap = 0;
        bool char_stores_built = false;
        const xdc_ir_id resolved_root = xdc_ir_resolve(g, stack->root);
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
                    if (!stride_lists_built) {
                        stride_lists_built = true;
                        for (size_t s2 = 0; s2 < g->node_count; s2++) {
                            if (stack->accesses[s2].allocated) {
                                if (alloc_count == alloc_cap) {
                                    size_t next_cap = alloc_cap ? alloc_cap * 2 : 64;
                                    uint64_t *grown = realloc(alloc_offsets, next_cap * sizeof(*alloc_offsets));
                                    if (!grown) {
                                        error = "out of memory";
                                        break;
                                    }
                                    alloc_offsets = grown;
                                    alloc_cap = next_cap;
                                }
                                alloc_offsets[alloc_count++] = stack->accesses[s2].offset;
                            }
                            const xdc_ir_node *m = g->nodes + s2;
                            if (m->op == XDC_IR_CALL && m->block != XDC_IR_NONE && g->blocks[m->block].reachable) {
                                for (size_t a2 = 1; a2 < m->input_count; a2++) {
                                    xdc_memory_address other;
                                    if (!xdc_memory_resolve_address(&probe, m->inputs[a2], &other) || other.kind != XDC_MEMORY_STACK_RELATIVE ||
                                        other.base != stack->root)
                                        continue;
                                    if (call_count == call_cap) {
                                        size_t next_cap = call_cap ? call_cap * 2 : 64;
                                        uint64_t *grown = realloc(call_offsets, next_cap * sizeof(*call_offsets));
                                        if (!grown) {
                                            error = "out of memory";
                                            break;
                                        }
                                        call_offsets = grown;
                                        call_cap = next_cap;
                                    }
                                    call_offsets[call_count++] = other.offset;
                                }
                                if (error) break;
                            }
                            if ((m->op == XDC_IR_LOAD || m->op == XDC_IR_STORE) && m->block != XDC_IR_NONE && g->blocks[m->block].reachable && !stack->accesses[s2].allocated) {
                                xdc_memory_address anchor;
                                uint64_t stride;
                                if (xdc_memory_address_stride(&probe, m->inputs[1], &anchor, &stride) &&
                                    xdc_ir_resolve(g, anchor.base) == resolved_root && stride) {
                                    if (strided_count == strided_cap) {
                                        size_t next_cap = strided_cap ? strided_cap * 2 : 32;
                                        strided_access *grown = realloc(strided_list, next_cap * sizeof(*strided_list));
                                        if (!grown) {
                                            error = "out of memory";
                                            break;
                                        }
                                        strided_list = grown;
                                        strided_cap = next_cap;
                                    }
                                    strided_list[strided_count++] = (strided_access){anchor.offset, stride};
                                }
                            }
                        }
                        if (error) break;
                    }
                    uint64_t upper = (stack->frame.offset + stack->frame.size - address.offset) & mask;
                    for (size_t s2 = 0; s2 < alloc_count; s2++) {
                        uint64_t at = (alloc_offsets[s2] - address.offset) & mask;
                        if (at >= record->size && at < upper) upper = at;
                    }
                    /* Another frame address handed to a call starts another object. */
                    for (size_t c2 = 0; c2 < call_count; c2++) {
                        uint64_t at = (call_offsets[c2] - address.offset) & mask;
                        if (at && at < upper) upper = at;
                    }
                    bool strided = false;
                    for (size_t s2 = 0; s2 < strided_count && !strided; s2++) {
                        uint64_t from = (strided_list[s2].offset - address.offset) & mask;
                        /* A scalar array's index may carry a constant element
                         * adjustment: its anchor may sit up to one extent away. */
                        bool near = from < upper || (scalar && (from == upper || ((address.offset - strided_list[s2].offset) & mask) <= upper));
                        if (near && strided_list[s2].stride % record->size == 0) strided = true;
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
                    if (!char_stores_built) {
                        char_stores_built = true;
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
                            if (char_store_count == char_store_cap) {
                                size_t next_cap = char_store_cap ? char_store_cap * 2 : 64;
                                char_store *grown = realloc(char_stores, next_cap * sizeof(*char_stores));
                                if (!grown) {
                                    error = "out of memory";
                                    break;
                                }
                                char_stores = grown;
                                char_store_cap = next_cap;
                            }
                            char_stores[char_store_count++] = (char_store){at.offset, g->nodes[st->inputs[2]].type.bits / 8};
                        }
                        if (error) break;
                    }
                    uint64_t extent = 0;
                    bool grew = true;
                    while (grew && extent < 4096) {
                        grew = false;
                        for (size_t s = 0; s < char_store_count; s++) {
                            uint64_t from = (char_stores[s].offset - address.offset) & mask, bytes = char_stores[s].bytes;
                            if (from <= extent && from + bytes > extent) {
                                extent = from + bytes;
                                grew = true;
                            }
                        }
                    }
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
        free(alloc_offsets);
        free(call_offsets);
        free(strided_list);
        free(char_stores);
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
        error = source_frame_arrays(f, objects, g, types, stack, width, cookie_store, saves, a32, f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS ? 32 : 0, f->variadic_area == -1 ? 0x28 : 0, f->family == XXDECOMPILER_FAMILY_X86);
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
    if (!error && hint_count && f->msvc_c && types) error = source_mixed_slots(objects, g, types, width);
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
                    /* C: fewer bytes of an integer slot than it has are read
                     * from the variable's own memory (the printer writes
                     * *(T *)((uint8_t *)&v + k)), which is what the code does. */
                    if (f->msvc_c && local->scalar.kind == XDC_IR_INTEGER && n->type.kind == XDC_IR_INTEGER && n->type.bits && n->type.bits % 8 == 0 &&
                        n->type.bits < local->size * 8 && offset + n->type.bits / 8 <= local->size) {
                        recovered_types[i] = n->type;
                        objects->retain_loads[i] = 2;
                        continue;
                    }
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
                    /* C: other bytes of an array made of integers than one of
                     * its elements (a member of a structure in an array of
                     * them) are read from the array's own memory. */
                    if (!covered && f->msvc_c && local->count && element_node && element_node->kind == XDC_TYPE_INTEGER && n->type.kind == XDC_IR_INTEGER &&
                        n->type.bits && n->type.bits % 8 == 0 && offset + n->type.bits / 8 <= local->size) {
                        objects->retain_loads[i] = 2;
                        recovered_types[i] = n->type;
                        continue;
                    }
                    if (!covered) {
                        error = "local aggregate load needs an exact scalar member";
                        break;
                    }
                    objects->retain_loads[i] = 1;
                    recovered_types[i] = n->type;
                    continue;
                }
                if (f->msvc_c && width < 64 && n->type.kind == XDC_IR_INTEGER && n->type.bits == 64 && field->kind == XDC_TYPE_INTEGER && field->size == 8 &&
                    ((!local->count && !offset && local->size == 8) || (local->count && element_node == field && !(offset % 8) && offset + 8 <= local->size))) {
                    /* A double kept as its bits, read as a whole scalar or
                     * an aligned element of a synthesized local array. */
                    recovered_types[i] = n->type;
                    objects->retain_loads[i] = 1;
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
/* For every value the nodes that read it, in their order: list[first[v]] up to
 * list[first[v + 1]]. One block to free, or NULL without memory. */
static uint32_t *source_value_readers(const xdc_ir_graph *g, uint32_t **list)
{
    size_t count = 0;
    for (size_t i = 0; i < g->node_count; i++) count += g->nodes[i].input_count;
    uint32_t *first = (uint32_t *)calloc(g->node_count + 2 + count, sizeof(*first));
    if (!first) return NULL;
    *list = first + g->node_count + 2;
    for (int fill = 0; fill < 2; fill++) {
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            for (size_t a = 0; a < n->input_count; a++) {
                const xdc_ir_id v = xdc_ir_resolve(g, n->inputs[a]);
                bool again = v >= g->node_count;
                for (size_t b = 0; !again && b < a; b++) again = xdc_ir_resolve(g, n->inputs[b]) == v;
                if (again) continue;
                if (fill) (*list)[first[v + 1]++] = (uint32_t)i;
                else first[v + 2]++;
            }
        }
        if (!fill)
            for (size_t i = 2; i < g->node_count + 2; i++) first[i] += first[i - 1];
    }
    return first;
}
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
            if (found != SIZE_MAX && f->msvc_c && ((o->offset - objects->locals[found].offset) & mask) < objects->locals[found].size &&
                o->size <= objects->locals[found].size - ((o->offset - objects->locals[found].offset) & mask)) {
                /* The slot this access widened covers it: a part of that one. */
                memmove(objects->locals + k, objects->locals + k + 1, (objects->local_count - k - 1) * sizeof(*objects->locals));
                objects->local_count--;
                k--;
                continue;
            }
            if (o->offset != address.offset && f->msvc_c) {
                /* A part of the other, or two parts of what is read whole. */
                const bool below = ((o->offset - address.offset) & mask) < 8;
                const uint64_t from = below ? address.offset : o->offset, to = (address.offset - from + bits / 8) & mask, end = (o->offset - from + o->size) & mask;
                const uint64_t size = to > end ? to : end;
                if ((size == 2 || size == 4 || size == 8) && (found == SIZE_MAX || found == k)) {
                    o->offset = from;
                    o->size = size;
                    o->scalar = (xdc_ir_type){(unsigned)size * 8, XDC_IR_INTEGER, false, 0, false};
                    found = k;
                    /* What it now covers belongs to it as well. */
                    for (size_t q = first; q < objects->local_count;) {
                        const xdc_source_local_object *other = objects->locals + q;
                        const uint64_t delta_in = (other->offset - from) & mask;
                        if (q != found && delta_in < size && other->size <= size - delta_in) {
                            memmove(objects->locals + q, objects->locals + q + 1, (objects->local_count - q - 1) * sizeof(*objects->locals));
                            objects->local_count--;
                            if (found > q) found--;
                        } else q++;
                    }
                    break; /* Any other overlap is found below. */
                }
            }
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
    for (size_t k = first; !error && f->msvc_c && k < objects->local_count; k++)
        for (size_t q = first; q < k; q++)
            if (((objects->locals[k].offset - objects->locals[q].offset) & mask) < objects->locals[q].size || ((objects->locals[q].offset - objects->locals[k].offset) & mask) < objects->locals[k].size)
                error = "implicit frame slots overlap at different offsets";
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
    uint32_t *readers = NULL, *first_reader = error ? NULL : source_value_readers(g, &readers);
    if (!error && !first_reader) error = "local object allocation failed";
    for (size_t i = 0; !error && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (!first_reader || (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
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
                for (uint32_t at = first_reader[frontier[head]]; at < first_reader[frontier[head] + 1] && !floating; at++) {
                    const uint32_t u = readers[at];
                    const xdc_ir_node *m = g->nodes + u;
                    if (m->op == XDC_IR_FP_I_TO_F || m->op == XDC_IR_FP_U_TO_F) continue; /* An integer converted, not reinterpreted. */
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
    free(first_reader);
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
        if (f->variadic_area == -1 && o->offset < 0x28) snprintf(o->name, sizeof(o->name), "%sHome_%llx", prefix, (unsigned long long)o->offset);
        else snprintf(o->name, sizeof(o->name), "%sStack_%llx", prefix, (unsigned long long)magnitude);
    }
    for (size_t k = 0; !error && k < objects->local_count; k++)
        for (size_t e = 0; e < objects->end_count; e++)
            if (objects->locals[k].offset == objects->ends[e]) error = "the address of a saved register or the stack cookie is handed out";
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
static unsigned char *source_live_outputs(const xdc_ir_graph *g, bool include_effects)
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
        if (n->block < g->block_count && g->blocks[n->block].reachable &&
            (n->op == XDC_IR_STORE || n->op == XDC_IR_CALL ||
             (include_effects && (n->effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE | XDC_IR_EFFECT_FP_STATE)))))
            SOURCE_MARK((xdc_ir_id)i);
    }
    for (size_t b = 0; b < g->block_count; b++)
        if (g->blocks[b].reachable) {
            if (g->blocks[b].condition != XDC_IR_NONE) SOURCE_MARK(g->blocks[b].condition);
            if (g->blocks[b].result != XDC_IR_NONE) SOURCE_MARK(g->blocks[b].result);
        }
    while (tail) {
        const xdc_ir_node *n = g->nodes + work[--tail];
        if (!include_effects && n->op != XDC_IR_STORE && n->op != XDC_IR_CALL && n->type.kind != XDC_IR_MEMORY && n->facts_reached && xdc_pc_bits_constant(n->facts)) continue;
        for (size_t a = 0; a < n->input_count; a++) SOURCE_MARK(n->inputs[a]);
    }
#undef SOURCE_MARK
    free(work);
    return live;
}
static unsigned char *source_live(const xdc_ir_graph *g)
{
    return source_live_outputs(g, false);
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
/* Which bits of the frame slot at `at` the memory state may still have from
 * before the function: what the stores that reach it leave of them. unset
 * holds the same for values. false where a store cannot be told from the slot. */
static bool source_slot_unset(xdc_memory *memory, const xdc_ir_graph *g, xdc_ir_id state, const xdc_memory_address *slot, unsigned bytes, const uint64_t *unset,
                              unsigned char *seen, xdc_ir_id *pending, uint64_t *left)
{
    const uint64_t mask = xdc_pc_width_mask(slot->bits);
    /* A byte store followed by a word load combines the stored bits
     * with the previous state of every other byte in the word. */
    for (unsigned byte = 0; byte < bytes; byte++) {
        const unsigned shift = 8 * (g->big_endian ? bytes - 1 - byte : byte);
        size_t count = 0;
        memset(seen, 0, g->node_count);
        pending[count++] = state;
        seen[state] = 1;
        while (count) {
            const xdc_ir_node *n = g->nodes + pending[--count];
            if (n->op == XDC_IR_MEMORY_ENTRY) *left |= UINT64_C(0xff) << shift;
            if (n->op == XDC_IR_STORE) {
                xdc_memory_address at;
                const unsigned stored = g->nodes[n->inputs[2]].type.bits / 8;
                if (!xdc_memory_resolve_address(memory, n->inputs[1], &at)) return false;
                /* Nobody has the slot's address, and another write would only set more. */
                if (at.kind == XDC_MEMORY_STACK_RELATIVE) {
                    if (at.base != slot->base) return false;
                    const uint64_t delta = (slot->offset + byte - at.offset) & mask;
                    if (delta < stored) {
                        if (stored > 8) return false;
                        const unsigned pos = g->big_endian ? stored - 1 - (unsigned)delta : (unsigned)delta;
                        *left |= (unset[xdc_ir_resolve(g, n->inputs[2])] >> (8 * pos) & 0xff) << shift;
                        continue;
                    }
                }
            }
            size_t from = 0;
            for (size_t i = 0; i < n->input_count; i++) {
                const xdc_ir_id input = n->inputs[i];
                if (g->nodes[input].type.kind != XDC_IR_MEMORY) continue;
                from++;
                if (!seen[input]) seen[input] = 1, pending[count++] = input;
            }
            if (!from && n->op != XDC_IR_MEMORY_ENTRY) return false;
        }
    }
    return true;
}
/* A slot written in parts is read whole, changed in one part and written back:
 * whether nothing but such writes ever sees the bits nothing had set. The slot
 * is not exposed (source_unset_read), so no pointer reads it. */
static bool source_unset_overwritten(xdc_memory *memory, const xdc_ir_graph *g, const xdc_memory_address *slot, unsigned bytes)
{
    if (!bytes || bytes > 8 || xdc_memory_exposed(memory, *slot, bytes)) return false;
    const uint64_t mask = xdc_pc_width_mask(slot->bits);
    uint64_t *unset = calloc(g->node_count, sizeof(*unset));
    unsigned char *seen = calloc(g->node_count, 1);
    xdc_ir_id *pending = calloc(g->node_count, sizeof(*pending));
    /* The read-modify-write also sets flags. Only those that reach a
     * use can observe a field that the following write will replace. */
    unsigned char *live = source_live_outputs(g, true);
    bool ok = unset && seen && pending && live, changed = true;
    /* A bit once in stays in: 64 rounds a node at most, few in practice. */
    for (unsigned round = 0; ok && changed; round++) {
        changed = false;
        if (round == 64) ok = false;
        for (size_t i = 0; ok && i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            uint64_t in[2] = {0, 0}, all = 0, now = 0, c = 0;
            bool any = false;
            if (!live[i] || xdc_ir_resolve(g, (xdc_ir_id)i) != i || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            if (n->op == XDC_IR_LOAD) {
                xdc_memory_address at;
                if (!xdc_memory_resolve_address(memory, n->inputs[1], &at)) ok = false;
                else if (at.kind == XDC_MEMORY_STACK_RELATIVE) {
                    const uint64_t inside = (at.offset - slot->offset) & mask;
                    const unsigned width = n->type.bits / 8;
                    if (at.base != slot->base) ok = false;
                    else if (inside < bytes || ((slot->offset - at.offset) & mask) < width) {
                        ok = width && inside < bytes && inside + width <= bytes && !(n->effects & XDC_IR_EFFECT_VOLATILE) &&
                             source_slot_unset(memory, g, n->inputs[0], &at, width, unset, seen, pending, &now);
                    }
                }
                if (unset[xdc_ir_resolve(g, n->inputs[1])]) ok = false;
            } else {
                for (size_t k = 0; k < n->input_count; k++) {
                    const uint64_t bits = unset[xdc_ir_resolve(g, n->inputs[k])];
                    any = any || bits;
                    all |= bits;
                    if (k < 2) in[k] = bits;
                }
                if (!any) continue;
                const uint64_t width = n->type.bits && n->type.bits <= 64 ? xdc_pc_width_mask(n->type.bits) : 0;
                const xdc_ir_node *second = n->input_count == 2 ? g->nodes + xdc_ir_resolve(g, n->inputs[1]) : NULL;
                const xdc_ir_node *first = n->input_count == 2 ? g->nodes + xdc_ir_resolve(g, n->inputs[0]) : NULL;
                if (second && second->op == XDC_IR_CONSTANT) c = second->immediate;
                if (n->op == XDC_IR_STORE) {
                    /* Into the slot itself, whose loads carry it on. */
                    xdc_memory_address at;
                    const unsigned stored = g->nodes[n->inputs[2]].type.bits / 8;
                    ok = stored && stored <= bytes && !unset[xdc_ir_resolve(g, n->inputs[1])] && !(n->effects & XDC_IR_EFFECT_VOLATILE) &&
                         xdc_memory_resolve_address(memory, n->inputs[1], &at) && at.kind == XDC_MEMORY_STACK_RELATIVE && at.base == slot->base &&
                         ((at.offset - slot->offset) & mask) <= bytes - stored;
                    continue;
                }
                if (!width) ok = false;
                else if (n->op == XDC_IR_PHI || n->op == XDC_IR_COPY || n->op == XDC_IR_BITCAST || n->op == XDC_IR_TRUNC || n->op == XDC_IR_ZEXT) now = all & width;
                else if (n->op == XDC_IR_INSERT && second && n->immediate < 64 && second->type.bits <= 64) now = (in[0] & ~(xdc_pc_width_mask(second->type.bits) << n->immediate)) | in[1] << n->immediate;
                else if (n->op == XDC_IR_EXTRACT && n->immediate < 64) now = in[0] >> n->immediate & width;
                else if (n->op == XDC_IR_AND && second && second->op == XDC_IR_CONSTANT) now = in[0] & c;
                else if (n->op == XDC_IR_AND && first && first->op == XDC_IR_CONSTANT) now = in[1] & first->immediate;
                else if (n->op == XDC_IR_OR || n->op == XDC_IR_XOR) now = all;
                else if (n->op == XDC_IR_SHL && second && second->op == XDC_IR_CONSTANT && c < 64) now = in[0] << c & width;
                else if (n->op == XDC_IR_LSHR && second && second->op == XDC_IR_CONSTANT && c < 64) now = in[0] >> c;
                else ok = false;
            }
            if (ok && (now & ~unset[i])) unset[i] |= now, changed = true;
        }
    }
    for (uint32_t b = 0; ok && b < g->block_count; b++)
        if (g->blocks[b].reachable && ((g->blocks[b].result != XDC_IR_NONE && unset[xdc_ir_resolve(g, g->blocks[b].result)]) || (g->blocks[b].condition != XDC_IR_NONE && unset[xdc_ir_resolve(g, g->blocks[b].condition)]))) ok = false;
    free(live);
    free(unset);
    free(seen);
    free(pending);
    return ok;
}
/* Argument slots of an inferred signature. The cells of an 8-bit processor are
 * bytes and pairs: a few 64-bit arguments fill sixteen. */
static size_t source_most_slots(const xxdecompiler_source_function *f)
{
    if (!f->machine && f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_32) return 16;
    return f->machine && ((const xdc_source_machine *)f->machine)->kind != XDC_SOURCE_MACHINE_M68K ? 16 : 8;
}
static bool source_local_storage(source_objects *objects, const xdc_ir_graph *g, const xdc_stack_proof *stack, bool display, bool c_mode, xxdecompiler_result *r)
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
            source_value_used(g, (xdc_ir_id)i) && !source_only_argument(g, (xdc_ir_id)i) && !source_only_stored_back(&memory, g, (xdc_ir_id)i, &proof)) {
            xdc_source_local_object *scalar = NULL;
            xdc_memory_address slot = proof.address;
            unsigned bytes = n->type.bits / 8;
            for (size_t k = 0; k < objects->local_count; k++) {
                xdc_source_local_object *local = objects->locals + k;
                if (!local->count && local->scalar.kind == XDC_IR_INTEGER && local->scalar.bits == local->size * 8 &&
                    local->base == slot.base && local->size >= bytes && local->size <= 8 &&
                    ((slot.offset - local->offset) & xdc_pc_width_mask(slot.bits)) <= local->size - bytes) {
                    scalar = local;
                    bytes = (unsigned)local->size;
                    slot.offset = local->offset;
                    break;
                }
            }
            if (!source_unset_overwritten(&memory, g, &slot, bytes))
                error = "read of a stack variable that nothing has set";
            /* C still reads the scalar on the first update. Give its
             * unobserved incoming bits a defined value. */
            else if (scalar) scalar->initial_zero = true;
        }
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
/* A 16-bit C float occupies two words, a double four. A separate
 * access to one of the other words contradicts a scalar argument. */
static unsigned source_x86_real_float_words(const xdc_x86_callee_contract *c, unsigned j)
{
    if (j >= 16 || !((c->float_slots & ~c->integer_slots) >> j & 1)) return 0;
    const unsigned words = c->wide_slots >> j & 1 ? 4 : 2;
    if (j + words > 16 || j + words > c->stack_slots || ((c->float_slots | c->integer_slots) >> j & ((1u << words) - 2))) return 0;
    return words;
}
/* Number of additional 16-bit words occupied by the floating arguments. */
static unsigned source_x86_real_extra_words(const xdc_x86_callee_contract *c, unsigned slots)
{
    unsigned extra = 0;
    for (unsigned j = 0; j < slots && j < 16; j++) {
        const unsigned words = source_x86_real_float_words(c, j);
        if (words && j + words <= slots) extra += words - 1;
    }
    return extra;
}
/* Keep two-word arguments together only if there is evidence of a single
 * scalar double and no separate read of the high word. */
static unsigned source_x86_doubles(const xdc_x86_callee_contract *c, unsigned words)
{
    if (words > 32) return 0;
    unsigned candidates = c->wide_slots & c->float_slots & ~c->integer_slots;
    candidates &= ~((c->float_slots | c->integer_slots) >> 1);
    unsigned doubles = 0;
    for (unsigned j = 0; j + 1 < words; j++)
        if (candidates >> j & 1) doubles |= 1u << j++;
    return doubles;
}
static unsigned source_x86_double_count(unsigned doubles)
{
    unsigned count = 0;
    for (; doubles; doubles &= doubles - 1) count++;
    return count;
}
static bool source_slot_known(const xdc_x86_callee_contract *c, unsigned slot)
{
    return slot < 16 && !(c->stack_spanned >> slot & 1) && !c->stack_open && !c->path_lost && !c->cut && !c->frame_address && !c->variable_slot && !c->passes_variable;
}
static bool source_slot_unread(const xdc_x86_callee_contract *c, unsigned slot)
{
    return source_slot_known(c, slot) && !c->stack_bits[slot];
}
#endif
static const char passes_variable[] = "callee ends in a function of variable arguments, which may take more of the caller's";
/* The other bodies of the image, whichever processor's. */
typedef struct source_bodies {
#if XXDECOMPILER_ENABLE_X86
    const xdc_x86_image *x86;
#endif
#if XXDECOMPILER_ENABLE_ARM
    const xdc_arm32_code *a32;
    const xdc_arm64_code *a64;
#endif
    uint64_t address, size;
} source_bodies;
/* False only without memory; outside the image the contract says nothing. */
static bool source_body_scan(const source_bodies *b, uint64_t entry, xdc_x86_callee_contract *contract)
{
    if (entry < b->address || entry - b->address >= b->size) return true;
#if XXDECOMPILER_ENABLE_X86
    if (b->x86) return xdc_x86_callee_scan(b->x86, entry, contract);
#endif
#if XXDECOMPILER_ENABLE_ARM
    if (b->a32) return xdc_arm32_callee_scan(b->a32, (uint32_t)entry & ~(uint32_t)b->a32->thumb, contract);
    if (b->a64) return xdc_arm64_callee_scan(b->a64, entry, contract);
#endif
    (void)contract;
    return true;
}
/* The register of the result's other half: X1, R1, RDX (not on Windows), EDX. */
static bool source_second_result(const source_bodies *b, unsigned reg)
{
#if XXDECOMPILER_ENABLE_X86
    if (b->x86) return reg == 2 && (b->x86->mode == 32 || b->x86->sysv);
#endif
#if XXDECOMPILER_ENABLE_ARM
    if (b->a32 || b->a64) return reg == 1;
#endif
    (void)b, (void)reg;
    return false;
}
/* Whether the value is, on every path, what a call left in register `reg`: that
 * of a call through a pointer, or of one to a body that does write it. No
 * compiler keeps anything there, not even one that knows the body. In the
 * register after the result's it may be the other half of what the call
 * returned: `half` says so where the body does not show the contrary. */
static bool source_call_leftover(const source_bodies *image, const xdc_ir_graph *g, xdc_ir_id value, unsigned reg, bool *half, bool *ok)
{
    enum { MOST = 32 };
    xdc_ir_id queue[MOST];
    size_t count = 1;
    bool entered = false, left = false, second = source_second_result(image, reg);
    *half = false;
    queue[0] = xdc_ir_resolve(g, value);
    for (size_t head = 0; head < count; head++) {
        if (queue[head] >= g->node_count) return false;
        const xdc_ir_node *n = g->nodes + queue[head];
        /* What the caller had there, on the other paths: an argument of this
         * function would have been kept over the call. */
        if (reg < g->variable_count && queue[head] == xdc_ir_resolve(g, g->initial[reg])) {
            entered = true;
            continue;
        }
        if (n->op == XDC_IR_UNDEFINED) {
            left = true;
            const xdc_ir_node *call = NULL;
            for (size_t i = 0; !call && i < g->node_count; i++)
                if (g->nodes[i].op == XDC_IR_CALL && g->nodes[i].origin.address == n->origin.address) call = g->nodes + i;
            if (!call || n->origin.operand != reg) return false;
            if (call->indirect_call) { /* It is taken to return one integer, but not where the next one may take two. */
                *half = *half || second;
                continue;
            }
            xdc_x86_callee_contract contract = {0};
            if (!source_body_scan(image, call->immediate, &contract)) return *ok = false;
            *half = *half || (second && (contract.second_left || contract.path_lost || contract.open_left));
            if (!((contract.guessed || contract.path_lost ? contract.gpr_seen : contract.gpr_written) >> reg & 1) && !contract.calls_away) return false;
            continue;
        }
        if (n->op != XDC_IR_PHI && n->op != XDC_IR_COPY && n->op != XDC_IR_TRUNC) return false;
        for (size_t i = 0; i < n->input_count; i++) {
            const xdc_ir_id next = xdc_ir_resolve(g, n->inputs[i]);
            size_t k = 0;
            while (k < count && queue[k] != next) k++;
            if (k < count) continue;
            if (count == MOST) return false;
            queue[count++] = next;
        }
    }
    return left || !entered;
}
/* Whether a call destroyed the value on one of the ways it comes. What the
 * function was entered with is not that. */
static bool source_destroyed(const xdc_ir_graph *g, xdc_ir_id id, unsigned depth)
{
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count || depth > 8) return false;
    const xdc_ir_node *n = g->nodes + id;
    if (n->op == XDC_IR_UNDEFINED) {
        for (size_t i = 0; i < g->variable_count; i++)
            if (g->initial[i] == id) return false;
        return true;
    }
    if (n->op != XDC_IR_PHI && n->op != XDC_IR_COPY && n->op != XDC_IR_TRUNC) return false;
    for (size_t i = 0; i < n->input_count; i++)
        if (xdc_ir_resolve(g, n->inputs[i]) != id && source_destroyed(g, n->inputs[i], depth + 1)) return true;
    return false;
}
/* Windows on x64: a variadic body stores R8 and R9 whatever it was passed. A
 * register that a call destroyed before holds no argument: 0 goes there. */
static bool source_x64_variadic(xdc_ir_graph *g, const xxdecompiler_source_function *f)
{
    bool changed = false;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->indirect_call || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        size_t k = 0;
        while (k < f->callee_count && f->callees[k].address != n->immediate) k++;
        /* What follows the named arguments is read off the registers: it ends before one that holds nothing. */
        while (k < f->callee_count && f->callees[k].variadic && !f->callees[k].format && n->input_count > f->callees[k].parameter_count + 1 &&
               g->nodes[n->inputs[n->input_count - 1]].type.kind == XDC_IR_INTEGER && source_destroyed(g, n->inputs[n->input_count - 1], 0)) {
            g->nodes[i].input_count--;
            changed = true;
        }
        if (k == f->callee_count || f->callees[k].variadic || f->callees[k].parameter_count + 1 != n->input_count) continue;
        for (size_t j = 0; j < f->callees[k].parameter_count; j++) {
            if (!f->callees[k].parameters[j].variadic_only) continue;
            xdc_ir_node *value = g->nodes + n->inputs[j + 1];
            if (value->op != XDC_IR_COPY || value->input_count != 1 || value->type.kind != XDC_IR_INTEGER || !source_destroyed(g, value->inputs[0], 0)) continue;
            free(value->inputs);
            value->inputs = NULL;
            value->input_count = 0;
            value->op = XDC_IR_CONSTANT;
            value->immediate = 0;
            value->replacement = XDC_IR_NONE;
            changed = true;
        }
    }
    return !changed || xdc_ir_refresh(g);
}
#if XXDECOMPILER_ENABLE_ARM
/* The low half when `value` is the 32-bit result of a call whose body is known, in a register with an undefined upper half. */
static xdc_ir_id source_low_result(const source_bodies *bodies, const xdc_ir_graph *g, xdc_ir_id value, bool *ok)
{
    const xdc_ir_node *n = g->nodes + xdc_ir_resolve(g, value);
    if (n->op != XDC_IR_INSERT || n->type.bits != 64 || n->immediate || n->input_count != 2 || g->nodes[xdc_ir_resolve(g, n->inputs[0])].op != XDC_IR_UNDEFINED) return XDC_IR_NONE;
    const xdc_ir_id low = xdc_ir_resolve(g, n->inputs[1]);
    const xdc_ir_node *call = g->nodes + low;
    if (call->op != XDC_IR_CALL || call->indirect_call || call->type.kind != XDC_IR_INTEGER || call->type.bits != 32) return XDC_IR_NONE;
    xdc_x86_callee_contract contract = {0};
    if (!source_body_scan(bodies, call->immediate, &contract)) {
        *ok = false;
        return XDC_IR_NONE;
    }
    return !contract.path_lost && contract.result_bits && contract.result_bits <= 32 ? low : XDC_IR_NONE;
}
/* The test behind a condition, as an equality or a "less than", and whether the condition is its opposite. */
typedef struct source_test {
    xdc_ir_op op; /* COPY: the condition is no comparison, and is the first operand itself. */
    xdc_ir_id a, b;
    bool turned;
} source_test;
static source_test source_test_of(const xdc_ir_graph *g, xdc_ir_id id)
{
    source_test t = {XDC_IR_COPY, xdc_ir_resolve(g, id), XDC_IR_NONE, false};
    while (g->nodes[t.a].op == XDC_IR_XOR && g->nodes[t.a].type.bits == 1) {
        const xdc_ir_node *one = g->nodes + xdc_ir_resolve(g, g->nodes[t.a].inputs[1]);
        if (one->op != XDC_IR_CONSTANT || !(one->immediate & 1)) break;
        t.a = xdc_ir_resolve(g, g->nodes[t.a].inputs[0]);
        t.turned = !t.turned;
    }
    const xdc_ir_node *n = g->nodes + t.a;
    if (n->input_count != 2) return t;
    const xdc_ir_id x = xdc_ir_resolve(g, n->inputs[0]), y = xdc_ir_resolve(g, n->inputs[1]);
    switch (n->op) {
        case XDC_IR_EQ:
        case XDC_IR_NE: return (source_test){XDC_IR_EQ, x < y ? x : y, x < y ? y : x, t.turned != (n->op == XDC_IR_NE)};
        case XDC_IR_SLT:
        case XDC_IR_ULT: return (source_test){n->op, x, y, t.turned};
        case XDC_IR_SLE: return (source_test){XDC_IR_SLT, y, x, !t.turned};
        case XDC_IR_ULE: return (source_test){XDC_IR_ULT, y, x, !t.turned};
        default: return t;
    }
}
/* What two instructions with opposite conditions write (IT EQ; MOVS R0, #0; IT NE;
 * MOVS R0, #1) is one choice between the two: the third value is never taken. */
static bool source_arm_selects(xdc_ir_graph *g)
{
    bool any = false;
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < g->node_count; i++) {
            xdc_ir_node *n = g->nodes + i;
            if (n->op != XDC_IR_SELECT || n->replacement != XDC_IR_NONE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
            for (unsigned side = 1; side < 3; side++) {
                const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[side]);
                const xdc_ir_node *inner = g->nodes + in;
                if (in == i || inner->op != XDC_IR_SELECT) continue;
                const source_test a = source_test_of(g, n->inputs[0]), b = source_test_of(g, inner->inputs[0]);
                if (a.op != b.op || a.a != b.a || a.b != b.b) continue;
                n->inputs[side] = inner->inputs[a.turned != b.turned ? 3 - side : side];
                changed = any = true;
            }
        }
    }
    return !any || xdc_ir_refresh(g);
}
/* A callee that calls through a pointer may pass on what it finds in a register
 * it does not touch, so its prototype has all of them. Where the caller has
 * only what an earlier call left, or what it found itself where it takes no
 * argument, nothing is passed: 0. Nor is anything in the registers after it,
 * as arguments have no gaps. A prototype of all registers loses the last ones
 * where no call here passes them: `kept` has how many each callee keeps. */
static bool source_arm_leftovers(const source_bodies *bodies, xdc_ir_graph *g, const xxdecompiler_source_function *f, size_t kept[64])
{
    bool ok = true, changed = false, own_scanned = false;
    size_t needed[64] = {0};
    for (size_t k = 0; k < f->callee_count && k < 64; k++) kept[k] = f->callees[k].parameter_count;
    xdc_x86_callee_contract own = {0};
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->indirect_call || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xxdecompiler_source_callee *callee = NULL;
        for (size_t k = 0; !callee && k < f->callee_count; k++)
            if (f->callees[k].address == n->immediate) callee = f->callees + k;
        const size_t which = callee ? (size_t)(callee - f->callees) : 64;
        if (!callee || callee->variadic || callee->parameter_count + 1 != n->input_count) {
            if (which < 64) needed[which] = SIZE_MAX;
            continue;
        }
        xdc_x86_callee_contract contract = {0};
        bool scanned = false, half = false, gone[8] = {false};
        unsigned nothing = 8;
        for (size_t k = 0; ok && k < callee->parameter_count; k++) {
            const unsigned reg = callee->parameters[k].register_index;
            xdc_ir_node *value = g->nodes + g->nodes[i].inputs[k + 1];
            if (reg >= 8 || value->op != XDC_IR_COPY || value->input_count != 1 || value->type.kind == XDC_IR_FLOAT) continue;
            const xdc_ir_id given = xdc_ir_resolve(g, value->inputs[0]), low = source_low_result(bodies, g, given, &ok);
            const bool entry = g->nodes[given].op == XDC_IR_UNDEFINED && reg < g->variable_count && given == g->initial[reg];
            if (entry && !own_scanned) ok = source_body_scan(bodies, f->address, &own), own_scanned = true;
            if (!ok) break;
            half = false;
            if (low == XDC_IR_NONE && !(entry && own.complete && !own.gpr_bits[reg]) && !(reg > nothing && !(contract.read_gpr >> reg & 1)) && !source_call_leftover(bodies, g, given, reg, &half, &ok)) continue;
            if (!scanned) ok = source_body_scan(bodies, n->immediate, &contract);
            scanned = true;
            if (!ok || contract.passes_variable || contract.frame_address || contract.unread || !contract.gpr_written) break;
            if (contract.read_gpr >> reg & 1) continue;
            if (half && contract.gpr_bits[reg]) continue; /* It may hand on to a call through a pointer what is one. */
            if (low != XDC_IR_NONE) {
                if (value->type.bits != 64) continue;
                value->op = XDC_IR_ZEXT;
                value->inputs[0] = low;
                value->replacement = XDC_IR_NONE;
                changed = true;
                continue;
            }
            free(value->inputs);
            value->inputs = NULL;
            value->input_count = 0;
            value->op = XDC_IR_CONSTANT;
            value->immediate = 0;
            value->replacement = XDC_IR_NONE;
            changed = true;
            if (reg < nothing) nothing = reg;
            if (reg == k) gone[k] = true;
        }
        size_t passed = callee->parameter_count;
        while (passed && passed <= 8 && gone[passed - 1]) passed--;
        if (which < 64 && needed[which] < passed) needed[which] = passed;
    }
    for (size_t i = 0; ok && changed && i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->indirect_call || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        size_t k = 0;
        while (k < f->callee_count && f->callees[k].address != n->immediate) k++;
        if (k >= f->callee_count || k >= 64 || f->callees[k].parameter_count != (bodies->a64 ? 8u : 4u) || needed[k] >= f->callees[k].parameter_count) continue;
        kept[k] = needed[k];
        n->input_count = 1 + (uint32_t)kept[k];
    }
    return ok && (!changed || xdc_ir_refresh(g));
}
#endif
#if XXDECOMPILER_ENABLE_X86
/* The argument slots of a Microsoft x64 callee, from its own code: what the
 * body reads decides, and a register the caller handed on untouched is an
 * argument like one it wrote. */
static bool source_eax_free(const xxdecompiler_source_function *f)
{
    return f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS || (f->abi >= XXDECOMPILER_SOURCE_ABI_X86_CDECL && f->abi <= XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL);
}
/* Whether the LOAD may find what the STORE leaves: back from it over every path,
 * until another store to all of those bytes. */
static bool source_store_reaches(const xdc_ir_graph *g, xdc_memory *memory, xdc_ir_id load, xdc_ir_id store)
{
    xdc_memory_address at, to;
    xdc_ir_id *queue = malloc((g->node_count ? g->node_count : 1) * sizeof(*queue));
    unsigned char *queued = calloc(g->node_count ? g->node_count : 1, 1);
    size_t count = 0;
    bool reached = !queue || !queued || !xdc_memory_resolve_address(memory, g->nodes[load].inputs[1], &at);
    const uint64_t bytes = g->nodes[load].type.bits / 8;
    if (!reached) {
        queue[count++] = xdc_ir_resolve(g, g->nodes[load].inputs[0]);
        queued[queue[0]] = 1;
    }
    for (size_t head = 0; !reached && head < count; head++) {
        const xdc_ir_id id = queue[head];
        const xdc_ir_node *n = g->nodes + id;
        size_t from = n->input_count;
        if (id == store) reached = true;
        else if (n->op == XDC_IR_STORE) {
            const uint64_t size = g->nodes[n->inputs[2]].type.bits / 8;
            if (!xdc_memory_resolve_address(memory, n->inputs[1], &to)) reached = true;
            if (!reached && to.kind == XDC_MEMORY_STACK_RELATIVE && to.kind == at.kind && to.base == at.base && size >= bytes && at.offset - to.offset <= size - bytes) continue;
            from = 1;
        } else if (n->op != XDC_IR_PHI && from) from = 1;
        for (size_t k = 0; !reached && k < from; k++) {
            const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[k]);
            if (in >= g->node_count || g->nodes[in].type.kind != XDC_IR_MEMORY) reached = true;
            else if (!queued[in]) queued[in] = 1, queue[count++] = in;
        }
    }
    free(queue);
    free(queued);
    return reached;
}
static void source_unread_word(const xdc_ir_graph *g, xdc_memory *memory, xdc_ir_id load, xdc_ir_id *stores)
{
    /* The word was pushed for this call alone: PUSH ECX stores nothing that
     * anything but the callee could look at, so what it stores is 0 as well. */
    xdc_memory_proof proof;
    if (g->nodes[load].op != XDC_IR_LOAD || !xdc_memory_load(memory, load, &proof) || proof.forwarded_value == XDC_IR_NONE || proof.forwarded_bit_offset || proof.address.kind != XDC_MEMORY_STACK_RELATIVE) return;
    const xdc_ir_id pushed = xdc_ir_resolve(g, proof.forwarded_value);
    const xdc_memory_address at = proof.address;
    /* A value on some path only (a loop's PUSH ECX after XOR ECX, ECX before
     * it): no other load may find that word without a store of its own. An
     * address that is no constant displacement is in a C object, and no object
     * holds a word pushed for a call. */
    const bool whole = g->nodes[pushed].op == XDC_IR_UNDEFINED;
    xdc_ir_id store = XDC_IR_NONE, zero = XDC_IR_NONE, mixed[8];
    size_t mixed_count = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op == XDC_IR_CONSTANT && n->block == XDC_IR_NONE && n->type.kind == XDC_IR_INTEGER && n->type.bits == g->nodes[pushed].type.bits && (zero == XDC_IR_NONE || !n->immediate)) zero = (xdc_ir_id)i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (n->op == XDC_IR_STORE && xdc_ir_resolve(g, n->inputs[2]) == pushed) {
            xdc_memory_address to;
            if (!xdc_memory_resolve_address(memory, n->inputs[1], &to) || to.kind != at.kind || to.base != at.base || to.offset != at.offset) continue;
            if (store != XDC_IR_NONE) return;
            store = (xdc_ir_id)i;
        } else if (n->op == XDC_IR_LOAD && i != load) {
            if (!xdc_memory_load(memory, (xdc_ir_id)i, &proof)) return;
            if (proof.address.kind == at.kind && proof.address.base == at.base && proof.address.offset != at.offset && (n->type.bits == g->nodes[pushed].type.bits) &&
                !((proof.address.offset - at.offset) & (n->type.bits / 8 - 1)))
                continue; /* Another word. */
            const int64_t by = (int64_t)(proof.address.offset - at.offset);
            if (!whole && proof.forwarded_value == XDC_IR_NONE && proof.address.kind == at.kind && proof.address.base == at.base && by < (int64_t)g->nodes[pushed].type.bits / 8 && by > -(int64_t)(n->type.bits / 8)) {
                if (mixed_count == sizeof(mixed) / sizeof(*mixed)) return;
                mixed[mixed_count++] = (xdc_ir_id)i; /* Two values: neither may be this one. */
            }
            if (proof.forwarded_value != XDC_IR_NONE && xdc_ir_resolve(g, proof.forwarded_value) == pushed) return;
            for (unsigned b = 0; b < n->type.bits / 8 && b < 8; b++)
                if (proof.bytes[b].source != XDC_IR_NONE && xdc_ir_resolve(g, proof.bytes[b].source) == pushed) return;
        }
    }
    if (store == XDC_IR_NONE || zero == XDC_IR_NONE) return;
    for (size_t i = 0; i < mixed_count; i++)
        if (source_store_reaches(g, memory, mixed[i], store)) return;
    stores[store] = zero;
}
/* x86-32: whether the value is on every path what EAX, ECX or EDX held when the
 * function was entered, and its own body takes no argument there, or what a
 * call left in a register: a compiler
 * that knows the callee does not look passes the register as it stands. */
static bool source_entry_leftover(const xdc_ir_graph *g, const xdc_x86_callee_contract *own, xdc_ir_id value)
{
    xdc_ir_id queue[16];
    size_t count = 1;
    bool entry = false;
    queue[0] = xdc_ir_resolve(g, value);
    for (size_t i = 0; i < count; i++) {
        const xdc_ir_node *n = g->nodes + queue[i];
        if (n->op == XDC_IR_UNDEFINED) {
            unsigned r = 0;
            while (r < g->variable_count && queue[i] != g->initial[r]) r++;
            if (r < g->variable_count && (r > 2 || own->gpr_bits[r])) return false;
            entry = true; /* Else what a call left there. */
            continue;
        }
        if (n->op != XDC_IR_PHI && n->op != XDC_IR_COPY) return false;
        for (size_t k = 0; k < n->input_count; k++) {
            const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[k]);
            size_t q = 0;
            while (q < count && queue[q] != in) q++;
            if (q < count) continue;
            if (count == 16) return false;
            queue[count++] = in;
        }
    }
    return entry;
}
/* Whether nothing in this body can look at the word the STORE leaves on the
 * stack: no load may find it, and no address that goes out may lead to it. */
static bool source_idle_word(const xdc_ir_graph *g, xdc_memory *memory, xdc_ir_id store)
{
    xdc_memory_address at, to;
    xdc_memory_proof proof;
    if (!xdc_memory_resolve_address(memory, g->nodes[store].inputs[1], &at) || at.kind != XDC_MEMORY_STACK_RELATIVE) return false;
    const xdc_ir_id stored = xdc_ir_resolve(g, g->nodes[store].inputs[2]);
    xdc_ir_id *queue = malloc((g->node_count ? g->node_count : 1) * sizeof(*queue));
    unsigned char *queued = calloc(g->node_count ? g->node_count : 1, 1);
    size_t count = 0;
    bool idle = queue && queued;
    for (size_t i = 0; idle && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (n->op == XDC_IR_LOAD) {
            if (!xdc_memory_load(memory, (xdc_ir_id)i, &proof)) idle = false;
            else if (proof.address.kind == XDC_MEMORY_STACK_RELATIVE) {
                const int32_t by = (int32_t)(proof.address.offset - at.offset);
                /* The same place: what is found there must be another store's. */
                if (proof.address.base != at.base) idle = false;
                else if (by < 4 && by > -(int32_t)(n->type.bits / 8) && (proof.forwarded_value == XDC_IR_NONE || xdc_ir_resolve(g, proof.forwarded_value) == stored)) idle = false;
                continue;
            }
        } else if (n->op != XDC_IR_CALL && n->op != XDC_IR_STORE) continue;
        /* What goes out: a call's operands, a stored value, and an address
         * that is no constant distance from the stack pointer. */
        for (size_t k = 0; idle && k < n->input_count; k++) {
            const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[k]);
            if (in >= g->node_count) idle = false;
            else if (k == 1 && n->op == XDC_IR_STORE && xdc_memory_resolve_address(memory, in, &to) && to.kind == XDC_MEMORY_STACK_RELATIVE) continue;
            else if (!queued[in]) queued[in] = 1, queue[count++] = in;
        }
    }
    for (size_t head = 0; idle && head < count; head++) {
        const xdc_ir_node *n = g->nodes + queue[head];
        if (n->type.kind == XDC_IR_MEMORY) continue;
        if (n->type.bits == 32 && xdc_memory_resolve_address(memory, queue[head], &to) && to.kind == XDC_MEMORY_STACK_RELATIVE) {
            if (to.base != at.base || (int32_t)(to.offset - at.offset) < 4) idle = false;
            continue;
        }
        if (n->op == XDC_IR_LOAD || n->op == XDC_IR_CALL) continue;
        for (size_t k = 0; idle && k < n->input_count; k++) {
            const xdc_ir_id in = xdc_ir_resolve(g, n->inputs[k]);
            if (in >= g->node_count) idle = false;
            else if (!queued[in]) queued[in] = 1, queue[count++] = in;
        }
    }
    free(queue);
    free(queued);
    return idle;
}
/* A compiler that sees a function not use a parameter leaves its register, or
 * its word on the stack (PUSH ECX), as it is: a call hands on whatever an
 * earlier one left there. The callee's body, read to its end, never looks at
 * it, so the C text passes 0. Only for a value that is none in C: a parameter
 * the caller did prepare is passed as it is. */
static bool source_unread_arguments(const xxdecompiler_source_function *f, xdc_ir_graph *g, unsigned mode)
{
    unsigned char *unread = NULL;
    xdc_ir_id *stores = NULL; /* What a STORE stores instead. */
    xdc_memory memory = {0};
    bool ok = true, changed = false, ready = false, own_scanned = false;
    xdc_x86_callee_contract own = {0};
    if (!f->image_code || mode == 16) return true;
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, mode, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, source_eax_free(f) || f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV,
                                 f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->segment_base, mode == 32 && source_takes_ecx(f), .cache = f->code_cache};
    const source_bodies bodies = {.x86 = &image, .address = f->image_address, .size = f->image_size};
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_CALL || n->indirect_call || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (n->immediate < f->image_address || n->immediate - f->image_address >= f->image_size) continue;
        const xxdecompiler_source_callee *callee = NULL;
        for (size_t k = 0; !callee && k < f->callee_count; k++)
            if (f->callees[k].address == n->immediate) callee = f->callees + k;
        if (!callee || callee->variadic || callee->parameter_count + 1 != n->input_count) continue;
        xdc_x86_callee_contract contract = {0};
        bool scanned = false;
        for (size_t k = 0; ok && k < callee->parameter_count; k++) {
            const unsigned reg = callee->parameters[k].register_index;
            const bool stacked = reg >= XXDECOMPILER_SOURCE_X64_STACK0 && reg < XXDECOMPILER_SOURCE_X64_STACK0 + 16;
            const xdc_ir_id input = g->nodes[i].inputs[k + 1];
            const xdc_ir_node *value = g->nodes + input;
            if ((!stacked && reg >= 16) || (stacked && mode != 32) || value->op != XDC_IR_COPY || value->input_count != 1 || value->type.kind == XDC_IR_FLOAT || value->type.bits > mode) continue;
            if (!ready) {
                unread = calloc(g->node_count ? g->node_count : 1, 1);
                stores = malloc((g->node_count ? g->node_count : 1) * sizeof(*stores));
                for (size_t q = 0; stores && q < g->node_count; q++) stores[q] = XDC_IR_NONE;
                if (!unread || !stores) {
                    ok = false;
                    break;
                }
                ready = xdc_memory_init(&memory, g, NULL, 0, 0);
                if (!ready) goto done;
            }
            bool destroyed = false;
            if (!xdc_value_destroyed(g, &memory, input, &destroyed)) continue;
            bool entry = false; /* Not a value a call left, so only the whole proof below serves. */
            if (!destroyed && mode == 32) {
                if (!own_scanned && !xdc_x86_callee_scan(&image, f->address, &own)) {
                    ok = false;
                    break;
                }
                own_scanned = true;
                entry = source_entry_leftover(g, &own, value->inputs[0]);
            }
            if (!destroyed && !entry) continue;
            if (!scanned && !xdc_x86_callee_scan(&image, n->immediate, &contract)) ok = false;
            scanned = true;
            /* What the scan could not follow is in `open`, a register at a time:
             * the body need not be complete. */
            if (!ok || contract.passes_variable) break;
            /* What a call left there is nothing in any path the scan lost, and
             * a body that only stores it to its home slot takes nothing either. */
            bool half = false;
            const bool leftover = !stacked && !entry && (!contract.gpr_bits[reg] || (mode == 64 && contract.home_only[reg])) && source_call_leftover(&bodies, g, value->inputs[0], reg, &half, &ok) &&
                                  !(half && (contract.open_gpr >> reg & 1));
            if (!ok) break;
            if (!leftover && contract.path_lost) continue;
            if (stacked) {
                const unsigned slot = reg - XXDECOMPILER_SOURCE_X64_STACK0;
                if (contract.frame_address || contract.stack_open || contract.stack_bits[slot] || (contract.stack_written >> slot & 1) || contract.wide_slots) continue;
            } else if (!leftover && (contract.gpr_bits[reg] || (contract.open_gpr >> reg & 1) || (contract.patched >> reg & 1))) continue;
            unread[input] = 1;
            changed = true;
            if (stacked) source_unread_word(g, &memory, xdc_ir_resolve(g, value->inputs[0]), stores);
        }
    }
    /* PUSH ECX for a parameter the callee never reads, where the call's
     * parameter list does not show it. */
    for (size_t i = 0; ok && mode == 32 && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || g->nodes[n->inputs[2]].type.bits != 32) continue;
        const xdc_ir_id value = xdc_ir_resolve(g, n->inputs[2]);
        if (g->nodes[value].op != XDC_IR_UNDEFINED && g->nodes[value].op != XDC_IR_PHI) continue;
        if (!own_scanned && !xdc_x86_callee_scan(&image, f->address, &own)) {
            ok = false;
            break;
        }
        own_scanned = true;
        if (!ready) {
            unread = calloc(g->node_count ? g->node_count : 1, 1);
            stores = malloc((g->node_count ? g->node_count : 1) * sizeof(*stores));
            for (size_t q = 0; stores && q < g->node_count; q++) stores[q] = XDC_IR_NONE;
            if (!unread || !stores) {
                ok = false;
                break;
            }
            ready = xdc_memory_init(&memory, g, NULL, 0, 0);
            if (!ready) goto done;
        }
        bool destroyed = false;
        if (!source_entry_leftover(g, &own, value) && (!xdc_value_destroyed(g, &memory, value, &destroyed) || !destroyed)) continue;
        if (stores[i] != XDC_IR_NONE || !source_idle_word(g, &memory, (xdc_ir_id)i)) continue;
        for (size_t z = 0; z < g->node_count && stores[i] == XDC_IR_NONE; z++) {
            const xdc_ir_node *c = g->nodes + z;
            if (c->op == XDC_IR_CONSTANT && c->block == XDC_IR_NONE && c->type.kind == XDC_IR_INTEGER && c->type.bits == 32) stores[i] = (xdc_ir_id)z;
        }
        changed = changed || stores[i] != XDC_IR_NONE;
    }
done:
    for (size_t i = 0; ok && changed && i < g->node_count; i++) {
        xdc_ir_node *value = g->nodes + i;
        if (stores[i] != XDC_IR_NONE) value->inputs[2] = stores[i];
        if (!unread[i]) continue;
        free(value->inputs);
        value->inputs = NULL;
        value->input_count = 0;
        value->op = XDC_IR_CONSTANT;
        value->immediate = 0;
        value->replacement = XDC_IR_NONE;
    }
    if (ready) xdc_memory_free(&memory);
    free(unread);
    free(stores);
    return ok && (!changed || xdc_ir_refresh(g));
}
#endif
#if XXDECOMPILER_ENABLE_X86
static bool source_x86_moves_sp(const cdisasm_instruction *, unsigned);
/* Whether the function stores to [RSP+32], where a fifth argument goes. */
static bool source_win64_fifth(const xxdecompiler_source_function *f)
{
    const xdc_x86_image body = {f->code, f->code_valid, f->code_size, f->address, 64u, false, false, false, 0, .cache = f->code_cache};
    xdc_x64_stack_copies copies = {0};
    bool framed = false; /* Before the frame is made, that is where the caller left room for the fourth. */
    for (size_t at = 0; at < f->code_size;) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(&body, f->address + at, &d);
        if (length) xdc_x64_stack_aliases(&copies, &d);
        if (!framed && length) framed = source_x86_moves_sp(&d, CDISASM_X86_REG_RSP);
        if (framed && length && d.operand_count >= 2 && d.opcode[0].type == CDISASM_OPERAND_MEMORY &&
            d.opcode[0].base_reg == CDISASM_X86_REG_RSP && !d.opcode[0].index_reg && d.opcode[0].imm == 32 &&
            (d.opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE)) return true;
        at += length ? length : 1;
    }
    return false;
}
static size_t source_direct_sites(const xxdecompiler_source_function *, uint64_t, uint64_t *, size_t, size_t);
static bool source_win64_contract(const xxdecompiler_source_function *f, const xdc_x86_image *image, uint64_t caller, uint64_t callee, xdc_x86_callee_contract *contract, xdc_x64_call_prototype *proto,
                                  const char **problem)
{
    static const unsigned order[4] = {1, 2, 8, 9};
    unsigned gpr[16], xmm[16], count = 0;
    if (!xdc_x86_written_before(image, caller, callee, gpr, xmm)) {
        *problem = "callee body scan allocation";
        return false;
    }
    /* The code behind a jump may go on with what the function put in others. */
    for (unsigned j = 3; j < 16; j++)
        if (contract->complete && contract->gpr_bits[j] && j != 4 && j != 8 && j != 9) {
            *problem = "callee takes an argument in a register no C calling convention uses";
            return false;
        }
    /* A variadic body stores all four registers whatever it was passed. */
    bool homes = contract->frame_address;
    /* What only a variadic callee of its own stores is no argument when a call
     * here leaves it as an earlier call destroyed it. */
    for (unsigned j = 4; f->msvc_c && !homes && !contract->stack_slots && j--;) {
        const unsigned at = order[j];
        uint64_t sites[64];
        bool dead = false;
        if (contract->xmm_bits[j]) break;
        if (!contract->gpr_bits[at]) continue;
        if (contract->firm_gpr >> at & 1) break;
        const size_t site_count = source_direct_sites(f, callee, sites, 0, 64);
        for (size_t k = 0; k < site_count && !dead; k++) {
            xdc_x86_leftovers left = {0};
            if (!xdc_x86_leftovers_at(image, caller, sites[k], &left)) {
                *problem = "callee body scan allocation";
                return false;
            }
            dead = left.complete && (left.gpr >> at & 1);
        }
        if (!dead) break;
        contract->gpr_bits[at] = 0;
    }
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
    if (contract->indexed_arguments) {
        *problem = "callee indexes a stack argument of unknown size";
        return false;
    }
    for (unsigned j = 0; j < 6; j++)
        if (contract->gpr_bits[order[j]]) integers = j + 1;
    for (unsigned j = 0; j < 8; j++)
        if (contract->xmm_bits[j]) floats = j + 1;
    if (contract->stack_slots) integers = 6;
    if (contract->path_lost && ((integers < 6 && !contract->gpr_written && !contract->xmm_written) || (!contract->stack_slots && (integers == 6 || proto->integer_count == 6)))) {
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
static uint32_t source_x86_decode(const xxdecompiler_source_function *f, size_t at, cdisasm_instruction *d);
/* Real mode: the words pushed below the frame base (MOV BP, SP) at each
 * instruction, over every path: 255 unknown, or 1 more than their number. */
static bool source_real_depths(const xxdecompiler_source_function *f, unsigned char *depth)
{
    enum { UNKNOWN = 255 };
    size_t *work = malloc((2 * f->code_size + 2) * sizeof(size_t)), count = 0;
    if (!work) return false;
    memset(depth, 0, f->code_size);
    depth[0] = UNKNOWN;
    work[count++] = 0;
    while (count) {
        const size_t at = work[--count];
        unsigned state = depth[at];
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) continue;
        const cdisasm_opcode *p = d.opcode;
        const bool first = d.operand_count && p[0].type == CDISASM_OPERAND_REGISTER, sp = first && p[0].reg == CDISASM_X86_REG_SP, bp = first && p[0].reg == CDISASM_X86_REG_BP;
        const bool second = d.operand_count == 2 && p[1].type == CDISASM_OPERAND_REGISTER;
        if (d.name_id == CDISASM_X86_NAME_MOV && bp && second && p[1].reg == CDISASM_X86_REG_SP) state = 1;
        else if (d.name_id == CDISASM_X86_NAME_MOV && sp && second && p[1].reg == CDISASM_X86_REG_BP) state = depth[at] ? 1 : 0;
        else if (d.name_id == CDISASM_X86_NAME_PUSH) state = state >= 64 ? UNKNOWN : state + 1;
        else if (d.name_id == CDISASM_X86_NAME_POP && !bp && !sp) state = state >= 64 || state < 2 ? UNKNOWN : state - 1;
        else if (sp || bp || d.name_id == CDISASM_X86_NAME_POP || d.name_id == CDISASM_X86_NAME_LEAVE || d.name_id == CDISASM_X86_NAME_ENTER || d.name_id == CDISASM_X86_NAME_CALL ||
                 d.name_id == CDISASM_X86_NAME_PUSHF || d.name_id == CDISASM_X86_NAME_POPF || d.name_id == CDISASM_X86_NAME_PUSHA || d.name_id == CDISASM_X86_NAME_POPA ||
                 d.name_id == CDISASM_X86_NAME_INT || (second && (p[1].reg == CDISASM_X86_REG_SP || p[1].reg == CDISASM_X86_REG_BP) && d.name_id == CDISASM_X86_NAME_XCHG))
            state = UNKNOWN;
        size_t next[2] = {at + length, SIZE_MAX};
        if (d.name_id == CDISASM_X86_NAME_RET) next[0] = SIZE_MAX;
        else if (d.name_id != CDISASM_X86_NAME_CALL && (d.opcode_groups & CDISASM_GROUP_JUMP)) {
            if (d.operand_count != 1 || p[0].type != CDISASM_OPERAND_IMMEDIATE) { /* Goes anywhere. */
                memset(depth, UNKNOWN, f->code_size);
                break;
            }
            next[1] = (size_t)(p[0].imm - f->address);
            if (d.name_id == CDISASM_X86_NAME_JMP) next[0] = SIZE_MAX;
        }
        for (unsigned k = 0; k < 2; k++) {
            if (next[k] >= f->code_size) continue;
            unsigned char *known = depth + next[k];
            const unsigned merged = !*known || *known == state ? state : UNKNOWN;
            if (merged == *known) continue;
            *known = (unsigned char)merged; /* At most twice per place. */
            work[count++] = next[k];
        }
    }
    free(work);
    return true;
}
static uint32_t source_x86_decode(const xxdecompiler_source_function *f, size_t at, cdisasm_instruction *d)
{
    const xdc_x86_image body = {f->code, f->code_valid, f->code_size, f->address, f->mode == XXDECOMPILER_X86_16 ? 16u : f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, false, false, false, f->segment_base, .dos_fp_emulator = f->dos_fp_emulator, .cache = f->code_cache};
    return xdc_x86_decode_at(&body, f->address + at, d);
}
/* The instruction changes the stack pointer (a call's own push is not seen after it). */
static bool source_x86_moves_sp(const cdisasm_instruction *d, unsigned sp_register)
{
    if (d->name_id == CDISASM_X86_NAME_PUSH || d->name_id == CDISASM_X86_NAME_POP || d->name_id == CDISASM_X86_NAME_LEAVE || d->name_id == CDISASM_X86_NAME_ENTER ||
        (d->opcode_groups & (CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN | CDISASM_GROUP_INTERRUPT | CDISASM_GROUP_INTERRUPT_RETURN)))
        return true;
    for (unsigned i = 0; i < d->operand_count; i++)
        if (d->opcode[i].type == CDISASM_OPERAND_REGISTER && d->opcode[i].reg == sp_register && (i == 0 || (d->opcode[i].access & CDISASM_OPERAND_ACCESS_WRITE))) return true;
    return false;
}
/* The contiguous outgoing argument area past the four home slots.
 * Keep only direct scalar writes in this frame, in this straight line. */
typedef struct source_win64_outgoing {
    uint64_t frame;
    unsigned char size[12];
    unsigned count;
    bool partial;
    unsigned target; /* GPR holding the qword reloaded from [RSP+32]. */
    unsigned halves; /* Adjacent local dwords written, then reloaded. */
} source_win64_outgoing;
static void source_win64_store(source_win64_outgoing *out, const cdisasm_instruction *d)
{
    const cdisasm_opcode *p = d->opcode;
    if (source_x86_moves_sp(d, CDISASM_X86_REG_RSP) || (d->opcode_groups & CDISASM_GROUP_JUMP)) {
        const uint64_t frame = out->frame;
        *out = (source_win64_outgoing){0};
        if (d->name_id == CDISASM_X86_NAME_SUB && d->operand_count == 2 && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_RSP && p[1].type == CDISASM_OPERAND_IMMEDIATE)
            out->frame = p[1].imm;
        else if (d->name_id == CDISASM_X86_NAME_CALL) out->frame = frame;
        return;
    }
    if (out->target && d->operand_count && p->type == CDISASM_OPERAND_REGISTER && (p->access & CDISASM_OPERAND_ACCESS_WRITE)) {
        unsigned bytes;
        if (named_scalar_gpr(p->reg, &bytes) == (int)(out->target - CDISASM_X86_REG_RAX)) out->target = 0;
    }
    if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && p->type == CDISASM_OPERAND_REGISTER &&
        p[1].type == CDISASM_OPERAND_MEMORY && p[1].base_reg == CDISASM_X86_REG_RSP && !p[1].index_reg) {
        if (p[1].size == 8 && p[1].imm == 32 && out->size[0] == 8) out->target = p->reg;
        if (p[1].size == 4 && (p[1].imm == 32 || p[1].imm == 36))
            out->halves |= (out->halves & (p[1].imm == 32 ? 1u : 2u)) << 2;
    }
    if (!d->operand_count || p->type != CDISASM_OPERAND_MEMORY || !(p->access & CDISASM_OPERAND_ACCESS_WRITE) ||
        p->base_reg != CDISASM_X86_REG_RSP || p->index_reg || p->imm < 32 || p->imm >= out->frame) return;
    if (p->imm < 40) {
        out->target = 0;
        if (d->name_id == CDISASM_X86_NAME_MOV && p->size == 4 && (p->imm == 32 || p->imm == 36)) {
            const unsigned half = p->imm == 32 ? 1u : 2u;
            out->halves = (out->halves & ~(half << 2)) | half;
        } else out->halves = 0;
    }
    const uint64_t slot = (p->imm - 32) / 8;
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || (p->imm & 7) || (p->size != 4 && p->size != 8) ||
        slot >= sizeof(out->size) || p->imm + p->size > out->frame) {
        out->partial = true;
        return;
    }
    out->size[slot] = (unsigned char)p->size;
    if (out->count <= slot) out->count = (unsigned)slot + 1;
}
/* An unoptimized Windows x64 body may use the word just beyond
 * shadow space for the pointer itself, the table base or two spills
 * read back independently. None of those is a fifth argument. */
static bool source_win64_local_target(const source_win64_outgoing *out, const cdisasm_opcode *p)
{
    if (out->count != 1) return false;
    if (out->halves == 15 && out->size[0] == 4 && out->frame == 40) return p->type == CDISASM_OPERAND_REGISTER;
    if (out->partial || out->size[0] != 8) return false;
    if (p->type == CDISASM_OPERAND_REGISTER) return out->target && p->reg == out->target;
    if (p->type != CDISASM_OPERAND_MEMORY) return false;
    return (out->target && p->base_reg == out->target) || (p->base_reg == CDISASM_X86_REG_RSP && !p->index_reg && p->imm == 32);
}
/* x86-32: ECX (bit 0) and EDX (bit 1) after this instruction hold a value
 * that the body wrote and has not read since (bit 2 is the function's own). At a call through a pointer such
 * a value can only be an argument (__fastcall, regparm), whatever the stack
 * says. A read that is missed here only refuses the site. */
static bool source_x86_waits(const cdisasm_instruction *d, bool waits) /* EAX, written with a value of memory or a register and read by nothing. */
{
    if (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_RETURN | CDISASM_GROUP_INTERRUPT | CDISASM_GROUP_INTERRUPT_RETURN)) return false;
    const bool copies = d->operand_count == 2 && d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == CDISASM_X86_REG_EAX &&
                        (d->name_id == CDISASM_X86_NAME_MOV || d->name_id == CDISASM_X86_NAME_LEA || d->name_id == CDISASM_X86_NAME_MOVZX || d->name_id == CDISASM_X86_NAME_MOVSX);
    if (copies) return true;
    switch (d->name_id) { /* These touch no register but the ones they name. */
    case CDISASM_X86_NAME_MOV: case CDISASM_X86_NAME_LEA: case CDISASM_X86_NAME_MOVZX: case CDISASM_X86_NAME_MOVSX: case CDISASM_X86_NAME_ADD: case CDISASM_X86_NAME_SUB: case CDISASM_X86_NAME_AND:
    case CDISASM_X86_NAME_OR: case CDISASM_X86_NAME_XOR: case CDISASM_X86_NAME_CMP: case CDISASM_X86_NAME_TEST: case CDISASM_X86_NAME_SHL: case CDISASM_X86_NAME_SHR: case CDISASM_X86_NAME_SAR:
    case CDISASM_X86_NAME_INC: case CDISASM_X86_NAME_DEC: case CDISASM_X86_NAME_NEG: case CDISASM_X86_NAME_NOT: case CDISASM_X86_NAME_PUSH: case CDISASM_X86_NAME_POP: case CDISASM_X86_NAME_NOP: break;
    default: return false;
    }
    static const unsigned names[] = {CDISASM_X86_REG_EAX, CDISASM_X86_REG_AX, CDISASM_X86_REG_AL, CDISASM_X86_REG_AH};
    for (unsigned i = 0; waits && i < d->operand_count; i++)
        for (unsigned k = 0; k < 4; k++)
            if ((d->opcode[i].type == CDISASM_OPERAND_REGISTER && d->opcode[i].reg == names[k]) || (d->opcode[i].type == CDISASM_OPERAND_MEMORY && (d->opcode[i].base_reg == names[k] || d->opcode[i].index_reg == names[k]))) return false;
    return waits;
}
static unsigned source_x86_unread(const cdisasm_instruction *d, unsigned fresh)
{
    /* Bit 2: straight behind a call. POP there takes an argument off the
     * stack (the __cdecl caller's cleanup) and leaves no value of the body's. */
    const bool behind_call = fresh & 4;
    fresh &= 3;
    if (d->opcode_groups & CDISASM_GROUP_CALL) return 4;
    if (d->opcode_groups & (CDISASM_GROUP_RETURN | CDISASM_GROUP_INTERRUPT | CDISASM_GROUP_INTERRUPT_RETURN)) return 0;
    if (behind_call && d->name_id == CDISASM_X86_NAME_POP && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_REGISTER) {
        if (d->opcode[0].reg == CDISASM_X86_REG_ECX) fresh &= ~1u;
        if (d->opcode[0].reg == CDISASM_X86_REG_EDX) fresh &= ~2u;
        return fresh | 4;
    }
    if (d->opcode_groups & CDISASM_GROUP_JUMP) {
        /* Past a jump the next instruction is reached from elsewhere. */
        if (!(d->opcode_groups & CDISASM_GROUP_CONDITIONAL)) return 0;
        if (d->name_id == CDISASM_X86_NAME_JECXZ || d->name_id == CDISASM_X86_NAME_JCXZ || d->name_id == CDISASM_X86_NAME_LOOP || d->name_id == CDISASM_X86_NAME_LOOPE ||
            d->name_id == CDISASM_X86_NAME_LOOPNE)
            fresh &= ~1u;
        return fresh;
    }
    unsigned written = 0;
    for (unsigned i = 0; i < d->operand_count; i++) {
        const cdisasm_opcode *o = d->opcode + i;
        const unsigned regs[3] = {o->type == CDISASM_OPERAND_REGISTER ? o->reg : 0u, o->type == CDISASM_OPERAND_MEMORY ? o->base_reg : 0u, o->type == CDISASM_OPERAND_MEMORY ? o->index_reg : 0u};
        for (unsigned k = 0; k < 3; k++) {
            const unsigned r = regs[k];
            const unsigned bit = r == CDISASM_X86_REG_ECX || r == CDISASM_X86_REG_CX || r == CDISASM_X86_REG_CL || r == CDISASM_X86_REG_CH   ? 1u
                                 : r == CDISASM_X86_REG_EDX || r == CDISASM_X86_REG_DX || r == CDISASM_X86_REG_DL || r == CDISASM_X86_REG_DH ? 2u
                                                                                                                                             : 0u;
            if (!bit) continue;
            /* The destination holds a new value after it, also where the old one went into it (ADD ECX, 4). */
            if (k == 0 && i == 0 && d->name_id != CDISASM_X86_NAME_CMP && d->name_id != CDISASM_X86_NAME_TEST && d->name_id != CDISASM_X86_NAME_PUSH &&
                d->name_id != CDISASM_X86_NAME_DIV && d->name_id != CDISASM_X86_NAME_IDIV && d->name_id != CDISASM_X86_NAME_MUL &&
                !(d->name_id == CDISASM_X86_NAME_IMUL && d->operand_count == 1))
                written |= bit;
            else fresh &= ~bit;
        }
    }
    /* Readers that do not name the register. */
    if (d->name_id == CDISASM_X86_NAME_DIV || d->name_id == CDISASM_X86_NAME_IDIV) fresh &= ~2u;
    if (d->opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE)) fresh &= ~1u;
    return fresh | written;
}
/* Behind an indirect jump at a table that lies in the body itself: where the
 * instructions go on. Read as instructions the table would invent some, and
 * swallow the first real ones. Its entries end where the lowest place it leads
 * to behind it begins. Otherwise `at`. */
static size_t source_x86_past_table(const xxdecompiler_source_function *f, size_t at, const cdisasm_instruction *d, bool real)
{
    const cdisasm_opcode *o = d->opcode;
    const size_t entry = real ? 2 : 4;
    if (d->name_id != CDISASM_X86_NAME_JMP || d->operand_count != 1 || o->type != CDISASM_OPERAND_MEMORY || !(o->base_reg || o->index_reg)) return at;
    const uint64_t table = real ? f->segment_base + (o->imm & 0xffff) : (o->imm & UINT32_MAX);
    if (table < f->address + at || table - f->address > at + 16 || table - f->address >= f->code_size) return at;
    const size_t first = (size_t)(table - f->address);
    size_t end = f->code_size, place = first;
    while (place + entry <= end) {
        uint64_t target = 0;
        for (size_t i = 0; i < entry; i++) {
            if (f->code_valid && !f->code_valid[place + i]) return at;
            target |= (uint64_t)f->code[place + i] << (8 * i);
        }
        if (real) target += f->segment_base;
        if (target < f->address || target - f->address >= f->code_size) break;
        const size_t to = (size_t)(target - f->address);
        if (to >= first && to < place + entry) return at;
        if (to >= first && to < end) end = to;
        place += entry;
    }
    return place > first && end < f->code_size ? end : at;
}
static bool source_x86_uses(const cdisasm_instruction *, unsigned);
/* x86-32: EAX is written before anything reads it on every path from `at`, a
 * return being a reader and a call none: a POP EAX just before took a word off
 * the stack that nobody wants. */
static bool source_x86_eax_dead(const xxdecompiler_source_function *f, size_t at)
{
    size_t seen[64];
    size_t count = 1;
    seen[0] = at;
    for (size_t done = 0; done < count; done++) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, seen[done], &d);
        size_t next[2];
        unsigned follow = 0;
        bool written = false;
        if (!length || (d.opcode_groups & CDISASM_GROUP_RETURN)) return false;
        const bool same = d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == d.opcode[1].reg &&
                          (d.name_id == CDISASM_X86_NAME_XOR || d.name_id == CDISASM_X86_NAME_SUB);
        for (unsigned i = 0; i < d.operand_count; i++) {
            const cdisasm_opcode *o = d.opcode + i;
            if (o->type == CDISASM_OPERAND_MEMORY && (o->base_reg == CDISASM_X86_REG_EAX || o->index_reg == CDISASM_X86_REG_EAX)) return false;
            if (o->type != CDISASM_OPERAND_REGISTER) continue;
            if (o->reg == CDISASM_X86_REG_AL || o->reg == CDISASM_X86_REG_AH || o->reg == CDISASM_X86_REG_AX) return false; /* Its other parts stay. */
            if (o->reg != CDISASM_X86_REG_EAX) continue;
            if ((o->access & CDISASM_OPERAND_ACCESS_READ) && !same) return false;
            written = written || (o->access & CDISASM_OPERAND_ACCESS_WRITE);
        }
        if (d.opcode_groups & CDISASM_GROUP_CALL) {
            if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE) return false; /* It may take EAX. */
            continue;
        }
        if (written) continue;
        /* What may read it without saying so. */
        if (!(d.opcode_groups & CDISASM_GROUP_JUMP) && d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_LEA && d.name_id != CDISASM_X86_NAME_ADD && d.name_id != CDISASM_X86_NAME_SUB &&
            d.name_id != CDISASM_X86_NAME_INC && d.name_id != CDISASM_X86_NAME_DEC && d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST && d.name_id != CDISASM_X86_NAME_XOR &&
            d.name_id != CDISASM_X86_NAME_AND && d.name_id != CDISASM_X86_NAME_OR && d.name_id != CDISASM_X86_NAME_PUSH && d.name_id != CDISASM_X86_NAME_POP && d.name_id != CDISASM_X86_NAME_NOP)
            return false;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            if (d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE) return false;
            const uint64_t to = (d.opcode[0].imm & UINT32_MAX) - f->address;
            if (to >= f->code_size) return false;
            next[follow++] = (size_t)to;
        }
        if (d.name_id != CDISASM_X86_NAME_JMP) next[follow++] = seen[done] + length;
        for (unsigned i = 0; i < follow; i++) {
            bool known = false;
            for (size_t k = 0; k < count && !known; k++) known = seen[k] == next[i];
            if (known) continue;
            if (count == sizeof(seen) / sizeof(*seen)) return false;
            seen[count++] = next[i];
        }
    }
    return true;
}
/* x86-32: how many POP ECX or POP EDX stand in a row at `at`: MSVC removes
 * two arguments with two of them where it optimizes for size. */
static size_t source_x86_pops(const xxdecompiler_source_function *f, size_t at, bool behind) /* behind: one came before `at`. */
{
    size_t count = 0;
    unsigned between = 0;
    while (count < 8 && between < 8 && at < f->code_size) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) break;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_POP && d.opcode[0].type == CDISASM_OPERAND_REGISTER && (d.opcode[0].reg == CDISASM_X86_REG_ECX || d.opcode[0].reg == CDISASM_X86_REG_EDX)) {
            count++;
            continue;
        }
        /* GCC takes EAX as well once the result is used. */
        if (d.name_id == CDISASM_X86_NAME_POP && (count || behind) && f->msvc_c && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_EAX && source_x86_eax_dead(f, at)) {
            count++;
            continue;
        }
        /* A compiler may schedule work between the pops. Accessing a
         * local through ESP uses its intermediate value without changing
         * the stack depth. Stop at control flow or an actual SP write. */
        if ((!count && !behind) || !f->msvc_c || (d.opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) ||
            d.name_id == CDISASM_X86_NAME_PUSH || d.name_id == CDISASM_X86_NAME_POP || d.name_id == CDISASM_X86_NAME_ENTER || d.name_id == CDISASM_X86_NAME_LEAVE ||
            d.name_id == CDISASM_X86_NAME_PUSHF || d.name_id == CDISASM_X86_NAME_PUSHFD || d.name_id == CDISASM_X86_NAME_POPF || d.name_id == CDISASM_X86_NAME_POPFD ||
            d.name_id == CDISASM_X86_NAME_PUSHA || d.name_id == CDISASM_X86_NAME_PUSHAD || d.name_id == CDISASM_X86_NAME_POPA || d.name_id == CDISASM_X86_NAME_POPAD)
            break;
        for (unsigned i = 0; i < d.operand_count; i++)
            if (d.opcode[i].type == CDISASM_OPERAND_REGISTER && (d.opcode[i].access & CDISASM_OPERAND_ACCESS_WRITE) &&
                (d.opcode[i].reg == CDISASM_X86_REG_ESP || d.opcode[i].reg == CDISASM_X86_REG_SP)) return count;
        between++;
    }
    return count;
}
/* x86-32: some words may be removed behind a call that starts no epilogue. */
static bool source_x86_removes_later(const xxdecompiler_source_function *f, size_t at)
{
    for (unsigned step = 0; step < 6 && at < f->code_size; step++) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) return true;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_POP)
            return d.opcode[0].type != CDISASM_OPERAND_REGISTER || d.opcode[0].reg == CDISASM_X86_REG_EAX || d.opcode[0].reg == CDISASM_X86_REG_ECX || d.opcode[0].reg == CDISASM_X86_REG_EDX;
        if (d.name_id == CDISASM_X86_NAME_LEAVE || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_PUSH || (d.opcode_groups & CDISASM_GROUP_JUMP)) return false;
        if (source_x86_moves_sp(&d, CDISASM_X86_REG_ESP)) return !(d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_EBP);
    }
    return false;
}
/* x86-32: the caller's removal of a call's arguments where the compiler put a
 * few instructions between (MSVC: INC ESI / ADD ESP, 4; Digital Mars: POP EDX
 * into a register it has no value in). Slots removed; 0 when the straight line
 * after the call ends without one, -1 when ESP changes in another way first. */
static int source_x86_later_cleanup(const xxdecompiler_source_function *f, size_t at, unsigned sp_register)
{
    for (unsigned step = 0; step < 6 && at < f->code_size; step++) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) return -1;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_ADD && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == sp_register &&
            d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)
            return d.opcode[1].imm && d.opcode[1].imm <= 32 && !(d.opcode[1].imm & 3) ? (int)(d.opcode[1].imm / 4) : -1;
        if (d.name_id == CDISASM_X86_NAME_POP && d.opcode[0].type == CDISASM_OPERAND_REGISTER && (d.opcode[0].reg == CDISASM_X86_REG_ECX || d.opcode[0].reg == CDISASM_X86_REG_EDX))
            return step ? 1 + (int)source_x86_pops(f, at, true) : -1; /* Directly after the call it is the caller's own rule. */
        if (d.opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CONDITIONAL | CDISASM_GROUP_RELATIVE_BRANCH | CDISASM_GROUP_RETURN)) return 0;
        if (source_x86_moves_sp(&d, sp_register)) return d.name_id == CDISASM_X86_NAME_LEAVE ? 0 : -1;
    }
    return 0;
}
/* An unoptimized caller can use a copy of ESP for all its outgoing
 * stores. Count these only when the stores reach the call in a straight
 * line and cover every byte of the area the caller releases afterwards. */
static uint64_t source_x86_outgoing_alias(const xxdecompiler_source_function *f, size_t at, unsigned reg)
{
    uint64_t mask = 0;
    for (unsigned i = 0; i <= 8; i++) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) return 0;
        at += length;
        const cdisasm_opcode *p = d.opcode;
        if (d.name_id == CDISASM_X86_NAME_CALL && d.operand_count == 1 && p->type != CDISASM_OPERAND_IMMEDIATE && !source_x86_uses(&d, reg)) {
            const int count = source_x86_later_cleanup(f, at, CDISASM_X86_REG_ESP);
            return count > 0 && count <= 8 && mask == (UINT64_C(1) << count) - 1 ? mask : 0;
        }
        if (d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || p->type != CDISASM_OPERAND_MEMORY || p->base_reg != reg ||
            p->index_reg || p->segment_reg || p->size != 4 || p->imm >= 32 || (p->imm & 3) ||
            (p[1].type == CDISASM_OPERAND_REGISTER && p[1].reg == reg)) return 0;
        mask |= UINT64_C(1) << (p->imm / 4);
    }
    return 0;
}
/* A constant result may leave every cdecl argument unread. Keep contiguous
 * arguments if all sites remove exactly those words, possibly after first
 * using the result (MOVZX EAX, AL before ADD ESP, n). */
static bool source_x86_cdecl_cleanup(const xxdecompiler_source_function *f, const xdc_x86_call_prototype *proto)
{
    if (!f->msvc_syntax || f->mode != XXDECOMPILER_X86_32 || f->abi != XXDECOMPILER_SOURCE_ABI_X86_MSVC ||
        proto->gap || !proto->integer_count || !proto->sites || proto->sites > 64) return false;
    for (unsigned j = 0; j < proto->sites; j++) {
        const size_t at = (size_t)(proto->site[j].address - f->address);
        cdisasm_instruction call;
        const uint32_t length = source_x86_decode(f, at, &call);
        if (!length || call.name_id != CDISASM_X86_NAME_CALL) return false;
        if (proto->site[j].words != proto->integer_count && source_x86_later_cleanup(f, at + length, CDISASM_X86_REG_ESP) != (int)proto->integer_count) return false;
    }
    return true;
}
#endif
#if XXDECOMPILER_ENABLE_X86
/* The instruction names the register, in an address or outside one. */
static bool source_x86_uses(const cdisasm_instruction *d, unsigned reg)
{
    for (unsigned i = 0; i < d->operand_count; i++)
        if ((d->opcode[i].type == CDISASM_OPERAND_REGISTER && d->opcode[i].reg == reg) || (d->opcode[i].type == CDISASM_OPERAND_MEMORY && (d->opcode[i].base_reg == reg || d->opcode[i].index_reg == reg)))
            return true;
    return false;
}
/* ADD SP, n */
/* Whether what next moves the stack pointer behind a call, if anything does
 * before the next jump or call, is the body's own epilogue: nothing removes an
 * argument of that call. */
/* Whether the first word passed to the call at `site` is certainly no
 * address in this frame, which may be where a class is to be returned. */
static bool source_x86_pushes_values(const xxdecompiler_source_function *f, size_t site)
{
    unsigned frame = 1u << 4 | 1u << 5;
    bool value = true;
    for (size_t at = 0; at < site;) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) return false;
        const cdisasm_opcode *const to = d.opcode, *const from = d.opcode + 1;
        const unsigned r = d.operand_count && to->type == CDISASM_OPERAND_REGISTER && to->reg >= CDISASM_X86_REG_EAX && to->reg <= CDISASM_X86_REG_EDI ? to->reg - CDISASM_X86_REG_EAX : 8;
        const unsigned s = d.operand_count > 1 && from->type == CDISASM_OPERAND_REGISTER && from->reg >= CDISASM_X86_REG_EAX && from->reg <= CDISASM_X86_REG_EDI ? from->reg - CDISASM_X86_REG_EAX : 8;
        if (d.name_id == CDISASM_X86_NAME_PUSH) value = r == 8 || !(frame >> r & 1);
        else if (d.name_id == CDISASM_X86_NAME_MOV && to->type == CDISASM_OPERAND_MEMORY && to->base_reg == CDISASM_X86_REG_ESP && !to->index_reg && !to->imm) value = s == 8 || !(frame >> s & 1);
        else if (r < 8 && r != 4 && r != 5) {
            if (d.name_id == CDISASM_X86_NAME_LEA) {
                const unsigned b = from->base_reg >= CDISASM_X86_REG_EAX && from->base_reg <= CDISASM_X86_REG_EDI ? from->base_reg - CDISASM_X86_REG_EAX : 8;
                if (b < 8 && (frame >> b & 1)) frame |= 1u << r;
            } else if (s < 8 && (frame >> s & 1)) frame |= 1u << r;
        }
        at += length;
    }
    return value;
}
static bool source_x86_epilogue_next(const xxdecompiler_source_function *f, size_t at, unsigned sp_register)
{
    for (unsigned step = 0; step < 8 && at < f->code_size; step++) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) return false;
        if (d.opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_CONDITIONAL | CDISASM_GROUP_RELATIVE_BRANCH | CDISASM_GROUP_RETURN)) return true;
        if (d.name_id == CDISASM_X86_NAME_LEAVE) return true;
        if (d.name_id == CDISASM_X86_NAME_PUSH) return true; /* The next call's. */
        if (d.name_id == CDISASM_X86_NAME_POP)
            return d.opcode[0].type == CDISASM_OPERAND_REGISTER && (d.opcode[0].reg == CDISASM_X86_REG_EBX || d.opcode[0].reg == CDISASM_X86_REG_ESI || d.opcode[0].reg == CDISASM_X86_REG_EDI || d.opcode[0].reg == CDISASM_X86_REG_EBP);
        if (source_x86_moves_sp(&d, sp_register)) return d.operand_count == 2 && (d.name_id == CDISASM_X86_NAME_MOV ? d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_EBP : d.name_id == CDISASM_X86_NAME_LEA && d.opcode[1].base_reg == CDISASM_X86_REG_EBP);
        at += length;
    }
    return true;
}
/* Only the callback can have removed the words left on the stack
 * when the caller reaches RET without touching ESP again. */
static bool source_x86_plain_return(const xxdecompiler_source_function *f, size_t at)
{
    for (unsigned i = 0; i < 12; i++) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length) return false;
        if (d.name_id == CDISASM_X86_NAME_RET) return true;
        if ((d.opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)) ||
            source_x86_moves_sp(&d, CDISASM_X86_REG_ESP) || source_x86_uses(&d, CDISASM_X86_REG_ESP)) return false;
        at += length;
    }
    return false;
}
/* In a straight-line x86 wrapper a member call forwards the object
 * in ECX, pushes the other arguments and calls a different incoming
 * word. RET without a stack adjustment proves the callee popped them. */
static bool source_x86_member_callback(const xxdecompiler_source_function *f, size_t site, const cdisasm_opcode *target, size_t words)
{
    if (!words || words > 8 || target->type != CDISASM_OPERAND_MEMORY || target->base_reg != CDISASM_X86_REG_ESP ||
        target->index_reg || target->segment_reg || target->size != 4 || (target->imm & 3) || target->imm > INT32_MAX || target->imm <= words * 4) return false;
    size_t pushed = 0, at = 0;
    bool object = false;
    while (at < site) {
        cdisasm_instruction d;
        const size_t length = source_x86_decode(f, at, &d);
        if (!length || at + length > site) return false;
        const bool load = d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 &&
                          d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_ECX;
        if (!load && (d.name_id != CDISASM_X86_NAME_PUSH || d.operand_count != 1)) return false;
        const cdisasm_opcode *from = d.opcode + load;
        if (from->type != CDISASM_OPERAND_MEMORY || from->base_reg != CDISASM_X86_REG_ESP ||
            from->index_reg || from->segment_reg || from->size != 4 || (from->imm & 3) || from->imm > INT32_MAX || from->imm <= pushed * 4) return false;
        if (load) {
            if (object || from->imm - pushed * 4 == target->imm - words * 4) return false;
            object = true;
        } else pushed++;
        at += length;
    }
    return object && pushed == words;
}
/* Whether code laid out behind `at` pushes something and jumps back into the
 * instructions from `from` up to `at`: a word the call there finds on the stack
 * and the instructions before it do not show. */
static bool source_x86_pushed_behind(const xxdecompiler_source_function *f, size_t from, size_t at)
{
    size_t words = 0;
    for (size_t k = at; k < f->code_size;) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, k, &d);
        if (!length) { /* Data, or another function's end. */
            words = 0, k++;
            continue;
        }
        k += length;
        if (d.name_id == CDISASM_X86_NAME_PUSH) words++;
        else if (d.name_id == CDISASM_X86_NAME_POP) words = words ? words - 1 : 0;
        else if (d.name_id == CDISASM_X86_NAME_CALL) words = 0;
        else if ((d.opcode_groups & CDISASM_GROUP_JUMP) && words && d.operand_count && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE) {
            const uint64_t target = d.opcode[0].imm & UINT32_MAX; /* Decoded as the address it goes to. */
            if (target >= f->address + from && target < f->address + at) return true;
        }
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && !(d.opcode_groups & CDISASM_GROUP_CONDITIONAL)) words = 0;
        k = source_x86_past_table(f, k, &d, false);
    }
    return false;
}
static bool source_x86_releases(const cdisasm_instruction *d, unsigned sp)
{
    return d->name_id == CDISASM_X86_NAME_ADD && d->operand_count == 2 && d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == sp && d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE &&
           d->opcode[1].imm && !(d->opcode[1].imm & 3);
}
/* Clang can overwrite a single outgoing word with each callback's
 * result. A repeated call through the same preserved register followed
 * by a single-word release states the arity even at the earlier sites. */
static size_t source_x86_callback_chain(const xxdecompiler_source_function *f, size_t at, const cdisasm_opcode *target)
{
    if (target->type != CDISASM_OPERAND_REGISTER ||
        (target->reg != CDISASM_X86_REG_EBX && target->reg != CDISASM_X86_REG_ESI && target->reg != CDISASM_X86_REG_EDI && target->reg != CDISASM_X86_REG_EBP)) return 0;
    for (unsigned count = 1; count <= 64; count++) {
        cdisasm_instruction d;
        const cdisasm_opcode *o = d.opcode;
        if (!source_x86_decode(f, at, &d)) return 0;
        if (count > 1 && source_x86_releases(&d, CDISASM_X86_REG_ESP) && o[1].imm == 4) return at;
        if (d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || o[0].type != CDISASM_OPERAND_MEMORY || o[0].base_reg != CDISASM_X86_REG_ESP ||
            o[0].index_reg || o[0].imm || o[0].segment_reg || o[1].type != CDISASM_OPERAND_REGISTER || o[1].reg != CDISASM_X86_REG_EAX) return 0;
        at += d.opcode_size;
        if (!source_x86_decode(f, at, &d) || d.name_id != CDISASM_X86_NAME_CALL || d.operand_count != 1 || o[0].type != CDISASM_OPERAND_REGISTER || o[0].reg != target->reg) return 0;
        at += d.opcode_size;
    }
    return 0;
}
#endif
static const char lost_arguments[] = "callee jumps to code outside the image, which may take the caller's own arguments";
#if XXDECOMPILER_ENABLE_ARM
static bool source_risc_stack(const xdc_x86_callee_contract *c, const xdc_risc_target *t, unsigned width,
                              unsigned bits[8], unsigned *count)
{
    /* The scan counts from the end of the linkage area. Only SPARC
     * already excludes the registers' home slots there. */
    const unsigned skip = t->window ? 0 : (xdc_risc_stack_start(t, width) - t->link) / (width / 8);
    if (c->stack_slots <= skip || c->stack_slots - skip > 8) return false;
    *count = c->stack_slots - skip;
    for (unsigned j = 0; j < *count; j++) {
        unsigned b = c->stack_bits[skip + j];
        if (b && b != 32 && b != width) return false;
        bits[j] = b ? b : width;
    }
    return true;
}
/* Only infer a contiguous list of integer arguments with enough evidence
 * for each slot. On Darwin, two words may share an eight-byte slot. */
static bool source_a64_stack(const xdc_x86_callee_contract *c, bool packed, unsigned bits[8], unsigned *count)
{
    size_t next = 0;
    *count = 0;
    if (c->stack_slots > 8) return false;
    for (size_t off = 0; off < sizeof(c->a64_stack); off++) {
        const size_t bytes = c->a64_stack[off];
        if (!bytes) continue;
        if ((bytes != 1 && bytes != 2 && bytes != 4 && bytes != 8) || *count >= 8) return false;
        if (packed) next = (next + bytes - 1) & ~(bytes - 1);
        if (off != next) return false;
        bits[(*count)++] = (unsigned)bytes * 8;
        next += packed ? bytes : 8;
    }
    return *count > 0;
}
/* An AAPCS64 callee's prototype from its body, the call sites filling in what
 * an unread part of it may take. A message when it has none in C. */
static const char *source_a64_contract(const xdc_x86_callee_contract *contract, xdc_a64_call_prototype *proto, unsigned vectors[8], unsigned *vector_count, unsigned *float_result)
{
    unsigned integers = 0, floats = 0;
    if (contract->frame_address) return "variadic callee";
    if (contract->gpr_bits[8] && !contract->stores_through_x8) return "callee has an unresolved indirect result";
    for (unsigned j = 9; j < 16; j++)
        if (contract->complete && contract->gpr_bits[j]) return "callee takes an argument in a register no C calling convention uses";

    if (contract->path_lost && ((!(contract->gpr_written & ~UINT32_C(0x30000)) && !contract->xmm_written) || contract->gpr_bits[7] || contract->xmm_bits[7] || proto->integer_count == 8)) return lost_arguments;
    if (contract->jumps_on && proto->integer_count == 8)
        return lost_arguments;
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
    /* What a jump through a pointer returned is as wide as the caller takes it. */
    if (contract->result_bits > proto->return_bits && (contract->returns || !contract->path_lost || !proto->return_bits)) proto->return_bits = contract->result_bits;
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
/* A32 and T32 keep TP (tag 1) and the literal pool offsets (tags 2+)
 * undefined individually. Follow only unambiguous single-edge transfers. */
static const xdc_ir_node *source_arm_tls_node(const xdc_ir_graph *g, xdc_ir_id id)
{
    const xdc_ir_node *n = g->nodes + id;
    for (unsigned depth = 0; depth < 128 && n->op == XDC_IR_PHI && n->input_count == 1; ++depth)
        n = g->nodes + n->inputs[0];
    return n;
}
static xdc_ir_id source_arm_tls_object(const xdc_ir_graph *g, xdc_ir_id address)
{
    if (address >= g->node_count) return XDC_IR_NONE;
    const xdc_ir_node *n = source_arm_tls_node(g, address);
    if (n->op != XDC_IR_ADD || n->type.bits != 32 || n->input_count != 2) return XDC_IR_NONE;
    const xdc_ir_node *x = source_arm_tls_node(g, n->inputs[0]), *y = source_arm_tls_node(g, n->inputs[1]);
    if (x->op != XDC_IR_UNDEFINED || y->op != XDC_IR_UNDEFINED) return XDC_IR_NONE;
    const uint64_t object = x->immediate == 1 ? y->immediate - 2 : y->immediate == 1 ? x->immediate - 2 : UINT64_MAX;
    return object < g->node_count && g->nodes[object].op == XDC_IR_CONSTANT ? (xdc_ir_id)object : XDC_IR_NONE;
}
static size_t source_arm_tls(xdc_ir_graph *g, const xxdecompiler_source_function *f, xdc_ir_type result)
{
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *use = g->nodes + i;
        if (use->op != XDC_IR_LOAD && use->op != XDC_IR_STORE) continue;
        if ((use->op == XDC_IR_LOAD ? use->type.bits : g->nodes[use->inputs[2]].type.bits) != 32) continue;
        const xdc_ir_id object = source_arm_tls_object(g, use->inputs[1]);
        if (object != XDC_IR_NONE) use->inputs[1] = object;
    }
    /* A layout address is only an object identity. Require all exits to
     * return the same proven TLS address and a compatible display result
     * before binding it. Never convert it to an integer return value. */
    if (f->dialect != XXDECOMPILER_SOURCE_DISPLAY || f->raw_pcode ||
        (!f->infer_signature && (result.kind != XDC_IR_POINTER || (result.pointee_bits && result.pointee_bits != 32)))) return 0;
    xdc_ir_id object = XDC_IR_NONE;
    for (size_t i = 0; i < g->block_count; ++i) {
        const xdc_ir_block *b = g->blocks + i;
        if (!b->reachable || b->terminator != XDC_IR_RETURN) continue;
        const xdc_ir_id id = source_arm_tls_object(g, f->infer_signature ? b->output[0] : b->result);
        if (id == XDC_IR_NONE || (object != XDC_IR_NONE && g->nodes[id].immediate != g->nodes[object].immediate)) return 0;
        object = id;
    }
    if (object == XDC_IR_NONE) return 0;
    size_t literal = 0;
    while (literal < f->tls_literal_count && f->tls_literals[literal].object != g->nodes[object].immediate) ++literal;
    if (literal == f->tls_literal_count || f->tls_literals[literal].bytes != 4) return 0;
    size_t index = 0;
    while (index < f->global_count && f->globals[index].address != g->nodes[object].immediate) ++index;
    if (index == f->global_count) return 0;
    for (size_t i = 0; i < g->block_count; ++i) {
        xdc_ir_block *b = g->blocks + i;
        if (!b->reachable || b->terminator != XDC_IR_RETURN) continue;
        if (f->infer_signature) b->output[0] = object;
        else b->result = object;
    }
    return index + 1;
}
static xdc_arm32_code source_a32_code(const xxdecompiler_source_function *f)
{
    xdc_arm32_code code = {{f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count}};
    code.image.this_functions = f->this_functions, code.image.this_function_count = f->this_function_count;
    code.image.callees = f->callees, code.image.callee_count = f->callee_count;
    code.thumb = f->mode == XXDECOMPILER_ARM_THUMB;
    code.tls = f->tls_literals;
    code.tls_count = f->tls_literals && f->tls_literal_count <= 64 ? f->tls_literal_count : 0;
    code.windows = code.thumb; /* Its helpers are known by all their bytes. */
    for (size_t i = 0; f->callees && i < f->callee_count; i++) {
        static const uint8_t kinds[] = {XDC_A32_HELPER_SDIV, XDC_A32_HELPER_UDIV, XDC_A32_HELPER_SDIV64, XDC_A32_HELPER_UDIV64, XDC_A32_HELPER_ASR64, XDC_A32_HELPER_LSR64,
                                        XDC_A32_HELPER_LSL64, XDC_A32_HELPER_D2ULZ, XDC_A32_HELPER_READ_TP};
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
    if (contract.passes_variable) {
        *problem = passes_variable;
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
    if (contract->path_lost && !contract->gpr_written && !contract->xmm_written) return lost_arguments;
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
/* SP is a multiple of 16: ORR x, sp, #8 adds. */
static bool source_joined_frame(xdc_ir_graph *g)
{
    for (size_t i = 0; i < g->node_count; i++) {
        if (g->nodes[i].op != XDC_IR_OR || g->nodes[i].input_count != 2) continue;
        const xdc_ir_node *const by = g->nodes + xdc_ir_resolve(g, g->nodes[i].inputs[1]);
        if (by->op != XDC_IR_CONSTANT || by->immediate > 15) continue;
        uint64_t at = 0;
        xdc_ir_id id = xdc_ir_resolve(g, g->nodes[i].inputs[0]);
        for (unsigned hops = 0; hops < 16 && (g->nodes[id].op == XDC_IR_ADD || g->nodes[id].op == XDC_IR_SUB); hops++) {
            const xdc_ir_node *const step = g->nodes + xdc_ir_resolve(g, g->nodes[id].inputs[1]);
            if (step->op != XDC_IR_CONSTANT) break;
            at += g->nodes[id].op == XDC_IR_ADD ? step->immediate : 0 - step->immediate;
            id = xdc_ir_resolve(g, g->nodes[id].inputs[0]);
        }
        if (g->nodes[id].op == XDC_IR_STACK_ADDRESS && !(at & by->immediate)) g->nodes[i].op = XDC_IR_ADD;
    }
    return true;
}
static bool source_risc_image(const xxdecompiler_source_function *f, xdc_risc_image *image)
{
    const xdc_arm64_code code = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
    if (!xdc_risc_image_init(image, f->family, f->mode, &code)) return false;
    image->code.callees = f->callees;
    image->code.callee_count = f->callees ? f->callee_count : 0;
    /* o32 computes gp afresh, unlike RISC-V. A gp-relative entry
     * materializes the displacement (gp - t9) before adding t9. */
    if (f->family == XXDECOMPILER_FAMILY_MIPS && f->has_global_pointer && f->code_size >= 8) {
        uint32_t high, low;
        if (xdc_risc_word(image, f->address, 4, &high) && xdc_risc_word(image, f->address + 4, 4, &low)) {
            const unsigned reg = high >> 16 & 31;
            image->mips_pic = high >> 21 == 0x1e0 && reg && low >> 16 == (0x2400 | reg << 5 | reg) &&
                              (uint32_t)(f->address + (high << 16) + (int16_t)low) == f->global_pointer;
        }
    }
    image->has_global = f->has_global_pointer && f->family != XXDECOMPILER_FAMILY_MIPS;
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
/* A callee that jumps on through a pointer takes along what its body does not
 * name. A floating argument register this function put a value in, and nothing
 * used, was meant for it. */
static const char lost_floats[] = "a floating value is left in an argument register for a callee that jumps to unknown code";
/* The direct calls of `callee` in the function, and the jumps to it, for the comment that says an
 * argument may be missing. */
static size_t source_direct_sites(const xxdecompiler_source_function *f, uint64_t callee, uint64_t *sites, size_t count, size_t limit)
{
    if (f->family == XXDECOMPILER_FAMILY_ARM) {
        for (size_t at = 0; at + 4 <= f->code_size && count < limit; at += 4) {
            const uint32_t word = f->code[at] | (uint32_t)f->code[at + 1] << 8 | (uint32_t)f->code[at + 2] << 16 | (uint32_t)f->code[at + 3] << 24;
            const int64_t distance = (int64_t)((uint64_t)(word & 0x3ffffffu) << 38) >> 36;
            if ((word >> 26 == 0x25 || word >> 26 == 5) && f->address + at + (uint64_t)distance == callee) sites[count++] = f->address + at; /* BL, B */
        }
        return count;
    }
#if XXDECOMPILER_ENABLE_X86
    for (size_t at = 0; at < f->code_size && count < limit;) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (length == 5 && (f->code[at] == 0xe8 || f->code[at] == 0xe9) &&
            f->address + at + 5 + (uint64_t)(int64_t)(int32_t)(f->code[at + 1] | (uint32_t)f->code[at + 2] << 8 | (uint32_t)f->code[at + 3] << 16 | (uint32_t)f->code[at + 4] << 24) == callee)
            sites[count++] = f->address + at;
        at += length ? length : 1;
    }
#endif
    return count;
}
/* A compiler may keep values in volatile registers across a call to a
 * local body it can see. A supplied type changes no register writes. */
static void source_register_effects(xxdecompiler_source_callee *callee, const xdc_x86_callee_contract *body)
{
    if (!body->effects_known) return;
    callee->clobbered_registers &= body->gpr_written | ~UINT64_C(0xffff);
    callee->preserved_xmm = ~body->xmm_written & 0xffff;
}
void xxdecompiler_prototype_local_effects(const xxdecompiler_source_function *f, xxdecompiler_source_callee *callee)
{
#if XXDECOMPILER_ENABLE_X86
    if (!f || !callee || !f->msvc_c || f->family != XXDECOMPILER_FAMILY_X86 || f->mode != XXDECOMPILER_X86_64 ||
        f->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS || callee->imported || !f->image_code ||
        callee->address < f->image_address || callee->address - f->image_address >= f->image_size) return;
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, .eax_free = true,
                                 .cache = f->code_cache, .plain_cookie = f->cplusplus};
    xdc_x86_callee_contract body = {0};
    if (xdc_x86_callee_scan(&image, callee->address, &body)) source_register_effects(callee, &body);
#else
    (void)f; (void)callee;
#endif
}
bool xxdecompiler_prototype_conflict(const xxdecompiler_source_function *f, const xxdecompiler_source_callee *callee,
                                     uint64_t *site, char *message, size_t size)
{
#if XXDECOMPILER_ENABLE_X86
    if (!f || !f->code || !callee || !site || !message || !size || callee->variadic || (callee->parameter_count && !callee->parameters) ||
        f->family != XXDECOMPILER_FAMILY_X86 || (f->mode != XXDECOMPILER_X86_32 && f->mode != XXDECOMPILER_X86_64)) return false;
    const bool x86 = f->mode == XXDECOMPILER_X86_32, win64 = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    unsigned slots = 0, gpr = 0, xmm = 0;
    for (size_t i = 0; i < callee->parameter_count; ++i) {
        const xxdecompiler_source_type t = callee->parameters[i].type;
        const unsigned r = callee->parameters[i].register_index;
        if (r >= XXDECOMPILER_SOURCE_X64_STACK0) {
            const bool pair = x86 && !t.is_pointer && (t.kind == XXDECOMPILER_TYPE_I8 || t.kind == XXDECOMPILER_TYPE_U8 || t.kind == XXDECOMPILER_TYPE_F8);
            slots += pair ? 2 : 1;
        } else if (r >= XXDECOMPILER_SOURCE_X64_XMM0 && r <= XXDECOMPILER_SOURCE_X64_XMM15) xmm |= 1u << (r - XXDECOMPILER_SOURCE_X64_XMM0);
        else if (r < 16) gpr |= 1u << r;
    }
    if (f->address != callee->address) {
        /* Cleanup alone may include alignment or several calls. Require the
         * same number of contiguous argument words and a matched cleanup. */
        xdc_x86_call_prototype call;
        const char *problem = NULL;
        if (!x86 || callee->stack_pop || !xdc_x86_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, NULL, 0,
            callee->address, 0, &call, &problem, f->code_cache) || call.gap || call.uncounted || !call.sites || !call.integer_count ||
            call.integer_count == slots || call.site[0].words != call.integer_count) return false;
        *site = call.site[0].address;
        snprintf(message, size, "takes %u stack bytes, the call at 0x%llx passes %u", slots * 4, (unsigned long long)*site, call.integer_count * 4);
        return true;
    }
    const bool sysv = f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV;
    const xdc_x86_image image = {f->image_code ? f->image_code : f->code, f->image_code ? f->image_valid : f->code_valid,
        f->image_code ? f->image_size : f->code_size, f->image_code ? f->image_address : f->address,
        x86 ? 32u : 64u, false, source_eax_free(f) || sysv, sysv, .cache = f->code_cache};
    xdc_x86_callee_contract body = {0};
    if (!xdc_x86_callee_scan(&image, f->address, &body) || !body.complete) return false;
    *site = f->address;
    if (x86 && body.returns && body.stack_pop_known && body.stack_pop != callee->stack_pop) {
        snprintf(message, size, "callee should remove %u stack bytes, RET removes %u", callee->stack_pop, body.stack_pop);
        return true;
    }
    /* A definition can leave trailing parameters unread. */
    if (body.stack_slots > slots) {
        const unsigned word = x86 ? 4 : 8;
        snprintf(message, size, "takes %u stack bytes, the definition accesses at least %u", slots * word, body.stack_slots * word);
        return true;
    }
    if (win64) {
        static const unsigned reg[] = {1, 2, 8, 9};
        static const char *const name[] = {"RCX", "RDX", "R8", "R9"};
        for (unsigned i = 0; i < 4; ++i) {
            if (body.gpr_bits[reg[i]] && !body.home_only[reg[i]] && !(gpr >> reg[i] & 1)) {
                snprintf(message, size, "argument %u is missing from %s, which the definition reads", i + 1, name[i]);
                return true;
            }
            if (body.xmm_bits[i] && !(xmm >> i & 1)) {
                snprintf(message, size, "argument %u is missing from XMM%u, which the definition reads", i + 1, i);
                return true;
            }
        }
    }
#else
    (void)f; (void)callee; (void)site; (void)message; (void)size;
#endif
    return false;
}
bool xxdecompiler_prototype_risc_targets(const xxdecompiler_source_function *f, uint64_t targets[64], size_t *count)
{
    if (!count) return false;
    *count = 0;
#if XXDECOMPILER_ENABLE_ARM
    const char *problem = NULL;
    return f && f->image_code && targets && xdc_risc_target_of(f->family, f->mode) && source_risc_call_targets(f, targets, count, &problem);
#else
    (void)f;
    (void)targets;
    return false;
#endif
}
bool xxdecompiler_prototype_body_is_variadic(const xxdecompiler_source_function *f, uint64_t address)
{
    xdc_x86_callee_contract contract = {0};
    bool ok = false;
    if (!f || !f->image_code) return false;
#if XXDECOMPILER_ENABLE_X86
    if (f->family == XXDECOMPILER_FAMILY_X86 && (f->mode == XXDECOMPILER_X86_32 || f->mode == XXDECOMPILER_X86_64)) {
        const bool sysv = f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV;
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, false, source_eax_free(f) || sysv, sysv, .cache = f->code_cache};
        ok = xdc_x86_callee_scan(&image, address, &contract);
    }
#endif
#if XXDECOMPILER_ENABLE_ARM
    if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64) {
        const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
        ok = xdc_arm64_callee_scan(&image, address, &contract);
    } else if (f->family == XXDECOMPILER_FAMILY_ARM) {
        const xdc_arm32_code code = source_a32_code(f);
        ok = address <= UINT32_MAX && xdc_arm32_callee_scan(&code, (uint32_t)address, &contract);
    } else if (xdc_risc_target_of(f->family, f->mode)) ok = source_risc_contract(f, address, &contract);
#endif
    return ok && contract.frame_address;
}
#if XXDECOMPILER_ENABLE_X86
/* Whether anything is pushed once the body has made its frame (SUB ESP, n):
 * such a SUB in front of pushes is room to align them. */
static bool source_x86_pushes_arguments(const xxdecompiler_source_function *f, unsigned sp_register)
{
    enum { REACH = 1 << 16 };
    const size_t size = f->code_size < REACH ? f->code_size : REACH;
    unsigned char *seen = calloc(size ? size : 1, 1); /* Bit 1: with a frame. */
    size_t *queue = malloc((size ? size : 1) * 2 * sizeof(*queue)), head = 0, tail = 0;
    bool pushes = !seen || !queue || !size;
    if (!pushes) queue[tail++] = 0, seen[0] = 1;
    while (!pushes && head < tail) {
        const bool made = queue[head] & 1;
        const size_t at = queue[head++] >> 1;
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        size_t next[2];
        unsigned count = 0;
        if (!length || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) continue;
        if (made && d.name_id == CDISASM_X86_NAME_PUSH) pushes = true;
        const bool makes = made || (d.name_id == CDISASM_X86_NAME_SUB && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == sp_register);
        if (d.name_id != CDISASM_X86_NAME_JMP) next[count++] = at + length;
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (uint32_t)d.opcode[0].imm >= f->address)
            next[count++] = (size_t)((uint32_t)d.opcode[0].imm - f->address);
        for (unsigned k = 0; k < count; k++)
            if (next[k] < size && !(seen[next[k]] >> makes & 1)) seen[next[k]] |= (unsigned char)(1u << makes), queue[tail++] = next[k] << 1 | makes;
    }
    free(seen);
    free(queue);
    return pushes;
}
#endif
#if XXDECOMPILER_ENABLE_X86
typedef struct source_variable_sites {
    size_t count;
    xxdecompiler_source_call_arguments sites[64];
    xxdecompiler_source_parameter parameters[64][16];
} source_variable_sites;
/* Room for what one more call passes to a function with "...". */
static xxdecompiler_source_parameter *source_variable_site(source_variable_sites **all, uint64_t address, uint64_t target, unsigned count, const char **problem)
{
    source_variable_sites *v = *all ? *all : (*all = calloc(1, sizeof(**all)));
    if (!v || v->count == 64 || count > 16) {
        *problem = !v ? "callee prototype inference allocation" : "too many calls of variadic functions";
        return NULL;
    }
    v->sites[v->count] = (xxdecompiler_source_call_arguments){address, target, v->parameters[v->count], count};
    return v->parameters[v->count++];
}
/* x86-32: the control flow guard's check (CALL [check]) is right before the
 * call at address, so ECX held its target for the check and not for the call. */
static bool source_behind_check(const xxdecompiler_source_function *f, uint64_t address)
{
    const uint64_t at = address - f->image_address;
    static const uint8_t removed[6] = {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00}; /* As a caller that knows the check leaves it. */
    if (!f->image_code || address < f->image_address || at < 6 || at >= f->image_size) return false;
    return (f->image_code[at - 6] == 0xff && f->image_code[at - 5] == 0x15) || !memcmp(f->image_code + at - 6, removed, sizeof(removed));
}
#endif
#if XXDECOMPILER_ENABLE_ARM
/* A virtual call whose result the function hands on is one of an integer in
 * the text; false where the program's tables have, in the place it takes the
 * function from, one that returns something else. */
static bool source_arm32_result_stated(const xxdecompiler_source_function *f, const xdc_arm32_code *code, const xdc_arm32_call *call, const char **problem)
{
    xdc_a32_op d;
    int64_t slot = -1;
    unsigned it = 0;
    bool behind = false;
    for (uint32_t at = (uint32_t)f->address; at < (uint32_t)(f->address + f->code_size) && xdc_a32_decode(code, at, it, &d) && d.size; at += d.size, it = d.next_it) {
        if (behind) {
            if ((d.kind == XDC_A32_JUMP_REGISTER && d.rm == 14) || (d.kind == XDC_A32_MANY && d.load && d.list >> 15 & 1) || d.kind == XDC_A32_JUMP) break;
            if (d.kind == XDC_A32_CALL || d.kind == XDC_A32_CALL_REGISTER || xdc_a32_changes(code, &d, 0)) return true;
            if (d.kind != XDC_A32_MANY && d.rn != 13 && (d.rn == 0 || d.rm == 0 || (d.kind == XDC_A32_ONE && !d.load && d.rd == 0))) return true;
            if (d.kind == XDC_A32_ONE && !d.load && d.rd == 0) return true; /* Stored: looked at later. */
            continue;
        }
        if (d.kind == XDC_A32_ONE && d.load && d.rd == call->target && d.bytes == 4) slot = d.immediate && !d.back && d.imm >= 0 && !(d.imm & 3) && !d.minus ? d.imm / 4 : -1;
        if (at != call->address) continue;
        if (d.kind != XDC_A32_CALL_REGISTER) break; /* What it returns this function does. */
        behind = true;
    }
    if (slot < 0) return true;
    for (size_t i = 0; i < f->virtual_function_count; i++) {
        xdc_x86_callee_contract c;
        if (f->virtual_functions[i].slot != (uint64_t)slot) continue;
        memset(&c, 0, sizeof(c));
        if (!xdc_arm32_callee_scan(code, (uint32_t)f->virtual_functions[i].address & ~UINT32_C(1), &c)) {
            *problem = "callee body scan allocation";
            return false;
        }
        if (c.float_bits || c.float_beside || c.result_bits > 32) {
            *problem = "a virtual call: what the function returns is not known";
            return false;
        }
    }
    return true;
}
#endif
#if XXDECOMPILER_ENABLE_X86
/* Whether a jump that is stated to be a call and a return goes there. */
static bool source_x86_jumped_to(const xxdecompiler_source_function *f, uint64_t target)
{
    for (size_t i = 0; f->flow_overrides && i < f->flow_override_count; i++) {
        cdisasm_instruction d;
        const uint64_t at = f->flow_overrides[i].address;
        if (at < f->address || at - f->address >= f->code_size || !source_x86_decode(f, (size_t)(at - f->address), &d)) continue;
        if (d.name_id != CDISASM_X86_NAME_JMP || d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE) continue;
        uint64_t to = d.opcode[0].imm; /* Decoded as the address it goes to. */
        if (f->mode == XXDECOMPILER_X86_32) to &= UINT32_MAX;
        if (to == target) return true;
    }
    return false;
}
#endif
#if XXDECOMPILER_ENABLE_X86
/* Two calls of the same pointer with one argument each. The caller
 * saves the first result and pushes one more word, in either order,
 * before the second call. GCC may pop the first argument to keep
 * alignment and then release the remaining word with the frame. */
static size_t source_x86_paired_cleanup(const xxdecompiler_source_function *f, size_t at, const cdisasm_opcode *target, size_t room)
{
    const bool reg = target->type == CDISASM_OPERAND_REGISTER;
    const unsigned held = reg ? target->reg : target->base_reg;
    if (reg) {
        if (held != CDISASM_X86_REG_EBX && held != CDISASM_X86_REG_ESI && held != CDISASM_X86_REG_EDI && held != CDISASM_X86_REG_EBP) return 0;
    } else if (target->type != CDISASM_OPERAND_MEMORY || target->size != 4 || target->segment_reg || target->index_reg ||
               (held != CDISASM_X86_REG_ESP && held != CDISASM_X86_REG_EBP) || (int32_t)target->imm < 8) return 0;
    bool pushed = false, saved = false, popped = false;
    cdisasm_instruction d;
    const cdisasm_opcode *o = d.opcode;
    for (unsigned i = 0; i < 2 + (unsigned)popped; i++) {
        if (!source_x86_decode(f, at, &d)) return 0;
        if (saved && !popped && !pushed && d.name_id == CDISASM_X86_NAME_POP && o[0].type == CDISASM_OPERAND_REGISTER && o[0].reg == CDISASM_X86_REG_EAX) popped = true;
        else if (d.name_id == CDISASM_X86_NAME_PUSH && d.operand_count == 1 && o[0].size == 4) pushed = true;
        else if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && o[1].type == CDISASM_OPERAND_REGISTER && o[1].reg == CDISASM_X86_REG_EAX &&
                 o[0].type == CDISASM_OPERAND_REGISTER && o[0].reg != held &&
                 (o[0].reg == CDISASM_X86_REG_EBX || o[0].reg == CDISASM_X86_REG_ESI || o[0].reg == CDISASM_X86_REG_EDI || o[0].reg == CDISASM_X86_REG_EBP)) saved = true;
        else return 0;
        at += d.opcode_size;
    }
    if (!saved || !pushed || !source_x86_decode(f, at, &d) || d.name_id != CDISASM_X86_NAME_CALL || d.operand_count != 1 || o->type != target->type) return 0;
    if (reg ? o->reg != held : (o->base_reg != held || o->size != 4 || o->segment_reg || o->index_reg || o->imm != target->imm + (!popped && held == CDISASM_X86_REG_ESP ? 4 : 0))) return 0;
    at += d.opcode_size;
    const size_t second = at;
    for (unsigned i = 0; i < 6 && source_x86_decode(f, at, &d); i++) {
        if (source_x86_releases(&d, CDISASM_X86_REG_ESP)) return o[1].imm == (popped ? 4 + room : 8) ? second : 0;
        if (!popped && d.name_id == CDISASM_X86_NAME_POP) return source_x86_pops(f, at, false) == 2 ? second : 0;
        if ((d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_SUB && d.name_id != CDISASM_X86_NAME_ADD) ||
            d.operand_count != 2 || o[0].type != CDISASM_OPERAND_REGISTER || o[1].type != CDISASM_OPERAND_REGISTER || source_x86_uses(&d, CDISASM_X86_REG_ESP)) break;
        at += d.opcode_size;
    }
    return 0;
}
#endif
/* Keep the calling sequence and the effects proven at this particular
 * call. A definition can refine the width of an integer argument (e.g.
 * a register used in LEA) or its signedness, never add arguments or move
 * them to different registers. */
static bool compatible_local_type(xxdecompiler_source_type site, xxdecompiler_source_type body, bool argument)
{
    if (site.type_ref || body.type_ref || site.is_pointer != body.is_pointer) return false;
    if (site.is_pointer || site.kind == body.kind) return true;
    unsigned have, need;
    bool sign;
    return scalar_kind(site.kind, &have, &sign) && scalar_kind(body.kind, &need, &sign) && need && (argument ? have >= need : have == need);
}
static void source_local_declaration(const xxdecompiler_source_inferred_callee *local, xxdecompiler_source_inferred_callee *record,
                                     xxdecompiler_source_callee *callee, xxdecompiler_source_parameter *params)
{
    if (!source_name_with_limit(local->name, sizeof(local->name) - 1)) return;
    memcpy(record->name, local->name, strlen(local->name) + 1);
    callee->name = record->name;
    const xxdecompiler_source_inferred_signature *body = &local->signature;
    /* A caller may copy the whole result register even if it later
     * consumes only W0/EAX. The lifter zero-extends the result only where
     * the body proves the high half was cleared on every return. */
    const bool zero_extended = callee->upper_zero && !callee->return_type.is_pointer && !body->return_type.is_pointer &&
                               (callee->return_type.kind == XXDECOMPILER_TYPE_U8 || callee->return_type.kind == XXDECOMPILER_TYPE_I8) &&
                               (body->return_type.kind == XXDECOMPILER_TYPE_U4 || body->return_type.kind == XXDECOMPILER_TYPE_I4);
    if (callee->variadic || !body->model || body->model != record->signature.model || body->parameter_count != callee->parameter_count ||
        body->parameter_count > 16 || (!zero_extended && !compatible_local_type(callee->return_type, body->return_type, false))) return;
    for (size_t j = 0; j < body->parameter_count; j++)
        if (params[j].register_index != body->parameters[j].register_index || !compatible_local_type(params[j].type, body->parameters[j].type, true)) return;
    for (size_t j = 0; j < body->parameter_count; j++) params[j].type = body->parameters[j].type;
    callee->return_type = body->return_type;
    record->signature = *body;
}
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
    uint64_t passed_on[64]; /* Direct calls whose callee may take more than its body shows. */
    size_t passed_on_count = 0;
    uint64_t call_returns[64];
    size_t call_return_count = f->flow_override_count <= 64 ? f->flow_override_count : 0;
    for (size_t i = 0; i < call_return_count; i++) call_returns[i] = f->flow_overrides[i].address;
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
          : real ? xdc_x86_real_direct_call_targets(f->segment_base, f->dos_fp_emulator, f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem, f->code_cache)
          : x86 ? xdc_x86_direct_call_targets(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem, f->code_cache)
                : xdc_x64_direct_call_targets(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, targets, 64, &target_count, &problem, f->code_cache)))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem ? problem : "direct call target scan");
    xdc_x86_shared_calls shared = {0};
    if (f->infer_unknown_callees && x86 && !real && f->msvc_c && f->image_code) {
        /* Code this function jumps into in another calls functions as well. */
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 32, false, false, false, 0, false, .cache = f->code_cache};
        if (!xdc_x86_shared_end_calls(&image, f->address, f->code_size, targets, 64, &target_count, &shared))
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "shared code scan allocation");
    }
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
            const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, NULL, 0, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
            if (xdc_arm64_cookie(&image, targets[t])) described = true;
        }
#endif
        if (!described) targets[total++ - f->callee_count] = targets[t];
    }
    if (total > 64) return source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", "inferred callee count exceeds sixty-four");
    xxdecompiler_source_callee *callees = calloc(total ? total : 1, sizeof(*callees));
    xxdecompiler_source_parameter(*parameters)[16] = calloc(total ? total : 1, sizeof(*parameters)); /* As many as a record holds. */
    xxdecompiler_source_inferred_callee *records = calloc(total ? total : 1, sizeof(*records));
    if (!callees || !parameters || !records) {
        free(callees);
        free(parameters);
        free(records);
        return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee prototype inference allocation");
    }
    size_t record_count = 0;
#if XXDECOMPILER_ENABLE_X86
    /* What each call of a function with "..." passes. */
    source_variable_sites *variable = NULL;
    bool checked_eax = false, handler_result = false;
#endif
    uint64_t refused = 0; /* The callee `problem` is about, */
    uint32_t odd = 0;     /* and the registers it takes. */
    for (size_t i = 0; !problem && i < total; i++) {
        bool synthesized = i >= f->callee_count;
        refused = synthesized ? targets[i - f->callee_count] : f->callees[i].address;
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
        /* A proven no-return edge already has a placeholder, but its
         * declaration may still be supplied lazily by the analyzer. */
        if (synthesized || (callees[i].does_not_return && !callees[i].imported && options && options->function_prototype)) {
            xxdecompiler_source_callee *c = callees + i;
            const char *resolved = options && options->function_name ?
                options->function_name(options->function_name_user, c->address, options->import_prefixes) : NULL;
            if (resolved && strlen(resolved) >= sizeof(records[record_count].name)) {
                problem = "function name from callback exceeds 127 bytes";
                break;
            }
            if (resolved && *resolved) snprintf(records[record_count].name, sizeof(records[record_count].name), "%s", resolved);
            else if (synthesized) snprintf(records[record_count].name, sizeof(records[record_count].name), "func_0x%08" PRIx64, c->address);
            if (options && options->function_prototype) {
                const xxdecompiler_prototype *p = options->function_prototype(options->function_prototype_user, c->address, false, NULL, NULL);
                if (p && !p->variadic) {
                    const bool no_return = c->does_not_return;
                    xxdecompiler_prototype_target target;
                    xxdecompiler_prototype_target_of(f, &target);
                    if (xxdecompiler_prototype_describe(p, &target, c->address, parameters[i], 16, c)) {
                        xxdecompiler_prototype_attach_types(p, f->types, parameters[i], c);
                        if (no_return) c->does_not_return = true;
                        c->name = resolved && *resolved ? resolved : p->name;
                        xxdecompiler_prototype_local_effects(f, c);
                        continue;
                    }
                    problem = "unsupported prototype from callback";
                    break;
                }
            }
        }
        /* A value passed straight on to an undeclared caller's return
         * would otherwise disappear. Use the same assumed integer ABI
         * width for these sites unless the caller supplied a type. */
        const unsigned forwarded_bits = callees[i].require_prepared_arguments && (f->infer_signature || f->infer_return_type) && !return_bits ? 32 : return_bits;
        if (a64) {
            xdc_a64_call_prototype proto;
            if (risc ? !source_risc_prototype(f, callees[i].address, return_bits, &proto, &problem)
                     : !xdc_a64_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, f->a64_original_code,
                                                     call_returns, call_return_count, callees[i].address, forwarded_bits, &proto, &problem))
                break;
            unsigned vectors[8] = {0}, vector_count = 0, float_result = 0;
            bool vector_read[8] = {0}, integer_read[8] = {0}, output_buffer = false;
            unsigned stacked[8] = {0}, stacked_count = 0;
#if XXDECOMPILER_ENABLE_ARM
            if (callees[i].require_prepared_arguments && !proto.return_bits && proto.fallthrough_result) proto.return_bits = forwarded_bits;
            if (callees[i].require_prepared_arguments && !proto.integer_count) {
                problem = lost_arguments;
                break;
            }
            if (!callees[i].require_prepared_arguments && f->image_code && (f->msvc_c || !risc)) {
                /* An AArch64 caller need not write an argument register
                 * again before passing it on, even without a C mode. */
                const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
                xdc_x86_callee_contract contract = {0};
                if (risc ? !source_risc_contract(f, callees[i].address, &contract) : !xdc_arm64_callee_scan(&image, callees[i].address, &contract)) {
                    problem = "callee body scan allocation";
                    break;
                }
                if (risc && contract.ambiguous_loop_result) {
                    problem = "ambiguous loop result in a0 or fa0, specify the callee return type";
                    break;
                }
                if (contract.stack_slots && (contract.frame_address ||
                    !(risc ? source_risc_stack(&contract, risc, xdc_risc_bits(f->family, f->mode), stacked, &stacked_count)
                           : source_a64_stack(&contract, f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN, stacked, &stacked_count)))) {
                    problem = "callee takes arguments on the stack";
                    break;
                }
                output_buffer = !risc && contract.gpr_bits[8] == 64 && contract.stores_through_x8;
                callees[i].upper_zero = !risc && contract.complete && contract.upper_zero;
                if (contract.passes_variable) {
                    problem = passes_variable;
                    break;
                }
                problem = risc && risc->pairs ? source_o32_contract(&contract, &proto, vectors, &vector_count, &float_result)
                                              : source_a64_contract(&contract, &proto, vectors, &vector_count, &float_result);
                if (problem == lost_arguments && contract.refused_instruction) {
                    if (f->family == XXDECOMPILER_FAMILY_PPC) problem = "callee not decompiled: PowerPC: instruction semantics";
                    else if (f->family == XXDECOMPILER_FAMILY_SPARC) problem = "callee not decompiled: SPARC: instruction semantics";
                    else if (f->family == XXDECOMPILER_FAMILY_RISCV) problem = "callee not decompiled: RISC-V: instruction semantics";
                    else problem = "callee not decompiled: MIPS: instruction semantics";
                }
                if (problem) break;
                if (f->cplusplus && !risc && (contract.calls_away || !contract.complete) && callees[i].address != f->address && (!f->dynamic_cast_function || callees[i].address != f->dynamic_cast_function)) {
                    unsigned handed[8];
                    bool unknown = false;
                    xdc_risc_site here = {0};
                    if (!xdc_source_cpp_floats_handed_on(f, callees[i].address, handed, &unknown) || !xdc_arm64_site_scan(&image, f->address, callees[i].address, &here)) {
                        problem = "callee body scan allocation";
                        break;
                    }
                    for (unsigned j = 0; j < 8 && here.reached; j++) {
                        if (!((here.own_floats | here.floats) >> j & 1)) continue;
                        if (unknown && j >= vector_count) problem = "callee may take a floating argument its readable code does not show";
                        for (unsigned k = vector_count; handed[j] && k <= j; k++) vectors[k] = handed[k] ? handed[k] : 64, vector_count = k + 1;
                    }
                    if (problem) break;
                }
                for (unsigned j = 0; j < 8; j++) vector_read[j] = contract.xmm_bits[j] != 0, integer_read[j] = contract.gpr_bits[j] || (!contract.complete && proto.integer_bits[j] && !vector_read[j]);
                if ((contract.jumps_on || contract.path_lost) && callees[i].address != f->address) {
                    xdc_risc_site left = {0};
                    xdc_risc_image own;
                    bool ok = true;
                    if (risc) {
                        ok = source_risc_image(f, &own) && xdc_risc_site_at(&own, f->address, callees[i].address, &left);
                        xdc_risc_image_free(&own);
                    } else ok = xdc_arm64_site_scan(&image, f->address, callees[i].address, &left);
                    if (!ok) problem = "call site scan allocation";
                    else if (left.reached && left.floats >> vector_count) problem = lost_floats;
                    if (!problem && risc && left.reached && (left.half | left.open) >> proto.integer_count) problem = "a result that may fill two registers, handed on to a callee that jumps to unknown code";
                    bool prepared = false;
                    for (unsigned j = 0; j < 8; j++) prepared = prepared || left.bits[j] || contract.gpr_bits[j];
                    /* No integer argument either: nothing says that it takes none at all. */
                    if (!problem && left.reached && !vector_count && left.own_floats & 1 && !prepared) problem = lost_arguments;
                    /* Made for this call on one way to it only: the others pass what is there. */
                    if (!problem && !risc && left.reached && (left.some & 0xff) >> proto.integer_count) problem = lost_arguments;
                    if (problem) break;
                    if (!risc && left.reached && !vector_count && left.own_floats & 1) passed_on_count = source_direct_sites(f, callees[i].address, passed_on, passed_on_count, 64);
                }
                if (contract.complete) {
                    for (unsigned j = 0; j < (risc ? 30u : 19u); j++)
                        if (!(contract.gpr_written >> j & 1)) callees[i].clobbered_registers &= ~(UINT64_C(1) << j);
                    callees[i].preserved_xmm = ~contract.xmm_written;
                }
            }
#endif
            /* On PowerPC64 a floating parameter consumes a positional GPR
             * slot but FPRs are numbered densely. Fill holes before appending
             * any floating parameters that follow the last GPR. */
            const bool packed = risc && risc->doubles && xdc_risc_bits(f->family, f->mode) == 64;
            unsigned holes = 0;
            for (unsigned j = 0; packed && j < proto.integer_count && holes < vector_count; j++)
                if (!integer_read[j]) holes++;
            if (stacked_count) {
                if ((vector_count && !(risc && risc->pairs)) || stacked_count + 8 + output_buffer > 16) {
                    problem = "unresolved stack argument layout";
                    break;
                }
                proto.integer_count = risc ? risc->arguments : 8;
            }
            if (!(risc && risc->window) && proto.integer_count + vector_count - holes > 8) {
                problem = "inferred callee prototype exceeds eight arguments";
                break;
            }
            xxdecompiler_source_inferred_callee *record = records + record_count++;
            size_t n = 0;
            record->address = callees[i].address;
            record->descriptor_index = synthesized ? SIZE_MAX : i;
            record->signature.model = XXDECOMPILER_SOURCE_INFERENCE_AAPCS64_V1;
            if (output_buffer) {
                /* Match the explicit first parameter used for the callee's
                 * indirect structure result. X0..X7 keep their numbering. */
                parameters[i][n].register_index = 8;
                parameters[i][n++].type = (xxdecompiler_source_type){.is_pointer = true};
                proto.return_bits = float_result = 0;
            }
            /* o32 counts both classes together, and floating ones come first. */
            const unsigned skipped = risc && risc->pairs ? source_o32_words(vectors, vector_count) : 0;
            for (unsigned j = 0; skipped && j < vector_count; j++, n++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
                parameters[i][n].type.kind = vectors[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            }
            /* SPARC V9 counts both classes together: a floating argument of
             * position k is in %d(2k), whatever stands before it. */
            const bool positions = risc && risc->window;
            for (unsigned j = 0; positions && j < (proto.integer_count > vector_count ? proto.integer_count : vector_count); j++, n++) {
                const bool floats = j < vector_count && vector_read[j], whole = j < proto.integer_count && integer_read[j];
                if ((floats && whole) || (!floats && j >= risc->arguments)) problem = "callee takes an argument in a register no C calling convention uses";
                parameters[i][n].register_index = floats ? XXDECOMPILER_SOURCE_X64_XMM0 + j : j;
                parameters[i][n].type.kind = floats ? (vectors[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8) : source_unsigned_kind(j < proto.integer_count && proto.integer_bits[j] ? proto.integer_bits[j] : 32);
                if (whole && proto.integer_pointer[j]) parameters[i][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
            }
            if (problem) break;
            unsigned used = 0;
            for (unsigned j = skipped; !positions && j < proto.integer_count; j++, n++) {
                if (packed && !integer_read[j] && used < holes) {
                    parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + used;
                    parameters[i][n].type.kind = vectors[used++] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
                    continue;
                }
                parameters[i][n].register_index = j;
                parameters[i][n].type.kind = source_unsigned_kind(proto.integer_bits[j] ? proto.integer_bits[j] : 64);
                if (proto.integer_pointer[j]) parameters[i][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
            }
            for (unsigned j = 0; j < stacked_count; j++, n++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
                parameters[i][n].type.kind = source_unsigned_kind(stacked[j]);
            }
            for (unsigned j = used; !skipped && !positions && j < vector_count; j++, n++) {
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
        bool body = !callees[i].imported && f->image_code && callees[i].address >= f->image_address &&
                    callees[i].address - f->image_address < f->image_size;
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, real ? 16u : x86 ? 32u : 64u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, source_eax_free(f) || f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->segment_base, x86 && source_takes_ecx(f), .dos_fp_emulator = f->dos_fp_emulator, .cache = f->code_cache, .plain_cookie = f->cplusplus,
                                     .tails = f->flow_overrides, .tail_count = f->flow_overrides ? f->flow_override_count : 0};
        const bool probe = body && (real ? xdc_x86_real_check(&image, callees[i].address)
                                         : f->msvc_c && (xdc_x86_stack_probe(&image, callees[i].address) || xdc_x86_is_stack_check(&image, callees[i].address)));
        if (probe || (body && f->msvc_c && xdc_x86_security_report(&image, callees[i].address) == 1)) {
            /* The probe is no call in C: the frame's own size. */
            if (!callees[i].name) callees[i].name = probe ? "stack_probe" : "report_rangecheckfailure";
            if (!probe) callees[i].does_not_return = true;
            callees[i].parameters = NULL;
            callees[i].parameter_count = 0;
            callees[i].return_type = (xxdecompiler_source_type){0};
            callees[i].infer_prototype = false;
            continue;
        }
        if (body && f->msvc_c && !f->cplusplus && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS &&
            xdc_x64_keeps_context(&image, callees[i].address)) {
            callees[i].name = "setjmp";
            callees[i].runtime_helper = 2;
            parameters[i][0] = (xxdecompiler_source_parameter){1, {.is_pointer = true}, "buffer"};
            callees[i].parameters = parameters[i];
            callees[i].parameter_count = 1;
            callees[i].return_type = (xxdecompiler_source_type){.kind = XXDECOMPILER_TYPE_I4};
            callees[i].infer_prototype = false;
            continue;
        }
        if (body && f->msvc_c && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS) {
            /* The linked cookie check reads RCX only. In /Od code XMM0 can
             * already hold this caller's result, not another first argument. */
            uint64_t variable = 0, check = 0;
            if (!xdc_x86_cookie(&image, f->address, &variable, &check)) {
                problem = "callee body scan allocation";
                break;
            }
            if (check && check == callees[i].address) {
                if (!callees[i].name) callees[i].name = "__security_check_cookie";
                callees[i].runtime_helper = 5;
                parameters[i][0] = (xxdecompiler_source_parameter){1, {.is_pointer = true}, "cookie"};
                callees[i].parameters = parameters[i];
                callees[i].parameter_count = 1;
                callees[i].return_type = (xxdecompiler_source_type){0};
                callees[i].infer_prototype = false;
                continue;
            }
        }
        if (body && !xdc_x86_callee_scan(&image, callees[i].address, &contract)) {
            problem = "callee body scan allocation";
            break;
        }
        /* A local setjmp implementation has no import name. The saved
         * return address permits a second entry with different memory. */
        if (body && x86 && !real && f->msvc_c && xdc_x86_keeps_context(&image, callees[i].address)) {
            problem = "setjmp may return twice with changed memory";
            break;
        }
        /* The Itanium ABI says what __dynamic_cast takes. */
        const bool cast = f->dynamic_cast_function && callees[i].address == f->dynamic_cast_function;
        if (body && f->cplusplus && !x86 && !real && !cast && !contract.complete && contract.open_gpr && callees[i].address != f->address) {
            /* A member function hands on to a virtual one what it got itself, and so does this body, which leaves it in its register. */
            xdc_x86_callee_contract whole = {0};
            bool unknown = false;
            unsigned gpr[16], xmm[16];
            xdc_x86_leftovers left = {0};
            if (!xdc_source_cpp_callee(f, callees[i].address, &whole, &unknown) || !xdc_x86_written_before(&image, f->address, callees[i].address, gpr, xmm) ||
                !xdc_x86_leftovers_at(&image, f->address, callees[i].address, &left)) {
                problem = "callee body scan allocation";
                break;
            }
            const bool windows = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
            static const unsigned slots[2][6] = {{7, 6, 2, 1, 8, 9}, {1, 2, 8, 9, 0, 0}};
            unsigned mine = 0; /* This body reads so many itself. */
            xdc_x86_callee_contract own = {0};
            if (!xdc_x86_callee_scan(&image, f->address, &own)) {
                problem = "callee body scan allocation";
                break;
            }
            for (unsigned j = 0; j < (windows ? 4u : 6u); j++)
                if (own.gpr_bits[slots[windows][j]] || (windows && own.xmm_bits[j])) mine = j + 1;
            for (unsigned j = 0; left.complete && j < 8; j++) {
                if (j < (windows ? 4u : 6u)) {
                    const unsigned at = slots[windows][j];
                    const bool here = !gpr[at] && !((left.gpr | left.gpr_some) >> at & 1);
                    if (here && !contract.gpr_bits[at] && !(windows && whole.xmm_bits[j]) && (whole.gpr_bits[at] || (j < mine && (whole.open_gpr >> at & 1)))) contract.gpr_bits[at] = 64;
                    if (here && j && unknown && (whole.open_gpr >> at & 1)) problem = "callee may take a register argument its readable code does not show";
                }
                if (!xmm[j] && (left.own_xmm >> j & 1) && whole.xmm_bits[j] && !contract.xmm_bits[j]) contract.xmm_bits[j] = whole.xmm_bits[j];
            }
            if (problem) break;
        }
        callees[i].upper_zero = body && !x86 && !real && contract.upper_zero;
        /* A jump read as a call and a return tells neither what it passes nor
         * what comes back: the callee's body does, or nothing. One that goes
         * on through a pointer (JMP [slot]) does not. */
        if (body && f->msvc_c && !real && !contract.returns && (contract.path_lost || contract.unread) && source_x86_jumped_to(f, callees[i].address)) {
            problem = "a function this one ends in goes on where its arguments and its result are not known";
            break;
        }
        if (body && f->msvc_c && x86 && !real && contract.stack_open && !contract.stack_stored && !(contract.stack_pop_known && contract.stack_pop) && source_x86_jumped_to(f, callees[i].address)) {
            problem = "a function this one ends in may take more arguments than its readable code shows";
            break;
        }
        const bool away = body && f->msvc_c && !real && !contract.returns && contract.path_lost && !contract.result_bits && !contract.float_bits && !contract.x87_result;
        /* What it hands on is what the calls here pass: on x64 without a fifth
         * argument no more than the registers, else the words each removes. */
        const bool through = contract.passes_variable && body && f->msvc_c && !real &&
                             (x86 ? f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.stack_pop_known && !contract.stack_pop : f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS && !source_win64_fifth(f));
        if (contract.passes_variable && !through) {
            problem = passes_variable;
            break;
        }
        if (through && x86) contract.complete = false, contract.stack_open = true;
        if (body && f->msvc_c && x86 && !real && xdc_x86_reports_failure(&image, callees[i].address)) {
            memset(contract.gpr_bits, 0, sizeof(contract.gpr_bits));
            contract.frame_address = contract.path_lost = contract.stack_open = false;
            contract.open_gpr = 0; /* Its code on the stack, where it takes one, it reads. */
        }
        if (body && f->msvc_c && contract.frame_address && !real) {
            /* The check of the stack cookie takes ECX only; what reports a
             * failure, and never returns, looks at the whole frame. */
            uint64_t variable = 0, check = 0;
            if (!xdc_x86_cookie(&image, f->address, &variable, &check)) {
                problem = "callee body scan allocation";
                break;
            }
            if (check == callees[i].address) contract.frame_address = false;
        }
        if (body && f->msvc_c) source_register_effects(callees + i, &contract);
        if (x86) {
            xdc_x86_call_prototype proto;
            /* The call-site scan only forwards an uncertain result when
             * AX (or EAX) reaches a return untouched. */
            unsigned forwarded = return_bits;
            if (body && f->infer_signature && xdc_x86_ax_unknown(&contract)) {
                if (real) forwarded = 16;
                else if (f->cplusplus && f->x86_registration_depth && !return_bits && contract.returns) {
                    /* A flattened MSVC catch may compute a result while the
                     * normal path returns a call directly. Only ask for EAX
                     * if another return actually supplies it. */
                    if (!checked_eax) {
                        xdc_x86_callee_contract caller = {0};
                        if (!xdc_x86_callee_scan(&image, f->address, &caller)) {
                            problem = "caller body scan allocation";
                            break;
                        }
                        handler_result = caller.computed_eax;
                        checked_eax = true;
                    }
                    if (handler_result) forwarded = 32;
                }
            }
            if (!(real ? xdc_x86_real_infer_call_prototype(f->segment_base, f->dos_fp_emulator, f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address,
                                                           forwarded, &proto, &problem, f->code_cache)
                       : xdc_x86_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address, forwarded, &proto,
                                                      &problem, f->code_cache)))
                break;
            /* The result is AX, or DX:AX where the callee's body leaves both. */
            if (real && proto.return_bits > 16) proto.return_bits = 16;
            if (real && !body) {
                problem = "a real-mode callee outside the image";
                break;
            }
            if (through && (proto.uncounted || !proto.sites)) {
                problem = passes_variable;
                break;
            }
            if (proto.gap && !(body && f->msvc_c && (contract.complete || (contract.stack_pop_known && contract.stack_pop)))) {
                problem = "x86-32 call arguments are not contiguous stack slots";
                break;
            }
            /* The local scan ends at a jump into another export. Keep the
             * shared calls too, even to a target already called locally.
             * The forward walk below counts what this entry passed. */
            bool shared_site = false;
            if (f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.frame_address && contract.variable_slot && !contract.stack_pop) {
                if (shared.overflow) {
                    problem = "too many shared call sites";
                    break;
                }
                for (size_t j = 0; j < shared.count; ++j) {
                    if (shared.target[j] != callees[i].address) continue;
                    if (proto.sites >= 64) {
                        problem = "too many calls of variadic functions";
                        break;
                    }
                    proto.site[proto.sites++].address = shared.site[j];
                    shared_site = true;
                }
                if (problem) break;
            }
            /* What a body that keeps the address of its arguments takes, only
             * the call sites say: all of them have to say it. */
            /* No word at a call that needs one: it is there, written in a way the count does not see. */
            bool unseen = false, different = false;
            for (unsigned j = 0; j < proto.sites && j < 64; j++) {
                unseen = unseen || !proto.site[j].words;
                /* Two balanced calls need not have the same arity. */
                if (contract.variable_slot && proto.site[j].words != proto.site[0].words) different = true;
            }
            unsigned site_doubles[64] = {0};
            const bool float_varargs = contract.x87_result == 1 && contract.variable_slot && proto.integer_count >= contract.variable_slot;
            /* A 16-bit variadic routine forms the address of the unnamed
             * arguments. Require each caller cleanup to account for all
             * named words and at least one site with evidence of a list. */
            const unsigned named = contract.variable_slot > 1 ? contract.variable_slot - 1 : 1;
            /* A proven SPUSH@ layout can include words the body never reads. */
            xdc_x86_arguments16 arguments16 = {0};
            const bool structure = real && body && f->msvc_c && !callees[i].runtime_helper &&
                                   xdc_x86_arguments16_infer(&image, callees[i].address, &arguments16) &&
                                   xdc_x86_arguments16_needed(&contract, &arguments16);
            bool word_list = !structure && real && body && f->msvc_c && contract.frame_address && contract.variable_slot && !contract.stack_pop &&
                             proto.sites && proto.sites <= 64 && !unseen && contract.stack_slots <= named;
            bool extra = false;
            for (unsigned j = 0; word_list && j < proto.sites; j++) {
                word_list = proto.site[j].words >= named;
                if (proto.site[j].words > named) extra = true;
            }
            const bool variadic = real ? word_list && (extra || contract.variable_slot > named)
                                       : body && f->msvc_c && contract.frame_address && !(contract.stack_pop_known && contract.stack_pop) && (proto.uncounted || unseen || different || float_varargs);
            if (variadic && !real) {
                bool stated_words = proto.sites && proto.sites <= 64 && contract.variable_slot;
                /* The caller's own ADD ESP says as well who removes them. */
                for (unsigned j = 0; j < proto.sites && stated_words && !contract.stack_pop_known; j++) stated_words = proto.site[j].words != 0;
                xdc_x64_site_words words[64];
                size_t word_sites = 0;
                xdc_x86_callee_contract mine;
                if (stated_words && !xdc_x86_callee_scan(&image, f->address, &mine)) problem = "callee body scan allocation", stated_words = false;
                /* A body that takes ECX or EDX pushes them to pass them (/Gr): only without such an argument is the push mere room. */
                const bool takes = stated_words && (mine.gpr_bits[1] || mine.gpr_bits[2]);
                unsigned ignored = stated_words && !takes ? mine.room_count : 0;
                if (stated_words && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) {
                    /* All four registers can be arguments. Exclude only the
                     * actual saves, leaving later pushes of them visible. */
                    ignored = 0;
                    for (unsigned r = 0; r < 4; ++r)
                        if (mine.saved >> r & 1) mine.room[ignored++] = mine.saved_push[r];
                }
                const uint64_t base = shared_site ? shared.begin : f->address;
                const uint64_t size = shared_site ? shared.end - base : f->code_size;
                if (stated_words && !xdc_x86_words_at(&image, f->address, base, size, callees[i].address, call_returns, call_return_count, mine.room,
                                                      ignored, words, 64, &word_sites, &problem))
                    problem = "callee body scan allocation";
                for (unsigned j = 0; j < proto.sites && stated_words && !problem; j++) {
                    size_t at = 0;
                    while (at < word_sites && words[at].address != proto.site[j].address) at++;
                    /* Nothing leads there: code past the function's end. */
                    if (at == word_sites) stated_words = proto.site[j].words != 0;
                    else {
                        /* The forward walk can see spills just above a
                         * Watcom argument list. Keep the caller cleanup as
                         * an upper bound and only group complete doubles. */
                        const unsigned removed = proto.site[j].words;
                        const unsigned count = f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && removed && removed < words[at].words ? removed : words[at].words;
                        proto.site[j].words = count;
                        if (contract.variable_slot > 1 && contract.variable_slot <= count)
                            site_doubles[j] = words[at].doubles & ((1u << (count - 1)) - 1) & ~((1u << (contract.variable_slot - 1)) - 1);
                    }
                }
                if (!stated_words && !problem) problem = "variadic callee";
                if (problem) break;
            }
            unsigned registers[4] = {0}, register_total = 0, register_limit;
            /* GCC gives a function only this file calls its arguments in EAX,
             * EDX and ECX, whatever convention the program is compiled with. */
            const bool regparm = !real && body && f->msvc_c && !f->msvc_syntax &&
                                 (((contract.complete || (!contract.path_lost && !contract.stack_open) || (contract.fresh_gpr & 1)) && source_x86_regparm(f->abi, &contract)) ||
                                  (contract.complete && source_takes_ecx(f) && contract.gpr_bits[0] && !contract.gpr_bits[3] && !contract.stack_pop));
            /* Watcom's library keeps its own convention in a program compiled
             * with another: a body that takes EAX and EBX is of no other. */
            bool watcall = false;
            if (!real && body && f->msvc_c && contract.gpr_bits[0] && contract.gpr_bits[3] &&
                (f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC || f->abi == XXDECOMPILER_SOURCE_ABI_X86_STDCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL)) {
                xdc_x86_image own_convention = image;
                xdc_x86_callee_contract read = {0};
                own_convention.saves = true;
                if (!xdc_x86_callee_scan(&own_convention, callees[i].address, &read)) {
                    problem = "callee body scan allocation";
                    break;
                }
                if (read.complete && read.gpr_bits[0] && read.gpr_bits[3]) watcall = true, contract = read;
            }
            const xxdecompiler_source_abi callee_abi = watcall ? XXDECOMPILER_SOURCE_ABI_X86_WATCOM : regparm ? XXDECOMPILER_SOURCE_ABI_X86_BORLAND : f->abi;
            const unsigned *const register_order = source_x86_registers(callee_abi, &register_limit);
            bool float_result = false, in_esi = false, in_edi = false, in_ebx = false;
            unsigned vectors = 0;
            if (body) {
                const bool vectorcall = f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL;
                for (unsigned j = 0; vectorcall && j < 6; j++)
                    if (contract.xmm_bits[j]) vectors = j + 1;
                if (vectorcall && contract.float_bits && contract.returns) callees[i].xmm_result = true;
                callees[i].runtime_helper = f->msvc_c ? xdc_x86_runtime_helper(&image, callees[i].address) : 0;
                if (f->msvc_c && !real && !callees[i].runtime_helper && contract.x87_input) {
                    problem = "callee takes an argument on the x87 stack";
                    break;
                }
                /* __dtol3 takes a double in XMM0 outside the usual x86 ABI. */
                if (callees[i].runtime_helper == XDC_X86_HELPER_DTOL3) contract.xmm_bits[0] = 0;
                for (unsigned j = 0; f->msvc_c && !vectorcall && !real && j < 8; j++)
                    if (contract.xmm_bits[j]) problem = "callee takes a floating argument in an XMM register";
                if (problem) break;
                if (callees[i].runtime_helper) memset(contract.gpr_bits, 0, sizeof(contract.gpr_bits));
                /* In a partly read callee a register read may be of a leftover
                 * value (memcpy). Not in one of Tiny C, which begins with its
                 * own prologue and stores its register arguments at once: the
                 * bounds checker takes one in EAX. */
                static const uint8_t tcc_prologue[5] = {0x55, 0x89, 0xe5, 0x81, 0xec};
                const uint64_t callee_at = callees[i].address - f->image_address;
                const bool tcc_callee = f->image_size - callee_at >= sizeof(tcc_prologue) && !memcmp(f->image_code + callee_at, tcc_prologue, sizeof(tcc_prologue));
                in_esi = !real && f->msvc_c && source_x86_takes_esi(callee_abi, &contract);
                /* MSVC can pass private arguments outside the public ABI.
                 * Accept a preserved register only when a fully read callee
                 * consumes it and the caller prepares it for this call. */
                if (!real && f->msvc_c && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC && contract.complete && !contract.frame_address && !watcall &&
                    (contract.gpr_bits[7] || contract.gpr_bits[3] || (regparm && contract.gpr_bits[6]))) {
                    unsigned held[16], xmm[16];
                    if (!xdc_x86_written_before(&image, f->address, callees[i].address, held, xmm)) {
                        problem = "callee body scan allocation";
                        break;
                    }
                    in_esi = in_esi || (contract.gpr_bits[6] == 32 && held[6] == 32);
                    in_edi = contract.gpr_bits[7] == 32 && held[7] == 32;
                    in_ebx = contract.gpr_bits[3] == 32 && held[3] == 32;
                    if (in_edi && (contract.gpr_written & 128)) callees[i].clobbered_registers |= 128;
                    if (in_ebx && (contract.gpr_written & 8)) callees[i].clobbered_registers |= 8;
                }
                if (in_esi && (contract.gpr_written >> SOURCE_X86_ESI & 1)) callees[i].clobbered_registers |= UINT64_C(1) << SOURCE_X86_ESI;
                for (unsigned j = 0; j < 8; j++)
                    if ((contract.complete || tcc_callee) && contract.gpr_bits[j] && !source_x86_is_argument(callee_abi, j) &&
                        !(j == SOURCE_X86_ESI && in_esi) && !(j == 7 && in_edi) && !(j == 3 && in_ebx)) odd |= UINT32_C(1) << j, problem = "callee takes an argument in a register no C calling convention uses";
                /* Nothing a call leaves behind is in EBX, ESI or EDI, so a read
                 * of one is an argument in a partly read callee, too: Microsoft's
                 * compiler chooses such places for a static function. */
                for (unsigned j = 0; j < 3 && f->msvc_c && !real && !tcc_callee && !contract.complete && !callees[i].runtime_helper; j++) {
                    static const unsigned kept[3] = {3, SOURCE_X86_ESI, 7};
                    uint64_t variable = 0, check = 0;
                    /* What reports a changed stack cookie saves every register. */
                    if (contract.gpr_bits[kept[j]] && !source_x86_is_argument(callee_abi, kept[j]) && !(kept[j] == SOURCE_X86_ESI && in_esi) &&
                        (!xdc_x86_cookie(&image, f->address, &variable, &check) || check != callees[i].address))
                        odd |= UINT32_C(1) << kept[j], problem = "callee takes an argument in a register no C calling convention uses";
                }
                /* Variable arguments are all on the stack, and so are the named ones. */
                if (f->msvc_c && !real && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !callees[i].runtime_helper && contract.frame_address && (contract.gpr_bits[1] || contract.gpr_bits[2]))
                    problem = "variadic callee takes an argument in a register";
                /* Read whole or not, it takes something in EAX. */
                if (f->msvc_c && !real && !tcc_callee && !contract.complete && contract.gpr_bits[0] && !callees[i].runtime_helper && !source_x86_is_argument(callee_abi, 0)) {
                    /* The check of the stack cookie is no call of the C; what
                     * reports a mismatch (Visual C++ 2008) saves every register. */
                    uint64_t variable = 0, check = 0;
                    if (!xdc_x86_cookie(&image, f->address, &variable, &check) || check != callees[i].address) odd |= 1, problem = "callee takes an argument in a register no C calling convention uses";
                }
                if (problem) break;
                for (unsigned j = 0; j < register_limit; j++) registers[j] = contract.gpr_bits[register_order[j]];
                /* What the walk could not see may read ECX or EDX -- but not in
                 * a callee that leaves its stack arguments to the caller: only
                 * __cdecl does, and it takes no register. */
                const bool leaves_arguments = contract.returns && contract.stack_pop_known && !contract.stack_pop &&
                                              (contract.stack_slots || (contract.frame_address && !real && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM));
                if (f->msvc_c && !contract.complete && !leaves_arguments && !callees[i].runtime_helper && register_limit > 2) {
                    unsigned held[16], held_xmm[16];
                    if (!xdc_x86_written_before(&image, f->address, callees[i].address, held, held_xmm)) problem = "callee body scan allocation";
                    /* What the site wrote and the callee may read unseen goes
                     * with the call: what one passes beyond what is read
                     * changes nothing. A register nothing unseen reads is no
                     * argument. */
                    for (unsigned j = 0; !problem && j < register_limit; j++) {
                        const unsigned at = register_order[j];
                        if (!held[at] || registers[j] || !(contract.open_gpr >> at & 1)) continue;
                        if (held[at] < slot_bytes * 8) problem = "callee may take a register argument its readable code does not show";
                        registers[j] = contract.gpr_bits[at] = slot_bytes * 8;
                    }
                    if (problem) break;
                } else if (f->msvc_c && !contract.complete && !leaves_arguments && !callees[i].runtime_helper && (!registers[0] || !registers[1])) {
                    unsigned held[16], held_xmm[16];
                    if (!xdc_x86_written_before(&image, f->address, callees[i].address, held, held_xmm)) problem = "callee body scan allocation";
                    else {
                        /* A callee that takes one register: the site's other
                         * one goes with it, as above. */
                        /* No result comes in ECX: what an earlier call left there on every path is nothing to pass, and
                         * without it neither is EDX, which only takes what comes after ECX. */
                        xdc_x86_leftovers left = {0};
                        if ((held[1] || held[2]) && !xdc_x86_leftovers_at(&image, f->address, callees[i].address, &left)) problem = "callee body scan allocation";
                        if (left.complete && (left.gpr >> 1 & 1)) held[1] = 0;
                        if (left.complete && !held[1] && !registers[0] && (left.gpr >> 2 & 1)) held[2] = 0;
                        if (left.high_junk) held[2] = 0;
                        const bool open_first = held[1] && !registers[0] && (contract.open_gpr >> 1 & 1), open_second = held[2] && !registers[1] && (contract.open_gpr >> 2 & 1);
                        const bool declared = f->abi != XXDECOMPILER_SOURCE_ABI_X86_MSVC && f->abi != XXDECOMPILER_SOURCE_ABI_X86_STDCALL;
                        if (problem) break;
                        if (registers[0] && open_second) registers[1] = 32, contract.gpr_bits[2] = 32;
                        else if ((open_first || open_second) && (declared || (contract.path_lost && !registers[0] && !registers[1] && !contract.stack_slots && !contract.stack_pop)))
                            problem = "callee may take a register argument its readable code does not show";
                    }
                    if (problem) break;
                }
                /* Arguments on the stack come after those in registers: one the
                 * callee hands on unseen, and that this body leaves as it got
                 * it, goes with the call as well. */
                bool removed = proto.sites != 0; /* The caller takes the arguments off: __cdecl, nothing in a register. */
                for (unsigned j = 0; j < proto.sites && j < 64; j++) removed = removed && proto.site[j].words;
                const bool handed_on = (contract.path_lost || (contract.open_gpr & 6)) && !removed && source_takes_ecx(f); /* JMP EAX, or CALL [f] with what came in ECX. */
                if (f->msvc_c && !contract.complete && !leaves_arguments && !callees[i].runtime_helper && (contract.stack_slots || contract.stack_pop || handed_on) &&
                    (register_limit > 2 || source_takes_ecx(f))) {
                    unsigned held[16], held_xmm[16];
                    xdc_x86_leftovers left = {0};
                    if (!xdc_x86_written_before(&image, f->address, callees[i].address, held, held_xmm) || !xdc_x86_leftovers_at(&image, f->address, callees[i].address, &left)) {
                        problem = "callee body scan allocation";
                        break;
                    }
                    if (handed_on && held_xmm[0]) {
                        problem = "callee may take a floating argument its readable code does not show"; /* /Gv */
                        break;
                    }
                    for (unsigned j = 0; j < register_limit && left.complete; j++) {
                        const unsigned at = register_order[j];
                        if (registers[j] || held[at] || !(contract.open_gpr >> at & 1) || ((left.gpr | left.gpr_cycle) >> at & 1)) continue;
                        registers[j] = contract.gpr_bits[at] = slot_bytes * 8;
                    }
                }
                /* A skipped register argument keeps its register. */
                register_total = source_x86_register_count(callee_abi, contract.gpr_bits, &contract);
                /* Watcom uses __cdecl for variadic functions. A register
                 * seen only through the formatting routine does not prefix
                 * the stack arguments. */
                if (real && variadic && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.stack_slots && contract.stack_pop_known &&
                    !contract.gpr_bits[0] && contract.variable_slot == contract.stack_slots + 1)
                    register_total = 0;
                if (callees[i].runtime_helper) register_total = 0;
                for (unsigned j = 0; j < register_total; j++)
                    if (!registers[j]) registers[j] = slot_bytes * 8;
                /* Real mode: only Watcom passes anything in a register. */
                if (real && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM && register_total) {
                    problem = "callee takes an argument in a register no C calling convention uses";
                    break;
                }
                if (real && callee_abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.returns && !contract.path_lost &&
                    contract.result_bits <= 16 && !contract.gpr_bits[2] && contract.restored_dx)
                    callees[i].clobbered_registers &= ~(UINT64_C(1) << 2);
                if (callee_abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.complete) {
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
                /* Of a body not read whole only that is known to come back
                 * which is no argument and nothing unseen may take for one. */
                if (f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !real) {
                    for (unsigned j = 1; j < 4; j++) {
                        if (!(contract.gpr_changed >> j & 1)) callees[i].clobbered_registers &= ~(UINT64_C(1) << j);
                        else if (!contract.complete && (contract.gpr_bits[j] || contract.open_gpr >> j & 1)) callees[i].clobbered_registers |= UINT64_C(1) << j;
                    }
                    /* EDX read after the call is then the caller's own, as above. */
                    if (!(callees[i].clobbered_registers >> 2 & 1) && contract.result_bits < 64 && proto.return_bits > 32) proto.return_bits = 32;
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
                /* An inner function taking the address of its argument (e.g.
                 * indexing a record) can leave a wrapper's scan incomplete.
                 * Its own fixed stack accesses and the caller's cleanup must
                 * agree before excluding a saved result or BP from the call. */
                bool fixed_words = real && f->msvc_c && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM && contract.effects_known &&
                                   contract.stack_pop_known && !contract.stack_pop && !contract.stack_open && !contract.frame_address &&
                                   !contract.cut && contract.stack_slots && proto.sites && proto.sites <= 64;
                for (unsigned j = 0; fixed_words && j < proto.sites; j++)
                    fixed_words = proto.site[j].words == contract.stack_slots;
                if (word_list) proto.integer_count = named;
                else if (contract.stack_pop_known && contract.stack_pop) {
                    proto.integer_count = contract.stack_pop / slot_bytes;
                    callees[i].stack_pop = contract.stack_pop;
                } else if (contract.complete || fixed_words || (f->msvc_c && !real && contract.stack_pop_known && !contract.stack_open && !contract.frame_address)) {
                    if (contract.stack_slots || contract.frame_address || register_total || callees[i].runtime_helper || !source_x86_cdecl_cleanup(f, &proto))
                        proto.integer_count = contract.stack_slots;
                } else if (contract.stack_slots > proto.integer_count) proto.integer_count = contract.stack_slots;
                /* A member function whose stack words only its RET shows: they are not in EDX. */
                if (f->cplusplus && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC && !callees[i].runtime_helper && register_total == 1 && contract.stack_pop_known && contract.stack_pop) {
                    register_total = 2;
                    registers[1] = slot_bytes * 8;
                }
                float_result = contract.returns && (contract.x87_result == 1 || callees[i].xmm_result);
                /* EDX the body never changes is, after the call, the caller's own. */
                if (!real && f->msvc_c && contract.effects_known && !(contract.gpr_written >> 2 & 1) && contract.result_bits < 64 && proto.return_bits > 32) proto.return_bits = 32;
                /* EAX read after the call is the caller's own. */
                if (f->msvc_c && contract.complete && !(contract.gpr_written & 1) && !contract.result_bits) proto.return_bits = 0;
                if (float_result) proto.return_bits = 0;
                else if (real && contract.result_bits == 8) proto.return_bits = 8;
                else if (contract.result_bits > proto.return_bits) proto.return_bits = contract.result_bits;
                /* What the function behind the pointer returns may be this body's result, as after a call through one. */
                if (away && !proto.return_bits) proto.return_bits = 32;
            }
            if (!real && body && contract.stack_pop_known && contract.stack_pop == 4 && contract.stack_slots > 1 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC) {
                /* On 32-bit Linux RET 4 removes the hidden result pointer. In real mode it removes two words. */
                problem = "callee returns a structure in memory";
                break;
            }
            /* Its arguments all on the stack and left there: __cdecl in a program of a register convention. */
            const bool plain = !real && body && f->msvc_c && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !register_total && contract.returns && contract.stack_pop_known && !contract.stack_pop &&
                               (contract.stack_slots || contract.frame_address);
            /* A Watcom body with register arguments removes those on the stack
             * itself: one that removes none was passed none, and what lies
             * there is what this body saved. */
            if (body && f->msvc_c && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && register_total && contract.returns && contract.stack_pop_known &&
                !contract.stack_pop && !contract.stack_slots && !contract.frame_address && !contract.path_lost && (!real || !contract.stack_open))
                proto.integer_count = 0;
            /* The x86 scanner measures words. A floating argument occupies
             * one signature entry even if it spans two or four words. */
            if (structure) {
                if (register_total || vectors || in_esi || in_edi || in_ebx) {
                    problem = "register arguments beside a structure";
                    break;
                }
                proto.integer_count = arguments16.count;
            }
            const unsigned words = proto.integer_count;
            const unsigned doubles = body && f->msvc_c && !real && !variadic ? source_x86_doubles(&contract, words) : 0;
            const unsigned double_count = source_x86_double_count(doubles);
            const unsigned extra_words = real && body && !variadic ? source_x86_real_extra_words(&contract, words) : double_count;
            const unsigned entries = words - extra_words;
            /* Watcom and Borland always pass doubles on the stack.
             * Only a word outside such a pair needs a free register. */
            if (register_limit > 2 && register_total && register_total < register_limit && words > 2 * double_count && !plain && !callees[i].runtime_helper) {
                problem = "callee takes a stack argument with argument registers to spare";
                break;
            }
            /* The RET alone tells the words on the stack: the second register is passed for them to stay there. */
            if (f->cplusplus && !real && body && register_limit == 2 && register_total == 1 && proto.integer_count && !callees[i].runtime_helper) registers[register_total++] = 32;
            if (f->cplusplus && !real && body && register_total && proto.integer_count && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !callees[i].runtime_helper && contract.returns && contract.stack_pop_known && !contract.stack_pop) {
                /* __fastcall text would remove them a second time. */
                problem = "callee takes arguments in registers and leaves those on the stack: no C calling convention";
                break;
            }
            if (words > (real ? 16u : 32u) || entries + register_total + vectors + in_esi + in_edi + in_ebx > (f->msvc_c && !real ? SOURCE_X86_CALL_PARAMETERS : 8u)) {
                problem = f->msvc_c && !real ? "inferred callee prototype exceeds sixteen arguments" : "inferred callee prototype exceeds eight arguments";
                break;
            }
            xxdecompiler_source_inferred_callee *record = records + record_count++;
            size_t n = 0;
            record->address = callees[i].address;
            record->descriptor_index = synthesized ? SIZE_MAX : i;
            record->signature.model = XXDECOMPILER_SOURCE_INFERENCE_X86_CDECL_V1;
            if (in_esi) {
                parameters[i][n].register_index = SOURCE_X86_ESI;
                parameters[i][n++].type.kind = XXDECOMPILER_TYPE_U4;
            }
            if (in_edi) {
                parameters[i][n].register_index = 7;
                parameters[i][n++].type.kind = XXDECOMPILER_TYPE_U4;
            }
            if (in_ebx) {
                parameters[i][n].register_index = 3;
                parameters[i][n++].type.kind = XXDECOMPILER_TYPE_U4;
            }
            for (unsigned j = 0; j < vectors; j++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_XMM0 + j;
                parameters[i][n++].type.kind = contract.xmm_bits[j] == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            }
            for (unsigned j = 0; j < register_total; j++)
                if (registers[j]) {
                    parameters[i][n].register_index = register_order[j];
                    parameters[i][n].unread = f->msvc_c && body && !contract.gpr_bits[register_order[j]] && !(contract.open_gpr >> register_order[j] & 1) && !contract.path_lost && !contract.cut;
                    parameters[i][n++].type.kind = source_unsigned_kind(registers[j]);
                }
            for (unsigned j = 0; j < proto.integer_count; j++, n++) {
                parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
                if (structure) {
                    parameters[i][n].type.kind = arguments16.bytes[j] ? XXDECOMPILER_TYPE_U2 : XXDECOMPILER_TYPE_I2;
                    parameters[i][n].structure16_bytes = arguments16.bytes[j];
                    continue;
                }
                const unsigned real_words = real && body && !variadic ? source_x86_real_float_words(&contract, j) : 0;
                if (real_words && j + real_words <= words) {
                    parameters[i][n].type.kind = real_words == 4 ? XXDECOMPILER_TYPE_F8 : XXDECOMPILER_TYPE_F4;
                    j += real_words - 1;
                    continue;
                }
                if (doubles >> j & 1) {
                    parameters[i][n].type.kind = XXDECOMPILER_TYPE_F8;
                    j++;
                    continue;
                }
                parameters[i][n].type.kind = source_unsigned_kind(slot_bytes * 8);
                if (f->msvc_c && body && !real && source_slot_known(&contract, j)) {
                    /* PUSH EAX after MOV AX need only supply the low half
                     * if the entire callee reads no more than that. */
                    const unsigned bits = contract.stack_bits[j];
                    if (bits == 16 || bits == 8) parameters[i][n].type.kind = bits == 16 ? XXDECOMPILER_TYPE_I2 : XXDECOMPILER_TYPE_I1;
                    parameters[i][n].unread = !bits;
                }
            }
            for (size_t j = 0; j < n; j++)
                record->signature.parameters[j] = (xxdecompiler_source_inferred_parameter){parameters[i][j].register_index, parameters[i][j].type};
            record->signature.parameter_count = n;
            if (callees[i].does_not_return) proto.return_bits = 0;
            if (proto.return_bits) record->signature.return_type.kind = source_unsigned_kind(proto.return_bits);
            if (proto.return_bits == 64 && contract.signed_pair) record->signature.return_type.kind = XXDECOMPILER_TYPE_I8;
            if (float_result) record->signature.return_type.kind = callees[i].xmm_result && contract.float_bits == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8;
            callees[i].name = record->name;
            callees[i].parameters = n ? parameters[i] : NULL;
            callees[i].parameter_count = n;
            callees[i].return_type = record->signature.return_type;
            callees[i].infer_prototype = false;
            if (variadic) {
                size_t fixed = contract.variable_slot > 1 ? contract.variable_slot - 1 : 1;
                if (register_total || vectors || in_esi) problem = "variadic callee takes an argument in a register";
                for (unsigned j = 0; j < proto.sites && !problem; j++) {
                    const unsigned count = proto.site[j].words - source_x86_double_count(site_doubles[j]);
                    xxdecompiler_source_parameter *const p = source_variable_site(&variable, proto.site[j].address, callees[i].address, count, &problem);
                    if (fixed > proto.site[j].words) fixed = proto.site[j].words;
                    for (unsigned k = 0, arg = 0; p && k < proto.site[j].words; k++, arg++) {
                        const bool wide = (site_doubles[j] >> k) & 1;
                        p[arg] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + k, {wide ? XXDECOMPILER_TYPE_F8 : source_unsigned_kind(slot_bytes * 8), false, XXDECOMPILER_TYPE_VOID, 0}, NULL};
                        if (wide) k++;
                    }
                }
                if (problem) break;
                if (fixed < n) record->signature.parameter_count = callees[i].parameter_count = fixed;
                callees[i].variadic = true;
            }
            continue;
        }
        xdc_x64_call_prototype proto;
        bool microsoft = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
        if (!xdc_x64_infer_call_prototype(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, callees[i].address, forwarded_bits, floating,
                                          parameter_bits, microsoft, f->dest_overrides, f->dest_override_count, &proto, &problem, f->code_cache))
            break;
        if (callees[i].require_prepared_arguments && !proto.integer_count && !proto.float_count) {
            problem = lost_arguments;
            break;
        }
        /* Which of the words on the stack are its arguments each call says. */
        const bool fifth = body && microsoft && f->msvc_c && source_win64_fifth(f);
        bool variadic = body && microsoft && f->msvc_c && contract.frame_address;
        for (unsigned j = 0; j < 4 && !fifth; j++) variadic = variadic && !contract.xmm_bits[j] && (j >= proto.slot_count || !proto.slot_float[j]);
        if (body && microsoft && f->msvc_c && contract.path_lost && !contract.stack_slots && proto.slot_count == 4 && fifth) {
            /* A jump hands the words on the stack on as well. */
            problem = "callee jumps to code outside the image, which may take the caller's own arguments";
            break;
        }
        if (body && microsoft && !source_win64_contract(f, &image, f->address, callees[i].address, &contract, &proto, &problem)) break;
        const bool contracted = body && f->msvc_c && !microsoft;
        unsigned sysv_slots = 0;
        if (contracted && !source_sysv_contract(&contract, &proto, &sysv_slots, &problem)) break;
        if (body && f->msvc_c && contract.path_lost && callees[i].address != f->address) {
            unsigned gpr[16], xmm[16];
            xdc_x86_leftovers left = {0};
            if (!xdc_x86_written_before(&image, f->address, callees[i].address, gpr, xmm) || !xdc_x86_leftovers_at(&image, f->address, callees[i].address, &left)) {
                problem = "call site scan allocation";
                break;
            }
            static const unsigned general[6] = {7, 6, 2, 1, 8, 9}, slots[4] = {1, 2, 8, 9};
            bool own = false, prepared = false;
            for (unsigned j = 0; j < (microsoft ? 4u : 6u); j++) {
                const unsigned reg = microsoft ? slots[j] : general[j];
                prepared = prepared || contract.gpr_bits[reg] || (gpr[reg] && !(left.gpr >> reg & 1));
            }
            for (unsigned j = 0; !problem && j < (microsoft ? 4u : 8u); j++) {
                if (microsoft ? j < proto.slot_count && (proto.slot_float[j] || gpr[slots[j]]) : j < proto.float_count) continue;
                if (xmm[j] && !(left.xmm >> j & 1)) problem = lost_floats;
                own = own || ((microsoft || !j) && left.own_xmm >> j & 1);
            }
            /* No integer argument either: nothing says that it takes none at all. */
            if (!problem && own && !prepared) problem = lost_arguments;
            if (problem) break;
            if (own) passed_on_count = source_direct_sites(f, callees[i].address, passed_on, passed_on_count, 64);
        }
        /* RAX read after the call is the caller's own. */
        if (body && f->msvc_c && contract.complete && !(contract.gpr_written & 1) && !contract.result_bits && !proto.return_float) proto.return_bits = 0;
        /* So is XMM0 where the callee never writes it. */
        if (body && f->msvc_c && contract.complete && proto.return_float && !(contract.xmm_written & 1)) proto.return_float = false, proto.return_bits = contract.result_bits;
        /* Count System V stack words separately from the register arguments.
         * Keep the independent register proof bound for mixed signatures. */
        if (proto.integer_count + proto.float_count > 8) {
            problem = "inferred callee prototype exceeds eight register arguments";
            break;
        }
        if (proto.integer_count + proto.float_count + sysv_slots > sizeof(parameters[i]) / sizeof(parameters[i][0])) {
            problem = "inferred callee prototype exceeds sixteen arguments";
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
                parameters[i][n].unread = body && !contract.gpr_bits[microsoft_order[j]] && !(contract.open_gpr >> microsoft_order[j] & 1) && !contract.path_lost && !contract.cut;
                parameters[i][n].variadic_only = body && f->msvc_c && !contract.path_lost && !contract.cut &&
                                                 (!(contract.firm_gpr >> microsoft_order[j] & 1) || (contract.frame_address && contract.home_only[microsoft_order[j]]));
            }
        }
        if (body && microsoft && f->msvc_c && proto.slot_count == 4 && contract.stack_slots > 11) {
            problem = "inferred callee prototype exceeds eight arguments";
            break;
        }
        for (unsigned j = 0; body && microsoft && proto.slot_count == 4 && j < contract.stack_slots && n < 15; j++, n++) {
            parameters[i][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + 4 + j;
            parameters[i][n].type.kind = source_unsigned_kind(contract.stack_bits[j] <= 8 ? 8 : contract.stack_bits[j] <= 16 ? 16 : contract.stack_bits[j] <= 32 ? 32 : 64);
            parameters[i][n].unread = f->msvc_c && source_slot_unread(&contract, j);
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
        if (away && !proto.return_bits) proto.return_bits = 64, proto.return_float = false;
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
        if (variadic) {
            xdc_x64_site_words words[64];
            size_t word_sites = 0, fixed = 4;
            const unsigned registers = proto.slot_count;
            for (unsigned j = 0; j < 4; j++)
                if (contract.xmm_bits[j] || (j < proto.slot_count && proto.slot_float[j])) problem = "variadic callee takes a floating argument";
            for (unsigned j = 4; j--;)
                if (contract.home_address >> j & 1) fixed = j ? j : 1;
            if (!fifth && fixed > n) fixed = n;
            if (!fifth) {
                /* Nothing on the stack at any of them. */
                uint64_t direct[64];
                word_sites = source_direct_sites(f, callees[i].address, direct, 0, 64);
                for (size_t j = 0; j < word_sites; j++) words[j] = (xdc_x64_site_words){.address = direct[j]};
            } else if (!problem && !xdc_x64_words_at(&image, f->address, f->code_size, callees[i].address, call_returns, call_return_count, words, 64, &word_sites, &problem)) problem = "call site scan allocation";
            if (!problem && !word_sites) problem = "variadic callee";
            for (size_t j = 0; j < word_sites && !problem; j++) {
                unsigned count = words[j].words ? 4 : registers;
                unsigned gpr[16], xmm[16];
                xdc_x86_leftovers left = {0};
                if (!xdc_x86_written_before(&image, f->address, words[j].address, gpr, xmm) || !xdc_x86_leftovers_at(&image, f->address, words[j].address, &left)) {
                    problem = "call site scan allocation";
                    break;
                }
                /* What an earlier call left in a register is no argument, and
                 * so nothing after it is one. */
                for (unsigned k = 1; k < count && !words[j].words; k++)
                    if ((left.gpr | left.gpr_cycle) >> microsoft_order[k] & 1) count = k;
                xxdecompiler_source_parameter *const p = source_variable_site(&variable, words[j].address, callees[i].address, count + words[j].words, &problem);
                if (fixed > count) fixed = count;
                for (unsigned k = 0; p && k < count + words[j].words; k++) {
                    const bool small = k >= 4 && (words[j].dwords >> (k - 4) & 1);
                    p[k] = (xxdecompiler_source_parameter){.register_index = k < 4 ? microsoft_order[k] : XXDECOMPILER_SOURCE_X64_STACK0 + k,
                                                           .type.kind = small ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8};
                }
            }
            if (problem) break;
            /* Every call passes at least these; the rest it says itself. */
            for (size_t j = 0; variable && j < variable->count; j++)
                for (size_t k = 0; variable->sites[j].target == callees[i].address && k < fixed && k < n; k++) variable->parameters[j][k] = parameters[i][k];
            if (fixed < n) record->signature.parameter_count = callees[i].parameter_count = fixed;
            else if (fixed > n) problem = "variadic callee";
            if (problem) break;
            callees[i].variadic = true;
        }
    }
    if (!problem) refused = 0;
    if (!problem && f->local_declarations && f->local_declaration_count <= 64) {
        for (size_t k = 0; k < record_count; k++) {
            if (records[k].descriptor_index != SIZE_MAX) continue;
            for (size_t j = 0; j < f->local_declaration_count; j++) {
                const xxdecompiler_source_inferred_callee *local = f->local_declarations + j;
                if (local->address != records[k].address) continue;
                for (size_t i = f->callee_count; i < total; i++)
                    if (callees[i].address == local->address) source_local_declaration(local, records + k, callees + i, parameters[i]);
            }
        }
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
    xxdecompiler_source_parameter site_parameters[64][16] = {0};
    size_t site_count = 0;
    /* The sites where a floating argument register still holds what this
     * function was given: machine code alone does not say whether the call
     * passes it on, so the output does. */
    uint64_t assumed = 0, halves = 0;
#if XXDECOMPILER_ENABLE_ARM
    if (!problem && risc && (!f->indirect_call_count || f->indirect_calls_partial)) {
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
            if (!left.reached || left.floats || found[i].stacked) continue; /* No single reading. */
            if (left.own_floats & 1) assumed |= UINT64_C(1) << site_count;
            size_t n = 0;
            for (; n < risc->arguments && n < 8; n++) {
                site_parameters[site_count][n].register_index = (unsigned)n;
                site_parameters[site_count][n].type = (xxdecompiler_source_type){image.bits == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0};
                if (left.frame >> n & 1) site_parameters[site_count][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_VOID, true, XXDECOMPILER_TYPE_VOID, 0};
                site_parameters[site_count][n].name = NULL;
            }
            while (n && ((left.left | left.spoiled | left.cycle) >> (n - 1) & 1 || (n > 1 && n - 1 == found[i].slot && (left.left | left.spoiled | left.cycle) >> (n - 2) & 1))) n--;
            if (found[i].unary_tail && n) {
                n = 1;
                assumed |= UINT64_C(1) << site_count;
            }
            if (n < 32 && left.open >> n) assumed |= UINT64_C(1) << site_count;
            if (n < 32 && left.half >> n) {
                problem = "a result in two registers handed on to a call through a pointer";
                break;
            }
            sites[site_count] = (xxdecompiler_source_indirect_call){found[i].address, n ? site_parameters[site_count] : NULL, n, {image.bits == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
        xdc_risc_image_free(&image);
    } else if (!problem && a32c && (!f->indirect_call_count || f->indirect_calls_partial)) {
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
            if (f->cplusplus && !source_arm32_result_stated(f, &a32_code, call, &problem)) break;
            if (left.own_floats & 1) assumed |= UINT64_C(1) << site_count;
            size_t n = 0;
            /* The register that holds the target may be an argument as well. */
            for (; n < 4u + call->words; n++)
                site_parameters[site_count][n] = (xxdecompiler_source_parameter){n < 4 ? (unsigned)n : XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)n - 4, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}, NULL};
            /* The words may be another call's: these registers come before them. */
            if (n > 4 && (left.left | left.lost) & 15) {
                problem = "arguments of an indirect call beside words on the stack"; /* One of them may be the gap before a pair. */
                break;
            }
            while (n && n < 5 && (left.left >> (n - 1) & 1 || (n > 1 && n - 1 == call->target && (left.left | left.lost) >> (n - 2) & 1))) n--;
            for (size_t j = 0; n < 5 && j < n; j++)
                if (left.lost >> j & 1) n = j;
            /* In a callback wrapper the first word was set up for BLX.
             * The untouched high words are not additional parameters, and
             * the register containing the target may itself be the last
             * temporary. Retain the assumption note and explicit overrides. */
            if (n <= 4 && n > 1 && left.bits[0] && (left.some & 1 || call->target == 1)) {
                const size_t all = n;
                while (n > 1 && (n - 1 == call->target || !left.bits[n - 1])) n--;
                if (n != all) assumed |= UINT64_C(1) << site_count;
            }
            sites[site_count] = (xxdecompiler_source_indirect_call){call->address, n ? site_parameters[site_count] : NULL, n, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
    } else if (!problem && a64 && f->msvc_c && f->image_code && (!f->indirect_call_count || f->indirect_calls_partial)) {
        /* A register the caller passes straight through leaves no trace at
         * the site, so every position is passed; one the callee does not
         * take is ignored by it. The register holding the target is none. */
        const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
        for (size_t at = 0; !problem && at + 4 <= f->code_size && site_count < 64; at += 4) {
            const uint8_t *c = f->code + at;
            const uint32_t word = c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
            if (!xdc_a64_branch_word(word)) continue; /* BR, BLR */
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
            if (left.own_floats & 1) assumed |= UINT64_C(1) << site_count;
            size_t n = 0;
            for (; n < 8; n++) { /* The register with the target may be an argument as well. */
                site_parameters[site_count][n].register_index = (unsigned)n;
                site_parameters[site_count][n].type = (xxdecompiler_source_type){left.bits[n] && left.bits[n] <= 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0};
                site_parameters[site_count][n].name = NULL;
            }
            while (n && ((left.left | left.cycle) >> (n - 1) & 1 || (n > 1 && n - 1 == target && (left.left | left.cycle) >> (n - 2) & 1))) n--;
            sites[site_count] = (xxdecompiler_source_indirect_call){f->address + at, n ? site_parameters[site_count] : NULL, n, {XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0}};
            site_count++;
        }
    } else
#endif
    if (!problem && a64 && f->dialect == XXDECOMPILER_SOURCE_DISPLAY && (!f->indirect_call_count || f->indirect_calls_partial)) {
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
    size_t paired_cleanup = 0; /* End of a second call whose cleanup was already checked. */
    uint64_t filled = 0; /* Slots above ESP written since then: not mere room. */
    /* 32-bit Watcom: pushes in a row, registers pushed so far, and whether
     * something since the last call was pushed that is no register's save. */
    const bool watcom = x86 && !real && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && f->image_code;
    const xdc_x86_image watcom_image = {f->image_code, f->image_valid, f->image_size, f->image_address, 32, true, false, false, 0, .cache = f->code_cache};
    xdc_x86_callee_contract watcom_own = {0};
    size_t push_run = 0; /* None of them read again by the body. */
    uint32_t pushed_registers = 0;
    bool pushed_value = false;
    /* x86-32: words pushed since the last call that are no register's save,
     * whether some call left more of them than it takes (arguments of a later
     * one: f(g(), x) pushes x first), and where the last call ended. */
    size_t value_words = 0, call_end = 0, chain_end = 0;
    bool waiting = false, placed = false; /* placed: a word stored at [ESP + k] since then. */
    unsigned target_copy = 0; /* The register ECX is a copy of, for a guarded call. */
    /* __fastcall: ECX and EDX, read off the site the same way. */
    const bool fastcall = x86 && !real && f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL && f->image_code && f->msvc_c;
    if (!problem && fastcall) {
        xdc_x86_image image = watcom_image;
        image.saves = false;
        if (!xdc_x86_callee_scan(&image, f->address, &watcom_own)) problem = "call site scan allocation";
    }
    if (!problem && watcom && !xdc_x86_callee_scan(&watcom_image, f->address, &watcom_own)) problem = "call site scan allocation";
    uint64_t moved = 0;  /* The same, by MOV alone and with ESP unchanged since. */
    /* GCC: the last SUB ESP, n that is not the frame's, and `pushed` behind it. */
    size_t pad_bytes = 0, pad_mark = 0;
    bool framed = false;
    /* What the body itself takes in ECX and EDX, once a site asked for it. */
    xdc_x86_callee_contract own_registers = {0};
    bool own_scanned = false;
    bool room = false, area = false; /* area: SUB ESP made the frame and nothing was pushed or removed since. */
    unsigned unread = 0; /* ECX, EDX: see source_x86_unread. */
    bool ax_waits = false;
    /* x86-32: the words pushed and not yet removed, in address order; 1 for
     * PUSH ECX before anything wrote ECX, 2 once the body reaches that word as
     * memory through ESP or EBP: then it is room for a local (MSVC's frame of
     * one word, released by POP ECX) and no argument, which the caller does
     * not address. Left at 1 it is the body's own ECX argument passed on. */
    unsigned char words[64];
    size_t word_count = 0, bp_words = SIZE_MAX; /* bp_words: the count at MOV EBP,ESP. */
    bool words_known = true, cx_written = false, hidden = false;
    uint64_t values = 0; /* Of these words, those a value was pushed into, and no register that is only saved. */
    uint64_t hidden_at = 0, alias_writes = 0;
    bool pushed_float = false, fifth = false;
    source_win64_outgoing outgoing = {0};
    size_t hidden_mark = 0;
    const unsigned sp_register = real ? CDISASM_X86_REG_SP : CDISASM_X86_REG_ESP, cx_register = real ? CDISASM_X86_REG_CX : CDISASM_X86_REG_ECX;
    if (!problem && !a64 && !a32 && f->msvc_c && f->dialect == XXDECOMPILER_SOURCE_DISPLAY && (!f->indirect_call_count || f->indirect_calls_partial))
        for (size_t at = 0; !problem && at < f->code_size && site_count < 64;) {
            cdisasm_instruction d;
            uint32_t length = source_x86_decode(f, at, &d);
            if (!length) {
                outgoing = (source_win64_outgoing){0};
                at++;
                continue;
            }
            const uint64_t address = f->address + at;
            at += length;
            if (x86) at = source_x86_past_table(f, at, &d, real);
            const size_t pushed_before = pushed;
            const uint64_t filled_before = filled;
            const bool float_before = pushed_float, fifth_before = fifth;
            const source_win64_outgoing before = outgoing;
            if (!x86 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS) source_win64_store(&outgoing, &d);
            bool stack_unproven = false, local_target = false;
            const bool room_before = room, value_before = pushed_value;
            const size_t pad_before = pushed >= pad_mark && pushed - pad_mark == push_run * 4 ? pad_bytes : 0;
            const size_t run_before = push_run, words_before = value_words, last_call = call_end;
            const bool waiting_before = waiting, placed_before = placed;
            const unsigned copy_before = target_copy;
            if (d.name_id == CDISASM_X86_NAME_PUSH) {
                const unsigned r = d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg >= CDISASM_X86_REG_EAX && d.opcode[0].reg <= CDISASM_X86_REG_EDI ? d.opcode[0].reg - CDISASM_X86_REG_EAX : 8;
                push_run++;
                if (r == 8 || pushed_registers >> r & 1 || r == 4 || (watcom ? r < 4 && !(watcom_own.saved >> r & 1) : r < 3)) pushed_value = true, value_words += fastcall || cx_written || r != 1;
                else pushed_registers |= UINT32_C(1) << r;
            } else if (d.name_id == CDISASM_X86_NAME_CALL) push_run = 0, pushed_value = false;
            else if ((d.opcode_groups & CDISASM_GROUP_JUMP) || source_x86_uses(&d, sp_register)) push_run = 0;
            if (x86 && !real) {
                if (d.name_id == CDISASM_X86_NAME_POP && value_words) value_words--;
                if (d.name_id == CDISASM_X86_NAME_CALL) {
                    size_t taken = 0;
                    if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE) {
                        const uint64_t to = d.opcode[0].imm & UINT32_MAX; /* Decoded as the address it goes to. */
                        for (size_t k = 0; k < total; k++)
                            for (size_t j = 0; callees[k].address == to && j < callees[k].parameter_count; j++)
                                if (callees[k].parameters[j].register_index >= XXDECOMPILER_SOURCE_X64_STACK0)
                                    taken += callees[k].parameters[j].type.is_pointer || !source_eight_bytes(callees[k].parameters[j].type) ? 1 : 2;
                    }
                    waiting = waiting || value_words > taken;
                    value_words = 0;
                    call_end = at;
                    placed = false;
                }
                if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_ECX)
                    target_copy = d.opcode[1].type == CDISASM_OPERAND_REGISTER ? d.opcode[1].reg : 0;
                else if (d.name_id == CDISASM_X86_NAME_CALL || (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER && (d.opcode[0].reg == target_copy || d.opcode[0].reg == CDISASM_X86_REG_ECX) && (d.opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE)))
                    target_copy = 0;
            }
            if (x86 && d.operand_count && d.name_id != CDISASM_X86_NAME_CALL && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == sp_register && (d.opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE)) placed = true;
            const uint64_t moved_before = moved;
            const bool area_before = area;
            /* x86-32: a register took ESP's value or an address above it since
             * the last call (Clang without optimization: MOV ECX,ESP; MOV
             * [ECX],EDX), so words may be written there that the scan of
             * [ESP+k] does not see. */
            /* hidden_at: how far above the top of the stack at the call the
             * lowest such address is; pushes after it move it up. */
            const bool hidden_before = hidden;
            const uint64_t alias_before = alias_writes;
            const uint64_t hidden_distance = hidden_at + (pushed >= hidden_mark ? pushed - hidden_mark : 0);
            if (x86 && !real && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg != CDISASM_X86_REG_EBP && d.opcode[0].reg != CDISASM_X86_REG_ESP &&
                ((d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_ESP) ||
                 (d.name_id == CDISASM_X86_NAME_LEA && d.opcode[1].type == CDISASM_OPERAND_MEMORY && d.opcode[1].base_reg == CDISASM_X86_REG_ESP))) {
                const uint64_t above = d.name_id == CDISASM_X86_NAME_MOV || d.opcode[1].index_reg ? 0 : (uint64_t)d.opcode[1].imm & UINT32_MAX;
                const uint64_t writes = area && room && !hidden && !f->cplusplus && !fastcall && !watcom && d.name_id == CDISASM_X86_NAME_MOV
                                            ? source_x86_outgoing_alias(f, at, d.opcode[0].reg) : 0;
                if (writes) filled |= writes, alias_writes = writes;
                else {
                    if (!hidden || above < hidden_distance) hidden_at = above, hidden_mark = pushed;
                    hidden = true;
                }
            }
            if (d.name_id == CDISASM_X86_NAME_CALL) hidden = false, alias_writes = 0;
            /* The call's own operand is a read (CALL ECX, CALL [EDX + 4]). */
            cdisasm_instruction no_call = d;
            if (d.name_id == CDISASM_X86_NAME_CALL) no_call.opcode_groups &= ~(uint32_t)CDISASM_GROUP_CALL, no_call.name_id = CDISASM_X86_NAME_CMP;
            const unsigned unread_before = x86 && !real ? source_x86_unread(&no_call, unread) & 3 : 0;
            /* The same of EAX: the first argument of a regparm pointer. */
            const bool ax_before = x86 && !real && source_x86_waits(&no_call, ax_waits);
            ax_waits = x86 && !real && d.name_id != CDISASM_X86_NAME_CALL && source_x86_waits(&d, ax_waits);
            const size_t word_count_before = word_count;
            const uint64_t values_before = values;
            const bool cx_before = cx_written;
            if (x86 && !real) {
                size_t add = 0, drop = 0;
                for (unsigned o = 0; o < d.operand_count && o < 3; o++) {
                    if (d.opcode[o].type != CDISASM_OPERAND_MEMORY) continue;
                    const int32_t disp = (int32_t)(uint32_t)d.opcode[o].imm;
                    size_t word = SIZE_MAX;
                    if (d.opcode[o].base_reg == CDISASM_X86_REG_ESP && disp >= 0 && (size_t)disp / 4 < word_count) word = word_count - 1 - (size_t)disp / 4;
                    else if (d.opcode[o].base_reg == CDISASM_X86_REG_EBP && bp_words != SIZE_MAX && disp < 0 && bp_words + (size_t)(-(int64_t)disp + 3) / 4 - 1 < word_count)
                        word = bp_words + (size_t)(-(int64_t)disp + 3) / 4 - 1;
                    if (d.opcode[o].index_reg && (d.opcode[o].base_reg == CDISASM_X86_REG_ESP || d.opcode[o].base_reg == CDISASM_X86_REG_EBP)) {
                        for (size_t j = 0; j < word_count; j++) /* An indexed local: any of them. */
                            if (words[j] == 1) words[j] = 2;
                    } else if (word != SIZE_MAX && (words[word] == 1 || (words[word] == 3 && d.opcode[o].base_reg == CDISASM_X86_REG_EBP))) words[word] = 2;
                }
                if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_EBP)
                    bp_words = d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_ESP ? word_count : SIZE_MAX;
                if (d.name_id == CDISASM_X86_NAME_PUSH) add = 1;
                else if (d.name_id == CDISASM_X86_NAME_POP) drop = 1;
                else if ((d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_ADD) && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                         d.opcode[0].reg == sp_register && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && !(d.opcode[1].imm & 3) && (int32_t)(uint32_t)d.opcode[1].imm > -256 && (int32_t)(uint32_t)d.opcode[1].imm < 256) {
                    /* Borland makes its room with ADD ESP, -8. */
                    const int32_t by = (int32_t)(uint32_t)d.opcode[1].imm;
                    *((d.name_id == CDISASM_X86_NAME_SUB) == (by >= 0) ? &add : &drop) = (size_t)(by < 0 ? -by : by) / 4;
                }
                else if (d.name_id != CDISASM_X86_NAME_CALL && source_x86_moves_sp(&d, sp_register)) words_known = false;
                if (word_count + add > 64) words_known = false;
                if (d.name_id == CDISASM_X86_NAME_PUSH && words_known && pushed_value && !(d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_EBP)) values |= UINT64_C(1) << word_count;
                for (size_t j = 0; words_known && j < add; j++)
                    words[word_count++] = d.name_id != CDISASM_X86_NAME_PUSH ? 3 : !cx_written && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_ECX;
                word_count = drop < word_count ? word_count - drop : 0;
                if (word_count < 64) values &= (UINT64_C(1) << word_count) - 1;
                if (d.name_id == CDISASM_X86_NAME_CALL || (source_x86_unread(&d, 0) & 1)) cx_written = true;
            }
            unread = x86 && !real ? source_x86_unread(&d, unread) : 0;
            /* SUB ESP, 8; FSTP [ESP]: a pushed double. x64: the first argument behind those in registers. */
            if (d.name_id == CDISASM_X86_NAME_CALL) pushed_float = fifth = false;
            else if (x86 && room && d.name_id == CDISASM_X86_NAME_FSTP && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_ESP && !d.opcode[0].index_reg && !d.opcode[0].imm)
                pushed_float = true;
            else if (!x86 && d.operand_count >= 2 && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_RSP && !d.opcode[0].index_reg &&
                     d.opcode[0].imm == (f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV ? 0 : 32))
                fifth = true;
            if (source_x86_moves_sp(&d, sp_register)) {
                moved = 0;
                fifth = false; /* What was stored there is elsewhere now: a register saved at entry. */
                if (d.name_id != CDISASM_X86_NAME_CALL) area = d.name_id == CDISASM_X86_NAME_SUB && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
            }
            if (x86 && !real && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_ESP && !d.opcode[0].index_reg &&
                d.opcode[0].imm < 256)
                filled |= UINT64_C(1) << (d.opcode[0].imm / 4), moved |= UINT64_C(1) << (d.opcode[0].imm / 4);
            else if (x86 && !real && (d.name_id == CDISASM_X86_NAME_MOVSD || d.name_id == CDISASM_X86_NAME_MOVSS || d.name_id == CDISASM_X86_NAME_MOVQ ||
                                 d.name_id == CDISASM_X86_NAME_FSTP || d.name_id == CDISASM_X86_NAME_FST) &&
                d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_ESP && !d.opcode[0].index_reg && d.opcode[0].imm < 252)
                filled |= (d.opcode[0].size == 8 ? UINT64_C(3) : UINT64_C(1)) << (d.opcode[0].imm / 4); /* A double takes two. */
            if (d.name_id == CDISASM_X86_NAME_PUSH) pushed += slot_bytes, filled = filled << 1 | 1;
            else if (d.name_id == CDISASM_X86_NAME_SUB && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == sp_register &&
                     d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)
            {
                const unsigned slots = (unsigned)(d.opcode[1].imm & 0xffff) / slot_bytes;
                pushed += (size_t)(d.opcode[1].imm & 0xffff);
                filled = slots < 64 ? filled << slots : 0;
                room = true;
                pad_bytes = framed ? (size_t)(d.opcode[1].imm & 0xffff) : 0, pad_mark = pushed;
                framed = true;
            } else if (d.name_id == CDISASM_X86_NAME_CALL) pushed = 0, filled = 0, room = false;
            if (d.name_id != CDISASM_X86_NAME_CALL || d.operand_count != 1 || d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE) continue;
            size_t n = 0;
            size_t removed = 0; /* Words that the callee takes off. */
            bool kept_area = false, popped = false, delayed = false; /* popped: POPs in a row of x86-32 state n; delayed: found some instructions on. */
            if (x86) {
                cdisasm_instruction after;
                if (!source_x86_decode(f, at, &after)) continue;
                if (!real && f->cplusplus && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC &&
                    (f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS || f->system == XXDECOMPILER_SOURCE_SYSTEM_UNKNOWN) &&
                    unread_before == 1 && words_known && words_before == word_count_before && source_x86_plain_return(f, at) &&
                    source_x86_member_callback(f, at - length, d.opcode, words_before)) {
                    for (size_t j = 0; j <= words_before; j++) {
                        site_parameters[site_count][j].register_index = j ? XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)j - 1 : 1;
                        site_parameters[site_count][j].type.kind = XXDECOMPILER_TYPE_U4;
                    }
                    sites[site_count] = (xxdecompiler_source_indirect_call){address, site_parameters[site_count], words_before + 1,
                                                                          {XXDECOMPILER_TYPE_U4}, (uint32_t)words_before * 4};
                    assumed |= UINT64_C(1) << site_count;
                    site_count++;
                    continue;
                }
                if (!real && !source_x86_releases(&after, sp_register) && after.name_id != CDISASM_X86_NAME_POP) {
                    /* The compiler may move the release behind instructions
                     * that leave the stack alone. The words it removes are the
                     * arguments when they are the last ones pushed, in a row,
                     * and the body itself reads none of them, the call's own
                     * operand included. */
                    cdisasm_instruction later = after;
                    uint32_t size = after.opcode_size;
                    size_t from = at;
                    for (unsigned k = 0; k < 8 && size && !source_x86_releases(&later, sp_register); k++) {
                        if ((later.opcode_groups & CDISASM_GROUP_JUMP) || source_x86_uses(&later, sp_register) || later.name_id == CDISASM_X86_NAME_PUSH || later.name_id == CDISASM_X86_NAME_POP ||
                            later.name_id == CDISASM_X86_NAME_CALL || later.name_id == CDISASM_X86_NAME_RET || later.name_id == CDISASM_X86_NAME_LEAVE || later.name_id == CDISASM_X86_NAME_ENTER) {
                            size = 0;
                            break;
                        }
                        from += size;
                        size = source_x86_decode(f, from, &later);
                    }
                    if (size && source_x86_releases(&later, sp_register) && later.opcode[1].imm / 4 <= run_before &&
                        !(d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == sp_register && (d.opcode[0].index_reg || d.opcode[0].imm < later.opcode[1].imm)))
                        after = later;
                }
                const bool removes = after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == sp_register &&
                                     after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && after.opcode[1].imm && after.opcode[1].imm / 4 <= run_before && value_before &&
                                     !(d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == sp_register && (d.opcode[0].index_reg || d.opcode[0].imm < after.opcode[1].imm));
                if (watcom && !removes) {
                    /* Arguments in registers alone: every position is passed
                     * that may hold one, as on x64. The one that holds the
                     * target does not, nor any behind it; nor EBX or ECX as an
                     * earlier call left it (EAX and EDX are its result), nor a
                     * register saved here and not written since, nor one read
                     * again after the call, for a callee is free to change its
                     * arguments. */
                    static const unsigned order[4] = {0, 2, 3, 1};
                    xdc_x86_leftovers left = {0};
                    unsigned held[16], held_xmm[16];
                    if (!xdc_x86_leftovers_at(&watcom_image, f->address, address, &left) || !xdc_x86_written_before(&watcom_image, f->address, address, held, held_xmm)) {
                        problem = "call site scan allocation";
                        break;
                    }
                    if (!left.complete) continue; /* Another body's, or behind a jump that is not followed. */
                    const uint32_t live = xdc_x86_watcom_live(&watcom_image, f->address + at);
                    /* A pushed argument its callee removes, or a second half of the result: not decidable here.
                     * EDX that is an address or a counter, with EAX not read, is the caller's own. */
                    if (value_before || float_before || (live >> 2 & 1 && (live & 1 || !(live >> 10 & 1)))) {
                        problem = "an indirect call's register arguments are not proven";
                        break;
                    }
                    const unsigned target = d.opcode[0].type == CDISASM_OPERAND_REGISTER ? d.opcode[0].reg - CDISASM_X86_REG_EAX : 8;
                    while (n < 4 && order[n] != target && (!n || !(live >> order[n] & 1)) && !(n > 1 && (left.gpr >> order[n] & 1)) && (held[order[n]] || watcom_own.gpr_bits[order[n]] || !(watcom_own.saved >> order[n] & 1))) n++;
                    for (size_t j = 0; j < n; j++) {
                        site_parameters[site_count][j].register_index = order[j];
                        site_parameters[site_count][j].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0};
                        site_parameters[site_count][j].name = NULL;
                    }
                    if (live >> 2 & 1) halves |= UINT64_C(1) << site_count;
                    sites[site_count] = (xxdecompiler_source_indirect_call){address, n ? site_parameters[site_count] : NULL, n, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}};
                    site_count++;
                    continue;
                }
                /* POP ECX behind a pushed value is the caller removing it, too. */
                const bool taken_off = value_before && !room_before && after.name_id == CDISASM_X86_NAME_POP && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == cx_register;
                if (fastcall && !taken_off && !source_x86_releases(&after, sp_register)) {
                    /* As above, for ECX and EDX; one this body never wrote may
                     * be its own argument, handed on. A pushed word may be an
                     * argument the callee removes, one stored at the stack
                     * pointer too, and EDX read afterwards a second half of
                     * the result: not decidable here. */
                    static const unsigned order[2] = {1, 2};
                    xdc_x86_image image = watcom_image;
                    image.saves = false;
                    xdc_x86_leftovers left = {0};
                    if (!xdc_x86_leftovers_at(&image, f->address, address, &left)) {
                        problem = "call site scan allocation";
                        break;
                    }
                    const uint32_t live = xdc_x86_watcom_live(&image, f->address + at);
                    if (!left.complete || value_before || (room_before && (filled_before & 1)) || (live & 6) || source_x86_uses(&after, sp_register)) continue;
                    const unsigned target = d.opcode[0].type == CDISASM_OPERAND_REGISTER ? d.opcode[0].reg - CDISASM_X86_REG_EAX : 8;
                    /* CALL ECX: whether ECX is an argument too nothing says, and passing it where it is none changes nothing. */
                    while (n < 2 && (order[n] == target || !(left.gpr >> order[n] & 1))) n++;
                    for (size_t j = 0; j < n; j++) {
                        site_parameters[site_count][j].register_index = order[j];
                        site_parameters[site_count][j].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0};
                        site_parameters[site_count][j].name = NULL;
                    }
                    sites[site_count] = (xxdecompiler_source_indirect_call){address, n ? site_parameters[site_count] : NULL, n, {XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0}};
                    site_count++;
                    continue;
                }
                if (f->cplusplus && !real && f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX && !source_x86_pushes_values(f, at - length)) {
                    /* A function that returns a class in memory removes the
                     * address of it, the first word, and no C type says so.
                     * It is none if the body removes all there is. */
                    const bool all = after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == sp_register &&
                                     run_before && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && after.opcode[1].imm == pad_before + run_before * 4 && !(after.opcode[1].imm & 15);
                    if (!all) {
                        problem = "a call through a pointer may return a class in memory";
                        break;
                    }
                }
                if (!real && !f->cplusplus && !fastcall && !watcom && moved_before == 1 && at > chain_end)
                    chain_end = source_x86_callback_chain(f, at, d.opcode);
                if (at <= chain_end) {
                    n = 1;
                    kept_area = true;
                } else if (after.name_id == CDISASM_X86_NAME_POP && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == cx_register) {
                    /* Turbo C removes two words with two of them. */
                    cdisasm_instruction second;
                    const uint32_t size = real ? source_x86_decode(f, at + after.opcode_size, &second) : 0;
                    n = size && second.name_id == CDISASM_X86_NAME_POP && second.opcode[0].type == CDISASM_OPERAND_REGISTER && second.opcode[0].reg == cx_register ? 2 : 1;
                    if (!real) n = source_x86_pops(f, at, false), popped = true; /* MSVC /O1 does the same with any number. */
                } else if (after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                         after.opcode[0].reg == sp_register && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && after.opcode[1].imm <= 32 && !(after.opcode[1].imm & (slot_bytes - 1)))
                {
                    n = (size_t)after.opcode[1].imm / slot_bytes;
                    /* GCC makes room before the arguments to keep the stack
                     * aligned to 16. Only that is taken back where the callee
                     * removed what was pushed. */
                    if (!real && pad_before && pad_before < 16 && pad_before == after.opcode[1].imm && run_before && run_before <= 8 && !((pad_before + run_before * 4) & 15)) kept_area = true, n = removed = run_before;
                }
                else if (real && after.name_id == CDISASM_X86_NAME_INC && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == sp_register) {
                    /* INC SP; INC SP a word: Turbo C and Zortech C. */
                    size_t bytes = 0, next = at;
                    while (bytes < 32 && source_x86_decode(f, next, &after) && after.name_id == CDISASM_X86_NAME_INC && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                           after.opcode[0].reg == sp_register)
                        bytes++, next += after.opcode_size;
                    if (bytes & 1) continue;
                    n = bytes / 2;
                } else if (real && after.name_id == CDISASM_X86_NAME_MOV && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == sp_register &&
                           after.opcode[1].type == CDISASM_OPERAND_REGISTER && after.opcode[1].reg == CDISASM_X86_REG_BP) {
                    /* MOV SP, BP right after the call and before more of the
                     * body removes every word above the frame base: all of them
                     * are arguments. Before POP BP it may be the epilogue of a
                     * call whose callee removed them. */
                    cdisasm_instruction later;
                    if (!source_x86_decode(f, at + after.opcode_size, &later) || later.name_id == CDISASM_X86_NAME_POP || later.name_id == CDISASM_X86_NAME_RET || later.name_id == CDISASM_X86_NAME_JMP) continue;
                    unsigned char *depth = malloc(f->code_size);
                    if (!depth || !source_real_depths(f, depth)) {
                        free(depth);
                        problem = "call site scan allocation";
                        break;
                    }
                    const unsigned words = depth[at - length];
                    free(depth);
                    if (words < 2 || words > 9 || (words - 1u) * slot_bytes > pushed_before) continue;
                    n = words - 1;
                } else if (real) continue; /* No argument, or a callee that removes them: not decidable here. */
                else {
                    const int later = source_x86_later_cleanup(f, at, sp_register);
                    if (at > paired_cleanup && !f->cplusplus && !fastcall && !watcom && words_before == 1 && run_before && !waiting_before && !placed_before) {
                        size_t slots = 0;
                        while (room_before && words_known && word_count_before > slots + 1 && words[word_count_before - slots - 2] == 3) slots++;
                        paired_cleanup = source_x86_paired_cleanup(f, at, d.opcode, slots * 4);
                    }
                    if (area_before && (moved_before & 1) && after.name_id == CDISASM_X86_NAME_SUB && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                        after.opcode[0].reg == sp_register && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && after.opcode[1].imm && after.opcode[1].imm <= 32 && !(after.opcode[1].imm & 3) &&
                        !(~moved_before & ((UINT64_C(1) << (after.opcode[1].imm / 4)) - 1)) && !source_x86_pushes_arguments(f, sp_register)) {
                        /* GCC takes back what the callee removed: that many
                         * bytes are its arguments, which are all there. */
                        kept_area = true;
                        n = removed = (size_t)after.opcode[1].imm / 4;
                    } else
                    if (f->cplusplus && f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX && run_before && run_before <= 8 && words_before <= run_before && !waiting_before && !placed_before && source_x86_pushes_values(f, at - length)) {
                        /* GCC frees the arguments with the frame. The C++ ABI
                         * of Linux passes everything on the stack, and nothing
                         * but a function that returns a class in memory
                         * removes a word: what was pushed is what it takes. */
                        kept_area = true;
                        n = run_before;
                    } else
                    if (at <= paired_cleanup) n = 1;
                    else if (later > 0 && later <= 8 && alias_before == (UINT64_C(1) << later) - 1)
                        n = (size_t)later, kept_area = true;
                    else if (later > 0) n = (size_t)later, popped = true, delayed = true;
                    else if (!later && area_before && (moved_before & 1) && !source_x86_moves_sp(&after, sp_register)) {
                        /* GCC and Clang keep one area for the arguments of every
                         * call and write them there with MOV; nothing follows a
                         * __cdecl call, and SUB ESP a callee that removed them.
                         * The slots written since ESP last moved, from the lowest
                         * up, are the arguments: a callee owns its own, so each is
                         * written again before every call. */
                        kept_area = true;
                        while (n < 8 && (moved_before >> n & 1)) n++;
                    } else if (!f->cplusplus && !fastcall && !watcom && f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND && words_known &&
                               words_before && words_before <= 8 && words_before == run_before && words_before == word_count_before &&
                               !waiting_before && !placed_before && !float_before && !hidden_before && source_x86_plain_return(f, at)) {
                        /* All outstanding words are the arguments just pushed.
                         * The lifter will also check the resulting stack depth. */
                        n = removed = words_before;
                    } else if (later <= 0 && !words_before && !placed_before && !float_before && !hidden_before && !waiting_before && f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND &&
                               source_x86_epilogue_next(f, at, sp_register) &&
                               !source_x86_pushed_behind(f, last_call, at)) {
                        /* Nothing was pushed or stored at the stack pointer for
                         * this call and nothing is removed after it: it takes
                         * no argument (a table of initializers). */
                        n = 0;
                    } else if (f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND && words_known && !values_before && !value_before && !float_before && !hidden_before && !(moved_before & 1) && !source_x86_removes_later(f, at)) {
                        /* Nothing on the stack is there for it: no value was
                         * pushed since the entry that is not taken back, and
                         * none written where the first argument is. */
                        kept_area = true;
                        if (!cx_before) assumed |= UINT64_C(1) << site_count;
                    } else continue;
                }
                /* POPs: the last of them may release the room that PUSH ECX
                 * made for a local, which is no argument. */
                if (at == paired_cleanup) n = 1;
                else if (popped && !real) {
                    if (!words_known && n > 1) continue;
                    if (words_known && word_count_before < n) continue;
                    while (words_known && n && words[word_count_before - n] == 2) n--;
                    if (!n) continue; /* No stack argument: the convention is not stated here. */
                }
                /* The adjustment may also clear the arguments of earlier calls. */
                if (!kept_area && n * slot_bytes > pushed_before) continue;
                /* Which words are arguments is told by the writes to [ESP+k]. */
                if (hidden_before && hidden_distance < n * slot_bytes && (room_before || kept_area || delayed)) continue;
                /* GCC's alignment room is no argument. */
                for (size_t j = 0; room_before && !kept_area && j < n; j++)
                    if (!(filled_before >> j & 1)) n = j;
                /* A callee of a register convention removes its own stack
                 * arguments, so this adjustment proves a __cdecl one, except
                 * after GCC, whose registers may carry more. */
                if (f->abi >= XXDECOMPILER_SOURCE_ABI_X86_BORLAND && !watcom && (room_before || kept_area || !n)) {
                    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, real ? 16u : 32u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, false, false, f->segment_base, .dos_fp_emulator = f->dos_fp_emulator, .cache = f->code_cache};
                    xdc_x86_leftovers left = {0};
                    if (f->image_code && xdc_x86_leftovers_at(&image, f->address, address, &left) && !left.complete) continue; /* Another body's. */
                    problem = "an indirect call's register arguments are not proven";
                    break;
                }
                /* Without a word on the stack the callee may be a __fastcall
                 * one: that the body read ECX in between does not tell its
                 * argument from a number it is done with. What ECX and EDX
                 * hold is passed, unless an earlier call left it: a callee
                 * that takes nothing ignores it. What the body never put
                 * there may be its own argument, unread and handed on. */
                bool in_registers = false;
                if (!real && !n && f->image_code && f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND &&
                    !(unread_before == 1 && copy_before && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == copy_before && source_behind_check(f, address))) {
                    static const unsigned order[2] = {1, 2};
                    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 32, .cache = f->code_cache};
                    xdc_x86_leftovers left = {0};
                    if ((!own_scanned && !xdc_x86_callee_scan(&image, f->address, &own_registers)) || !xdc_x86_leftovers_at(&image, f->address, address, &left)) {
                        problem = "call site scan allocation";
                        break;
                    }
                    own_scanned = true;
                    if (!left.complete) continue; /* Another body's, or behind a jump that is not followed. */
                    /* A body that takes ECX may hand on an EDX it never reads (/Gr, /Gv). */
                    const uint32_t handed = left.gpr_entry & ~left.gpr_some & 4;
                    const uint32_t incoming = own_registers.gpr_bits[2] ? 6 : own_registers.gpr_bits[1] ? 2 | handed : 0;
                    /* What some path leaves as it came is an argument of the body's or nothing's. */
                    uint32_t held = ((left.gpr_own & ~left.gpr_entry) | incoming) & ~(left.gpr | left.gpr_cycle | left.gpr_left);
                    if (left.second) held |= 4; /* f((int)w, (int)(w >> 32)) */
                    while (n < 2 && (held >> order[n] & 1)) {
                        site_parameters[site_count][n].register_index = order[n];
                        site_parameters[site_count][n].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0};
                        site_parameters[site_count][n].name = NULL;
                        n++;
                    }
                    in_registers = n != 0;
                    if (!n && !((left.gpr | left.gpr_cycle) >> 1 & 1)) assumed |= UINT64_C(1) << site_count;
                }
                /* A value put in ECX or EDX and read by nothing before the call
                 * is an argument in a register (a __fastcall or regparm pointer
                 * under any compiler): the stack does not state this call. */
                if (ax_before && f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND) continue;
                if (!in_registers && unread_before && !(unread_before == 1 && copy_before && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == copy_before && source_behind_check(f, address))) continue;
                /* A callee that takes its words off the stack may be a
                 * __fastcall one with more than two arguments: then ECX and
                 * EDX both hold one, whatever else read them before. */
                size_t first = 0;
                if (!real && !in_registers && n && removed == n && f->image_code && f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND && !source_x86_uses(&d, CDISASM_X86_REG_ECX) && !source_x86_uses(&d, CDISASM_X86_REG_EDX)) {
                    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 32, .cache = f->code_cache};
                    xdc_x86_leftovers left = {0};
                    if (!xdc_x86_leftovers_at(&image, f->address, address, &left)) {
                        problem = "call site scan allocation";
                        break;
                    }
                    if (left.complete && !(6 & ~(left.gpr_own & ~left.gpr_entry & ~(left.gpr | left.gpr_cycle | left.gpr_left))))
                        for (; first < 2; first++) {
                            site_parameters[site_count][first].register_index = 1 + (unsigned)first;
                            site_parameters[site_count][first].type = (xxdecompiler_source_type){XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0};
                            site_parameters[site_count][first].name = NULL;
                        }
                    n += first;
                }
                if (!real && !waiting_before && n >= words_before) waiting = false; /* All of them were its own. */
                for (size_t j = first; !in_registers && j < n; j++) {
                    site_parameters[site_count][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)(j - first);
                    site_parameters[site_count][j].type = (xxdecompiler_source_type){real ? XXDECOMPILER_TYPE_U2 : XXDECOMPILER_TYPE_U4, false, XXDECOMPILER_TYPE_VOID, 0};
                }
            } else {
                static const unsigned windows_order[4] = {1, 2, 8, 9}, sysv_order[6] = {7, 6, 2, 1, 8, 9};
                const bool sysv = f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV;
                const unsigned *const order = sysv ? sysv_order : windows_order, limit = sysv ? 6 : 4;
                unsigned gpr[16], xmm[16];
                if (!xdc_x64_call_site_registers(f->code, f->code_valid, f->code_size, f->address, call_returns, call_return_count, address, gpr, xmm, &problem, f->code_cache)) {
                    problem = NULL; /* Bytes past the body, or a site without a readable block. */
                    continue;
                }
                /* One more on the stack, behind a full set of registers. */
                if (gpr[9] && (fifth_before || (!sysv && source_win64_fifth(f)))) stack_unproven = true;
                cdisasm_instruction after;
                if (sysv && gpr[9] && gpr[8] && source_x86_decode(f, at, &after) && source_x86_releases(&after, CDISASM_X86_REG_RSP) && after.opcode[1].imm <= 32 && pushed_before) stack_unproven = true;
                bool classes = true;
                for (unsigned j = 0; j < (sysv ? 8u : 4u); j++) classes = classes && !xmm[j];
                if (!classes) continue; /* Floating or mixed: no single reading. */
                const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, false, false, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, .cache = f->code_cache};
                xdc_x86_leftovers left = {0};
                if (f->image_code && !xdc_x86_leftovers_at(&image, f->address, address, &left)) {
                    problem = "call site scan allocation";
                    break;
                }
                /* A fifth one is there, and the fourth may be this function's own, handed on. */
                if (fifth_before && !gpr[9] && !(left.complete && ((left.gpr | left.gpr_cycle) >> 9 & 1))) stack_unproven = true;
                /* The register that holds the target may be an argument as well
                 * (fn(fn, x), an object's own function), and passing it where
                 * it is none changes nothing. That it was written proves none. */
                const uint32_t target = d.opcode[0].type == CDISASM_OPERAND_REGISTER ? d.opcode[0].reg - CDISASM_X86_REG_RAX : 16;
                for (n = 0; n < limit; n++) {
                    site_parameters[site_count][n].register_index = order[n];
                    site_parameters[site_count][n].type = (xxdecompiler_source_type){source_unsigned_kind(gpr[order[n]] == 32 ? 32 : 64), false, XXDECOMPILER_TYPE_VOID, 0};
                }
                /* Positions past the last prepared one that hold only what an
                 * earlier call left there carry nothing. */
                while (n && !gpr[order[n - 1]] && ((left.gpr | left.gpr_cycle) >> order[n - 1] & 1)) n--;
                /* Nor does one that the body never writes and a call before
                 * this one destroyed on some path, and then none behind it does. */
                for (unsigned k = 0; k < n; k++) {
                    bool behind = false;
                    for (unsigned j = k; j < n; j++) behind = behind || (gpr[order[j]] && order[j] != target) || (left.gpr_own >> order[j] & 1);
                    /* In a loop that puts nothing there, whatever it writes behind is a value of its own. */
                    if ((!behind && (left.gpr_some >> order[k] & 1)) || (left.gpr_cycle >> order[k] & 1)) n = k;
                }
                if (!sysv && fifth_before && source_win64_local_target(&before, d.opcode)) {
                    stack_unproven = false;
                    while (n && (!gpr[order[n - 1]] || before.target == CDISASM_X86_REG_RAX + order[n - 1])) n--;
                    local_target = n != 0;
                    for (size_t j = 0; j < n; j++) local_target = local_target && gpr[order[j]] == 32;
                    assumed |= UINT64_C(1) << site_count;
                }
                if (!sysv && stack_unproven && n == 4 && fifth_before && before.count && !before.partial) {
                    bool contiguous = true;
                    for (unsigned j = 0; j < before.count; j++) contiguous = contiguous && before.size[j];
                    if (contiguous) {
                        for (unsigned j = 0; j < before.count; j++, n++) {
                            site_parameters[site_count][n].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)n;
                            site_parameters[site_count][n].type.kind = source_unsigned_kind(8 * before.size[j]);
                        }
                        stack_unproven = false;
                        assumed |= UINT64_C(1) << site_count;
                    }
                }
                /* Windows passes the k-th argument in the k-th register of one class. */
                for (unsigned k = 0; k < (sysv ? 1u : limit); k++)
                    if (left.own_xmm >> k & 1 && (sysv || !gpr[order[k]])) assumed |= UINT64_C(1) << site_count;
            }
            sites[site_count] = (xxdecompiler_source_indirect_call){address, n ? site_parameters[site_count] : NULL, n,
                                                                    {real ? XXDECOMPILER_TYPE_U2 : x86 || local_target ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8, false, XXDECOMPILER_TYPE_VOID, 0}, (uint32_t)(removed * 4)};
            sites[site_count].stack_unproven = stack_unproven;
            site_count++;
        }
#endif
    xxdecompiler_status status;
    if (problem && refused) {
        char text[192];
        static const char *const names[8] = {" EAX", " ECX", " EDX", " EBX", " ESP", " EBP", " ESI", " EDI"};
        size_t used = (size_t)snprintf(text, sizeof(text), "%s (0x%" PRIx64, problem, refused);
        for (unsigned j = 0; j < 8 && used < sizeof(text); j++)
            if (odd >> j & 1) used += (size_t)snprintf(text + used, sizeof(text) - used, "%s", names[j]);
        if (used < sizeof(text)) snprintf(text + used, sizeof(text) - used, ")");
        status = source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", text);
    } else if (problem) status = source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem);
    else {
        xxdecompiler_source_function rewritten = *f;
        rewritten.callees = callees;
        rewritten.callee_count = total;
        rewritten.infer_unknown_callees = false;
#if XXDECOMPILER_ENABLE_X86
        if (variable) {
            for (size_t i = 0; i < f->call_argument_count && variable->count < 64; i++) variable->sites[variable->count++] = f->call_arguments[i];
            rewritten.call_arguments = variable->sites;
            rewritten.call_argument_count = variable->count;
        }
#endif
        if (site_count) {
            /* The sites that were stated keep what was stated. */
            size_t kept = 0;
            for (size_t i = 0; i < site_count; i++) {
                bool stated = false;
                for (size_t k = 0; k < f->indirect_call_count; k++) stated = stated || f->indirect_calls[k].address == sites[i].address;
                if (assumed >> i & 1) assumed ^= UINT64_C(1) << i, assumed |= (uint64_t)!stated << kept;
                if (halves >> i & 1) halves ^= UINT64_C(1) << i, halves |= (uint64_t)!stated << kept;
                if (!stated) sites[kept++] = sites[i];
            }
            site_count = kept;
            for (size_t k = 0; k < f->indirect_call_count && site_count < 64; k++) sites[site_count++] = f->indirect_calls[k];
            rewritten.indirect_calls = sites;
            rewritten.indirect_call_count = site_count;
        }
        xxdecompiler_source_comment comments[64];
        if (assumed || halves || passed_on_count) {
            size_t count = f->comment_count;
            for (size_t i = 0; i < count && i < 64; i++) comments[i] = f->comments[i];
            for (size_t i = 0; i < site_count && count < 64; i++) {
                bool stated = !((assumed | halves) >> i & 1);
                for (size_t k = 0; k < f->comment_count; k++) stated = stated || f->comments[k].address == sites[i].address;
                const bool stack = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS && sites[i].parameter_count > 4;
                if (!stated) comments[count++] = (xxdecompiler_source_comment){sites[i].address, halves >> i & 1 ? source_half_text : stack ? source_stack_text : source_assumed_text};
            }
            for (size_t i = 0; i < passed_on_count && count < 64; i++) {
                bool stated = false;
                for (size_t k = 0; k < count; k++) stated = stated || comments[k].address == passed_on[i];
                if (!stated) comments[count++] = (xxdecompiler_source_comment){passed_on[i], source_assumed_text};
            }
            rewritten.comments = comments;
            rewritten.comment_count = count;
        }
        status = xdc_decompile_source_function(&rewritten, options, r);
#if XXDECOMPILER_ENABLE_X86
        /* A callee scan alone can miss an incoming stack word. A Win64
         * va_list store proven by the caller supplies the last parameter
         * for a unique direct call. Never alter an explicit prototype or
         * assume other sites pass the same fifth argument. */
        while (status == XXDECOMPILER_UNSUPPORTED && r->detail.has_instruction && !strcmp(r->detail.category, "unbound-va-list")) {
            size_t i;
            for (i = 0; i < total; i++) {
                uint64_t direct[2];
                if (callees[i].parameter_count != 4 || callees[i].parameters != parameters[i] || callees[i].variadic ||
                    source_direct_sites(f, callees[i].address, direct, 0, 2) != 1 || direct[0] != r->detail.instruction_address) continue;
                break;
            }
            if (i == total) break;
            const unsigned slot = XXDECOMPILER_SOURCE_X64_STACK0 + 4;
            parameters[i][4] = (xxdecompiler_source_parameter){.register_index = slot, .type.kind = XXDECOMPILER_TYPE_U8};
            callees[i].parameter_count = 5;
            for (size_t k = 0; k < record_count; k++)
                if (records[k].address == callees[i].address) {
                    records[k].signature.parameters[4] = (xxdecompiler_source_inferred_parameter){slot, parameters[i][4].type};
                    records[k].signature.parameter_count = 5;
                }
            xxdecompiler_result_free(r);
            status = xdc_decompile_source_function(&rewritten, options, r);
        }
#endif
        if (f->comment_count < 64) r->source_comment_used_mask &= (UINT64_C(1) << f->comment_count) - 1;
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
#if XXDECOMPILER_ENABLE_X86
    free(variable);
#endif
    free(callees);
    free(parameters);
    free(records);
    return status;
}
#endif
/* A stack formal's graph identity: its reference or the corresponding
 * scalar or pointer node in the graph. */
static xdc_type_id source_formal_type(const xxdecompiler_source_parameter *formal, const xdc_type_graph *types, unsigned width)
{
    if (!types) return XDC_TYPE_NONE;
    if (formal->type.type_ref) return xdc_type_unalias(types, formal->type.type_ref - 1);
    if (width == 64 && formal->type.kind == XXDECOMPILER_TYPE_F10 && !formal->type.is_pointer && formal->type.pointee_kind == XXDECOMPILER_TYPE_VOID)
        for (size_t i = 0; i < types->count; i++) {
            const xdc_type_node *n = types->nodes + i;
            if (n->kind == XDC_TYPE_FLOAT && n->float_format == XDC_FLOAT_X87_80 && n->value_bits == 80 && n->size == 16 && n->alignment == 16)
                return (xdc_type_id)i;
        }
    xdc_ir_type t;
    xxdecompiler_result ignored = {0};
    /* A 64-bit time argument occupies two 32-bit slots even though a single
     * register cannot hold it. Keep pointer and slot widths unchanged. */
    const unsigned scalar_width = width == 32 && source_eight_bytes(formal->type) ? 64 : width;
    if (!source_type(formal->type, types, scalar_width, false, &t, &ignored)) {
        xxdecompiler_result_free(&ignored);
        return XDC_TYPE_NONE;
    }
    for (size_t i = 0; i < types->count; i++) {
        const xdc_type_node *n = types->nodes + i;
        if (t.kind == XDC_IR_POINTER && n->kind == XDC_TYPE_POINTER && !n->relative && n->sized && n->size * 8 == width) {
            const xdc_type_node *to = xdc_type_get(types, xdc_type_unalias(types, n->element));
            if (to && ((!t.pointee_bits && to->kind == XDC_TYPE_VOID) ||
                       (to->kind == XDC_TYPE_INTEGER && to->value_bits == t.pointee_bits && to->is_signed == t.pointee_signed))) return (xdc_type_id)i;
        }
        if (t.kind == XDC_IR_FLOAT && n->kind == XDC_TYPE_FLOAT && n->name && n->sized && n->size * 8 == t.bits) return (xdc_type_id)i;
        if (t.kind == XDC_IR_INTEGER && n->kind == XDC_TYPE_INTEGER && n->name && n->value_bits == t.bits && n->is_signed == t.is_signed && n->sized && n->size * 8 == t.bits) return (xdc_type_id)i;
    }
    return XDC_TYPE_NONE;
}
/* The Microsoft x86-32 convention keyword of a parameter placement; NULL for
 * __cdecl, which needs none. */
/* Whether an address stands for a function the loader brings in. */
static bool source_imported(const xxdecompiler_source_function *f, uint64_t address)
{
    for (size_t i = 0; f->msvc_c && i < f->import_slot_count; i++)
        if (f->import_slots[i].target == address) return true;
    return false;
}
/* The i386 compiler runtime passes both qwords on the stack, clobbers
 * ECX and returns a single signed or unsigned qword in EDX:EAX. */
static unsigned source_x86_helper(const xxdecompiler_source_function *f, const xxdecompiler_source_callee *c)
{
    if (c->runtime_helper || !f->msvc_c || f->machine || f->mode != XXDECOMPILER_X86_32 || f->system != XXDECOMPILER_SOURCE_SYSTEM_LINUX || !c->parameters ||
        c->stack_pop || c->parameter_count != 2 || c->variadic || c->inline_body || !c->name) return c->runtime_helper;
    const bool sign = c->return_type.kind == XXDECOMPILER_TYPE_I8;
    if ((!sign && c->return_type.kind != XXDECOMPILER_TYPE_U8) || c->parameters[0].type.kind != c->return_type.kind ||
        c->parameters[1].type.kind != c->return_type.kind || c->parameters[0].register_index != XXDECOMPILER_SOURCE_X64_STACK0 ||
        c->parameters[1].register_index != XXDECOMPILER_SOURCE_X64_STACK0 + 2) return 0;
    const unsigned stack = XDC_X86_HELPER32_STACK | XDC_X86_HELPER32_STACK_PAIR | XDC_X86_HELPER32_CALLER_POP | 0x0200;
    if (!strcmp(c->name, sign ? "__divdi3" : "__udivdi3")) return stack | (sign ? XDC_X86_HELPER32_SDIV : XDC_X86_HELPER32_UDIV);
    if (!strcmp(c->name, sign ? "__moddi3" : "__umoddi3")) return stack | (sign ? XDC_X86_HELPER32_SREM : XDC_X86_HELPER32_UREM);
    return 0;
}
/* Each half of Clang's unsigned conversion inserts a binary64 exponent
 * above a dword. Subtracting the same power of two leaves that dword
 * scaled by 1 or 2^32, exactly. Only the final addition can round. */
static const xdc_ir_node *source_conversion_input(const xdc_ir_graph *g, const xdc_ir_node *n, unsigned i)
{
    return g->nodes + xdc_ir_resolve(g, n->inputs[i]);
}
static const xdc_ir_node *source_conversion_half(const xdc_ir_graph *g, const xdc_ir_node *n, bool high)
{
    const uint64_t exponent = high ? 0x45300000 : 0x43300000;
    for (unsigned j = 0; j < 2 && n->op == XDC_IR_BITCAST; j++) n = source_conversion_input(g, n, 0);
    if (n->op != XDC_IR_FP_SUB || n->type.bits != 64) return NULL;
    const xdc_ir_node *bias = source_conversion_input(g, n, 2), *number = source_conversion_input(g, n, 1);
    if (!xdc_pc_bits_constant(bias->facts) || bias->facts.value != (exponent << 32) || number->op != XDC_IR_BITCAST) return NULL;
    const xdc_ir_node *pair = source_conversion_input(g, number, 0);
    if (pair->op != XDC_IR_INSERT || pair->immediate != 32) return NULL;
    const xdc_ir_node *top = source_conversion_input(g, pair, 1), *word = source_conversion_input(g, pair, 0);
    if (top->type.bits != 32 || !xdc_pc_bits_constant(top->facts) || top->facts.value != exponent || word->op != XDC_IR_ZEXT) return NULL;
    word = source_conversion_input(g, word, 0);
    if (word->op != XDC_IR_TRUNC || word->type.bits != 32) return NULL;
    const xdc_ir_node *wide = source_conversion_input(g, word, 0);
    if (high) {
        if (wide->op != XDC_IR_LSHR) return NULL;
        const xdc_ir_node *shift = source_conversion_input(g, wide, 1);
        if (!xdc_pc_bits_constant(shift->facts) || shift->facts.value != 32) return NULL;
        wide = source_conversion_input(g, wide, 0);
    }
    return wide->type.bits == 64 && wide->type.kind == XDC_IR_INTEGER && !wide->type.is_signed ? wide : NULL;
}
static const xdc_ir_node *source_unwrap_copy(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    for (unsigned step = 0; step < 8 && (n->op == XDC_IR_COPY || n->op == XDC_IR_BITCAST); step++) n = source_conversion_input(g, n, 0);
    return n;
}
static const xdc_ir_node *source_unwrap_u32(const xdc_ir_graph *g, const xdc_ir_node *n)
{
    for (unsigned step = 0; step < 8; step++) {
        n = source_unwrap_copy(g, n);
        if (n->op == XDC_IR_TRUNC && n->type.bits == 32) {
            const xdc_ir_node *inner = source_unwrap_copy(g, source_conversion_input(g, n, 0));
            if (inner->op == XDC_IR_ZEXT && source_conversion_input(g, inner, 0)->type.bits == 32) {
                n = source_conversion_input(g, inner, 0);
                continue;
            }
            if (inner->op == XDC_IR_INSERT && inner->immediate == 0 && inner->input_count >= 2 &&
                source_conversion_input(g, inner, 1)->type.bits == 32) {
                n = source_conversion_input(g, inner, 1);
                continue;
            }
        }
        break;
    }
    return n;
}
static bool source_readonly_u64(const xxdecompiler_source_function *f, uint64_t address, uint64_t *value)
{
    for (size_t i = 0; f && i < f->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = f->readonly_regions + i;
        if (address >= region->address && address - region->address < region->size && 8 <= region->size - (address - region->address) && region->data) {
            const uint8_t *bytes = region->data + (address - region->address);
            uint64_t v = 0;
            for (unsigned j = 0; j < 8; j++) v |= (uint64_t)bytes[j] << (8 * j);
            *value = v;
            return true;
        }
    }
    return false;
}
static bool source_same_u32_source(const xdc_ir_graph *g, const xdc_ir_node *a, const xdc_ir_node *b)
{
    a = source_unwrap_u32(g, a);
    b = source_unwrap_u32(g, b);
    if (a == b) return true;
    /* /Od spills the argument, then reads that slot once for CVTSI2SD
     * and again for the sign index. Require the same reaching store,
     * not just equal addresses, before replacing the pair of loads. */
    if (a->op == XDC_IR_LOAD && b->op == XDC_IR_LOAD && a->type.bits == 32 && b->type.bits == 32 &&
        !((a->effects | b->effects) & XDC_IR_EFFECT_VOLATILE)) {
        xdc_memory memory = {0};
        xdc_memory_proof left, right;
        const bool same = xdc_memory_init(&memory, g, NULL, 0, 0) &&
                          xdc_memory_load(&memory, (xdc_ir_id)(a - g->nodes), &left) &&
                          xdc_memory_load(&memory, (xdc_ir_id)(b - g->nodes), &right) &&
                          left.forwarded_value != XDC_IR_NONE && left.forwarded_value == right.forwarded_value &&
                          left.forwarded_bit_offset == right.forwarded_bit_offset;
        xdc_memory_free(&memory);
        return same;
    }
    return a->op == XDC_IR_TRUNC && b->op == XDC_IR_TRUNC && a->type.bits == 32 && b->type.bits == 32 &&
           source_unwrap_copy(g, source_conversion_input(g, a, 0)) == source_unwrap_copy(g, source_conversion_input(g, b, 0));
}
/* MSVC x86 converts uint32_t to double via signed cvtdq2pd plus a lookup
 * in a two-double readonly table {0.0, 2^32} indexed by (x >> 31). */
static const xdc_ir_node *source_u32_table_double(const xdc_ir_graph *g, const xxdecompiler_source_function *f, const xdc_ir_node *add, bool *unresolved)
{
    for (unsigned side = 0; side < 2; side++) {
        const xdc_ir_node *conv = source_unwrap_copy(g, source_conversion_input(g, add, 1 + side));
        const xdc_ir_node *load = source_unwrap_copy(g, source_conversion_input(g, add, 1 + (1 - side)));
        if (conv->op != XDC_IR_FP_I_TO_F || conv->type.bits != 64) continue;
        const xdc_ir_node *src = source_unwrap_u32(g, source_conversion_input(g, conv, 1));
        if (src->type.kind != XDC_IR_INTEGER || src->type.bits != 32 || src->type.is_signed) continue;
        if (load->op != XDC_IR_LOAD || load->type.bits != 64 || (load->effects & XDC_IR_EFFECT_VOLATILE)) continue;
        const xdc_ir_node *addr = source_unwrap_copy(g, source_conversion_input(g, load, 1));
        if (addr->op == XDC_IR_ZEXT) addr = source_unwrap_copy(g, source_conversion_input(g, addr, 0));
        if (addr->op != XDC_IR_ADD || addr->input_count != 2) continue;
        for (unsigned c_side = 0; c_side < 2; c_side++) {
            const xdc_ir_node *c = source_unwrap_copy(g, source_conversion_input(g, addr, c_side));
            const xdc_ir_node *scaled = source_unwrap_copy(g, source_conversion_input(g, addr, 1 - c_side));
            if (!xdc_pc_bits_constant(c->facts)) continue;
            const xdc_ir_node *idx = NULL;
            if (scaled->op == XDC_IR_MUL && scaled->input_count == 2) {
                for (unsigned m = 0; m < 2; m++) {
                    const xdc_ir_node *k = source_unwrap_copy(g, source_conversion_input(g, scaled, m));
                    if (xdc_pc_bits_constant(k->facts) && k->facts.value == 8) {
                        idx = source_unwrap_copy(g, source_conversion_input(g, scaled, 1 - m));
                        break;
                    }
                }
            } else if (scaled->op == XDC_IR_SHL && scaled->input_count == 2) {
                const xdc_ir_node *k = source_unwrap_copy(g, source_conversion_input(g, scaled, 1));
                if (xdc_pc_bits_constant(k->facts) && k->facts.value == 3) idx = source_unwrap_copy(g, source_conversion_input(g, scaled, 0));
            }
            if (!idx) continue;
            for (unsigned step = 0; step < 8; step++) {
                idx = source_unwrap_copy(g, idx);
                if (idx->op == XDC_IR_ZEXT || (idx->op == XDC_IR_SEXT && source_conversion_input(g, idx, 0)->type.bits >= 32)) {
                    idx = source_conversion_input(g, idx, 0);
                    continue;
                }
                if (idx->op == XDC_IR_AND && idx->input_count == 2) {
                    const xdc_ir_node *k = source_unwrap_copy(g, source_conversion_input(g, idx, 1));
                    if (xdc_pc_bits_constant(k->facts) && k->facts.value == 1) {
                        idx = source_conversion_input(g, idx, 0);
                        continue;
                    }
                }
                break;
            }
            if (idx->op != XDC_IR_LSHR || idx->type.bits != 32 || idx->input_count != 2) continue;
            const xdc_ir_node *shift = source_unwrap_copy(g, source_conversion_input(g, idx, 1));
            if (!xdc_pc_bits_constant(shift->facts) || shift->facts.value != 31) continue;
            if (!source_same_u32_source(g, source_conversion_input(g, idx, 0), src)) continue;
            uint64_t low, high;
            if (c->facts.value <= UINT64_MAX - 15 && source_readonly_u64(f, c->facts.value, &low) && low == 0 &&
                source_readonly_u64(f, c->facts.value + 8, &high) && high == UINT64_C(0x41f0000000000000)) return src;
            /* The indexed load would otherwise print a numeric address
             * into the old image, even for an incomplete table. */
            *unresolved = true;
        }
    }
    return NULL;
}
static bool source_unsigned_double(xdc_ir_graph *g, const xxdecompiler_source_function *f, const xdc_stack_proof *stack, unsigned *unsigned_pairs, bool *unresolved)
{
    bool changed = false;
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_FP_ADD || n->type.bits != 64 || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_ir_node *wide = source_conversion_half(g, source_conversion_input(g, n, 1), true);
        if (!wide || wide != source_conversion_half(g, source_conversion_input(g, n, 2), false)) wide = source_u32_table_double(g, f, n, unresolved);
        if (*unresolved) return false;
        if (!wide) continue;
        const xdc_ir_id id = (xdc_ir_id)(wide - g->nodes);
        n->op = XDC_IR_FP_U_TO_F;
        n->inputs[1] = id;
        n->input_count = 2;
        changed = true;
        /* On i386 MOVSD carries the integer's bits out of a stack slot. */
        if (unsigned_pairs && wide->op == XDC_IR_LOAD && stack->accesses[id].indexed && stack->accesses[id].object_size == 8) {
            const uint64_t at = stack->accesses[id].object_offset;
            if (at >= 4 && at <= 60 && !(at & 3)) *unsigned_pairs |= 1u << (at / 4 - 1);
        }
    }
    return !changed || xdc_ir_refresh(g);
}
/* The compiler may forward a qword using two PUSH instructions, or two
 * qwords at once using a vector copy. Check every byte's incoming origin
 * before grouping two words as one parameter. */
static unsigned source_x86_forwarded_pair(const xdc_ir_graph *g, const xdc_x86_callee_contract *own, xdc_memory *memory, xdc_ir_id arg)
{
    xdc_memory_proof proof;
    if (g->nodes[arg].op != XDC_IR_LOAD || g->nodes[arg].type.bits != 64 || !xdc_memory_load(memory, arg, &proof)) return 0;
    uint64_t start = 0;
    unsigned k = 0;
    for (; k < 8; k++) {
        const xdc_ir_id from = proof.bytes[k].source;
        xdc_memory_address address;
        if (from >= g->node_count || g->nodes[from].op != XDC_IR_LOAD || !xdc_memory_resolve_address(memory, g->nodes[from].inputs[1], &address) ||
            address.kind != XDC_MEMORY_STACK_RELATIVE) break;
        const uint64_t at = address.offset + proof.bytes[k].byte_offset;
        if (!k) start = at;
        if (at != start + k) break;
    }
    if (k != 8 || start < 4 || start > 60 || start % 4 || start / 4 >= own->stack_slots) return 0;
    return 1u << (start / 4 - 1);
}

/* GCC -O0 copies an incoming double to its frame in dwords, loads it
 * with FLD and stores the extended value. Check that the copied words
 * are adjacent incoming slots, in order, before grouping them. */
static unsigned source_x86_extended_inputs(const xdc_ir_graph *g, const xdc_x86_callee_contract *own)
{
    xdc_memory memory = {0};
    unsigned pairs = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        /* A caller forwarding a known double may only ever load the
         * two halves with PUSH, with no floating instruction of its own. */
        if (n->op == XDC_IR_CALL && n->block != XDC_IR_NONE && g->blocks[n->block].reachable) {
            for (unsigned j = 1; j < n->input_count; j++) {
                const xdc_ir_node *arg = source_conversion_input(g, n, j);
                if (arg->op != XDC_IR_BITCAST || arg->type.kind != XDC_IR_FLOAT || arg->type.bits != 64) continue;
                if (!memory.graph && !xdc_memory_init(&memory, g, NULL, 0, 0)) break;
                const unsigned bit = source_x86_forwarded_pair(g, own, &memory, xdc_ir_resolve(g, arg->inputs[0]));
                if (!((own->wide_slots | own->wide_slots << 1 | own->wide_slots >> 1 | pairs << 1 | pairs >> 1) & bit)) pairs |= bit;
            }
            continue;
        }
        if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_ir_node *wide = source_conversion_input(g, n, 2);
        if (wide->op != XDC_IR_FP_F_TO_F || wide->type.bits != 80) continue;
        const xdc_ir_node *number = source_conversion_input(g, wide, 1);
        if (number->op != XDC_IR_BITCAST || number->type.bits != 64) continue;
        const xdc_ir_id arg = xdc_ir_resolve(g, number->inputs[0]);
        if (g->nodes[arg].op != XDC_IR_LOAD) continue;
        if (!memory.graph && !xdc_memory_init(&memory, g, NULL, 0, 0)) break;
        xdc_memory_proof proof;
        if (!xdc_memory_load(&memory, arg, &proof) || proof.forwarded_value == XDC_IR_NONE || proof.forwarded_bit_offset) continue;
        const xdc_ir_node *pair = g->nodes + xdc_ir_resolve(g, proof.forwarded_value);
        if (pair->op != XDC_IR_INSERT || pair->type.bits != 64 || pair->immediate != 32) continue;
        const xdc_ir_node *lo = source_conversion_input(g, pair, 0), *hi = source_conversion_input(g, pair, 1);
        if (lo->op != XDC_IR_ZEXT || hi->op != XDC_IR_LOAD || hi->type.bits != 32) continue;
        lo = source_conversion_input(g, lo, 0);
        xdc_memory_address a, b;
        if (lo->op != XDC_IR_LOAD || lo->type.bits != 32 || !xdc_memory_resolve_address(&memory, lo->inputs[1], &a) ||
            !xdc_memory_resolve_address(&memory, hi->inputs[1], &b) || a.kind != XDC_MEMORY_STACK_RELATIVE || b.kind != a.kind || a.base != b.base ||
            a.offset < 4 || a.offset > 60 || a.offset % 4 || a.offset / 4 >= own->stack_slots || b.offset != a.offset + 4) continue;
        const unsigned bit = 1u << (a.offset / 4 - 1);
        if (!((own->wide_slots | own->wide_slots << 1 | own->wide_slots >> 1 | pairs << 1 | pairs >> 1) & bit)) pairs |= bit;
    }
    xdc_memory_free(&memory);
    return pairs;
}
/* A switch base subtracted in two halves by ADD lo,-K; ADC hi,-1
 * is one qword when both inputs come from adjacent argument slots.
 * Follow a home copy only through an exact whole-word forward. */
static bool source_x86_switch_word(const xdc_ir_graph *g, xdc_memory *memory, const xdc_ir_node *word, uint64_t *at)
{
    for (unsigned depth = 0; depth < 8 && word->op == XDC_IR_LOAD && word->type.bits == 32; depth++) {
        xdc_memory_address address;
        xdc_memory_proof proof;
        if (!xdc_memory_resolve_address(memory, word->inputs[1], &address) || address.kind != XDC_MEMORY_STACK_RELATIVE) return false;
        if (address.offset >= 4 && address.offset <= 64 && !(address.offset & 3)) {
            *at = address.offset;
            return true;
        }
        if (!xdc_memory_load(memory, (xdc_ir_id)(word - g->nodes), &proof) || proof.forwarded_value == XDC_IR_NONE || proof.forwarded_bit_offset) return false;
        word = g->nodes + xdc_ir_resolve(g, proof.forwarded_value);
    }
    return false;
}
static unsigned source_x86_switch_pairs(const xdc_ir_graph *g, const xdc_x86_callee_contract *own)
{
    bool dispatch = false;
    for (size_t i = 0; i < g->node_count; i++)
        if (g->nodes[i].table_target) {
            dispatch = true;
            break;
        }
    if (!dispatch) return 0;
    xdc_memory memory = {0};
    unsigned pairs = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_ADD || n->type.bits != 32 || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_ir_node *top = source_conversion_input(g, n, 0), *ext = source_conversion_input(g, n, 1);
        if (top->op != XDC_IR_ADD || ext->op != XDC_IR_ZEXT) continue;
        const xdc_ir_node *carry = source_conversion_input(g, ext, 0), *high = source_conversion_input(g, top, 1);
        if (carry->op != XDC_IR_ADD_CARRY || !xdc_pc_bits_constant(high->facts) || high->facts.value != UINT32_MAX) continue;
        const xdc_ir_node *base = source_conversion_input(g, carry, 1);
        if (!xdc_pc_bits_constant(base->facts) || base->facts.value <= INT32_MAX) continue;
        if (!memory.graph && !xdc_memory_init(&memory, g, NULL, 0, 0)) break;
        uint64_t lo, hi;
        if (!source_x86_switch_word(g, &memory, source_conversion_input(g, carry, 0), &lo) ||
            !source_x86_switch_word(g, &memory, source_conversion_input(g, top, 0), &hi) || hi != lo + 4 || lo / 4 >= own->stack_slots) continue;
        const unsigned bit = 1u << (lo / 4 - 1);
        if (!((own->wide_slots | own->wide_slots << 1 | own->wide_slots >> 1 | pairs << 1 | pairs >> 1) & bit)) pairs |= bit;
    }
    xdc_memory_free(&memory);
    return pairs;
}
/* A table-free switch can leave the last failed equality test in EAX.
 * Its other possible values must each be the value consumed by the
 * corresponding store. Match the register and memory phis edge by edge. */
static bool source_x86_switch_stores(const xdc_ir_graph *g, const xdc_ir_node *result, const xdc_ir_node *memory, size_t bypass)
{
    if (result->input_count < 2 || memory->op != XDC_IR_PHI || memory->block != result->block || memory->input_count != result->input_count) return false;
    const xdc_ir_node *before = source_conversion_input(g, memory, bypass);
    for (size_t i = 0; i < result->input_count; i++) {
        if (i == bypass) continue;
        const xdc_ir_node *store = source_conversion_input(g, memory, i);
        if (store->op != XDC_IR_STORE || source_conversion_input(g, store, 0) != before ||
            !xdc_pc_bits_constant(source_conversion_input(g, store, 1)->facts) || source_conversion_input(g, store, 2) != source_conversion_input(g, result, i))
            return false;
    }
    return true;
}
/* Clang at -O0 spills both words of a qword and compares (lo ^ K) | hi
 * against zero for successive cases. Require adjacent private copies as
 * well as adjacent incoming words. Two unrelated formals compared once
 * in a boolean expression are insufficient evidence. */
static unsigned source_x86_comparison_switch(const xdc_ir_graph *g, const xdc_x86_callee_contract *own, bool *scratch, bool *ambiguous)
{
    if (!own->complete || !own->returns || own->stack_written || own->path_lost || own->calls_away || own->float_bits || own->x87_result) return 0;
    xdc_memory memory = {0};
    unsigned pairs = 0, tests = 0;
    const xdc_ir_node *last = NULL;
    const xdc_ir_block *exit = NULL;
    uint64_t previous = 0;
    for (size_t step = 0, index = 0; step < g->block_count && index < g->block_count; step++) {
        const xdc_ir_block *block = g->blocks + index;
        if (!block->reachable) break;
        if (block->terminator == XDC_IR_RETURN) {
            exit = block;
            break;
        }
        if (block->terminator == XDC_IR_JUMP) {
            index = block->successors[0];
            continue;
        }
        if (block->terminator != XDC_IR_BRANCH) break;
        const xdc_ir_node *test = g->nodes + xdc_ir_resolve(g, block->condition);
        if (test->op != XDC_IR_EQ) break;
        const xdc_ir_node *bits = source_conversion_input(g, test, 0), *zero = source_conversion_input(g, test, 1);
        if (bits->op != XDC_IR_OR || bits->type.bits != 32 || !xdc_pc_bits_constant(zero->facts) || zero->facts.value) break;
        const xdc_ir_node *low = source_conversion_input(g, bits, 0), *hi = source_conversion_input(g, bits, 1);
        if (low->op != XDC_IR_XOR || hi->op != XDC_IR_LOAD) break;
        const xdc_ir_node *lo = source_conversion_input(g, low, 0), *key = source_conversion_input(g, low, 1);
        if (lo->op != XDC_IR_LOAD || !xdc_pc_bits_constant(key->facts) || (tests && key->facts.value <= previous)) break;
        if (!memory.graph && !xdc_memory_init(&memory, g, NULL, 0, 0)) break;
        xdc_memory_address a, b;
        uint64_t x, y;
        if (!xdc_memory_resolve_address(&memory, lo->inputs[1], &a) || !xdc_memory_resolve_address(&memory, hi->inputs[1], &b) ||
            a.kind != XDC_MEMORY_STACK_RELATIVE || b.kind != a.kind || a.base != b.base || !(a.offset & UINT32_C(0x80000000)) || b.offset != a.offset + 4 ||
            !source_x86_switch_word(g, &memory, lo, &x) || !source_x86_switch_word(g, &memory, hi, &y) || y != x + 4 || x / 4 >= own->stack_slots) break;
        const unsigned bit = 1u << (x / 4 - 1);
        if ((pairs && pairs != bit) || ((own->wide_slots | own->wide_slots << 1 | own->wide_slots >> 1 | own->float_slots | own->float_slots >> 1) & bit)) break;
        pairs = bit;
        previous = key->facts.value;
        last = bits;
        tests++;
        index = block->successors[1];
    }
    xdc_memory_free(&memory);
    if (!exit || tests < 3) return 0;
    for (size_t i = 0; i < g->block_count; i++)
        if (g->blocks[i].reachable && g->blocks[i].terminator == XDC_IR_RETURN && g->blocks + i != exit) return 0;
    const xdc_ir_id eax = xdc_ir_resolve(g, exit->output[0]), state = xdc_ir_resolve(g, exit->output[XDC_X64_MEMORY]);
    if (eax >= g->node_count || state >= g->node_count || own->result_bits != 32) return pairs;
    const xdc_ir_node *result = g->nodes + eax;
    if (result->op != XDC_IR_PHI || result->type.bits != 32) return pairs;
    for (size_t i = 0; i < result->input_count; i++) {
        if (source_conversion_input(g, result, i) != last) continue;
        *scratch = source_x86_switch_stores(g, result, g->nodes + state, i);
        *ambiguous = !*scratch;
        break;
    }
    return pairs;
}
static unsigned source_x86_division_pairs(const xdc_ir_graph *g, const xdc_x86_callee_contract *own, unsigned *unsigned_pairs)
{
    xdc_memory memory = {0};
    unsigned pairs = 0;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_SDIV && n->op != XDC_IR_UDIV) || n->type.bits != 64 || n->input_count != 2) continue;
        if (!memory.graph && !xdc_memory_init(&memory, g, NULL, 0, 0)) break;
        for (unsigned j = 0; j < 2; j++) {
            const xdc_ir_id arg = xdc_ir_resolve(g, n->inputs[j]);
            const unsigned bit = source_x86_forwarded_pair(g, own, &memory, arg);
            if (!bit) continue;
            if ((own->float_slots | own->float_slots >> 1 | pairs << 1 | pairs >> 1) & bit) continue;
            pairs |= bit;
            if (n->op == XDC_IR_UDIV) *unsigned_pairs |= bit;
        }
    }
    xdc_memory_free(&memory);
    return pairs;
}
static const xdc_ir_node *division_input(const xdc_ir_graph *g, const xdc_ir_node *n, unsigned i)
{
    return g->nodes + xdc_ir_resolve(g, n->inputs[i]);
}
static bool division_high(const xdc_ir_graph *g, const xdc_ir_node *hi, const xdc_ir_node *wide)
{
    if (wide->type.bits != 64 || hi->type.bits != 32 || (hi->op != XDC_IR_TRUNC && (hi->op != XDC_IR_EXTRACT || hi->immediate))) return false;
    const xdc_ir_node *shift = division_input(g, hi, 0);
    if (shift->op != XDC_IR_LSHR || division_input(g, shift, 0) != wide) return false;
    const xdc_ir_node *amount = division_input(g, shift, 1);
    return amount->op == XDC_IR_CONSTANT && amount->immediate == 32;
}
/* LLVM sometimes reloads the upper word of the divisor after the call.
 * The helper has no memory effects. Only stores below the return address
 * may separate the two reads of the same incoming word. */
static bool division_reload(const xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_ir_node *prior, const xdc_ir_node *later)
{
    if (prior == later) return true;
    if (prior->op != XDC_IR_LOAD || later->op != XDC_IR_LOAD || prior->type.bits != 32 || later->type.bits != 32 || !stack->accesses) return false;
    xdc_memory memory = {0};
    xdc_memory_address a, b;
    bool same = xdc_memory_init(&memory, g, NULL, 0, 0) && xdc_memory_resolve_address(&memory, prior->inputs[1], &a) &&
                xdc_memory_resolve_address(&memory, later->inputs[1], &b) && a.kind == XDC_MEMORY_STACK_RELATIVE && b.kind == a.kind &&
                a.base == b.base && a.offset == b.offset && a.offset >= 4 && a.offset <= 64;
    xdc_memory_free(&memory);
    if (!same) return false;
    const xdc_ir_node *state = division_input(g, later, 0);
    for (unsigned i = 0; i < 32; i++) {
        if (state == division_input(g, prior, 0)) return true;
        if (state->op != XDC_IR_STORE || !stack->accesses[state - g->nodes].allocated) break;
        state = division_input(g, state, 0);
    }
    return false;
}
/* Verify the byte-join order of two PUSHed words. */
static bool division_words(const xdc_ir_graph *g, const xdc_ir_node *wide, const xdc_ir_node *low, const xdc_ir_node *high)
{
    if (wide->op != XDC_IR_BYTE_JOIN || wide->input_count != 8 || low->type.bits != 32 || high->type.bits != 32) return false;
    for (unsigned k = 0; k < 8; k++)
        if (division_input(g, wide, k) != (k < 4 ? low : high) || ((wide->immediate >> (3 * k)) & 7) != (k & 3)) return false;
    return true;
}
static bool division_product(const xdc_ir_graph *g, const xdc_ir_node *part, xdc_ir_op extension, const xdc_ir_node **x, const xdc_ir_node **y)
{
    if (part->op != XDC_IR_TRUNC || part->type.bits != 32) return false;
    const xdc_ir_node *product = division_input(g, part, 0);
    if (product->op != XDC_IR_MUL || product->type.bits != 64) return false;
    const xdc_ir_node *a = division_input(g, product, 0), *b = division_input(g, product, 1);
    if (a->op != extension || b->op != extension) return false;
    *x = division_input(g, a, 0);
    *y = division_input(g, b, 0);
    return (*x)->type.bits == 32 && (*y)->type.bits == 32;
}
/* Clang may call just __divdi3 and reconstruct a % b as a - q*b.
 * Check both cross products, both carries and every input before reusing
 * the wide remainder already built by the helper. */
static bool division_sum(const xdc_ir_graph *g, const xdc_stack_proof *stack, xdc_ir_node *join, const xdc_ir_node *low, const xdc_ir_node *high)
{
    if (low->op != XDC_IR_ADD || high->op != XDC_IR_ADD) return false;
    const xdc_ir_node *upper = division_input(g, high, 0), *carry = division_input(g, high, 1);
    const xdc_ir_node *r0 = division_input(g, low, 0), *q0 = division_input(g, low, 1);
    if (upper->op != XDC_IR_ADD || carry->op != XDC_IR_ZEXT || r0->op != XDC_IR_SUB || q0->op != XDC_IR_TRUNC) return false;
    carry = division_input(g, carry, 0);
    if (carry->op != XDC_IR_ADD_CARRY || division_input(g, carry, 0) != r0 || division_input(g, carry, 1) != q0) return false;
    const xdc_ir_node *r1 = division_input(g, upper, 0), *q1 = division_input(g, upper, 1), *q = division_input(g, q0, 0);
    if (r1->op != XDC_IR_SUB || (q->op != XDC_IR_SDIV && q->op != XDC_IR_UDIV) || !division_high(g, q1, q)) return false;
    const xdc_ir_node *sub = division_input(g, r1, 0), *borrow = division_input(g, r1, 1);
    const xdc_ir_node *a0 = division_input(g, r0, 0), *p0 = division_input(g, r0, 1);
    if (sub->op != XDC_IR_SUB || borrow->op != XDC_IR_ZEXT) return false;
    borrow = division_input(g, borrow, 0);
    if (borrow->op != XDC_IR_SUB_BORROW || division_input(g, borrow, 0) != a0 || division_input(g, borrow, 1) != p0) return false;
    const xdc_ir_node *p1 = division_input(g, sub, 1), *a = division_input(g, q, 0), *b = division_input(g, q, 1);
    if (!division_words(g, a, a0, division_input(g, sub, 0)) || p1->op != XDC_IR_ADD) return false;
    const xdc_ir_node *partial = division_input(g, p1, 1), *x, *y, *b0, *b1;
    if (partial->op != XDC_IR_ADD || !division_product(g, p0, XDC_IR_ZEXT, &x, &b0) || x != q0 ||
        !division_high(g, division_input(g, partial, 0), division_input(g, p0, 0)) ||
        !division_product(g, division_input(g, p1, 0), XDC_IR_SEXT, &x, &y) || x != b0 || y != q1 ||
        !division_product(g, division_input(g, partial, 1), XDC_IR_SEXT, &b1, &y) || y != q0 || b->op != XDC_IR_BYTE_JOIN || b->input_count != 8 ||
        !division_words(g, b, b0, division_input(g, b, 4)) || !division_reload(g, stack, division_input(g, b, 4), b1)) return false;
    const size_t index = (size_t)(q - g->nodes);
    if (index + 2 >= g->node_count || q[1].op != XDC_IR_MUL || q[2].op != XDC_IR_SUB || q[1].block != q->block || q[2].block != q->block ||
        division_input(g, q + 1, 0) != q || division_input(g, q + 1, 1) != b || division_input(g, q + 2, 0) != a || division_input(g, q + 2, 1) != q + 1) return false;
    join->op = XDC_IR_ADD;
    join->immediate = 0;
    join->inputs[0] = (xdc_ir_id)index;
    join->inputs[1] = (xdc_ir_id)index + 2;
    return true;
}
static bool source_x86_division_results(xdc_ir_graph *g, const xdc_stack_proof *stack)
{
    bool changed = false;
    for (size_t b = 0; b < g->block_count; b++) {
        xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_RETURN || block->result == XDC_IR_NONE) continue;
        xdc_ir_node *join = g->nodes + block->result;
        if (join->op != XDC_IR_INSERT || join->type.bits != 64 || join->immediate != 32) continue;
        const xdc_ir_node *lo = division_input(g, join, 0), *hi = division_input(g, join, 1);
        if (lo->op != XDC_IR_ZEXT || hi->type.bits != 32) continue;
        lo = division_input(g, lo, 0);
        if (lo->type.bits != 32) continue;
        if (lo->op == XDC_IR_TRUNC && division_high(g, hi, division_input(g, lo, 0))) {
            const xdc_ir_node *whole = division_input(g, lo, 0);
            if (whole->op == XDC_IR_SDIV || whole->op == XDC_IR_UDIV || whole->op == XDC_IR_SUB) {
                block->result = (xdc_ir_id)(whole - g->nodes);
                changed = true;
            }
        } else if (division_sum(g, stack, join, lo, hi)) changed = true;
    }
    return !changed || xdc_ir_refresh(g);
}
/* Known private register arguments are placed first, in this order. */
static const char *source_x86_leading(const xxdecompiler_source_parameter *p, size_t count)
{
    size_t i = 0;
    const bool esi = i < count && p[i].register_index == SOURCE_X86_ESI;
    if (esi) i++;
    const bool edi = i < count && p[i].register_index == 7;
    if (edi) i++;
    const bool ebx = i < count && p[i].register_index == 3;
    if (esi && edi) return ebx ? "ESI, EDI, EBX" : "ESI, EDI";
    if (esi) return ebx ? "ESI, EBX" : "ESI";
    if (edi) return ebx ? "EDI, EBX" : "EDI";
    return ebx ? "EBX" : NULL;
}
/* NE imports are usually Pascal. Callee cleanup with the first of
 * several parameters at SP instead indicates a stdcall declaration. */
static const char *source_ne_convention(const xxdecompiler_source_callee *c)
{
    if (!c->parameter_count) return NULL;
    if (!c->stack_pop) return "__cdecl";
    return c->parameter_count > 1 && c->parameters[0].register_index == XXDECOMPILER_SOURCE_X64_STACK0 ? "__stdcall" : "__pascal";
}
static const char *source_convention(xxdecompiler_source_abi abi, const xxdecompiler_source_parameter *parameters, size_t count, uint32_t stack_pop, bool xmm_result)
{
    const char *leading = source_x86_leading(parameters, count);
    if (leading && strcmp(leading, "ESI") && abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC) return NULL;
    bool registers = false, xmm = xmm_result;
    for (size_t i = 0; i < count; i++) {
        if (parameters[i].register_index < 16 && (i || parameters[i].register_index != SOURCE_X86_ESI)) registers = true;
        if (parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_XMM0 && parameters[i].register_index <= XXDECOMPILER_SOURCE_X64_XMM15) xmm = true;
    }
    if (registers && abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) return "__watcall";
    for (size_t i = 0; registers && i < count; i++)
        if (parameters[i].register_index == 3) return "__watcall"; /* No other convention passes anything in EBX. */
    if (count && parameters[0].register_index != SOURCE_X86_ESI && abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !xmm && !stack_pop) return "__cdecl";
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
    const uint16_t *structure16_bytes;
} source_stack_formals;
static void source_signature_error(const xxdecompiler_source_function *f, const xdc_ir_graph *graph, const xdc_signature *signature, xxdecompiler_result *r)
{
    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", signature->error ? signature->error : "scalar ABI demand proof");
    if (signature->failed_value < graph->node_count && graph->nodes[signature->failed_value].origin.address >= f->address &&
        graph->nodes[signature->failed_value].origin.address - f->address < f->code_size) {
        r->detail.has_instruction = true;
        r->detail.instruction_address = graph->nodes[signature->failed_value].origin.address;
        r->byte_offset = (uint32_t)(r->detail.instruction_address - f->address);
    }
    if (signature->failed_register != UINT32_MAX) {
        r->detail.has_input = true;
        r->detail.input_register = signature->failed_register;
        r->detail.required_bits = signature->required_bits;
        r->detail.missing_bits = signature->required_bits;
    }
}
static xxdecompiler_status source_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                            const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals);
/* The scalar types an x86-32 function needs when its caller supplies no type
 * graph. Every x86-32 argument is a stack slot and a stack formal is bound by
 * its type's identity, so without a graph no function that takes an argument
 * could be bound at all. The names are the DISPLAY spellings. */
static xxdecompiler_type_graph *source_default_types(unsigned word, bool extended, bool pointers, const xdc_x86_arguments16 *arguments16)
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
    if (ok && word == 8 && extended) {
        xxdecompiler_type_scalar scalar = {XXDECOMPILER_TYPE_NODE_FLOAT, 80, false, 16, 16, XXDECOMPILER_FLOAT_X87_80};
        ok = xxdecompiler_types_add_scalar(graph, "float10", scalar) != XXDECOMPILER_TYPE_REF_NONE;
    }
    /* Stack parameters are local objects with a graph type. Preserve the
     * type of an explicit pointer instead of retrying signature inference. */
    if (pointers) {
        for (size_t i = 0; ok && i < sizeof(integers) / sizeof(integers[0]); ++i)
            ok = xxdecompiler_types_add_pointer(graph, NULL, xxdecompiler_types_find(graph, integers[i].name)) != XXDECOMPILER_TYPE_REF_NONE;
        if (ok) ok = xxdecompiler_types_add_pointer(graph, NULL, xxdecompiler_types_add_void(graph, NULL)) != XXDECOMPILER_TYPE_REF_NONE;
    }
    for (unsigned i = 0; ok && i < arguments16->count; i++) {
        const unsigned structure16_bytes = arguments16->bytes[i];
        if (!structure16_bytes) continue;
        unsigned j = 0;
        while (j < i && arguments16->bytes[j] != structure16_bytes) j++;
        if (j < i) continue;
        char name[32];
        snprintf(name, sizeof(name), "xdc_arg_%u", structure16_bytes);
        xxdecompiler_type_ref bytes = xxdecompiler_types_add_array(graph, NULL, xxdecompiler_types_find(graph, "uint1"), structure16_bytes);
        xxdecompiler_type_ref record = xxdecompiler_types_declare_record(graph, XXDECOMPILER_TYPE_NODE_STRUCT, name);
        const xxdecompiler_type_field field = {"bytes", bytes, 0};
        ok = bytes && record && xxdecompiler_types_define_record(graph, record, &field, 1, (xxdecompiler_type_record_layout){0});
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
 * is the compiler's, not the program's, and is left out. The guard is read
 * through the thread segment: fs:0x28 on Linux x64 and gs:0x14 on Linux x86. */
typedef struct source_guard_check {
    size_t start, compared; /* MOV r,[guard]; SUB r,[slot] (GCC), or SUB r,[guard] / CMP r,[slot] with the slot */
    size_t jump, branch;    /* perhaps one more instruction, JNE failed: */
    size_t call;
    unsigned slot_base;
    uint64_t slot, guard, failed;
} source_guard_check;
static bool source_guard_thread(const xdc_x86_image *image, const cdisasm_opcode *o)
{
    return o->type == CDISASM_OPERAND_MEMORY && o->segment_reg && !o->base_reg && !o->index_reg &&
           (o->imm == (image->mode == 64 ? 0x28 : 0x14)) &&
           ((image->mode == 64 && o->segment_reg == CDISASM_X86_REG_FS && o->size == 8) ||
            (image->mode == 32 && o->segment_reg == CDISASM_X86_REG_GS && o->size == 4));
}
static void source_guard_address(const xdc_x86_image *image, const cdisasm_instruction *d, const cdisasm_opcode *o, uint64_t *guard)
{
    if (source_guard_thread(image, o)) { *guard = o->imm; return; }
    const bool rip = o->base_reg == CDISASM_X86_REG_RIP;
    *guard = o->imm + (rip ? d->address + d->opcode_size : 0);
    if (image->mode == 32) *guard = (uint32_t)*guard;
}
static bool source_frame_slot(const cdisasm_opcode *o)
{
    return o->type == CDISASM_OPERAND_MEMORY && !o->index_reg &&
           (o->base_reg == CDISASM_X86_REG_ESP || o->base_reg == CDISASM_X86_REG_RSP || o->base_reg == CDISASM_X86_REG_EBP || o->base_reg == CDISASM_X86_REG_RBP);
}
static bool source_guard_memory(const xdc_x86_image *image, const cdisasm_opcode *o)
{
    return o->type == CDISASM_OPERAND_MEMORY && !o->index_reg && (source_frame_slot(o) || source_guard_thread(image, o));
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
    if (block < 0 || (uint64_t)block + 5 > image->size) return false;
    cdisasm_instruction cmp, load, between, failed_ins;
    size_t call_at = (size_t)block;
    /* Clang may put one instruction (MOV r,r/reg, XOR) before the check call. */
    if (c[call_at] != 0xe8) {
        const uint32_t first = xdc_x86_decode_at(image, image->address + call_at, &failed_ins);
        if (first && first == 2 && (failed_ins.name_id == CDISASM_X86_NAME_MOV || failed_ins.name_id == CDISASM_X86_NAME_XOR) &&
            (size_t)block + first + 5 <= image->size && c[block + first] == 0xe8)
            call_at = (size_t)block + first;
        else return false;
    }
    const size_t jump = at;
    /* The scheduler may put an instruction that leaves the flags alone here. */
    for (size_t gap = 0; gap <= 8 && gap < jump; gap++) {
        if (gap && (xdc_x86_decode_at(image, image->address + jump - gap, &between) != gap ||
                    (between.name_id != CDISASM_X86_NAME_MOV && between.name_id != CDISASM_X86_NAME_LEA && between.name_id != CDISASM_X86_NAME_BSWAP && between.name_id != CDISASM_X86_NAME_NOT &&
                     between.name_id != CDISASM_X86_NAME_MOVZX && between.name_id != CDISASM_X86_NAME_MOVSX && between.name_id != CDISASM_X86_NAME_MOVSXD)))
            continue;
        const size_t end = jump - gap;
        for (size_t n = 1; n <= 9 && n <= end; n++) {
            /* The compare of a register with a frame slot or the guard. */
            if (xdc_x86_decode_at(image, image->address + end - n, &cmp) != n || (cmp.name_id != CDISASM_X86_NAME_CMP && cmp.name_id != CDISASM_X86_NAME_SUB) || cmp.operand_count != 2 ||
                cmp.opcode[0].type != CDISASM_OPERAND_REGISTER || !source_guard_memory(image, cmp.opcode + 1))
                continue;
            const bool cmp_guard = source_guard_thread(image, cmp.opcode + 1);
            const bool cmp_slot = source_frame_slot(cmp.opcode + 1);
            if (cmp_guard && cmp.name_id != CDISASM_X86_NAME_SUB) continue;
            /* The load into the compared register that sets one side against the other:
             * GCC loads the guard and subtracts the slot: MOV r,[guard]; SUB r,[slot].
             * Clang loads the slot earlier and compares it with the guard: CMP r,[guard]. */
            for (size_t m = 1; m <= 9 && m + n <= end; m++) {
                if (xdc_x86_decode_at(image, image->address + end - n - m, &load) != m || load.name_id != CDISASM_X86_NAME_MOV || load.operand_count != 2 ||
                    load.opcode[0].type != CDISASM_OPERAND_REGISTER || load.opcode[0].reg != cmp.opcode[0].reg || !source_guard_memory(image, load.opcode + 1))
                    continue;
                const bool load_guard = source_guard_thread(image, load.opcode + 1);
                const bool load_slot = source_frame_slot(load.opcode + 1);
                if (cmp_guard == load_guard || cmp_slot == load_slot) continue;
                const cdisasm_opcode *slot = load_slot ? load.opcode + 1 : cmp.opcode + 1;
                const uint8_t *call = c + call_at;
                const uint32_t to = (uint32_t)call[1] | (uint32_t)call[2] << 8 | (uint32_t)call[3] << 16 | (uint32_t)call[4] << 24;
                out->failed = image->address + (uint64_t)call_at + 5 + (uint64_t)(int64_t)(int32_t)to;
                out->start = end - n - m;
                out->compared = end;
                out->jump = jump;
                out->branch = jump + size;
                out->call = (size_t)call_at;
                out->slot_base = (unsigned)slot->base_reg;
                out->slot = (uint64_t)slot->imm;
                source_guard_address(image, load_guard ? &load : &cmp, load_guard ? load.opcode + 1 : cmp.opcode + 1, &out->guard);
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
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, false, .cache = f->code_cache};
    const size_t entry = (size_t)(f->address - f->image_address);
    source_guard_check check;
    cdisasm_instruction d, next;
    uint64_t failed = 0, at = f->address;
    size_t store = 0, store_size = 0;
    *memory = true;
    if (source_eax_free(f)) {
        uint64_t variable, check;
        if (xdc_x86_cookie(&image, f->address, &variable, &check)) {
            uint8_t *plain = source_without_cookie_jumps(f, &image, memory);
            if (plain || !*memory) return plain;
            *memory = true;
        }
    }
    *memory = true;
    for (size_t i = entry; !store_size && i < entry + f->code_size; i++) {
        if (!source_guard_check_at(&image, i, &check)) continue;
        at = f->address;
        for (unsigned steps = 0; steps < 48 && !store_size; steps++) {
            uint32_t n = xdc_x86_decode_at(&image, at, &d);
            if (!n || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_JMP) break;
            at += n;
            /* MOV EAX,[address] has a form of its own. */
            const uint8_t *bytes = f->image_code + (size_t)(d.address - f->image_address);
            const uint8_t *op = bytes;
            while (op < bytes + n && (*op == 0x64 || *op == 0x65 || *op == 0x66 || *op == 0x67 || *op == 0x26 || *op == 0x2e || *op == 0x36 || *op == 0x3e)) op++;
            const bool absolute = image.mode == 32 && (size_t)(bytes + n - op) == 5 && *op == 0xa1;
            if (d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER ||
                (!absolute && (d.opcode[1].type != CDISASM_OPERAND_MEMORY || d.opcode[1].index_reg)))
                continue;
            if (!absolute && source_frame_slot(d.opcode + 1)) continue;
            uint64_t guard, after = at;
            if (absolute) {
                const uint8_t *a = op;
                guard = (uint32_t)a[1] | (uint32_t)a[2] << 8 | (uint32_t)a[3] << 16 | (uint32_t)a[4] << 24;
            }
            else if (source_guard_thread(&image, d.opcode + 1)) guard = d.opcode[1].imm;
            else if (image.mode == 32 && d.opcode[1].segment_reg == CDISASM_X86_REG_GS && !d.opcode[1].base_reg && !d.opcode[1].index_reg) guard = d.opcode[1].imm;
            else {
                if (d.opcode[1].base_reg && d.opcode[1].base_reg != CDISASM_X86_REG_RIP) continue;
                source_guard_address(&image, &d, d.opcode + 1, &guard);
            }
            if (guard != check.guard) continue;
            for (unsigned k = 0; k < 8; k++) {
                n = xdc_x86_decode_at(&image, after, &next);
                if (!n) break;
                if (next.name_id == CDISASM_X86_NAME_MOV && next.operand_count == 2 && source_frame_slot(next.opcode) && next.opcode[1].type == CDISASM_OPERAND_REGISTER &&
                    next.opcode[1].reg == d.opcode[0].reg && (unsigned)next.opcode[0].base_reg == check.slot_base && next.opcode[0].imm == check.slot) {
                    store = (size_t)(after - f->image_address);
                    store_size = n;
                    failed = check.failed;
                    break;
                }
                if (next.name_id == CDISASM_X86_NAME_CALL || next.name_id == CDISASM_X86_NAME_RET) break;
                if (next.operand_count && next.opcode[0].type == CDISASM_OPERAND_REGISTER && next.opcode[0].reg == d.opcode[0].reg &&
                    (next.opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE))
                    break;
                after += n;
            }
        }
    }
    if (!store_size) {
        return NULL;
    }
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
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, .cache = f->code_cache};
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
        const unsigned word = risc ? xdc_risc_bits(f->family, f->mode) / 8 : a64 ? 8 : arm32_c ? 4 : f->mode == XXDECOMPILER_X86_16 ? 2 : f->mode == XXDECOMPILER_X86_32 ? 4 : 8;
        bool pointers = false;
        for (size_t i = 0; f->parameters && i < f->parameter_count; ++i)
            if (f->parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_STACK0 && f->parameters[i].type.is_pointer) pointers = true;
        xdc_x86_arguments16 arguments16 = {0};
#if XXDECOMPILER_ENABLE_X86
        /* Reserve the distinct records proved by the callers, before the
         * type graph becomes immutable. No original field names are known. */
        if (word == 2 && f->infer_signature && f->msvc_c && f->image_code && !f->variadic) {
            const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 16, .segment = f->segment_base, .cache = f->code_cache};
            (void)xdc_x86_arguments16_infer(&image, f->address, &arguments16);
        }
#endif
        xxdecompiler_type_graph *graph = source_default_types(word, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, pointers, &arguments16);
        if (!graph) {
            memset(r, 0, sizeof(*r));
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "scalar type graph");
        }
        xxdecompiler_source_function typed = *f;
        typed.types = graph;
        xxdecompiler_source_global globals[64];
        if (f->msvc_c && f->tls_literals && f->tls_literal_count <= 64 && !f->global_count) {
            typed.globals = globals;
            for (size_t i = 0; i < f->tls_literal_count; ++i) {
                const xxdecompiler_tls_literal *tls = f->tls_literals + i;
                size_t k = 0;
                while (k < typed.global_count && globals[k].address != tls->object) ++k;
                if (k == typed.global_count) {
                    const char *integer = tls->bytes == 1 ? "int1" : tls->bytes == 2 ? "int2" : tls->bytes == 8 ? "int8" : "int4";
                    globals[typed.global_count++] = (xxdecompiler_source_global){tls->object, xxdecompiler_types_find(graph, integer), tls->name, false};
                }
            }
        }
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
    const bool x86_words = f && !f->machine && f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_32;
    const unsigned last_word = x86_words ? XXDECOMPILER_SOURCE_X86_STACK31 : XXDECOMPILER_SOURCE_X64_STACK15;
    source_stack_formals stack_formals = {{0}, 0};
    size_t registers = 0;
    for (size_t i = 0; f && f->parameters && i < f->parameter_count; i++)
        if (f->parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_STACK0 && f->parameters[i].register_index <= last_word) {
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
        /* In a program compiled for __cdecl one function can be __fastcall or regparm all the same. */
        const bool fast = arm32_c || (f->msvc_c && ((f->abi >= XXDECOMPILER_SOURCE_ABI_X86_STDCALL && f->abi <= XXDECOMPILER_SOURCE_ABI_X86_WATCOM) || f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC ||
                                                    f->abi == XXDECOMPILER_SOURCE_ABI_X86_CDECL));
        const bool in_esi = registers == 1 && f->msvc_c && f->parameters[0].register_index == SOURCE_X86_ESI;
        if ((registers && !fast && !in_esi) || registers > 8 || f->infer_signature || f->infer_return_type || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "x86-32 arguments are explicit DISPLAY stack slots");
        for (size_t k = 0; k < stack_formals.count; k++) {
            xdc_type_id t = source_formal_type(stack_formals.items[k], types, slot_bytes * 8);
            const xdc_type_node *n = t != XDC_TYPE_NONE ? xdc_type_get(types, t) : NULL;
            unsigned slot = stack_formals.items[k]->register_index - XXDECOMPILER_SOURCE_X64_STACK0;
            if (!n || !n->sized || !n->size || slot != next_slot || !source_name(stack_formals.items[k]->name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
            next_slot = slot + (unsigned)((n->size + slot_bytes - 1) / slot_bytes);
            if (next_slot > (x86_words ? 32u : 16u)) return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
        }
        xxdecompiler_source_function own = *f;
        /* The register arguments of __fastcall and __vectorcall come first. */
        xxdecompiler_source_parameter leading[8];
        size_t count = 0;
        for (size_t i = 0; registers && i < f->parameter_count; i++)
            if (f->parameters[i].register_index < XXDECOMPILER_SOURCE_X64_STACK0 || f->parameters[i].register_index > last_word)
                leading[count++] = f->parameters[i];
        own.parameters = count ? leading : NULL;
        own.parameter_count = count;
        return source_decompile(&own, options, r, NULL, 0, &stack_formals);
    }
#if XXDECOMPILER_ENABLE_ARM
    if (risc && f->image_code && f->msvc_c) {
        const xdc_risc_target *t = xdc_risc_target_of(f->family, f->mode);
        if (!t || registers > t->arguments || f->infer_signature || f->infer_return_type || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "invalid fixed stack argument layout");
        for (size_t i = 0; i < stack_formals.count; i++) {
            const xxdecompiler_source_parameter *formal = f->parameters + registers + i;
            if (formal->register_index != XXDECOMPILER_SOURCE_X64_STACK0 + i || !source_name(formal->name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
        }
        xxdecompiler_source_function own = *f;
        own.parameter_count = registers;
        return source_decompile(&own, options, r, NULL, 0, &stack_formals);
    }
#endif
    if (a64 && f->image_code && (f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX || f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN)) {
        /* AAPCS64: integer slots at the incoming SP follow X0..X7. */
        if (registers != 8 || f->infer_signature || f->infer_return_type || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "stack parameters require eight leading integer registers");
        for (size_t i = 0; i < f->parameter_count; ++i) {
            unsigned reg = i < 8 ? (unsigned)i : XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)i - 8;
            if (f->parameters[i].register_index != reg || !source_name(f->parameters[i].name))
                return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid stack parameter binding");
        }
        xxdecompiler_source_function own = *f;
        own.parameter_count = registers;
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
/* Under the program's convention first; a body whose value depends on the EAX
 * it was entered with, which it reads before it writes any of it, then as
 * the regparm function it is. */
static xxdecompiler_status source_decompile_convention(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    const xxdecompiler_status status = source_decompile_entry(f, options, r);
    if (status != XXDECOMPILER_UNSUPPORTED || !f || !r || !f->msvc_c || f->msvc_syntax || f->regparm || !f->infer_signature || f->family != XXDECOMPILER_FAMILY_X86 || f->mode != XXDECOMPILER_X86_32 ||
        f->machine || !f->image_code || !r->detail.has_input || r->detail.input_register || !strstr(r->diagnostic, "live-in"))
        return status;
    xxdecompiler_source_function plain = *f;
    plain.regparm = true;
    xxdecompiler_result_free(r);
    return source_decompile_entry(&plain, options, r);
}
/* A walk over the home area through a copy of RSP (MOV R11, RSP; LEA RDX,
 * [R11 + 16]) shows only as an address without an extent. Then the body is
 * taken as one with "...", which has to prove all it did without this. */
static xxdecompiler_status source_decompile_walk(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    const xxdecompiler_status status = source_decompile_convention(f, options, r);
    if (status != XXDECOMPILER_UNSUPPORTED || !f || !f->msvc_c || !f->infer_signature || f->variadic || f->family != XXDECOMPILER_FAMILY_X86 || f->mode != XXDECOMPILER_X86_64 ||
        f->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS || !strstr(r->diagnostic, "mixed incoming-SP address"))
        return status;
    xxdecompiler_source_function walks = *f;
    xxdecompiler_result other;
    walks.variadic = true;
    if (source_decompile_entry(&walks, options, &other) != XXDECOMPILER_OK) {
        xxdecompiler_result_free(&other);
        return status;
    }
    xxdecompiler_result_free(r);
    *r = other;
    return XXDECOMPILER_OK;
}
#if XXDECOMPILER_ENABLE_X86
/* Windows x64 callback wrappers preserve the callback in a volatile
 * register, move each following integer argument one position
 * left and jump to the saved pointer. Require the complete straight-line
 * shuffle so computed jumps and table indexes remain with switch recovery. */
static bool source_callback_tail(const xxdecompiler_source_function *f, xxdecompiler_source_indirect_call *site, xxdecompiler_source_parameter *params)
{
    static const unsigned order[] = {1, 2, 8, 9};
    cdisasm_instruction d;
    size_t at = source_x86_decode(f, 0, &d);
    if (!at || d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER ||
        d.opcode[1].type != CDISASM_OPERAND_REGISTER) return false;
    const bool member = f->cplusplus && d.opcode[1].reg == CDISASM_X86_REG_RDX;
    if (!member && d.opcode[1].reg != CDISASM_X86_REG_RCX) return false;
    const unsigned target = d.opcode[0].reg;
    if (target != CDISASM_X86_REG_RAX && target != CDISASM_X86_REG_R10 && target != CDISASM_X86_REG_R11) return false;
    if (member) { /* RCX already holds the object. */
        params[0].register_index = order[0];
        params[0].type.kind = XXDECOMPILER_TYPE_U8;
    }
    for (unsigned i = member; i <= 3 && at < f->code_size; i++) {
        const size_t length = source_x86_decode(f, at, &d);
        if (!length || d.opcode[0].type != CDISASM_OPERAND_REGISTER) return false;
        if (d.name_id == CDISASM_X86_NAME_JMP && i > (unsigned)member && d.operand_count == 1 && d.opcode[0].reg == target) {
            *site = (xxdecompiler_source_indirect_call){f->address + at, params, i, {XXDECOMPILER_TYPE_U4}};
            return true;
        }
        if (i == 3 || d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || d.opcode[1].type != CDISASM_OPERAND_REGISTER) return false;
        const unsigned base = d.opcode[0].size == 4 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX;
        if (d.opcode[0].reg != base + order[i] || d.opcode[1].reg != base + order[i + 1]) return false;
        params[i].register_index = order[i];
        params[i].type.kind = d.opcode[0].size == 4 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8;
        at += length;
    }
    return false;
}
/* A jump through one fixed pointer can be a tail call. The pointer is
 * either the jump operand itself or the only load in a straight-line list
 * of integer argument moves. In particular there is no table index. */
static bool source_global_tail(const xxdecompiler_source_function *f, xxdecompiler_source_indirect_call *site, xxdecompiler_source_parameter *params)
{
    static const unsigned order[] = {1, 2, 8, 9};
    unsigned target = 0, used = 0, count = 0;
    for (size_t at = 0; at < f->code_size;) {
        cdisasm_instruction d;
        const size_t length = source_x86_decode(f, at, &d);
        if (!length) return false;
        const cdisasm_opcode *dest = d.opcode;
        const bool jump = d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1;
        if (!jump && (d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 || dest->type != CDISASM_OPERAND_REGISTER)) return false;
        const cdisasm_opcode *from = jump ? dest : dest + 1;
        const bool fixed = from->type == CDISASM_OPERAND_MEMORY && from->base_reg == CDISASM_X86_REG_RIP &&
                           !from->index_reg && !from->segment_reg && from->size == 8;
        if (jump) {
            if (!count || used != (1u << count) - 1) return false;
            if (target ? from->type != CDISASM_OPERAND_REGISTER || from->reg != target : !fixed) return false;
            *site = (xxdecompiler_source_indirect_call){f->address + at, params, count, {XXDECOMPILER_TYPE_U4}};
            return true;
        }
        if (fixed && !target && (dest->reg == CDISASM_X86_REG_RAX || dest->reg == CDISASM_X86_REG_R10 || dest->reg == CDISASM_X86_REG_R11))
            target = dest->reg;
        else {
            if (from->type != CDISASM_OPERAND_IMMEDIATE || (dest->size != 4 && dest->size != 8)) return false;
            const unsigned base = dest->size == 4 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX;
            unsigned i = 0;
            while (i < 4 && dest->reg != base + order[i]) i++;
            if (i == 4 || (used >> i & 1)) return false;
            params[i].register_index = order[i];
            params[i].type.kind = dest->size == 4 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8;
            used |= 1u << i;
            count++;
        }
        at += length;
    }
    return false;
}
/* A wrapper around a field of an indexed record. The table proof has
 * already found an absolute pointer load with a stride larger than a
 * pointer. Require a straight-line shuffle of the arguments after the
 * index, without moving SP. The ordinary call and return proofs still
 * validate the resulting site. */
static bool source_record_tail(const xxdecompiler_source_function *f, xxdecompiler_source_indirect_call *site, xxdecompiler_source_parameter *params)
{
    static const unsigned order[] = {1, 2, 8, 9};
    const bool win64 = f->mode == XXDECOMPILER_X86_64;
    if (win64 ? f->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS : f->abi != XXDECOMPILER_SOURCE_ABI_X86_MSVC && f->abi != XXDECOMPILER_SOURCE_ABI_X86_CDECL) return false;
    /* 1 denotes the index and addresses derived from it. 2 and up
     * identify unchanged argument values in their current locations. */
    unsigned reg[16] = {0}, width[16] = {0}, stack[5] = {0, 1, 2, 3, 4};
    for (unsigned i = 0; win64 && i < 4; i++) reg[order[i]] = i + 1, width[order[i]] = 8;
    for (size_t at = 0; at < f->code_size && at < 256;) {
        cdisasm_instruction d;
        const size_t length = source_x86_decode(f, at, &d);
        if (!length || source_x86_moves_sp(&d, win64 ? CDISASM_X86_REG_RSP : CDISASM_X86_REG_ESP)) return false;
        const cdisasm_opcode *to = d.opcode;
        const bool jump = d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1;
        const bool scale = d.name_id == CDISASM_X86_NAME_IMUL && d.operand_count == 3 && d.opcode[2].type == CDISASM_OPERAND_IMMEDIATE;
        if (!jump && !scale && d.operand_count != 2) return false;
        const cdisasm_opcode *from = jump ? to : to + 1;
        unsigned bytes = 0;
        const int src = from->type == CDISASM_OPERAND_REGISTER ? named_scalar_gpr(from->reg, &bytes) : -1;
        unsigned value = src >= 0 ? reg[src] : 0;
        if (from->type == CDISASM_OPERAND_MEMORY) {
            if (from->segment_reg) return false;
            const int base = named_scalar_gpr(from->base_reg, &bytes), index = named_scalar_gpr(from->index_reg, &bytes);
            if ((base >= 0 && reg[base] == 1) || (index >= 0 && reg[index] == 1)) value = 1;
            if (!win64 && base == 4 && !from->index_reg && from->size == 4 && from->imm <= 16 && !(from->imm % 4)) value = stack[from->imm / 4];
        }
        if (jump) {
            if (value != 1 || from->size != (win64 ? 8 : 4)) return false;
            unsigned count = 0;
            while (count < 3 && (win64 ? reg[order[count]] : stack[count + 1]) == count + 2) {
                params[count].register_index = win64 ? order[count] : XXDECOMPILER_SOURCE_X64_STACK0 + count;
                params[count].type.kind = win64 && width[order[count]] == 8 ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4;
                count++;
            }
            if (!count) return false;
            *site = (xxdecompiler_source_indirect_call){.address = f->address + at, .parameters = params, .parameter_count = count, .return_type.kind = XXDECOMPILER_TYPE_U4};
            return true;
        }
        if (to->size != 4 && to->size != 8) return false;
        if (!win64 && to->type == CDISASM_OPERAND_MEMORY) {
            if (d.name_id != CDISASM_X86_NAME_MOV || to->base_reg != CDISASM_X86_REG_ESP || to->index_reg || to->segment_reg ||
                to->imm < 4 || to->imm > 12 || to->imm % 4 || value != to->imm / 4 + 1) return false;
            stack[to->imm / 4] = value;
        } else {
            const int dst = to->type == CDISASM_OPERAND_REGISTER ? named_scalar_gpr(to->reg, &bytes) : -1;
            if (dst < 0 || (dst > 2 && !(win64 && dst >= 8 && dst <= 11))) return false;
            if (d.name_id == CDISASM_X86_NAME_SHL && from->type == CDISASM_OPERAND_IMMEDIATE) value = reg[dst] == 1;
            else if (scale || d.name_id == CDISASM_X86_NAME_LEA || d.name_id == CDISASM_X86_NAME_MOVSXD) value = value == 1;
            else if (d.name_id == CDISASM_X86_NAME_ADD) value = value == 1 || reg[dst] == 1;
            else if (d.name_id != CDISASM_X86_NAME_MOV) return false;
            reg[dst] = value;
            width[dst] = src >= 0 && width[src] < to->size ? width[src] : to->size;
        }
        at += length;
    }
    return false;
}
/* A switch may leave the supplied code. Only retry as a call when the
 * entire dispatch is a straight line and every possible target starts a
 * different, fully readable function with the same integer calling sequence.
 * The retry lifts the body afresh and retains the actual indexed load. */
static bool source_sysv_table_tail(const xxdecompiler_source_function *f, const xdc_x64_table_tail *table,
                                   xxdecompiler_source_indirect_call *site, xxdecompiler_source_parameter *params)
{
    static const unsigned order[] = {7, 6, 2, 1, 8, 9};
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, .eax_free = true, .sysv = true, .cache = f->code_cache};
    if (table->address - f->address >= f->code_size) return false;
    bool narrow[16] = {false};
    for (size_t at = 0; at < table->address - f->address;) {
        cdisasm_instruction d;
        const size_t length = source_x86_decode(f, at, &d);
        if (!length || length > table->address - f->address - at || (d.opcode_groups & CDISASM_GROUP_JUMP) ||
            d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_CALL || source_x86_moves_sp(&d, CDISASM_X86_REG_RSP)) return false;
        /* LEA can use 64-bit addresses for 32-bit arithmetic in a callee.
         * A final move to EDI, ESI, etc. establishes the caller's width. */
        const cdisasm_opcode *to = d.opcode;
        unsigned width = 0;
        const int reg = d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && to->type == CDISASM_OPERAND_REGISTER
                        ? named_scalar_gpr(to->reg, &width) : -1;
        if (reg >= 0) narrow[reg] = width == 4;
        else memset(narrow, 0, sizeof(narrow));
        at += length;
    }
    const uint8_t *bytes = NULL;
    for (size_t i = 0; i < f->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = f->readonly_regions + i;
        const uint64_t offset = table->base - region->address;
        if (offset < region->size && table->count * 8 <= region->size - offset && region->data) bytes = region->data + offset;
    }
    if (!bytes) return false;
    unsigned count = 0;
    for (unsigned i = 0; i < table->count; i++) {
        uint64_t address = 0;
        for (unsigned j = 0; j < 8; j++) address |= (uint64_t)bytes[i * 8 + j] << (8 * j);
        if (address - f->address < f->code_size || address - f->image_address >= f->image_size) return false;
        size_t lo = 0, hi = f->function_start_count;
        while (lo < hi) {
            const size_t mid = lo + (hi - lo) / 2;
            if (f->function_starts[mid] < address) lo = mid + 1;
            else hi = mid;
        }
        if (lo == f->function_start_count || f->function_starts[lo] != address) return false;
        xdc_x86_callee_contract c = {0};
        xdc_x64_call_prototype proto = {0};
        unsigned slots = 0;
        const char *problem = NULL;
        if (!xdc_x86_callee_scan(&image, address, &c) || !c.complete || !c.returns || c.result_bits != 32 || c.float_bits || c.x87_result ||
            !source_sysv_contract(&c, &proto, &slots, &problem) || slots || proto.float_count || !proto.integer_count || (i && count != proto.integer_count)) return false;
        count = proto.integer_count;
        for (unsigned j = 0; j < count; j++) {
            if (!c.gpr_bits[order[j]]) return false;
            if (!i || proto.integer_bits[j] == 64) {
                params[j].register_index = order[j];
                params[j].type.kind = !narrow[order[j]] && proto.integer_bits[j] == 64 ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4;
            }
        }
    }
    *site = (xxdecompiler_source_indirect_call){.address = table->address, .parameters = params, .parameter_count = count, .return_type.kind = XXDECOMPILER_TYPE_U4};
    return true;
}
static bool source_integer_table(const xxdecompiler_source_function *f, uint64_t base)
{
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, .cache = f->code_cache};
    for (size_t i = 0; i < f->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = f->readonly_regions + i;
        const uint64_t offset = base - region->address;
        if (offset >= region->size || !region->data) continue;
        unsigned count = 0;
        for (; count < 16 && (count + 1) * 8 <= region->size - offset; count++) {
            uint64_t entry = 0;
            for (unsigned j = 0; j < 8; j++) entry |= (uint64_t)region->data[offset + count * 8 + j] << (8 * j);
            if (entry < f->image_address || entry - f->image_address >= f->image_size) break;
            xdc_x86_callee_contract c = {0};
            if (entry == f->address || !xdc_x86_callee_scan(&image, entry, &c) || !c.complete || !c.returns || c.result_bits != 32 ||
                c.float_bits || c.stack_slots || !c.gpr_bits[1]) return false;
            for (unsigned k = 0; k < 16; k++)
                if (c.xmm_bits[k] || (k != 1 && k != 4 && c.gpr_bits[k])) return false;
        }
        return count >= 2;
    }
    return false;
}
/* A signed index need not have an unsigned switch bound when the table
 * holds functions. MSVC prepares ECX just before loading the callee and
 * jumping to it. Require a run of compatible, returning functions at the
 * table base. Keep the actual signed address expression in the call. */
static bool source_indexed_tail(const xxdecompiler_source_function *f, xxdecompiler_source_indirect_call *site, xxdecompiler_source_parameter *params)
{
    uint64_t base = 0;
    unsigned stage = 0, table = 0, index = 0, target = 0;
    for (size_t at = 0; at < f->code_size && at < 256;) {
        cdisasm_instruction d;
        const size_t length = source_x86_decode(f, at, &d);
        if (!length || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_CALL) return false;
        const cdisasm_opcode *to = d.opcode, *from = to + 1;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            if (stage != 4 || d.name_id != CDISASM_X86_NAME_JMP || d.operand_count != 1 || to->type != CDISASM_OPERAND_REGISTER || to->reg != target) return false;
            if (!source_integer_table(f, base)) return false;
            params[0] = (xxdecompiler_source_parameter){1, {XXDECOMPILER_TYPE_U4}};
            *site = (xxdecompiler_source_indirect_call){f->address + at, params, 1, {XXDECOMPILER_TYPE_U4}};
            return true;
        }
        if (d.operand_count != 2 || to->type != CDISASM_OPERAND_REGISTER) stage = 0;
        else if (d.name_id == CDISASM_X86_NAME_LEA && to->size == 8 && from->type == CDISASM_OPERAND_MEMORY &&
                 from->base_reg == CDISASM_X86_REG_RIP && !from->index_reg && to->reg != CDISASM_X86_REG_RCX) {
            base = f->address + at + length + from->imm;
            table = to->reg;
            stage = 1;
        } else if (stage == 1 && d.name_id == CDISASM_X86_NAME_MOVSXD && to->size == 8 && to->reg != table && to->reg != CDISASM_X86_REG_RCX &&
                   from->type == CDISASM_OPERAND_REGISTER && from->size == 4) {
            index = to->reg;
            stage = 2;
        } else if (stage == 2 && d.name_id == CDISASM_X86_NAME_MOV && to->reg == CDISASM_X86_REG_ECX && from->type == CDISASM_OPERAND_REGISTER) stage = 3;
        else if (stage == 3 && d.name_id == CDISASM_X86_NAME_MOV && to->reg != CDISASM_X86_REG_RCX && to->size == 8 && from->type == CDISASM_OPERAND_MEMORY &&
                 from->base_reg == table && from->index_reg == index && from->scale == 8 && !from->imm && !from->segment_reg) {
            target = to->reg;
            stage = 4;
        } else stage = 0;
        at += length;
    }
    return false;
}
/* The jumps of this body to functions that others call: they may be the last
 * call of the source, whose result is this function's. */
static size_t source_tail_jumps(const xxdecompiler_source_function *f, xxdecompiler_source_flow_override *flows, size_t capacity)
{
    enum { REACH = 1 << 16, MOST = 64 };
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->mode == XXDECOMPILER_X86_32 ? 32u : 64u, .cache = f->code_cache};
    const size_t size = f->code_size < REACH ? f->code_size : REACH;
    struct {
        uint64_t at, target;
        bool called;
    } jumps[MOST];
    unsigned char *seen = calloc(size, 1);
    size_t *queue = malloc(size * sizeof(*queue)), head = 0, tail = 0, jump_count = 0, count = 0;
    for (unsigned pass = 0; seen && queue && pass < 2; pass++) {
        /* All of them first, then what is reached without those. */
        memset(seen, 0, size);
        head = tail = 0;
        queue[tail++] = 0, seen[0] = 1;
        while (head < tail) {
            const size_t at = queue[head++];
            cdisasm_instruction d;
            const uint32_t length = xdc_x86_decode_at(&image, f->address + at, &d);
            if (!length || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) continue;
            if (d.name_id != CDISASM_X86_NAME_JMP && at + length < size && !seen[at + length]) seen[at + length] = 1, queue[tail++] = at + length;
            if (!(d.opcode_groups & CDISASM_GROUP_JUMP) || d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE) continue;
            const uint64_t target = f->mode == XXDECOMPILER_X86_32 ? (uint32_t)d.opcode[0].imm : d.opcode[0].imm;
            bool called = false;
            if (d.name_id == CDISASM_X86_NAME_JMP && target != f->address) {
                if (!pass && jump_count < MOST) jumps[jump_count].at = f->address + at, jumps[jump_count].target = target, jumps[jump_count++].called = false;
                for (size_t k = 0; pass && k < jump_count; k++) called = called || (jumps[k].called && jumps[k].target == target);
            }
            if (called && count < capacity) flows[count++] = (xxdecompiler_source_flow_override){f->address + at, XXDECOMPILER_SOURCE_CALL_RETURN};
            if (!called && target >= f->address && target - f->address < size && !seen[target - f->address]) seen[target - f->address] = 1, queue[tail++] = (size_t)(target - f->address);
        }
        bool any = false;
        for (size_t i = 0; !pass && jump_count && i + 5 <= f->image_size; i++)
            if (f->image_code[i] == 0xe8) {
                const uint8_t *c = f->image_code + i + 1;
                const uint64_t to = f->image_address + i + 5 + (uint64_t)(int64_t)(int32_t)(c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24);
                for (size_t k = 0; k < jump_count; k++)
                    if (jumps[k].target == to) jumps[k].called = any = true;
            }
        if (!pass && !any) break;
    }
    free(seen);
    free(queue);
    return count;
}
#endif
/* A jump out of the body is taken as a part of this function, which it also is
 * when it is a tail call. Where that gives no C, such a jump to a function with
 * callers of its own is the call it was: whether the stack and the preserved
 * registers are the caller's there is proven as at any return. */
static xxdecompiler_status source_decompile_tails(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    const xxdecompiler_status status = source_decompile_walk(f, options, r);
#if XXDECOMPILER_ENABLE_X86
    if (status != XXDECOMPILER_UNSUPPORTED || !f || !f->msvc_c || !f->infer_signature || !f->infer_unknown_callees || f->machine || (f->flow_override_count && !f->cplusplus) || f->flow_override_count > 48 || f->family != XXDECOMPILER_FAMILY_X86 ||
        (f->mode != XXDECOMPILER_X86_32 && f->mode != XXDECOMPILER_X86_64) || !f->image_code || !f->code || !f->code_size || f->address < f->image_address ||
        strstr(r->diagnostic, "work limit exceeded"))
        return status;
    xxdecompiler_source_flow_override flows[64];
    xxdecompiler_source_function calls = *f;
    xxdecompiler_result other;
    calls.flow_overrides = flows;
    size_t stated = 0;
    for (; stated < f->flow_override_count; stated++) flows[stated] = f->flow_overrides[stated];
    calls.flow_override_count = stated + source_tail_jumps(f, flows + stated, 16);
    for (size_t i = stated; i < calls.flow_override_count;) {
        bool twice = false;
        for (size_t k = 0; k < stated; k++) twice = twice || flows[k].address == flows[i].address;
        if (twice) flows[i] = flows[--calls.flow_override_count];
        else i++;
    }
    xxdecompiler_source_indirect_call site = {0};
    xxdecompiler_source_parameter params[4] = {0};
    xxdecompiler_source_comment comments[64];
    const bool win64 = f->mode == XXDECOMPILER_X86_64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    if (!calls.flow_override_count && !f->indirect_call_count && !f->dest_override_count && f->comment_count < 64 &&
        ((win64 && source_callback_tail(f, &site, params)) ||
         (!f->cplusplus && win64 && (source_global_tail(f, &site, params) ||
           (strstr(r->diagnostic, "sign-extended table index") && source_indexed_tail(f, &site, params)))) ||
         (!f->cplusplus && strstr(r->diagnostic, "jump-table stride larger than a pointer") && source_record_tail(f, &site, params)))) {
        flows[calls.flow_override_count++] = (xxdecompiler_source_flow_override){site.address, XXDECOMPILER_SOURCE_CALL_RETURN};
        calls.indirect_calls = &site;
        calls.indirect_call_count = 1;
        for (size_t i = 0; i < f->comment_count; i++) comments[i] = f->comments[i];
        comments[calls.comment_count++] = (xxdecompiler_source_comment){site.address, "prototype assumed: integer callback with a 32-bit result"};
        calls.comments = comments;
    }
    if (calls.flow_override_count == stated) return status;
    if (source_decompile_walk(&calls, options, &other) != XXDECOMPILER_OK) {
        xxdecompiler_result_free(&other);
        return status;
    }
    xxdecompiler_result_free(r);
    *r = other;
    return XXDECOMPILER_OK;
#else
    return status;
#endif
}
/* A PE exporting C wrappers around an external interface need have no
 * C++ names or tables. Only try the virtual-site walk on an indirect call
 * (x86) or tail jump (x64) in the entry block. The walk must still prove
 * that the table comes from the object passed in ECX or RCX. */
static bool source_external_dispatch(const xxdecompiler_source_function *f)
{
#if XXDECOMPILER_ENABLE_X86
    const bool wide = f->mode == XXDECOMPILER_X86_64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    if (f->family != XXDECOMPILER_FAMILY_X86 || f->system != XXDECOMPILER_SOURCE_SYSTEM_WINDOWS ||
        (!wide && (f->mode != XXDECOMPILER_X86_32 || f->abi != XXDECOMPILER_SOURCE_ABI_X86_MSVC)) ||
        !f->infer_signature || f->machine || !f->code || !f->image_code || f->virtual_function_count ||
        f->flow_override_count || f->indirect_call_count || f->dest_override_count || f->comment_count >= 64) return false;
    /* Avoid another full walk for ordinary code. Both indirect transfers
     * need FF in the wrapper, before any other control transfer. */
    const size_t limit = f->code_size < 256 ? f->code_size : 256;
    if (!memchr(f->code, 0xff, limit)) return false;
    for (size_t at = 0; at < limit;) {
        cdisasm_instruction d;
        const uint32_t length = source_x86_decode(f, at, &d);
        if (!length || (d.opcode_groups & (CDISASM_GROUP_RETURN | CDISASM_GROUP_INTERRUPT))) break;
        if (d.opcode_groups & (CDISASM_GROUP_CALL | CDISASM_GROUP_JUMP))
            return d.name_id == (wide ? CDISASM_X86_NAME_JMP : CDISASM_X86_NAME_CALL) &&
                   d.operand_count == 1 && d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE;
        at += length;
    }
#else
    (void)f;
#endif
    return false;
}
/* C++: the calls of virtual functions are stated first, from the program's own
 * tables of them. */
static xxdecompiler_status source_decompile_virtual(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    static const char virtual_text[] = "a virtual call: its prototype is that of the program's own classes";
    if (!f || !f->msvc_c || !f->infer_unknown_callees || f->dialect != XXDECOMPILER_SOURCE_DISPLAY || f->comment_count > 64 || f->flow_override_count > 64 || f->indirect_call_count > 64 ||
        (!f->cplusplus && !source_external_dispatch(f)))
        return source_decompile_tails(f, options, r);
    xxdecompiler_source_function stated = *f;
    stated.cplusplus = true;
    xdc_cpp_sites *found = malloc(sizeof(*found));
    if (!found || !xdc_source_cpp_sites(&stated, found)) {
        free(found);
        memset(r, 0, sizeof(*r));
        return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "calls", "resource-limit", "virtual call scan allocation");
    }
    /* With no class evidence, keep ordinary C callbacks on their normal
     * path unless a single site hands on its arguments or pops stack words. */
    if (!f->cplusplus && (found->problem || found->count != 1 || !found->assumed[0] ||
        (f->mode == XXDECOMPILER_X86_64 ? !found->flow_count : !found->calls[0].stack_pop))) {
        free(found);
        return source_decompile_tails(f, options, r);
    }
    if (found->problem) {
        memset(r, 0, sizeof(*r));
        const xxdecompiler_status refused = source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", found->problem);
        r->detail.has_instruction = true;
        r->detail.instruction_address = found->problem_address;
        free(found);
        return refused;
    }
    xxdecompiler_source_indirect_call calls[64];
    xxdecompiler_source_flow_override flows[64];
    xxdecompiler_source_comment comments[64];
    size_t count = 0, flow_count = 0, comment_count = f->comment_count;
    for (; count < f->indirect_call_count; count++) calls[count] = f->indirect_calls[count];
    for (; flow_count < f->flow_override_count; flow_count++) flows[flow_count] = f->flow_overrides[flow_count];
    for (size_t i = 0; i < comment_count; i++) comments[i] = f->comments[i];
    for (size_t i = 0; i < found->count; i++) {
        const xxdecompiler_source_flow_override *jump = NULL;
        bool known = count == 64;
        for (size_t k = 0; k < f->indirect_call_count; k++) known = known || calls[k].address == found->calls[i].address;
        for (size_t k = 0; k < found->flow_count; k++)
            if (found->flows[k].address == found->calls[i].address) jump = found->flows + k;
        if (known || (jump && flow_count == 64)) continue;
        for (size_t k = 0; jump && k < flow_count; k++)
            if (flows[k].address == jump->address) jump = NULL;
        if (jump) flows[flow_count++] = *jump;
        calls[count++] = found->calls[i];
        for (size_t k = 0; k < comment_count; k++) known = known || comments[k].address == found->calls[i].address;
        if (!known && comment_count < 64) comments[comment_count++] = (xxdecompiler_source_comment){found->calls[i].address, found->assumed[i] ? "a virtual call: prototype assumed from the call site" : virtual_text};
    }
    if (count == f->indirect_call_count) {
        free(found);
        return source_decompile_tails(f, options, r);
    }
    stated.indirect_calls = calls;
    stated.indirect_call_count = count;
    stated.indirect_calls_partial = true;
    stated.flow_overrides = flow_count ? flows : NULL;
    stated.flow_override_count = flow_count;
    stated.comments = comments;
    stated.comment_count = comment_count;
    const xxdecompiler_status status = source_decompile_tails(&stated, options, r);
    if (f->comment_count < 64) r->source_comment_used_mask &= (UINT64_C(1) << f->comment_count) - 1;
    free(found);
    return status;
}
static xxdecompiler_status source_decompile_cached(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result);
xxdecompiler_status xdc_decompile_source_function(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result)
{
#if XXDECOMPILER_ENABLE_X86
    if (function && !function->code_cache && function->family == XXDECOMPILER_FAMILY_X86) {
        /* This one call's own; a retry from within finds it. */
        xxdecompiler_source_function cached = *function;
        cached.code_cache = xxdecompiler_code_cache_create();
        if (cached.code_cache) {
            const xxdecompiler_status status = xdc_decompile_source_function(&cached, options, result);
            xxdecompiler_code_cache_free(cached.code_cache);
            return status;
        }
    }
    if (function && function->code_cache && function->family == XXDECOMPILER_FAMILY_X86) {
        /* A retry within may state a copy of the image that does not outlive it. */
        const xdc_x86_tables before = xdc_x86_cache_tables(function->code_cache, (xdc_x86_tables){function->image_code, function->image_valid, function->image_size, function->image_address,
                                                                                                  function->readonly_regions, function->readonly_count});
        const xxdecompiler_status status = source_decompile_cached(function, options, result);
        xdc_x86_cache_tables(function->code_cache, before);
        return status;
    }
#endif
    return source_decompile_cached(function, options, result);
}
static xxdecompiler_status source_decompile_cached(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result)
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
            const xdc_x86_tables before = xdc_x86_cache_tables(plain.code_cache, (xdc_x86_tables){copy, plain.image_valid, plain.image_size, plain.image_address, plain.readonly_regions, plain.readonly_count});
            const xxdecompiler_status status = source_decompile_virtual(&plain, options, result);
            xdc_x86_cache_tables(plain.code_cache, before);
            free(copy);
            return status;
        }
    }
#endif
    return source_decompile_virtual(function, options, result);
}
static bool source_has_variadic(const xxdecompiler_source_function *f)
{
    for (size_t i = 0; i < f->callee_count; i++)
        if (f->callees[i].variadic) return true;
    return false;
}
/* Where a function with "..." finds its arguments; false where this file
 * does not know, or the body cannot be such a function. places may be NULL. */
static bool source_variadic_places(const xxdecompiler_source_function *f, bool x86_16, const xdc_risc_target *risc, const xdc_x86_callee_contract *own, xdc_variadic *places)
{
    xdc_variadic v = {0};
    if (!f->c_object_model || f->dialect != XXDECOMPILER_SOURCE_DISPLAY || f->machine) return false;
    if (x86_16 || (f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_32)) {
        /* Open Watcom small-model wrappers form a near va_list one word
         * beyond the named arguments. Taking a named address is insufficient. */
        if (x86_16 && (f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM || own->far_return || !own->returns ||
                       !own->stack_slots || own->variable_slot != own->stack_slots + 1 || own->gpr_bits[3])) return false;
        /* Every convention passes these like __cdecl: on the stack, and the caller removes them. */
        if (own->returns && (!own->stack_pop_known || own->stack_pop)) return false;
        for (unsigned k = 0; k < 3; k++)
            if (own->gpr_bits[k]) return false;
        v = (xdc_variadic){.sp_variable = XDC_X64_SP, .memory_variable = XDC_X64_MEMORY, .width = x86_16 ? 16 : 32, .first = x86_16 ? 2 : 4, .named_in_memory = true,
                           .stated_area = !f->infer_signature && f->variadic ? f->variadic_area : 0, .result_variables = {0, 2}, .result_count = 2};
    } else if (f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS)
        v = (xdc_variadic){.sp_variable = XDC_X64_SP, .memory_variable = XDC_X64_MEMORY, .width = 64, .registers = {1, 2, 8, 9}, .register_count = 4, .home = 8, .first = 40, .shared_home = true, .result_count = 1};
    else if (f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV)
        v = (xdc_variadic){.sp_variable = XDC_X64_SP, .memory_variable = XDC_X64_MEMORY, .width = 64, .registers = {7, 6, 2, 1, 8, 9}, .register_count = 6, .first = 8, .result_count = 1,
                           .kind = XDC_VARIADIC_X64, .first_vector = XDC_X64_XMM0, .vector_high = XDC_X64_XMM_HIGH0, .count_variable = 0};
#if XXDECOMPILER_ENABLE_ARM
    else if (risc) {
        const unsigned width = xdc_risc_bits(f->family, f->mode);
        v = (xdc_variadic){.sp_variable = XDC_A64_SP, .memory_variable = XDC_A64_MEMORY, .width = width, .registers = {0, 1, 2, 3, 4, 5, 6, 7}, .register_count = 8, .home = -(int64_t)width, .result_variables = {risc->result}, .result_count = 1};
        /* o32: the caller leaves room for the four registers, as on Windows. */
        if (risc->pairs) v.register_count = 4, v.home = 0, v.first = 16;
        /* PowerPC64: the caller's frame has room for the eight registers behind
         * its 32 bytes of header. PowerPC32's va_list is a structure. */
        if (f->family == XXDECOMPILER_FAMILY_PPC) {
            if (width == 32) return false;
            v.home = 32, v.first = 96;
        }
        if (risc->window) v.register_count = 6, v.home = 128, v.first = 176; /* SPARC V9: likewise, behind the window's own area. */
    } else if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64 && f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS)
        v = (xdc_variadic){.sp_variable = XDC_A64_SP, .memory_variable = XDC_A64_MEMORY, .width = 64, .aligned = true, .registers = {0, 1, 2, 3, 4, 5, 6, 7}, .register_count = 8, .home = -64, .result_count = 1};
    else if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64 && f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN)
        v = (xdc_variadic){.sp_variable = XDC_A64_SP, .memory_variable = XDC_A64_MEMORY, .width = 64, .aligned = true, .result_count = 1}; /* Apple: always on the stack. */
    else if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode == XXDECOMPILER_ARM_64 && f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX)
        v = (xdc_variadic){.sp_variable = XDC_A64_SP, .memory_variable = XDC_A64_MEMORY, .width = 64, .aligned = true, .registers = {0, 1, 2, 3, 4, 5, 6, 7}, .register_count = 8, .result_count = 1,
                           .kind = XDC_VARIADIC_ARM64, .first_vector = XDC_A64_V0, .vector_high = XDC_A64_HIGH0};
    else if (f->family == XXDECOMPILER_FAMILY_ARM && f->mode != XXDECOMPILER_ARM_64 && f->image_code)
        v = (xdc_variadic){.sp_variable = XDC_A32_SP, .memory_variable = XDC_A32_MEMORY, .width = 32, .registers = {0, 1, 2, 3}, .register_count = 4, .home = -16, .result_variables = {0, 1}, .result_count = 2};
#endif
    else return false;
    if (places) *places = v;
    return true;
}
/* What the body scan counted from the variable arguments is no parameter. */
static void source_variadic_contract(const xxdecompiler_source_function *f, const xdc_variadic *v, xdc_x86_callee_contract *own)
{
    const int64_t slot = v->width / 8;
    const unsigned named = v->area > v->first ? (unsigned)((v->area - v->first) / slot) : 0;
    (void)f;
    if (own->stack_slots > named) own->stack_slots = named;
    const uint32_t kept = named < 32 ? (UINT32_C(1) << named) - 1 : UINT32_MAX;
    own->wide_slots &= kept;
    own->integer_pairs &= kept;
    own->float_slots &= kept;
    own->integer_slots &= kept;
    if (v->kind != XDC_VARIADIC_ONE_AREA) {
        for (unsigned k = v->general; k < v->register_count; k++) own->gpr_bits[v->registers[k]] = 0;
        for (unsigned k = v->vectors; k < 8; k++) own->xmm_bits[k] = 0;
        if (v->kind == XDC_VARIADIC_X64) own->gpr_bits[v->count_variable] = 0;
        return;
    }
    for (unsigned k = 0; k < v->register_count; k++)
        if (v->home + slot * k >= v->area) own->gpr_bits[v->registers[k]] = 0;
}
/* From where va_start points, after the last declared parameter, to the area. */
static bool source_variadic_offset(const xxdecompiler_source_function *f, const source_stack_formals *stack_formals, const xdc_type_graph *types, const xdc_variadic *v, int64_t *offset)
{
    const int64_t slot = v->width / 8;
    int64_t at = v->first;
    if (stack_formals && stack_formals->count) {
        const xxdecompiler_source_parameter *last = stack_formals->items[stack_formals->count - 1];
        const xdc_type_node *type = xdc_type_get(types, source_formal_type(last, types, v->width));
        if (!type || !type->size) return false;
        at += slot * ((int64_t)last->register_index - XXDECOMPILER_SOURCE_X64_STACK0 - (f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS ? 4 : 0)) + (int64_t)((type->size + (uint64_t)slot - 1) / (uint64_t)slot) * slot;
    } else if (!f->parameter_count) return false; /* C wants a parameter before "...". */
    else if (v->kind != XDC_VARIADIC_ONE_AREA) {
        /* va_start keeps no register a declared parameter takes. */
        for (size_t i = 0; i < f->parameter_count; i++) {
            const unsigned reg = f->parameters[i].register_index;
            for (unsigned k = v->general; k < v->register_count; k++)
                if (reg == v->registers[k]) return false;
            if (reg >= XXDECOMPILER_SOURCE_X64_XMM0 + v->vectors) return false;
        }
    } else if (v->register_count) {
        /* A position per parameter; Windows passes a floating one of these
         * functions in the general register too, the others do not. */
        for (size_t i = 0; i < f->parameter_count; i++)
            if (f->parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_XMM0 && !(f->family == XXDECOMPILER_FAMILY_X86)) return false;
        for (size_t i = 0; i < f->parameter_count; i++)
            if (source_eight_bytes(f->parameters[i].type) && slot == 4) return false;
        at = v->home + slot * (int64_t)f->parameter_count;
    } else if (v->named_in_memory) return false;
    *offset = v->area - at;
    return *offset >= 0;
}
#if XXDECOMPILER_ENABLE_X86
/* Resolve the span of a fixed read-only table indexed by a bounded
 * integer. Inspect every possible entry, including holes in the mask. */
static const uint8_t *source_win64_table(const xxdecompiler_source_function *f, const xdc_ir_graph *g, const xdc_ir_node *call, unsigned *count)
{
    const xdc_ir_node *load = g->nodes + xdc_ir_resolve(g, call->inputs[call->input_count - 1]);
    if (load->op != XDC_IR_LOAD || load->type.bits != 64) return NULL;
    const xdc_ir_node *at = g->nodes + xdc_ir_resolve(g, load->inputs[1]);
    if (at->op != XDC_IR_ADD || at->type.bits != 64) return NULL;
    const xdc_ir_node *base = g->nodes + xdc_ir_resolve(g, at->inputs[0]);
    const xdc_ir_node *scaled = g->nodes + xdc_ir_resolve(g, at->inputs[1]);
    if (!xdc_pc_bits_constant(base->facts) || scaled->op != XDC_IR_MUL) return NULL;
    const xdc_ir_node *index = g->nodes + xdc_ir_resolve(g, scaled->inputs[0]);
    const xdc_ir_node *stride = g->nodes + xdc_ir_resolve(g, scaled->inputs[1]);
    if (!xdc_pc_bits_constant(stride->facts) || stride->facts.value != 8 || !index->facts_reached || index->type.bits != 64) return NULL;
    const uint64_t last = ~index->facts.known | index->facts.value;
    if (!last || last >= 16) return NULL;
    *count = (unsigned)last + 1;
    for (size_t i = 0; i < f->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = f->readonly_regions + i;
        const uint64_t offset = base->facts.value - region->address;
        if (offset < region->size && *count * 8 <= region->size - offset) return region->data + offset;
    }
    return NULL;
}
static bool source_win64_float_table(const xxdecompiler_source_function *f, const xdc_ir_graph *g, const xdc_ir_node *call,
                                     xxdecompiler_source_indirect_call *site, xxdecompiler_source_parameter *param)
{
    unsigned count = 0, argument = 0, result = 0;
    const uint8_t *table = source_win64_table(f, g, call, &count);
    if (!table) return false;
    const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 64, .cache = f->code_cache};
    for (unsigned i = 0; i < count; i++) {
        uint64_t target = 0;
        for (unsigned j = 0; j < 8; j++) target |= (uint64_t)table[i * 8 + j] << (8 * j);
        xdc_x86_callee_contract c = {0};
        if (!xdc_x86_callee_scan(&image, target, &c) || !c.complete || !c.returns || c.result_bits || c.stack_slots ||
            (c.float_bits != 32 && c.float_bits != 64) || (c.xmm_bits[0] != 32 && c.xmm_bits[0] != 64)) return false;
        for (unsigned k = 0; k < 16; k++)
            if ((k && c.xmm_bits[k]) || (k != 4 && c.gpr_bits[k])) return false;
        if (i && (argument != c.xmm_bits[0] || result != c.float_bits)) return false;
        argument = c.xmm_bits[0];
        result = c.float_bits;
    }
    *param = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0, {argument == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8}};
    *site = (xxdecompiler_source_indirect_call){call->origin.address, param, 1, {result == 32 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8}};
    return true;
}
#endif
static int source_import_order(const void *left, const void *right)
{
    const xxdecompiler_source_dest_override *a = left, *b = right;
    return a->address < b->address ? -1 : a->address > b->address;
}
/* Once the function behind an import slot is known, a call through it is a
 * direct one: *again, and the graph is gone. */
static xxdecompiler_status source_with_import_calls(xdc_ir_graph *graph, const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                                    const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals, bool *again)
{
    /* The same import may be called at any number of instructions. Keep
     * those sites separate from the bounded list of callee prototypes. */
    size_t pending = 0, count = f->dest_override_count;
    for (size_t i = 0; i < graph->node_count; i++)
        if (graph->nodes[i].op == XDC_IR_CALL && graph->nodes[i].indirect_call) pending++;
    if (!pending) return XXDECOMPILER_OK;
    xxdecompiler_source_dest_override *dests = pending <= SIZE_MAX / sizeof(*dests) - count ? malloc((count + pending) * sizeof(*dests)) : NULL;
    if (!dests) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "calls", "resource-limit", "import call destinations");
    if (count) memcpy(dests, f->dest_overrides, count * sizeof(*dests));
    size_t end = count;
    for (size_t i = 0; i < graph->node_count; i++) {
        const xdc_ir_node *n = graph->nodes + i;
        if (n->op != XDC_IR_CALL || !n->indirect_call || n->block == XDC_IR_NONE || !graph->blocks[n->block].reachable) continue;
        if (n->origin.address < f->address || n->origin.address - f->address >= f->code_size) continue; /* In another function this one jumps into. */
        const uint64_t target = xdc_import_called(graph, n->inputs[n->input_count - 1], f->import_slots, f->import_slot_count);
        dests[end++] = (xxdecompiler_source_dest_override){n->origin.address, target, XXDECOMPILER_SOURCE_DEST_CALL_CALL};
    }
    /* An instruction read on several paths must have one known destination
     * on every path. Group by address instead of rescanning the whole graph. */
    qsort(dests + count, end - count, sizeof(*dests), source_import_order);
    const size_t limit = f->family == XXDECOMPILER_FAMILY_X86 ? f->code_size : 64;
    for (size_t i = count; i < end && count < limit;) {
        const xxdecompiler_source_dest_override site = dests[i++];
        bool same = site.target != 0, described = false;
        while (i < end && dests[i].address == site.address) {
            if (dests[i].target != site.target) same = false;
            i++;
        }
        for (size_t k = 0; same && k < f->dest_override_count; k++) same = f->dest_overrides[k].address != site.address;
        for (size_t k = 0; same && k < f->callee_count; k++) described = described || f->callees[k].address == site.target;
        if (described) dests[count++] = site;
    }
    if (count == f->dest_override_count) {
        free(dests);
        return XXDECOMPILER_OK;
    }
    xxdecompiler_source_function known = *f;
    known.dest_overrides = dests;
    known.dest_override_count = count;
    /* What was assumed of these calls no longer is. */
    xxdecompiler_source_comment comments[64];
    if (f->comment_count <= 64) {
        known.comment_count = 0;
        for (size_t i = 0; i < f->comment_count; i++) {
            bool settled = false;
            for (size_t k = f->dest_override_count; k < count; k++)
                settled = settled || ((f->comments[i].text == source_assumed_text || f->comments[i].text == source_stack_text) && f->comments[i].address == dests[k].address);
            if (!settled) comments[known.comment_count++] = f->comments[i];
        }
        known.comments = known.comment_count ? comments : NULL;
    }
    xdc_ir_graph_free(graph);
    *again = true;
    const xxdecompiler_status status = source_decompile(&known, options, r, hints, hint_count, stack_formals);
    free(dests);
    return status;
}
/* Once a call's format is known the function is read again, now with every
 * argument the call passes: *again, and the graph is gone. */
static xxdecompiler_status source_with_call_arguments(xdc_ir_graph *graph, const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                                      const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals, bool last, bool *again)
{
    xdc_call_arguments *found = malloc(sizeof(*found));
    const char *problem = NULL;
    uint64_t address = 0;
    xxdecompiler_status status = XXDECOMPILER_OK;
    if (!found) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "calls", "resource-limit", "call argument list allocation");
    if (!xdc_call_arguments_find(graph, f, last, found, &problem, &address)) {
        status = source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "variadic", problem);
        r->detail.has_instruction = true;
        r->detail.instruction_address = address;
    } else if (found->count > f->call_argument_count) {
        xxdecompiler_source_function known = *f;
        known.call_arguments = found->sites;
        known.call_argument_count = found->count;
        xdc_ir_graph_free(graph);
        *again = true;
        status = source_decompile(&known, options, r, hints, hint_count, stack_formals);
    }
    free(found);
    return status;
}
#if XXDECOMPILER_ENABLE_X86
static bool source_list_base(const xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_ir_node *list)
{
    if (list->op == XDC_IR_LOAD) {
        /* Clang may reload the list from a private local. */
        xdc_memory memory = {0};
        xdc_memory_proof proof;
        const bool known = xdc_memory_init_with_frames(&memory, g, NULL, 0, &stack->frame, stack->has_frame ? 1u : 0u, 1000000) &&
                           xdc_memory_load(&memory, (xdc_ir_id)(list - g->nodes), &proof) &&
                           proof.forwarded_value != XDC_IR_NONE && !proof.forwarded_bit_offset;
        xdc_memory_free(&memory);
        if (!known) return false;
        list = g->nodes + xdc_ir_resolve(g, proof.forwarded_value);
    }
    return list->op == XDC_IR_SEGMENT_BASE && list->immediate == XDC_VARIADIC_AREA;
}
/* Clang guards a vector loop by checking whether the incoming argument
 * range overlaps the local va_list cursor. On i386 and Win64 the range
 * starts above the return address. Compare only its proven start with
 * the live stack frame, never a computed end. The Win64 cursor can end
 * exactly at the incoming stack pointer. */
static bool source_x86_list_order(xdc_ir_graph *g, const xdc_stack_proof *stack, bool win64)
{
    const unsigned bits = win64 ? 64 : 32;
    bool changed = false;
    for (size_t i = 0; i < g->node_count; i++) {
        xdc_ir_node *n = g->nodes + i;
        if ((n->op != XDC_IR_SUB_BORROW && n->op != XDC_IR_ULT && n->op != XDC_IR_ULE) || n->input_count != 2 ||
            n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || g->nodes[n->inputs[0]].type.bits != bits) continue;
        for (unsigned side = 0; side < 2; side++) {
            uint64_t offset = 0;
            if (source_offset_width(g, n->inputs[side], &offset, 0, bits) != stack->root) continue;
            const uint64_t depth = (0 - offset) & xdc_pc_width_mask(bits);
            if ((!depth && !win64) || depth > stack->entry_bytes[n->block] ||
                !source_list_base(g, stack, source_conversion_input(g, n, side ^ 1))) continue;
            free(n->inputs);
            n->inputs = NULL;
            n->input_count = 0;
            n->op = XDC_IR_CONSTANT;
            n->immediate = side == 0;
            n->replacement = XDC_IR_NONE;
            changed = true;
            break;
        }
    }
    return !changed || xdc_ir_refresh(g);
}
/* Win64: a variadic wrapper can keep the va_list in a nonvolatile
 * register across earlier calls. Look for its value after va_start
 * recovery, before dead stack stores are removed. A store to the fifth
 * outgoing slot must still reach a four-argument call in this frame. */
static bool source_win64_list_argument(const xdc_ir_graph *g, const xdc_stack_proof *stack, const xdc_ir_node *call)
{
    if (call->op != XDC_IR_CALL || call->indirect_call || call->input_count != 5 || call->block == XDC_IR_NONE ||
        !g->blocks[call->block].reachable || stack->entry_bytes[call->block] < 40) return false;
    const xdc_ir_node *store = source_conversion_input(g, call, 0);
    if (store->op != XDC_IR_STORE) return false;
    const xdc_stack_access *slot = stack->accesses + (store - g->nodes);
    if (!slot->allocated || slot->bytes != 8 || slot->offset + stack->entry_bytes[call->block] != 32) return false;
    return source_list_base(g, stack, source_conversion_input(g, store, 2));
}
#endif
static xdc_ir_id source_register_value(const xdc_ir_graph *g, xdc_ir_id id)
{
    id = xdc_ir_resolve(g, id);
    for (size_t budget = g->node_count; id < g->node_count && budget; budget--) {
        const xdc_ir_node *n = g->nodes + id;
        if (n->op != XDC_IR_BITCAST && n->op != XDC_IR_COPY) return id;
        id = xdc_ir_resolve(g, n->inputs[0]);
    }
    return XDC_IR_NONE;
}
/* A conditional 16-bit Watcom wrapper may leave the incoming argument
 * in AX on the bypass and a Pascal import's status on the other edge.
 * Neither edge then computes a result for the wrapper. Keep unconditional
 * forwarding and any independently computed alternative. */
static bool source_watcom_conditional_status(const xdc_ir_graph *g, const xxdecompiler_source_function *f)
{
    xdc_ir_id result = XDC_IR_NONE;
    for (size_t b = 0; b < g->block_count; ++b) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_RETURN) continue;
        if (result != XDC_IR_NONE) return false;
        result = source_register_value(g, block->output[0]);
        if (result >= g->node_count) return false;
    }
    if (result == XDC_IR_NONE) return false;
    const xdc_ir_node *join = g->nodes + result;
    if (join->op != XDC_IR_PHI || join->input_count != 2 || join->type.bits != 16) return false;
    for (unsigned i = 0; i < 2; ++i) {
        if (source_register_value(g, join->inputs[i]) != g->initial[0]) continue;
        const xdc_ir_id other = source_register_value(g, join->inputs[i ^ 1]);
        if (other >= g->node_count) return false;
        const xdc_ir_node *call = g->nodes + other;
        if (call->op != XDC_IR_CALL || call->indirect_call || call->type.bits != 16 || call->type.kind != XDC_IR_INTEGER) return false;
        for (size_t j = 0; j < f->callee_count; ++j) {
            const xxdecompiler_source_callee *c = f->callees + j;
            if (c->address == call->immediate && c->imported && !c->infer_prototype && c->stack_pop) return true;
        }
    }
    return false;
}
static bool source_computed_member(const xdc_ir_node *n, bool floating)
{
    if (n->type.bits != 64) return false;
    if (floating) return n->op == XDC_IR_FP_ADD || n->op == XDC_IR_FP_SUB || n->op == XDC_IR_FP_MUL || n->op == XDC_IR_FP_DIV || n->op == XDC_IR_FP_FUSED;
    return n->op == XDC_IR_ADD || n->op == XDC_IR_SUB || n->op == XDC_IR_MUL || n->op == XDC_IR_AND || n->op == XDC_IR_OR || n->op == XDC_IR_XOR;
}
/* Two independent full-width computations left in the ABI result registers
 * are evidence against a scalar signature. Check actual SSA uses: an incoming
 * argument or a temporary used to compute or store another value is common.
 * FP status updates and dead flags are part of the producing instruction. */
static bool source_paired_result(const xdc_ir_graph *g, unsigned first, unsigned second, bool floating)
{
    if (first >= g->variable_count || second >= g->variable_count) return false;
    xdc_ir_id extra = XDC_IR_NONE;
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_RETURN) continue;
        const xdc_ir_id primary = source_register_value(g, block->output[first]);
        const xdc_ir_id secondary = source_register_value(g, block->output[second]);
        if (primary == secondary || primary >= g->node_count || secondary >= g->node_count || (extra != XDC_IR_NONE && secondary != extra)) return false;
        if (!source_computed_member(g->nodes + primary, floating) || !source_computed_member(g->nodes + secondary, floating)) return false;
        extra = secondary;
    }
    if (extra == XDC_IR_NONE) return false;
    const uint64_t origin = g->nodes[extra].origin.address;
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->condition == XDC_IR_NONE) continue;
        const xdc_ir_id flag = source_register_value(g, block->condition);
        if (flag < g->node_count && g->nodes[flag].origin.address == origin) return false;
    }
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable || n->op == XDC_IR_COPY || n->op == XDC_IR_BITCAST ||
            n->op == XDC_IR_FP_STATE_AFTER || (n->op == XDC_IR_PHI && xdc_ir_resolve(g, i) != i) ||
            (n->type.bits == 1 && n->origin.address == origin)) continue;
        for (size_t k = 0; k < n->input_count; k++) {
            const xdc_ir_id in = source_register_value(g, n->inputs[k]);
            if (in == extra || (in < g->node_count && g->nodes[in].type.bits == 1 && g->nodes[in].origin.address == origin)) return false;
        }
    }
    return true;
}
/* SETE AL after CMPXCHG returns the success byte even when the caller's
 * expected value must also be updated on failure. Testing AL for that store
 * consumes it without replacing it. The upper bytes still hold the old value. */
static bool source_compare_exchange_success(const xdc_ir_graph *g)
{
    bool found = false;
    for (size_t b = 0; b < g->block_count; b++) {
        const xdc_ir_block *block = g->blocks + b;
        if (!block->reachable || block->terminator != XDC_IR_RETURN) continue;
        xdc_ir_id id = xdc_ir_resolve(g, block->output[0]);
        if (id >= g->node_count) return false;
        const xdc_ir_node *result = g->nodes + id;
        if (result->op != XDC_IR_INSERT || result->immediate) return false;
        const xdc_ir_node *byte = g->nodes + xdc_ir_resolve(g, result->inputs[1]);
        if (byte->op != XDC_IR_ZEXT || byte->type.bits != 8) return false;
        const xdc_ir_node *flag = g->nodes + xdc_ir_resolve(g, byte->inputs[0]);
        const xdc_ir_node *old = g->nodes + xdc_ir_resolve(g, result->inputs[0]);
        if (old->op == XDC_IR_INSERT && !old->immediate) old = g->nodes + xdc_ir_resolve(g, old->inputs[1]);
        if (old->op != XDC_IR_CALL || old->intrinsic < XDC_INTRINSIC_COMPARE_SWAP8 || old->intrinsic > XDC_INTRINSIC_COMPARE_SWAP64 ||
            flag->op != XDC_IR_EQ || flag->origin.address != old->origin.address) return false;
        found = true;
    }
    return found;
}
static xxdecompiler_status source_decompile_once(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                                 const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals, uint64_t retry[3])
{
    retry[0] = 0;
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
    /* These RISC targets share the ARM64 path with registers of their own. */
    const xdc_risc_target *risc = XXDECOMPILER_ENABLE_ARM ? xdc_risc_target_of(f->family, f->mode) : NULL;
    if (!x64 && f->family != XXDECOMPILER_FAMILY_ARM && !risc) return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "source architecture backend");
    if (risc && (!f->msvc_c || !f->image_code)) {
        const char *cpu = xdc_source_only_processor(f->family);
        char message[160];
        snprintf(message, sizeof(message), "%s code needs %s", cpu ? cpu : "RISC",
                 f->msvc_c ? "its program image in image_code." : "a C mode. Use --c-mode auto or a name from --list-modes.");
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", message);
    }
    if (x64 && f->mode != XXDECOMPILER_X86_64 && !x86_32)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "backend", "shared x86 source requires 64-bit or 32-bit mode");
    if (x86_32 != x86_abi || (x86_32 && f->dialect != XXDECOMPILER_SOURCE_DISPLAY))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi",
                            "x86-32 source requires an x86-32 ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!x64 && !risc && f->mode != XXDECOMPILER_ARM_THUMB && f->mode != XXDECOMPILER_ARM_32 && f->mode != XXDECOMPILER_ARM_64)
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "explicit ARM instruction mode");
    xxdecompiler_options limits = xdc_options(options);
    if (f->dest_override_count > f->code_size || (f->dest_override_count && !f->dest_overrides) || (!x64 && f->dest_override_count > 64))
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid destination override count");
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
    if (windows && x64 && !x86_32 && f->dialect == XXDECOMPILER_SOURCE_EXECUTABLE)
        return source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "dialect",
                            "the Windows x64 calling convention does not support --syntax c. Use --syntax ghidra or --syntax pseudo");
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
    if (!f->code || !f->code_size || f->code_size > 16u * 1024u * 1024u || !source_name_with_limit(f->name, 4095) || f->parameter_count > 31 || (f->parameter_count && !f->parameters) ||
        f->tls_literal_count > 64 || (f->tls_literal_count && !f->tls_literals) ||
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
    } else if (((x86_32 && !x86_16 && f->x87_extended) || (x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV)) &&
               f->dialect == XXDECOMPILER_SOURCE_DISPLAY && f->return_type.kind == XXDECOMPILER_TYPE_F10 &&
               !f->return_type.is_pointer && !f->return_type.type_ref && f->return_type.pointee_kind == XXDECOMPILER_TYPE_VOID) {
        return_type = (xdc_ir_type){80, XDC_IR_FLOAT, false, 0, false};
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
#if XXDECOMPILER_ENABLE_X86
    if (x64 && width == 64 && xdc_x64_vector_body(f, &limits, r)) return r->status;
#endif
    xdc_ir_type abi_return = return_type;
    /* What this body itself says about its incoming registers and result. */
    xdc_x86_callee_contract own = {0};
    xdc_x86_arguments16 arguments16 = {0};
    xxdecompiler_type_ref structure16_type[8] = {0};
    uint64_t cookie_address = 0, cookie_check = 0, cookie_store = 0, cookie_target = 0;
    bool linux_guard = false, cookie_import = false, cookie_preserves_result = false;
#if XXDECOMPILER_ENABLE_X86
    const bool own_known = f->msvc_c && x64 && f->image_code;
    if (f->msvc_c && !f->machine && f->image_code && f->family == XXDECOMPILER_FAMILY_X86 &&
        (f->mode == XXDECOMPILER_X86_32 || f->mode == XXDECOMPILER_X86_64) && f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX)
        linux_guard = true;
    if (own_known) {
        /* A COFF object calls the check as an external symbol: the C mode
         * names the imported function's runtime helper, and its stand-in
         * is where a CALL to it leads. Both x64 and x86-32 name it. */
        for (size_t i = 0; (x64 || x86_32) && i < f->callee_count; i++)
            if (f->callees[i].runtime_helper == 5) {
                cookie_target = f->callees[i].address;
                cookie_import = true;
                break;
            }
        const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, x86_16 ? 16u : x86_32 ? 32u : 64u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, source_eax_free(f) || f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->segment_base, x86_32 && source_takes_ecx(f), .dos_fp_emulator = f->dos_fp_emulator, .cache = f->code_cache, .sites = f->indirect_calls, .plain_cookie = f->cplusplus, .site_pairs = f->cplusplus, .site_count = f->indirect_calls ? f->indirect_call_count : 0, .tails = f->flow_overrides, .tail_count = f->flow_overrides ? f->flow_override_count : 0, .dests = f->dest_overrides, .dest_count = f->dest_overrides ? f->dest_override_count : 0,
                                     .callees = f->callees, .callee_count = x86_32 ? f->callee_count : 0, .cookie_import = cookie_import, .cookie_target = cookie_target,
                                     .handler_results = f->cplusplus && f->x86_registration_depth};
        if (x86_32 && xdc_x86_installs_handler(&image, f->address)) return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "unsupported-semantics", XDC_X86_HANDLES_EXCEPTIONS);
        if (!xdc_x86_callee_scan(&image, f->address, &own) || !xdc_x86_cookie(&image, f->address, &cookie_address, &cookie_check))
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        /* A COFF object calls the check through an external symbol: the
         * cookie variable is then found by the lifter's own load of it. */
        if (cookie_target && cookie_check == cookie_target) cookie_address = 0;
        /* A direct caller can prove the extent of an argument even when
         * its body reads only one word or addresses an array inside it.
         * The default graph appends one opaque record per distinct size. */
        if (x86_16 && f->infer_signature && !f->variadic && f->dialect == XXDECOMPILER_SOURCE_DISPLAY &&
            types && types->count && types->nodes[types->count - 1].kind == XDC_TYPE_STRUCT) {
            xdc_x86_arguments16 layout;
            if (xdc_x86_arguments16_infer(&image, f->address, &layout) && xdc_x86_arguments16_needed(&own, &layout)) {
                bool valid = true;
                for (unsigned i = 0; i < layout.count; i++) {
                    if (!layout.bytes[i]) continue;
                    char name[32];
                    snprintf(name, sizeof(name), "xdc_arg_%u", layout.bytes[i]);
                    const xxdecompiler_type_ref ref = xxdecompiler_types_find(f->types, name);
                    if (!ref || ref > types->count || types->nodes[ref - 1].kind != XDC_TYPE_STRUCT ||
                        types->nodes[ref - 1].size != layout.bytes[i]) valid = false;
                    structure16_type[i] = ref;
                }
                if (valid) {
                    arguments16 = layout;
                    own.frame_address = false;
                }
            }
        }
        if (own.home_address) own.frame_address = true; /* Which of the two it is, xdc_variadic_apply finds out. */
        if (f->infer_signature && f->variadic) own.frame_address = true; /* source_decompile_walk. */
        else if (f->variadic_area == -1) own.frame_address = false; /* xdc_variadic.none. */
    }
    bool own_pointer = false;
    if (own_known && f->cplusplus && x86_32 && !x86_16 && f->infer_signature && own.returns && !own.result_bits && !own.x87_result && !own.x87_unknown && !own.path_lost && !own.tail_unknown) {
        if (!xdc_source_cpp_returns_pointer(f, &own_pointer)) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        if (own_pointer) own.result_bits = 32;
        if (own_pointer && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) own.result_made = true; /* It came in EAX and leaves in it. */
    }
    /* x64: the same where the compiler does not optimise; elsewhere RAX has it on purpose. */
    if (own_known && f->cplusplus && !x86_32 && f->infer_signature && own.returns && !own.result_bits && !own.path_lost) {
        unsigned kept = 0;
        if (!xdc_source_cpp_returns_pointer(f, &own_pointer) || (own_pointer && own.float_bits && !xdc_source_cpp_floats_left(f, &kept)))
            return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        if (own_pointer && own.float_bits && !(kept & 1))
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the result is the first argument as it came or a floating value the body also uses");
        if (own_pointer && !own.float_bits) own.result_bits = 64;
    }
    const xxdecompiler_source_abi own_abi = f->regparm && own_known && x86_32 && !x86_16 && (own.fresh_gpr & 1) && source_x86_regparm(f->abi, &own) ? XXDECOMPILER_SOURCE_ABI_X86_BORLAND : f->abi;
    if (own_known && f->infer_signature && !x86_32 && own.two_results && own.float_bits && !own.result_bits)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "RAX and XMM0 both hold what may be the result");
    if (own_known && f->infer_signature && x86_32 && !x86_16 && own.half_result && own.result_bits != 64)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a 64-bit result beside that of a call through a pointer, whose upper half is not proven");
    /* A class of up to sixteen bytes comes back in RAX and RDX there. */
    unsigned floats_left = 0;
    if (own_known && f->cplusplus && f->infer_signature && !x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && !xdc_source_cpp_floats_left(f, &floats_left))
        return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
    if ((floats_left & 2) || ((floats_left & 1) && own.result_bits) || (own_known && f->cplusplus && f->infer_signature && !x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && own.result_bits && own.second_left))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the result may be a class in two registers");
    /* A variadic body walks its caller's argument area past the parameters it
     * names: no fixed parameter list describes those reads. */
    if (own_known && f->infer_signature && own.frame_address && !source_variadic_places(f, x86_16, risc, &own, NULL))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
    /* Where the first stack argument is: past the return address, which a far return makes four bytes. */
    const unsigned narrow_first = x86_16 && own.far_return ? 4 : narrow_slot;
    const unsigned own_doubles = x86_32 && !x86_16 && !f->machine && f->msvc_c && f->infer_signature && own_known
                                      ? source_x86_doubles(&own, own.stack_slots) : 0;
    bool division_imports = false;
    unsigned unsigned_pairs = 0;
    bool comparison_scratch = false, comparison_ambiguous = false;
    const size_t extra_words = x86_16 && own_known ? source_x86_real_extra_words(&own, own.stack_slots) : source_x86_double_count(own_doubles);
    size_t own_limit = source_most_slots(f) + extra_words;
    if (x86_16 && own_limit > 16) own_limit = 16; /* At most 16 argument words are tracked in real mode. */
    if (x86_32 && !x86_16 && !f->machine && f->infer_signature && own_known && own.stack_slots > own_limit)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "more than 16 stack argument words");
    if (own_known && f->infer_signature && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && own.indexed_arguments && !own.frame_address)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "an indexed stack argument has unknown size");
    if (own_known && f->infer_signature && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && !own.x87_slots && own.stack_slots > 10)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "more than sixteen integer parameters");
    if (x86_16 && own.stack_pop_known && (own.stack_pop & 1))
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body's return removes an odd number of bytes: no C calling convention");
    if (x86_16 && own.far_mixed)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body's returns do not state one convention");
    const bool own_xmm = own_known && x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL && own.returns && own.float_bits && f->infer_signature;
    const bool sysv_x87 = x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && f->dialect == XXDECOMPILER_SOURCE_DISPLAY;
    bool own_x87 = own_known && (x86_32 || (sysv_x87 && !own.x87_unknown)) && own.returns && own.x87_result == 1 && f->infer_signature;
    /* A byte argument whose register the body fills in further is the whole
     * register: the bytes in between stay what the caller had there. */
    for (unsigned i = 0; own_known && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !x86_16 && f->msvc_c && i < 4; i++)
        if ((own.patched >> i & 1) && own.gpr_bits[i]) own.gpr_bits[i] = 32;
    const bool own_esi = own_known && x86_32 && !x86_16 && !f->machine && source_x86_takes_esi(f->abi, &own);
    if (own_x87) abi_return = (xdc_ir_type){x86_32 ? 64 : 80, XDC_IR_FLOAT, false, 0, false};
    /* Another processor's body, lifted into the x86-32 graph. */
    if (f->machine && (!x86_32 || !xdc_source_machine_own(f, &own)))
        return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
    if (f->machine && f->infer_signature && own.frame_address)
        return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
#else
    bool own_x87 = false;
    const bool own_xmm = false, own_known = false, own_esi = false;
#endif
    /* C++: the result is the first argument as it came (return *this), or what
     * a constructor this one ends in hands back. Where the function returns
     * nothing the text says so needlessly, which nobody notices; the other way
     * round a result would be lost. */
    bool a64_pointer = false, a64_indirect = false;
    unsigned a64_stack_slots = 0;
    unsigned a64_stack_bits[8] = {0};
    const bool packed_formals = a64_path && !risc && f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN;
    uint64_t formal_offsets[16] = {0};
#if XXDECOMPILER_ENABLE_ARM
    const bool a64_known = a64_path && f->image_code && (f->msvc_c || !risc);
    const xdc_arm64_code a64_image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, f->indirect_calls, f->indirect_calls ? f->indirect_call_count : 0, f->callees, f->callees ? f->callee_count : 0, f->this_functions, f->this_function_count, f->cplusplus};
    if (a64_known) {
        if (risc ? !source_risc_contract(f, f->address, &own) : !xdc_arm64_callee_scan(&a64_image, f->address, &own)) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        /* Apple passes variable arguments on the stack only, and reading the
         * first of them needs no address. Fixed ones past the registers lie
         * there too: "..." says the same of them. */
        if (f->infer_signature && own.stack_slots && packed_formals && !own.gpr_bits[7]) own.frame_address = true;
        const bool places = f->infer_signature && own.frame_address && source_variadic_places(f, false, risc, &own, NULL);
        if (f->infer_signature && own.frame_address && !places)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
        if (f->infer_signature && own.stack_slots && !places) {
            if (!risc && own.stack_slots > 8)
                return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "more than sixteen integer parameters");
            if (risc ? !source_risc_stack(&own, risc, width, a64_stack_bits, &a64_stack_slots)
                     : ((!packed_formals && f->system != XXDECOMPILER_SOURCE_SYSTEM_LINUX) ||
                        !source_a64_stack(&own, packed_formals, a64_stack_bits, &a64_stack_slots)))
                return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "an argument on the stack");
        }
        if (f->infer_signature && own.gpr_bits[8] && !(risc && risc->pairs)) {
            if (risc || own.gpr_bits[8] != 64 || own.xmm_bits[7])
                return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "unresolved indirect result register");
            a64_indirect = true;
        }
        if (risc && f->infer_signature && own.half_result)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a result in two registers beside that of a call through a pointer, whose second half is not proven");
        if (!risc && f->cplusplus && f->infer_signature && ((own.result_bits && own.second_left) || (own.float_bits && own.second_float)))
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the result may be a class in two registers");
        if (!risc && f->cplusplus && f->infer_signature && own.returns && !own.path_lost && !own.result_bits && !own.float_bits) {
            a64_pointer = own.complete && own.gpr_bits[0] == 64 && !(own.gpr_written & 1);
            for (size_t at = 0; at + 4 <= f->code_size && !a64_pointer; at += 4) {
                const uint32_t word = f->code[at] | (uint32_t)f->code[at + 1] << 8 | (uint32_t)f->code[at + 2] << 16 | (uint32_t)f->code[at + 3] << 24;
                if (word >> 26 != 5) continue; /* B */
                const uint64_t to = f->address + at + (uint64_t)((int64_t)(int32_t)(word << 6) >> 4);
                for (size_t i = 0; i < f->this_function_count && !a64_pointer; i++) a64_pointer = f->this_functions[i] == to && to != f->address;
            }
            if (own.stepped_result) a64_pointer = true; /* A pointer to a base class, unless it is NULL. */
            if (a64_pointer) own.result_bits = 64;
        }
        if (risc && f->infer_signature && own.ambiguous_loop_result)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "ambiguous loop result in a0 or fa0, specify the return type");
        if (risc && own.wide_result) return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a structure result in registers");
    }
#else
    const bool a64_known = false;
#endif
#if XXDECOMPILER_ENABLE_ARM
    const xdc_arm32_code a32_image = a32_known ? source_a32_code(f) : (xdc_arm32_code){0};
    if (a32_known) {
        if (!xdc_arm32_callee_scan(&a32_image, (uint32_t)f->address, &own)) return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
        if (f->infer_signature && own.half_result)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a 64-bit result beside that of a call through a pointer, whose upper half is not proven");
        if (f->cplusplus && f->infer_signature && own.returns && own.float_spent && !own.result_bits && own.complete && own.gpr_bits[0] == 32 && !(own.gpr_written & 1))
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the result is the first argument as it came or a floating value the body also uses");
        /* The same there: "this" is in R0 from the entry to the return, or the name says it is left in it. */
        if (f->cplusplus && f->infer_signature && own.returns && !own.path_lost && !own.result_bits && !own.float_bits) {
            bool pointer = own.complete && own.gpr_bits[0] == 32 && !(own.gpr_written & 1);
            for (size_t i = 0; i < f->this_function_count && !pointer; i++) pointer = f->this_functions[i] == f->address;
            xdc_a32_op o = {0};
            for (size_t at = 0; f->this_function_count && at < f->code_size && !pointer && xdc_a32_decode(&a32_image, (uint32_t)(f->address + at), o.next_it, &o) && o.size; at += o.size)
                for (size_t i = 0; o.kind == XDC_A32_JUMP && i < f->this_function_count && !pointer; i++) pointer = f->this_functions[i] == o.target && o.target != f->address;
            if (pointer) own.result_bits = 32;
        }
        if (f->infer_signature && own.frame_address && !source_variadic_places(f, false, NULL, &own, NULL))
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
        if (f->infer_signature && own.stack_slots > 12)
            return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "more than sixteen integer parameters");
    }
#endif
    int64_t variadic_offset = 0;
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
        if (!source_name_with_limit(c->name, 4095) || (width == 32 && c->address > UINT32_MAX) || (c->clobbered_registers & ~allowed) || (c->memory_effects & ~15u) ||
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
        if (eight) result_type = (xdc_ir_type){x86_16 ? 32 : 64, XDC_IR_INTEGER, x86_32 && c->return_type.kind == XXDECOMPILER_TYPE_I8, 0, false};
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
        if (c->variadic && !x64 && !f->msvc_c) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "metadata", "variadic callees require the x64 source backend");
            ok = false;
            break;
        }
        if (x64) {
            const unsigned helper = source_x86_helper(f, c);
            if (helper != c->runtime_helper && (helper & XDC_X86_HELPER32_CALLER_POP)) division_imports = true;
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
                                                        helper,
                                                        c->xmm_result, c->upper_zero, source_imported(f, c->address),
                                                        c->variadic && f->msvc_c};
        } else if (a64_path)
            bindings->a64.callees[i] = (xdc_arm64_callee){c->address,
                                                          c->name,
                                                          bindings->a64.call_parameters[i],
                                                          c->parameter_count + (indirect ? 1 : 0),
                                                          result_type,
                                                          (uint32_t)c->clobbered_registers,
                                                          c->memory_effects,
                                                          c->does_not_return,
                                                          NULL,
                                                          c->preserved_xmm,
                                                          c->upper_zero,
                                                          source_imported(f, c->address)};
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
    if (ok && f->dest_override_count && (!(x64 || (a64_path && f->msvc_c && !risc)) || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)) {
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
        if (!x64) bindings->a64.direct_sites[i][0] = o->address, bindings->a64.direct_sites[i][1] = o->target;
    }
    if (ok && f->call_argument_count > 64) ok = !source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid call argument list");
    for (size_t i = 0; ok && i < f->call_argument_count; i++) {
        /* The callee's record with the parameters of this one call. */
        const xxdecompiler_source_call_arguments *c = f->call_arguments + i;
        size_t at = 0;
        while (at < f->callee_count && f->callees[at].address != c->target) at++;
        if (at == f->callee_count || (!x64 && !a64_path && !a32_known) || c->parameter_count > 30) {
            ok = !source_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid call argument list");
            break;
        }
        if (!source_parameters(c->parameters, c->parameter_count, types, width, true, false, windows, !x64 && !a64_path ? bindings->a32.site_parameters[i] : NULL, a64_path ? bindings->a64.site_parameters[i] : NULL,
                               x64 ? bindings->x64.site_parameters[i] : NULL, r)) {
            ok = false;
            break;
        }
        if (x64) {
            bindings->x64.call_sites[i] = bindings->x64.callees[at];
            bindings->x64.call_sites[i].address = c->address;
            bindings->x64.call_sites[i].parameters = bindings->x64.site_parameters[i];
            bindings->x64.call_sites[i].parameter_count = c->parameter_count;
        } else if (a64_path) {
            bindings->a64.call_sites[i] = bindings->a64.callees[at];
            bindings->a64.call_sites[i].address = c->address;
            bindings->a64.call_sites[i].parameters = bindings->a64.site_parameters[i];
            bindings->a64.call_sites[i].parameter_count = c->parameter_count;
        } else {
            bindings->a32.call_sites[i] = bindings->a32.c_callees[at];
            bindings->a32.call_sites[i].address = (uint32_t)c->address;
            bindings->a32.call_sites[i].parameters = bindings->a32.site_parameters[i];
            bindings->a32.call_sites[i].parameter_count = c->parameter_count;
        }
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
        if (f->cplusplus && x86_32 && !x86_16 && source_eight_bytes(c->return_type)) result_type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
        else if (!source_type(c->return_type, types, width, true, &result_type, r)) {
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
        /* Nobody has read the body behind a pointer. */
        for (size_t j = 0; j < c->parameter_count && !f->cplusplus; j++) bindings->x64.indirect_parameters[i][j].unread = false;
        bool watcom_stack = x86_32 && !x86_16 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && c->parameter_count != 0;
        for (size_t j = 0; j < c->parameter_count; j++) watcom_stack = watcom_stack && c->parameters[j].register_index >= XXDECOMPILER_SOURCE_X64_STACK0;
        uint32_t volatile_gprs = watcom_stack ? UINT32_C(0x7) : x86_16 || (x86_32 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) ? UINT32_C(0xf) : x86_32 ? UINT32_C(0x7) : windows ? UINT32_C(0xf07) : UINT32_C(0xfc7);
#if XXDECOMPILER_ENABLE_X86
        cdisasm_instruction site;
        const uint32_t site_size = x86_32 && !x86_16 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !watcom_stack && f->msvc_c && f->image_code && c->address >= f->address ? source_x86_decode(f, (size_t)(c->address - f->address), &site) : 0;
        if (site_size) {
            /* What the body reads after the call without writing it the callee gave back. */
            const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, 32, true, false, false, 0, .cache = f->code_cache};
            const uint32_t live = xdc_x86_watcom_live(&image, c->address + site_size);
            volatile_gprs &= ~(live & UINT32_C(0xa));
            if ((live >> 2 & 1) && (live >> 10 & 1) && !(live & 1)) volatile_gprs &= ~UINT32_C(4);
        }
#endif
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
        bindings->x64.indirect[i].stack_pop = c->stack_pop;
    }
    if (a64_path)
        for (size_t i = 0; ok && i < f->flow_override_count; i++)
            bindings->a64.overrides[i] = (xdc_arm64_flow_override){f->flow_overrides[i].address, (xdc_arm64_flow_kind)f->flow_overrides[i].kind, f->flow_overrides[i].optional};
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
        for (size_t i = 0; i < f->flow_override_count && i < 64; i++) input.optional_returns |= (uint64_t)f->flow_overrides[i].optional << i;
        input.microsoft_abi = windows;
        input.c_division = f->msvc_c;
        input.linux_tls = f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX && f->msvc_c && !f->machine;
        input.windows_thread = f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS;
        input.xmm_result = f->msvc_c && f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL;
        input.cookie_address = cookie_address;
        input.cookie_check = cookie_check;
        input.cookie_preserves_result = &cookie_preserves_result;
        input.linux_guard = linux_guard;
        input.plain_cookie = f->cplusplus;
        input.cookie_store = f->msvc_c ? &cookie_store : NULL;
        if (own_known) source_own_inputs(f, &own, x86_32, x86_16, &input);
        xdc_x86_jump_edge *edges = NULL;
        size_t edge_count = 0;
        if (own_known && !f->machine && own.path_lost) {
            input.jump_edges = &edges;
            input.jump_edge_count = &edge_count;
        }
        input.x86_32 = x86_32 && !x86_16;
        input.x86_16 = x86_16;
        if (input.x86_32 && f->msvc_c && f->image_code && !f->machine && !f->raw_pcode &&
            f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS && f->dialect == XXDECOMPILER_SOURCE_DISPLAY) {
            input.local_cases_end = f->address + f->code_size;
            for (size_t j = 0; f->function_starts && j < f->function_start_count; ++j)
                if (f->function_starts[j] > f->address && f->function_starts[j] < input.local_cases_end) input.local_cases_end = f->function_starts[j];
        }
        input.shared_fallthrough = x86_16 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && own_known && own.complete && own.returns && !own.path_lost;
        input.segment_base = f->segment_base;
        input.dos_fp_emulator = f->dos_fp_emulator;
        input.cache = f->code_cache;
        input.has_data_segment = x86_16 && f->has_global_pointer;
        input.data_segment = f->global_pointer;
        if (f->msvc_c && f->image_code) {
            input.image_code = f->image_code;
            input.image_valid = f->image_valid;
            input.image_size = f->image_size;
            input.image_address = f->image_address;
        }
        input.indirect_calls = bindings->x64.indirect;
        input.indirect_call_count = f->indirect_call_count;
        input.call_sites = bindings->x64.call_sites;
        input.call_site_count = f->call_argument_count;
        input.dest_overrides = f->dest_overrides;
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
        xdc_x64_table_tail table_tail = {0};
        uint64_t tail[3] = {0, 0, 0}; /* The instruction, the import, and whether it is a jump. */
        if (f->msvc_c && !f->raw_pcode && !f->machine) {
            input.import_slots = f->import_slots;
            input.import_slot_count = f->import_slot_count;
            input.zero_unread = f->zero_unread;
            input.tail = tail;
            if (!f->cplusplus && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && f->infer_signature &&
                f->image_code && f->function_starts && !f->indirect_call_count && !f->flow_override_count && !f->dest_override_count && f->comment_count < 64)
                input.table_tail = &table_tail;
        }
        uint32_t tail_pop = 0;
        if (f->msvc_c && x86_32 && !x86_16 && !f->raw_pcode && !f->machine) input.tail_pop = &tail_pop;
        ok = f->machine ? xdc_source_machine_lift(f, &input, &limits, &graph, r) : xdc_x64_lift(&input, &limits, &graph, r);
        if (ok && edge_count) {
            /* With its jump tables proven the body can be read to its ends:
             * what it says of its registers and result is stated again, and
             * the graph built again from that. */
            const xdc_x86_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, x86_16 ? 16u : x86_32 ? 32u : 64u, f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM, source_eax_free(f) || f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV, f->segment_base, x86_32 && source_takes_ecx(f), .dos_fp_emulator = f->dos_fp_emulator, .cache = f->code_cache, .edges = edges, .edge_count = edge_count, .sites = f->indirect_calls, .plain_cookie = f->cplusplus, .site_pairs = f->cplusplus, .site_count = f->indirect_calls ? f->indirect_call_count : 0, .tails = f->flow_overrides, .tail_count = f->flow_overrides ? f->flow_override_count : 0, .dests = f->dest_overrides, .dest_count = f->dest_overrides ? f->dest_override_count : 0,
                                         .callees = f->callees, .callee_count = x86_32 ? f->callee_count : 0,
                                         .handler_results = f->cplusplus && f->x86_registration_depth};
            input.jump_edges = NULL;
            memset(&own, 0, sizeof(own));
            const bool scanned = xdc_x86_callee_scan(&image, f->address, &own);
            if (arguments16.count) own.frame_address = false;
            if (own.home_address) own.frame_address = true;
            if (!scanned) ok = false, source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "signature-recovery", "resource-limit", "body scan allocation");
            else if (own.frame_address && !f->variadic && f->infer_signature && f->variadic_area != -1 && !source_variadic_places(f, x86_16, risc, &own, NULL)) ok = false, source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body takes the address of its incoming argument area (variadic)");
            else if (x86_16 && (own.far_mixed || (own.stack_pop_known && (own.stack_pop & 1)))) ok = false, source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body's returns do not state one convention");
            if (f->infer_signature && f->variadic) own.frame_address = true;
            else if (f->variadic_area == -1) own.frame_address = false;
            own_x87 = (x86_32 || (sysv_x87 && !own.x87_unknown)) && own.returns && own.x87_result == 1 && f->infer_signature;
            if (f->infer_signature && (x86_32 || sysv_x87)) abi_return = own_x87 ? (xdc_ir_type){x86_32 ? 64 : 80, XDC_IR_FLOAT, false, 0, false} : return_type;
            input.return_type = abi_return;
            source_own_inputs(f, &own, x86_32, x86_16, &input);
            xdc_ir_graph_free(&graph);
            free(raw_storage);
            raw_storage = NULL;
            raw_storage_count = 0;
            tail_pop = 0;
            if (ok) ok = xdc_x64_lift(&input, &limits, &graph, r);
        }
        free(edges);
        if (ok && tail_pop) {
            /* A function that ends in a jump to one that removes its stack
             * arguments removes as many itself; all its ends must agree. */
            if (tail_pop == UINT32_MAX || (own.returns && own.stack_pop_known && own.stack_pop != tail_pop - 1)) {
                ok = false;
                source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "the body's returns and the functions it ends in remove different amounts of the stack");
            } else own.stack_pop = tail_pop - 1, own.stack_pop_known = true;
        }
        input.tail_pop = NULL;
        if (!ok && table_tail.count) {
            xxdecompiler_source_parameter params[6] = {0};
            xxdecompiler_source_indirect_call site;
            if (source_sysv_table_tail(f, &table_tail, &site, params)) {
                xxdecompiler_source_function known = *f;
                const xxdecompiler_source_flow_override flow = {.address = site.address, .kind = XXDECOMPILER_SOURCE_CALL_RETURN};
                xxdecompiler_source_comment comments[64];
                for (size_t i = 0; i < f->comment_count; i++) comments[i] = f->comments[i];
                comments[known.comment_count++] = (xxdecompiler_source_comment){site.address, "prototype assumed: integer callback with a 32-bit result"};
                known.comments = comments;
                known.flow_overrides = &flow;
                known.flow_override_count = 1;
                known.indirect_calls = &site;
                known.indirect_call_count = 1;
                xdc_ir_graph_free(&graph);
                for (size_t i = 0; i < 64; i++) xdc_summary_free(summaries + i);
                free(bindings);
                return source_decompile(&known, options, r, hints, hint_count, stack_formals);
            }
        }
        if (!ok && tail[0] && f->flow_override_count < 64 && tail[0] >= f->address && tail[0] - f->address < f->code_size) {
            /* Only retry a new address in this function, never in a shared exit. */
            bool stated = false;
            for (size_t i = 0; i < f->dest_override_count; i++) stated = stated || f->dest_overrides[i].address == tail[0];
            for (size_t i = 0; i < f->flow_override_count; i++) stated = stated || f->flow_overrides[i].address == tail[0];
            if (!stated) {
                memcpy(retry, tail, sizeof(tail));
                xdc_ir_graph_free(&graph);
                for (size_t i = 0; i < 64; i++) xdc_summary_free(summaries + i);
                free(bindings);
                return r->status;
            }
        }
#endif
    }
#if XXDECOMPILER_ENABLE_ARM
    else if (ok && a64_path) {
        xdc_arm64_input input = {
            f->code,         f->code_valid,           f->code_size,           f->address, bindings->a64.parameters, parameter_count, bindings->a64.callees,
            f->callee_count, bindings->a64.overrides, f->flow_override_count, abi_return};
        input.packed_stack = f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN;
        input.c_division = f->msvc_c;
        input.image = a64_known ? &a64_image : NULL;
        input.indirect_calls = bindings->a64.indirect;
        input.indirect_call_count = f->indirect_call_count;
        input.direct_sites = (const uint64_t (*)[2])bindings->a64.direct_sites;
        input.direct_site_count = f->dest_override_count;
        input.call_sites = bindings->a64.call_sites;
        input.call_site_count = f->call_argument_count;
        if (risc) {
            ok = source_risc_image(f, &risc_image) ? xdc_risc_lift(&input, &risc_image, &limits, &graph, r)
                                              : !source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "image map allocation");
        } else ok = xdc_arm64_lift_instructions(&input, &limits, &graph, r);
    } else if (ok && a32_known) {
        uint32_t a32_floats = 0;
        for (unsigned i = 0; i < 16; i++) a32_floats |= own.xmm_bits[i] ? (own.xmm_bits[i] == 32 ? 1u : 3u) << i : 0u;
        const xdc_arm32c_input input = {&a32_image,           (uint32_t)f->address, f->code_size,           bindings->a32.parameters, f->parameter_count, bindings->a32.c_callees,
                                        f->callee_count,      bindings->a32.indirect, f->indirect_call_count, abi_return, a32_floats,
                                        bindings->a32.call_sites, f->call_argument_count};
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
    if (ok) graph.placed_by_bytes = f->msvc_c;
    for (size_t i = 0; ok && f->parameters && i < f->parameter_count; i++) {
        const unsigned at = f->parameters[i].register_index;
        const bool vector = at >= XXDECOMPILER_SOURCE_X64_XMM0 && at <= XXDECOMPILER_SOURCE_X64_XMM15;
        const unsigned v = !vector ? at : at - XXDECOMPILER_SOURCE_X64_XMM0 + (x64 ? 22u : a64_path ? 37u : 64u); /* As each lifter numbers its registers. */
        if ((vector || at < 32) && v < 128 && (vector || at < XXDECOMPILER_SOURCE_X64_XMM0)) graph.argument_variables[v / 64] |= UINT64_C(1) << (v % 64);
    }
    for (size_t i = 0; i < 64; i++) xdc_summary_free(summaries + i);
    free(bindings);
    const bool finalized = ok && xdc_ir_finalize(&graph);
    size_t returned_tls = 0;
#if XXDECOMPILER_ENABLE_ARM
    if (finalized && a32_known && a32_image.tls_count) returned_tls = source_arm_tls(&graph, f, return_type);
#endif
    if (ok && (!finalized || !xdc_ir_analyze(&graph, 0) || (a64_path && f->msvc_c && !source_joined_frame(&graph)))) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error ? graph.error : "source graph analysis");
        ok = false;
    }
#if XXDECOMPILER_ENABLE_X86
    /* Words pushed in a loop have an address once the loop's SP has. */
    if (ok && x64 && !x86_16 && width == 32 && f->msvc_c && f->c_object_model) (void)xdc_stack_fold_phis(&graph, XDC_X64_SP, width);
    if (ok && x64 && !x86_16 && !f->machine && f->msvc_c && f->c_object_model && f->dialect == XXDECOMPILER_SOURCE_DISPLAY &&
        !f->raw_pcode && !source_return_address(&graph, width)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error ? graph.error : "return address read");
        ok = false;
    }
    if (ok && x64 && !f->machine && f->msvc_c && f->c_object_model && !source_unread_arguments(f, &graph, x86_16 ? 16 : width)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error ? graph.error : "source graph analysis");
        ok = false;
    }
#endif
    /* ECX (x64 also R8..R11) is no result under any convention, and what it
     * holds at a return is asked only as "is it the caller's own value". */
    if (ok && x64 && !f->machine && f->msvc_c && !xdc_demand_simplify(&graph, width == 64 ? UINT64_C(0xf02) : UINT64_C(2), width != 16)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error ? graph.error : "source graph analysis");
        ok = false;
    }
    if (ok && f->msvc_c && !f->machine && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS && !source_x64_variadic(&graph, f)) {
        source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "dataflow", "resource-limit", "unread arguments");
        ok = false;
    }
#if XXDECOMPILER_ENABLE_ARM
    size_t callee_kept[64];
    bool callees_kept = false;
    if (ok && risc && !xdc_risc_confirm(&risc_image, &graph)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "switch", "a switch entered below its range check");
        ok = false;
    }
    xdc_risc_image_free(&risc_image);
    if (ok && !risc && !f->machine && (a64_known || a32_known) && f->c_object_model) {
        const source_bodies bodies = {.a32 = a32_known ? &a32_image : NULL, .a64 = a64_known ? &a64_image : NULL, .address = f->image_address, .size = f->image_size};
        callees_kept = true;
        if (!source_arm_selects(&graph) || !source_arm_leftovers(&bodies, &graph, f, callee_kept)) {
            source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "dataflow", "resource-limit", "unread arguments");
            ok = false;
        }
    }
    /* Without a stated end the view runs on over other functions, and so may a
     * genuine table of them: Microsoft's, whose switches never keep addresses. */
    if (ok && !risc && (a64_known || a32_known) && f->code_size_stated) {
        const xdc_arm64_code image = {f->image_code, f->image_valid, f->image_size, f->image_address, f->readonly_regions, f->readonly_count, .this_functions = f->this_functions, .this_function_count = f->this_function_count, .cplusplus = f->cplusplus};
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
    if (ok && f->c_object_model && (f->family == XXDECOMPILER_FAMILY_MIPS || f->family == XXDECOMPILER_FAMILY_SPARC))
        source_stack_or_index(&graph, width);
    /* The function's own variable arguments: the area they lie in becomes
     * what va_start gives, and the arguments before it the declared ones. */
    int32_t variadic_area = 0;
    bool variadic_scratch = false;
    const bool variadic = ok && f->msvc_c && !f->raw_pcode && (f->infer_signature ? own.frame_address : f->variadic) && f->variadic_area != -1;
    if (variadic) {
        const char *problem = NULL;
        xdc_variadic places;
        if (!source_variadic_places(f, x86_16, risc, &own, &places)) problem = "variable arguments of this processor";
        else if (xdc_variadic_apply(&graph, &places, &problem)) {
            if (places.none) {
                xxdecompiler_source_function known = *f;
                known.variadic_area = -1;
                if (f->infer_signature) known.variadic = false;
                xdc_ir_graph_free(&graph);
                return source_decompile(&known, options, r, hints, hint_count, stack_formals);
            }
            variadic_area = (int32_t)places.area;
            source_variadic_contract(f, &places, &own);
            /* No C function returns the address of its own arguments: that
             * register is a leftover, and the floating one may be the result. */
            if (places.result_is_area && f->infer_signature) {
                own.result_bits = 0;
                if (x64 && !x86_32 && own.returns) own.float_bits = own.float_beside;
                variadic_scratch = true;
            } else if (f->infer_signature && own.result_bits && own.float_beside && places.result_used)
                problem = "RAX and XMM0 both hold what may be the result";
            /* At this point the stack formals are separate, including on
             * the second pass over an inferred signature. A variadic x86
             * __cdecl prototype cannot describe additional register inputs. */
            if (x86_32 && !f->infer_signature && f->parameter_count)
                problem = "register inputs cannot be parameters of a variadic __cdecl function";
            else if (!f->infer_signature && (places.area != f->variadic_area || !source_variadic_offset(f, stack_formals, types, &places, &variadic_offset))) problem = "the arguments before the variable ones do not reach them";
        }
        if (problem) {
            char text[200];
            snprintf(text, sizeof(text), "the body takes the address of its incoming argument area (variadic): %s", problem);
            source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", text);
            ok = false;
        }
    }
    /* Calls through pointers loaded from import slots. */
    if (ok && f->msvc_c && !f->raw_pcode && f->import_slot_count) {
        bool again = false;
        const xxdecompiler_status status = source_with_import_calls(&graph, f, options, r, hints, hint_count, stack_formals, &again);
        if (again) return status;
        ok = status == XXDECOMPILER_OK;
    }
    for (size_t i = 0; ok && x64 && i < graph.node_count; i++) {
        const xdc_ir_node *n = graph.nodes + i;
        if (n->op != XDC_IR_CALL || !n->indirect_call || n->block == XDC_IR_NONE || !graph.blocks[n->block].reachable) continue;
        for (size_t k = 0; ok && k < f->indirect_call_count; k++)
            if (f->indirect_calls[k].stack_unproven && f->indirect_calls[k].address == n->origin.address) {
                const uint64_t target = f->import_slot_count ? xdc_import_called(&graph, n->inputs[n->input_count - 1], f->import_slots, f->import_slot_count) : 0;
                char message[180];
                if (target)
                    snprintf(message, sizeof(message), "an indirect call's arguments on the stack are not proven (0x%" PRIx64 ") at 0x%" PRIx64
                             ", specify --prototype ...@0x%" PRIx64, target, n->origin.address, target);
                else
                    snprintf(message, sizeof(message), "an indirect call's arguments on the stack are not proven at 0x%" PRIx64
                             ", specify --prototype ...@0x%" PRIx64, n->origin.address, n->origin.address);
                source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", message);
                r->detail.has_instruction = true;
                r->detail.instruction_address = n->origin.address;
                r->byte_offset = (uint32_t)(n->origin.address - f->address);
                ok = false;
            }
    }
    if (ok && !xdc_readonly_apply_slots(&graph, f->readonly_regions, f->readonly_count, region_width, 0, f->function_slot, f->data_context, &region_error)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "immutable-memory", region_error);
        ok = false;
    }
#if XXDECOMPILER_ENABLE_X86
    if (ok && windows && f->msvc_c && !f->machine && f->image_code && f->readonly_count && !f->raw_pcode && f->indirect_call_count < 64) {
        xxdecompiler_source_indirect_call sites[64];
        xxdecompiler_source_parameter params[64];
        size_t count = f->indirect_call_count;
        for (size_t k = 0; k < count; k++) sites[k] = f->indirect_calls[k];
        for (size_t i = 0; i < graph.node_count && count < 64; i++) {
            const xdc_ir_node *n = graph.nodes + i;
            if (n->op != XDC_IR_CALL || !n->indirect_call || n->name || n->block == XDC_IR_NONE || !graph.blocks[n->block].reachable) continue;
            bool stated = false;
            for (size_t k = 0; k < count; k++) stated = stated || sites[k].address == n->origin.address;
            if (!stated && source_win64_float_table(f, &graph, n, sites + count, params + count)) count++;
        }
        if (count > f->indirect_call_count) {
            xxdecompiler_source_function typed = *f;
            typed.indirect_calls = sites;
            typed.indirect_call_count = count;
            xdc_ir_graph_free(&graph);
            return source_decompile(&typed, options, r, hints, hint_count, stack_formals);
        }
    }
#endif
    if (ok && f->msvc_c && !f->raw_pcode && f->static_got_size && !xdc_bind_static_formats(&graph, f)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error ? graph.error : "static format reference");
        ok = false;
    }
    /* The variable arguments of calls, from their formats. */
    if (ok && f->msvc_c && !f->raw_pcode && source_has_variadic(f)) {
        bool again = false;
        const xxdecompiler_status status = source_with_call_arguments(&graph, f, options, r, hints, hint_count, stack_formals, false, &again);
        if (again) return status;
        ok = status == XXDECOMPILER_OK;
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
    const unsigned stack_argument_start = risc ? xdc_risc_stack_start(risc, width) : a32_known || a64_known ? 0 : x86_16 ? narrow_first : width / 8;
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
        if (risc && risc->doubles && width == 64) contract.redzone_bytes = 288, contract.redzone_calls = true; /* PowerPC64 saves registers before it allocates. */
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
        for (size_t j = 0; windows && f->infer_signature && j < 12 && indexable_count < 64; j++)
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, 0x28 + 8 * j, 8};
        /* System V inference: the words the body's own scan found it reading
         * above its return address (incoming SP + 8 + 8j) are stack formals.
         * Six integer registers leave ten entries in a sixteen-parameter record. */
        for (size_t j = 0; x64 && !x86_32 && !x86_16 && !windows && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && f->msvc_c && own_known && f->infer_signature &&
                           j < own.stack_slots && j < 10 && indexable_count < 64;
             j++) {
            const bool extended = (own.x87_slots >> j) & 1;
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, 8 + 8 * j, extended ? 16 : 8};
            if (extended) j++;
        }
        if (x86_32 && !x86_16 && f->msvc_c && f->infer_signature && own_known && own.stack_slots >= 2) {
            own.wide_slots |= source_x86_extended_inputs(&graph, &own);
            unsigned pairs = source_x86_switch_pairs(&graph, &own);
            if (!pairs && !f->machine && !f->cplusplus && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC)
                pairs = source_x86_comparison_switch(&graph, &own, &comparison_scratch, &comparison_ambiguous);
            own.wide_slots |= pairs;
            own.integer_pairs |= pairs;
            unsigned_pairs |= pairs;
        }
        if (division_imports && f->infer_signature && own_known) {
            unsigned pairs = source_x86_division_pairs(&graph, &own, &unsigned_pairs);
            own.wide_slots |= pairs;
            own.integer_pairs |= pairs;
        }
        /* ARM keeps the return address in a register. Both ABIs start
         * their stacked arguments at the incoming SP. */
        for (size_t j = 0; a32_known && f->infer_signature && j < 12 && indexable_count < 64; j++)
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, 4 * j, 4};
        uint64_t next_arg = stack_argument_start;
        for (size_t j = 0; j < a64_stack_slots && indexable_count < 64; j++) {
            const uint64_t size = packed_formals ? a64_stack_bits[j] / 8 : width / 8;
            next_arg = (next_arg + size - 1) & ~(size - 1);
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, next_arg, size};
            next_arg += size;
        }
        /* x86 inference: one object per argument, including all its words. */
        uint64_t argument16_offset = narrow_first;
        for (unsigned j = 0; j < arguments16.count && indexable_count < 64; j++) {
            const unsigned size = arguments16.bytes[j] ? arguments16.bytes[j] : 2;
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, argument16_offset, size};
            argument16_offset += size;
        }
        for (size_t j = 0; !arguments16.count && x86_32 && f->infer_signature && j < own_limit && indexable_count < 64; j++) {
            const unsigned words = x86_16 ? source_x86_real_float_words(&own, (unsigned)j) : (own.wide_slots >> j & 1) ? 2 : 0;
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, narrow_first + narrow_slot * j, (words ? words : 1) * narrow_slot};
            if (words) j += words - 1;
        }
        /* Explicit stack formals: caller-area objects relative to incoming SP. */
        uint64_t packed_at = 0;
        for (size_t k = 0; stack_formals && k < stack_formals->count && indexable_count < 64; k++) {
            const xxdecompiler_source_parameter *formal = stack_formals->items[k];
            xdc_type_id formal_type = source_formal_type(formal, types, width);
            const xdc_type_node *type = formal_type != XDC_TYPE_NONE ? xdc_type_get(types, formal_type) : NULL;
            bool memory = !windows && !x86_32 && !a32_known && !a64_known && type && type->sized && type->size && type->size <= 256 &&
                          ((type->kind == XDC_TYPE_FLOAT && type->float_format == XDC_FLOAT_X87_80) || type->kind == XDC_TYPE_STRUCT || type->kind == XDC_TYPE_UNION);
            /* x86-32: any scalar or record fits whole 4-byte slots. */
            bool x86_formal = (x86_32 || a32_known) && type && type->sized && type->size &&
                              (type->size <= 64 || (x86_16 && stack_formals->structure16_bytes && type->size == stack_formals->structure16_bytes[k])) &&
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
            formal_offsets[k] = stack_argument_start + slot_bytes * (uint64_t)(formal->register_index - XXDECOMPILER_SOURCE_X64_STACK0);
            if (risc && graph.big_endian && type->size < slot_bytes) {
                formal_offsets[k] += slot_bytes - type->size;
                slot_bytes = type->size;
            }
            if (packed_formals) {
                slot_bytes = type->size;
                formal_offsets[k] = (packed_at + slot_bytes - 1) & ~(slot_bytes - 1);
                packed_at = formal_offsets[k] + slot_bytes;
            }
            indexable[indexable_count++] = (xdc_ir_object){XDC_IR_NONE, formal_offsets[k], (type->size + slot_bytes - 1) & ~(slot_bytes - 1)};
        }
        contract.objects = indexable;
        contract.object_count = indexable_count;
        contract.defer_indexed = f->c_object_model;
        contract.home_bytes = windows ? 32 : risc && risc->link ? risc->link - width / 8 : 0; /* PowerPC: where the return address is saved. */
        contract.return_address = x64 && !x86_16 && !f->machine && f->msvc_c;
        contract.reuse_storage = (x64 || a64_known || a32_known) && f->msvc_c;
        contract.tail_calls = a32_known || (a64_known && !risc) || own_known || contract.redzone_calls;
        contract.unbalanced_returns = f->dialect == XXDECOMPILER_SOURCE_DISPLAY && !a32_known;
        const bool dynamic = f->msvc_c && f->c_object_model && !f->machine && !f->cplusplus &&
                             ((x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS) ||
                              ((f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX || f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN) &&
                               ((x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV) || (a64_known && !risc))));
        if (dynamic && !xdc_stack_alloca(&graph, &contract)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error);
            ok = false;
        }
        if (ok && x86_32 && !x86_16 && f->msvc_c && f->c_object_model && !f->machine && !source_paired_countdown(&graph)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error);
            ok = false;
        }
        bool stack_ok = ok && xdc_stack_analyze(&graph, contract, &stack);
        if (stack_ok && contract.dynamic_sp) source_dynamic_calls(f, &graph, contract.dynamic_sp);
        if (stack_ok && x64 && !x86_16 && f->msvc_c && f->c_object_model && !f->machine && source_local_pointer(&graph, &stack)) {
            /* The newly direct accesses must pass all allocation and
             * lifetime checks before object recovery. */
            xdc_stack_free(&stack);
            if (!xdc_ir_refresh(&graph)) {
                source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error);
                ok = false;
            } else stack_ok = xdc_stack_analyze(&graph, contract, &stack);
        }
        if (ok && stack_ok && windows && !source_context_returns(&graph, &stack)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "setjmp", "setjmp may return twice with changed memory");
            ok = false;
        }
        if (ok && !stack_ok) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "memory-recovery", "stack-allocation", stack.error ? stack.error : "stack allocation proof");
            ok = false;
        }
    }
#if XXDECOMPILER_ENABLE_X86
    if (ok && (x86_32 || windows) && !x86_16 && !f->machine && variadic_area > 0 && !source_x86_list_order(&graph, &stack, windows)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "graph-analysis", graph.error);
        ok = false;
    }
    if (ok && windows && variadic_area)
        for (size_t i = 0; i < graph.node_count; i++) {
            const xdc_ir_node *n = graph.nodes + i;
            if (!source_win64_list_argument(&graph, &stack, n)) continue;
            source_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "unbound-va-list", "va_list in the fifth argument slot is missing from the call prototype");
            r->detail.has_instruction = true;
            r->detail.instruction_address = n->origin.address;
            r->byte_offset = (uint32_t)(n->origin.address - f->address);
            ok = false;
            break;
        }
    if (ok && x64 && f->msvc_c && !f->machine && f->dialect == XXDECOMPILER_SOURCE_DISPLAY) {
        bool unresolved = false;
        if (!source_unsigned_double(&graph, f, &stack, x86_32 && f->infer_signature ? &unsigned_pairs : NULL, &unresolved)) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", unresolved ? "cannot recover the indexed floating conversion table" : graph.error);
            ok = false;
        }
        if (x86_32) {
            own.integer_pairs |= unsigned_pairs;
            own.float_slots &= ~unsigned_pairs;
        }
    }
#endif
    static const unsigned windows_arguments[] = {XDC_X64_XMM0, XDC_X64_XMM0 + 1, XDC_X64_XMM0 + 2, XDC_X64_XMM0 + 3,
                                                 1, 2, 8, 9, XDC_X64_XMM0 + 4, XDC_X64_XMM0 + 5};
    /* Large Win64 functions may be tried with several sets of callees.
     * Reject a provably missing branch input before proving local objects
     * for each version. The full inference still checks every other root. */
    if (ok && windows && f->msvc_c && !f->machine && f->infer_signature && graph.node_count >= 4096) {
        const xdc_signature_contract probe = {.argument_registers = windows_arguments, .argument_count = f->x64_vectorcall ? 10u : 8u};
        xdc_signature bad;
        if (xdc_signature_bad_branch(&graph, &probe, &bad)) {
            source_signature_error(f, &graph, &bad, r);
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
        uint64_t slot = (packed_formals || risc) ? formal_offsets[k] : stack_argument_start + width / 8 * (uint64_t)(formal->register_index - XXDECOMPILER_SOURCE_X64_STACK0);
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
    /* Private-memory lowering can append nodes without extending the stack proof. */
    const size_t stack_access_count = stack.accesses ? graph.node_count : 0;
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
                /* Nor may this body reach what lies between by itself: the index
                 * then means those bytes too, which are no part of the object. */
                for (size_t q = 0; q < graph.node_count && !nearer; q++)
                    nearer = stack.accesses[q].allocated && ((stack.accesses[q].offset - stack.accesses[i].object_offset) & mask) < gap;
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
    if (ok && comparison_ambiguous) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "ambiguous result after paired switch comparisons");
        ok = false;
    }
    if (ok && (f->infer_signature || f->infer_return_type)) {
        static const unsigned arguments[] = {0, 1, 2, 3, 4, 5, 6, 7};
        static const unsigned x64_arguments[] = {7, 6, 2, 1, 8, 9};
        /* Inferred x64 signatures also consider scalar SSE arguments XMM0..7. */
        static const unsigned x64_mixed_arguments[] = {
            XDC_X64_XMM0, XDC_X64_XMM0 + 1, XDC_X64_XMM0 + 2, XDC_X64_XMM0 + 3, XDC_X64_XMM0 + 4, XDC_X64_XMM0 + 5, XDC_X64_XMM0 + 6, XDC_X64_XMM0 + 7, 7, 6, 2, 1, 8, 9};
        static const char *const names[] = {"param_1", "param_2", "param_3",  "param_4",  "param_5",  "param_6",  "param_7",
                                            "param_8", "param_9", "param_10", "param_11", "param_12", "param_13", "param_14",
                                            "param_15", "param_16"};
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
        /* A scan that follows a PLT entry sees an indirect jump and loses
         * its result. The lifted tail call has the actual prototype. Require
         * XMM0 to carry a consistent floating result on every returning path. */
        if (x64 && !x86_32 && !f->machine && f->msvc_c && f->infer_signature && own_known && f->flow_override_count) {
            for (size_t i = 0; i < graph.node_count; i++) {
                const xdc_ir_node *n = graph.nodes + i;
                if (n->op != XDC_IR_CALL || !n->name || n->type.kind != XDC_IR_FLOAT || n->block >= graph.block_count ||
                    !graph.blocks[n->block].reachable || graph.blocks[n->block].terminator != XDC_IR_RETURN) continue;
                xdc_ir_type fp;
                if (xdc_fp_return_type(&graph, XDC_X64_XMM0, NULL, &fp, NULL)) {
                    own.returns = true;
                    own.result_bits = 0;
                    own.float_bits = fp.bits;
                }
                break;
            }
        }
        if (x64 && f->infer_signature && !f->infer_return_type) {
            contract.argument_registers = x64_mixed_arguments;
            contract.argument_count = 14;
        }
        contract.display_inputs = (x64 || a64_known || a32_known) && f->dialect == XXDECOMPILER_SOURCE_DISPLAY;
        static const unsigned a64_mixed_arguments[] = {XDC_A64_V0, XDC_A64_V0 + 1, XDC_A64_V0 + 2, XDC_A64_V0 + 3, XDC_A64_V0 + 4, XDC_A64_V0 + 5, XDC_A64_V0 + 6, XDC_A64_V0 + 7, 0, 1, 2, 3, 4, 5, 6, 7};
        static const unsigned o32_arguments[] = {XDC_A64_V0, XDC_A64_V0 + 1, 0, 1, 2, 3};
        unsigned indirect_arguments[16];
        if (a64_known) {
            contract.argument_registers = a64_mixed_arguments;
            if (a64_indirect) {
                /* The proof tracks at most 16 inputs. V7 is unused here. */
                memcpy(indirect_arguments, a64_mixed_arguments, sizeof(indirect_arguments));
                indirect_arguments[7] = 8;
                contract.argument_registers = indirect_arguments;
            }
            contract.argument_count = 16;
            contract.preserved_registers |= (risc ? (uint64_t)risc->preserved_float : UINT64_C(0xff00)) << XDC_A64_V0;
            if (risc) contract.return_register = risc->result;
            contract.argument_result = (risc && !risc->result) || a64_pointer;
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
            /* One that only jumps on through a pointer has the result of a call through one. */
            a32_result = (xdc_ir_type){own.returns || own.result_bits ? (real ? own.float_bits : own.result_bits) : 0, real ? XDC_IR_FLOAT : XDC_IR_INTEGER, false, 0, false};
            if (returned_tls) a32_result = (xdc_ir_type){32, XDC_IR_POINTER, false, 32, true};
            contract.settled = &a32_result;
            contract.return_register = real ? XDC_A32C_D0 : 0;
        }
        unsigned esi_arguments[9] = {0};
        /* x86-32 cdecl: no argument registers; EBX, EBP, ESI, EDI preserved. */
        if (x86_32) {
            contract.argument_registers = arguments;
            contract.argument_count = 0;
            contract.preserved_registers = f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM ? source_watcom_preserved(&own, x86_16) : x86_16 ? UINT64_C(0x1e0) : UINT64_C(0xe8);
            if (f->machine) contract.preserved_registers = xdc_source_machine_preserved(f);
            /* The result is in ST0: no register that a call leaves undefined is one. */
            static const xdc_ir_type nothing = {0};
            if (own_x87) contract.return_register = XDC_X64_XMM0, contract.settled = &nothing;
            if (own_esi) contract.preserved_registers &= ~(UINT64_C(1) << SOURCE_X86_ESI);
            /* A result in ST0 leaves Watcom's EAX like any other register. */
            if (own_x87 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && !own.gpr_bits[0]) contract.preserved_registers |= 1;
            /* A result in (E)DX:(E)AX uses what its high half is computed from. */
            if (!own_x87 && !f->machine && f->msvc_c && own_known && own.result_bits == 16 * narrow_slot) contract.return_high = 2;
            /* __fastcall and __vectorcall: what the body itself reads. */
            static const unsigned fast_arguments[] = {1, 2, XDC_X64_XMM0, XDC_X64_XMM0 + 1, XDC_X64_XMM0 + 2, XDC_X64_XMM0 + 3, XDC_X64_XMM0 + 4, XDC_X64_XMM0 + 5};
            if (!x86_16 && (own.gpr_bits[1] || own.gpr_bits[2] || own.xmm_bits[0] || own.xmm_bits[1] || own.xmm_bits[2] || own.xmm_bits[3])) {
                contract.argument_registers = fast_arguments;
                contract.argument_count = f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL ? 8 : 2;
            }
            if (own_abi == XXDECOMPILER_SOURCE_ABI_X86_BORLAND || own_abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM) {
                unsigned count;
                contract.argument_registers = source_x86_registers(own_abi, &count);
                contract.argument_count = source_x86_register_count(own_abi, own.gpr_bits, &own);
            }
            if (f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && own_known) {
                /* A caller clearing AH confirms the AL-only result. */
                static const xdc_ir_type byte_result = {8, XDC_IR_INTEGER, false, 0, false};
                if (x86_16 && own.result_bits == 8 && !own_x87) contract.settled = &byte_result;
                /* A pointer argument stepped in its register is one C variable. */
                contract.mixed_arguments = true;
                if (own.result_bits == 16 * narrow_slot) contract.return_high = 2;
                /* EAX as it came is the low half of a 64-bit result (CDQ; RET). */
                if (own.result_bits == 16 * narrow_slot) contract.argument_result = true;
                /* Neither is the argument a body puts back there (return s). */
                if (own.result_bits == 32 && own.result_made && !x86_16) contract.argument_result = true;
                /* Behind a jump table the scan proves no save; the graph follows the table. */
                if (own.path_lost && !x86_16) contract.preserved_registers = own.result_bits == 64 ? 0xea : 0xee;
                if (own.saved & 1) contract.preserved_registers |= 1;
            }
            if (own_esi) {
                esi_arguments[0] = SOURCE_X86_ESI;
                for (size_t i = 0; i < contract.argument_count && i < 8; i++) esi_arguments[1 + i] = contract.argument_registers[i];
                /* Those the retry below may add. */
                for (size_t i = contract.argument_count; f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && i < 4; i++) esi_arguments[1 + i] = contract.argument_registers[i];
                contract.argument_registers = esi_arguments;
                contract.argument_count++;
                if (own_esi && own.path_lost) contract.preserved_registers &= ~(UINT64_C(1) << SOURCE_X86_ESI);
            }
        }
        /* System V: PUSH RAX only moves the stack pointer by a word. What the
         * caller left in RAX is no argument, so a slot holding it and never
         * read is like a saved register's. */
        if (own_known && !x86_32 && !windows) contract.preserved_registers |= 1;
        /* Microsoft x64: positions 1..4 in XMM0..3 or RCX, RDX, R8, R9.
         * __vectorcall also passes scalar FP positions 5..6 in XMM4..5. */
        if (windows) {
            contract.argument_registers = windows_arguments;
            contract.argument_count = f->x64_vectorcall ? 10 : 8;
            contract.preserved_registers = (UINT64_C(0xf0e8) | (UINT64_C(0x3ff) << (XDC_X64_XMM0 + 6)) | (UINT64_C(0x3ff) << (XDC_X64_XMM_HIGH0 + 6)));
        }
        contract.neutral_types = x64 && !f->machine && f->msvc_c; /* Another processor's body also comes here as x86-32. */
        signature.failed_value = XDC_IR_NONE;
        signature.failed_register = UINT32_MAX;
        static const xdc_ir_type no_result = {0};
        contract.neutral_arguments = f->msvc_c && width == 64;
        if (a64_indirect || (own.copy_result_ambiguous && f->infer_signature)) contract.settled = &no_result;
        const bool catch_epilogue = windows && f->cplusplus && f->infer_signature && f->x64_catch_epilogue;
        if ((variadic_scratch || comparison_scratch || catch_epilogue) && !contract.settled) contract.settled = &no_result;
        if (x86_16 && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && f->infer_signature && !contract.settled &&
            !contract.return_high && own.gpr_bits[0] && source_watcom_conditional_status(&graph, f))
            contract.settled = &no_result;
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
            static const xdc_ir_type success = {8, XDC_IR_INTEGER, false, 0, false};
            if (x64 && width == 64 && f->msvc_c && !f->machine && !contract.settled && !own.float_bits && source_compare_exchange_success(&graph))
                contract.settled = &success;
            contract.keep_result = own.result_bits != 0;
            if (x64 && f->msvc_c && !f->machine && !x86_16) {
                contract.partial_temporaries = contract.preserved_registers;
                for (size_t i = 0; i < contract.argument_count; ++i)
                    if (contract.argument_registers[i] < 64) contract.partial_temporaries &= ~(UINT64_C(1) << contract.argument_registers[i]);
                if (f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC || f->abi == XXDECOMPILER_SOURCE_ABI_X86_CDECL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_STDCALL)
                    contract.partial_temporaries |= 6; /* ECX and EDX in a stack calling convention. */
            }
            contract.plain_arguments = own_known;
            contract.transfer_temporaries = x64 && f->msvc_c && !f->machine && !f->cplusplus && f->infer_signature && !own_x87 &&
                                            !(own.result_fresh & (contract.return_high ? 5 : 1));
            contract.stored_result = f->msvc_c && !f->machine && !f->cplusplus && !x86_16 && (x64 || (a64_known && !risc));
            contract.call_result_temporary = f->msvc_c && !f->machine && !f->cplusplus && !x86_16 && (x86_32 || x64) && !risc && cookie_import && !cookie_preserves_result;
            /* With no ABI argument in RAX, an exit that leaves its entry
             * value supplies no result. Treat a separate vector loop exit
             * like an edge to that same RET, even if it leaves a count. */
            contract.empty_return = x64 && width == 64 && f->msvc_c && !f->machine && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV &&
                                    !f->cplusplus && own_known && own.complete && own.returns && !own.result_bits && !own.float_bits && !own.result_unsure;
            /* Not for another processor's body lifted into this graph: its
             * frames are not all read right yet, and this refusal kept one
             * away (M68K without register variables, l_matmul). */
            contract.carried_result = !f->machine;
            contract.word_pointer = f->msvc_c && x64 && !x86_32 && width == 64;
            ok = xdc_signature_infer(&graph, &contract, &signature);
            if (!ok && contract.return_high == 2 && signature.failed_register == 2 && x86_32 && !own.gpr_bits[2] && !own.high_popped) {
                /* The high half keeps bits the caller left in (E)DX: scratch,
                 * and the result is (E)AX alone. */
                xdc_signature_contract narrow = contract;
                xdc_signature low = {0};
                narrow.return_high = 0;
                low.failed_value = XDC_IR_NONE;
                low.failed_register = UINT32_MAX;
                if (xdc_signature_infer(&graph, &narrow, &low)) signature = low, own.result_bits = 8 * narrow_slot, ok = true;
            }
            if (!ok && x86_32 && !contract.mixed_arguments && signature.error && !strcmp(signature.error, "conflicting argument type demands")) {
                /* A pointer in one place and a number in another: a C integer. */
                contract.mixed_arguments = true;
                ok = xdc_signature_infer(&graph, &contract, &signature);
            }
            const xdc_ir_type nothing = {0};
            const bool untouched = x86_32 && !x86_16 && own_known && own.complete && own.returns && !own.result_bits && !own.float_bits && !own.x87_result && !own.x87_unknown;
            /* What the other paths leave is then what they last worked with. */
            const bool none = f->msvc_c && own_known && !x86_16 && own.returns && own.no_result && !(x86_32 && ((own.x87_unknown && f->abi != XXDECOMPILER_SOURCE_ABI_X86_WATCOM) || own.gpr_bits[0]));
            if (!ok && signature.error &&
                (((untouched || none) && !strcmp(signature.error, "cyclic scalar return representation")) ||
                 (none && (!strcmp(signature.error, "undefined scalar return representation") || !strcmp(signature.error, "conflicting scalar return representations"))))) {
                /* Some path returns EAX as it came: no result, as its callers see it. */
                contract.settled = &nothing;
                ok = xdc_signature_infer(&graph, &contract, &signature);
                contract.settled = NULL;
            }
            if (!ok && x86_32 && !x86_16 && own_known && own.complete && own.result_bits == 32 && !signature.failed_register &&
                (f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC || f->abi == XXDECOMPILER_SOURCE_ABI_X86_STDCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL)) {
                /* These conventions pass nothing in EAX: a result that holds
                 * what was in it is narrower than the register. */
                static const xdc_ir_type narrow[] = {{16, XDC_IR_INTEGER, false, 0, false}, {8, XDC_IR_INTEGER, false, 0, false}};
                for (unsigned k = 0; !ok && k < 2; k++) {
                    contract.settled = narrow + k;
                    ok = xdc_signature_infer(&graph, &contract, &signature);
                }
                contract.settled = NULL;
            }
            /* Watcom: whatever the graph, which follows jump tables, demands of
             * an argument register at the entry is an argument, and so are
             * those before it. */
            for (unsigned more = 0; !ok && x86_32 && own_known && f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM && more < 4; more++) {
                unsigned count, position = 0;
                const unsigned *order = source_x86_registers(f->abi, &count);
                while (position < count && order[position] != signature.failed_register) position++;
                if (position < count && (own.saved >> signature.failed_register & 1)) {
                    /* What the caller left in a register the body saves is no
                     * part of the result: one it shows up in is narrower. */
                    static const xdc_ir_type narrow[] = {{16, XDC_IR_INTEGER, false, 0, false}, {8, XDC_IR_INTEGER, false, 0, false}};
                    for (unsigned k = 0; !ok && own.result_bits == 32 && k < 2; k++) {
                        contract.settled = narrow + k;
                        ok = xdc_signature_infer(&graph, &contract, &signature);
                    }
                    contract.settled = NULL;
                    break;
                }
                if (position == count || position + own_esi < contract.argument_count) break;
                contract.argument_count = position + 1 + own_esi;
                ok = xdc_signature_infer(&graph, &contract, &signature);
            }
            if (!ok && (risc || a64_known || (own_known && !x86_32)) && own.returns && own.float_bits && !own.result_bits) {
                /* The result is the floating one; a0 (X0, RAX) is scratch. */
                xdc_signature_contract plain = contract;
                xdc_signature floating = {0};
                plain.return_register = risc ? xdc_risc_float_return(risc, own.float_bits) : a64_known ? XDC_A64_V0 : XDC_X64_XMM0;
                plain.keep_result = true;
                floating.failed_value = XDC_IR_NONE;
                floating.failed_register = UINT32_MAX;
                if (xdc_signature_infer_fp_chosen(&graph, &plain, (xdc_ir_type){own.float_bits, XDC_IR_FLOAT, false, 0, false}, &floating)) signature = floating, ok = true;
            }
            if (ok && x86_32 && own.result_bits == 16 * narrow_slot && signature.return_type.bits) signature.return_type = (xdc_ir_type){16 * narrow_slot, XDC_IR_INTEGER, own.signed_pair, 0, false};
            if (ok && risc && width == 32 && own.result_bits == 64 && signature.return_type.bits) signature.return_type = (xdc_ir_type){64, XDC_IR_INTEGER, false, 0, false};
            /* Microsoft x64: with no integer result, a proven XMM0 floating
             * result is the return value. */
            /* RAX a floating result only passes through is none itself. */
            const bool own_float = (windows || !x86_32) && (own_known || a64_known) && own.returns && own.float_bits && !own.result_bits;
            const unsigned float_register = risc ? xdc_risc_float_return(risc, own.float_bits) : a64_known ? XDC_A64_V0 : XDC_X64_XMM0;
            if (ok && !a64_indirect && (windows || own_xmm || a64_known || (own_known && !x86_32)) && (!signature.return_type.bits || own_float)) {
                xdc_memory memory = {0};
                xdc_ir_type inferred_fp = {0};
                const char *error = NULL;
                bool proved = xdc_memory_init_with_frames(&memory, &graph, objects.memory, objects.memory_count, stack.has_frame ? &stack.frame : NULL,
                                                          stack.has_frame ? 1u : 0u, 1000000) &&
                              xdc_fp_return_type(&graph, float_register, &memory, &inferred_fp, &error) && inferred_fp.kind == XDC_IR_FLOAT;
                xdc_memory_free(&memory);
                /* A zero has every width: the body's other results have only this one. */
                if (proved && a64_known && own.complete && own.float_bits == 32) inferred_fp.bits = 32;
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
                    if (variadic_scratch || catch_epilogue) fp_contract.settled = NULL;
                    fp_contract.keep_result = own.float_bits != 0;
                    fp_contract.transfer_temporaries = x64 && f->msvc_c && !f->machine && !f->cplusplus && f->infer_signature && !(own.result_fresh & 2);
                    if (xdc_signature_infer_fp_chosen(&graph, &fp_contract, inferred_fp, &fp)) signature = fp;
                    else if (own_float && !x86_32 && (risc || a64_known) && own.complete && !signature.return_type.bits) {
                        /* The body does leave a result there, though not one that
                         * can be shown: no function without one. */
                        signature = fp;
                        ok = false;
                    }
                }
            }
        }
        if (ok && own_x87 && !x86_32) signature.return_type = (xdc_ir_type){80, XDC_IR_FLOAT, false, 0, false};
        if (ok && f->msvc_c && !f->cplusplus && !f->machine && signature.return_type.bits == 64) {
            const bool real = signature.return_type.kind == XDC_IR_FLOAT;
            const bool pair = (width == 64 && (a64_known || (x64 && f->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV))) || (real && a32_known);
            const unsigned first = real ? (risc ? xdc_risc_float_return(risc, 64) : a32_known ? XDC_A32C_D0 : a64_known ? XDC_A64_V0 : XDC_X64_XMM0)
                                        : risc ? risc->result : 0;
            if (pair && source_paired_result(&graph, first, x64 && !real ? 2 : first + 1, real)) {
                signature.error = "a structure result in registers";
                ok = false;
            }
        }
        if (ok && own_x87 && x86_32) {
            /* Discard the provisional result conversion, then unwrap only
             * widening conversions. A real store and reload still rounds. */
            unsigned width_bits = 32;
            for (size_t b = 0; b < graph.block_count; b++) {
                if (!graph.blocks[b].reachable || graph.blocks[b].terminator != XDC_IR_RETURN) continue;
                xdc_ir_id v = graph.blocks[b].result != XDC_IR_NONE ? xdc_ir_resolve(&graph, graph.blocks[b].result) : XDC_IR_NONE;
                if (v != XDC_IR_NONE && graph.nodes[v].op == XDC_IR_FP_F_TO_F && graph.nodes[v].type.bits == 64 &&
                    graph.nodes[v].origin.address == graph.blocks[b].address)
                    v = xdc_ir_resolve(&graph, graph.nodes[v].inputs[1]);
                if (v != XDC_IR_NONE && graph.nodes[v].op == XDC_IR_FP_F_TO_F && graph.nodes[v].type.bits == 80)
                    v = xdc_ir_resolve(&graph, graph.nodes[v].inputs[1]);
                const unsigned bits = v == XDC_IR_NONE ? 64 : graph.nodes[v].type.bits;
                const bool extended = f->x87_extended && !x86_16 && f->dialect == XXDECOMPILER_SOURCE_DISPLAY;
                if (bits == 80 && extended) width_bits = 80;
                else if (bits != 32 && width_bits < 64) width_bits = 64;
            }
            signature.return_type = (xdc_ir_type){width_bits, XDC_IR_FLOAT, false, 0, false};
        }
        if (ok && f->msvc_c && own_known && !x86_16 && own.result_unsure && !signature.return_type.bits) {
            signature.error = "the result of the function it ends in is not known";
            ok = false;
        }
        if (!ok) {
            source_signature_error(f, &graph, &signature, r);
        } else {
            if (signature.parameter_count > 8) {
                source_objects_free(&objects);
                xdc_stack_free(&stack);
                xdc_ir_graph_free(&graph);
                return source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
            }
            xxdecompiler_source_parameter parameters[16];
            const size_t most = own_limit;
            size_t parameter_total = signature.parameter_count;
            if (arguments16.count) {
                if (signature.parameter_count) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "unexpected register beside a structure parameter");
                    ok = false;
                } else {
                    unsigned slot = XXDECOMPILER_SOURCE_X64_STACK0;
                    for (unsigned j = 0; j < arguments16.count; j++) {
                        parameters[j] = (xxdecompiler_source_parameter){slot, {XXDECOMPILER_TYPE_I2}, names[j]};
                        if (arguments16.bytes[j]) parameters[j].type = (xxdecompiler_source_type){.type_ref = structure16_type[j]};
                        slot += arguments16.bytes[j] ? arguments16.bytes[j] / 2 : 1;
                    }
                    parameter_total = arguments16.count;
                }
            } else if (x86_32) {
                /* Arguments occupy contiguous words after the near or far return address. */
                size_t stack_count = 0;
                size_t registers = 0;
                int register_at[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
                unsigned limit;
                const unsigned *order = source_x86_registers(own_abi, &limit);
                for (size_t k = 0; ok && k < signature.parameter_count; k++) {
                    unsigned reg = signature.parameters[k].reg, position = 4 + reg - XDC_X64_XMM0;
                    if (own_esi && reg == SOURCE_X86_ESI) {
                        parameters[registers] = (xxdecompiler_source_parameter){reg, source_inferred_type((xdc_ir_type){32, XDC_IR_INTEGER, false, 0, false}), names[registers]};
                        registers++;
                        continue;
                    }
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
                size_t integers = source_x86_register_count(own_abi, demanded, &own), floats = 0;
                for (size_t k = 4; k < 10; k++)
                    if (register_at[k] >= 0) floats = k - 3;
                for (size_t k = 0; ok && k < integers + floats && registers < 8; k++, registers++) {
                    size_t position = k < integers ? k : 4 + k - integers;
                    xdc_ir_type t = {k < integers ? 8u * narrow_slot : 64u, k < integers ? XDC_IR_INTEGER : XDC_IR_FLOAT, k < integers, 0, false};
                    if (register_at[position] >= 0) t = signature.parameters[register_at[position]].type;
                    /* As on x64, a register read whole is an argument that wide. */
                    if (f->msvc_c && own_known && position < 4 && t.kind == XDC_IR_INTEGER && t.bits < 8 * narrow_slot && own.gpr_bits[order[position]] >= 16) t.bits = 8 * narrow_slot;
                    parameters[registers] = (xxdecompiler_source_parameter){position < 4 ? order[position] : XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)position - 4,
                                                                            source_inferred_type(t), names[registers]};
                }
                /* What its return removes are its arguments, read or not. */
                const unsigned removed = f->msvc_c && !x86_16 && own.returns && own.stack_pop_known ? own.stack_pop / 4 : 0;
                if (ok && (removed + registers > most || (!f->machine && !x86_16 && own.stack_slots + registers > most))) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
                    ok = false;
                }
                for (size_t j = 0; ok && j + registers < most; j++) {
                    unsigned bits = j < removed ? 32 : 0;
                    if (f->msvc_c && j < own.stack_slots && own.stack_slots <= most) bits = 8 * narrow_slot;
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
                    unsigned floating = x86_16 ? 16 * source_x86_real_float_words(&own, (unsigned)j) : f->msvc_c ? source_floating_slot(&graph, &stack, 4 + 4 * j) : 0;
                    if (!floating && f->msvc_c && !x86_16 && (own.wide_slots >> j & 1)) {
                        if (own.integer_pairs >> j & 1) t.bits = 64, t.is_signed = !(unsigned_pairs >> j & 1);
                        else floating = 64;
                    }
                    if (!floating && f->msvc_c && !x86_16 && (own.float_slots & ~own.integer_slots) >> j & 1) floating = 32;
                    if (floating) t = (xdc_ir_type){floating, XDC_IR_FLOAT, false, 0, false};
                    /* A narrow result and an incoming slot used only at
                     * that width need no promotion to the slot size. */
                    else if (f->msvc_c && !f->machine && !x86_16 && own_known && source_slot_known(&own, (unsigned)j) && !(own.stack_written >> j & 1) &&
                             signature.return_type.kind == XDC_IR_INTEGER && (own.stack_bits[j] == 8 || own.stack_bits[j] == 16) && own.stack_bits[j] == signature.return_type.bits)
                        t.bits = own.stack_bits[j];
                    if (registers + stack_count >= sizeof(parameters) / sizeof(*parameters)) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
                        ok = false;
                        break;
                    }
                    parameters[registers + stack_count] =
                        (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)j, source_inferred_type(t), names[registers + stack_count]};
                    stack_count++;
                    if (t.bits > 8 * narrow_slot) j += t.bits / (8 * narrow_slot) - 1;
                }
                parameter_total = registers + stack_count;
                /* In a program of __cdecl or __stdcall functions, what only a
                 * push reads is no argument beside others on the stack. */
                if (ok && f->msvc_c && registers && stack_count && (f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC || f->abi == XXDECOMPILER_SOURCE_ABI_X86_CDECL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_STDCALL))
                    for (size_t k = 0; ok && k < limit; k++)
                        if (register_at[k] >= 0 && !(own.fresh_gpr >> order[k] & 1)) {
                            source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "non-argument register live-in");
                            ok = false;
                        }
            } else if (windows && !f->infer_return_type) {
                /* Positional: each used position k has one register (XMMk or
                 * the kth GPR); positions are contiguous from the first. */
                const unsigned positions = f->x64_vectorcall ? 6 : 4;
                int at[6] = {-1, -1, -1, -1, -1, -1};
                for (size_t i = 0; ok && i < signature.parameter_count; i++) {
                    unsigned reg = signature.parameters[i].reg;
                    int position = -1;
                    if (reg >= XDC_X64_XMM0 && reg < XDC_X64_XMM0 + positions) position = (int)(reg - XDC_X64_XMM0);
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
                while (count < positions && at[count] >= 0) count++;
                if (f->msvc_c && own_known) {
                    if (own.stack_slots && count < 4) count = 4;
                    for (size_t k = count; k < positions; k++)
                        if (at[k] >= 0) count = k + 1;
                }
                for (size_t k = count; ok && k < positions; k++)
                    if (at[k] >= 0) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "Windows argument positions are not contiguous");
                        ok = false;
                    }
                if (count > 4 && (own.stack_slots || at[4] < 0)) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "ambiguous vectorcall stack positions");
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
                /* The Windows ABI assigns positions even to unused parameters.
                 * Infer through the last proven stack read, retaining gaps as
                 * word arguments just like unused register positions. */
                size_t stack_count = 0;
                unsigned widths[12] = {0};
                for (size_t q = 0; ok && count == 4 && q < graph.node_count; q++) {
                    if (graph.nodes[q].op != XDC_IR_LOAD || !stack.accesses[q].indexed || graph.nodes[q].block == XDC_IR_NONE ||
                        !graph.blocks[graph.nodes[q].block].reachable)
                        continue;
                    uint64_t offset = stack.accesses[q].object_offset;
                    if (offset < 0x28 || offset >= 0x28 + 12 * 8 || offset % 8) continue;
                    size_t j = (size_t)((offset - 0x28) / 8);
                    if (widths[j] < graph.nodes[q].type.bits) widths[j] = graph.nodes[q].type.bits;
                    if (j >= stack_count) stack_count = j + 1;
                }
                for (size_t j = 0; j < stack_count; j++) {
                    xdc_ir_type t = {widths[j] <= 32 ? 32 : 64, XDC_IR_INTEGER, true, 0, false};
                    parameters[4 + j] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + 4 + (unsigned)j, source_inferred_type(t), names[4 + j]};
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
                /* A saved callback can be outside r0-r3. The provisional
                 * call scan then allowed all four incoming words through.
                 * The resolved sites now show which are really forwarded. */
                if (own.jumps_on && f->indirect_call_count) {
                    uint32_t used = own.read_gpr;
                    for (size_t i = 0; i < signature.parameter_count; ++i)
                        if (signature.parameters[i].reg < 4) used |= 1u << signature.parameters[i].reg;
                    while (integers && !(used >> (integers - 1) & 1)) integers--;
                }
                /* A demand for another one is a push that only makes room: the
                 * proof with these parameters refuses any other. */
                if (own.stack_slots) integers = 4;
                if (integers + floats > 8 || integers + own.stack_slots + floats > sizeof(parameters) / sizeof(*parameters)) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "more than eight register parameters or sixteen total parameters");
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
                if (a64_stack_slots) integers = 4;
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
                for (unsigned j = 0; ok && j < a64_stack_slots; j++, n++)
                    parameters[n] = (xxdecompiler_source_parameter){.register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j,
                        .type = source_inferred_type((xdc_ir_type){.bits = 32, .is_signed = true}), .name = names[n]};
                parameter_total = n;
            } else if (a64_known && risc && risc->window) {
                /* SPARC V9: position k is in %i(k) or in %d(2k). */
                int at[16];
                size_t n = 0;
                for (size_t k = 0; k < 16; k++) at[k] = -1;
                for (size_t i = 0; i < signature.parameter_count; i++)
                    for (size_t k = 0; k < 16; k++)
                        if (a64_mixed_arguments[k] == signature.parameters[i].reg) at[k] = (int)i, n = n > (k & 7) + 1 ? n : (k & 7) + 1;
                if (a64_stack_slots && n < 6) n = 6;
                for (size_t k = 0; ok && k < n; k++) {
                    const bool real = at[k] >= 0;
                    if (real ? at[8 + k] >= 0 : k >= risc->arguments) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "an argument in a register no C calling convention uses");
                        ok = false;
                        break;
                    }
                    xdc_ir_type t = {32, XDC_IR_INTEGER, true, 0, false};
                    if (real) t = (xdc_ir_type){own.xmm_bits[k] == 32 ? 32 : 64, XDC_IR_FLOAT, false, 0, false};
                    else if (at[8 + k] >= 0) t = signature.parameters[at[8 + k]].type;
                    if (t.kind == XDC_IR_INTEGER && t.bits < 32 && own.gpr_bits[k] >= 32) t.bits = 32;
                    parameters[k] = (xxdecompiler_source_parameter){(real ? XXDECOMPILER_SOURCE_X64_XMM0 : 0) + (unsigned)k, source_inferred_type(t), names[k]};
                }
                for (unsigned j = 0; ok && j < a64_stack_slots; j++, n++)
                    parameters[n] = (xxdecompiler_source_parameter){.register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j,
                        .type = source_inferred_type((xdc_ir_type){.bits = a64_stack_bits[j], .is_signed = true}), .name = names[n]};
                parameter_total = n;
            } else if (a64_known) {
                /* X0.. up to the last one read, then V0.. likewise. */
                int at[16];
                size_t counts[2] = {0, 0}, n = 0;
                for (size_t k = 0; k < 16; k++) at[k] = -1;
                for (size_t i = 0; i < signature.parameter_count; i++)
                    for (size_t k = 0; k < 16; k++)
                        if (a64_mixed_arguments[k] == signature.parameters[i].reg) at[k] = (int)i, counts[k < 8] = counts[k < 8] > (k & 7) + 1 ? counts[k < 8] : (k & 7) + 1;
                if (a64_stack_slots) counts[0] = 8;
                if (a64_indirect) {
                    bool stores = false;
                    for (size_t j = 0; j < graph.node_count && !stores; j++) {
                        const xdc_ir_node *store = graph.nodes + j;
                        uint64_t offset;
                        if (store->op == XDC_IR_STORE && store->input_count == 3 && graph.initial[8] != XDC_IR_NONE)
                            stores = source_offset_base(&graph, store->inputs[1], &offset, 0) == graph.initial[8];
                    }
                    if (!stores) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "X8 input without a proven result store");
                        ok = false;
                    }
                    parameters[n++] = (xxdecompiler_source_parameter){.register_index = 8, .name = "rethidden",
                        .type = source_inferred_type((xdc_ir_type){.bits = 64, .kind = XDC_IR_POINTER})};
                }
                if (counts[0] + counts[1] > 8 || n + counts[0] + counts[1] + a64_stack_slots > 16) {
                    source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "inferred parameter list exceeds ABI proof capacity");
                    ok = false;
                }
                for (size_t k = 0; ok && k < counts[0]; k++, n++) {
                    xdc_ir_type t = {32, XDC_IR_INTEGER, true, 0, false};
                    if (at[8 + k] >= 0) t = signature.parameters[at[8 + k]].type;
                    if (t.kind == XDC_IR_INTEGER && t.bits < 32 && own.gpr_bits[k] >= 32) t.bits = 32;
                    /* A preserved first word and a modified second are unsigned
                     * parts of one value. Let word arithmetic wrap in C. */
                    if (risc && width == 32 && !risc->result && own.result_bits == 64 && !(own.gpr_written & 1) &&
                        k < 2 && t.kind == XDC_IR_INTEGER && t.bits == 32) t.is_signed = false;
                    parameters[n] = (xxdecompiler_source_parameter){(unsigned)k, source_inferred_type(t), names[n]};
                }
                for (size_t k = 0; ok && k < counts[1]; k++, n++) {
                    xdc_ir_type t = {64, XDC_IR_FLOAT, false, 0, false};
                    if (at[k] >= 0) t = signature.parameters[at[k]].type;
                    /* Only whole-register operations read it, which have no element
                     * size, and the result is a float: this may be one too. */
                    const bool unsized = !risc && t.kind != XDC_IR_FLOAT && own.xmm_bits[k] == 64 && own.float_bits == 32;
                    if (!unsized && t.kind != XDC_IR_FLOAT && (own.xmm_bits[k] == 32 || own.xmm_bits[k] == 64)) t = (xdc_ir_type){own.xmm_bits[k], XDC_IR_FLOAT, false, 0, false};
                    if (t.kind != XDC_IR_FLOAT) {
                        source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "a vector argument has no floating interpretation");
                        ok = false;
                    }
                    if (risc && risc->doubles) t.bits = own.xmm_bits[k] == 32 ? 32 : 64; /* A double either way: what the body computes with. */
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)k, source_inferred_type(t), names[n]};
                }
                for (unsigned j = 0; ok && j < a64_stack_slots; ++j, ++n) {
                    xdc_ir_type t = {.bits = a64_stack_bits[j], .kind = XDC_IR_INTEGER, .is_signed = true};
                    parameters[n] = (xxdecompiler_source_parameter){.register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j,
                                                                  .type = source_inferred_type(t), .name = names[n]};
                }
                parameter_total = n;
                if (risc && risc->doubles && signature.return_type.kind == XDC_IR_FLOAT) signature.return_type.bits = own.float_bits == 32 ? 32 : 64;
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
                /* A long double is passed in memory even with every
                 * integer argument register still available. */
                if (own.stack_slots && (own.stack_slots > 16 || ((1u << own.stack_slots) - 1) != (own.x87_slots | (own.x87_slots << 1)))) integers = 6;
                if (integers + floats > 8 || integers + floats + own.stack_slots > sizeof(parameters) / sizeof(*parameters)) {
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
                    const bool extended = (own.x87_slots >> j) & 1;
                    xdc_ir_type t = {own.stack_bits[j] > 32 ? 64 : 32, XDC_IR_INTEGER, true, 0, false};
                    if (extended) t = (xdc_ir_type){80, XDC_IR_FLOAT, false, 0, false};
                    parameters[n] = (xxdecompiler_source_parameter){XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)j, source_inferred_type(t), names[n]};
                    if (extended) j++;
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
            if (variadic) inferred.variadic = true, inferred.variadic_area = variadic_area;
            inferred.parameters = parameters;
            inferred.parameter_count = parameter_total;
            inferred.return_type = source_inferred_type(signature.return_type);
            xxdecompiler_source_comment inference_comments[64];
            if ((a64_indirect || own.copy_result_ambiguous) && f->infer_signature && f->comment_count < 64) {
                for (size_t i = 0; i < f->comment_count; i++) inference_comments[i] = f->comments[i];
                inference_comments[f->comment_count] = (xxdecompiler_source_comment){f->address, a64_indirect ? "AArch64: X8 supplies the address of the returned structure." : "MIPS: assuming void, copied words in v0/v1 may be scratch values. Specify the return type to override."};
                inferred.comments = inference_comments;
                inferred.comment_count++;
            }
            source_objects_free(&objects);
            xdc_stack_free(&stack);
            xdc_ir_graph_free(&graph);
            /* Each record is one stack object. A following word can be
             * beyond the scalar signature's slot limit. Keep the private
             * record reference out of the public scalar proof. */
            if (arguments16.count) {
                source_stack_formals arguments = {.count = parameter_total, .structure16_bytes = arguments16.bytes};
                for (size_t i = 0; i < parameter_total; i++) arguments.items[i] = parameters + i;
                inferred.parameters = NULL;
                inferred.parameter_count = 0;
                inferred.variadic_area = -1;
                return source_decompile(&inferred, options, r, NULL, 0, &arguments);
            }
            xxdecompiler_status status = xdc_decompile_source_function(&inferred, options, r);
            /* A loop variable that lives in the whole register of a narrower
             * argument: that argument is declared as wide as the register. */
            if (status == XXDECOMPILER_UNSUPPORTED && variadic && width == 64 && !strcmp(r->detail.category, "undefined-input")) {
                bool wider = false;
                for (size_t i = 0; i < parameter_total; i++)
                    if (parameters[i].register_index < 32 && source_wider_type(&parameters[i].type)) wider = true;
                if (wider) {
                    xxdecompiler_result_free(r);
                    status = xdc_decompile_source_function(&inferred, options, r);
                }
            }
            if (inferred.comments == inference_comments) r->source_comment_used_mask &= (UINT64_C(1) << f->comment_count) - 1;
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
        if (own_esi) preserved &= ~(UINT64_C(1) << SOURCE_X86_ESI);
        if (f->dialect == XXDECOMPILER_SOURCE_DISPLAY && !f->require_preserved_registers) {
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
    if (ok && f->msvc_c && source_has_variadic(f)) {
        bool again = false;
        source_objects kept = objects;
        xdc_private_lowering lowered = private_memory;
        xdc_stack_proof proof = stack;
        const xxdecompiler_status status = source_with_call_arguments(&graph, f, options, r, hints, hint_count, stack_formals, true, &again);
        if (again) {
            free(named_resolutions);
            source_objects_free(&kept);
            xdc_private_lowering_free(&lowered);
            xdc_stack_free(&proof);
            return status;
        }
        ok = status == XXDECOMPILER_OK;
    }
    /* Opaque indirect calls: a target loaded from a pointer-to-function
     * member of a typed pointer parameter has that member's prototype.
     * The 68000 lifter already derives the operands of each computed JSR
     * from the frame and register setup and rejects unproven cleanups. */
    if (!f->machine || ((const xdc_source_machine *)f->machine)->kind != XDC_SOURCE_MACHINE_M68K) {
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
    if (ok && f->cplusplus && x86_32 && !x86_16 && f->msvc_c && own_known && own.stack_pop_known && !own.stack_pop) {
        /* A body the compiler gave registers although its caller removes the
         * rest: __fastcall text would remove it a second time. */
        const char *const convention = source_convention(f->abi, f->parameters, f->parameter_count, 0, false);
        if (convention && !strcmp(convention, "__fastcall") && stack_formals->count) {
            source_error(r, XXDECOMPILER_UNSUPPORTED, "signature-recovery", "signature", "takes arguments in registers and leaves those on the stack: no C calling convention");
            ok = false;
        }
    }
    if (ok && division_imports && !f->value_binding_count && !f->register_lock_count && !source_x86_division_results(&graph, &stack)) {
        source_error(r, XXDECOMPILER_UNSUPPORTED, "dataflow", "division", graph.error ? graph.error : "division result reconstruction");
        ok = false;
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
                                                               x86_16 && callee->imported ? source_ne_convention(callee) :
                                                               x86_32 && f->msvc_c ? source_convention(f->abi, callee->parameters, callee->parameter_count, callee->stack_pop, callee->xmm_result) : NULL,
                                                               x86_32 && !x86_16 ? source_x86_leading(callee->parameters, callee->parameter_count) : NULL,
                                                               !callee->imported && callee->variadic && callee->format == XXDECOMPILER_FORMAT_PRINTF && !callee->format_wide
                                                                   ? callee->format_parameter : 0};
                for (size_t j = 0; j < callee->parameter_count && j < sizeof(typed_callees[i].pointer_kinds); ++j)
                    if (callee->parameters[j].type.is_pointer || callee->parameters[j].type.type_ref) typed_callees[i].pointer_kinds[j] = callee->parameters[j].pointer_kind;
                if (x86_16)
                    for (size_t j = 0; j < callee->parameter_count && j < 8; j++)
                        typed_callees[i].structure16_bytes[j] = callee->parameters[j].structure16_bytes;
#if XXDECOMPILER_ENABLE_ARM
                if (callees_kept) typed_callees[i].parameter_count = callee_kept[i];
#endif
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
            if (windows && f->x64_vectorcall) print.convention = "__vectorcall";
            print.variadic = variadic;
            print.variadic_offset = variadic_offset;
            print.variadic_member = a32_known ? ".__ap" : x64 && !x86_32 && !windows ? "->overflow_arg_area" : a64_path && !risc && f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX ? ".__stack" : NULL;
            if (variadic) print.convention = x86_32 && (f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_STDCALL || f->abi >= XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL) ? "__cdecl" : NULL;
            print.terminate_labels = f->msvc_c;
            print.esi_first = own_esi && f->parameter_count && f->parameters[0].register_index == SOURCE_X86_ESI;
            print.register_site_convention = f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM ? "__watcall" : f->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX ? "__attribute__((fastcall))" : "__fastcall";
            for (size_t i = 0; x86_32 && !x86_16 && (f->abi == XXDECOMPILER_SOURCE_ABI_X86_WATCOM || (f->msvc_c && f->abi < XXDECOMPILER_SOURCE_ABI_X86_BORLAND)) && i < f->indirect_call_count && i < 64; i++)
                if (f->indirect_calls[i].parameter_count && f->indirect_calls[i].parameters[0].register_index < 16) {
                    const xxdecompiler_source_indirect_call *site = f->indirect_calls + i;
                    if (f->cplusplus && f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC && site->stack_pop && site->parameter_count >= 2 &&
                        site->parameters[0].register_index == 1 && site->parameters[1].register_index == XXDECOMPILER_SOURCE_X64_STACK0)
                        print.thiscall_sites |= UINT64_C(1) << print.register_site_count;
                    print.register_sites[print.register_site_count++] = site->address;
                }
            for (size_t i = 0; x86_32 && !x86_16 && i < f->indirect_call_count && i < 64; i++)
                if (f->indirect_calls[i].stack_pop) print.removing_sites[print.removing_site_count++] = f->indirect_calls[i].address;
            print.returned_tls = returned_tls;
            print.exact_negation = f->msvc_c;
            print.cplusplus = f->cplusplus;
            /* The C++ lifter still consumes the common intermediate spelling. */
            print.msvc_syntax = f->msvc_syntax && !f->cplusplus;
            print.arguments_at_stack = a32_known || (a64_known && stack_formal_object_count);
            if (f->msvc_c && x86_32 && (f->abi == XXDECOMPILER_SOURCE_ABI_X86_FASTCALL || f->abi == XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL || own_abi >= XXDECOMPILER_SOURCE_ABI_X86_BORLAND)) {
                unsigned count;
                const unsigned *order = source_x86_registers(own_abi, &count);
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
            print.data_slot = f->data_slot;
            print.data_context = f->data_context;
            print.data_slot_needs_access = f->data_slot_needs_access;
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
            print.structure16_bytes = stack_formals ? stack_formals->structure16_bytes : 0;
            print.stack_parameters = formal_objects;
            print.stack_parameter_count = stack_formal_count;
            if (options && f->dialect == XXDECOMPILER_SOURCE_DISPLAY && (options->global_name || options->local_name)) {
                print.variable_options = options;
                print.function_address = f->address;
                const uint64_t mask = xdc_pc_width_mask(width);
                for (size_t j = 0; options->local_name && j < objects.local_count; ++j) {
                    const xdc_source_local_object *o = objects.locals + j;
                    for (size_t k = 0; k < f->local_count; ++k)
                        if (((uint64_t)f->locals[k].stack_offset & mask) == o->offset) print.explicit_locals |= UINT64_C(1) << j;
                    for (size_t k = 0; k < stack_formal_count; ++k)
                        if (formal_objects[k] == j) print.explicit_locals |= UINT64_C(1) << j;
                    for (size_t k = 0; k < stack_access_count && k < graph.node_count; ++k) {
                        const xdc_stack_access *access = stack.accesses + k;
                        if (!access->allocated && !access->indexed) continue;
                        const uint64_t offset = access->indexed ? access->object_offset : access->offset;
                        const uint64_t at = graph.nodes[k].origin.address;
                        if (((offset - o->offset) & mask) < o->size && (!print.first_access[j] || at < print.first_access[j]))
                            print.first_access[j] = at;
                    }
                }
            }
            if (f->parameters && f->parameter_count == count)
                for (size_t j = 0; j < count && j < sizeof(print.pointer_kinds); ++j)
                    if (f->parameters[j].type.is_pointer) print.pointer_kinds[j] = f->parameters[j].pointer_kind;
            if (stack_formals && stack_formals->count == stack_formal_count)
                for (size_t j = 0; j < stack_formal_count && count + j < sizeof(print.pointer_kinds); ++j)
                    if (stack_formals->items[j]->type.is_pointer) print.pointer_kinds[count + j] = stack_formals->items[j]->pointer_kind;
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
            {
                /* A partial register write over undefined bits that nothing reads
                 * (MOV BL / SETcc DL in a loop, a 32-bit argument in a 64-bit
                 * register): only after the plain graph was refused for it, so
                 * that whatever printed before prints the same. Include void
                 * Win64 loops updating the low dword of an argument. For
                 * other ABIs the no-result refusal also kept away one whose
                 * floating result the signature had dropped (ARM64, a loop that
                 * hands its argument back on one path: r_d6). */
                const xxdecompiler_result unprinted = *r;
                xdc_ir_id *narrowed = NULL;
                size_t narrowed_count = 0;
                if (xdc_source_print(&graph, &print, r) != XXDECOMPILER_OK && (print.return_type.bits || (windows && f->msvc_c)) &&
                    (strstr(r->diagnostic, "observable undefined source value") || strstr(r->diagnostic, "a printed value has no variable")) &&
                    (narrowed_count = xdc_demand_narrow_inserts(&graph, &narrowed)) != 0) {
                    *r = unprinted;
                    if (xdc_source_print(&graph, &print, r) != XXDECOMPILER_OK) {
                        /* No better: the graph and the refusal as they were. */
                        xdc_demand_restore_inserts(&graph, narrowed, narrowed_count);
                        *r = unprinted;
                        (void)xdc_source_print(&graph, &print, r);
                    }
                }
                free(narrowed);
            }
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
/* A tail jump may depend on every earlier call preserving a register.
 * Each probe can establish just one more of those calls. Retry in a loop
 * so that a long chain consumes no additional stack frames. */
static xxdecompiler_status source_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r,
                                            const xdc_source_local_object *hints, size_t hint_count, const source_stack_formals *stack_formals)
{
    uint64_t retry[3];
    xxdecompiler_status status = source_decompile_once(f, options, r, hints, hint_count, stack_formals, retry);
    if (!retry[0]) return status;
    xxdecompiler_source_function known = *f;
    xxdecompiler_source_flow_override flows[64];
    if (f->flow_override_count) memcpy(flows, f->flow_overrides, f->flow_override_count * sizeof(*flows));
    known.flow_overrides = flows;
    xxdecompiler_source_dest_override *dests = NULL;
    size_t capacity = 0;
    do {
        if (known.dest_override_count >= capacity) {
            const bool first = !capacity;
            capacity = 2 * (known.dest_override_count + 1);
            xxdecompiler_source_dest_override *more = realloc(dests, capacity * sizeof(*dests));
            if (!more) {
                free(dests);
                return source_error(r, XXDECOMPILER_OUT_OF_MEMORY, "calls", "resource-limit", "import tail destinations");
            }
            if (first && f->dest_override_count) memcpy(more, f->dest_overrides, f->dest_override_count * sizeof(*more));
            known.dest_overrides = dests = more;
        }
        dests[known.dest_override_count++] = (xxdecompiler_source_dest_override){retry[0], retry[1], XXDECOMPILER_SOURCE_DEST_CALL_CALL};
        if (retry[2]) flows[known.flow_override_count++] = (xxdecompiler_source_flow_override){retry[0], XXDECOMPILER_SOURCE_CALL_RETURN};
        status = source_decompile_once(&known, options, r, hints, hint_count, stack_formals, retry);
    } while (retry[0]);
    free(dests);
    return status;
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
