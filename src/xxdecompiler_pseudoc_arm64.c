/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm64.h"
#include "xxdecompiler_internal.h"
#include "xxdecompiler_pseudoc_ordered.h"
#include "xxdecompiler_pseudoc_risc_callee.h"
#include "xxdecompiler_pseudoc_summary.h"
#include "xxdecompiler_pseudoc_arm64_flow.h"
#include <cdisasm/cdisasm_format.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct a64_switch {
    uint64_t address;
    xdc_ir_id selector;
    xdc_arm64_table table;
    uint32_t helpers[XDC_ARM64_CASES];
} a64_switch;
typedef struct a64_lifter {
    const xdc_arm64_input *input;
    xdc_ir_graph *graph;
    xxdecompiler_result *diagnostic;
    cdisasm_arm_instruction *instructions;
    uint32_t *map, *blocks;
    unsigned char *leaders;
    unsigned char *targeted; /* Reached by a jump rather than from above. */
    a64_switch *switches;
    size_t switch_count;
    size_t instruction_count, words;
    const cdisasm_arm_instruction *instruction;
    uint32_t sequence;
} a64_lifter;

static xdc_ir_type a64_type(unsigned bits)
{
    xdc_ir_type result = {0};
    result.bits = bits;
    return result;
}
static xdc_ir_type a64_memory_type(void)
{
    xdc_ir_type result = {0};
    result.kind = XDC_IR_MEMORY;
    return result;
}
static bool a64_scalar_type(xdc_ir_type type, bool allow_void)
{
    if (type.kind == XDC_IR_FLOAT) return type.bits == 32 || type.bits == 64;
    return (type.kind == XDC_IR_INTEGER || type.kind == XDC_IR_POINTER) && type.bits <= 64 && (type.bits || allow_void) &&
           (type.kind != XDC_IR_POINTER || type.bits == 64) && type.pointee_bits <= 64;
}
static bool a64_error(a64_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint64_t address)
{
    xxdecompiler_result *r = l->diagnostic;
    xdc_fail(r, status, (uint32_t)(address - l->input->address), "ARM64: %s", message);
    if (r) {
        snprintf(r->detail.phase, sizeof(r->detail.phase), "arm64-lifting");
        snprintf(r->detail.category, sizeof(r->detail.category), "%s", category);
        if (address >= l->input->address && address - l->input->address < l->input->code_size) {
            r->detail.has_instruction = true;
            r->detail.instruction_address = address;
            if (l->instruction && l->instruction->address == address) {
                r->detail.has_opcode = true;
                r->detail.opcode_id = l->instruction->name_id;
                cdisasm_arm_format(l->instruction, 0, r->detail.opcode, sizeof(r->detail.opcode));
            }
        }
    }
    return false;
}
static xdc_ir_origin a64_origin(a64_lifter *l, unsigned operand)
{
    xdc_ir_origin origin = {l->instruction ? l->instruction->address : l->input->address, l->sequence++, (uint16_t)operand};
    return origin;
}
static xdc_ir_id a64_make(a64_lifter *l, xdc_ir_op op, unsigned width, const xdc_ir_id *inputs, size_t count, uint64_t immediate, unsigned operand)
{
    return xdc_ir_make(l->graph, op, a64_type(width), inputs, count, immediate, a64_origin(l, operand));
}
static xdc_ir_id a64_binary(a64_lifter *l, xdc_ir_op op, unsigned width, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id inputs[] = {a, b};
    return a64_make(l, op, width, inputs, 2, 0, 0);
}
static xdc_ir_id a64_not(a64_lifter *l, xdc_ir_id value)
{
    return a64_binary(l, XDC_IR_XOR, 1, value, xdc_ir_constant(l->graph, 1, 1));
}
static unsigned a64_width(unsigned reg)
{
    if (reg >= CDISASM_ARM_REG_W0 && reg <= CDISASM_ARM_REG_WZR) return 32;
    if (reg >= CDISASM_ARM_REG_X0 && reg <= CDISASM_ARM_REG_XZR) return 64;
    return 0;
}
static int a64_storage(unsigned reg)
{
    if (reg >= CDISASM_ARM_REG_W0 && reg <= CDISASM_ARM_REG_W30) return (int)(reg - CDISASM_ARM_REG_W0);
    if (reg >= CDISASM_ARM_REG_X0 && reg <= CDISASM_ARM_REG_X30) return (int)(reg - CDISASM_ARM_REG_X0);
    if (reg == CDISASM_ARM_REG_SP || reg == CDISASM_ARM_REG_WSP) return XDC_A64_SP;
    return -1;
}
static xdc_ir_id a64_resize(a64_lifter *l, xdc_ir_id value, unsigned from, unsigned to, bool sign, unsigned operand)
{
    if (from == to) return value;
    return a64_make(l, from > to ? XDC_IR_TRUNC : sign ? XDC_IR_SEXT : XDC_IR_ZEXT, to, &value, 1, 0, operand);
}
static xdc_ir_id a64_read_register(a64_lifter *l, unsigned reg, unsigned operand)
{
    unsigned width = a64_width(reg);
    int storage = a64_storage(reg);
    if (reg == CDISASM_ARM_REG_WZR || reg == CDISASM_ARM_REG_XZR) return xdc_ir_constant(l->graph, width, 0);
    if (storage < 0 || !width) return XDC_IR_NONE;
    return a64_resize(l, xdc_ir_read(l->graph, (unsigned)storage), 64, width, false, operand);
}
static bool a64_write_register(a64_lifter *l, unsigned reg, xdc_ir_id value, unsigned value_width)
{
    unsigned width = a64_width(reg);
    int storage = a64_storage(reg);
    if (!width || value == XDC_IR_NONE) return false;
    if (reg == CDISASM_ARM_REG_WZR || reg == CDISASM_ARM_REG_XZR) return true;
    if (storage < 0) return false;
    value = a64_resize(l, value, value_width, width, false, 0);
    /* An architectural W write always zeroes the high half of its X register. */
    value = a64_resize(l, value, width, 64, false, 0);
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, (unsigned)storage, value);
}
static xdc_ir_id a64_operand(a64_lifter *l, const cdisasm_arm_operand *p, unsigned width, unsigned operand)
{
    xdc_ir_id value;
    if (p->type == CDISASM_OPERAND_IMMEDIATE) return a64_make(l, XDC_IR_CONSTANT, width, NULL, 0, p->imm, operand); /* Expanded by cdisasm. */
    if (p->type != CDISASM_OPERAND_REGISTER) return XDC_IR_NONE;
    unsigned source_width = a64_width(p->reg);
    if (!source_width) return XDC_IR_NONE;
    value = a64_read_register(l, p->reg, operand);
    if (p->extend_type) {
        if (p->extend_type > CDISASM_ARM_EXTEND_SXTX) return XDC_IR_NONE;
        unsigned extension = ((p->extend_type - 1) % 4 + 1) * 8;
        if (extension == 24) extension = 32;
        else if (extension == 32) extension = 64;
        if (extension > source_width) return XDC_IR_NONE;
        value = a64_resize(l, value, source_width, extension, false, operand);
        value = a64_resize(l, value, extension, width, p->extend_type >= CDISASM_ARM_EXTEND_SXTB, operand);
    } else value = a64_resize(l, value, source_width, width, false, operand);
    if (p->shift_type && p->shift_amount) {
        if (p->shift_amount >= width) return XDC_IR_NONE;
        xdc_ir_id amount = xdc_ir_constant(l->graph, width, p->shift_amount);
        xdc_ir_op op = p->shift_type == CDISASM_ARM_SHIFT_LSL ? XDC_IR_SHL : p->shift_type == CDISASM_ARM_SHIFT_LSR ? XDC_IR_LSHR : XDC_IR_ASHR;
        if (p->shift_type == CDISASM_ARM_SHIFT_ROR) {
            xdc_ir_id low = a64_binary(l, XDC_IR_LSHR, width, value, amount);
            xdc_ir_id high = a64_binary(l, XDC_IR_SHL, width, value, xdc_ir_constant(l->graph, width, width - p->shift_amount));
            value = a64_binary(l, XDC_IR_OR, width, low, high);
        } else if (p->shift_type <= CDISASM_ARM_SHIFT_ASR) value = a64_binary(l, op, width, value, amount);
        else return XDC_IR_NONE;
    } else if (p->shift_type > CDISASM_ARM_SHIFT_ROR) return XDC_IR_NONE;
    return value;
}
static xdc_ir_id a64_condition(a64_lifter *l, unsigned condition)
{
    xdc_ir_id n = xdc_ir_read(l->graph, XDC_A64_N), z = xdc_ir_read(l->graph, XDC_A64_Z);
    xdc_ir_id c = xdc_ir_read(l->graph, XDC_A64_C), v = xdc_ir_read(l->graph, XDC_A64_V), result;
    switch (condition >> 1) {
        case 0: result = z; break;
        case 1: result = c; break;
        case 2: result = n; break;
        case 3: result = v; break;
        case 4: result = a64_binary(l, XDC_IR_AND, 1, c, a64_not(l, z)); break;
        case 5: result = a64_binary(l, XDC_IR_EQ, 1, n, v); break;
        case 6: result = a64_binary(l, XDC_IR_AND, 1, a64_not(l, z), a64_binary(l, XDC_IR_EQ, 1, n, v)); break;
        case 7: return xdc_ir_constant(l->graph, 1, 1); /* A64 AL and NV both hold. */
        default: return XDC_IR_NONE;
    }
    return condition & 1 ? a64_not(l, result) : result;
}
static bool a64_flags(a64_lifter *l, xdc_ir_id left, xdc_ir_id right, xdc_ir_id result, unsigned width, bool subtract, xdc_ir_id guard, unsigned fallback)
{
    xdc_ir_id flags[4], zero = xdc_ir_constant(l->graph, width, 0);
    flags[0] = a64_make(l, XDC_IR_EXTRACT, 1, &result, 1, width - 1, 0);
    flags[1] = subtract ? a64_binary(l, XDC_IR_EQ, 1, left, right) : a64_binary(l, XDC_IR_EQ, 1, result, zero);
    flags[2] = a64_binary(l, subtract ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, 1, left, right);
    if (subtract) flags[2] = a64_not(l, flags[2]);
    flags[3] = a64_binary(l, subtract ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW, 1, left, right);
    for (unsigned i = 0; i < 4; i++) {
        if (guard != XDC_IR_NONE) {
            xdc_ir_id inputs[] = {guard, flags[i], xdc_ir_constant(l->graph, 1, (fallback >> (3 - i)) & 1)};
            flags[i] = a64_make(l, XDC_IR_SELECT, 1, inputs, 3, 0, 0);
        }
        if (flags[i] == XDC_IR_NONE || !xdc_ir_write(l->graph, XDC_A64_N + i, flags[i])) return false;
    }
    return true;
}
static const xdc_arm64_callee *a64_callee(const a64_lifter *l, uint64_t target)
{
    for (size_t i = 0; i < l->input->callee_count; i++)
        if (l->input->callees[i].address == target) return l->input->callees + i;
    return NULL;
}
/* Where the register branch at address goes, if that is known. */
static const uint64_t *a64_direct_site(const a64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->input->direct_site_count; i++)
        if (l->input->direct_sites[i][0] == address) return l->input->direct_sites[i] + 1;
    return NULL;
}
/* The prototype declared for the indirect call site at address, if any. */
static const xdc_arm64_callee *a64_indirect_contract(const a64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->input->indirect_call_count; i++)
        if (l->input->indirect_calls[i].address == address) return l->input->indirect_calls + i;
    return NULL;
}
static xdc_ir_id a64_result(a64_lifter *l)
{
    const xdc_ir_type type = l->input->return_type;
    if (!type.bits) return XDC_IR_NONE;
    xdc_ir_id value = a64_resize(l, xdc_ir_read(l->graph, type.kind == XDC_IR_FLOAT ? XDC_A64_V0 : 0), 64, type.bits, false, 0);
    return type.kind == XDC_IR_FLOAT && value != XDC_IR_NONE ? xdc_ir_make(l->graph, XDC_IR_BITCAST, type, &value, 1, 0, a64_origin(l, 0)) : value;
}
/* indirect_target is the computed destination of a BLR, or XDC_IR_NONE for a
 * direct call. */
static bool a64_call_to(a64_lifter *l, uint64_t target, bool tail, xdc_ir_id indirect_target)
{
    const xdc_arm64_callee *callee = indirect_target != XDC_IR_NONE ? a64_indirect_contract(l, l->instruction->address) : a64_callee(l, target);
    for (size_t i = 0; indirect_target == XDC_IR_NONE && i < l->input->call_site_count; i++)
        if (l->input->call_sites[i].address == l->instruction->address) callee = l->input->call_sites + i;
    const bool fixed_stack = callee && indirect_target == XDC_IR_NONE && callee == a64_callee(l, target);
    xdc_ir_id prior_link = xdc_ir_read(l->graph, 30);
    xdc_ir_id inputs[34], memory = xdc_ir_read(l->graph, XDC_A64_MEMORY);
    size_t count = 1;
    inputs[0] = memory;
    uint32_t clobbered = callee ? callee->clobbered_registers : UINT32_C(0x4007ffff);
    unsigned effects = callee ? callee->memory_effects : XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN;
    if (callee) {
        uint64_t packed_offset = 0;
        for (size_t i = 0; i < callee->parameter_count; i++) {
            const xdc_arm64_parameter *parameter = callee->parameters + i;
            xdc_ir_id value;
            if (parameter->reg >= XDC_A64_STACK) {
                const unsigned bits = parameter->type.bits;
                if (bits != 8 && bits != 16 && bits != 32 && bits != 64) return false;
                const uint64_t bytes = bits / 8;
                uint64_t offset = 8 * (uint64_t)(parameter->reg - XDC_A64_STACK);
                if (l->input->packed_stack && !callee->imported && fixed_stack) {
                    offset = (packed_offset + bytes - 1) & ~(bytes - 1);
                    packed_offset = offset + bytes;
                }
                xdc_ir_id at[] = {xdc_ir_read(l->graph, XDC_A64_SP), a64_make(l, XDC_IR_CONSTANT, 64, NULL, 0, offset, (unsigned)i)};
                xdc_ir_id in[] = {memory, a64_make(l, XDC_IR_ADD, 64, at, 2, 0, (unsigned)i)};
                value = a64_make(l, XDC_IR_LOAD, bits, in, 2, 0, (unsigned)i);
                if (value == XDC_IR_NONE) return false;
                l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
            } else value = a64_resize(l, xdc_ir_read(l->graph, parameter->reg), 64, parameter->type.bits, false, (unsigned)i);
            inputs[count++] = xdc_ir_make(l->graph, parameter->type.kind == XDC_IR_FLOAT ? XDC_IR_BITCAST : XDC_IR_COPY, parameter->type, &value, 1, 0, a64_origin(l, (unsigned)i));
        }
    } else {
        /* Unknown argument consumption stays explicit. No no-argument function
         * declaration or no-side-effects contract can be inferred from BL. */
        for (unsigned reg = 0; reg < 8; reg++) inputs[count++] = xdc_ir_read(l->graph, reg);
        inputs[count++] = xdc_ir_read(l->graph, XDC_A64_SP);
    }
    /* The computed destination is the call's last input, which is where the
     * printer reads it from to write (*target)(arguments). */
    if (indirect_target != XDC_IR_NONE) inputs[count++] = indirect_target;
    xdc_summary_instance summary = {0};
    if (callee && callee->summary && !xdc_summary_instantiate(l->graph, callee->summary, inputs + 1, count - 1, a64_origin(l, 0), &summary))
        return a64_error(l, XXDECOMPILER_UNSUPPORTED, "calls", summary.error ? summary.error : "callee body summary", l->instruction->address);
    xdc_ir_type result_type = callee ? callee->return_type : a64_type(64);
    if (!result_type.bits) result_type = a64_memory_type();
    xdc_ir_id call = xdc_ir_make(l->graph, XDC_IR_CALL, result_type, inputs, count, indirect_target != XDC_IR_NONE ? 0 : target, a64_origin(l, 0));
    if (call == XDC_IR_NONE) {
        xdc_summary_instance_free(&summary);
        return false;
    }
    l->graph->nodes[call].effects = effects;
    l->graph->nodes[call].indirect_call = indirect_target != XDC_IR_NONE;
    l->graph->nodes[call].does_not_return = callee && callee->does_not_return;
    bool summary_ok = !(callee && callee->name) || xdc_ir_name(l->graph, call, callee->name);
    /* A call with a site prototype has a known signature under an internal
     * name that is never printed, which is the convention the x64 lowering
     * uses and what the signature recovery looks for. */
    if (summary_ok && indirect_target != XDC_IR_NONE) summary_ok = xdc_ir_name(l->graph, call, "indirect");
    if (summary_ok && callee && callee->summary) summary_ok = xdc_summary_attach(l->graph, call, &summary);
    xdc_summary_instance_free(&summary);
    if (!summary_ok) return a64_error(l, XXDECOMPILER_UNSUPPORTED, "calls", "callee body summary attachment", l->instruction->address);
    if (effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id dependencies[] = {memory, call};
        xdc_ir_id next = xdc_ir_make(l->graph, XDC_IR_MEMORY_CLOBBER, a64_memory_type(), dependencies, 2, 0, a64_origin(l, 0));
        if (next == XDC_IR_NONE || !xdc_ir_write(l->graph, XDC_A64_MEMORY, next)) return false;
    }
    for (unsigned reg = 0; reg < 31; reg++)
        if (clobbered & (UINT32_C(1) << reg)) {
            xdc_ir_id value = a64_make(l, XDC_IR_UNDEFINED, 64, reg == 30 ? &prior_link : NULL, reg == 30 ? 1 : 0, 0, reg);
            if (!xdc_ir_write(l->graph, reg, value)) return false;
        }
    for (unsigned flag = XDC_A64_N; flag <= XDC_A64_V; flag++)
        if (!xdc_ir_write(l->graph, flag, a64_make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0))) return false;
    /* V8..V15 keep their low halves. */
    for (unsigned reg = 0; reg < 32; reg++) {
        if (callee && callee->preserved_vectors >> reg & 1) continue;
        if ((reg < 8 || reg > 15) && !xdc_ir_write(l->graph, XDC_A64_V0 + reg, a64_make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, 0))) return false;
        if (!xdc_ir_write(l->graph, XDC_A64_HIGH0 + reg, a64_make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, 0))) return false;
    }
    {
        xdc_ir_id inputs_after[] = {xdc_ir_read(l->graph, XDC_A64_FP_STATE), call};
        if (!xdc_ir_write(l->graph, XDC_A64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_CLOBBER, a64_memory_type(), inputs_after, 2, 0, a64_origin(l, 0)))) return false;
    }
    if (result_type.kind != XDC_IR_MEMORY) {
        /* A narrow ABI return defines only its declared bits. An instruction
         * writing W0 has stronger upper-bit semantics than a call contract. */
        xdc_ir_id value = call;
        if (result_type.kind == XDC_IR_FLOAT) value = a64_make(l, XDC_IR_BITCAST, result_type.bits, &value, 1, 0, 0);
        if (result_type.bits == 1) value = a64_make(l, XDC_IR_ZEXT, 8, &value, 1, 0, 0);
        if (result_type.bits < 64) {
            const bool half = result_type.kind == XDC_IR_INTEGER && result_type.bits == 32 && callee;
            if (half && callee->upper_zero) value = a64_make(l, XDC_IR_ZEXT, 64, &value, 1, 0, 0);
            else {
                const uint64_t declared = half && (indirect_target != XDC_IR_NONE || callee->imported) ? XDC_X64_DECLARED_HALF : 0;
                xdc_ir_id undefined = a64_make(l, XDC_IR_UNDEFINED, 64, NULL, 0, declared, 0), parts[] = {undefined, value};
                value = a64_make(l, XDC_IR_INSERT, 64, parts, 2, 0, 0);
            }
        }
        if (!xdc_ir_write(l->graph, result_type.kind == XDC_IR_FLOAT ? XDC_A64_V0 : 0, value)) return false;
    }
    if (callee && callee->does_not_return) return xdc_ir_noreturn(l->graph);
    if (tail) {
        xdc_ir_id value = a64_result(l);
        if (l->input->return_type.bits && value == XDC_IR_NONE) return false;
        return xdc_ir_return(l->graph, value);
    }
    return true;
}
static bool a64_call(a64_lifter *l, uint64_t target, bool tail)
{
    return a64_call_to(l, target, tail, XDC_IR_NONE);
}
static uint32_t a64_target(const a64_lifter *l, uint64_t address)
{
    if (address < l->input->address || address - l->input->address >= l->input->code_size || ((address - l->input->address) & 3)) return XDC_IR_NONE;
    return l->blocks[(address - l->input->address) / 4];
}
/* What this lowering refuses on compiler-generated AArch64, measured over
 * `lib/arm64-v8a/libfbjni.so` (191 functions) and recorded so the next reader
 * does not re-derive it. BLR was the largest of these at 66 functions and is
 * now lifted: its prototype is read from the one site, because an indirect
 * target has no declaration and no second site to merge with. What is left:
 *
 *  - MRS (38): reads a system register. `s3_3_c13_c0_2` is TPIDR_EL0, the
 *    thread pointer; its value is set by the operating system, not by the
 *    program, so modelling it would only move the refusal to its first use.
 *  - LDARB / STLR (20): a load-acquire or store-release. The value behaviour
 *    is an ordinary load or store, but the ordering it guarantees to other
 *    observers is not statable in the C this library emits -- the same reason
 *    the x64 lowering refuses a LOCK prefix.
 *  - STP/LDP of Q registers (7): 128-bit SIMD lanes, not started, as on x64.
 * The bit field moves, whose operands the decoder writes in two ways under
 * one name, are read from the encoding (a64_encoded). */
static xdc_ir_id a64_general(a64_lifter *l, unsigned number, unsigned width)
{
    if (number == 31) return xdc_ir_constant(l->graph, width, 0);
    return a64_resize(l, xdc_ir_read(l->graph, number), 64, width, false, 0);
}
static bool a64_set_general(a64_lifter *l, unsigned number, xdc_ir_id value, unsigned width)
{
    if (value == XDC_IR_NONE) return false;
    return number == 31 || xdc_ir_write(l->graph, number, a64_resize(l, value, width, 64, false, 0));
}
static xdc_ir_id a64_shift(a64_lifter *l, xdc_ir_op op, unsigned width, xdc_ir_id value, unsigned amount)
{
    return amount ? a64_binary(l, op, width, value, xdc_ir_constant(l->graph, width, amount)) : value;
}
/* The value DecodeBitMasks gives a logical immediate, or zero for none. */
static uint64_t a64_bitmask(unsigned n, unsigned immr, unsigned imms, unsigned width)
{
    unsigned size = 0;
    for (unsigned bit = 7; bit-- > 0;)
        if ((n << 6 | (~imms & 63)) >> bit & 1) {
            size = 1u << bit;
            break;
        }
    if (size < 2 || size > width) return 0;
    const unsigned ones = (imms & (size - 1)) + 1, turn = immr & (size - 1);
    if (ones == size) return 0;
    uint64_t element = (UINT64_C(1) << ones) - 1, result = 0;
    if (turn) element = (element >> turn | element << (size - turn)) & xdc_pc_width_mask(size);
    for (unsigned at = 0; at < width; at += size) result |= element << at;
    return result;
}
/* Data processing on general registers, read from the encoding: its aliases
 * (MUL, NEG, TST, LSL, UBFX, CINC...) then need no rules of their own.
 * Returns 1 for a lifted instruction, 0 for one of another group, -1 for one
 * that is refused. */
static int a64_encoded(a64_lifter *l, uint32_t w)
{
    const unsigned width = w >> 31 ? 64 : 32, rd = w & 31, rn = w >> 5 & 31, rm = w >> 16 & 31, ra = w >> 10 & 31;
    xdc_ir_id value;
    if ((w & 0x1f800000u) == 0x13000000u) { /* SBFM, BFM, UBFM */
        const unsigned op = w >> 29 & 3, immr = w >> 16 & 63, imms = w >> 10 & 63;
        if (op == 3 || (w >> 22 & 1) != (w >> 31) || immr >= width || imms >= width) return -1;
        if (width == 64 && op != 1 && immr <= imms && imms < 32) { /* A field of the low half. */
            const unsigned size = imms - immr + 1;
            value = a64_shift(l, XDC_IR_LSHR, 32, a64_general(l, rn, 32), immr);
            if (size == 8 || size == 16) value = a64_resize(l, a64_resize(l, value, 32, size, false, 0), size, 32, !op, 0);
            else if (size < 32 && op) value = a64_binary(l, XDC_IR_AND, 32, value, xdc_ir_constant(l->graph, 32, xdc_pc_width_mask(size)));
            else if (size < 32) value = a64_shift(l, XDC_IR_ASHR, 32, a64_shift(l, XDC_IR_SHL, 32, value, 32 - size), 32 - size);
            return a64_set_general(l, rd, a64_resize(l, value, 32, 64, !op, 0), 64) ? 1 : -1;
        }
        value = a64_general(l, rn, width);
        if (op == 1) {
            const unsigned size = imms >= immr ? imms - immr + 1 : imms + 1, at = imms >= immr ? 0 : width - immr;
            const uint64_t mask = xdc_pc_width_mask(size) << at & xdc_pc_width_mask(width);
            value = imms >= immr ? a64_shift(l, XDC_IR_LSHR, width, value, immr) : a64_shift(l, XDC_IR_SHL, width, value, at);
            if (mask != xdc_pc_width_mask(width)) {
                value = a64_binary(l, XDC_IR_AND, width, value, xdc_ir_constant(l->graph, width, mask));
                value = a64_binary(l, XDC_IR_OR, width, a64_binary(l, XDC_IR_AND, width, a64_general(l, rd, width), xdc_ir_constant(l->graph, width, ~mask & xdc_pc_width_mask(width))), value);
            }
        } else if (imms >= immr) {
            const unsigned size = imms - immr + 1;
            if (imms == width - 1) value = a64_shift(l, op ? XDC_IR_LSHR : XDC_IR_ASHR, width, value, immr);
            else {
                value = a64_shift(l, XDC_IR_LSHR, width, value, immr);
                if (size == 8 || size == 16 || size == 32) value = a64_resize(l, a64_resize(l, value, width, size, false, 0), size, width, !op, 0);
                else if (op) value = a64_binary(l, XDC_IR_AND, width, value, xdc_ir_constant(l->graph, width, xdc_pc_width_mask(size)));
                else value = a64_shift(l, XDC_IR_ASHR, width, a64_shift(l, XDC_IR_SHL, width, value, width - size), width - size);
            }
        } else {
            const unsigned size = imms + 1, at = width - immr;
            if (size == 8 || size == 16 || size == 32) value = a64_resize(l, a64_resize(l, value, width, size, false, 0), size, width, !op, 0);
            else if (op && size + at < width) value = a64_binary(l, XDC_IR_AND, width, value, xdc_ir_constant(l->graph, width, xdc_pc_width_mask(size)));
            else if (!op && size + at < width) return a64_set_general(l, rd, a64_shift(l, XDC_IR_ASHR, width, a64_shift(l, XDC_IR_SHL, width, value, width - size), width - size - at), width) ? 1 : -1;
            value = a64_shift(l, XDC_IR_SHL, width, value, at);
        }
        return a64_set_general(l, rd, value, width) ? 1 : -1;
    }
    if ((w & 0x7fa00000u) == 0x13800000u) { /* EXTR */
        if ((w >> 22 & 1) != (w >> 31) || ra >= width) return -1;
        value = a64_general(l, rm, width);
        if (w >> 10 & 63) {
            const unsigned at = w >> 10 & 63;
            if (at >= width) return -1;
            value = a64_binary(l, XDC_IR_OR, width, a64_shift(l, XDC_IR_LSHR, width, value, at), a64_shift(l, XDC_IR_SHL, width, a64_general(l, rn, width), width - at));
        }
        return a64_set_general(l, rd, value, width) ? 1 : -1;
    }
    if ((w & 0x7f000000u) == 0x1b000000u) { /* MADD, MSUB and the widening forms. */
        const unsigned op = w >> 21 & 7;
        xdc_ir_id left, right;
        if (op == 0) left = a64_general(l, rn, width), right = a64_general(l, rm, width);
        else if ((op == 1 || op == 5) && width == 64) {
            left = a64_resize(l, a64_general(l, rn, 32), 32, 64, op == 1, 0);
            right = a64_resize(l, a64_general(l, rm, 32), 32, 64, op == 1, 0);
        } else if ((op == 2 || op == 6) && width == 64 && ra == 31) { /* SMULH, UMULH from 32-bit halves. */
            xdc_ir_id x = a64_general(l, rn, 64), y = a64_general(l, rm, 64), mask = xdc_ir_constant(l->graph, 64, UINT32_MAX);
            xdc_ir_id x0 = a64_binary(l, XDC_IR_AND, 64, x, mask), y0 = a64_binary(l, XDC_IR_AND, 64, y, mask);
            const xdc_ir_op high = op == 6 ? XDC_IR_LSHR : XDC_IR_ASHR;
            xdc_ir_id x1 = a64_shift(l, high, 64, x, 32), y1 = a64_shift(l, high, 64, y, 32);
            xdc_ir_id t = a64_binary(l, XDC_IR_ADD, 64, a64_binary(l, XDC_IR_MUL, 64, x1, y0), a64_shift(l, XDC_IR_LSHR, 64, a64_binary(l, XDC_IR_MUL, 64, x0, y0), 32));
            xdc_ir_id v = a64_binary(l, XDC_IR_ADD, 64, a64_binary(l, XDC_IR_MUL, 64, x0, y1), a64_binary(l, XDC_IR_AND, 64, t, mask));
            value = a64_binary(l, XDC_IR_ADD, 64, a64_binary(l, XDC_IR_ADD, 64, a64_binary(l, XDC_IR_MUL, 64, x1, y1), a64_shift(l, high, 64, t, 32)), a64_shift(l, high, 64, v, 32));
            return a64_set_general(l, rd, value, 64) ? 1 : -1;
        } else return -1;
        value = a64_binary(l, XDC_IR_MUL, width, left, right);
        if (ra != 31) value = a64_binary(l, w >> 15 & 1 ? XDC_IR_SUB : XDC_IR_ADD, width, a64_general(l, ra, width), value);
        else if (w >> 15 & 1) value = a64_binary(l, XDC_IR_SUB, width, xdc_ir_constant(l->graph, width, 0), value);
        return a64_set_general(l, rd, value, width) ? 1 : -1;
    }
    if ((w & 0x7fe00000u) == 0x1ac00000u) {
        const unsigned op = w >> 10 & 63;
        xdc_ir_id left = a64_general(l, rn, width), right = a64_general(l, rm, width);
        if (op == 2 || op == 3) {
            if (!l->input->c_division) return -1;
            value = a64_make(l, op == 3 ? XDC_IR_SDIV : XDC_IR_UDIV, width, (xdc_ir_id[]){left, right}, 2, op == 3, 0);
        } else if (op >= 8 && op <= 11) {
            right = a64_binary(l, XDC_IR_AND, 32, a64_general(l, rm, 32), xdc_ir_constant(l->graph, 32, width - 1));
            if (op == 11) {
                xdc_ir_id other = a64_binary(l, XDC_IR_AND, 32, a64_binary(l, XDC_IR_SUB, 32, xdc_ir_constant(l->graph, 32, 0), right), xdc_ir_constant(l->graph, 32, width - 1));
                value = a64_binary(l, XDC_IR_OR, width, a64_binary(l, XDC_IR_LSHR, width, left, right), a64_binary(l, XDC_IR_SHL, width, left, other));
            } else value = a64_binary(l, op == 8 ? XDC_IR_SHL : op == 9 ? XDC_IR_LSHR : XDC_IR_ASHR, width, left, right);
        } else return -1;
        return a64_set_general(l, rd, value, width) ? 1 : -1;
    }
    if ((w & 0x7fffc000u) == 0x5ac00000u) { /* REV16, REV32, REV */
        const unsigned op = w >> 10 & 15, group = op == 1 ? 2 : op == 2 ? 4 : op == 3 && width == 64 ? 8 : 0;
        xdc_ir_id in[8];
        uint64_t offsets = 0;
        if (op == 0 || op == 4) { /* RBIT and CLZ, including CLZ(0) == width. */
            value = a64_general(l, rn, width);
            value = a64_make(l, op ? XDC_IR_CLZ : XDC_IR_RBIT, width, &value, 1, 0, 0);
            return a64_set_general(l, rd, value, width) ? 1 : -1;
        }
        if (!group) return -1;
        value = a64_general(l, rn, width);
        for (unsigned i = 0; i < width / 8; i++) {
            in[i] = value;
            offsets |= (uint64_t)(i ^ (group - 1)) << (3 * i);
        }
        return a64_set_general(l, rd, a64_make(l, XDC_IR_BYTE_JOIN, width, in, width / 8, offsets, 0), width) ? 1 : -1;
    }
    if ((w & 0x3fe00800u) == 0x1a800000u) { /* CSEL, CSINC, CSINV, CSNEG */
        const unsigned op = (w >> 30 & 1) << 1 | (w >> 10 & 1), condition = w >> 12 & 15;
        xdc_ir_id inputs[3];
        if (condition >= 14) return -1;
        inputs[0] = a64_condition(l, condition);
        inputs[1] = a64_general(l, rn, width);
        inputs[2] = a64_general(l, rm, width);
        if (op == 1) inputs[2] = rm == 31 ? xdc_ir_constant(l->graph, width, 1) : a64_binary(l, XDC_IR_ADD, width, inputs[2], xdc_ir_constant(l->graph, width, 1));
        if (op == 2) inputs[2] = rm == 31 ? xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)) : a64_binary(l, XDC_IR_XOR, width, inputs[2], xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)));
        if (op == 3) inputs[2] = a64_binary(l, XDC_IR_SUB, width, xdc_ir_constant(l->graph, width, 0), inputs[2]);
        if (inputs[0] == XDC_IR_NONE || inputs[1] == XDC_IR_NONE || inputs[2] == XDC_IR_NONE) return -1;
        if (rn == 31 && rm == 31 && (op == 1 || op == 2)) { /* CSET, CSETM: the condition itself. */
            inputs[0] = a64_condition(l, condition ^ 1);
            inputs[1] = inputs[2];
            inputs[2] = xdc_ir_constant(l->graph, width, 0);
        }
        return a64_set_general(l, rd, a64_make(l, XDC_IR_SELECT, width, inputs, 3, 0, 0), width) ? 1 : -1;
    }
    if ((w & 0x1f200000u) == 0x0b000000u || (w & 0x1f000000u) == 0x0a000000u || (w & 0x1f800000u) == 0x12000000u) {
        /* ADD/SUB and the logical group: shifted register, or bit mask. */
        const bool arithmetic = (w & 0x01000000u) && !(w & 0x10000000u), immediate = (w & 0x10000000u) != 0;
        const unsigned op = w >> 29 & 3, turn = w >> 22 & 3, amount = w >> 10 & 63;
        xdc_ir_id left = a64_general(l, rn, width), right;
        if (immediate) {
            const uint64_t mask = a64_bitmask(w >> 22 & 1, w >> 16 & 63, w >> 10 & 63, width);
            if (!mask || ((w >> 22 & 1) && width == 32)) return -1;
            right = xdc_ir_constant(l->graph, width, mask);
        } else {
            if (amount >= width || (arithmetic && turn == 3)) return -1;
            right = a64_general(l, rm, width);
            if (turn == 3 && amount) right = a64_binary(l, XDC_IR_OR, width, a64_shift(l, XDC_IR_LSHR, width, right, amount), a64_shift(l, XDC_IR_SHL, width, right, width - amount));
            else if (turn < 3) right = a64_shift(l, turn == 0 ? XDC_IR_SHL : turn == 1 ? XDC_IR_LSHR : XDC_IR_ASHR, width, right, amount);
        }
        if (arithmetic) {
            const bool subtract = (op & 2) != 0;
            value = a64_binary(l, subtract ? XDC_IR_SUB : XDC_IR_ADD, width, left, right);
            if (!a64_set_general(l, rd, value, width)) return -1;
            return !(op & 1) || a64_flags(l, left, right, value, width, subtract, XDC_IR_NONE, 0) ? 1 : -1;
        }
        if (!immediate && (w >> 21 & 1)) right = a64_binary(l, XDC_IR_XOR, width, right, xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)));
        if (rn == 31 && op == 1) value = right;
        else value = a64_binary(l, op == 1 ? XDC_IR_OR : op == 2 ? XDC_IR_XOR : XDC_IR_AND, width, left, right);
        if (value == XDC_IR_NONE) return -1;
        if (immediate && op != 3 && rd == 31) return xdc_ir_write(l->graph, XDC_A64_SP, a64_resize(l, value, width, 64, false, 0)) ? 1 : -1;
        if (!a64_set_general(l, rd, value, width)) return -1;
        if (op == 3) {
            const xdc_ir_id clear = xdc_ir_constant(l->graph, 1, 0);
            if (!xdc_ir_write(l->graph, XDC_A64_N, a64_make(l, XDC_IR_EXTRACT, 1, &value, 1, width - 1, 0)) ||
                !xdc_ir_write(l->graph, XDC_A64_Z, a64_binary(l, XDC_IR_EQ, 1, value, xdc_ir_constant(l->graph, width, 0))) || !xdc_ir_write(l->graph, XDC_A64_C, clear) ||
                !xdc_ir_write(l->graph, XDC_A64_V, clear))
                return -1;
        }
        return 1;
    }
    if ((w & 0x1f200000u) == 0x0b200000u) { /* ADD/SUB, extended register */
        const unsigned option = w >> 13 & 7, amount = w >> 10 & 7, from = 8u << (option & 3);
        const bool subtract = w >> 30 & 1, flags = w >> 29 & 1;
        if (w >> 22 & 3 || amount > 4 || from > width) return -1;
        xdc_ir_id left = rn == 31 ? a64_resize(l, xdc_ir_read(l->graph, XDC_A64_SP), 64, width, false, 0) : a64_general(l, rn, width);
        xdc_ir_id right = a64_resize(l, a64_resize(l, a64_general(l, rm, width), width, from, false, 0), from, width, option >> 2, 0);
        right = a64_shift(l, XDC_IR_SHL, width, right, amount);
        value = a64_binary(l, subtract ? XDC_IR_SUB : XDC_IR_ADD, width, left, right);
        if (value == XDC_IR_NONE) return -1;
        if (!flags) return xdc_ir_write(l->graph, rd == 31 ? XDC_A64_SP : rd, a64_resize(l, value, width, 64, false, 0)) ? 1 : -1;
        return a64_set_general(l, rd, value, width) && a64_flags(l, left, right, value, width, subtract, XDC_IR_NONE, 0) ? 1 : -1;
    }
    return 0;
}
static xdc_ir_type a64_float(unsigned bits)
{
    xdc_ir_type result = {0};
    result.bits = bits;
    result.kind = XDC_IR_FLOAT;
    return result;
}
static xdc_ir_id a64_cast(a64_lifter *l, xdc_ir_id value, xdc_ir_type type)
{
    return value == XDC_IR_NONE ? value : xdc_ir_make(l->graph, XDC_IR_BITCAST, type, &value, 1, 0, a64_origin(l, 0));
}
/* The low bits of a vector register, as an integer. */
static xdc_ir_id a64_vector(a64_lifter *l, unsigned number, unsigned bits)
{
    return a64_resize(l, xdc_ir_read(l->graph, XDC_A64_V0 + number), 64, bits, false, 0);
}
static xdc_ir_id a64_real(a64_lifter *l, unsigned number, unsigned bits)
{
    return a64_cast(l, a64_vector(l, number, bits), a64_float(bits));
}
/* A scalar write clears the rest of the register. */
static bool a64_set_vector(a64_lifter *l, unsigned number, xdc_ir_id value, unsigned bits, xdc_ir_id high)
{
    if (value == XDC_IR_NONE) return false;
    if (l->graph->nodes[value].type.kind == XDC_IR_FLOAT) value = a64_cast(l, value, a64_type(bits));
    if (bits < 64 && value != XDC_IR_NONE) {
        /* Inserted, so that the register's low half is still seen as it is. */
        xdc_ir_id parts[] = {xdc_ir_constant(l->graph, 64, 0), value};
        value = a64_make(l, XDC_IR_INSERT, 64, parts, 2, 0, 0);
    }
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, XDC_A64_V0 + number, value) &&
           xdc_ir_write(l->graph, XDC_A64_HIGH0 + number, high == XDC_IR_NONE ? xdc_ir_constant(l->graph, 64, 0) : high);
}
/* One operation of the floating environment. */
static xdc_ir_id a64_fp(a64_lifter *l, xdc_ir_op op, xdc_ir_type type, const xdc_ir_id *values, size_t count, uint64_t immediate)
{
    xdc_ir_id inputs[4] = {xdc_ir_read(l->graph, XDC_A64_FP_STATE)};
    for (size_t i = 0; i < count; i++)
        if ((inputs[i + 1] = values[i]) == XDC_IR_NONE) return XDC_IR_NONE;
    xdc_ir_id result = xdc_ir_make(l->graph, op, type, inputs, count + 1, immediate, a64_origin(l, 0));
    if (result == XDC_IR_NONE) return result;
    xdc_ir_id after[] = {inputs[0], result};
    return xdc_ir_write(l->graph, XDC_A64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, a64_memory_type(), after, 2, 0, a64_origin(l, 0))) ? result : XDC_IR_NONE;
}
static xdc_ir_id a64_negated(a64_lifter *l, xdc_ir_id value, unsigned bits)
{
    value = a64_binary(l, XDC_IR_XOR, bits, a64_cast(l, value, a64_type(bits)), xdc_ir_constant(l->graph, bits, UINT64_C(1) << (bits - 1)));
    return a64_cast(l, value, a64_float(bits));
}
/* Loads and stores, read from the encoding: 1, 0 for another group, -1. */
static int a64_transfer(a64_lifter *l, uint32_t w)
{
    const unsigned rt = w & 31, rn = w >> 5 & 31, rm = w >> 16 & 31, second = w >> 10 & 31;
    const bool vector = w >> 26 & 1;
    unsigned registers[2] = {rt, second}, count = 1, width, to = 64;
    bool load, sign = false, back = false, post = false;
    xdc_ir_id address, base = XDC_IR_NONE, moved = XDC_IR_NONE;
    if ((w & 0x3b000000u) == 0x18000000u) { /* Literal */
        const unsigned opc = w >> 30;
        if (opc == 3) return -1;
        width = vector ? 32u << opc : opc == 1 ? 64 : 32;
        sign = !vector && opc == 2;
        to = !vector && opc == 0 ? 32 : 64;
        load = true;
        address = xdc_ir_constant(l->graph, 64, l->instruction->address + (uint64_t)((int64_t)((uint64_t)(w >> 5 & 0x7ffff) << 45) >> 43));
    } else {
        int64_t by = 0;
        if ((w & 0x3a000000u) == 0x28000000u) { /* Pairs */
            const unsigned opc = w >> 30, mode = w >> 23 & 3;
            if (opc == 3 || (opc == 1 && !vector && !(w >> 22 & 1))) return -1;
            width = vector ? 32u << opc : opc == 2 ? 64 : 32;
            sign = !vector && opc == 1;
            to = !vector && opc == 0 ? 32 : 64;
            load = w >> 22 & 1;
            count = 2;
            by = ((int64_t)((uint64_t)(w >> 15 & 127) << 57) >> 57) * (int64_t)(width / 8);
            back = mode & 1;
            post = mode == 1;
        } else if ((w & 0x3a000000u) == 0x38000000u) { /* One register */
            const unsigned size = w >> 30, opc = w >> 22 & 3;
            if (vector) {
                if ((opc & 2) && size) return -1;
                width = opc & 2 ? 128 : 8u << size;
                load = opc & 1;
            } else {
                width = 8u << size;
                load = opc != 0;
                sign = opc >= 2;
                if (size == 3 && opc >= 2) return opc == 2 ? 1 : -1; /* PRFM changes nothing. */
                if (size == 2 && opc == 3) return -1;
                to = opc == 2 || size == 3 ? 64 : 32;
            }
            if (w >> 24 & 1) by = (int64_t)(w >> 10 & 0xfff) * (int64_t)(width / 8);
            else if (w >> 21 & 1) {
                const unsigned option = w >> 13 & 7;
                if ((w >> 10 & 3) != 2 || !(option & 2)) return -1;
                unsigned scale = 0;
                while (8u << scale < width) scale++;
                xdc_ir_id index = option & 1 ? a64_general(l, rm, 64) : a64_resize(l, a64_general(l, rm, 32), 32, 64, option >> 2, 1);
                if (w >> 12 & 1 && scale) index = a64_binary(l, XDC_IR_MUL, 64, index, xdc_ir_constant(l->graph, 64, UINT64_C(1) << scale));
                moved = index;
            } else {
                const unsigned mode = w >> 10 & 3;
                if (mode == 2) return -1;
                by = (int64_t)((uint64_t)(w >> 12 & 511) << 55) >> 55;
                back = mode & 1;
                post = mode == 1;
            }
        } else return 0;
        base = xdc_ir_read(l->graph, rn == 31 ? XDC_A64_SP : rn);
        moved = moved != XDC_IR_NONE ? a64_binary(l, XDC_IR_ADD, 64, base, moved) : by ? a64_binary(l, XDC_IR_ADD, 64, base, xdc_ir_constant(l->graph, 64, (uint64_t)by)) : base;
        address = post ? base : moved;
        if (back && !vector && rn != 31 && (rt == rn || (count == 2 && second == rn))) return -1;
        if (load && !vector && count == 2 && rt == second) return -1;
    }
    if (width == 8 && vector) return -1;
    if (width == 16 && vector) return -1;
    const unsigned part = width == 128 ? 64 : width, parts = width / part;
    xdc_ir_id token = xdc_ir_read(l->graph, XDC_A64_MEMORY), values[2][2];
    for (unsigned i = 0; i < count; i++)
        for (unsigned k = 0; k < parts; k++) {
            const unsigned offset = (i * width + k * part) / 8;
            const xdc_ir_id at = offset ? a64_binary(l, XDC_IR_ADD, 64, address, xdc_ir_constant(l->graph, 64, offset)) : address;
            if (at == XDC_IR_NONE) return -1;
            if (load) {
                xdc_ir_id inputs[] = {token, at};
                values[i][k] = a64_make(l, XDC_IR_LOAD, part, inputs, 2, 0, i);
                if (values[i][k] == XDC_IR_NONE) return -1;
                l->graph->nodes[values[i][k]].effects = XDC_IR_EFFECT_READ;
            } else {
                values[i][k] = !vector ? a64_general(l, registers[i], part) : k ? xdc_ir_read(l->graph, XDC_A64_HIGH0 + registers[i]) : a64_vector(l, registers[i], part);
                xdc_ir_id inputs[] = {token, at, values[i][k]};
                token = values[i][k] == XDC_IR_NONE ? XDC_IR_NONE : xdc_ir_make(l->graph, XDC_IR_STORE, a64_memory_type(), inputs, 3, 0, a64_origin(l, i));
                if (token == XDC_IR_NONE) return -1;
                l->graph->nodes[token].effects = XDC_IR_EFFECT_WRITE;
            }
        }
    if (back && !xdc_ir_write(l->graph, rn == 31 ? XDC_A64_SP : rn, moved)) return -1;
    if (!load) return xdc_ir_write(l->graph, XDC_A64_MEMORY, token) ? 1 : -1;
    for (unsigned i = 0; i < count; i++) {
        if (vector ? !a64_set_vector(l, registers[i], values[i][0], part, parts == 2 ? values[i][1] : XDC_IR_NONE)
                   : !a64_set_general(l, registers[i], a64_resize(l, values[i][0], width, to, sign, i), to))
            return -1;
    }
    return 1;
}
static xdc_ir_id a64_lane(a64_lifter *l, unsigned number, unsigned i, unsigned size)
{
    xdc_ir_id half = xdc_ir_read(l->graph, (i * size >= 64 ? XDC_A64_HIGH0 : XDC_A64_V0) + number);
    return size == 64 ? half : a64_make(l, XDC_IR_EXTRACT, size, &half, 1, i * size % 64, i);
}
static bool a64_set_lanes(a64_lifter *l, unsigned number, const xdc_ir_id *lanes, unsigned count, unsigned size)
{
    xdc_ir_id half[2] = {xdc_ir_constant(l->graph, 64, 0), xdc_ir_constant(l->graph, 64, 0)};
    for (unsigned i = 0; i < count; i++) {
        xdc_ir_id parts[] = {half[i * size / 64], lanes[i]};
        if (parts[1] == XDC_IR_NONE) return false;
        half[i * size / 64] = size == 64 ? parts[1] : a64_make(l, XDC_IR_INSERT, 64, parts, 2, i * size % 64, i);
    }
    return xdc_ir_write(l->graph, XDC_A64_V0 + number, half[0]) && xdc_ir_write(l->graph, XDC_A64_HIGH0 + number, half[1]);
}
/* Vectors, lane by lane: 1, 0 for another group, -1 refused. Most lanes narrower
 * than 32 bits are left out: they make no readable C. */
static int a64_lanes(a64_lifter *l, uint32_t w)
{
    const unsigned rd = w & 31, rn = w >> 5 & 31, rm = w >> 16 & 31, total = w >> 30 & 1 ? 128 : 64, size = 8u << (w >> 22 & 3), op = w >> 11 & 31;
    const bool u = w >> 29 & 1;
    xdc_ir_id out[4] = {XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE, XDC_IR_NONE};
    if ((w & 0xbffffc00u) == 0x0e205800u) { /* CNT: population of each byte. */
        xdc_ir_id counts[16];
        for (unsigned i = 0; i < total / 8; ++i) {
            xdc_ir_id byte = a64_lane(l, rn, i, 8);
            counts[i] = a64_make(l, XDC_IR_POPCOUNT, 8, &byte, 1, 0, i);
        }
        return a64_set_lanes(l, rd, counts, total / 8, 8) ? 1 : -1;
    }
    if ((w & 0xbffffc00u) == 0x0e31b800u || (w & 0xbffffc00u) == 0x2e303800u) {
        /* ADDV B wraps at 8 bits. UADDLV H widens each byte before adding. */
        const unsigned width = u ? 16 : 8;
        xdc_ir_id sum = a64_resize(l, a64_lane(l, rn, 0, 8), 8, width, false, 0);
        for (unsigned i = 1; i < total / 8; ++i) {
            xdc_ir_id lane = a64_resize(l, a64_lane(l, rn, i, 8), 8, width, false, i);
            sum = a64_binary(l, XDC_IR_ADD, width, sum, lane);
        }
        return a64_set_vector(l, rd, sum, width, XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0x9f200400u) == 0x0e200400u && op == 3) { /* Bitwise: whole halves. */
        const unsigned which = (unsigned)u << 2 | (w >> 22 & 3);
        if (which == 3) return -1;
        for (unsigned i = 0; i < 2; i++) {
            const unsigned from = i ? XDC_A64_HIGH0 : XDC_A64_V0;
            const xdc_ir_id ones = xdc_ir_constant(l->graph, 64, UINT64_MAX);
            xdc_ir_id a = xdc_ir_read(l->graph, from + rn), b = xdc_ir_read(l->graph, from + rm);
            if (i && total == 64) out[i] = xdc_ir_constant(l->graph, 64, 0);
            else if (which == 0) out[i] = a64_binary(l, XDC_IR_AND, 64, a, b);
            else if (which == 1) out[i] = a64_binary(l, XDC_IR_AND, 64, a, a64_binary(l, XDC_IR_XOR, 64, b, ones));
            else if (which == 2) out[i] = a64_binary(l, XDC_IR_OR, 64, a, b);
            else if (which == 4) out[i] = a64_binary(l, XDC_IR_XOR, 64, a, b);
            else { /* BSL, BIT, BIF choose by a mask. */
                const xdc_ir_id c = xdc_ir_read(l->graph, from + rd);
                xdc_ir_id mask = which == 5 ? c : b, yes = which == 7 ? c : a, no = which == 5 ? b : which == 6 ? c : a;
                out[i] = a64_binary(l, XDC_IR_OR, 64, a64_binary(l, XDC_IR_AND, 64, yes, mask), a64_binary(l, XDC_IR_AND, 64, no, a64_binary(l, XDC_IR_XOR, 64, mask, ones)));
            }
        }
        return a64_set_lanes(l, rd, out, 2, 64) ? 1 : -1;
    }
    if ((w & 0x9f200400u) == 0x0e200400u && op >= 24) { /* Floating */
        const unsigned width = w >> 22 & 1 ? 64 : 32, high = w >> 23 & 1;
        if (!((op == 26 && !u) || (op == 27 && u) || (op == 31 && u) || (op == 25 && !u))) return -1;
        for (unsigned i = 0; i < total / width; i++) {
            xdc_ir_id in[3] = {a64_cast(l, a64_lane(l, rn, i, width), a64_float(width)), a64_cast(l, a64_lane(l, rm, i, width), a64_float(width)), XDC_IR_NONE};
            if (op == 25) {
                in[2] = a64_cast(l, a64_lane(l, rd, i, width), a64_float(width));
                if (high) in[0] = a64_negated(l, in[0], width);
            }
            out[i] = a64_cast(l, a64_fp(l, op == 25 ? XDC_IR_FP_FUSED : op == 27 ? XDC_IR_FP_MUL : op == 31 ? XDC_IR_FP_DIV : high ? XDC_IR_FP_SUB : XDC_IR_FP_ADD, a64_float(width), in, op == 25 ? 3 : 2, 0), a64_type(width));
        }
        return a64_set_lanes(l, rd, out, total / width, width) ? 1 : -1;
    }
    if ((w & 0x9f200400u) == 0x0e200400u) { /* Integer, three registers */
        if (size < 32 || (size == 64 && total == 64)) return -1;
        const unsigned count = total / size;
        for (unsigned i = 0; i < count; i++) {
            xdc_ir_id a, b;
            if (op == 23 && !u) {
                const unsigned from = i < count / 2 ? rn : rm, at = i % (count / 2) * 2;
                out[i] = a64_binary(l, XDC_IR_ADD, size, a64_lane(l, from, at, size), a64_lane(l, from, at + 1, size));
                continue;
            }
            a = a64_lane(l, rn, i, size);
            b = a64_lane(l, rm, i, size);
            if (op == 16) out[i] = a64_binary(l, u ? XDC_IR_SUB : XDC_IR_ADD, size, a, b);
            else if (op == 19 && !u) out[i] = a64_binary(l, XDC_IR_MUL, size, a, b);
            else if (op == 18) out[i] = a64_binary(l, u ? XDC_IR_SUB : XDC_IR_ADD, size, a64_lane(l, rd, i, size), a64_binary(l, XDC_IR_MUL, size, a, b));
            else if (op == 12 || op == 13) {
                xdc_ir_id in[] = {a64_binary(l, u ? XDC_IR_ULT : XDC_IR_SLT, 1, op == 12 ? b : a, op == 12 ? a : b), a, b};
                out[i] = a64_make(l, XDC_IR_SELECT, size, in, 3, 0, i);
            } else if (op == 6 || op == 7 || (op == 17 && u)) {
                xdc_ir_id in[] = {op == 17 ? a64_binary(l, XDC_IR_EQ, 1, a, b) : a64_binary(l, op == 6 ? (u ? XDC_IR_ULT : XDC_IR_SLT) : u ? XDC_IR_ULE : XDC_IR_SLE, 1, b, a),
                                  xdc_ir_constant(l->graph, size, xdc_pc_width_mask(size)), xdc_ir_constant(l->graph, size, 0)};
                out[i] = a64_make(l, XDC_IR_SELECT, size, in, 3, 0, i);
            } else return -1;
        }
        return a64_set_lanes(l, rd, out, count, size) ? 1 : -1;
    }
    if ((w & 0x9f3e0c00u) == 0x0e300800u) { /* Across the lanes */
        const unsigned which = w >> 12 & 31;
        if (size != 32 || total != 128 || (which != 27 && which != 10 && which != 26) || (which == 27 && u)) return -1;
        xdc_ir_id value = a64_lane(l, rn, 0, 32);
        for (unsigned i = 1; i < 4; i++) {
            xdc_ir_id lane = a64_lane(l, rn, i, 32);
            if (which == 27) value = a64_binary(l, XDC_IR_ADD, 32, value, lane);
            else {
                xdc_ir_id in[] = {a64_binary(l, u ? XDC_IR_ULT : XDC_IR_SLT, 1, which == 10 ? value : lane, which == 10 ? lane : value), lane, value};
                value = a64_make(l, XDC_IR_SELECT, 32, in, 3, 0, i);
            }
        }
        return a64_set_vector(l, rd, value, 32, XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0xfffffc00u) == 0x5ef1b800u) /* ADDP of a pair */
        return a64_set_vector(l, rd, a64_binary(l, XDC_IR_ADD, 64, a64_lane(l, rn, 0, 64), a64_lane(l, rn, 1, 64)), 64, XDC_IR_NONE) ? 1 : -1;
    if ((w & 0x9f800400u) == 0x0f000400u && w >> 19 & 15) { /* Shifts by a constant */
        const unsigned code = w >> 16 & 127, lane = code >> 6 ? 64 : 32, right = lane * 2 - code, left = code - lane;
        if (op == 20 && lane == 32 && code >= 32) { /* SXTL, UXTL and their shifts, of two words. */
            for (unsigned i = 0; i < 2; i++) {
                const xdc_ir_id half = a64_lane(l, rn, i + (total == 128 ? 2 : 0), 32);
                out[i] = a64_shift(l, XDC_IR_SHL, 64, a64_resize(l, half, 32, 64, !u, i), left);
            }
            return a64_set_lanes(l, rd, out, 2, 64) ? 1 : -1;
        }
        if (code < 32 || (lane == 64 && total == 64) || (op == 10 && u) || (op != 0 && op != 2 && op != 10)) return -1;
        for (unsigned i = 0; i < total / lane; i++) {
            xdc_ir_id a = a64_lane(l, rn, i, lane);
            if (op == 10) out[i] = a64_shift(l, XDC_IR_SHL, lane, a, left);
            else out[i] = u && right == lane ? xdc_ir_constant(l->graph, lane, 0) : a64_shift(l, u ? XDC_IR_LSHR : XDC_IR_ASHR, lane, a, right == lane ? lane - 1 : right);
            if (op == 2) out[i] = a64_binary(l, XDC_IR_ADD, lane, out[i], a64_lane(l, rd, i, lane));
        }
        return a64_set_lanes(l, rd, out, total / lane, lane) ? 1 : -1;
    }
    if ((w & 0x9f000400u) == 0x0f000000u) { /* By an element */
        const unsigned which = w >> 12 & 15, high = w >> 11 & 1, low = w >> 21 & 1;
        const bool real = !u && (which == 9 || which == 1 || which == 5);
        const unsigned width = real ? (w >> 22 & 1 ? 64 : 32) : size;
        if ((!real && !(which == 8 && !u) && !(u && (which == 0 || which == 4))) || (real && !(w >> 23 & 1)) || (!real && width != 32)) return -1;
        const xdc_ir_id element = a64_lane(l, rm, width == 64 ? high : high << 1 | low, width);
        for (unsigned i = 0; i < total / width; i++) {
            xdc_ir_id a = a64_lane(l, rn, i, width);
            if (real) {
                xdc_ir_id in[3] = {a64_cast(l, a, a64_float(width)), a64_cast(l, element, a64_float(width)), XDC_IR_NONE};
                if (which != 9) in[2] = a64_cast(l, a64_lane(l, rd, i, width), a64_float(width));
                if (which == 5) in[0] = a64_negated(l, in[0], width);
                out[i] = a64_cast(l, a64_fp(l, which == 9 ? XDC_IR_FP_MUL : XDC_IR_FP_FUSED, a64_float(width), in, which == 9 ? 2 : 3, 0), a64_type(width));
            } else {
                out[i] = a64_binary(l, XDC_IR_MUL, 32, a, element);
                if (which != 8) out[i] = a64_binary(l, which ? XDC_IR_SUB : XDC_IR_ADD, 32, a64_lane(l, rd, i, 32), out[i]);
            }
        }
        return a64_set_lanes(l, rd, out, total / width, width) ? 1 : -1;
    }
    if ((w & 0xffe0fc00u) == 0x4e001c00u || (w & 0xffe08400u) == 0x6e000400u) { /* INS */
        const unsigned width = (rm & 7) == 4 ? 32 : (rm & 15) == 8 ? 64 : 0, at = width == 32 ? rm >> 3 : rm >> 4;
        if (!width) return -1;
        for (unsigned i = 0; i < 128 / width; i++)
            out[i] = i != at ? a64_lane(l, rd, i, width) : w >> 29 & 1 ? a64_lane(l, rn, (w >> 11 & 15) / (width / 8), width) : a64_general(l, rn, width);
        return a64_set_lanes(l, rd, out, 128 / width, width) ? 1 : -1;
    }
    if ((w & 0xbfe0fc00u) == 0x0e000400u || (w & 0xffe0fc00u) == 0x5e000400u) { /* DUP of an element */
        const unsigned width = (rm & 7) == 4 ? 32 : (rm & 15) == 8 ? 64 : 0, at = width == 32 ? rm >> 3 : rm >> 4;
        if (!width) return -1;
        const xdc_ir_id value = a64_lane(l, rn, at, width);
        if (w >> 28 & 1) return a64_set_vector(l, rd, value, width, XDC_IR_NONE) ? 1 : -1;
        for (unsigned i = 0; i < total / width; i++) out[i] = value;
        return a64_set_lanes(l, rd, out, total / width, width) ? 1 : -1;
    }
    if ((w & 0xbfe0fc00u) == 0x0e003c00u) { /* UMOV */
        const unsigned width = (rm & 7) == 4 ? 32 : (rm & 15) == 8 ? 64 : 0;
        if (!width || (width == 64) != (total == 128)) return -1;
        return a64_set_general(l, rd, a64_lane(l, rn, width == 32 ? rm >> 3 : rm >> 4, width), width) ? 1 : -1;
    }
    if ((w & 0xbffffc00u) == 0x0ea00800u) { /* REV64: swap words within each doubleword. */
        for (unsigned i = 0; i < total / 32; ++i) out[i] = a64_lane(l, rn, i ^ 1, 32);
        return a64_set_lanes(l, rd, out, total / 32, 32) ? 1 : -1;
    }
    if ((w & 0xbfe0bc00u) == 0x0e802800u) { /* TRN1/TRN2 of 32-bit elements. */
        const unsigned parity = w >> 14 & 1;
        for (unsigned i = 0; i < total / 32; ++i)
            out[i] = a64_lane(l, i & 1 ? rm : rn, (i & ~1u) + parity, 32);
        return a64_set_lanes(l, rd, out, total / 32, 32) ? 1 : -1;
    }
    if ((w & 0xffe08400u) == 0x6e000000u) { /* EXT */
        const unsigned at = w >> 11 & 15;
        if (at & 3) return -1;
        for (unsigned i = 0; i < 4; i++) out[i] = a64_lane(l, i + at / 4 < 4 ? rn : rm, (i + at / 4) % 4, 32);
        return a64_set_lanes(l, rd, out, 4, 32) ? 1 : -1;
    }
    return 0;
}
/* Floating point: 1, 0 for another group, -1 for an instruction refused. */
static int a64_floating(a64_lifter *l, uint32_t w)
{
    const unsigned rd = w & 31, rn = w >> 5 & 31, rm = w >> 16 & 31, ra = w >> 10 & 31, whole = w >> 31 ? 64 : 32;
    unsigned bits = w >> 22 & 1 ? 64 : 32;
    xdc_ir_id a, b, value;
    if ((w & 0x9ff80c00u) == 0x0f000400u) { /* Modified immediate. */
        const unsigned mode = w >> 12 & 15, op = w >> 29 & 1;
        const uint64_t byte = (w >> 16 & 7) << 5 | (w >> 5 & 31);
        uint64_t pattern;
        if (!op && (mode & 9) == 1) { /* ORR immediate: read the old destination. */
            const unsigned count = w >> 30 & 1 ? 4 : 2;
            xdc_ir_id lanes[4];
            value = xdc_ir_constant(l->graph, 32, byte << (8 * (mode >> 1)));
            for (unsigned i = 0; i < count; ++i) lanes[i] = a64_binary(l, XDC_IR_OR, 32, a64_lane(l, rd, i, 32), value);
            return a64_set_lanes(l, rd, lanes, count, 32) ? 1 : -1;
        }
        if ((mode & 9) == 0 || (mode & 13) == 8 || mode == 10) {
            pattern = byte << 8 * (mode >> 1 & 3);
            if (mode & 8) pattern = (pattern & 0xffff) | (pattern & 0xffff) << 16;
            pattern |= pattern << 32;
            if (op) pattern = ~pattern;
        } else if (mode == 14 && !op) pattern = byte * UINT64_C(0x0101010101010101);
        else if (mode == 14) {
            pattern = 0;
            for (unsigned i = 0; i < 8; i++)
                if (byte >> i & 1) pattern |= UINT64_C(255) << 8 * i;
        } else return -1;
        value = xdc_ir_constant(l->graph, 64, pattern);
        return a64_set_vector(l, rd, value, 64, w >> 30 & 1 ? value : XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0xbfe0fc00u) == 0x0ea01c00u && rn == rm) /* MOV of a vector register. */
        return a64_set_vector(l, rd, xdc_ir_read(l->graph, XDC_A64_V0 + rn), 64, w >> 30 & 1 ? xdc_ir_read(l->graph, XDC_A64_HIGH0 + rn) : XDC_IR_NONE) ? 1 : -1;
    if ((w & 0xbfe0fc00u) == 0x0e000c00u) { /* DUP from a general register. */
        const unsigned lane = rm & 1 ? 8 : rm & 2 ? 16 : rm & 4 ? 32 : 64;
        if (rm & 1 || rm & 2 || !(rm & 15) != !(rm & 7)) return -1;
        value = a64_general(l, rn, lane);
        if (lane == 32) {
            value = a64_resize(l, value, 32, 64, false, 0);
            value = a64_binary(l, XDC_IR_OR, 64, value, a64_shift(l, XDC_IR_SHL, 64, value, 32));
        }
        return a64_set_vector(l, rd, value, 64, w >> 30 & 1 ? value : XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0xdfbffc00u) == 0x5e21d800u) { /* SCVTF, UCVTF within the register file. */
        value = a64_vector(l, rn, bits);
        if (w >> 29 & 1) {
            if (bits == 32) value = a64_resize(l, value, 32, 64, false, 0);
            xdc_ir_type type = a64_type(64);
            type.is_signed = bits == 32;
            value = xdc_ir_make(l->graph, XDC_IR_COPY, type, &value, 1, 0, a64_origin(l, 1));
            value = a64_fp(l, bits == 32 ? XDC_IR_FP_I_TO_F : XDC_IR_FP_U_TO_F, a64_float(bits), &value, 1, 0);
        } else {
            xdc_ir_type type = a64_type(bits);
            type.is_signed = true;
            value = xdc_ir_make(l->graph, XDC_IR_COPY, type, &value, 1, 0, a64_origin(l, 1));
            value = a64_fp(l, XDC_IR_FP_I_TO_F, a64_float(bits), &value, 1, 0);
        }
        return a64_set_vector(l, rd, value, bits, XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0xff800000u) == 0x1f000000u) { /* Fused */
        const bool minus = w >> 15 & 1, negated = w >> 21 & 1;
        xdc_ir_id in[3] = {a64_real(l, rn, bits), a64_real(l, rm, bits), a64_real(l, ra, bits)};
        if (minus != negated) in[0] = a64_negated(l, in[0], bits);
        if (negated) in[2] = a64_negated(l, in[2], bits);
        return a64_set_vector(l, rd, a64_fp(l, XDC_IR_FP_FUSED, a64_float(bits), in, 3, 0), bits, XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0x7f000000u) != 0x1e000000u) return 0;
    if (w >> 23 & 1) return -1;
    if (!(w >> 21 & 1)) { /* SCVTF, UCVTF of a fixed-point number: scaling by a power of two is exact. */
        const unsigned op = w >> 16 & 31, fraction = 64 - (w >> 10 & 63);
        if ((op != 2 && op != 3) || (op == 3 && whole == 64)) return -1;
        value = a64_resize(l, a64_general(l, rn, whole), whole, 64, op == 2, 0);
        xdc_ir_type type = a64_type(64);
        type.is_signed = true;
        value = xdc_ir_make(l->graph, XDC_IR_COPY, type, &value, 1, 0, a64_origin(l, 1));
        value = a64_fp(l, XDC_IR_FP_I_TO_F, a64_float(bits), &value, 1, 0);
        b = xdc_ir_constant(l->graph, bits, bits == 64 ? (uint64_t)(1023 - fraction) << 52 : (uint64_t)(127 - fraction) << 23);
        value = a64_fp(l, XDC_IR_FP_MUL, a64_float(bits), (xdc_ir_id[]){value, a64_cast(l, b, a64_float(bits))}, 2, 0);
        return a64_set_vector(l, rd, value, bits, XDC_IR_NONE) ? 1 : -1;
    }
    if (!(w >> 10 & 63)) { /* Between the register files. */
        const unsigned op = w >> 16 & 7, mode = w >> 19 & 3;
        if (mode == 0 && (op == 6 || op == 7)) {
            if (whole != bits) return -1;
            return (op == 6 ? a64_set_general(l, rd, a64_vector(l, rn, bits), bits) : a64_set_vector(l, rd, a64_general(l, rn, bits), bits, XDC_IR_NONE)) ? 1 : -1;
        }
        if (mode == 0 && (op == 2 || op == 3)) {
            value = a64_general(l, rn, whole);
            xdc_ir_type type = a64_type(whole);
            type.is_signed = true;
            if (op == 3) {
                if (whole == 32) value = a64_resize(l, value, 32, 64, false, 0);
                type = a64_type(64);
                type.is_signed = whole == 32;
            }
            value = xdc_ir_make(l->graph, XDC_IR_COPY, type, &value, 1, 0, a64_origin(l, 1));
            value = a64_fp(l, op == 3 && whole == 64 ? XDC_IR_FP_U_TO_F : XDC_IR_FP_I_TO_F, a64_float(bits), &value, 1, 0);
            return a64_set_vector(l, rd, value, bits, XDC_IR_NONE) ? 1 : -1;
        }
        if (mode == 3 && op == 1) { /* FCVTZU: truncate, then saturate to the unsigned range. */
            value = a64_real(l, rn, bits);
            value = a64_fp(l, XDC_IR_FP_F_TO_I, a64_type(whole), &value, 1, 2);
            return a64_set_general(l, rd, value, whole) ? 1 : -1;
        }
        if (mode == 3 && op == 0) { /* FCVTZS: C's conversion, which leaves the rest undefined. */
            xdc_ir_type type = a64_type(whole);
            type.is_signed = true;
            if (!l->input->c_division) return -1;
            value = a64_real(l, rn, bits);
            value = a64_fp(l, XDC_IR_FP_F_TO_I, type, &value, 1, 1);
            return a64_set_general(l, rd, value, whole) ? 1 : -1;
        }
        return -1;
    }
    a = a64_real(l, rn, bits);
    if ((w & 0xfc07u) == 0x2000u) { /* FCMP, FCMPE */
        if (w >> 3 & 1 && rm) return -1;
        b = w >> 3 & 1 ? a64_cast(l, xdc_ir_constant(l->graph, bits, 0), a64_float(bits)) : a64_real(l, rm, bits);
        value = a64_fp(l, XDC_IR_FP_COMPARE, a64_type(8), (xdc_ir_id[]){a, b}, 2, !(w >> 4 & 1));
        if (value == XDC_IR_NONE) return -1;
        /* COMISD's bits: less or unordered, unordered, equal or unordered. */
        xdc_ir_id less = a64_make(l, XDC_IR_EXTRACT, 1, &value, 1, 0, 0), none = a64_make(l, XDC_IR_EXTRACT, 1, &value, 1, 1, 0), equal = a64_make(l, XDC_IR_EXTRACT, 1, &value, 1, 2, 0);
        xdc_ir_id ordered = a64_not(l, none);
        return xdc_ir_write(l->graph, XDC_A64_N, a64_binary(l, XDC_IR_AND, 1, less, ordered)) && xdc_ir_write(l->graph, XDC_A64_Z, a64_binary(l, XDC_IR_AND, 1, equal, ordered)) &&
                       xdc_ir_write(l->graph, XDC_A64_C, a64_binary(l, XDC_IR_OR, 1, a64_not(l, less), none)) && xdc_ir_write(l->graph, XDC_A64_V, none)
                   ? 1
                   : -1;
    }
    if ((w & 0x1fe0u) == 0x1000u) { /* FMOV of a constant */
        const uint64_t v = w >> 13 & 255;
        uint64_t raw = bits == 64 ? (v >> 7) << 63 | (v >> 6 & 1 ? UINT64_C(0x3fc0) : UINT64_C(0x4000)) << 48 | (v & 63) << 48
                                  : (v >> 7) << 31 | (v >> 6 & 1 ? UINT64_C(0x3e00) : UINT64_C(0x4000)) << 16 | (v & 63) << 19;
        return a64_set_vector(l, rd, xdc_ir_constant(l->graph, bits, raw), bits, XDC_IR_NONE) ? 1 : -1;
    }
    if ((w & 0x7c00u) == 0x4000u) { /* One source */
        const unsigned op = w >> 15 & 63;
        if (op == 0) return a64_set_vector(l, rd, a64_vector(l, rn, bits), bits, XDC_IR_NONE) ? 1 : -1;
        if (op == 1) return a64_set_vector(l, rd, a64_binary(l, XDC_IR_AND, bits, a64_vector(l, rn, bits), xdc_ir_constant(l->graph, bits, xdc_pc_width_mask(bits - 1))), bits, XDC_IR_NONE) ? 1 : -1;
        if (op == 2) return a64_set_vector(l, rd, a64_binary(l, XDC_IR_XOR, bits, a64_vector(l, rn, bits), xdc_ir_constant(l->graph, bits, UINT64_C(1) << (bits - 1))), bits, XDC_IR_NONE) ? 1 : -1;
        if (whole == 32 && (op == 3 || op == 10)) { /* FSQRT, FRINTM */
            value = a64_fp(l, op == 3 ? XDC_IR_FP_SQRT : XDC_IR_FP_FLOOR, a64_float(bits), &a, 1, 0);
            return a64_set_vector(l, rd, value, bits, XDC_IR_NONE) ? 1 : -1;
        }
        if ((op == 4 && bits == 64) || (op == 5 && bits == 32)) return a64_set_vector(l, rd, a64_fp(l, XDC_IR_FP_F_TO_F, a64_float(96 - bits), &a, 1, 0), 96 - bits, XDC_IR_NONE) ? 1 : -1;
        return -1;
    }
    b = a64_real(l, rm, bits);
    if ((w >> 10 & 3) == 2) { /* Two sources */
        const unsigned op = w >> 12 & 15;
        if (op > 3 && op != 8) return -1;
        value = a64_fp(l, op == 1 ? XDC_IR_FP_DIV : op == 2 ? XDC_IR_FP_ADD : op == 3 ? XDC_IR_FP_SUB : XDC_IR_FP_MUL, a64_float(bits), (xdc_ir_id[]){a, b}, 2, 0);
        if (op == 8 && value != XDC_IR_NONE) value = a64_negated(l, value, bits);
        return a64_set_vector(l, rd, value, bits, XDC_IR_NONE) ? 1 : -1;
    }
    if ((w >> 10 & 3) == 3) { /* FCSEL */
        xdc_ir_id in[3] = {a64_condition(l, w >> 12 & 15), a64_vector(l, rn, bits), a64_vector(l, rm, bits)};
        return in[0] != XDC_IR_NONE && a64_set_vector(l, rd, a64_make(l, XDC_IR_SELECT, bits, in, 3, 0, 0), bits, XDC_IR_NONE) ? 1 : -1;
    }
    return -1;
}
/* The test for one case, in a block of its own after the first. */
static bool a64_case(a64_lifter *l, a64_switch *s, unsigned k)
{
    const uint32_t yes = a64_target(l, s->table.targets[k]), no = k + 1 < s->table.count ? s->helpers[k + 1] : a64_target(l, s->table.fallback);
    return yes != XDC_IR_NONE && no != XDC_IR_NONE && s->selector != XDC_IR_NONE &&
           xdc_ir_branch(l->graph, a64_binary(l, XDC_IR_EQ, 1, s->selector, xdc_ir_constant(l->graph, 64, k)), yes, no);
}
typedef struct a64_update {
    unsigned count, width, base, old, src, tmp, status;
    bool add, immediate;
} a64_update;
static uint32_t a64_code_word(const a64_lifter *l, size_t i)
{
    const uint8_t *c = l->input->code + i * 4;
    return c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
}
/* LDADDAL / SWPAL or an entire LDAXR [ADD] STLXR CBNZ retry.
 * No side entry and no changing input on a failed iteration. */
static bool a64_update_at(const a64_lifter *l, size_t i, a64_update *u)
{
    const uint32_t w = a64_code_word(l, i);
    *u = (a64_update){1, w >> 30 == 3 ? 64 : 32, w >> 5 & 31, w & 31, w >> 16 & 31, 31, 31, false, false};
    if (u->base == 31 || u->old == 31) return false;
    if ((w & 0xbfe07c00u) == 0xb8e00000u) {
        u->add = !(w & 0x8000);
        return true;
    }
    if ((w & 0xbffffc00u) != 0x885ffc00u || u->old == u->base || i + 2 >= l->words) return false;
    const uint32_t next = a64_code_word(l, i + 1);
    const bool wide = u->width == 64;
    u->immediate = (next & 0xffc00000u) == (wide ? 0x91000000u : 0x11000000u);
    u->add = u->immediate || (next & 0xffe0fc00u) == (wide ? 0x8b000000u : 0x0b000000u);
    u->count = u->add ? 4 : 3;
    if (i + u->count > l->words) return false;
    for (unsigned j = 1; j < u->count; j++)
        if (l->map[i + j] == XDC_IR_NONE || l->targeted[i + j]) return false;
    const uint32_t store = a64_code_word(l, i + u->count - 2);
    const uint32_t retry = a64_code_word(l, i + u->count - 1);
    u->status = store >> 16 & 31;
    if ((store & 0xffe0ffe0u) != ((wide ? 0xc800fc00u : 0x8800fc00u) | (u->base << 5)) ||
        retry != ((u->add ? 0x35ffffa0u : 0x35ffffc0u) | u->status) ||
        u->status == 31 || u->status == u->base || u->status == (store & 31)) return false;
    u->src = store & 31;
    if (u->add) {
        u->tmp = next & 31;
        if (u->tmp == 31 || u->tmp == u->base || u->tmp != u->src) return false;
        const unsigned lhs = next >> 5 & 31, rhs = next >> 16 & 31;
        if (lhs != u->old && (u->immediate || rhs != u->old)) return false;
        u->src = u->immediate ? (next >> 10 & 4095) : lhs == u->old ? rhs : lhs;
    }
    return u->immediate || u->src == 31 || (u->src != u->old && u->src != u->tmp && u->src != u->status);
}
static bool a64_apply_update(a64_lifter *l, const a64_update *u)
{
    const unsigned id = (u->add ? XDC_INTRINSIC_ADD32 : XDC_INTRINSIC_SWAP32) + (u->width == 64);
    xdc_ir_id address = a64_general(l, u->base, 64);
    xdc_ir_id value = u->immediate ? xdc_ir_constant(l->graph, u->width, u->src) : a64_general(l, u->src, u->width);
    xdc_ir_id old = xdc_ordered_update(l->graph, XDC_A64_MEMORY, id, u->width, address, value, a64_origin(l, 0));
    l->sequence++;
    if (!a64_set_general(l, u->old, old, u->width)) return false;
    if (u->tmp != 31 && !a64_set_general(l, u->tmp, a64_binary(l, XDC_IR_ADD, u->width, old, value), u->width)) return false;
    return u->status == 31 || a64_set_general(l, u->status, xdc_ir_constant(l->graph, 32, 0), 32);
}
static bool a64_instruction(a64_lifter *l)
{
    const cdisasm_arm_instruction *d = l->instruction;
    const cdisasm_arm_operand *p = d->operand;
    unsigned name = d->name_id, width = d->operand_count ? a64_width(p[0].reg) : 0;
    if (d->instruction_flags & (CDISASM_ARM_INSTRUCTION_FLAG_ILLEGAL | CDISASM_ARM_INSTRUCTION_FLAG_UNPREDICTABLE)) return false;
    if (name == CDISASM_ARM_NAME_NOP) return d->operand_count == 0;
    {
        const uint8_t *c = l->input->code + (size_t)(d->address - l->input->address);
        const uint32_t word = c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
        for (size_t i = 0; i < l->switch_count; i++)
            if (l->switches[i].table.compare == d->address) {
                const unsigned bits = word >> 31 ? 64 : 32;
                if (!xdc_ir_write(l->graph, XDC_A64_SELECTOR, a64_resize(l, a64_general(l, word >> 5 & 31, bits), bits, 64, false, 0))) return false;
                break;
            }
        int done = a64_encoded(l, word);
        if (!done) done = a64_transfer(l, word);
        if (!done) done = a64_floating(l, word);
        if (!done) done = a64_lanes(l, word);
        if (done) return done > 0;
        if (xdc_a64_jump_name(d->name_id)) {
            for (size_t i = 0; i < l->switch_count; i++)
                if (l->switches[i].address == d->address) {
                    l->switches[i].selector = xdc_ir_read(l->graph, XDC_A64_SELECTOR);
                    return a64_case(l, l->switches + i, 0);
                }
            if (a64_direct_site(l, d->address)) return a64_call(l, *a64_direct_site(l, d->address), true);
            return a64_indirect_contract(l, d->address) && a64_call_to(l, 0, true, xdc_ir_read(l->graph, word >> 5 & 31));
        }
        if (l->input->c_division && (word & 0xfffff01fu) == 0xd503201fu) return true; /* Hints: BTI, PACIASP, AUTIASP. */
    }
    /* A trap: the compiler's test for a zero divisor, undefined in C. */
    if (name == CDISASM_ARM_NAME_BRK && l->input->c_division) return xdc_ir_noreturn(l->graph);
    if (xdc_a64_return_name(name)) {
        if (name == CDISASM_ARM_NAME_RET && (d->operand_count != 1 || p[0].reg != CDISASM_ARM_REG_X30)) return false;
        xdc_ir_id value = a64_result(l);
        if (l->input->return_type.bits && value == XDC_IR_NONE) return false;
        return xdc_ir_return(l->graph, value);
    }
    if (name == CDISASM_ARM_NAME_BL) {
        if (d->operand_count != 1 || p[0].type != CDISASM_OPERAND_IMMEDIATE) return false;
        const int cookie = l->input->image ? xdc_arm64_cookie(l->input->image, d->branch_target) : 0;
        if (cookie) {
            /* What it keeps in the slot it adds, only the other one reads. */
            const xdc_ir_id link = xdc_ir_read(l->graph, 30);
            for (unsigned reg = 16; reg < 18; reg++)
                if (!xdc_ir_write(l->graph, reg, a64_make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, reg))) return false;
            for (unsigned flag = XDC_A64_N; flag <= XDC_A64_V; flag++)
                if (!xdc_ir_write(l->graph, flag, a64_make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0))) return false;
            return xdc_ir_write(l->graph, 30, a64_make(l, XDC_IR_UNDEFINED, 64, &link, 1, 0, 30)) &&
                   xdc_ir_write(l->graph, XDC_A64_SP, a64_binary(l, XDC_IR_ADD, 64, xdc_ir_read(l->graph, XDC_A64_SP), xdc_ir_constant(l->graph, 64, (uint64_t)(int64_t)cookie)));
        }
        return a64_call(l, d->branch_target, false);
    }
    if (xdc_a64_call_name(name)) {
        /* A call through a register. Its prototype has to be supplied for the
         * site -- an indirect target has no declaration to read and no other
         * site to merge with -- and without one this refuses rather than
         * printing a call that passes nothing. */
        if (!d->operand_count || p[0].type != CDISASM_OPERAND_REGISTER || a64_width(p[0].reg) != 64) return false;
        if (a64_direct_site(l, d->address)) return a64_call(l, *a64_direct_site(l, d->address), false);
        if (!a64_indirect_contract(l, d->address)) return false;
        xdc_ir_id value = a64_read_register(l, p[0].reg, 0);
        if (value == XDC_IR_NONE) return false;
        return a64_call_to(l, 0, false, value);
    }
    if (name == CDISASM_ARM_NAME_B) {
        uint32_t target = a64_target(l, d->branch_target);
        if (d->condition >= CDISASM_ARM_CONDITION_AL) {
            if (target == XDC_IR_NONE) return a64_call(l, d->branch_target, true);
            return xdc_ir_jump(l->graph, target);
        }
        uint32_t next = a64_target(l, d->address + 4);
        return target != XDC_IR_NONE && next != XDC_IR_NONE && xdc_ir_branch(l->graph, a64_condition(l, d->condition), target, next);
    }
    if (name == CDISASM_ARM_NAME_ADRP || name == CDISASM_ARM_NAME_ADR) {
        /* A PC-relative address. The program counter is a constant here and
         * the decoder has already added it, ADRP's page alignment included,
         * so the instruction states exactly one address: nearly every
         * reference to a global on this architecture begins with one. */
        if (d->operand_count != 2 || p[1].type != CDISASM_OPERAND_IMMEDIATE || a64_width(p[0].reg) != 64) return false;
        return a64_write_register(l, p[0].reg, xdc_ir_constant(l->graph, 64, p[1].imm), 64);
    }
    if (name == CDISASM_ARM_NAME_CBZ || name == CDISASM_ARM_NAME_CBNZ) {
        if (d->operand_count != 2 || !width) return false;
        xdc_ir_id value = a64_operand(l, p, width, 0);
        xdc_ir_id condition = a64_binary(l, name == CDISASM_ARM_NAME_CBZ ? XDC_IR_EQ : XDC_IR_NE, 1, value, xdc_ir_constant(l->graph, width, 0));
        uint32_t target = a64_target(l, d->branch_target), next = a64_target(l, d->address + 4);
        return target != XDC_IR_NONE && next != XDC_IR_NONE && xdc_ir_branch(l->graph, condition, target, next);
    }
    if (name == CDISASM_ARM_NAME_CSET || name == CDISASM_ARM_NAME_CSETM || name == CDISASM_ARM_NAME_CSEL) {
        /* A condition as a value. CSET gives one, CSETM all ones -- the mask
         * form a comparison result takes when it is about to be ANDed -- and
         * CSEL chooses between two registers. An unconditional form would not
         * be a choice at all, so it is refused rather than folded. */
        /* The condition is the last operand, as it is for CCMP: on this
         * architecture the instruction's own predicate field is always AL. */
        unsigned operands = name == CDISASM_ARM_NAME_CSEL ? 4u : 2u;
        if (!width || d->operand_count != operands) return false;
        const cdisasm_arm_operand *selector = p + operands - 1;
        if (selector->type != CDISASM_OPERAND_IMMEDIATE || selector->imm >= 14) return false;
        xdc_ir_id condition = a64_condition(l, (unsigned)selector->imm);
        xdc_ir_id taken, untaken;
        if (name == CDISASM_ARM_NAME_CSEL) {
            taken = a64_operand(l, p + 1, width, 1);
            untaken = a64_operand(l, p + 2, width, 2);
        } else {
            taken = xdc_ir_constant(l->graph, width, name == CDISASM_ARM_NAME_CSETM ? xdc_pc_width_mask(width) : 1);
            untaken = xdc_ir_constant(l->graph, width, 0);
        }
        if (condition == XDC_IR_NONE || taken == XDC_IR_NONE || untaken == XDC_IR_NONE) return false;
        xdc_ir_id inputs[3] = {condition, taken, untaken};
        xdc_ir_id value = a64_make(l, XDC_IR_SELECT, width, inputs, 3, 0, 0);
        return value != XDC_IR_NONE && a64_write_register(l, p[0].reg, value, width);
    }
    if (name == CDISASM_ARM_NAME_TBZ || name == CDISASM_ARM_NAME_TBNZ) {
        /* Branch on one bit of a register, which is the bit itself as a
         * condition -- no flag is defined or read. */
        if (d->operand_count < 2 || !width || p[1].type != CDISASM_OPERAND_IMMEDIATE || p[1].imm >= width) return false;
        xdc_ir_id value = a64_operand(l, p, width, 0);
        if (value == XDC_IR_NONE) return false;
        /* The selected bit against zero, as CBZ states its own test, rather
         * than a one-bit extract: the condition then reads as a comparison
         * instead of mixing a boolean into an integer expression. */
        xdc_ir_id bit = p[1].imm ? a64_binary(l, XDC_IR_LSHR, width, value, xdc_ir_constant(l->graph, width, p[1].imm)) : value;
        bit = a64_binary(l, XDC_IR_AND, width, bit, xdc_ir_constant(l->graph, width, 1));
        xdc_ir_id condition = a64_binary(l, name == CDISASM_ARM_NAME_TBZ ? XDC_IR_EQ : XDC_IR_NE, 1, bit, xdc_ir_constant(l->graph, width, 0));
        uint32_t target = a64_target(l, d->branch_target), next = a64_target(l, d->address + 4);
        return condition != XDC_IR_NONE && target != XDC_IR_NONE && next != XDC_IR_NONE && xdc_ir_branch(l->graph, condition, target, next);
    }
    if (name == CDISASM_ARM_NAME_MOV || name == CDISASM_ARM_NAME_MOVZ || name == CDISASM_ARM_NAME_MOVN || name == CDISASM_ARM_NAME_MOVK) {
        if (d->operand_count != 2 || !width) return false;
        xdc_ir_id value = a64_operand(l, p + 1, width, 1);
        if (name == CDISASM_ARM_NAME_MOVN) value = a64_binary(l, XDC_IR_XOR, width, value, xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)));
        if (name == CDISASM_ARM_NAME_MOVK) {
            unsigned shift = p[1].shift_amount;
            if (p[1].type != CDISASM_OPERAND_IMMEDIATE || shift >= width || shift % 16) return false;
            xdc_ir_id previous = a64_read_register(l, p[0].reg, 0);
            previous = a64_binary(l, XDC_IR_AND, width, previous, xdc_ir_constant(l->graph, width, ~(UINT64_C(0xffff) << shift)));
            value = a64_binary(l, XDC_IR_OR, width, previous, value);
        }
        return a64_write_register(l, p[0].reg, value, width);
    }
    /* The bitwise group, including the three forms that invert their second
     * operand. A flag-setting one defines N and Z from the result and
     * architecturally *clears* C and V -- a logical operation has neither a
     * carry nor a signed overflow, so stating them as zero is what the
     * instruction does, not an approximation. */
    bool invert = name == CDISASM_ARM_NAME_ORN || name == CDISASM_ARM_NAME_EON || name == CDISASM_ARM_NAME_BIC || name == CDISASM_ARM_NAME_BICS;
    bool conjunction = name == CDISASM_ARM_NAME_AND || name == CDISASM_ARM_NAME_ANDS || name == CDISASM_ARM_NAME_BIC || name == CDISASM_ARM_NAME_BICS;
    bool disjunction = name == CDISASM_ARM_NAME_ORR || name == CDISASM_ARM_NAME_ORN;
    bool exclusive = name == CDISASM_ARM_NAME_EOR || name == CDISASM_ARM_NAME_EON;
    if ((conjunction || disjunction || exclusive) && width) {
        if (d->operand_count != 3) return false;
        xdc_ir_id left = a64_operand(l, p + 1, width, 1), right = a64_operand(l, p + 2, width, 2);
        if (left == XDC_IR_NONE || right == XDC_IR_NONE) return false;
        if (invert) right = a64_binary(l, XDC_IR_XOR, width, right, xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)));
        xdc_ir_id value = a64_binary(l, conjunction ? XDC_IR_AND : disjunction ? XDC_IR_OR : XDC_IR_XOR, width, left, right);
        if (value == XDC_IR_NONE || !a64_write_register(l, p[0].reg, value, width)) return false;
        if (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_SETS_FLAGS) {
            xdc_ir_id clear = xdc_ir_constant(l->graph, 1, 0);
            xdc_ir_id sign = a64_make(l, XDC_IR_EXTRACT, 1, &value, 1, width - 1, 0);
            xdc_ir_id zero = a64_binary(l, XDC_IR_EQ, 1, value, xdc_ir_constant(l->graph, width, 0));
            if (sign == XDC_IR_NONE || zero == XDC_IR_NONE || clear == XDC_IR_NONE) return false;
            if (!xdc_ir_write(l->graph, XDC_A64_N, sign) || !xdc_ir_write(l->graph, XDC_A64_Z, zero) || !xdc_ir_write(l->graph, XDC_A64_C, clear) ||
                !xdc_ir_write(l->graph, XDC_A64_V, clear))
                return false;
        }
        return true;
    }
    bool conditional = name == CDISASM_ARM_NAME_CCMP || name == CDISASM_ARM_NAME_CCMN;
    bool compare = name == CDISASM_ARM_NAME_CMP || name == CDISASM_ARM_NAME_CMN || conditional;
    bool subtract = name == CDISASM_ARM_NAME_SUB || name == CDISASM_ARM_NAME_SUBS || name == CDISASM_ARM_NAME_CMP || name == CDISASM_ARM_NAME_CCMP;
    bool add = name == CDISASM_ARM_NAME_ADD || name == CDISASM_ARM_NAME_ADDS || name == CDISASM_ARM_NAME_CMN || name == CDISASM_ARM_NAME_CCMN;
    if ((subtract || add) && width) {
        if (d->operand_count != (conditional ? 4 : compare ? 2 : 3)) return false;
        xdc_ir_id guard = XDC_IR_NONE;
        unsigned fallback = 0;
        if (conditional) {
            if (p[2].type != CDISASM_OPERAND_IMMEDIATE || p[2].imm > 15 || p[3].type != CDISASM_OPERAND_IMMEDIATE || p[3].imm > 15) return false;
            guard = a64_condition(l, (unsigned)p[3].imm);
            fallback = (unsigned)p[2].imm;
        }
        unsigned first = compare ? 0 : 1;
        xdc_ir_id left = a64_operand(l, p + first, width, first), right = a64_operand(l, p + first + 1, width, first + 1);
        xdc_ir_id value = a64_binary(l, subtract ? XDC_IR_SUB : XDC_IR_ADD, width, left, right);
        if (value == XDC_IR_NONE || (!compare && !a64_write_register(l, p[0].reg, value, width))) return false;
        if (compare || (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_SETS_FLAGS)) return a64_flags(l, left, right, value, width, subtract, guard, fallback);
        return true;
    }
    return false;
}

static bool a64_enqueue(a64_lifter *l, size_t word, size_t *queue, size_t *tail, unsigned char *queued, size_t limit, uint64_t source)
{
    if (word >= l->words) return a64_error(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "missing instruction after fallthrough", source);
    if (queued[word]) return true;
    if (*tail >= limit) return a64_error(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "reachable instruction limit", source);
    queued[word] = 1;
    queue[(*tail)++] = word;
    return true;
}
static bool a64_decode(a64_lifter *l, size_t limit)
{
    size_t capacity = l->words < limit ? l->words : limit, head = 0, tail = 0;
    size_t *queue = (size_t *)malloc(capacity * sizeof(*queue));
    unsigned char *queued = (unsigned char *)calloc(l->words, 1);
    l->instructions = (cdisasm_arm_instruction *)calloc(capacity, sizeof(*l->instructions));
    if (!queue || !queued || !l->instructions) {
        free(queue);
        free(queued);
        return a64_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction allocation", l->input->address);
    }
    bool ok = a64_enqueue(l, 0, queue, &tail, queued, capacity, l->input->address);
    l->leaders[0] = 1;
    while (ok && head < tail) {
        size_t word = queue[head++], offset = word * 4;
        cdisasm_arm_instruction *d = l->instructions + l->instruction_count;
        l->instruction = NULL;
        if (l->input->code_valid)
            for (unsigned byte = 0; byte < 4; byte++)
                if (!l->input->code_valid[offset + byte]) {
                    ok = a64_error(l, XXDECOMPILER_INVALID_IMAGE, "decode", "unmapped instruction", l->input->address + offset);
                    break;
                }
        if (!ok) break;
        if (cdisasm_arm_decode(CDISASM_ARM_CPU_ANY, CDISASM_ARM_MODE_A64, l->input->code + offset, 4, l->input->address + offset, NULL, d) != 4 || d->last_error_id) {
            ok = a64_error(l, XXDECOMPILER_INVALID_IMAGE, "decode", "invalid instruction", l->input->address + offset);
            break;
        }
        l->instruction = d;
        l->map[word] = (uint32_t)l->instruction_count++;
        bool direct = d->name_id == CDISASM_ARM_NAME_B || d->name_id == CDISASM_ARM_NAME_CBZ || d->name_id == CDISASM_ARM_NAME_CBNZ ||
                      d->name_id == CDISASM_ARM_NAME_TBZ || d->name_id == CDISASM_ARM_NAME_TBNZ;
        bool conditional = direct && (d->name_id != CDISASM_ARM_NAME_B || d->condition < CDISASM_ARM_CONDITION_AL);
        bool terminal = xdc_a64_return_name(d->name_id) || (d->name_id == CDISASM_ARM_NAME_BRK && l->input->c_division) || (direct && !conditional);
        const xdc_arm64_callee *callee = d->name_id == CDISASM_ARM_NAME_BL ? a64_callee(l, d->branch_target) : NULL;
        if (callee && callee->does_not_return) terminal = true;
        if (xdc_a64_jump_name(d->name_id)) {
            terminal = true;
            a64_switch *grown = (a64_switch *)realloc(l->switches, (l->switch_count + 1) * sizeof(*grown));
            if (!grown) {
                ok = a64_error(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "switch allocation", d->address);
                break;
            }
            l->switches = grown;
            a64_switch *s = grown + l->switch_count;
            memset(s, 0, sizeof(*s));
            s->address = d->address;
            const int kind = l->input->image ? xdc_arm64_jump(l->input->image, d->address, l->input->address, &s->table) : -1;
            if (kind < 0) {
                ok = a64_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a jump through a register", d->address);
                break;
            }
            if (kind == 2) { /* Its contract is a lost path: no arguments, no result. */
                ok = a64_error(l, XXDECOMPILER_UNSUPPORTED, "calls", "a jump through a stored pointer, whose arguments and result the code does not state", d->address);
                break;
            }
            if (kind == 1) {
                l->switch_count++;
                for (unsigned k = 0; ok && k < s->table.count; k++) {
                    const uint64_t to = s->table.targets[k] - l->input->address;
                    if (to >= l->input->code_size || (to & 3)) ok = a64_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a switch case outside the function", d->address);
                    else {
                        l->leaders[to / 4] = l->targeted[to / 4] = 1;
                        ok = a64_enqueue(l, (size_t)to / 4, queue, &tail, queued, capacity, d->address);
                    }
                }
            }
        }
        if (direct) {
            bool local = d->branch_target >= l->input->address && d->branch_target - l->input->address < l->input->code_size;
            if (local) {
                uint64_t delta = d->branch_target - l->input->address;
                if (delta & 3) {
                    ok = a64_error(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "unaligned branch target", d->address);
                    break;
                }
                l->leaders[delta / 4] = l->targeted[delta / 4] = 1;
                ok = a64_enqueue(l, (size_t)delta / 4, queue, &tail, queued, capacity, d->address);
            } else if (conditional) {
                ok = a64_error(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "external conditional branch", d->address);
                break;
            }
        }
        if (ok && !terminal) {
            if (conditional && word + 1 < l->words) l->leaders[word + 1] = 1;
            ok = a64_enqueue(l, word + 1, queue, &tail, queued, capacity, d->address);
        }
    }
    free(queue);
    free(queued);
    return ok;
}
/* A register that holds a value of this type at a call: X0..X30, V0..V7. */
static bool a64_place(const xdc_arm64_parameter *p)
{
    if (!a64_scalar_type(p->type, false)) return false;
    return p->type.kind == XDC_IR_FLOAT ? p->reg >= XDC_A64_V0 && p->reg < XDC_A64_V0 + 8 : p->reg < 31;
}
static bool a64_lift(const xdc_arm64_input *input, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *diagnostic, bool atomic_blocks)
{
    if (diagnostic) memset(diagnostic, 0, sizeof(*diagnostic));
    if (!graph) return false;
    memset(graph, 0, sizeof(*graph));
    if (!input || !input->code || !input->code_size || (input->code_size & 3) || (input->address & 3) || input->code_size > 16u * 1024u * 1024u ||
        input->address > UINT64_MAX - input->code_size || input->parameter_count > 31 || (input->parameter_count && !input->parameters) || input->callee_count > 64 ||
        (input->callee_count && !input->callees) || input->flow_override_count > 128 || (input->flow_override_count && !input->flow_overrides) ||
        !a64_scalar_type(input->return_type, true)) {
        xdc_fail(diagnostic, XXDECOMPILER_INVALID_ARGUMENT, 0, "ARM64: invalid function input");
        return false;
    }
    a64_lifter l = {0};
    l.input = input;
    l.graph = graph;
    l.diagnostic = diagnostic;
    l.words = input->code_size / 4;
    size_t limit = options && options->max_instructions ? options->max_instructions : 100000;
    size_t block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    if (limit > 1000000 || block_limit > 65536) return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid graph limits", input->address);
    unsigned widths[XDC_A64_VARIABLES];
    for (unsigned i = 0; i < XDC_A64_VARIABLES; i++) widths[i] = i < 32 ? 64 : i < 36 ? 1 : i == XDC_A64_MEMORY || i == XDC_A64_FP_STATE ? 0 : 64;
    if (!xdc_ir_graph_init(graph, widths, XDC_A64_VARIABLES, limit * 64 + 128, block_limit))
        return a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", input->address);
    if (!xdc_ir_set_initial(graph, XDC_A64_FP_STATE, xdc_ir_make(graph, XDC_IR_FP_STATE_ENTRY, a64_memory_type(), NULL, 0, 0, a64_origin(&l, 0))))
        return a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "floating state allocation", input->address);
    uint64_t parameters = 0;
    for (size_t i = 0; i < input->parameter_count; i++) {
        const xdc_arm64_parameter *p = input->parameters + i;
        if (!a64_place(p) || (parameters & (UINT64_C(1) << p->reg)))
            return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid parameter binding", input->address);
        parameters |= UINT64_C(1) << p->reg;
        xdc_ir_id value = xdc_ir_parameter(graph, p->type, p->name);
        /* AAPCS bool has a canonical 0/1 byte representation. Remaining
         * physical register bits are still unspecified by this binding. */
        if (p->type.bits == 1) value = a64_make(&l, XDC_IR_ZEXT, 8, &value, 1, 0, (unsigned)i);
        if (p->type.kind == XDC_IR_FLOAT) value = a64_make(&l, XDC_IR_BITCAST, p->type.bits, &value, 1, 0, (unsigned)i);
        if (p->type.bits < 64) {
            xdc_ir_id inputs[] = {graph->initial[p->reg], value};
            value = a64_make(&l, XDC_IR_INSERT, 64, inputs, 2, 0, (unsigned)i);
        }
        if (value == XDC_IR_NONE || !xdc_ir_set_initial(graph, p->reg, value))
            return a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "parameter allocation", input->address);
    }
    xdc_ir_type pointer = a64_type(64);
    pointer.kind = XDC_IR_POINTER;
    xdc_ir_id stack = xdc_ir_make(graph, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, a64_origin(&l, 0));
    if (stack == XDC_IR_NONE || !xdc_ir_set_initial(graph, XDC_A64_SP, stack))
        return a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "stack origin allocation", input->address);
    for (size_t i = 0; i < input->callee_count; i++) {
        const xdc_arm64_callee *callee = input->callees + i;
        if (callee->parameter_count > 31 || (callee->parameter_count && !callee->parameters) || (callee->clobbered_registers & (UINT32_C(1) << 31)) ||
            !a64_scalar_type(callee->return_type, true) ||
            (callee->memory_effects & ~(XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN | XDC_IR_EFFECT_VOLATILE)) ||
            (callee->does_not_return && callee->return_type.bits))
            return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee contract", input->address);
        uint64_t bound = 0;
        if (callee->summary && (callee->summary->error || callee->summary->parameter_count != callee->parameter_count || callee->return_type.bits ||
                                callee->does_not_return || !callee->name || !*callee->name))
            return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee body summary", input->address);
        for (size_t j = 0; j < callee->parameter_count; j++) {
            const xdc_arm64_parameter *parameter = callee->parameters + j;
            if (parameter->type.bits == 1) return a64_error(&l, XXDECOMPILER_UNSUPPORTED, "metadata", "Boolean callee argument canonical-byte proof", input->address);
            if (parameter->reg >= XDC_A64_STACK || (parameter->type.kind == XDC_IR_FLOAT && parameter->reg < 31)) continue; /* A word of the stack; Windows' variadic functions. */
            if (!a64_place(parameter) || (bound & (UINT64_C(1) << parameter->reg)))
                return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee parameter", input->address);
            bound |= UINT64_C(1) << parameter->reg;
        }
        for (size_t j = 0; j < i; j++)
            if (input->callees[j].address == callee->address)
                return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "duplicate callee contract", input->address);
    }
    l.map = (uint32_t *)malloc(l.words * sizeof(*l.map));
    l.blocks = (uint32_t *)malloc(l.words * sizeof(*l.blocks));
    l.leaders = (unsigned char *)calloc(l.words, 1);
    l.targeted = (unsigned char *)calloc(l.words, 1);
    bool ok = l.map && l.blocks && l.leaders && l.targeted;
    if (!ok) a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction map allocation", input->address);
    if (ok)
        for (size_t i = 0; i < l.words; i++) l.map[i] = l.blocks[i] = XDC_IR_NONE;
    if (ok) ok = a64_decode(&l, limit);
    /* The straight line that proves a table must be one: again, from the last
     * place another jump enters it. */
    for (size_t i = 0; ok && i < l.switch_count; i++) {
        a64_switch *s = l.switches + i;
        xdc_arm64_table *again = (xdc_arm64_table *)malloc(sizeof(*again));
        size_t word = (size_t)(s->address - input->address) / 4;
        while (word && !l.targeted[word]) word--;
        if (!again || xdc_arm64_jump(input->image, s->address, input->address + word * 4, again) != 1 || again->compare != s->table.compare || again->count != s->table.count ||
            memcmp(again->targets, s->table.targets, again->count * sizeof(again->targets[0])))
            ok = a64_error(&l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a switch entered below its range check", s->address);
        free(again);
    }
    for (size_t i = 0; ok && i < input->flow_override_count; i++) {
        const xdc_arm64_flow_override *override = input->flow_overrides + i;
        const uint64_t away = override->address - input->address;
        if (override->optional && (away >= input->code_size || (!(away & 3) && l.map[away / 4] == XDC_IR_NONE))) continue;
        if (override->kind != XDC_A64_CALL_RETURN || override->address < input->address || override->address - input->address >= input->code_size ||
            ((override->address - input->address) & 3) || l.map[(override->address - input->address) / 4] == XDC_IR_NONE) {
            ok = a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "unresolved flow override", input->address);
            break;
        }
        const cdisasm_arm_instruction *d = l.instructions + l.map[(override->address - input->address) / 4];
        if (d->name_id != CDISASM_ARM_NAME_B || d->condition < CDISASM_ARM_CONDITION_AL ||
            (d->branch_target >= input->address && d->branch_target - input->address < input->code_size))
            ok = a64_error(&l, XXDECOMPILER_UNSUPPORTED, "metadata", "callreturn requires an external direct branch", override->address);
        for (size_t j = 0; ok && j < i; j++)
            if (input->flow_overrides[j].address == override->address)
                ok = a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "duplicate flow override", override->address);
    }
    for (size_t i = 0; ok && i < l.words; i++)
        if ((atomic_blocks || l.leaders[i]) && l.map[i] != XDC_IR_NONE) {
            l.blocks[i] = xdc_ir_add_block(graph, input->address + i * 4);
            ok = l.blocks[i] != XDC_IR_NONE;
            a64_update update;
            if (a64_update_at(&l, i, &update)) i += update.count - 1;
        }
    for (size_t i = 0; ok && i < l.switch_count; i++)
        for (unsigned k = 1; ok && k < l.switches[i].table.count; k++) {
            /* A test of its own needs a parent: the block that ends in the BR. */
            size_t word = (size_t)(l.switches[i].address - input->address) / 4;
            while (word && l.blocks[word] == XDC_IR_NONE) word--;
            ok = (l.switches[i].helpers[k] = xdc_ir_add_control_block(graph, l.blocks[word])) != XDC_IR_NONE;
        }
    for (size_t start = 0; ok && start < l.words; start++)
        if (l.blocks[start] != XDC_IR_NONE) {
            ok = xdc_ir_begin_block(graph, l.blocks[start]);
            for (size_t i = start; ok && i < l.words; i++) {
                if (l.map[i] == XDC_IR_NONE) {
                    ok = false;
                    break;
                }
                l.instruction = l.instructions + l.map[i];
                l.sequence = 0;
                a64_update update;
                bool atomic = a64_update_at(&l, i, &update);
                if (atomic) i += update.count - 1;
                if (!(atomic ? a64_apply_update(&l, &update) : a64_instruction(&l))) {
                    ok = a64_error(&l, graph->error ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, graph->error ? "resource-limit" : "unsupported-semantics",
                                   graph->error ? graph->error : "instruction semantics", l.instruction->address);
                    break;
                }
                if (graph->blocks[l.blocks[start]].terminator != XDC_IR_OPEN) break;
                if (i + 1 < l.words && l.blocks[i + 1] != XDC_IR_NONE) {
                    ok = xdc_ir_jump(graph, l.blocks[i + 1]);
                    break;
                }
            }
        }
    for (size_t i = 0; ok && i < l.switch_count; i++) {
        l.instruction = l.instructions + l.map[(l.switches[i].address - input->address) / 4];
        for (unsigned k = 1; ok && k < l.switches[i].table.count; k++) {
            l.sequence = UINT32_C(0x80000000) + k * 4;
            ok = xdc_ir_begin_block(graph, l.switches[i].helpers[k]) && a64_case(&l, l.switches + i, k);
        }
    }
    if (!ok && diagnostic && diagnostic->status == XXDECOMPILER_OK)
        a64_error(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", graph->error ? graph->error : "graph construction",
                  l.instruction ? l.instruction->address : input->address);
    free(l.instructions);
    free(l.map);
    free(l.blocks);
    free(l.leaders);
    free(l.targeted);
    free(l.switches);
    return ok;
}
bool xdc_arm64_lift(const xdc_arm64_input *input, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *diagnostic)
{
    return a64_lift(input, options, graph, diagnostic, false);
}
bool xdc_arm64_lift_instructions(const xdc_arm64_input *input, const xxdecompiler_options *options, xdc_ir_graph *graph, xxdecompiler_result *diagnostic)
{
    return a64_lift(input, options, graph, diagnostic, true);
}
