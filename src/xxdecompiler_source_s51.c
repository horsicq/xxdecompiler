/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_small8.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status s5_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    return status;
}
typedef struct s5_callees {
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter parameters[64][7];
    char names[64][64];
    xdc_s51_call calls[64];
} s5_callees;
static const char *const places[5] = {"", "DPL", "DPTR", "B:DPTR", "A:B:DPTR"};
static const char *const upper[5] = {"", ", param_2 in R4", ", param_2 in R5:R4", ", param_2 in R6:R5:R4", ", param_2 in R7:R6:R5:R4"};
static int hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
static int word(char c)
{
    return hex(c) || (c >= 'g' && c <= 'z') || (c >= 'G' && c <= 'Z') || c == '_';
}
/* Only replace complete byte dereferences. The same number as a literal
 * in ordinary arithmetic does not denote a peripheral. Both display
 * syntaxes spell the type before its address. */
static size_t s5_peripheral(const char *s, size_t size)
{
    static const char *const forms[] = {"*(uint8_t *)", "*(int8_t *)", "*(uint1 *)", "*(char *)", "*(byte *)"};
    if (*s != '*') return 0;
    for (size_t i = 0; i < sizeof(forms) / sizeof(*forms); ++i) {
        size_t n = strlen(forms[i]);
        if (n + 10 > size || memcmp(s, forms[i], n)) continue;
        const char *at = s + n;
        if (!memcmp(at, "0x210", 5) && (at[5] == '4' || at[5] == '5') && at[6] == '0' && at[7] == '0'
            && hex(at[8]) && at[8] >= '8' && hex(at[9]) && (size == n + 10 || !word(at[10]))) return n;
    }
    return 0;
}
/* The source addresses the three address spaces of the 8051 one after the
 * other. An address is written as its number in its own space: CODE(n),
 * XDATA(n), DATA(n), which the first lines define. The line before them says
 * where the parameter and the result are, of which a prototype says nothing. */
static bool s5_spaces(xxdecompiler_result *r, const xdc_s51_signature *signature, bool indirect)
{
    static const char *const names[3] = {"CODE", "XDATA", "DATA"}, *const notes[3] = {"__code", "__xdata", "__data, __idata"};
    bool used[3] = {false, false, false};
    bool sfr = false, sfr_bit = false;
    char head[900];
    int length = snprintf(head, sizeof(head), "/* 8051: %s%s%s, %s%s%s */\n", signature->parameter ? "param_1 in " : "no parameter in a register", places[signature->parameter > 4 ? 4 : signature->parameter],
                          upper[signature->parameter > 4 ? signature->parameter - 4 : 0], signature->result ? "result in " : "no result", signature->result > 4 ? "R7:R6:R5:R4:" : "", places[signature->result > 4 ? 4 : signature->result]);
    if (indirect) length += snprintf(head + length, sizeof(head) - (size_t)length, "/* call_ADDRESS: the call there of the function whose address is the first argument, with all that may be one of its own */\n");
    const size_t size = r->source_size;
    /* Each address grows by at most the name and two brackets less the digits it loses. */
    char *text = malloc(size + size / 2 + sizeof(head) + 16);
    size_t out = 0;
    if (!text) return false;
    for (size_t i = 0; i < size;) {
        const char *s = r->source + i;
        size_t deref = s5_peripheral(s, size - i);
        if (deref) {
            const char *at = s + deref;
            if (at[5] == '4') sfr = true;
            else sfr_bit = true;
            out += (size_t)sprintf(text + out, "%s(0x%.2s)", at[5] == '4' ? "SFR" : "SFR_BIT", at + 8);
            i += deref + 10;
        } else if (size - i >= 10 && s[0] == '0' && s[1] == 'x' && s[2] == '2' && s[3] == '1' && s[4] == '0' && s[5] >= '0' && s[5] <= '2' && hex(s[6]) && hex(s[7]) && hex(s[8]) && hex(s[9]) &&
            (size - i == 10 || !word(s[10])) && (!i || !word(s[-1]))) {
            const unsigned which = (unsigned)(s[5] - '0');
            used[which] = true;
            out += (size_t)sprintf(text + out, "%s(0x%.4s)", names[which], s + 6);
            i += 10;
        } else text[out++] = r->source[i++];
    }
    for (unsigned k = 0; k < 3; k++)
        if (used[k]) length += snprintf(head + length, sizeof(head) - (size_t)length, "#define %s(a) (0x%08x + (a)) /* %s */\n", names[k], (unsigned)(XDC_S51_CODE + 0x10000u * k), notes[k]);
    if (sfr) length += snprintf(head + length, sizeof(head) - (size_t)length,
        "#define SFR(a) (*(volatile uint8_t *)(uintptr_t)(0x%08x + (a))) /* __sfr */\n", (unsigned)XDC_S51_SFR);
    if (sfr_bit) length += snprintf(head + length, sizeof(head) - (size_t)length,
        "#define SFR_BIT(a) (*(volatile uint8_t *)(uintptr_t)(0x%08x + (a))) /* __sbit, one slot per bit */\n", (unsigned)XDC_S51_SFR_BIT);
    char *whole = malloc((size_t)length + out + 1);
    if (!whole) {
        free(text);
        return false;
    }
    memcpy(whole, head, (size_t)length);
    memcpy(whole + length, text, out);
    whole[(size_t)length + out] = 0;
    free(text);
    free(r->source);
    r->source = whole;
    r->source_size = (size_t)length + out;
    return true;
}
xxdecompiler_status xdc_source_s51_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    if (!f || f->family != XXDECOMPILER_FAMILY_MCS51 || f->mode != XXDECOMPILER_MCS51_8051) return s5_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor");
    if (f->abi != XXDECOMPILER_SOURCE_ABI_MCS51_SDCC || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
        return s5_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "8051 source requires the SDCC ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!f->code || !f->code_size || f->address < XDC_S51_CODE || f->address - XDC_S51_CODE > 0xffff || (f->callee_count && !f->callees) || f->parameter_count || f->indirect_call_count ||
        f->dest_override_count || f->flow_override_count || f->table_count || f->register_lock_count || f->raw_pcode)
        return s5_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid 8051 function metadata");
    xdc_small8_machine small8 = {0};
    small8.cpu = XDC_SMALL8_S51;
    small8.s51 = (xdc_s51_image){f->image_code, f->image_valid, f->image_size, f->image_address};
    if (!f->image_code || !f->image_size) small8.s51 = (xdc_s51_image){f->code, f->code_valid, f->code_size, f->address};
    xdc_source_machine machine = {0};
    machine.kind = XDC_SOURCE_MACHINE_SMALL8;
    machine.small8 = &small8;
    const xdc_s51_image body = {f->code, f->code_valid, f->code_size, f->address};
    s5_callees *bound = calloc(1, sizeof(*bound));
    if (!bound) return s5_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee allocation");
    size_t count = 0;
    bool indirect = false;
    const char *problem = NULL;
    if (!xdc_s51_calls(&small8.s51, &body, bound->calls, 64, &count, &problem)) {
        free(bound);
        return s5_error(r, problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, "calls", problem ? "missing-prototype" : "resource-limit", problem ? problem : "callee body scan allocation");
    }
    for (size_t t = 0; t < count; t++) {
        static const char *const suffix[5] = {"", "_dpl", "_dptr", "_dptr_b", "_dptr_b_a"};
        const xdc_s51_call *call = bound->calls + t;
        xxdecompiler_source_callee *c = bound->callees + t;
        /* The name says where the argument goes. */
        const unsigned first = call->indirect, in_registers = xdc_s51_slots(call->parameter), slots = in_registers + xdc_s51_slots(call->stacked);
        int length = snprintf(bound->names[t], sizeof(bound->names[t]), "%s_0x%08" PRIx64 "%s", first ? "call" : "func", first ? call->target - XDC_S51_INDIRECT : call->target, suffix[call->parameter > 4 ? 4 : call->parameter]);
        if (call->parameter > 4) length += snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_r4_r%u", call->parameter - 1);
        if (call->stacked) snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_stack%u", call->stacked);
        indirect = indirect || first;
        if (first) bound->parameters[t][0].register_index = XXDECOMPILER_SOURCE_X64_STACK0, bound->parameters[t][0].type.kind = XXDECOMPILER_TYPE_U2;
        for (unsigned k = 0; k < slots && k < 6; k++) {
            const unsigned left = k < in_registers ? call->parameter - 4 * k : call->stacked - 4 * (k - in_registers);
            bound->parameters[t][first + k].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + first + k;
            bound->parameters[t][first + k].type.kind = left == 1 ? XXDECOMPILER_TYPE_U1 : left == 2 ? XXDECOMPILER_TYPE_U2 : XXDECOMPILER_TYPE_U4;
        }
        c->address = call->target;
        c->name = bound->names[t];
        c->parameters = first + slots ? bound->parameters[t] : NULL;
        c->parameter_count = first + slots;
        c->return_type.kind = !call->returns || !call->result ? XXDECOMPILER_TYPE_VOID : call->result == 1 ? XXDECOMPILER_TYPE_U1 : call->result == 2 ? XXDECOMPILER_TYPE_U2 : call->result <= 4 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8;
        c->does_not_return = !call->returns;
        c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
    }
    xdc_x86_callee_contract own;
    xdc_s51_signature signature;
    if (!xdc_s51_own_scan(&small8.s51, &body, &own, &signature)) {
        free(bound);
        return s5_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "body scan allocation");
    }
    xxdecompiler_source_function x = *f;
    x.family = XXDECOMPILER_FAMILY_X86;
    x.mode = XXDECOMPILER_X86_32;
    x.abi = XXDECOMPILER_SOURCE_ABI_X86_MSVC;
    x.msvc_c = true; /* The signature is the body's own; see xdc_source_machine_own. */
    x.image_code = x.image_valid = NULL;
    x.image_size = 0;
    x.image_address = 0;
    x.callees = count ? bound->callees : NULL;
    x.callee_count = count;
    x.infer_unknown_callees = false;
    x.redzone_bytes = 0;
    x.machine = &machine;
    xxdecompiler_status status = xdc_decompile_source_function(&x, options, r);
    if (status == XXDECOMPILER_OK) {
        r->source_callee_used_mask = 0;
        if (!signature.complete || !r->source || !s5_spaces(r, &signature, indirect)) {
            xxdecompiler_result_free(r);
            memset(r, 0, sizeof(*r));
            status = s5_error(r, XXDECOMPILER_OUT_OF_MEMORY, "rendering", "resource-limit", "signature comment allocation");
        }
    }
    free(bound);
    return status;
}
