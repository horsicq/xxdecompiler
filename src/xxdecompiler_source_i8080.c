/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_machine.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status i8080_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    return status;
}
typedef struct i8080_callees {
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter parameters[64][16];
    char names[64][24];
} i8080_callees;
xxdecompiler_status xdc_source_i8080_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    if (!f || f->family != XXDECOMPILER_FAMILY_Z80) return i8080_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor");
    if (f->mode != XXDECOMPILER_Z80_I8080)
        return i8080_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "only 8080 code is described: Z80 instructions are not");
    if (f->abi != XXDECOMPILER_SOURCE_ABI_I8080_AZTEC || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
        return i8080_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "8080 source requires a CP/M compiler's ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)");
    if (!f->code || !f->code_size || f->address < XDC_I80_MEMORY || f->address - XDC_I80_MEMORY > 0xffff || f->callee_count || f->parameter_count ||
        f->indirect_call_count || f->dest_override_count || f->flow_override_count || f->table_count || f->register_lock_count || f->raw_pcode)
        return i8080_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid 8080 function metadata");
    xdc_source_machine machine = {.kind = XDC_SOURCE_MACHINE_I8080, .abi = XDC_I80_ABI_AZTEC, .program = {f->image_code, f->image_valid, f->image_size, f->image_address, XDC_I80_ABI_AZTEC}};
    if (!f->image_code || !f->image_size) machine.program = (xdc_i80_image){f->code, f->code_valid, f->code_size, f->address, XDC_I80_ABI_AZTEC};
    const xdc_i80_image body = {f->code, f->code_valid, f->code_size, f->address, XDC_I80_ABI_AZTEC};
    i8080_callees *bound = calloc(1, sizeof(*bound));
    if (!bound) return i8080_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee allocation");
    xdc_i80_call targets[64];
    bool has_indirect = false;
    size_t count = 0;
    const char *problem = NULL, *why = NULL;
    char text[160];
    if (!xdc_i80_call_targets(&machine.program, &body, targets, 64, &count, &problem)) {
        free(bound);
        return i8080_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem ? problem : "direct call target scan");
    }
    for (size_t t = 0; !problem && t < count; t++) {
        xxdecompiler_source_callee *c = bound->callees + t;
        xdc_x86_callee_contract contract;
        unsigned how = 0;
        const uint64_t target = targets[t].address;
        const bool indirect = target >= XDC_I80_INDIRECT;
        if (indirect) {
            /* The first displayed argument carries the pointer in HL, just
             * as it does for a register trampoline in the Z80 mode. */
            has_indirect = true;
            memset(&contract, 0, sizeof(contract));
            contract.complete = contract.returns = true;
            contract.stack_slots = targets[t].slots + 1;
            contract.result_bits = 16;
            contract.gpr_written = xdc_i80_volatile();
        } else if (target < machine.program.address || target - machine.program.address >= machine.program.size) {
            problem = "a call leaves the program";
            break;
        } else if (!xdc_i80_callee_scan(&machine.program, &machine.program, target, true, &contract, &how, &why)) {
            problem = "callee body scan allocation";
            break;
        }
        if (!contract.complete) {
            snprintf(text, sizeof(text), "the callee's body cannot be followed for its arguments (%s)", why ? why : "unknown");
            problem = text;
        }
        else if (contract.stack_slots > 16) problem = "the callee takes more than sixteen argument cells";
        if (problem) break;
        snprintf(bound->names[t], sizeof(bound->names[t]), "%s_0x%08" PRIx64, indirect ? "call" : "func",
            indirect ? target - XDC_I80_INDIRECT + XDC_I80_MEMORY : target);
        c->address = target;
        c->name = bound->names[t];
        for (unsigned j = 0; j < contract.stack_slots; j++) {
            bound->parameters[t][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
            bound->parameters[t][j].type.kind = j < 16 && contract.stack_bits[j] == 32 ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U2;
        }
        c->parameters = contract.stack_slots ? bound->parameters[t] : NULL;
        c->parameter_count = contract.stack_slots;
        c->return_type.kind = !contract.result_bits || !contract.returns ? XXDECOMPILER_TYPE_VOID : how & XDC_I80_CALLEE_LONG ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_U2;
        c->does_not_return = !contract.returns;
        c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
        c->runtime_helper = how;
        c->clobbered_registers = contract.gpr_written;
    }
    if (problem) {
        free(bound);
        return i8080_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem);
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
    if (status == XXDECOMPILER_UNSUPPORTED && !strcmp(r->detail.phase, "memory-recovery")) {
        /* The cells of the frame do not come apart into variables (one is used whole and in halves, ...): once more, with
         * the frame as the bytes it is. */
        xxdecompiler_result again;
        machine.frame_memory = true;
        if (xdc_decompile_source_function(&x, options, &again) == XXDECOMPILER_OK) {
            xxdecompiler_result_free(r);
            *r = again;
            status = XXDECOMPILER_OK;
        } else xxdecompiler_result_free(&again);
    }
    if (status == XXDECOMPILER_OK && has_indirect) {
        static const char note[] = "/* call_ADDRESS uses the function pointer in HL as its first argument. The remaining arguments come from the stack. */\n";
        char *text = malloc(sizeof(note) + r->source_size);
        if (!text) {
            xxdecompiler_result_free(r);
            status = i8080_error(r, XXDECOMPILER_OUT_OF_MEMORY, "rendering", "resource-limit", "indirect call comment allocation");
        } else {
            memcpy(text, note, sizeof(note) - 1);
            memcpy(text + sizeof(note) - 1, r->source, r->source_size + 1);
            free(r->source);
            r->source = text;
            r->source_size += sizeof(note) - 1;
        }
    }
    if (status == XXDECOMPILER_OK) r->source_callee_used_mask = 0;
    free(bound);
    return status;
}
