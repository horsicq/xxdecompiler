/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_small8.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status small8_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    return status;
}
xxdecompiler_status xdc_source_small8_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    if (f && f->family == XXDECOMPILER_FAMILY_AVR) return xdc_source_avr_decompile(f, options, r);
    if (f && f->family == XXDECOMPILER_FAMILY_Z80) return xdc_source_z80sdcc_decompile(f, options, r);
    if (f && f->family == XXDECOMPILER_FAMILY_MOS65XX) return xdc_source_m65cc_decompile(f, options, r);
    if (f && f->family == XXDECOMPILER_FAMILY_MCS51) return xdc_source_s51_decompile(f, options, r);
    memset(r, 0, sizeof(*r));
    return small8_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "no C mode describes this processor's code");
}
bool xdc_small8_own(const xxdecompiler_source_function *f, xdc_x86_callee_contract *own)
{
    const xdc_source_machine *m = f->machine;
    const xdc_small8_machine *s = m->small8;
    if (s->cpu == XDC_SMALL8_Z80) {
        const xdc_zs_image mine = {f->code, f->code_valid, f->code_size, f->address};
        return xdc_zs_own_scan(&s->zs, &mine, own, NULL);
    }
    if (s->cpu == XDC_SMALL8_M65) {
        const xdc_m65_image mine = {f->code, f->code_valid, f->code_size, f->address};
        return xdc_m65_own_scan(&s->m65, &mine, own, NULL);
    }
    if (s->cpu == XDC_SMALL8_S51) {
        const xdc_s51_image mine = {f->code, f->code_valid, f->code_size, f->address};
        return xdc_s51_own_scan(&s->s51, &mine, own, NULL);
    }
    const xdc_avr_image body = {f->code, f->code_valid, f->code_size, f->address, NULL, 0};
    return xdc_avr_own_scan(&s->avr, &body, own);
}
bool xdc_small8_lift(const xxdecompiler_source_function *f, const xdc_x64_input *base, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *r)
{
    const xdc_source_machine *m = f->machine;
    const xdc_small8_machine *s = m->small8;
    if (s->cpu == XDC_SMALL8_Z80) {
        const xdc_zs_input z80 = {*base, s->zs};
        return xdc_zs_lift(&z80, options, g, r);
    }
    if (s->cpu == XDC_SMALL8_M65) {
        const xdc_m65_input m65 = {*base, s->m65};
        return xdc_m65_lift(&m65, options, g, r);
    }
    if (s->cpu == XDC_SMALL8_S51) {
        const xdc_s51_input s51 = {*base, s->s51};
        return xdc_s51_lift(&s51, options, g, r);
    }
    const xdc_avr_input input = {*base, s->avr};
    return xdc_avr_lift(&input, options, g, r);
}
uint64_t xdc_small8_preserved(const xxdecompiler_source_function *f)
{
    const unsigned cpu = ((const xdc_small8_machine *)((const xdc_source_machine *)f->machine)->small8)->cpu;
    if (cpu == XDC_SMALL8_Z80) return xdc_zs_preserved();
    if (cpu == XDC_SMALL8_M65) return xdc_m65_preserved();
    if (cpu == XDC_SMALL8_S51) return xdc_s51_preserved();
    return xdc_avr_preserved();
}
const char *const *xdc_small8_registers(const xxdecompiler_source_function *f, size_t *count)
{
    *count = 16;
    const unsigned cpu = ((const xdc_small8_machine *)((const xdc_source_machine *)f->machine)->small8)->cpu;
    return cpu == XDC_SMALL8_Z80 ? xdc_zs_register_names : cpu == XDC_SMALL8_M65 ? xdc_m65_register_names : cpu == XDC_SMALL8_S51 ? xdc_s51_register_names : xdc_avr_register_names;
}

typedef struct avr_callees {
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter parameters[64][16];
    char names[64][96];
    xdc_avr_call calls[64];
    uint32_t callable[64];
} avr_callees;
static xxdecompiler_status avr_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r, bool narrow, bool *eight)
{
    *eight = false;
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    if (!f || f->family != XXDECOMPILER_FAMILY_AVR) return small8_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor");
    if (f->mode != XXDECOMPILER_AVR_AVR5) return small8_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "only AVR cores with a 16-bit program counter and MUL are described");
    if (f->abi != XXDECOMPILER_SOURCE_ABI_AVR_GCC || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
        return small8_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "AVR source requires the avr-gcc ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!f->code || !f->code_size || f->address < XDC_AVR_FLASH || f->address - XDC_AVR_FLASH > 0x1fffe || ((f->address - XDC_AVR_FLASH) & 1) || (f->callee_count && !f->callees) || f->parameter_count ||
        f->indirect_call_count || f->dest_override_count || f->flow_override_count || f->table_count || f->register_lock_count || f->raw_pcode)
        return small8_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid AVR function metadata");
    xdc_small8_machine small8 = {XDC_SMALL8_AVR, {f->image_code, f->image_valid, f->image_size, f->image_address, NULL, 0}};
    if (!f->image_code || !f->image_size) small8.avr = (xdc_avr_image){f->code, f->code_valid, f->code_size, f->address, NULL, 0};
    xdc_source_machine machine = {0};
    machine.kind = XDC_SOURCE_MACHINE_SMALL8;
    machine.small8 = &small8;
    const xdc_avr_image body = {f->code, f->code_valid, f->code_size, f->address, NULL, 0};
    avr_callees *bound = calloc(1, sizeof(*bound));
    if (!bound) return small8_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee allocation");
    /* The callees given are the program's names for its library: all this takes from them. */
    for (size_t i = 0; i < f->callee_count && small8.avr.callable_count < 64; i++)
        if (xdc_avr_callable(f->callees[i].name) && f->callees[i].address >= XDC_AVR_FLASH && f->callees[i].address - XDC_AVR_FLASH < 0x20000)
            bound->callable[small8.avr.callable_count++] = (uint32_t)(f->callees[i].address - XDC_AVR_FLASH) | (xdc_avr_callable_whole(f->callees[i].name) ? XDC_AVR_WHOLE : 0);
    small8.avr.callable = bound->callable;
    small8.avr.narrow_result = narrow;
    *eight = !narrow && xdc_avr_own_result(&small8.avr, &body) == 64;
    size_t count = 0;
    bool indirect = false;
    const char *problem = NULL;
    if (!xdc_avr_calls(&small8.avr, &body, bound->calls, 64, &count, &problem)) {
        free(bound);
        return small8_error(r, problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, "calls", problem ? "missing-prototype" : "resource-limit", problem ? problem : "callee body scan allocation");
    }
    for (size_t t = 0; t < count; t++) {
        static const xxdecompiler_type_kind results[] = {XXDECOMPILER_TYPE_VOID, XXDECOMPILER_TYPE_U1, XXDECOMPILER_TYPE_U2, XXDECOMPILER_TYPE_VOID, XXDECOMPILER_TYPE_U4,
                                                         XXDECOMPILER_TYPE_VOID, XXDECOMPILER_TYPE_VOID, XXDECOMPILER_TYPE_VOID, XXDECOMPILER_TYPE_U8};
        const xdc_avr_call *call = bound->calls + t;
        xxdecompiler_source_callee *c = bound->callees + t;
        /* A routine of the compiler's library takes its arguments where it likes:
         * the name then says in which registers, argument by argument. */
        bool plain = true;
        int length = snprintf(bound->names[t], sizeof(bound->names[t]), "%s_0x%08" PRIx64, call->indirect ? "call" : "func", call->indirect ? call->target - XDC_AVR_INDIRECT : call->target);
        indirect = indirect || call->indirect;
        for (unsigned j = 0; j < call->count; j++)
            if (call->pair[j] != 24 - 2 * j) plain = false;
        for (unsigned j = 0; !plain && j < call->count; j++) length += snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_r%u", call->pair[j]);
        for (size_t i = 0; plain && i < f->callee_count; i++)
            if (f->callees[i].address == call->target && xdc_avr_callable(f->callees[i].name)) snprintf(bound->names[t], sizeof(bound->names[t]), "%s", f->callees[i].name);
        c->address = call->target;
        c->name = bound->names[t];
        for (unsigned j = 0; j < call->count; j++) {
            bound->parameters[t][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
            bound->parameters[t][j].type.kind = call->bits[j] == 8 ? XXDECOMPILER_TYPE_U1 : XXDECOMPILER_TYPE_U2;
        }
        c->parameters = call->count ? bound->parameters[t] : NULL;
        c->parameter_count = call->count;
        c->return_type.kind = call->returns ? results[call->result_bits / 8] : XXDECOMPILER_TYPE_VOID;
        c->does_not_return = !call->returns;
        c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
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
    const xxdecompiler_status status = xdc_decompile_source_function(&x, options, r);
    if (status == XXDECOMPILER_OK) r->source_callee_used_mask = 0;
    /* A 64-bit value is r18..r25 here and r22..r25 there: say which. */
    if (status == XXDECOMPILER_OK && r->source && (*eight || indirect)) {
        static const char lines[3][176] = {"/* avr-gcc: result in r18..r25 */\n", "/* call_ADDRESS: the call there of the function whose word address is the first argument, with all registers that may hold one of its own */\n",
                                           "/* avr-gcc: result in r18..r25 */\n/* call_ADDRESS: the call there of the function whose word address is the first argument, with all registers that may hold one of its own */\n"};
        const char *line = lines[*eight ? indirect ? 2 : 0 : 1];
        const size_t length = strlen(line);
        char *text = malloc(length + 1 + r->source_size);
        if (!text) {
            free(bound);
            xxdecompiler_result_free(r);
            memset(r, 0, sizeof(*r));
            return small8_error(r, XXDECOMPILER_OUT_OF_MEMORY, "rendering", "resource-limit", "result comment allocation");
        }
        memcpy(text, line, length);
        memcpy(text + length, r->source, r->source_size);
        text[length + r->source_size] = 0;
        free(r->source);
        r->source = text;
        r->source_size += length;
    }
    free(bound);
    return status;
}
xxdecompiler_status xdc_source_avr_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    bool eight;
    xxdecompiler_status status = avr_decompile(f, options, r, false, &eight);
    if (status != XXDECOMPILER_UNSUPPORTED || !eight) return status;
    /* A path that never set r18..r21: the result is then what r22..r25 hold. */
    xxdecompiler_result_free(r);
    return avr_decompile(f, options, r, true, &eight);
}
