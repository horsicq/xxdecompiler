/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_source_machine.h"
#include "xxdecompiler_source_small8.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static xxdecompiler_status machine_error(xxdecompiler_result *r, xxdecompiler_status status, const char *phase, const char *category, const char *message, uint64_t at,
                                         const xxdecompiler_source_function *f)
{
    xdc_fail(r, status, 0, "Source: %s", message);
    snprintf(r->detail.phase, sizeof(r->detail.phase), "%s", phase);
    snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
    if (f && at >= f->address && at - f->address < f->code_size) {
        r->detail.has_instruction = true;
        r->detail.instruction_address = at;
        r->byte_offset = (uint32_t)(at - f->address);
    }
    return status;
}
typedef struct machine_callees {
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter parameters[64][16];
    char names[64][24];
} machine_callees;
xxdecompiler_status xdc_source_machine_decompile(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    if (f && f->family == XXDECOMPILER_FAMILY_Z80 && f->abi == XXDECOMPILER_SOURCE_ABI_Z80_SDCC) return xdc_source_small8_decompile(f, options, r);
    if (f && f->family == XXDECOMPILER_FAMILY_Z80) return xdc_source_i8080_decompile(f, options, r);
    memset(r, 0, sizeof(*r));
    if (!f || f->family != XXDECOMPILER_FAMILY_M68K) return machine_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "missing function descriptor", 0, NULL);
    if (f->mode != XXDECOMPILER_M68K_68000 && f->mode != XXDECOMPILER_M68K_68020)
        return machine_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "explicit 68000 processor mode", 0, NULL);
    if ((f->abi != XXDECOMPILER_SOURCE_ABI_M68K_STACK && f->abi != XXDECOMPILER_SOURCE_ABI_M68K_CC68K) || f->dialect != XXDECOMPILER_SOURCE_DISPLAY)
        return machine_error(r, XXDECOMPILER_UNSUPPORTED, "validation", "unsupported-abi", "68000 source requires a 68000 ABI and DISPLAY (the GHIDRA or PSEUDO_C syntax)", 0,
                             NULL);
    if (!f->code || !f->code_size || f->address > UINT32_MAX || f->code_size - 1 > UINT32_MAX - f->address || f->callee_count > 64 || (f->callee_count && !f->callees) ||
        f->indirect_call_count || f->dest_override_count || f->flow_override_count || f->table_count || f->register_lock_count || f->raw_pcode)
        return machine_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "invalid 68000 function metadata", 0, NULL);
    for (size_t i = 0; i < f->parameter_count; i++)
        if (!f->parameters || f->parameters[i].register_index < XXDECOMPILER_SOURCE_X64_STACK0 || f->parameters[i].register_index > XXDECOMPILER_SOURCE_X64_STACK15)
            return machine_error(r, XXDECOMPILER_INVALID_ARGUMENT, "validation", "metadata", "a 68000 parameter is a stack slot", 0, NULL);
    xdc_source_machine machine = {XDC_SOURCE_MACHINE_M68K, f->abi == XXDECOMPILER_SOURCE_ABI_M68K_CC68K ? XDC_M68K_ABI_CC68K : XDC_M68K_ABI_STACK,
                                  f->mode == XXDECOMPILER_M68K_68020, f->m68k_a5_known, f->m68k_a5};
    const bool imaged = f->image_code && f->image_size && f->image_address <= UINT32_MAX;
    const xdc_m68k_image image = {f->image_code, f->image_valid, f->image_size, f->image_address, machine.abi, machine.cpu020};
    const xdc_m68k_image body = {f->code, f->code_valid, f->code_size, f->address, machine.abi, machine.cpu020};
    if (imaged) machine.image = image;
    machine_callees *bound = calloc(1, sizeof(*bound));
    if (!bound) return machine_error(r, XXDECOMPILER_OUT_OF_MEMORY, "validation", "resource-limit", "callee allocation", 0, NULL);
    size_t count = f->callee_count;
    for (size_t i = 0; i < count; i++) {
        bound->callees[i] = f->callees[i];
        if (f->callees[i].infer_prototype || f->callees[i].runtime_helper || f->callees[i].stack_pop || f->callees[i].variadic || f->callees[i].code) {
            free(bound);
            return machine_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", "a 68000 callee is an explicit prototype of stack slots", 0, NULL);
        }
    }
    uint64_t targets[64];
    size_t target_count = 0;
    const char *problem = NULL;
    char why[160];
    if (f->infer_unknown_callees && !xdc_m68k_direct_call_targets(&body, targets, 64, &target_count, &problem)) {
        free(bound);
        return machine_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem ? problem : "direct call target scan", 0, NULL);
    }
    for (size_t t = 0; !problem && t < target_count; t++) {
        bool described = false;
        for (size_t i = 0; i < f->callee_count; i++) described = described || f->callees[i].address == targets[t];
        if (described) continue;
        if (count == 64) {
            problem = "more than 64 callees";
            break;
        }
        xxdecompiler_source_callee *c = bound->callees + count;
        xdc_x86_callee_contract contract;
        xdc_m68k_callee more;
        if (!imaged || targets[t] < f->image_address || targets[t] - f->image_address >= f->image_size) {
            problem = "a call leaves the image: explicit callee prototype";
            break;
        }
        if (!xdc_m68k_callee_scan(&image, targets[t], &contract, &more)) {
            problem = "callee body scan allocation";
            break;
        }
        if (!contract.complete) {
            snprintf(why, sizeof(why), "the callee's body cannot be followed for its arguments (%s)", more.problem ? more.problem : "unknown");
            problem = why;
        } else if (more.registers) problem = "the callee takes an argument in a register";
        else if (contract.frame_address) problem = "the callee takes the address of its argument area (variadic)";
        else if (contract.stack_slots > 16) problem = "the callee takes more than sixteen argument cells";
        if (problem) break;
        snprintf(bound->names[count], sizeof(bound->names[count]), "func_0x%08" PRIx64, targets[t]);
        c->address = targets[t];
        c->name = bound->names[count];
        for (unsigned j = 0; j < contract.stack_slots; j++) {
            bound->parameters[count][j].register_index = XXDECOMPILER_SOURCE_X64_STACK0 + j;
            bound->parameters[count][j].type.kind = XXDECOMPILER_TYPE_U4;
        }
        c->parameters = contract.stack_slots ? bound->parameters[count] : NULL;
        c->parameter_count = contract.stack_slots;
        c->return_type.kind = contract.result_bits ? XXDECOMPILER_TYPE_U4 : XXDECOMPILER_TYPE_VOID;
        c->does_not_return = !contract.returns;
        if (c->does_not_return) c->return_type.kind = XXDECOMPILER_TYPE_VOID;
        c->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
        count++;
    }
    /* Where each takes its arguments from, and what it leaves of the registers. */
    for (size_t i = 0; !problem && i < count; i++) {
        xxdecompiler_source_callee *c = bound->callees + i;
        xdc_x86_callee_contract contract;
        bool a0 = machine.abi == XDC_M68K_ABI_CC68K;
        uint32_t changed = 0;
        if (imaged && c->address >= f->image_address && c->address - f->image_address < f->image_size) {
            xdc_m68k_callee more;
            if (!xdc_m68k_callee_scan(&image, c->address, &contract, &more)) {
                problem = "callee body scan allocation";
                break;
            }
            if (contract.complete) a0 = more.a0, changed = more.changed;
        }
        c->runtime_helper = a0 ? XDC_M68K_CALLEE_A0 : 0;
        if (i >= f->callee_count || !c->clobbered_registers) c->clobbered_registers = xdc_m68k_volatile(machine.abi);
        /* What its body leaves changed, whatever the convention promises. */
        c->clobbered_registers |= changed & UINT32_C(0xffef);
        for (size_t j = 0; j < c->parameter_count; j++)
            if (!c->parameters || c->parameters[j].register_index < XXDECOMPILER_SOURCE_X64_STACK0 || c->parameters[j].register_index > XXDECOMPILER_SOURCE_X64_STACK15)
                problem = "a 68000 callee parameter is a stack slot";
    }
    if (problem) {
        free(bound);
        return machine_error(r, XXDECOMPILER_UNSUPPORTED, "calls", "missing-prototype", problem, 0, NULL);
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
    if (status == XXDECOMPILER_OK && f->callee_count < 64) r->source_callee_used_mask &= (UINT64_C(1) << f->callee_count) - 1;
    free(bound);
    return status;
}
bool xdc_source_machine_own(const xxdecompiler_source_function *f, xdc_x86_callee_contract *own)
{
    const xdc_source_machine *m = f->machine;
    if (m->kind == XDC_SOURCE_MACHINE_SMALL8) return xdc_small8_own(f, own);
    if (m->kind == XDC_SOURCE_MACHINE_I8080) {
        const xdc_i80_image function = {f->code, f->code_valid, f->code_size, f->address, m->abi};
        unsigned how;
        const char *why;
        return xdc_i80_callee_scan(&m->program, &function, f->address, false, own, &how, &why);
    }
    const xdc_m68k_image body = {f->code, f->code_valid, f->code_size, f->address, m->abi, m->cpu020};
    if (!xdc_m68k_own_scan(&m->image, &body, own)) return false;
    /* What the walk could not follow, the lifter refuses with its reason. */
    return true;
}
bool xdc_source_machine_lift(const xxdecompiler_source_function *f, const xdc_x64_input *base, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *r)
{
    const xdc_source_machine *m = f->machine;
    if (m->kind == XDC_SOURCE_MACHINE_SMALL8) return xdc_small8_lift(f, base, options, g, r);
    if (m->kind == XDC_SOURCE_MACHINE_I8080) {
        xdc_i80_input i80 = {*base, m->abi, m->program, m->frame_memory};
        i80.base.undefined_registers |= xdc_i80_volatile();
        return xdc_i80_lift(&i80, options, g, r);
    }
    xdc_m68k_input input = {*base, m->abi, m->cpu020, m->a5_known, m->a5};
    /* No argument comes in a register: what the convention leaves free holds
     * nothing at entry. */
    input.base.undefined_registers |= xdc_m68k_volatile(m->abi);
    return xdc_m68k_lift(&input, options, g, r);
}
uint64_t xdc_source_machine_preserved(const xxdecompiler_source_function *f)
{
    const xdc_source_machine *m = f->machine;
    if (m->kind == XDC_SOURCE_MACHINE_SMALL8) return xdc_small8_preserved(f);
    return m->kind == XDC_SOURCE_MACHINE_I8080 ? xdc_i80_preserved() : xdc_m68k_preserved(m->abi);
}
const char *const *xdc_source_machine_registers(const xxdecompiler_source_function *f, size_t *count)
{
    const xdc_source_machine *m = f->machine;
    if (m->kind == XDC_SOURCE_MACHINE_SMALL8) return xdc_small8_registers(f, count);
    *count = 16;
    return m->kind == XDC_SOURCE_MACHINE_I8080 ? xdc_i80_register_names : xdc_m68k_register_names;
}
bool xdc_source_machine_big_endian(const xxdecompiler_source_function *f)
{
    const xdc_source_machine *m = f->machine;
    return m && m->kind == XDC_SOURCE_MACHINE_M68K;
}
