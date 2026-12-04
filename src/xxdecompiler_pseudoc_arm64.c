/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_arm64.h"
#include "xxdecompiler_internal.h"
#include "xxdecompiler_pseudoc_summary.h"
#include <cdisasm/cdisasm_arm.h>
#include <cdisasm/cdisasm_format.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct a64_lifter {
    const xdc_arm64_input *input;
    xdc_ir_graph *graph;
    xxdecompiler_result *diagnostic;
    cdisasm_arm_instruction *instructions;
    uint32_t *map, *blocks;
    unsigned char *leaders;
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
/* The prototype declared for the indirect call site at address, if any. */
static const xdc_arm64_callee *a64_indirect_contract(const a64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->input->indirect_call_count; i++)
        if (l->input->indirect_calls[i].address == address) return l->input->indirect_calls + i;
    return NULL;
}
/* indirect_target is the computed destination of a BLR, or XDC_IR_NONE for a
 * direct call. */
static bool a64_call_to(a64_lifter *l, uint64_t target, bool tail, xdc_ir_id indirect_target)
{
    const xdc_arm64_callee *callee = indirect_target != XDC_IR_NONE ? a64_indirect_contract(l, l->instruction->address) : a64_callee(l, target);
    xdc_ir_id prior_link = xdc_ir_read(l->graph, 30);
    xdc_ir_id inputs[34], memory = xdc_ir_read(l->graph, XDC_A64_MEMORY);
    size_t count = 1;
    inputs[0] = memory;
    uint32_t clobbered = callee ? callee->clobbered_registers : UINT32_C(0x4007ffff);
    unsigned effects = callee ? callee->memory_effects : XDC_IR_EFFECT_READ | XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN;
    if (callee) {
        for (size_t i = 0; i < callee->parameter_count; i++) {
            const xdc_arm64_parameter *parameter = callee->parameters + i;
            xdc_ir_id value = xdc_ir_read(l->graph, parameter->reg);
            value = a64_resize(l, value, 64, parameter->type.bits, false, (unsigned)i);
            inputs[count++] = xdc_ir_make(l->graph, XDC_IR_COPY, parameter->type, &value, 1, 0, a64_origin(l, (unsigned)i));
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
    if (result_type.kind != XDC_IR_MEMORY) {
        /* A narrow ABI return defines only its declared bits. An instruction
         * writing W0 has stronger upper-bit semantics than a call contract. */
        xdc_ir_id value = call;
        if (result_type.bits == 1) value = a64_make(l, XDC_IR_ZEXT, 8, &value, 1, 0, 0);
        if (result_type.bits < 64) {
            xdc_ir_id undefined = a64_make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, 0), parts[] = {undefined, value};
            value = a64_make(l, XDC_IR_INSERT, 64, parts, 2, 0, 0);
        }
        if (!xdc_ir_write(l->graph, 0, value)) return false;
    }
    if (callee && callee->does_not_return) return xdc_ir_noreturn(l->graph);
    if (tail) {
        xdc_ir_id value = l->input->return_type.bits ? a64_resize(l, xdc_ir_read(l->graph, 0), 64, l->input->return_type.bits, false, 0) : XDC_IR_NONE;
        return xdc_ir_return(l->graph, value);
    }
    return true;
}
static bool a64_call(a64_lifter *l, uint64_t target, bool tail)
{
    return a64_call_to(l, target, tail, XDC_IR_NONE);
}
static bool a64_memory(a64_lifter *l, bool load, bool pair, bool sign)
{
    const cdisasm_arm_instruction *d = l->instruction;
    unsigned count = pair ? 2 : 1;
    const cdisasm_arm_operand *p = d->operand, *memory = p + count;
    /* cdisasm represents literal loads with an immediate target (imm), while
     * address retains the signed PC displacement. Do not confuse the two. */
    if (load && !pair && d->operand_count == 2 && memory->type == CDISASM_OPERAND_IMMEDIATE && (memory->flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) &&
        p[0].type == CDISASM_OPERAND_REGISTER) {
        unsigned destination = a64_width(p[0].reg), width = sign ? 32 : destination;
        if ((destination != 32 && destination != 64) || (sign && destination != 64)) return false;
        xdc_ir_id address = a64_make(l, XDC_IR_CONSTANT, 64, NULL, 0, memory->imm, 1);
        xdc_ir_id inputs[] = {xdc_ir_read(l->graph, XDC_A64_MEMORY), address};
        xdc_ir_id value = a64_make(l, XDC_IR_LOAD, width, inputs, 2, 0, 0);
        if (value == XDC_IR_NONE) return false;
        l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
        value = a64_resize(l, value, width, destination, sign, 0);
        return a64_write_register(l, p[0].reg, value, destination);
    }
    if (d->operand_count != count + 1 || memory->type != CDISASM_OPERAND_MEMORY || (memory->size != 1 && memory->size != 2 && memory->size != 4 && memory->size != 8))
        return false;
    bool writeback = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_WRITEBACK) != 0;
    bool post = (d->instruction_flags & CDISASM_ARM_INSTRUCTION_FLAG_POST_INDEX) != 0;
    bool absolute = (memory->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) != 0;
    int base = a64_storage(memory->base_reg);
    if ((!absolute && (base < 0 || a64_width(memory->base_reg) != 64)) || (absolute && (writeback || memory->index_reg)) || (post && !writeback)) return false;
    for (unsigned i = 0; i < count; i++)
        if (p[i].type != CDISASM_OPERAND_REGISTER || !a64_width(p[i].reg) || (writeback && a64_storage(p[i].reg) == base)) return false;
    xdc_ir_id original = absolute ? xdc_ir_constant(l->graph, 64, 0) : xdc_ir_read(l->graph, (unsigned)base), offset;
    if (memory->index_reg) {
        cdisasm_arm_operand index = *memory;
        index.type = CDISASM_OPERAND_REGISTER;
        index.reg = memory->index_reg;
        offset = a64_operand(l, &index, 64, count);
    } else offset = a64_make(l, XDC_IR_CONSTANT, 64, NULL, 0, memory->imm, count);
    xdc_ir_id adjusted = a64_binary(l, XDC_IR_ADD, 64, original, offset), address = post ? original : adjusted;
    if (absolute) address = a64_make(l, XDC_IR_CONSTANT, 64, NULL, 0, memory->address, count);
    if (offset == XDC_IR_NONE || address == XDC_IR_NONE) return false;
    xdc_ir_id values[2], token = xdc_ir_read(l->graph, XDC_A64_MEMORY);
    unsigned width = memory->size * 8;
    for (unsigned i = 0; i < count; i++) {
        xdc_ir_id at = i ? a64_binary(l, XDC_IR_ADD, 64, address, xdc_ir_constant(l->graph, 64, i * memory->size)) : address;
        if (load) {
            xdc_ir_id inputs[] = {token, at};
            values[i] = a64_make(l, XDC_IR_LOAD, width, inputs, 2, 0, i);
            if (values[i] == XDC_IR_NONE) return false;
            l->graph->nodes[values[i]].effects = XDC_IR_EFFECT_READ;
        } else {
            values[i] = a64_operand(l, p + i, width, i);
            xdc_ir_id inputs[] = {token, at, values[i]};
            token = xdc_ir_make(l->graph, XDC_IR_STORE, a64_memory_type(), inputs, 3, 0, a64_origin(l, i));
            if (token == XDC_IR_NONE) return false;
            l->graph->nodes[token].effects = XDC_IR_EFFECT_WRITE;
        }
    }
    if (writeback && !a64_write_register(l, memory->base_reg, adjusted, 64)) return false;
    if (load) {
        for (unsigned i = 0; i < count; i++) {
            unsigned destination = a64_width(p[i].reg);
            xdc_ir_id value = a64_resize(l, values[i], width, destination, sign, i);
            if (!a64_write_register(l, p[i].reg, value, destination)) return false;
        }
    } else if (!xdc_ir_write(l->graph, XDC_A64_MEMORY, token)) return false;
    return true;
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
 *  - UBFM (6): the bitfield move. Its two immediates are unambiguous on their
 *    own -- (immr, imms) with imms >= immr is an extract and otherwise an
 *    insert -- but the decoder rewrites the operands into the alias's
 *    (lsb, width) form for some encodings and leaves them raw for others,
 *    reporting the same name either way and offering no flag to tell them
 *    apart. Reading the wrong convention yields a wrong shift, so this waits
 *    for the decoder to say which form it gave. */
static bool a64_instruction(a64_lifter *l)
{
    const cdisasm_arm_instruction *d = l->instruction;
    const cdisasm_arm_operand *p = d->operand;
    unsigned name = d->name_id, width = d->operand_count ? a64_width(p[0].reg) : 0;
    if (d->instruction_flags & (CDISASM_ARM_INSTRUCTION_FLAG_ILLEGAL | CDISASM_ARM_INSTRUCTION_FLAG_UNPREDICTABLE | CDISASM_ARM_INSTRUCTION_FLAG_OPERANDS_OPAQUE |
                                CDISASM_ARM_INSTRUCTION_FLAG_SIMD | CDISASM_ARM_INSTRUCTION_FLAG_FLOATING_POINT))
        return false;
    if (name == CDISASM_ARM_NAME_NOP) return d->operand_count == 0;
    if (name == CDISASM_ARM_NAME_RET) {
        if (d->operand_count != 1 || p[0].reg != CDISASM_ARM_REG_X30) return false;
        xdc_ir_id value = l->input->return_type.bits ? a64_resize(l, xdc_ir_read(l->graph, 0), 64, l->input->return_type.bits, false, 0) : XDC_IR_NONE;
        return xdc_ir_return(l->graph, value);
    }
    if (name == CDISASM_ARM_NAME_BL) {
        if (d->operand_count != 1 || p[0].type != CDISASM_OPERAND_IMMEDIATE) return false;
        return a64_call(l, d->branch_target, false);
    }
    if (name == CDISASM_ARM_NAME_BLR) {
        /* A call through a register. Its prototype has to be supplied for the
         * site -- an indirect target has no declaration to read and no other
         * site to merge with -- and without one this refuses rather than
         * printing a call that passes nothing. */
        if (d->operand_count != 1 || p[0].type != CDISASM_OPERAND_REGISTER || a64_width(p[0].reg) != 64) return false;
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
    if (name == CDISASM_ARM_NAME_LDR || name == CDISASM_ARM_NAME_LDRB || name == CDISASM_ARM_NAME_LDRH || name == CDISASM_ARM_NAME_LDUR ||
        name == CDISASM_ARM_NAME_LDURB || name == CDISASM_ARM_NAME_LDURH || name == CDISASM_ARM_NAME_LDP)
        return a64_memory(l, true, name == CDISASM_ARM_NAME_LDP, false);
    if (name == CDISASM_ARM_NAME_LDRSW || name == CDISASM_ARM_NAME_LDRSB || name == CDISASM_ARM_NAME_LDRSH || name == CDISASM_ARM_NAME_LDURSW ||
        name == CDISASM_ARM_NAME_LDURSB || name == CDISASM_ARM_NAME_LDURSH)
        return a64_memory(l, true, false, true);
    if (name == CDISASM_ARM_NAME_STR || name == CDISASM_ARM_NAME_STRB || name == CDISASM_ARM_NAME_STRH || name == CDISASM_ARM_NAME_STUR ||
        name == CDISASM_ARM_NAME_STURB || name == CDISASM_ARM_NAME_STURH || name == CDISASM_ARM_NAME_STP)
        return a64_memory(l, false, name == CDISASM_ARM_NAME_STP, false);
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
        bool terminal = d->name_id == CDISASM_ARM_NAME_RET || (direct && !conditional);
        const xdc_arm64_callee *callee = d->name_id == CDISASM_ARM_NAME_BL ? a64_callee(l, d->branch_target) : NULL;
        if (callee && callee->does_not_return) terminal = true;
        if (direct) {
            bool local = d->branch_target >= l->input->address && d->branch_target - l->input->address < l->input->code_size;
            if (local) {
                uint64_t delta = d->branch_target - l->input->address;
                if (delta & 3) {
                    ok = a64_error(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "unaligned branch target", d->address);
                    break;
                }
                l->leaders[delta / 4] = 1;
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
    for (unsigned i = 0; i < XDC_A64_VARIABLES; i++) widths[i] = i < 32 ? 64 : i < 36 ? 1 : 0;
    if (!xdc_ir_graph_init(graph, widths, XDC_A64_VARIABLES, limit * 64 + 128, block_limit))
        return a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "graph allocation", input->address);
    uint32_t parameters = 0;
    for (size_t i = 0; i < input->parameter_count; i++) {
        const xdc_arm64_parameter *p = input->parameters + i;
        if (p->reg >= 31 || !a64_scalar_type(p->type, false) || (parameters & (UINT32_C(1) << p->reg)))
            return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid parameter binding", input->address);
        parameters |= UINT32_C(1) << p->reg;
        xdc_ir_id value = xdc_ir_parameter(graph, p->type, p->name);
        /* AAPCS bool has a canonical 0/1 byte representation. Remaining
         * physical register bits are still unspecified by this binding. */
        if (p->type.bits == 1) value = a64_make(&l, XDC_IR_ZEXT, 8, &value, 1, 0, (unsigned)i);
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
        uint32_t bound = 0;
        if (callee->summary && (callee->summary->error || callee->summary->parameter_count != callee->parameter_count || callee->return_type.bits ||
                                callee->does_not_return || !callee->name || !*callee->name))
            return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee body summary", input->address);
        for (size_t j = 0; j < callee->parameter_count; j++) {
            const xdc_arm64_parameter *parameter = callee->parameters + j;
            if (parameter->type.bits == 1) return a64_error(&l, XXDECOMPILER_UNSUPPORTED, "metadata", "Boolean callee argument canonical-byte proof", input->address);
            if (parameter->reg >= 31 || !a64_scalar_type(parameter->type, false) || (bound & (UINT32_C(1) << parameter->reg)))
                return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid callee parameter", input->address);
            bound |= UINT32_C(1) << parameter->reg;
        }
        for (size_t j = 0; j < i; j++)
            if (input->callees[j].address == callee->address)
                return a64_error(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "duplicate callee contract", input->address);
    }
    l.map = (uint32_t *)malloc(l.words * sizeof(*l.map));
    l.blocks = (uint32_t *)malloc(l.words * sizeof(*l.blocks));
    l.leaders = (unsigned char *)calloc(l.words, 1);
    bool ok = l.map && l.blocks && l.leaders;
    if (!ok) a64_error(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction map allocation", input->address);
    if (ok)
        for (size_t i = 0; i < l.words; i++) l.map[i] = l.blocks[i] = XDC_IR_NONE;
    if (ok) ok = a64_decode(&l, limit);
    for (size_t i = 0; ok && i < input->flow_override_count; i++) {
        const xdc_arm64_flow_override *override = input->flow_overrides + i;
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
                if (!a64_instruction(&l)) {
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
    if (!ok && diagnostic && diagnostic->status == XXDECOMPILER_OK)
        a64_error(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", graph->error ? graph->error : "graph construction",
                  l.instruction ? l.instruction->address : input->address);
    free(l.instructions);
    free(l.map);
    free(l.blocks);
    free(l.leaders);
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
