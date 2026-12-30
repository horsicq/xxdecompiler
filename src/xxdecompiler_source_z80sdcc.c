/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_small8.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status zs_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    return status;
}
typedef struct zs_callees {
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter parameters[64][16];
    char names[64][96];
    xdc_zs_call calls[64];
} zs_callees;
static const char *const places[] = {"A", "HL", "DE", "BC", "IY", "stack"};
/* Render the volatile byte accesses from the I/O bus separately from
 * numeric literals and ordinary Z80 memory. Both DISPLAY syntaxes use
 * these byte casts. An indexed (C) access can retain its BC expression. */
static size_t zs_io(const char *s, char *out, size_t *written, unsigned *used)
{
    static const char *const forms[] = {"*(uint8_t *)", "*(int8_t *)", "*(uint1 *)", "*(char *)", "*(byte *)"};
    if (*s != '*') return 0;
    for (size_t i = 0; i < sizeof(forms) / sizeof(*forms); ++i) {
        size_t n = strlen(forms[i]);
        if (strncmp(s, forms[i], n)) continue;
        const char *at = s + n;
        static const char indexed[] = "(0x21020000 + ";
        if (!strncmp(at, indexed, sizeof(indexed) - 1)) {
            *used |= 1;
            *written = (size_t)sprintf(out, "Z80_PORT(");
            return n + sizeof(indexed) - 1;
        }
        if (strncmp(at, "0x210", 5) || (at[5] != '2' && at[5] != '3')) return 0;
        char *end;
        unsigned long value = strtoul(at, &end, 16);
        if (end != at + 10) return 0;
        if (value >= XDC_ZS_PORT && value < XDC_ZS_IFF) {
            *used |= 1;
            *written = (size_t)sprintf(out, "Z80_PORT(0x%02lx)", value - XDC_ZS_PORT);
        } else if (value >= XDC_ZS_IFF && value <= XDC_ZS_RETI) {
            *used |= 2;
            *written = (size_t)sprintf(out, "%s", value == XDC_ZS_IFF ? "Z80_IFF" : value == XDC_ZS_I ? "Z80_I" : "Z80_RETI");
        } else return 0;
        return n + 10;
    }
    return 0;
}
/* A register says nothing of a type, and a prototype nothing of a register:
 * the line before the function says where each of its parameters is. */
static bool zs_comment(xxdecompiler_result *r, const xdc_zs_signature *signature, bool indirect, bool wide)
{
    char line[1536];
    int length = snprintf(line, sizeof(line), "/* sdcccall(1):");
    unsigned cell = 0;
    for (unsigned j = 0; j < signature->count; j++) {
        if (signature->where[j] == XDC_ZS_IN_STACK) length += snprintf(line + length, sizeof(line) - (size_t)length, " param_%u at SP+%u,", j + 1, 2 + 2 * cell++);
        else length += snprintf(line + length, sizeof(line) - (size_t)length, " param_%u in %s,", j + 1, places[signature->where[j]]);
    }
    length += snprintf(line + length, sizeof(line) - (size_t)length, " %s%s */\n", signature->result ? "result in " : "no result",
                       signature->result == 8 ? "A" : signature->result == 16 ? "DE" : signature->result == 32 ? "HL:DE" : signature->result == 24 ? "DE or A (from bit 32), the code does not say which" : signature->result == 40 ? "HL:DE or A (from bit 32), the code does not say which" : "");
    if (indirect) length += snprintf(line + length, sizeof(line) - (size_t)length, "/* call_ADDRESS: the call there of the function whose address is the first argument, with all that may be one of its own */\n");
    if (wide) length += snprintf(line + length, sizeof(line) - (size_t)length, "/* a call's result of 64 bits: what it leaves in HL:DE, and in A from bit 32 */\n");
    size_t size = 0;
    unsigned used = 0;
    /* Each device spelling is shorter than the dereference it replaces. */
    for (size_t i = 0; i < r->source_size;) {
        char device[32];
        size_t written = 0;
        const size_t consumed = zs_io(r->source + i, device, &written, &used);
        if (!consumed) r->source[size++] = r->source[i++];
        else {
            memcpy(r->source + size, device, written);
            size += written;
            i += consumed;
        }
    }
    r->source_size = size;
    if (used & 1) length += snprintf(line + length, sizeof(line) - (size_t)length,
        "#define Z80_PORT(p) (*(volatile uint8_t *)(uintptr_t)(0x%08x + (p))) /* SDCC __sfr */\n", (unsigned)XDC_ZS_PORT);
    if (used & 2) length += snprintf(line + length, sizeof(line) - (size_t)length,
        "#define Z80_IFF (*(volatile uint8_t *)(uintptr_t)0x%08x) /* DI=0, EI=1 */\n"
        "#define Z80_I (*(volatile uint8_t *)(uintptr_t)0x%08x) /* interrupt vector register */\n"
        "#define Z80_RETI (*(volatile uint8_t *)(uintptr_t)0x%08x) /* end-of-interrupt signal */\n",
        (unsigned)XDC_ZS_IFF, (unsigned)XDC_ZS_I, (unsigned)XDC_ZS_RETI);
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
xxdecompiler_status xdc_source_z80sdcc_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    if (!f || f->family != XXDECOMPILER_FAMILY_Z80 || f->mode != XXDECOMPILER_Z80_Z80) return zs_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor");
    if (f->abi != XXDECOMPILER_SOURCE_ABI_Z80_SDCC || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
        return zs_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "Z80 source requires the SDCC ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!f->code || !f->code_size || f->address < XDC_ZS_MEMORY || f->address - XDC_ZS_MEMORY > 0xffff || (f->callee_count && !f->callees) || f->parameter_count || f->indirect_call_count ||
        f->dest_override_count || f->flow_override_count || f->table_count || f->register_lock_count || f->raw_pcode)
        return zs_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid Z80 function metadata");
    xdc_small8_machine small8 = {0};
    small8.cpu = XDC_SMALL8_Z80;
    small8.zs = (xdc_zs_image){f->image_code, f->image_valid, f->image_size, f->image_address};
    if (!f->image_code || !f->image_size) small8.zs = (xdc_zs_image){f->code, f->code_valid, f->code_size, f->address};
    xdc_source_machine machine = {0};
    machine.kind = XDC_SOURCE_MACHINE_SMALL8;
    machine.small8 = &small8;
    const xdc_zs_image body = {f->code, f->code_valid, f->code_size, f->address};
    zs_callees *bound = calloc(1, sizeof(*bound));
    if (!bound) return zs_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee allocation");
    size_t count = 0;
    bool indirect = false, wide = false;
    const char *problem = NULL;
    if (!xdc_zs_calls(&small8.zs, &body, bound->calls, 64, &count, &problem)) {
        free(bound);
        return zs_error(r, problem ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_OUT_OF_MEMORY, "calls", problem ? "missing-prototype" : "resource-limit", problem ? problem : "callee body scan allocation");
    }
    for (size_t t = 0; t < count; t++) {
        const xdc_zs_call *call = bound->calls + t;
        xxdecompiler_source_callee *c = bound->callees + t;
        /* The name says where the arguments go: _a, _l, _hl, _e, _de, _c, _bc, _iy, and _sN for N bytes of the stack. */
        int length = snprintf(bound->names[t], sizeof(bound->names[t]), "%s_0x%08" PRIx64, call->indirect ? "call" : "func", call->indirect ? call->target - XDC_ZS_INDIRECT : call->target);
        indirect = indirect || call->indirect;
        wide = wide || call->result_bits == 64;
        for (unsigned j = 0; j < call->count; j++) {
            static const char *const whole[] = {"a", "hl", "de", "bc", "iy"}, *const low[] = {"a", "l", "e", "c", "iy"};
            if (call->where[j] != XDC_ZS_IN_STACK) length += snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_%s", (call->bits[j] == 8 ? low : whole)[call->where[j]]);
            bound->parameters[t][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
            bound->parameters[t][j].type.kind = call->bits[j] == 8 ? XXDECOMPILER_TYPE_U1 : XXDECOMPILER_TYPE_U2;
        }
        if (call->stack_bytes) snprintf(bound->names[t] + length, sizeof(bound->names[t]) - (size_t)length, "_s%u", call->stack_bytes);
        c->address = call->target;
        c->name = bound->names[t];
        c->parameters = call->count ? bound->parameters[t] : NULL;
        c->parameter_count = call->count;
        c->return_type.kind = !call->returns || !call->result_bits ? XXDECOMPILER_TYPE_VOID : call->result_bits == 8 ? XXDECOMPILER_TYPE_U1 : call->result_bits == 16 ? XXDECOMPILER_TYPE_U2 : call->result_bits == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U8;
        c->does_not_return = !call->returns;
        c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
    }
    xdc_x86_callee_contract own;
    xdc_zs_signature signature;
    if (!xdc_zs_own_scan(&small8.zs, &body, &own, &signature)) {
        free(bound);
        return zs_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "body scan allocation");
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
        if (!signature.complete || !r->source || !zs_comment(r, &signature, indirect, wide)) {
            xxdecompiler_result_free(r);
            memset(r, 0, sizeof(*r));
            status = zs_error(r, XXDECOMPILER_OUT_OF_MEMORY, "rendering", "resource-limit", "signature comment allocation");
        }
    }
    free(bound);
    return status;
}
