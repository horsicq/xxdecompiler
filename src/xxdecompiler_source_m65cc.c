/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_small8.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status ms_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    return status;
}
typedef struct ms_callees {
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter parameters[64][40];
    char names[64][96];
    xdc_m65_call calls[64];
} ms_callees;
/* A register says nothing of a type, and a prototype nothing of a register:
 * the line before the function says where each of its parameters is. */
static bool ms_comment(xxdecompiler_result *r, const xdc_m65_signature *signature, bool indirect)
{
    char line[1100];
    int length = snprintf(line, sizeof(line), "/* cc65:");
    unsigned cell = 0;
    for (unsigned j = 0; j < signature->count; j++) {
        if (signature->where[j] == XDC_M65_IN_STACK) {
            const int at = (int)signature->stack_bytes - 2 - 2 * (int)cell++;
            length += snprintf(line + length, sizeof(line) - (size_t)length, " param_%u at SP+%d,", j + 1, at < 0 ? 0 : at);
        } else length += snprintf(line + length, sizeof(line) - (size_t)length, " param_%u in %s,", j + 1, signature->where[j] == XDC_M65_IN_AX ? "A/X" : "sreg");
    }
    length += snprintf(line + length, sizeof(line) - (size_t)length, " removes %u, %s%s */\n", signature->stack_bytes, signature->result ? "result in " : "no result",
                       signature->result == 16 ? "A/X" : signature->result == 32 ? "sreg:A/X" : "");
    if (indirect) length += snprintf(line + length, sizeof(line) - (size_t)length, "/* call_ADDRESS: the call there of the function whose address is the first argument, with all that may be one of its own */\n");
    char *text = malloc((size_t)length + r->source_size + 1);
    if (!text) return false;
    memcpy(text, line, (size_t)length);
    memcpy(text + length, r->source, r->source_size);
    text[(size_t)length + r->source_size] = 0;
    free(r->source);
    r->source = text;
    r->source_size += (size_t)length;
    return true;
}
/* The program as the 6502 walk takes it. */
static bool ms_program(const xxdecompiler_source_function *f, xdc_m65_program *program, uint64_t **functions)
{
    memset(program, 0, sizeof(*program));
    program->image = (xdc_m65_image){f->image_code, f->image_valid, f->image_size, f->image_address};
    if (!f->image_code || !f->image_size) program->image = (xdc_m65_image){f->code, f->code_valid, f->code_size, f->address};
    program->zp = f->has_global_pointer ? (unsigned)(f->global_pointer & 0xff) : 0;
    *functions = NULL;
    program->functions = f->function_starts;
    program->function_count = f->function_starts ? f->function_start_count : 0;
    return true;
}
xxdecompiler_status xdc_source_m65cc_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    if (!f || f->family != XXDECOMPILER_FAMILY_MOS65XX) return ms_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor");
    if (f->abi != XXDECOMPILER_SOURCE_ABI_MOS6502_CC65 || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
        return ms_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "6502 source requires the cc65 ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!f->code || !f->code_size || f->address < XDC_M65_MEMORY || f->address - XDC_M65_MEMORY > 0xffff || f->callee_count || f->parameter_count || f->indirect_call_count ||
        f->dest_override_count || f->flow_override_count || f->table_count || f->register_lock_count || f->raw_pcode)
        return ms_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid 6502 function metadata");
    xdc_small8_machine small8 = {0};
    uint64_t *functions = NULL;
    small8.cpu = XDC_SMALL8_M65;
    if (!ms_program(f, &small8.m65, &functions)) return ms_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "function list allocation");
    xdc_source_machine machine = {0};
    machine.kind = XDC_SOURCE_MACHINE_SMALL8;
    machine.small8 = &small8;
    const xdc_m65_image body = {f->code, f->code_valid, f->code_size, f->address};
    ms_callees *bound = calloc(1, sizeof(*bound));
    if (!bound) {
        free(functions);
        return ms_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee allocation");
    }
    size_t count = 0;
    bool indirect = false;
    const char *problem = NULL;
    if (!xdc_m65_calls(&small8.m65, &body, bound->calls, 64, &count, &problem)) {
        free(bound);
        free(functions);
        return ms_error(r, problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, "calls", problem ? "missing-prototype" : "resource-limit", problem ? problem : "callee body scan allocation");
    }
    for (size_t t = 0; t < count; t++) {
        const xdc_m65_call *call = bound->calls + t;
        xxdecompiler_source_callee *c = bound->callees + t;
        /* The name says where the arguments go: _sN for N bytes of the C stack, _ax, _sreg. */
        int length = snprintf(bound->names[t], sizeof(bound->names[t]), "%s_0x%08" PRIx64, call->indirect ? "call" : "func", call->indirect ? call->target - XDC_M65_INDIRECT : call->target);
        indirect = indirect || call->indirect;
        if (call->stack_bytes) length += snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_s%u", call->stack_bytes);
        if (call->ax) length += snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_ax");
        if (call->sreg) snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_sreg");
        for (unsigned j = 0; j < call->count; j++) {
            bound->parameters[t][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
            bound->parameters[t][j].type.kind = call->bits[j] == 8 ? XXDECOMPILER_TYPE_U1 : XXDECOMPILER_TYPE_U2;
        }
        c->address = call->target;
        c->name = bound->names[t];
        c->parameters = call->count ? bound->parameters[t] : NULL;
        c->parameter_count = call->count;
        c->return_type.kind = !call->returns || !call->result_bits ? XXDECOMPILER_TYPE_VOID : call->result_bits == 16 ? XXDECOMPILER_TYPE_U2 : XXDECOMPILER_TYPE_U4;
        c->does_not_return = !call->returns;
        c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
    }
    xdc_x86_callee_contract own;
    xdc_m65_signature signature;
    if (!xdc_m65_own_scan(&small8.m65, &body, &own, &signature)) {
        free(bound);
        free(functions);
        return ms_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "body scan allocation");
    }
    xxdecompiler_source_function x = *f;
    x.family = XXDECOMPILER_FAMILY_X86;
    x.mode = XXDECOMPILER_X86_32;
    x.abi = XXDECOMPILER_SOURCE_ABI_X86_MSVC;
    x.msvc_c = true; /* The signature is the body's own; see xdc_source_machine_own. */
    x.image_code = x.image_valid = NULL;
    x.image_size = 0;
    x.image_address = 0;
    x.has_global_pointer = false;
    x.global_pointer = 0;
    x.function_starts = NULL;
    x.function_start_count = 0;
    x.callees = count ? bound->callees : NULL;
    x.callee_count = count;
    x.infer_unknown_callees = false;
    x.redzone_bytes = 0;
    x.machine = &machine;
    xxdecompiler_status status = xdc_decompile_source_function(&x, options, r);
    if (status == XXDECOMPILER_OK) {
        r->source_callee_used_mask = 0;
        if (!signature.complete || !r->source || !ms_comment(r, &signature, indirect)) {
            xxdecompiler_result_free(r);
            memset(r, 0, sizeof(*r));
            status = ms_error(r, XXDECOMPILER_OUT_OF_MEMORY, "rendering", "resource-limit", "signature comment allocation");
        }
    }
    free(bound);
    free(functions);
    return status;
}
