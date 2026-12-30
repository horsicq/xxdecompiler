/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_x86_decode.h"
#endif
#include "xxdecompiler_internal.h"
#include "xxdecompiler_pseudoc_ir.h"
#include "xxdecompiler_pseudoc_values.h"
#include "xxdecompiler_pseudoc_names.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <inttypes.h>
#include <float.h>
#include <fenv.h>
static unsigned pc_type_bits(xxdecompiler_type_kind type)
{
    switch (type) {
        case XXDECOMPILER_TYPE_VOID:
        case XXDECOMPILER_TYPE_I8:
        case XXDECOMPILER_TYPE_U8: return 64;
        case XXDECOMPILER_TYPE_BOOL:
        case XXDECOMPILER_TYPE_I1:
        case XXDECOMPILER_TYPE_U1: return 8;
        case XXDECOMPILER_TYPE_I2:
        case XXDECOMPILER_TYPE_U2: return 16;
        case XXDECOMPILER_TYPE_I4:
        case XXDECOMPILER_TYPE_U4: return 32;
        default: return 0;
    }
}
#if XXDECOMPILER_ENABLE_X86
static unsigned pc_float_bits(xxdecompiler_type_kind type)
{
    return type == XXDECOMPILER_TYPE_F4 ? 32 : type == XXDECOMPILER_TYPE_F8 ? 64 : 0;
}
static unsigned pc_scalar_bits(xxdecompiler_type_kind type)
{
    unsigned fp = pc_float_bits(type);
    return fp ? fp : pc_type_bits(type);
}
static bool pc_type_signed(xxdecompiler_type_kind type)
{
    return type == XXDECOMPILER_TYPE_I1 || type == XXDECOMPILER_TYPE_I2 || type == XXDECOMPILER_TYPE_I4 || type == XXDECOMPILER_TYPE_I8;
}
#endif
typedef struct pc_signature_feedback {
    bool matched, is_signed;
    size_t parameter;
    unsigned bits;
} pc_signature_feedback;
static void pc_detail_stage(xxdecompiler_diagnostic_detail *detail, const char *phase, const char *category)
{
    snprintf(detail->phase, sizeof(detail->phase), "%s", phase);
    snprintf(detail->category, sizeof(detail->category), "%s", category);
}
#if XXDECOMPILER_ENABLE_X86
#include <cdisasm/cdisasm_x86.h>
#if USE_DISASM_FORMAT
#include <cdisasm/cdisasm_format.h>
#endif
/* Identify the failing byte and decode only at that recorded offset. Do not
 * scan ahead or attach an opcode to an unmapped or undecodable location. */
static void pc_detail_at(xxdecompiler_diagnostic_detail *detail, const xxdecompiler_pseudoc_function *f, size_t off)
{
    cdisasm_x86_decode_flags flags;
    cdisasm_instruction d;
    if (!f || !f->code || off >= f->code_size || f->address > UINT64_MAX - off) return;
    detail->has_instruction = true;
    detail->instruction_address = f->address + off;
    size_t available = f->code_size - off;
    if (available > 15) available = 15;
    if (f->code_valid)
        for (size_t i = 0; i < available; i++)
            if (!f->code_valid[off + i]) {
                available = i;
                break;
            }
    if (!available || cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK) return;
    uint32_t length = xdc_x86_decode64(f->code + off, available, f->address + off, &flags, &d);
    if (!length || d.last_error_id || length != d.opcode_size || length > available) return;
    detail->has_opcode = true;
    detail->opcode_id = d.name_id;
#if USE_DISASM_FORMAT
    cdisasm_x86_format(&d, 0, detail->opcode, sizeof(detail->opcode));
#endif
}
static void pc_detail_input(xxdecompiler_diagnostic_detail *detail, unsigned reg, uint64_t required, uint64_t defined)
{
    pc_detail_stage(detail, "dataflow", "undefined-input");
    detail->has_input = true;
    detail->input_register = reg;
    detail->required_bits = required;
    detail->missing_bits = required & ~defined;
}
static void pc_detail_contract(xxdecompiler_diagnostic_detail *detail, const char *contract, const char *category)
{
    pc_detail_stage(detail, "contract", category);
    snprintf(detail->missing_contract, sizeof(detail->missing_contract), "%s", contract);
}
static void pc_detail_edge(xxdecompiler_diagnostic_detail *detail, uint64_t source, uint64_t target)
{
    detail->has_cfg_edge = true;
    detail->cfg_source = source;
    detail->cfg_target = target;
}
#define PC_FRAME_BYTES 8192
#define PC_FRAME_ORIGIN (PC_FRAME_BYTES / 2)
typedef struct pc_frame_save {
    bool active, relative;
    int64_t offset;
    uint64_t known;
    char value[32];
} pc_frame_save;
typedef struct pc_truth {
    char expression[1024];
    uint64_t scope, mask;
} pc_truth;
typedef struct pc_loop {
    size_t header, latch, after;
    unsigned condition;
} pc_loop;
typedef enum pc_mod_kind {
    PC_MOD_NONE,
    PC_MOD_BASE,
    PC_MOD_SIGN,
    PC_MOD_BIAS,
    PC_MOD_ADD,
    PC_MOD_MASK,
    PC_MOD_ROUND,
    PC_MOD_REM,
    PC_MOD_HIGH,
    PC_MOD_DIV,
    PC_MOD_MULTIPLE,
    PC_MOD_DIFFERENCE,
    PC_MOD_HALF,
    PC_MOD_PRESHIFT,
    PC_MOD_SIGNED_WIDEN,
    PC_MOD_WIDE_PRODUCT,
    PC_MOD_ROUND_CANDIDATE
} pc_mod_kind;
typedef struct pc_mod_value {
    pc_mod_kind kind;
    unsigned bits, width, power;
    char identity[32], base[128];
    bool memory_base, base_signed;
    bool scalar_base, scalar_signed;
    char memory_origin[128];
    int64_t memory_offset;
    uint64_t multiplier, divisor, factor;
    unsigned post_shift, pre_shift;
    bool unsigned_result, corrected;
} pc_mod_value;
typedef struct pc_pointer {
    xxdecompiler_type_kind type;
    int64_t offset;
    char base[128];
} pc_pointer;
/* Affine expressions modulo their explicit machine width. Atoms retain the
 * original parameter/global identity, never a generated temporary's text. */
typedef struct pc_display_value {
    unsigned bits, count;
    uint64_t constant;
    struct {
        unsigned atom;
        uint64_t factor;
    } terms[4];
} pc_display_value;
#define PC_STACK_VALUES 128
typedef struct pc_stack_value {
    size_t index;
    unsigned size, bits;
    char symbol[128];
    bool is_signed, is_constant;
    uint64_t constant;
    pc_pointer pointer;
    pc_display_value display;
} pc_stack_value;
typedef struct pc_hash_use {
    uint64_t address, value;
    unsigned bits, parameter;
    xdc_value_id call_value, origin;
    uint64_t selectors[2];
} pc_hash_use;
typedef struct pc_context {
    xxdecompiler_diagnostic_detail failure;
    pc_signature_feedback *signature_feedback;
    xdc_buffer out;
    const xxdecompiler_pseudoc_global *globals;
    size_t global_count;
    uint64_t used_globals; /* Actual bound-object expressions in committed output. */
    const xxdecompiler_pseudoc_readonly *readonly_regions;
    size_t readonly_count;
    pc_loop *loops;
    size_t loop_count;
    char reg[16][32];
    char symbol[16][128];
    pc_truth truth[16];
    pc_mod_value mod[16];
    pc_pointer pointer[16];
    char equal_condition[2048], unequal_condition[2048];
    unsigned symbol_bits[16];
    bool symbol_signed[16];
    uint64_t known[16];
    uint64_t vector_known;
    bool fp_nearest;
    uint64_t constant[16];
    bool is_constant[16];
    bool relative[16];
    int64_t offset[16];
    uint8_t initialized[PC_FRAME_BYTES];
    uint8_t argument_bytes[PC_FRAME_ORIGIN];
    pc_frame_save saved[PC_FRAME_BYTES / 8];
    pc_stack_value stack_values[PC_STACK_VALUES];
    size_t temporary;
    size_t comparison;
    bool comparison_valid;
    bool overflow_unknown;     /* Other modeled flags may remain defined after a shift. */
    bool carry_unknown;        /* INC/DEC can define result flags with unknown incoming CF. */
    bool result_flags_unknown; /* CF/OF may be defined while ZF/SF/PF are unavailable. */
    pc_stack_value equality;
    pc_mod_value sign_test;
    size_t sign_test_comparison;
    size_t equality_comparison;
    bool terminated;
    bool decimal_constants;
    bool segment_bases;
    bool require_global_radix;
    const xxdecompiler_pseudoc_value_selector *value_selectors;
    size_t value_selector_count;
    xxdecompiler_pseudoc_value_resolution value_resolutions[128];
    uint64_t selector_storage[128];
    bool selector_applied[128];
    pc_hash_use *hash_uses;
    size_t hash_use_count;
    unsigned hash_expected[128], hash_rendered[128];
    bool display_names, display_blocked;
    const xxdecompiler_pseudoc_parameter *parameters;
    size_t parameter_count;
    xxdecompiler_pseudoc_global display_globals[64];
    char global_names[64][XDC_NAME_LIMIT + 3];
    char callee_names[64][XDC_NAME_LIMIT + 3];
    pc_display_value display[16];
} pc_context;
static bool pc_fp_contract(pc_context *c)
{
    if (c->fp_nearest) return true;
    pc_detail_contract(&c->failure, "pseudoc_fp_nearest", "missing-contract");
    return false;
}
static int pc_reg(unsigned r)
{
    if (r >= CDISASM_X86_REG_RAX && r <= CDISASM_X86_REG_R15) return (int)(r - CDISASM_X86_REG_RAX);
    if (r >= CDISASM_X86_REG_EAX && r <= CDISASM_X86_REG_R15D) return (int)(r - CDISASM_X86_REG_EAX);
    if (r >= CDISASM_X86_REG_AX && r <= CDISASM_X86_REG_R15W) return (int)(r - CDISASM_X86_REG_AX);
    if (r >= CDISASM_X86_REG_AL && r <= CDISASM_X86_REG_BL) return (int)(r - CDISASM_X86_REG_AL);
    if (r >= CDISASM_X86_REG_AH && r <= CDISASM_X86_REG_BH) return (int)(r - CDISASM_X86_REG_AH);
    if (r >= CDISASM_X86_REG_SPL && r <= CDISASM_X86_REG_R15B) return (int)(r - CDISASM_X86_REG_SPL + 4);
    return -1;
}
static unsigned pc_shift(unsigned reg)
{
    return reg >= CDISASM_X86_REG_AH && reg <= CDISASM_X86_REG_BH ? 8 : 0;
}
static uint64_t pc_mask(unsigned size)
{
    return size <= 8 ? xdc_pc_width_mask(size * 8) : 0;
}
static xdc_pc_bitvector pc_register_facts(const pc_context *c, unsigned reg)
{
    return xdc_pc_bits(64, c->known[reg], c->is_constant[reg] && !c->relative[reg] ? c->known[reg] : 0, c->constant[reg]);
}
/* Track algebraic provenance, not instruction byte patterns. All base values
 * are immutable SSA snapshots; rewriting never reloads potentially aliased memory. */
static pc_mod_value pc_mod_read(const pc_context *c, const cdisasm_opcode *p)
{
    pc_mod_value v = {0};
    int reg = pc_reg(p->reg);
    unsigned width = p->size * 8;
    if (p->type != CDISASM_OPERAND_REGISTER || reg < 0 || (width != 32 && width != 64) || c->relative[reg] || (c->known[reg] & pc_mask(p->size)) != pc_mask(p->size))
        return v;
    v = c->mod[reg];
    if (v.kind) {
        if (v.kind == PC_MOD_SIGNED_WIDEN && width == v.bits) {
            v.kind = PC_MOD_BASE;
            v.width = width;
            return v;
        }
        if (v.kind == PC_MOD_HIGH && v.bits == 32 && v.width == 64 && width == 32) {
            v.width = width;
            return v;
        }
        if (v.width == width || ((v.kind == PC_MOD_MASK || v.kind == PC_MOD_BIAS) && v.power < width) || (v.kind == PC_MOD_ADD && width < v.width)) {
            v.width = width;
            return v;
        }
        memset(&v, 0, sizeof(v));
    }
    v.kind = PC_MOD_BASE;
    v.bits = v.width = width;
    snprintf(v.identity, sizeof(v.identity), "%s", c->reg[reg]);
    snprintf(v.base, sizeof(v.base), "%s", c->symbol[reg][0] && c->symbol_bits[reg] == width ? c->symbol[reg] : c->reg[reg]);
    v.scalar_base = c->symbol[reg][0] && c->symbol_bits[reg] == width;
    v.scalar_signed = c->symbol_signed[reg];
    return v;
}
static bool pc_mod_same(const pc_mod_value *a, const pc_mod_value *b)
{
    return a->kind && b->kind && a->bits == b->bits && !strcmp(a->identity, b->identity);
}
/* Prove a reciprocal-multiply division for the entire input domain. For
 * x=q*d+r, the excess numerator is q*(m*d-2^n)+r*m. Its maxima occur at the
 * end of the last complete quotient interval and at the domain endpoint.
 * No sampled values are used to authorize a rewrite. */
static uint64_t pc_reciprocal_divisor(unsigned bits, uint64_t multiplier, unsigned shift, bool is_signed, bool extended, unsigned pre_shift)
{
#if defined(__SIZEOF_INT128__)
    __uint128_t power, product, error, tail, m;
    uint64_t divisor, maximum, q, r;
    unsigned exponent = bits + shift, zeros = 0;
    uint64_t odd = multiplier;
    m = multiplier;
    if (extended) m += ((__uint128_t)1) << bits;
    if ((bits != 32 && bits != 64) || exponent >= 128 || pre_shift >= bits || (is_signed && pre_shift) || !m) return 0;
    power = ((__uint128_t)1) << exponent;
    product = (power + m - 1) / m;
    if (product < 2 || product > UINT64_MAX) return 0;
    divisor = (uint64_t)product;
    if (is_signed && divisor > ((UINT64_C(1) << (bits - 1)) - 1)) return 0;
    product = (__uint128_t)m * divisor;
    if (product < power) return 0;
    error = product - power;
    maximum = is_signed ? ((UINT64_C(1) << (bits - 1)) - 1) : pc_mask(bits / 8);
    maximum >>= pre_shift;
    q = maximum / divisor;
    r = maximum % divisor;
    tail = (__uint128_t)r * m;
    if (tail >= power || (__uint128_t)q * error >= power - tail) return 0;
    tail = (__uint128_t)(divisor - 1) * m;
    if (q && (tail >= power || (__uint128_t)(q - 1) * error >= power - tail)) return 0;
    if (is_signed) {
        /* The negative half uses floor(-x*m/2^n)+1. Exclude nonzero
         * exact products, where the correction would be one too large. */
        while (!(odd & 1)) {
            ++zeros;
            odd >>= 1;
        }
        if (exponent - zeros < bits - 1) return 0;
        /* INT_MIN has no positive counterpart; check its correction separately. */
        product = ((__uint128_t)1 << (bits - 1)) * multiplier;
        if ((product + power - 1) / power - 1 != ((UINT64_C(1) << (bits - 1)) / divisor)) return 0;
    }
    if (divisor > (UINT64_MAX >> pre_shift)) return 0;
    return divisor << pre_shift;
#else
    (void)bits;
    (void)multiplier;
    (void)shift;
    (void)is_signed;
    (void)extended;
    (void)pre_shift;
    return 0;
#endif
}
static uint64_t pc_mod_divisor(const pc_mod_value *v)
{
    return v->divisor ? v->divisor : (UINT64_C(1) << v->power);
}
static pc_mod_value pc_mod_multiple(pc_mod_value v, uint64_t factor, unsigned width)
{
    pc_mod_value none = {0};
    if ((v.kind != PC_MOD_DIV && v.kind != PC_MOD_MULTIPLE) || v.bits != width || !factor) return none;
    if (v.kind == PC_MOD_DIV) v.factor = 1;
    if (v.factor > UINT64_MAX / factor) return none;
    v.factor *= factor;
    v.kind = PC_MOD_MULTIPLE;
    return v;
}
static bool pc_constant_operand(const pc_context *c, const cdisasm_opcode *p, uint64_t *value)
{
    int reg;
    if (p->type == CDISASM_OPERAND_IMMEDIATE) {
        *value = p->imm;
        return true;
    }
    reg = pc_reg(p->reg);
    if (p->type != CDISASM_OPERAND_REGISTER || reg < 0 || !c->is_constant[reg]) return false;
    *value = (c->constant[reg] >> pc_shift(p->reg)) & pc_mask(p->size);
    return true;
}
/* AND/OR can force result bits even when the other input is undefined. */
static uint64_t pc_logic_defined(const pc_context *c, const cdisasm_instruction *d, uint64_t left, uint64_t right, char op)
{
    xdc_pc_bitvector inputs[2];
    for (unsigned operand = 0; operand < 2; operand++) {
        uint64_t constant = 0, defined = operand ? right : left;
        bool known = pc_constant_operand(c, d->opcode + operand, &constant);
        inputs[operand] = xdc_pc_bits(d->opcode[0].size * 8, defined, known ? defined : 0, constant);
    }
    return xdc_pc_bits_logic(inputs[0], inputs[1], op).defined;
}
static pc_mod_value pc_next_mod(const pc_context *c, const cdisasm_instruction *d)
{
    pc_mod_value none = {0}, a, b, result = {0};
    unsigned width = d->opcode[0].size * 8;
    if (d->opcode[0].type != CDISASM_OPERAND_REGISTER || (width != 32 && width != 64)) return none;
    if (d->name_id == CDISASM_X86_NAME_LEA && (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return none;
    if ((d->name_id == CDISASM_X86_NAME_MOVSX || d->name_id == CDISASM_X86_NAME_MOVSXD) && d->operand_count == 2 && width == 64 && d->opcode[1].size == 4) {
        b = pc_mod_read(c, d->opcode + 1);
        if (b.kind == PC_MOD_BASE) {
            b.kind = PC_MOD_SIGNED_WIDEN;
            b.width = 64;
            return b;
        }
        return none;
    }
    if (d->name_id == CDISASM_X86_NAME_IMUL && (d->operand_count == 2 || d->operand_count == 3)) {
        unsigned slot = d->operand_count == 3 ? 1 : 0;
        uint64_t factor;
        a = pc_mod_read(c, d->opcode + slot);
        if (pc_constant_operand(c, d->opcode + slot + 1, &factor)) {
            if (a.kind == PC_MOD_SIGNED_WIDEN && width == 64 && factor > 0 && factor <= INT32_MAX) {
                a.kind = PC_MOD_WIDE_PRODUCT;
                a.multiplier = factor;
                return a;
            }
            return pc_mod_multiple(a, factor & pc_mask(width / 8), width);
        }
    }
    if (d->name_id == CDISASM_X86_NAME_LEA && d->operand_count == 2 && d->opcode[1].type == CDISASM_OPERAND_MEMORY && !d->opcode[1].index_reg &&
        !d->opcode[1].segment_reg) {
        cdisasm_opcode input = {0};
        input.type = CDISASM_OPERAND_REGISTER;
        input.reg = d->opcode[1].base_reg;
        input.size = width / 8;
        a = pc_mod_read(c, &input);
        uint64_t bias = d->opcode[1].imm;
        if (a.kind == PC_MOD_BASE && bias && bias < ((UINT64_C(1) << (width - 1)) - 1) && !(bias & (bias + 1))) {
            a.kind = PC_MOD_ROUND_CANDIDATE;
            a.power = 0;
            for (uint64_t value = bias + 1; value > 1; value >>= 1) a.power++;
            return a;
        }
    }
    if (d->name_id == CDISASM_X86_NAME_LEA && d->operand_count == 2 && d->opcode[1].type == CDISASM_OPERAND_MEMORY && !d->opcode[1].imm && !d->opcode[1].segment_reg) {
        int base = pc_reg(d->opcode[1].base_reg), index = pc_reg(d->opcode[1].index_reg);
        if (base >= 0 && index >= 0) {
            a = c->mod[base];
            b = c->mod[index];
            if (pc_mod_same(&a, &b) && width == a.bits && d->opcode[1].scale == 1 &&
                ((a.kind == PC_MOD_HIGH && b.kind == PC_MOD_BASE) || (b.kind == PC_MOD_HIGH && a.kind == PC_MOD_BASE))) {
                result = a.kind == PC_MOD_HIGH ? a : b;
                if (result.unsigned_result || result.corrected || result.post_shift || !(result.multiplier & (UINT64_C(1) << (width - 1)))) return none;
                result.corrected = true;
                return result;
            }
            if (pc_mod_same(&a, &b) && a.divisor == b.divisor && a.unsigned_result == b.unsigned_result) {
                pc_mod_value left = pc_mod_multiple(a, 1, width), right = pc_mod_multiple(b, d->opcode[1].scale, width);
                if (left.kind && right.kind && left.factor <= UINT64_MAX - right.factor) {
                    left.factor += right.factor;
                    return left;
                }
            }
        } else if (index >= 0) return pc_mod_multiple(c->mod[index], d->opcode[1].scale, width);
        else if (base >= 0) return pc_mod_multiple(c->mod[base], 1, width);
        return none;
    }
    if (d->operand_count != 2) return none;
    a = pc_mod_read(c, d->opcode);
    b = pc_mod_read(c, d->opcode + 1);
    if ((d->name_id == CDISASM_X86_NAME_CMOVNS || d->name_id == CDISASM_X86_NAME_CMOVS) && c->comparison_valid && c->sign_test_comparison == c->comparison &&
        pc_mod_same(&a, &b) && pc_mod_same(&a, &c->sign_test)) {
        if (d->name_id == CDISASM_X86_NAME_CMOVNS && a.kind == PC_MOD_ROUND_CANDIDATE && b.kind == PC_MOD_BASE) {
            a.kind = PC_MOD_ADD;
            return a;
        }
        if (d->name_id == CDISASM_X86_NAME_CMOVS && b.kind == PC_MOD_ROUND_CANDIDATE && a.kind == PC_MOD_BASE) {
            b.kind = PC_MOD_ADD;
            return b;
        }
    }
    if (d->name_id == CDISASM_X86_NAME_MOV && b.kind && d->opcode[1].size == d->opcode[0].size) return b;
    if (d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
        unsigned shift = (unsigned)d->opcode[1].imm & (width == 64 ? 63 : 31);
        if (a.kind == PC_MOD_WIDE_PRODUCT && width == 64 && d->name_id == CDISASM_X86_NAME_SHR && shift == 63) {
            result = a;
            result.kind = PC_MOD_BIAS;
            result.power = 1;
        } else if (a.kind == PC_MOD_WIDE_PRODUCT && width == 64 &&
                   ((d->name_id == CDISASM_X86_NAME_SAR && shift >= 32) || (d->name_id == CDISASM_X86_NAME_SHR && shift == 32))) {
            result = a;
            result.kind = PC_MOD_HIGH;
            result.post_shift = shift - 32;
        } else if (a.kind == PC_MOD_DIFFERENCE && a.bits == width && d->name_id == CDISASM_X86_NAME_SHR && shift == 1) {
            result = a;
            result.kind = PC_MOD_HALF;
        } else if ((a.kind == PC_MOD_HIGH || (a.kind == PC_MOD_DIV && a.unsigned_result)) && a.bits == width &&
                   ((a.unsigned_result && d->name_id == CDISASM_X86_NAME_SHR) || (!a.unsigned_result && d->name_id == CDISASM_X86_NAME_SAR)) &&
                   a.post_shift + shift < width) {
            result = a;
            result.kind = PC_MOD_HIGH;
            result.post_shift += shift;
            if (result.unsigned_result) {
                result.divisor = pc_reciprocal_divisor(width, result.multiplier, result.post_shift, false, result.corrected, result.pre_shift);
                if (result.divisor) result.kind = PC_MOD_DIV;
            }
        } else if ((a.kind == PC_MOD_DIV || a.kind == PC_MOD_MULTIPLE) && d->name_id == CDISASM_X86_NAME_SHL && shift < width) {
            result = pc_mod_multiple(a, UINT64_C(1) << shift, width);
        } else if (a.kind == PC_MOD_BASE && a.bits == width && shift == width - 1 && (d->name_id == CDISASM_X86_NAME_SAR || d->name_id == CDISASM_X86_NAME_SHR)) {
            result = a;
            result.kind = d->name_id == CDISASM_X86_NAME_SAR ? PC_MOD_SIGN : PC_MOD_BIAS;
            result.power = 1;
        } else if ((a.kind == PC_MOD_BASE || a.kind == PC_MOD_PRESHIFT) && a.bits == width && d->name_id == CDISASM_X86_NAME_SHR && a.pre_shift + shift < width) {
            result = a;
            result.kind = PC_MOD_PRESHIFT;
            result.pre_shift += shift;
        } else if (a.kind == PC_MOD_SIGN && d->name_id == CDISASM_X86_NAME_SHR && shift > 1 && shift < width) {
            result = a;
            result.kind = PC_MOD_BIAS;
            result.power = width - shift;
        } else if (a.kind == PC_MOD_ADD && d->name_id == CDISASM_X86_NAME_AND && a.power < a.bits - 1 && a.power < width) {
            uint64_t mask = (UINT64_C(1) << a.power) - 1, imm = d->opcode[1].imm & pc_mask(width / 8);
            if (imm == mask) {
                result = a;
                result.kind = PC_MOD_MASK;
            } else if (width == a.bits && imm == (pc_mask(width / 8) ^ mask)) {
                result = a;
                result.kind = PC_MOD_ROUND;
            }
        }
    } else if (pc_mod_same(&a, &b)) {
        if (d->name_id == CDISASM_X86_NAME_ADD && width == a.bits &&
            ((a.kind == PC_MOD_HIGH && b.kind == PC_MOD_BIAS && b.power == 1) || (b.kind == PC_MOD_HIGH && a.kind == PC_MOD_BIAS && a.power == 1))) {
            pc_mod_value high = a.kind == PC_MOD_HIGH ? a : b, bias = a.kind == PC_MOD_BIAS ? a : b;
            if (high.unsigned_result || high.bits != 32 || !high.multiplier || high.multiplier != bias.multiplier) return none;
            high.divisor = pc_reciprocal_divisor(32, high.multiplier, high.post_shift, true, false, 0);
            if (!high.divisor) return none;
            high.kind = PC_MOD_DIV;
            high.width = width;
            return high;
        } else if (d->name_id == CDISASM_X86_NAME_SUB && width == a.bits && a.kind == PC_MOD_BASE && (b.kind == PC_MOD_HIGH || b.kind == PC_MOD_DIV) &&
                   b.unsigned_result && !b.pre_shift && !b.post_shift && !b.corrected) {
            result = b;
            result.kind = PC_MOD_DIFFERENCE;
        } else if (d->name_id == CDISASM_X86_NAME_ADD && width == a.bits &&
                   (((a.kind == PC_MOD_HIGH || a.kind == PC_MOD_DIV) && b.kind == PC_MOD_HALF) ||
                    ((b.kind == PC_MOD_HIGH || b.kind == PC_MOD_DIV) && a.kind == PC_MOD_HALF))) {
            pc_mod_value high = a.kind == PC_MOD_HALF ? b : a, half = a.kind == PC_MOD_HALF ? a : b;
            if (!high.unsigned_result || high.post_shift || high.corrected || high.multiplier != half.multiplier) return none;
            result = high;
            result.kind = PC_MOD_HIGH;
            result.corrected = true;
            result.post_shift = 1;
            result.divisor = 0;
        } else if (d->name_id == CDISASM_X86_NAME_ADD && width == a.bits &&
                   ((a.kind == PC_MOD_HIGH && b.kind == PC_MOD_BASE) || (b.kind == PC_MOD_HIGH && a.kind == PC_MOD_BASE))) {
            result = a.kind == PC_MOD_HIGH ? a : b;
            if (result.unsigned_result || result.corrected || result.post_shift || !(result.multiplier & (UINT64_C(1) << (width - 1)))) return none;
            result.corrected = true;
        } else if (d->name_id == CDISASM_X86_NAME_SUB && width == a.bits && a.kind == PC_MOD_HIGH && b.kind == PC_MOD_SIGN && !a.unsigned_result) {
            if ((a.multiplier & (UINT64_C(1) << (width - 1))) && !a.corrected) return none;
            result = a;
            result.divisor = pc_reciprocal_divisor(width, result.multiplier, result.post_shift, true, false, 0);
            if (!result.divisor) return none;
            result.kind = PC_MOD_DIV;
        } else if (d->name_id == CDISASM_X86_NAME_SUB && width == a.bits && a.kind == PC_MOD_BASE && b.kind == PC_MOD_MULTIPLE && b.factor == b.divisor) {
            result = b;
            result.kind = PC_MOD_REM;
        } else if ((d->name_id == CDISASM_X86_NAME_ADD || d->name_id == CDISASM_X86_NAME_SUB) && width == a.bits && (a.kind == PC_MOD_DIV || a.kind == PC_MOD_MULTIPLE) &&
                   (b.kind == PC_MOD_DIV || b.kind == PC_MOD_MULTIPLE) && a.divisor == b.divisor && a.unsigned_result == b.unsigned_result) {
            a = pc_mod_multiple(a, 1, width);
            b = pc_mod_multiple(b, 1, width);
            if (d->name_id == CDISASM_X86_NAME_ADD) {
                if (a.factor > UINT64_MAX - b.factor) return none;
                a.factor += b.factor;
            } else {
                if (a.factor <= b.factor) return none;
                a.factor -= b.factor;
            }
            result = a;
        } else if (d->name_id == CDISASM_X86_NAME_ADD && width == a.bits &&
                   ((a.kind == PC_MOD_BASE && b.kind == PC_MOD_BIAS) || (b.kind == PC_MOD_BASE && a.kind == PC_MOD_BIAS))) {
            result = a.kind == PC_MOD_BIAS ? a : b;
            result.kind = PC_MOD_ADD;
        } else if (d->name_id == CDISASM_X86_NAME_SUB && width == a.bits &&
                   ((a.kind == PC_MOD_MASK && b.kind == PC_MOD_BIAS && a.power == b.power) || (a.kind == PC_MOD_BASE && b.kind == PC_MOD_ROUND))) {
            result = a.kind == PC_MOD_BASE ? b : a;
            result.kind = PC_MOD_REM;
        }
    }
    if (result.kind && result.power >= result.bits - 1) return none;
    result.width = width;
    return result;
}
static void pc_mod_expression(const pc_mod_value *v, char *out, size_t size)
{
    snprintf(out, size, "((%sint%u_t)(%s) %c %sINT%u_C(%" PRIu64 "))", v->unsigned_result ? "u" : "", v->bits, v->base, v->kind == PC_MOD_DIV ? '/' : '%',
             v->unsigned_result ? "U" : "", v->bits, pc_mod_divisor(v));
}
/* Native typed memory is opt-in. Unaligned/abstract accesses retain helpers. */
static bool pc_typed_access(const pc_context *c, const cdisasm_opcode *p, char *out, size_t size, xxdecompiler_type_kind *type)
{
    int reg = pc_reg(p->base_reg);
    int64_t displacement = (int64_t)p->imm, offset;
    unsigned bytes;
    if (p->type != CDISASM_OPERAND_MEMORY || reg < 0 || p->segment_reg || !c->pointer[reg].type) return false;
    bytes = pc_scalar_bits(c->pointer[reg].type) / 8;
    if (p->size != bytes || (displacement > 0 && c->pointer[reg].offset > INT64_MAX - displacement) ||
        (displacement < 0 && c->pointer[reg].offset < INT64_MIN - displacement))
        return false;
    offset = c->pointer[reg].offset + displacement;
    if (offset % (int64_t)bytes) return false;
    if (p->index_reg) {
        int index = pc_reg(p->index_reg);
        if (index < 0 || p->scale != bytes || c->relative[index] || c->known[index] != UINT64_MAX) return false;
        /* Compute the byte displacement modulo 2^64 before interpreting its
         * sign. This also handles negative indices and discarded scale bits.
         * Division is exact because the scale and static offset are aligned. */
        int length =
            snprintf(out, size, "%s[(int64_t)((uint64_t)%s * %u + UINT64_C(0x%" PRIx64 ")) / %u]", c->pointer[reg].base, c->reg[index], bytes, (uint64_t)offset, bytes);
        if (length < 0 || (size_t)length >= size) return false;
    } else if (!offset) snprintf(out, size, "*%s", c->pointer[reg].base);
    else snprintf(out, size, "%s[%" PRId64 "]", c->pointer[reg].base, offset / (int64_t)bytes);
    *type = c->pointer[reg].type;
    return true;
}
static bool pc_absolute_address(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, uint64_t *address);
static uint64_t pc_global_extent(const xxdecompiler_pseudoc_global *g)
{
    if (!g->member_count) return (uint64_t)(pc_scalar_bits(g->type) / 8) * (g->element_count ? g->element_count : 1);
    if (g->member_count > 32 || !g->members) return 0;
    uint64_t size = 0;
    for (size_t i = 0; i < g->member_count; i++) size += pc_scalar_bits(g->members[i].type) / 8;
    return size;
}
/* Raw accesses wholly inside an explicitly bound structure use its object
 * representation. Unsigned character accesses permit unaligned and cross-field
 * operations without violating C aliasing or evaluating floating-point values. */
static bool pc_structure_bytes(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, char *out, size_t size, size_t *global_index)
{
    uint64_t address;
    if ((p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8) || !pc_absolute_address(c, d, p, &address)) return false;
    for (size_t i = 0; i < c->global_count; i++) {
        const xxdecompiler_pseudoc_global *g = c->globals + i;
        uint64_t extent = pc_global_extent(g);
        if (!g->member_count || address < g->address) continue;
        uint64_t offset = address - g->address;
        if (offset >= extent || p->size > extent - offset) continue;
        int length = snprintf(out, size, "((unsigned char *)&%s + %" PRIu64 ")", g->name, offset);
        if (length < 0 || (size_t)length >= size) return false;
        *global_index = i;
        return true;
    }
    return false;
}
/* Match a range containing at least two complete fields, with no offcuts. */
static const xxdecompiler_pseudoc_global *pc_structure_members(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, size_t *first, size_t *last)
{
    uint64_t address;
    if (!pc_absolute_address(c, d, p, &address)) return NULL;
    for (size_t i = 0; i < c->global_count; i++) {
        const xxdecompiler_pseudoc_global *g = c->globals + i;
        uint64_t extent = pc_global_extent(g), offset = 0, start;
        if (!g->member_count || address < g->address) continue;
        start = address - g->address;
        if (start >= extent || p->size > extent - start) continue;
        *first = 0;
        while (*first < g->member_count && offset < start) offset += pc_scalar_bits(g->members[(*first)++].type) / 8;
        if (offset != start) return NULL;
        *last = *first;
        while (*last < g->member_count && offset < start + p->size) offset += pc_scalar_bits(g->members[(*last)++].type) / 8;
        return offset == start + p->size && *last - *first >= 2 ? g : NULL;
    }
    return NULL;
}
static bool pc_structure_read(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, char *out, size_t size)
{
    size_t first, last;
    const xxdecompiler_pseudoc_global *g = pc_structure_members(c, d, p, &first, &last);
    if (!g) return false;
    size_t temporary = c->temporary++;
    unsigned consumed = 0;
    xdc_printf(&c->out, "    uint%u_t joined%zu = 0;\n", p->size * 8, temporary);
    for (size_t m = first; m < last; m++) {
        unsigned bytes = pc_scalar_bits(g->members[m].type) / 8;
        if (pc_float_bits(g->members[m].type)) {
            /* Reading an integer encoding must not evaluate a signaling NaN. */
            xdc_printf(&c->out,
                       "    for (unsigned joined_i=0; joined_i<%u; ++joined_i) joined%zu |= (uint%u_t)((uint64_t)((const unsigned char *)&%s.%s)[joined_i] << (8 * "
                       "(joined_i + %u)));\n",
                       bytes, temporary, p->size * 8, g->name, g->members[m].name, consumed);
        } else
            xdc_printf(&c->out, "    joined%zu |= (uint%u_t)((uint64_t)(uint%u_t)%s.%s << %u);\n", temporary, p->size * 8, bytes * 8, g->name, g->members[m].name,
                       consumed * 8);
        consumed += bytes;
    }
    snprintf(out, size, "joined%zu", temporary);
    c->used_globals |= UINT64_C(1) << (size_t)(g - c->globals);
    return true;
}
static bool pc_named_access(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, char *out, size_t size, xxdecompiler_type_kind *type,
                            size_t *global_index)
{
    uint64_t address;
    size_t i;
    *global_index = SIZE_MAX;
    if (pc_typed_access(c, p, out, size, type)) return true;
    if (!pc_absolute_address(c, d, p, &address)) return false;
    for (i = 0; i < c->global_count; i++) {
        const xxdecompiler_pseudoc_global *g = c->globals + i;
        if (g->member_count) {
            uint64_t offset = 0;
            for (size_t m = 0; m < g->member_count; m++) {
                unsigned bytes = pc_scalar_bits(g->members[m].type) / 8;
                if (address == g->address + offset && p->size == bytes) {
                    int length = snprintf(out, size, "%s.%s", g->name, g->members[m].name);
                    if (length < 0 || (size_t)length >= size) return false;
                    *type = g->members[m].type;
                    *global_index = i;
                    return true;
                }
                offset += bytes;
            }
            continue;
        }
        unsigned bytes = pc_scalar_bits(g->type) / 8;
        uint64_t count = g->element_count ? g->element_count : 1;
        if (bytes == p->size && address >= g->address && (address - g->address) % bytes == 0 && (address - g->address) / bytes < count) {
            int length = g->element_count ? snprintf(out, size, "%s[%" PRIu64 "]", g->name, (address - g->address) / bytes) : snprintf(out, size, "%s", g->name);
            if (length < 0 || (size_t)length >= size) return false;
            *type = g->type;
            *global_index = i;
            return true;
        }
    }
    return false;
}
static bool pc_global_name(const char *name)
{
    char *escaped;
    bool valid;
    static const char *const reserved[] = {"v",          "vx",         "fb",          "arg",        "frame",      "cf",          "zf",       "sf",
                                           "of",         "pf",         "cl",          "cr",         "cv",         "cm",          "ma",       "mb",
                                           "mp",         "mm",         "ml",          "mh",         "loop",       "pb",          "load_le",  "store_le",
                                           "int",        "uint",       "INT",         "UINT",       "intptr_t",   "uintptr_t",   "intmax_t", "uintmax_t",
                                           "INTPTR_MIN", "INTPTR_MAX", "UINTPTR_MAX", "INTMAX_MIN", "INTMAX_MAX", "UINTMAX_MAX", "INTMAX_C", "UINTMAX_C"};
    size_t i;
    if (!name || !*name || strlen(name) > 96) return false;
    for (i = 0; i < sizeof(reserved) / sizeof(*reserved); i++) {
        size_t length = strlen(reserved[i]);
        if (!strncmp(name, reserved[i], length)) {
            char suffix = name[length];
            /* Generated names use numbered suffixes, not arbitrary words such as argv_test. */
            if (!suffix || suffix == '_' || (suffix >= '0' && suffix <= '9')) return false;
        }
    }
    escaped = xdc_identifier(name, XXDECOMPILER_C);
    if (!escaped) return false;
    valid = !strcmp(escaped, name);
    free(escaped);
    return valid;
}
static bool pc_display_identity(const char *name)
{
    if (!xdc_name_valid(name, false)) return false;
    for (const char *part = name; *part;) {
        const char *end = strstr(part, "::");
        size_t length = end ? (size_t)(end - part) : strlen(part);
        char component[XDC_NAME_LIMIT + 1];
        memcpy(component, part, length);
        component[length] = 0;
        if (!pc_global_name(component)) return false;
        if (!end) break;
        part = end + 2;
    }
    return true;
}
/* Emit declarations in their owning namespace. References are separately
 * resolved in the function environment; declarations never use shortened names. */
static unsigned pc_display_namespace(xdc_buffer *out, const char *identity, const char **leaf)
{
    unsigned depth = 0;
    const char *part = identity, *end;
    while ((end = strstr(part, "::")) != NULL) {
        xdc_printf(out, "namespace %.*s { ", (int)(end - part), part);
        depth++;
        part = end + 2;
    }
    *leaf = part;
    return depth;
}
static void pc_display_close(xdc_buffer *out, unsigned depth)
{
    while (depth--) xdc_append(out, " }");
    xdc_append(out, "\n");
}
static void pc_display_type(xdc_buffer *out, xxdecompiler_type_kind type)
{
    if (type == XXDECOMPILER_TYPE_VOID) xdc_append(out, "void");
    else if (type == XXDECOMPILER_TYPE_BOOL) xdc_append(out, "bool");
    else xdc_printf(out, "%sint%u", pc_type_signed(type) ? "" : "u", pc_type_bits(type) / 8);
}
static bool pc_display_bind(pc_context *c, const xxdecompiler_pseudoc_function *f)
{
    const char *symbols[129], *locals[16];
    size_t count = 0;
    if (!f->name || !xdc_name_in_scope(f->name, f->display_scope) || !pc_display_identity(f->name) || f->callee_count) return false;
    if (f->returns_value && (f->return_type <= XXDECOMPILER_TYPE_BOOL || !pc_type_bits(f->return_type))) return false;
    symbols[count++] = f->name;
    for (size_t i = 0; i < f->global_count; i++) {
        const xxdecompiler_pseudoc_global *g = f->globals + i;
        if (!pc_display_identity(g->name) || g->type <= XXDECOMPILER_TYPE_BOOL || !pc_type_bits(g->type) || g->member_count) return false;
        symbols[count++] = g->name;
    }
    for (size_t i = 0; i < f->parameter_count; i++) {
        const xxdecompiler_pseudoc_parameter *p = f->parameters + i;
        if (!pc_global_name(p->name) || !xdc_name_valid(p->name, false) || strstr(p->name, "::") || p->type <= XXDECOMPILER_TYPE_BOOL || !pc_type_bits(p->type) ||
            p->pointee_type || p->stack_offset || p->reg >= 16)
            return false;
        locals[i] = p->name;
    }
    xdc_name_environment env = {f->display_scope, symbols, count, locals, f->parameter_count};
    if (!xdc_name_environment_valid(&env)) return false;
    for (size_t i = 0; i < f->global_count; i++) {
        if (!xdc_name_reference(&env, f->globals[i].name, c->global_names[i], sizeof(c->global_names[i]))) return false;
        c->display_globals[i] = f->globals[i];
        c->display_globals[i].name = c->global_names[i];
    }
    c->globals = c->display_globals;
    c->parameters = f->parameters;
    c->parameter_count = f->parameter_count;
    return true;
}
static pc_pointer pc_next_pointer(const pc_context *c, const cdisasm_instruction *d)
{
    pc_pointer none = {0}, value = {0};
    int reg;
    int64_t delta = 0;
    if (d->name_id == CDISASM_X86_NAME_LEA && (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return none;
    if (d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || d->opcode[0].size != 8) return none;
    if (d->name_id == CDISASM_X86_NAME_MOV && d->opcode[1].type == CDISASM_OPERAND_REGISTER && d->opcode[1].size == 8) {
        reg = pc_reg(d->opcode[1].reg);
        return reg >= 0 ? c->pointer[reg] : none;
    }
    if ((d->name_id == CDISASM_X86_NAME_ADD || d->name_id == CDISASM_X86_NAME_SUB) && d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
        reg = pc_reg(d->opcode[0].reg);
        if (reg < 0) return none;
        value = c->pointer[reg];
        delta = (int64_t)d->opcode[1].imm;
        if (d->name_id == CDISASM_X86_NAME_SUB) {
            if (delta == INT64_MIN) return none;
            delta = -delta;
        }
    } else if (d->name_id == CDISASM_X86_NAME_LEA && d->opcode[1].type == CDISASM_OPERAND_MEMORY && !d->opcode[1].index_reg && !d->opcode[1].segment_reg) {
        reg = pc_reg(d->opcode[1].base_reg);
        if (reg < 0) return none;
        value = c->pointer[reg];
        delta = (int64_t)d->opcode[1].imm;
    } else return none;
    if (!value.type || (delta > 0 && value.offset > INT64_MAX - delta) || (delta < 0 && value.offset < INT64_MIN - delta)) return none;
    value.offset += delta;
    return value;
}
static void pc_use_identity_base(pc_mod_value *value)
{
    _Static_assert(sizeof(value->identity) <= sizeof(value->base), "base must hold the full identity");
    memcpy(value->base, value->identity, strlen(value->identity) + 1);
    value->memory_base = false;
}
static void pc_memory_barrier(pc_context *c)
{
    size_t i;
    /* Display atoms denote current memory. A call/unknown write invalidates
     * those expressions rather than substituting a later load for a snapshot. */
    for (i = 0; i < 16 + PC_STACK_VALUES; i++) {
        pc_display_value *value = i < 16 ? c->display + i : &c->stack_values[i - 16].display;
        for (unsigned j = 0; j < value->count; j++)
            if (value->terms[j].atom >= 16) {
                memset(value, 0, sizeof(*value));
                break;
            }
    }
    for (i = 0; i < 16; i++)
        if (c->mod[i].memory_base) {
            pc_use_identity_base(&c->mod[i]);
            c->mod[i].base_signed = false;
        }
}
/* Stores at disjoint constant offsets from the same pointer cannot change a
 * saved load. Different pointer parameters may alias, regardless of C type. */
static void pc_store_barrier(pc_context *c, const cdisasm_opcode *p)
{
    int reg = pc_reg(p->base_reg);
    int64_t displacement = (int64_t)p->imm, offset = 0;
    bool known = p->type == CDISASM_OPERAND_MEMORY && reg >= 0 && !p->index_reg && !p->segment_reg && c->pointer[reg].type;
    size_t i;
    if (known) {
        int64_t base = c->pointer[reg].offset;
        if ((displacement > 0 && base > INT64_MAX - displacement) || (displacement < 0 && base < INT64_MIN - displacement)) known = false;
        else offset = base + displacement;
    }
    for (i = 0; i < 16; i++)
        if (c->mod[i].memory_base) {
            pc_mod_value *v = c->mod + i;
            if (known && !strcmp(v->memory_origin, c->pointer[reg].base)) {
                if (offset >= v->memory_offset && (uint64_t)offset - (uint64_t)v->memory_offset >= v->bits / 8) continue;
                if (offset < v->memory_offset && (uint64_t)v->memory_offset - (uint64_t)offset >= p->size) continue;
            }
            pc_use_identity_base(v);
            v->base_signed = false;
        }
}
static bool pc_frame_range(int64_t offset, unsigned size, size_t *index)
{
    if (offset < -PC_FRAME_ORIGIN || (offset < 0 ? size > (uint64_t)-offset : offset < 8 || offset >= PC_FRAME_ORIGIN || size > PC_FRAME_ORIGIN - (uint64_t)offset))
        return false;
    *index = (size_t)(PC_FRAME_ORIGIN + offset);
    return true;
}
static bool pc_frame_operand(pc_context *c, const cdisasm_opcode *p, int64_t *offset)
{
    int reg = pc_reg(p->base_reg);
    int64_t displacement = (int64_t)p->imm;
    if (reg < 0 || !c->relative[reg] || p->index_reg || p->segment_reg) return false;
    if (displacement < -PC_FRAME_ORIGIN || displacement > PC_FRAME_ORIGIN) return false;
    *offset = c->offset[reg] + displacement;
    if (*offset >= 0) {
        if (*offset >= PC_FRAME_ORIGIN || p->size > PC_FRAME_ORIGIN - (uint64_t)*offset) return false;
        for (unsigned i = 0; i < p->size; i++)
            if (!c->argument_bytes[*offset + i]) return false;
    }
    return true;
}
static bool pc_stack_constant_byte(const pc_context *c, size_t index, uint8_t *value)
{
    for (size_t i = 0; i < PC_STACK_VALUES; i++) {
        const pc_stack_value *part = c->stack_values + i;
        if (part->is_constant && part->size <= 8 && index >= part->index && index - part->index < part->size) {
            *value = (uint8_t)(part->constant >> ((index - part->index) * 8));
            return true;
        }
    }
    return false;
}
static pc_stack_value pc_value_read(pc_context *c, const cdisasm_opcode *p)
{
    pc_stack_value v = {0};
    int reg = pc_reg(p->reg);
    size_t i, index;
    int64_t offset;
    if (p->type == CDISASM_OPERAND_REGISTER && reg >= 0 && !c->relative[reg]) {
        if (p->size == 8) v.pointer = c->pointer[reg];
        if (!pc_shift(p->reg) && c->symbol_bits[reg] == p->size * 8) {
            snprintf(v.symbol, sizeof(v.symbol), "%s", c->symbol[reg]);
            v.bits = c->symbol_bits[reg];
            v.is_signed = c->symbol_signed[reg];
        }
        if (!pc_shift(p->reg) && c->display[reg].bits == p->size * 8) v.display = c->display[reg];
        v.is_constant = c->is_constant[reg];
        v.constant = (c->constant[reg] >> pc_shift(p->reg)) & pc_mask(p->size);
    } else if (p->type == CDISASM_OPERAND_IMMEDIATE) {
        v.is_constant = true;
        v.constant = p->imm & pc_mask(p->size);
    } else if (p->type == CDISASM_OPERAND_MEMORY && pc_frame_operand(c, p, &offset) && pc_frame_range(offset, p->size, &index)) {
        for (i = 0; i < PC_STACK_VALUES; i++)
            if (c->stack_values[i].size == p->size && c->stack_values[i].index == index) return c->stack_values[i];
        /* Assemble only complete byte coverage by immutable constant spills.
         * This handles offcut loads and adjacent stores without promoting a
         * symbol, pointer, or an uninitialized gap into a constant. */
        if (p->size <= 8) {
            uint64_t value = 0;
            for (unsigned byte = 0; byte < p->size; byte++) {
                uint8_t part;
                if (!pc_stack_constant_byte(c, index + byte, &part)) return v;
                value |= (uint64_t)part << (byte * 8);
            }
            v.is_constant = true;
            v.constant = value;
        }
    }
    return v;
}
/* A small modular expression domain, independent of printed temporary names.
 * Only exact-width scalar copies, additions and constant left shifts enter it. */
static pc_display_value pc_display_read(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, unsigned bits)
{
    pc_display_value none = {0};
    uint64_t address;
    if (!c->display_names || c->display_blocked || !bits || bits > 64) return none;
    if (p->type == CDISASM_OPERAND_IMMEDIATE) {
        none.bits = bits;
        none.constant = p->imm & pc_mask(bits / 8);
        return none;
    }
    if (p->size * 8 != bits) return none;
    pc_stack_value saved = pc_value_read(c, p);
    if (saved.display.bits == bits) return saved.display;
    if (saved.is_constant) {
        none.bits = bits;
        none.constant = saved.constant & pc_mask(bits / 8);
        return none;
    }
    if (p->type == CDISASM_OPERAND_MEMORY && pc_absolute_address(c, d, p, &address)) {
        for (size_t i = 0; i < c->global_count; i++) {
            const xxdecompiler_pseudoc_global *g = c->globals + i;
            if (g->address == address && !g->element_count && !g->member_count && pc_type_bits(g->type) == bits) {
                none.bits = bits;
                none.count = 1;
                none.terms[0].atom = 16 + (unsigned)i;
                none.terms[0].factor = 1;
                return none;
            }
        }
    }
    return none;
}
static pc_display_value pc_display_next(pc_context *c, const cdisasm_instruction *d)
{
    pc_display_value none = {0}, a, b;
    unsigned bits = d->opcode[0].size * 8;
    if (!c->display_names || d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || pc_shift(d->opcode[0].reg)) return none;
    b = pc_display_read(c, d, d->opcode + 1, bits);
    if (d->name_id == CDISASM_X86_NAME_MOV || d->name_id == CDISASM_X86_NAME_MOVABS) return b;
    a = pc_display_read(c, d, d->opcode, bits);
    if (!a.bits || !b.bits) return none;
    uint64_t mask = pc_mask(bits / 8);
    if (d->name_id == CDISASM_X86_NAME_SHL && !b.count) {
        unsigned shift = (unsigned)b.constant & (bits == 64 ? 63 : 31);
        if (shift >= bits) return none;
        a.constant = (a.constant << shift) & mask;
        for (unsigned i = 0; i < a.count; i++) a.terms[i].factor = (a.terms[i].factor << shift) & mask;
        return a;
    }
    if (d->name_id != CDISASM_X86_NAME_ADD && d->name_id != CDISASM_X86_NAME_SUB) return none;
    bool subtract = d->name_id == CDISASM_X86_NAME_SUB;
    a.constant = (a.constant + (subtract ? 0 - b.constant : b.constant)) & mask;
    for (unsigned i = 0; i < b.count; i++) {
        unsigned j;
        for (j = 0; j < a.count; j++)
            if (a.terms[j].atom == b.terms[i].atom) break;
        if (j == a.count) {
            if (a.count == 4) return none;
            a.terms[j].atom = b.terms[i].atom;
            a.terms[j].factor = 0;
            a.count++;
        }
        a.terms[j].factor = (a.terms[j].factor + (subtract ? 0 - b.terms[i].factor : b.terms[i].factor)) & mask;
    }
    return a;
}
static bool pc_display_render(pc_context *c, const pc_display_value *v, xxdecompiler_type_kind type, char *out, size_t size)
{
    if (!c->display_names || c->display_blocked || v->bits != pc_type_bits(type) || !size) return false;
    bool is_signed = pc_type_signed(type);
    size_t used = 0;
    out[0] = 0;
    for (unsigned i = 0; i < v->count; i++) {
        unsigned atom = v->terms[i].atom;
        uint64_t factor = v->terms[i].factor;
        const char *name;
        xxdecompiler_type_kind atom_type;
        if (!factor) continue;
        if (atom < 16) {
            if (atom >= c->parameter_count) return false;
            name = c->parameters[atom].name;
            atom_type = c->parameters[atom].type;
        } else {
            atom -= 16;
            if (atom >= c->global_count) return false;
            name = c->globals[atom].name;
            atom_type = c->globals[atom].type;
        }
        if (pc_type_signed(atom_type) != is_signed || pc_type_bits(atom_type) != v->bits) return false;
        /* Large/negative coefficients need explicit modular casts; retain the
         * executable temporary until a general typed expression renderer exists. */
        if (factor > (UINT64_C(1) << (v->bits - 1)) - 1) return false;
        int n = factor == 1 ? snprintf(out + used, size - used, "%s%s", used ? " + " : "", name)
                            : snprintf(out + used, size - used, "%s%s * %" PRIu64, used ? " + " : "", name, factor);
        if (n < 0 || (size_t)n >= size - used) return false;
        used += (size_t)n;
    }
    if (v->constant || !used) {
        uint64_t value = v->constant;
        bool negative = is_signed && (value & (UINT64_C(1) << (v->bits - 1)));
        if (negative) value = (0 - value) & pc_mask(v->bits / 8);
        int n = snprintf(out + used, size - used, "%s%" PRIu64, used ? (negative ? " - " : " + ") : (negative ? "-" : ""), value);
        if (n < 0 || (size_t)n >= size - used) return false;
    }
    return true;
}
static void pc_display_clear(pc_context *c)
{
    /* Existing CFG joins do not meet this optional expression domain. Once a
     * branch/unknown operation is reached, keep executable temporaries for the
     * remaining function rather than rebuilding branch-local display facts. */
    c->display_blocked = true;
    memset(c->display, 0, sizeof(c->display));
    for (size_t i = 0; i < PC_STACK_VALUES; i++) memset(&c->stack_values[i].display, 0, sizeof(c->stack_values[i].display));
}
static bool pc_constant_binary_name(unsigned name)
{
    return name == CDISASM_X86_NAME_ADD || name == CDISASM_X86_NAME_SUB || name == CDISASM_X86_NAME_AND || name == CDISASM_X86_NAME_OR || name == CDISASM_X86_NAME_XOR ||
           name == CDISASM_X86_NAME_IMUL;
}
/* Modular arithmetic facts, captured before destination writes. No host signed overflow. */
static pc_stack_value pc_constant_binary(pc_context *c, const cdisasm_instruction *d)
{
    pc_stack_value result = {0}, a = pc_value_read(c, d->opcode), b = pc_value_read(c, d->opcode + 1);
    uint64_t mask = pc_mask(d->opcode[0].size), value = 0;
    bool known = false;
    /* Decoder immediates are already sign-extended to their arithmetic value. */
    if (d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) b.constant = d->opcode[1].imm & mask;
    if (a.is_constant && b.is_constant) {
        known = true;
        switch (d->name_id) {
            case CDISASM_X86_NAME_ADD: value = a.constant + b.constant; break;
            case CDISASM_X86_NAME_SUB: value = a.constant - b.constant; break;
            case CDISASM_X86_NAME_AND: value = a.constant & b.constant; break;
            case CDISASM_X86_NAME_OR: value = a.constant | b.constant; break;
            case CDISASM_X86_NAME_XOR: value = a.constant ^ b.constant; break;
            case CDISASM_X86_NAME_IMUL: value = a.constant * b.constant; break;
            default: known = false;
        }
    } else if ((d->name_id == CDISASM_X86_NAME_XOR || d->name_id == CDISASM_X86_NAME_SUB) && d->opcode[1].type == CDISASM_OPERAND_REGISTER &&
               d->opcode[0].reg == d->opcode[1].reg)
        known = true;
    else if (d->name_id == CDISASM_X86_NAME_AND && ((a.is_constant && !a.constant) || (b.is_constant && !b.constant))) known = true;
    else if (d->name_id == CDISASM_X86_NAME_OR && ((a.is_constant && a.constant == mask) || (b.is_constant && b.constant == mask))) {
        known = true;
        value = mask;
    }
    if (known) {
        result.is_constant = true;
        result.constant = value & mask;
    } else if (d->name_id == CDISASM_X86_NAME_ADD) {
        if (a.is_constant && !a.constant) result = b;
        else if (b.is_constant && !b.constant) result = a;
    }
    return result;
}
static void pc_stack_invalidate(pc_context *c, size_t index, unsigned size)
{
    size_t i;
    for (i = 0; i < PC_STACK_VALUES; i++) {
        pc_stack_value *v = c->stack_values + i;
        if (v->size && index < v->index + v->size && v->index < index + size) {
            pc_stack_value old = *v;
            memset(v, 0, sizeof(*v));
            /* Preserve only unaffected constant bytes. Fragmented symbols and
             * pointers cannot keep their original type/provenance. If bounded
             * storage is exhausted, dropping a fragment is conservative. */
            if (old.is_constant && old.size <= 8) {
                size_t end = old.index + old.size, cut_end = index + size;
                if (old.index < index) {
                    v->index = old.index;
                    v->size = (unsigned)(index - old.index);
                    v->is_constant = true;
                    v->constant = old.constant & pc_mask(v->size);
                }
                if (cut_end < end) {
                    size_t slot = i;
                    if (v->size)
                        for (slot = 0; slot < PC_STACK_VALUES && c->stack_values[slot].size; slot++);
                    if (slot < PC_STACK_VALUES) {
                        pc_stack_value *right = c->stack_values + slot;
                        memset(right, 0, sizeof(*right));
                        right->index = cut_end;
                        right->size = (unsigned)(end - cut_end);
                        right->is_constant = true;
                        right->constant = (old.constant >> ((cut_end - old.index) * 8)) & pc_mask(right->size);
                    }
                }
            }
        }
    }
}
static void pc_stack_merge(pc_context *c, const pc_context *other)
{
    size_t i, j;
    uint8_t common_bytes[PC_FRAME_BYTES] = {0}, common_known[PC_FRAME_BYTES] = {0};
    /* Meet constant bytes independently of spill sizes or slot allocation.
     * Collect before mutating either path's descriptions. */
    for (i = 0; i < PC_STACK_VALUES; i++) {
        const pc_stack_value *part = c->stack_values + i;
        if (!part->is_constant || part->size > 8) continue;
        for (unsigned byte = 0; byte < part->size; byte++) {
            size_t index = part->index + byte;
            uint8_t right, left = (uint8_t)(part->constant >> (byte * 8));
            if (index < PC_FRAME_BYTES && pc_stack_constant_byte(other, index, &right) && left == right) {
                common_known[index] = 1;
                common_bytes[index] = left;
            }
        }
    }
    for (i = 0; i < PC_STACK_VALUES; i++)
        if (c->stack_values[i].size) {
            for (j = 0; j < PC_STACK_VALUES; j++)
                if (!memcmp(c->stack_values + i, other->stack_values + j, sizeof(pc_stack_value))) break;
            if (j == PC_STACK_VALUES) {
                pc_stack_value common = c->stack_values[i];
                bool found = false;
                common.is_constant = false;
                common.constant = 0;
                if (common.symbol[0])
                    for (j = 0; j < PC_STACK_VALUES; j++) {
                        pc_stack_value candidate = other->stack_values[j];
                        candidate.is_constant = false;
                        candidate.constant = 0;
                        if (!memcmp(&common, &candidate, sizeof(common))) {
                            found = true;
                            break;
                        }
                    }
                if (found) c->stack_values[i] = common;
                else memset(c->stack_values + i, 0, sizeof(pc_stack_value));
            }
        }
    /* Existing exact symbol/pointer records take priority in the bounded table. */
    for (i = 0; i < PC_STACK_VALUES; i++)
        if (c->stack_values[i].is_constant) {
            const pc_stack_value *part = c->stack_values + i;
            for (unsigned byte = 0; byte < part->size && part->index + byte < PC_FRAME_BYTES; byte++) common_known[part->index + byte] = 0;
        }
    for (size_t index = 0; index < PC_FRAME_BYTES;) {
        if (!common_known[index]) {
            index++;
            continue;
        }
        for (i = 0; i < PC_STACK_VALUES && c->stack_values[i].size; i++);
        if (i == PC_STACK_VALUES) break; /* Loss of precision, never guessed data. */
        pc_stack_value *part = c->stack_values + i;
        memset(part, 0, sizeof(*part));
        part->index = index;
        part->is_constant = true;
        while (index < PC_FRAME_BYTES && common_known[index] && part->size < 8) {
            part->constant |= (uint64_t)common_bytes[index++] << (part->size * 8);
            part->size++;
        }
    }
}
/* Only exact-width spilled copies of an immutable parameter gain a constant.
 * Join intersections and overlapping writes discard this path-specific fact. */
static void pc_assume_equal(pc_context *c)
{
    size_t i;
    if (!c->comparison_valid || c->equality_comparison != c->comparison || !c->equality.symbol[0]) return;
    for (i = 0; i < PC_STACK_VALUES; i++) {
        pc_stack_value *v = c->stack_values + i;
        if (v->size && v->bits == c->equality.bits && !strcmp(v->symbol, c->equality.symbol)) {
            v->is_constant = true;
            v->constant = c->equality.constant;
        }
    }
}
static bool pc_frame_initialized(pc_context *c, const cdisasm_opcode *p)
{
    int reg = pc_reg(p->base_reg);
    int64_t offset;
    size_t index, i;
    if (reg < 0 || !c->relative[reg]) return true;
    if (!pc_frame_operand(c, p, &offset) || !pc_frame_range(offset, p->size, &index)) return false;
    for (i = 0; i < p->size; i++)
        if (c->initialized[index + i] != UINT8_MAX) {
            pc_detail_stage(&c->failure, "dataflow", "undefined-input");
            return false;
        }
    return true;
}
static bool pc_frame_store(pc_context *c, const cdisasm_opcode *p)
{
    int reg = pc_reg(p->base_reg);
    int64_t offset;
    size_t index, i;
    if (reg < 0 || !c->relative[reg]) return true;
    if (!pc_frame_operand(c, p, &offset) || !pc_frame_range(offset, p->size, &index)) return false;
    pc_stack_invalidate(c, index, p->size);
    for (i = 0; i < p->size; i++) {
        c->initialized[index + i] = UINT8_MAX;
        c->saved[(index + i) / 8].active = false;
    }
    return true;
}
static bool pc_address(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, char *out, size_t n)
{
    const char *base = "0", *index = "0";
    char rip[40];
    int r;
    bool lea = d->name_id == CDISASM_X86_NAME_LEA;
    unsigned bytes = 8, index_shift = 0;
    uint64_t required, index_required;
    if (!lea && (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return false;
    if (!lea && p->segment_reg) {
        cdisasm_opcode flat = *p;
        char address[200];
        const char *segment;
        int length;
        if (!c->segment_bases) return false;
        if (p->segment_reg == CDISASM_X86_REG_FS) segment = "fs";
        else if (p->segment_reg == CDISASM_X86_REG_GS) segment = "gs";
        else return false;
        /* Host frame pointers cannot stand in for guest stack offsets. */
        r = pc_reg(p->base_reg);
        if (r >= 0 && c->relative[r]) return false;
        r = pc_reg(p->index_reg);
        if (r >= 0 && c->relative[r]) return false;
        flat.segment_reg = 0;
        if (!pc_address(c, d, &flat, address, sizeof(address))) return false;
        length = snprintf(out, n, "(load_le_%s_base() + (%s))", segment, address);
        return length >= 0 && (size_t)length < n;
    }
    if (lea) {
        bytes = d->opcode[0].size;
        if (bytes != 2 && bytes != 4 && bytes != 8) return false;
        if ((d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) && bytes > 4) bytes = 4;
    }
    required = pc_mask(bytes);
    index_required = required;
    /* Multiplication by the SIB scale discards that many high index bits. */
    if (lea && p->index_reg) {
        if (p->scale != 1 && p->scale != 2 && p->scale != 4 && p->scale != 8) return false;
        for (unsigned scale = p->scale; scale > 1; scale >>= 1) index_shift++;
        index_required >>= index_shift;
    }
    r = pc_reg(p->base_reg);
    if (r >= 0 && c->relative[r]) {
        int64_t offset;
        size_t index;
        /* A truncated guest stack address cannot be represented by a host pointer. */
        if (lea && bytes != 8) return false;
        if (!pc_frame_operand(c, p, &offset) || !pc_frame_range(offset, p->size, &index) || (lea && offset >= 0)) return false;
        snprintf(out, n, "(uint64_t)(uintptr_t)&frame[%zu]", index);
        return true;
    }
    if (p->base_reg == CDISASM_X86_REG_RIP || (lea && p->base_reg == CDISASM_X86_REG_EIP)) {
        snprintf(rip, sizeof(rip), "UINT64_C(0x%" PRIx64 ")", d->address + d->opcode_size);
        base = rip;
    } else if (p->base_reg) {
        r = pc_reg(p->base_reg);
        if (r < 0) return false;
        if ((c->known[r] & required) != required) {
            pc_detail_input(&c->failure, (unsigned)r, required, c->known[r]);
            return false;
        }
        base = c->reg[r];
    }
    if (p->index_reg) {
        r = pc_reg(p->index_reg);
        if (r < 0) return false;
        if ((c->known[r] & index_required) != index_required) {
            pc_detail_input(&c->failure, (unsigned)r, index_required, c->known[r]);
            return false;
        }
        index = c->reg[r];
    }
    snprintf(out, n, "(uint%u_t)(%s + %s * %u + UINT64_C(0x%" PRIx64 "))", bytes * 8, base, index, p->scale, p->imm);
    return true;
}
static bool pc_absolute_address(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, uint64_t *address)
{
    if (p->type != CDISASM_OPERAND_MEMORY || p->segment_reg || (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return false;
    uint64_t value = p->imm;
    if (p->base_reg == CDISASM_X86_REG_RIP) value += d->address + d->opcode_size;
    else if (p->base_reg) {
        int reg = pc_reg(p->base_reg);
        if (reg < 0 || c->relative[reg] || !c->is_constant[reg] || c->known[reg] != UINT64_MAX) return false;
        value += c->constant[reg];
    }
    if (p->index_reg) {
        int reg = pc_reg(p->index_reg);
        if (reg < 0 || c->relative[reg] || !c->is_constant[reg] || c->known[reg] != UINT64_MAX) return false;
        value += c->constant[reg] * p->scale;
    }
    *address = value;
    return true;
}
static bool pc_readonly_value(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, uint64_t *value)
{
    uint64_t address;
    if ((p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8) || !pc_absolute_address(c, d, p, &address)) return false;
    for (size_t i = 0; i < c->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = c->readonly_regions + i;
        if (address < region->address || address - region->address >= region->size) continue;
        size_t offset = (size_t)(address - region->address);
        if (p->size > region->size - offset) return false;
        *value = 0;
        for (unsigned j = 0; j < p->size; j++) *value |= (uint64_t)region->data[offset + j] << (8 * j);
        return true;
    }
    return false;
}
static bool pc_readonly_store(const pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p)
{
    uint64_t address;
    if (!pc_absolute_address(c, d, p, &address)) return false;
    for (size_t i = 0; i < c->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = c->readonly_regions + i;
        /* Modular address arithmetic also catches writes wrapping at UINT64_MAX. */
        for (unsigned j = 0; j < p->size; j++)
            if (address + j >= region->address && address + j - region->address < region->size) return true;
    }
    return false;
}
static bool pc_read(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, char *out, size_t n)
{
    int r;
    char address[200];
    if (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8) return false;
    if (p->type == CDISASM_OPERAND_IMMEDIATE) snprintf(out, n, "UINT64_C(0x%" PRIx64 ")", p->imm);
    else if (p->type == CDISASM_OPERAND_REGISTER) {
        uint64_t mask = pc_mask(p->size) << pc_shift(p->reg);
        r = pc_reg(p->reg);
        if (r < 0) return false;
        if ((c->known[r] & mask) != mask) {
            pc_detail_input(&c->failure, (unsigned)r, mask, c->known[r]);
            return false;
        }
        if ((c->mod[r].kind == PC_MOD_REM || c->mod[r].kind == PC_MOD_DIV) && c->mod[r].bits == p->size * 8 && !pc_shift(p->reg)) {
            char remainder[240];
            pc_mod_expression(c->mod + r, remainder, sizeof(remainder));
            snprintf(out, n, "(uint%u_t)%s", p->size * 8, remainder);
        } else snprintf(out, n, "(uint%u_t)(%s >> %u)", p->size * 8, c->reg[r], pc_shift(p->reg));
    } else if (p->type == CDISASM_OPERAND_MEMORY) {
        if (!pc_frame_initialized(c, p) || !pc_address(c, d, p, address, sizeof(address))) return false;
        uint64_t value;
        if (pc_readonly_value(c, d, p, &value)) {
            snprintf(out, n, "UINT64_C(0x%" PRIx64 ")", value);
            return true;
        }
        {
            pc_stack_value v = pc_value_read(c, p);
            if (v.is_constant) {
                snprintf(out, n, "UINT64_C(0x%" PRIx64 ")", v.constant);
                return true;
            }
            if (v.symbol[0]) {
                snprintf(out, n, "(uint%u_t)(%s)", p->size * 8, v.symbol);
                return true;
            }
        }

        {
            char access[180];
            xxdecompiler_type_kind type;
            size_t global_index = SIZE_MAX;
            if (pc_named_access(c, d, p, access, sizeof(access), &type, &global_index)) {
                if (global_index != SIZE_MAX) c->used_globals |= UINT64_C(1) << global_index;
                if (pc_float_bits(type)) {
                    /* Copy object representation: integer instructions may read IEEE
                     * encodings, including signaling NaNs, without numeric conversion. */
                    size_t temporary = c->temporary++;
                    xdc_printf(
                        &c->out,
                        "    uint%u_t fb%zu; for (unsigned fb_i=0; fb_i<sizeof fb%zu; ++fb_i) ((unsigned char *)&fb%zu)[fb_i]=((const unsigned char *)&%s)[fb_i];\n",
                        p->size * 8, temporary, temporary, temporary, access);
                    snprintf(out, n, "fb%zu", temporary);
                } else snprintf(out, n, "(uint%u_t)(%s)", p->size * 8, access);
            } else if (pc_structure_read(c, d, p, out, n)) {
                /* The complete source is snapshotted before subsequent writes. */
            } else if (pc_structure_bytes(c, d, p, access, sizeof(access), &global_index)) {
                c->used_globals |= UINT64_C(1) << global_index;
                size_t temporary = c->temporary++;
                xdc_printf(&c->out, "    uint%u_t fb%zu = 0; for (unsigned fb_i=0; fb_i<%u; ++fb_i) fb%zu |= (uint%u_t)((uint64_t)%s[fb_i] << (8 * fb_i));\n",
                           p->size * 8, temporary, p->size, temporary, p->size * 8, access);
                snprintf(out, n, "fb%zu", temporary);
            } else snprintf(out, n, "load_le%u(%s)", p->size * 8, address);
        }

    } else return false;
    return true;
}
/* Keep track of defined bits through operations that discard unknown bits.
 * Placeholder zero bits are never allowed to reach an observable read/store. */
static bool pc_read_partial(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, char *out, size_t n, uint64_t *defined)
{
    int reg;
    if (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8) return false;
    if (p->type == CDISASM_OPERAND_MEMORY) {
        int64_t offset;
        size_t index, i;
        char address[200];
        if (pc_frame_operand(c, p, &offset)) {
            if (!pc_frame_range(offset, p->size, &index) || !pc_address(c, d, p, address, sizeof(address))) return false;
            *defined = 0;
            for (i = 0; i < p->size; i++) {
                /* Saved symbolic addresses are not integer bit patterns. */
                if (c->saved[(index + i) / 8].active && c->saved[(index + i) / 8].relative) return false;
                *defined |= (uint64_t)c->initialized[index + i] << (8 * i);
            }
            snprintf(out, n, "load_le%u(%s)", p->size * 8, address);
            return true;
        }
    }
    if (p->type != CDISASM_OPERAND_REGISTER) {
        *defined = p->type == CDISASM_OPERAND_IMMEDIATE ? UINT64_MAX : pc_mask(p->size);
        return pc_read(c, d, p, out, n);
    }
    reg = pc_reg(p->reg);
    if (reg < 0) return false;
    *defined = (c->known[reg] >> pc_shift(p->reg)) & pc_mask(p->size);
    snprintf(out, n, "(uint%u_t)(%s >> %u)", p->size * 8, c->reg[reg][0] ? c->reg[reg] : "UINT64_C(0)", pc_shift(p->reg));
    return true;
}
/* Conditions share the architectural ordering of SETcc and CMOVcc ids. */
static int pc_condition_index(unsigned name)
{
    if (name >= CDISASM_X86_NAME_SETA && name <= CDISASM_X86_NAME_SETS) return (int)(name - CDISASM_X86_NAME_SETA);
    if (name >= CDISASM_X86_NAME_CMOVA && name <= CDISASM_X86_NAME_CMOVS) return (int)(name - CDISASM_X86_NAME_CMOVA);
    switch (name) {
        case CDISASM_X86_NAME_JA: return 0;
        case CDISASM_X86_NAME_JAE: return 1;
        case CDISASM_X86_NAME_JB: return 2;
        case CDISASM_X86_NAME_JBE: return 3;
        case CDISASM_X86_NAME_JE: return 4;
        case CDISASM_X86_NAME_JG: return 5;
        case CDISASM_X86_NAME_JGE: return 6;
        case CDISASM_X86_NAME_JL: return 7;
        case CDISASM_X86_NAME_JLE: return 8;
        case CDISASM_X86_NAME_JNE: return 9;
        case CDISASM_X86_NAME_JNO: return 10;
        case CDISASM_X86_NAME_JNP: return 11;
        case CDISASM_X86_NAME_JNS: return 12;
        case CDISASM_X86_NAME_JO: return 13;
        case CDISASM_X86_NAME_JP: return 14;
        case CDISASM_X86_NAME_JS: return 15;
        default: break;
    }
    return -1;
}
static void pc_literal(const pc_context *c, char *text, size_t size, uint64_t value, unsigned bits, bool is_signed);
static bool pc_condition(pc_context *c, int index, char *out, size_t size)
{
    static const char *const forms[] = {"!cf%zu && !zf%zu",
                                        "!cf%zu",
                                        "cf%zu",
                                        "cf%zu || zf%zu",
                                        "zf%zu",
                                        "!zf%zu && sf%zu == of%zu",
                                        "sf%zu == of%zu",
                                        "sf%zu != of%zu",
                                        "zf%zu || sf%zu != of%zu",
                                        "!zf%zu",
                                        "!of%zu",
                                        "!pf%zu",
                                        "!sf%zu",
                                        "of%zu",
                                        "pf%zu",
                                        "sf%zu"};
    if (!c->comparison_valid || index < 0 || index >= 16) return false;
    if (c->carry_unknown && index <= 3) return false;
    if (c->result_flags_unknown && index != 1 && index != 2 && index != 10 && index != 13) return false;
    if (c->overflow_unknown && ((index >= 5 && index <= 8) || index == 10 || index == 13)) return false;
    if ((index == 4 && c->equal_condition[0]) || (index == 9 && c->unequal_condition[0])) {
        const char *expression = index == 4 ? c->equal_condition : c->unequal_condition;
        if (strlen(expression) < size) {
            memcpy(out, expression, strlen(expression) + 1);
            return true;
        }
    }
    if (c->equality.symbol[0] && c->equality_comparison == c->comparison &&
        ((c->equality.is_signed && index >= 5 && index <= 8) || (!c->equality.is_signed && index <= 3))) {
        char literal[64];
        bool greater = index == 0 || index == 1 || index == 5 || index == 6;
        bool inclusive = index == 1 || index == 3 || index == 6 || index == 8;
        pc_literal(c, literal, sizeof(literal), c->equality.constant, c->equality.bits, c->equality.is_signed);
        int length = snprintf(out, size, "%s %s %s", greater ? literal : c->equality.symbol, inclusive ? "<=" : "<", greater ? c->equality.symbol : literal);
        if (length >= 0 && (size_t)length < size) return true;
    }
    snprintf(out, size, forms[index], c->comparison, c->comparison, c->comparison);
    return true;
}
static bool pc_truth_read(pc_context *c, const cdisasm_opcode *p, pc_truth *value)
{
    int reg = pc_reg(p->reg);
    uint64_t selection;
    unsigned shift = pc_shift(p->reg);
    if (p->type != CDISASM_OPERAND_REGISTER || reg < 0 || (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8)) return false;
    selection = pc_mask(p->size) << shift;
    if (!c->truth[reg].expression[0] || (c->truth[reg].scope & selection) != selection || (c->truth[reg].mask & ~selection)) return false;
    *value = c->truth[reg];
    value->scope = pc_mask(p->size);
    value->mask >>= shift;
    return true;
}
static pc_truth pc_next_truth(pc_context *c, const cdisasm_instruction *d)
{
    pc_truth next = {0}, left = {0}, right = {0};
    const cdisasm_opcode *a = d->opcode, *b = d->opcode + 1;
    bool valid = false;
    unsigned width = a->size * 8, shift = pc_shift(a->reg);
    uint64_t mask;
    if (!d->operand_count || a->type != CDISASM_OPERAND_REGISTER || pc_reg(a->reg) < 0 || (a->size != 1 && a->size != 2 && a->size != 4 && a->size != 8)) return next;
    mask = pc_mask(a->size);
    if (d->name_id >= CDISASM_X86_NAME_SETA && d->name_id <= CDISASM_X86_NAME_SETS) {
        valid = pc_condition(c, pc_condition_index(d->name_id), next.expression, sizeof(next.expression));
        next.mask = 1;
    } else if (d->name_id == CDISASM_X86_NAME_MOV || d->name_id == CDISASM_X86_NAME_MOVZX || d->name_id == CDISASM_X86_NAME_MOVSX ||
               d->name_id == CDISASM_X86_NAME_MOVSXD) {
        valid = pc_truth_read(c, b, &next);
        if (valid && (d->name_id == CDISASM_X86_NAME_MOVSX || d->name_id == CDISASM_X86_NAME_MOVSXD) && (next.mask & (UINT64_C(1) << (b->size * 8 - 1))))
            next.mask |= mask & ~pc_mask(b->size);
    } else if (d->name_id == CDISASM_X86_NAME_OR && pc_truth_read(c, a, &left) && pc_truth_read(c, b, &right)) {
        bool lp = strstr(left.expression, " || ") != NULL, rp = strstr(right.expression, " || ") != NULL;
        int length = snprintf(next.expression, sizeof(next.expression), "%s%s%s || %s%s%s", lp ? "(" : "", left.expression, lp ? ")" : "", rp ? "(" : "",
                              right.expression, rp ? ")" : "");
        valid = length >= 0 && (size_t)length < sizeof(next.expression);
        next.mask = left.mask | right.mask;
    } else if ((d->name_id == CDISASM_X86_NAME_SHL && b->type == CDISASM_OPERAND_IMMEDIATE) ||
               (d->name_id == CDISASM_X86_NAME_ADD && b->type == CDISASM_OPERAND_REGISTER && a->reg == b->reg)) {
        unsigned count = d->name_id == CDISASM_X86_NAME_ADD ? 1 : (unsigned)b->imm & (width == 64 ? 63 : 31);
        valid = pc_truth_read(c, a, &next);
        if (count >= width || (valid && (next.mask & ~(mask >> count)))) valid = false;
        if (valid) next.mask <<= count;
    }
    if (!valid) {
        memset(&next, 0, sizeof(next));
        return next;
    }
    next.mask = (next.mask & mask) << shift;
    next.scope = a->size < 4 ? mask << shift : UINT64_MAX;
    return next;
}
static void pc_literal(const pc_context *c, char *text, size_t size, uint64_t value, unsigned bits, bool is_signed)
{
    uint64_t mask = pc_mask(bits / 8);
    value &= mask;
    if (is_signed && bits == 64 && value == (UINT64_C(1) << 63)) snprintf(text, size, "INT64_MIN");
    else if (!is_signed && value > INT64_MAX && (c->decimal_constants || value % 100 == 0)) snprintf(text, size, "UINT64_C(%" PRIu64 ")", value);
    else if (is_signed && (value & (UINT64_C(1) << (bits - 1)))) snprintf(text, size, "-%" PRIu64, ((~value) & mask) + 1);
    else if (c->decimal_constants || value <= 10 || value % 100 == 0) snprintf(text, size, "%" PRIu64, value);
    else snprintf(text, size, "0x%" PRIx64, value);
}
/* A radix changes spelling only. Signed hexadecimal/octal/binary magnitudes
 * above INT32_MAX need a signed suffix: otherwise unary minus can wrap an
 * unsigned 32-bit literal before assignment to a wider signed destination. */
static void pc_radix_literal(const pc_context *c, char *text, size_t size, uint64_t value, unsigned bits, bool is_signed, unsigned radix)
{
    uint64_t mask = pc_mask(bits / 8);
    value &= mask;
    bool negative = is_signed && (value & (UINT64_C(1) << (bits - 1)));
    uint64_t magnitude = negative ? ((~value) & mask) + 1 : value;
    if (!radix || (negative && bits == 64 && magnitude == (UINT64_C(1) << 63))) {
        pc_literal(c, text, size, value, bits, is_signed);
        return;
    }
    const char *sign = negative ? "-" : "", *suffix = negative && magnitude > INT32_MAX ? "LL" : "";
    if (radix == 10) {
        if (!negative && value > INT64_MAX) snprintf(text, size, "UINT64_C(%" PRIu64 ")", value);
        else snprintf(text, size, "%s%" PRIu64, sign, magnitude);
    } else if (radix == 16) snprintf(text, size, "%s0x%" PRIx64 "%s", sign, magnitude, suffix);
    else if (radix == 8) snprintf(text, size, "%s0%" PRIo64 "%s", sign, magnitude, suffix);
    else {
        char digits[65];
        unsigned n = 0;
        do {
            digits[n++] = (char)('0' + (magnitude & 1));
            magnitude >>= 1;
        } while (magnitude);
        char ordered[65];
        for (unsigned j = 0; j < n; j++) ordered[j] = digits[n - j - 1];
        ordered[n] = 0;
        snprintf(text, size, "%s0b%s%s", sign, ordered, suffix);
    }
}
/* Bounded reproduction of the pinned x86 SLEIGH operation identities. The
 * PcodeOpBank time is function-wide, starts at zero and advances for every raw
 * operation, including temporary copies later removed by analysis. A constant
 * address STORE becomes COPY in RuleStoreVarnode, preserving its SeqNum and
 * leaving the stored constant in input 0. Unknown instruction semantics or
 * control flow make identity unprovable; do not approximate by machine index.
 * Supported prefixes below are exact SLEIGH constructors, never fixture text. */
static bool pc_resolve_sequences(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, size_t *failure_offset)
{
    uint64_t sequence = 0;
    size_t off = 0;
    bool epilogue = false, returned = false;
    bool matched[128] = {0};
    bool any = false;
    for (size_t i = 0; i < f->value_selector_count; i++)
        if (f->value_selectors[i].kind == XXDECOMPILER_PC_SELECTOR_SEQUENCE) any = true;
    if (!any) return true;
    c->value_selectors = f->value_selectors;
    c->value_selector_count = f->value_selector_count;
    while (off < f->code_size) {
        cdisasm_instruction d;
        uint64_t storage = 0;
        bool store = false;
        unsigned operations = 0;
        *failure_offset = off;
        uint32_t len = xdc_x86_decode64(f->code + off, f->code_size - off, f->address + off, flags, &d);
        if (!len || d.last_error_id || len != d.opcode_size || len > f->code_size - off) return false;
        if (f->code_valid)
            for (unsigned b = 0; b < len; b++)
                if (!f->code_valid[off + b]) return false;
        const uint8_t *bytes = f->code + off;
        size_t prefix = 0;
        unsigned rex = 0;
        bool operand16 = bytes[0] == 0x66;
        if (operand16) prefix++;
        if (prefix < len && bytes[prefix] >= 0x40 && bytes[prefix] <= 0x4f) {
            rex = bytes[prefix];
            prefix++;
        }
        if (prefix >= len) return false;
        unsigned opcode = bytes[prefix];
        if (len == 1 && opcode == 0xc3) {
            returned = true;
            break;
        }
        if (len == 1 && opcode == 0x90) operations = 0;
        else if (opcode >= 0x50 && opcode <= 0x57 && len == prefix + 1 && !(rex & 6) && !operand16 && !epilogue) operations = 3;
        else if (opcode >= 0x58 && opcode <= 0x5f && len == prefix + 1 && !(rex & 6) && !operand16) {
            /* Only a terminal pop sequence is accepted: its raw temporary
             * optimization cannot influence an identity selected afterwards. */
            epilogue = true;
        } else if (!epilogue && !operand16 && (opcode == 0x89 || opcode == 0x8b) && (rex & 8) && len == prefix + 2 && (bytes[prefix + 1] & 0xc0) == 0xc0) operations = 1;
        else if (!epilogue && !operand16 && opcode >= 0xb8 && opcode <= 0xbf && len == prefix + ((rex & 8) ? 9 : 5) && !(rex & 6)) operations = 1;
        else if (!epilogue && (opcode == 0xc6 || opcode == 0xc7) && len > prefix + 1 && d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 &&
                 d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (bytes[prefix + 1] & 0x38) == 0 && !(rex & 6) &&
                 (((bytes[prefix + 1] & 0xc7) == 5) || ((bytes[prefix + 1] & 0xc7) == 4 && len > prefix + 2 && (bytes[prefix + 2] & 0x3f) == 0x25)) &&
                 pc_absolute_address(c, &d, d.opcode, &storage)) {
            if (storage > UINT64_MAX - d.opcode[0].size) return false;
            operations = 1;
            store = true;
            /* A later overlapping write can remove the earlier constant use
             * during heritage. Reject it instead of resolving a dead varnode. */
            for (size_t i = 0; i < f->value_selector_count; i++)
                if (matched[i] && storage < c->selector_storage[i] + c->value_resolutions[i].width_bits / 8 && c->selector_storage[i] < storage + d.opcode[0].size)
                    return false;
        } else return false;
        for (size_t i = 0; i < f->value_selector_count; i++) {
            const xxdecompiler_pseudoc_value_selector *selector = f->value_selectors + i;
            if (selector->kind != XXDECOMPILER_PC_SELECTOR_SEQUENCE || selector->address != d.address) continue;
            if (!store || selector->kind != XXDECOMPILER_PC_SELECTOR_SEQUENCE || selector->identity != sequence ||
                selector->value != (d.opcode[1].imm & pc_mask(d.opcode[0].size)))
                return false;
            /* The rendered operand must be a mapped integer scalar/element. */
            bool bound = false;
            for (size_t g = 0; g < f->global_count; g++) {
                const xxdecompiler_pseudoc_global *global = f->globals + g;
                unsigned width = pc_type_bits(global->type) / 8;
                uint64_t count = global->element_count ? global->element_count : 1;
                if (global->type < XXDECOMPILER_TYPE_I1 || global->member_count || !width || width != d.opcode[0].size || storage < global->address) continue;
                uint64_t offset = storage - global->address;
                if (offset % width || offset / width >= count) continue;
                if (pc_type_signed(global->type) && width == 8 && selector->value == (UINT64_C(1) << 63)) return false;
                bound = true;
                break;
            }
            if (!bound) return false;
            c->value_resolutions[i] = (xxdecompiler_pseudoc_value_resolution){i, selector->address, sequence, selector->value, d.opcode[0].size * 8, 0};
            c->selector_storage[i] = storage;
            matched[i] = true;
        }
        sequence += operations;
        off += len;
    }
    if (!returned) return false;
    for (size_t i = 0; i < f->value_selector_count; i++)
        if (f->value_selectors[i].kind == XXDECOMPILER_PC_SELECTOR_SEQUENCE && !matched[i]) return false;
    return true;
}
static unsigned pc_store_radix(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p)
{
    uint64_t address;
    if (!pc_absolute_address(c, d, p, &address)) return 0;
    unsigned selected_radix = 0;
    for (size_t i = 0; i < c->value_selector_count; i++) {
        const xxdecompiler_pseudoc_value_selector *selector = c->value_selectors + i;
        if (selector->kind == XXDECOMPILER_PC_SELECTOR_SEQUENCE && selector->address == d->address && c->selector_storage[i] == address &&
            c->value_resolutions[i].width_bits == p->size * 8) {
            c->selector_applied[i] = true;
            selected_radix = selector->radix;
        }
    }
    if (selected_radix) return selected_radix;
    for (size_t i = 0; i < c->global_count; i++) {
        const xxdecompiler_pseudoc_global *g = c->globals + i;
        unsigned bytes = pc_type_bits(g->type) / 8;
        if (!g->radix || g->member_count || bytes != p->size || address < g->address) continue;
        uint64_t offset = address - g->address, count = g->element_count ? g->element_count : 1;
        if (offset % bytes == 0 && offset / bytes < count) return g->radix;
    }
    return 0;
}
/* A forced datatype format is stronger than the public best-effort radix hint.
 * Audit decoded accesses before lowering can fold a read or erase its type.
 * Unknown guest pointers can alias a formatted object; symbolic private-stack
 * addresses cannot. This is deliberately bounded to stores the printer handles. */
static bool pc_require_radix_access(pc_context *c, const cdisasm_instruction *d)
{
    if (!c->require_global_radix || d->name_id == CDISASM_X86_NAME_LEA) return true;
    bool active = false;
    for (size_t i = 0; i < c->global_count; i++)
        if (c->globals[i].radix) {
            active = true;
            break;
        }
    if (!active) return true;
    for (unsigned operand = 0; operand < d->operand_count; operand++) {
        const cdisasm_opcode *p = d->opcode + operand;
        if (p->type != CDISASM_OPERAND_MEMORY) continue;
        uint64_t address;
        if (!pc_absolute_address(c, d, p, &address)) {
            int reg = pc_reg(p->base_reg);
            if (reg >= 0 && c->relative[reg] && !p->index_reg && !p->segment_reg && !(d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) continue;
            goto unsupported;
        }
        if (!p->size) goto unsupported;
        for (size_t i = 0; i < c->global_count; i++) {
            const xxdecompiler_pseudoc_global *g = c->globals + i;
            if (!g->radix) continue;
            uint64_t extent = pc_global_extent(g);
            bool overlaps = false;
            /* Guest address arithmetic is modular, including wraparound. */
            for (unsigned byte = 0; byte < p->size; byte++)
                if (address + byte >= g->address && address + byte - g->address < extent) {
                    overlaps = true;
                    break;
                }
            if (!overlaps) continue;
            unsigned bits = pc_type_bits(g->type), bytes = bits / 8;
            uint64_t constant;
            if (d->name_id != CDISASM_X86_NAME_MOV || operand != 0 || d->operand_count != 2 || g->member_count || p->size != bytes || address < g->address ||
                address - g->address >= extent || (address - g->address) % bytes || extent - (address - g->address) < bytes ||
                !pc_constant_operand(c, d->opcode + 1, &constant))
                goto unsupported;
            /* The signed minimum currently uses INT64_MIN, not a radix token. */
            if (bits == 64 && pc_type_signed(g->type) && constant == (UINT64_C(1) << 63)) goto unsupported;
        }
    }
    return true;
unsupported:
    pc_detail_stage(&c->failure, "rendering", "unsupported-semantics");
    snprintf(c->failure.missing_contract, sizeof(c->failure.missing_contract), "constant-store-only global radix");
    return false;
}
static bool pc_compare(pc_context *c, const cdisasm_instruction *d, const char *left, const char *right)
{
    unsigned bits = d->opcode[0].size * 8;
    size_t n = c->temporary++;
    bool subtract = d->name_id == CDISASM_X86_NAME_CMP || d->name_id == CDISASM_X86_NAME_SUB;
    bool add = d->name_id == CDISASM_X86_NAME_ADD;
    char operation = subtract ? '-' : add ? '+' : d->name_id == CDISASM_X86_NAME_OR ? '|' : d->name_id == CDISASM_X86_NAME_XOR ? '^' : '&';
    c->comparison = n;
    c->comparison_valid = true;
    c->overflow_unknown = false;
    c->carry_unknown = false;
    c->result_flags_unknown = false;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    c->equality_comparison = n;
    memset(&c->sign_test, 0, sizeof(c->sign_test));
    c->sign_test_comparison = n;
    if (d->name_id == CDISASM_X86_NAME_TEST && d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[1].type == CDISASM_OPERAND_REGISTER &&
        d->opcode[0].reg == d->opcode[1].reg) {
        pc_mod_value source = pc_mod_read(c, d->opcode);
        if (source.kind == PC_MOD_BASE) c->sign_test = source;
    }
    if (d->name_id == CDISASM_X86_NAME_CMP && d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
        pc_stack_value v = pc_value_read(c, d->opcode);
        char literal[64];
        if (v.symbol[0] && v.bits == bits) {
            c->equality = v;
            c->equality.constant = d->opcode[1].imm & pc_mask(bits / 8);
            pc_literal(c, literal, sizeof(literal), d->opcode[1].imm, bits, v.is_signed);
            snprintf(c->equal_condition, sizeof(c->equal_condition), "%s == %s", v.symbol, literal);
            snprintf(c->unequal_condition, sizeof(c->unequal_condition), "%s != %s", v.symbol, literal);
        }
    } else if (d->name_id == CDISASM_X86_NAME_OR || d->name_id == CDISASM_X86_NAME_ADD) {
        pc_truth value = pc_next_truth(c, d);
        if (value.expression[0]) {
            snprintf(c->equal_condition, sizeof(c->equal_condition), "!(%s)", value.expression);
            snprintf(c->unequal_condition, sizeof(c->unequal_condition), "%s", value.expression);
        }
    }
    if (!xdc_printf(&c->out, "    uint64_t cl%zu = (uint%u_t)(%s), cr%zu = (uint%u_t)(%s);\n", n, bits, left, n, bits, right)) return false;
    if (!xdc_printf(&c->out, "    uint64_t cv%zu = (uint%u_t)(cl%zu %c cr%zu);\n", n, bits, n, operation, n)) return false;
    if (add) {
        if (!xdc_printf(&c->out, "    uint8_t cf%zu = cv%zu < cl%zu, of%zu = ((~(cl%zu ^ cr%zu) & (cl%zu ^ cv%zu)) >> %u) & 1;\n", n, n, n, n, n, n, n, n, bits - 1))
            return false;
    } else if (subtract) {
        if (!xdc_printf(&c->out, "    uint8_t cf%zu = cl%zu < cr%zu, of%zu = ((cl%zu ^ cr%zu) & (cl%zu ^ cv%zu)) >> %u;\n", n, n, n, n, n, n, n, n, bits - 1))
            return false;
    } else if (!xdc_printf(&c->out, "    uint8_t cf%zu = 0, of%zu = 0;\n", n, n)) return false;
    return xdc_printf(&c->out, "    uint8_t zf%zu = cv%zu == 0, sf%zu = (cv%zu >> %u) & 1, pf%zu = (0x9669u >> ((cv%zu ^ (cv%zu >> 4)) & 15)) & 1;\n", n, n, n, n,
                      bits - 1, n, n, n);
}
/* Snapshot the input once. For counts greater than one, overflow remains
 * unknown while carry, zero, sign, and parity are available. Count < width. */
static bool pc_shift_constant(pc_context *c, const cdisasm_instruction *d, const char *input, unsigned count)
{
    unsigned bits = d->opcode[0].size * 8;
    size_t n = c->temporary++;
    bool left = d->name_id == CDISASM_X86_NAME_SHL;
    bool arithmetic = d->name_id == CDISASM_X86_NAME_SAR;
    c->comparison = n;
    c->comparison_valid = true;
    c->overflow_unknown = false;
    c->carry_unknown = false;
    c->result_flags_unknown = false;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    c->overflow_unknown = count != 1;
    memset(&c->equality, 0, sizeof(c->equality));
    if (!xdc_printf(&c->out, "    uint64_t cl%zu = (uint%u_t)(%s);\n", n, bits, input)) return false;
    if (arithmetic) {
        uint64_t top = pc_mask(bits / 8) ^ (pc_mask(bits / 8) >> count);
        if (!xdc_printf(&c->out, "    uint64_t cv%zu = (cl%zu >> %u) | ((cl%zu >> %u) ? UINT64_C(0x%" PRIx64 ") : 0);\n", n, n, count, n, bits - 1, top)) return false;
    } else if (!xdc_printf(&c->out, "    uint64_t cv%zu = (uint%u_t)(cl%zu %s %u);\n", n, bits, n, left ? "<<" : ">>", count)) return false;
    if (!xdc_printf(&c->out, "    uint8_t cf%zu = (cl%zu >> %u) & 1;\n", n, n, left ? bits - count : count - 1)) return false;
    if (count != 1) {
        /* Placeholder is never available to an OF-dependent condition. */
        if (!xdc_printf(&c->out, "    uint8_t of%zu = 0;\n", n)) return false;
    } else if (left) {
        if (!xdc_printf(&c->out, "    uint8_t of%zu = cf%zu ^ ((cv%zu >> %u) & 1);\n", n, n, n, bits - 1)) return false;
    } else if (arithmetic) {
        if (!xdc_printf(&c->out, "    uint8_t of%zu = 0;\n", n)) return false;
    } else if (!xdc_printf(&c->out, "    uint8_t of%zu = (cl%zu >> %u) & 1;\n", n, n, bits - 1)) return false;
    return xdc_printf(&c->out, "    uint8_t zf%zu = cv%zu == 0, sf%zu = (cv%zu >> %u) & 1, pf%zu = (0x9669u >> ((cv%zu ^ (cv%zu >> 4)) & 15)) & 1;\n", n, n, n, n,
                      bits - 1, n, n, n);
}
/* Double shifts concatenate destination/source bits. Nonzero count <= width. */
static bool pc_double_shift(pc_context *c, const cdisasm_instruction *d, const char *left, const char *right, unsigned count)
{
    unsigned bits = d->opcode[0].size * 8;
    bool toward_left = d->name_id == CDISASM_X86_NAME_SHLD;
    size_t n = c->temporary++;
    c->comparison = n;
    c->comparison_valid = true;
    c->carry_unknown = false;
    c->overflow_unknown = count != 1;
    c->result_flags_unknown = false;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    xdc_printf(&c->out, "    uint64_t cl%zu = (uint%u_t)(%s), cr%zu = (uint%u_t)(%s);\n", n, bits, left, n, bits, right);
    if (count == bits) xdc_printf(&c->out, "    uint64_t cv%zu = cr%zu;\n", n, n);
    else
        xdc_printf(&c->out, "    uint64_t cv%zu = (uint%u_t)((cl%zu %s %u) | (cr%zu %s %u));\n", n, bits, n, toward_left ? "<<" : ">>", count, n,
                   toward_left ? ">>" : "<<", bits - count);
    xdc_printf(&c->out, "    uint8_t cf%zu = (cl%zu >> %u) & 1;\n", n, n, toward_left ? bits - count : count - 1);
    if (count == 1) xdc_printf(&c->out, "    uint8_t of%zu = ((cl%zu ^ cv%zu) >> %u) & 1;\n", n, n, n, bits - 1);
    else xdc_printf(&c->out, "    uint8_t of%zu = 0;\n", n);
    return xdc_printf(&c->out, "    uint8_t zf%zu = cv%zu == 0, sf%zu = (cv%zu >> %u) & 1, pf%zu = (0x9669u >> ((cv%zu ^ (cv%zu >> 4)) & 15)) & 1;\n", n, n, n, n,
                      bits - 1, n, n, n);
}
/* Nonzero masked rotate counts define CF; only count one defines OF.
 * ZF/SF/PF retain their incoming values, independently of CF/OF knowledge. */
static bool pc_rotate_constant(pc_context *c, const cdisasm_instruction *d, const char *input, unsigned count)
{
    unsigned bits = d->opcode[0].size * 8, shift = count % bits;
    bool left = d->name_id == CDISASM_X86_NAME_ROL, old_valid = c->comparison_valid;
    size_t old = c->comparison, n = c->temporary++;
    c->comparison = n;
    c->comparison_valid = true;
    c->carry_unknown = false;
    c->overflow_unknown = count != 1;
    c->result_flags_unknown = !old_valid || c->result_flags_unknown;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    xdc_printf(&c->out, "    uint64_t cl%zu = (uint%u_t)(%s);\n", n, bits, input);
    if (shift)
        xdc_printf(&c->out, "    uint64_t cv%zu = (uint%u_t)((cl%zu %s %u) | (cl%zu %s %u));\n", n, bits, n, left ? "<<" : ">>", shift, n, left ? ">>" : "<<",
                   bits - shift);
    else xdc_printf(&c->out, "    uint64_t cv%zu = cl%zu;\n", n, n);
    xdc_printf(&c->out, "    uint8_t cf%zu = (cv%zu >> %u) & 1;\n", n, n, left ? 0 : bits - 1);
    if (count == 1) xdc_printf(&c->out, "    uint8_t of%zu = cf%zu ^ ((cv%zu >> %u) & 1);\n", n, n, n, left ? bits - 1 : bits - 2);
    else xdc_printf(&c->out, "    uint8_t of%zu = 0;\n", n);
    if (old_valid) xdc_printf(&c->out, "    uint8_t zf%zu = zf%zu, sf%zu = sf%zu, pf%zu = pf%zu;\n", n, old, n, old, n, old);
    else xdc_printf(&c->out, "    uint8_t zf%zu = 0, sf%zu = 0, pf%zu = 0;\n", n, n, n);
    return c->out.status == XXDECOMPILER_OK;
}
/* Carry/borrow is consumed before replacing the current flags. Use two
 * unsigned steps so full-width carry is retained without wider host integers. */
static bool pc_carry_arithmetic(pc_context *c, const cdisasm_instruction *d, const char *left, const char *right)
{
    unsigned bits = d->opcode[0].size * 8;
    bool subtract = d->name_id == CDISASM_X86_NAME_SBB;
    size_t carry = c->comparison, n = c->temporary++;
    if (!c->comparison_valid || c->carry_unknown) return false;
    c->overflow_unknown = false;
    c->result_flags_unknown = false;
    c->comparison = n;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    if (!xdc_printf(&c->out, "    uint64_t cl%zu = (uint%u_t)(%s), cr%zu = (uint%u_t)(%s);\n", n, bits, left, n, bits, right)) return false;
    if (!xdc_printf(&c->out, "    uint64_t mm%zu = (uint%u_t)(cl%zu %c cr%zu), cv%zu = (uint%u_t)(mm%zu %c cf%zu);\n", n, bits, n, subtract ? '-' : '+', n, n, bits, n,
                    subtract ? '-' : '+', carry))
        return false;
    if (subtract) {
        if (!xdc_printf(&c->out, "    uint8_t cf%zu = cl%zu < cr%zu || mm%zu < cf%zu, of%zu = ((cl%zu ^ cr%zu) & (cl%zu ^ cv%zu)) >> %u;\n", n, n, n, n, carry, n, n, n,
                        n, n, bits - 1))
            return false;
    } else if (!xdc_printf(&c->out, "    uint8_t cf%zu = mm%zu < cl%zu || cv%zu < mm%zu, of%zu = ((~(cl%zu ^ cr%zu) & (cl%zu ^ cv%zu)) >> %u) & 1;\n", n, n, n, n, n, n,
                           n, n, n, n, bits - 1))
        return false;
    return xdc_printf(&c->out, "    uint8_t zf%zu = cv%zu == 0, sf%zu = (cv%zu >> %u) & 1, pf%zu = (0x9669u >> ((cv%zu ^ (cv%zu >> 4)) & 15)) & 1;\n", n, n, n, n,
                      bits - 1, n, n, n);
}
/* Snapshot operands once and retain a full product for overflow detection.
 * All forms share this lowering, including truncated two/three-operand IMUL. */
static bool pc_multiply(pc_context *c, unsigned bytes, bool is_signed, const char *a, const char *b, size_t n)
{
    if (bytes != 1 && bytes != 2 && bytes != 4 && bytes != 8) return false;
    xdc_printf(&c->out, "    uint64_t ma%zu = (uint%u_t)(%s), mb%zu = (uint%u_t)(%s);\n", n, bytes * 8, a, n, bytes * 8, b);
    if (bytes == 8) {
        /* Four 32-bit limb products avoid a compiler-specific 128-bit type. */
        xdc_printf(&c->out, "    uint64_t mp0_%zu = (uint64_t)(uint32_t)ma%zu * (uint32_t)mb%zu;\n", n, n, n);
        xdc_printf(&c->out, "    uint64_t mp1_%zu = (uint64_t)(uint32_t)ma%zu * (mb%zu >> 32);\n", n, n, n);
        xdc_printf(&c->out, "    uint64_t mp2_%zu = (ma%zu >> 32) * (uint32_t)mb%zu;\n", n, n, n);
        xdc_printf(&c->out, "    uint64_t mm%zu = (mp0_%zu >> 32) + (uint32_t)mp1_%zu + (uint32_t)mp2_%zu;\n", n, n, n, n);
        xdc_printf(&c->out, "    uint64_t ml%zu = (mm%zu << 32) | (uint32_t)mp0_%zu;\n", n, n, n);
        xdc_printf(&c->out, "    uint64_t mh%zu = (ma%zu >> 32) * (mb%zu >> 32) + (mp1_%zu >> 32) + (mp2_%zu >> 32) + (mm%zu >> 32);\n", n, n, n, n, n, n);
        if (is_signed) xdc_printf(&c->out, "    mh%zu -= (ma%zu >> 63) ? mb%zu : 0; mh%zu -= (mb%zu >> 63) ? ma%zu : 0;\n", n, n, n, n, n, n);
    } else {
        if (is_signed)
            xdc_printf(&c->out, "    uint64_t ml%zu = (uint64_t)(int64_t)(int%u_t)ma%zu * (uint64_t)(int64_t)(int%u_t)mb%zu;\n", n, bytes * 8, n, bytes * 8, n);
        else xdc_printf(&c->out, "    uint64_t ml%zu = ma%zu * mb%zu;\n", n, n, n);
        if (bytes != 1) xdc_printf(&c->out, "    uint64_t mh%zu = ml%zu >> %u;\n", n, n, bytes * 8);
    }
    /* CF and OF report whether the low half represents the full
     * product. ZF/SF/PF are architecturally undefined. */
    c->comparison = n;
    c->comparison_valid = true;
    c->overflow_unknown = false;
    c->carry_unknown = false;
    c->result_flags_unknown = true;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    if (bytes == 8) {
        if (is_signed) xdc_printf(&c->out, "    uint8_t cf%zu = mh%zu != (UINT64_C(0) - (ml%zu >> 63));\n", n, n, n);
        else xdc_printf(&c->out, "    uint8_t cf%zu = mh%zu != 0;\n", n, n);
    } else if (is_signed) xdc_printf(&c->out, "    uint8_t cf%zu = ml%zu != (uint64_t)(int64_t)(int%u_t)ml%zu;\n", n, n, bytes * 8, n);
    else xdc_printf(&c->out, "    uint8_t cf%zu = (ml%zu >> %u) != 0;\n", n, n, bytes * 8);
    xdc_printf(&c->out, "    uint8_t of%zu = cf%zu, zf%zu = 0, sf%zu = 0, pf%zu = 0;\n", n, n, n, n, n);
    return c->out.status == XXDECOMPILER_OK;
}
static bool pc_float_literal(uint64_t, unsigned, char *, size_t);
/* Recover whole member assignments from a packed constant store. Validate the
 * complete range before emitting anything: partial members keep byte lowering. */
static bool pc_structure_constant_store(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p)
{
    uint64_t bits;
    size_t first, last;
    char literals[8][64];
    unsigned consumed = 0;
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || !pc_constant_operand(c, d->opcode + 1, &bits)) return false;
    const xxdecompiler_pseudoc_global *g = pc_structure_members(c, d, p, &first, &last);
    if (!g || last - first > 8) return false;
    for (size_t m = first; m < last; m++) {
        xxdecompiler_type_kind type = g->members[m].type;
        unsigned bytes = pc_scalar_bits(type) / 8;
        uint64_t part = (bits >> (consumed * 8)) & pc_mask(bytes);
        if (pc_float_bits(type)) {
            if (!pc_float_literal(part, bytes, literals[m - first], sizeof(literals[0]))) return false;
        } else pc_literal(c, literals[m - first], sizeof(literals[0]), part, bytes * 8, pc_type_signed(type));
        consumed += bytes;
    }
    for (size_t m = first; m < last; m++) xdc_printf(&c->out, "    %s.%s = %s;\n", g->name, g->members[m].name, literals[m - first]);
    c->used_globals |= UINT64_C(1) << (size_t)(g - c->globals);
    return true;
}
static bool pc_structure_dynamic_store(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, const char *value)
{
    uint64_t bits;
    size_t first, last;
    unsigned consumed = 0;
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || pc_constant_operand(c, d->opcode + 1, &bits)) return false;
    const xxdecompiler_pseudoc_global *g = pc_structure_members(c, d, p, &first, &last);
    if (!g) return false;
    /* Capture the complete source before assigning any field, even if the
     * source expression refers to overlapping destination storage. */
    size_t temporary = c->temporary++;
    xdc_printf(&c->out, "    uint%u_t packed%zu = (uint%u_t)(%s);\n", p->size * 8, temporary, p->size * 8, value);
    for (size_t m = first; m < last; m++) {
        xxdecompiler_type_kind type = g->members[m].type;
        unsigned bytes = pc_scalar_bits(type) / 8;
        if (pc_float_bits(type)) {
            xdc_printf(&c->out,
                       "    for (unsigned packed_i=0; packed_i<%u; ++packed_i) ((unsigned char *)&%s.%s)[packed_i]=(unsigned char)((uint64_t)packed%zu >> (8 * (packed_i "
                       "+ %u)));\n",
                       bytes, g->name, g->members[m].name, temporary, consumed);
        } else
            xdc_printf(&c->out, "    %s.%s = (%sint%u_t)(uint%u_t)((uint64_t)packed%zu >> %u);\n", g->name, g->members[m].name, pc_type_signed(type) ? "" : "u",
                       bytes * 8, bytes * 8, temporary, consumed * 8);
        consumed += bytes;
    }
    c->used_globals |= UINT64_C(1) << (size_t)(g - c->globals);
    return true;
}
static bool pc_write(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, const char *value)
{
    int r;
    char address[200];
    if (p->type == CDISASM_OPERAND_REGISTER) {
        char old[32];
        unsigned shift = pc_shift(p->reg);
        uint64_t mask;
        r = pc_reg(p->reg);
        if (r < 0 || (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8)) return false;
        snprintf(old, sizeof(old), "%s", c->reg[r][0] ? c->reg[r] : "0");
        if (c->relative[r] && p->size < 4) return false;
        c->relative[r] = false;
        c->symbol[r][0] = 0;
        c->is_constant[r] = false;
        memset(c->display + r, 0, sizeof(c->display[r]));
        memset(c->truth + r, 0, sizeof(c->truth[r]));
        memset(c->mod + r, 0, sizeof(c->mod[r]));
        memset(c->pointer + r, 0, sizeof(c->pointer[r]));
        mask = pc_mask(p->size) << shift;
        snprintf(c->reg[r], sizeof(c->reg[r]), "v%zu", c->temporary++);
        if (p->size < 4) {
            c->known[r] |= mask;
            return xdc_printf(&c->out, "    uint64_t %s = (%s & UINT64_C(0x%" PRIx64 ")) | ((uint64_t)(uint%u_t)(%s) << %u);\n", c->reg[r], old, ~mask, p->size * 8,
                              value, shift);
        }
        c->known[r] = UINT64_MAX;
        return xdc_printf(&c->out, "    uint64_t %s = (uint%u_t)(%s);\n", c->reg[r], p->size * 8, value);
    }
    if (p->type == CDISASM_OPERAND_MEMORY && (p->size == 1 || p->size == 2 || p->size == 4 || p->size == 8)) {
        if (pc_readonly_store(c, d, p)) return false;
        pc_stack_value saved = {0};
        int64_t offset;
        size_t index, i;
        if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2) {
            saved = pc_value_read(c, d->opcode + 1);
            saved.display = pc_display_read(c, d, d->opcode + 1, p->size * 8);
        }
        if (!pc_address(c, d, p, address, sizeof(address)) || !pc_frame_store(c, p)) return false;
        if ((saved.symbol[0] || saved.is_constant || saved.pointer.type || saved.display.bits) && pc_frame_operand(c, p, &offset) &&
            pc_frame_range(offset, p->size, &index)) {
            saved.index = index;
            saved.size = p->size;
            for (i = 0; i < PC_STACK_VALUES; i++)
                if (!c->stack_values[i].size) {
                    c->stack_values[i] = saved;
                    break;
                }
        }
        {
            char access[180];
            xxdecompiler_type_kind type;
            bool ok;
            size_t global_index = SIZE_MAX;
            if (pc_named_access(c, d, p, access, sizeof(access), &type, &global_index)) {
                if (global_index != SIZE_MAX) c->used_globals |= UINT64_C(1) << global_index;
                int src = d->operand_count == 2 && d->opcode[1].type == CDISASM_OPERAND_REGISTER ? pc_reg(d->opcode[1].reg) : -1;
                const pc_mod_value *mod = src >= 0 ? c->mod + src : NULL;
                uint64_t constant;
                if (pc_float_bits(type)) {
                    uint64_t bits;
                    char literal[64];
                    if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && pc_constant_operand(c, d->opcode + 1, &bits) &&
                        pc_float_literal(bits & pc_mask(p->size), p->size, literal, sizeof(literal)))
                        ok = xdc_printf(&c->out, "    %s = %s;\n", access, literal);
                    else {
                        size_t temporary = c->temporary++;
                        ok = xdc_printf(&c->out,
                                        "    uint%u_t fb%zu = (uint%u_t)(%s); for (unsigned fb_i=0; fb_i<sizeof fb%zu; ++fb_i) ((unsigned char *)&%s)[fb_i]=((const "
                                        "unsigned char *)&fb%zu)[fb_i];\n",
                                        p->size * 8, temporary, p->size * 8, value, temporary, access, temporary);
                    }
                } else if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && pc_constant_operand(c, d->opcode + 1, &constant)) {
                    /* The destination determines truncation and signed interpretation,
                     * including sign-extended imm32 stores to 64-bit objects. */
                    char literal[80];
                    pc_radix_literal(c, literal, sizeof(literal), constant, p->size * 8, pc_type_signed(type), pc_store_radix(c, d, p));
                    ok = xdc_printf(&c->out, "    %s = %s;\n", access, literal);
                } else if (d->name_id == CDISASM_X86_NAME_MOV && pc_display_render(c, &saved.display, type, address, sizeof(address)))
                    ok = xdc_printf(&c->out, "  %s = %s;\n", access, address);
                else if (d->name_id == CDISASM_X86_NAME_MOV && src >= 0 && !pc_shift(d->opcode[1].reg) && c->symbol[src][0] && c->symbol_bits[src] == p->size * 8 &&
                         c->symbol_signed[src] == pc_type_signed(type))
                    ok = xdc_printf(&c->out, "    %s = %s;\n", access, c->symbol[src]);
                else if (d->name_id == CDISASM_X86_NAME_MOV && mod && (mod->kind == PC_MOD_REM || mod->kind == PC_MOD_DIV) && mod->memory_base &&
                         mod->bits == p->size * 8 && mod->base_signed == pc_type_signed(type) && mod->unsigned_result != pc_type_signed(type)) {
                    char divisor[64];
                    pc_literal(c, divisor, sizeof(divisor), pc_mod_divisor(mod), mod->bits, false);
                    ok = xdc_printf(&c->out, "    %s = %s %c %s;\n", access, mod->base, mod->kind == PC_MOD_DIV ? '/' : '%', divisor);
                } else if (!pc_type_signed(type) && d->operand_count == 2 && d->opcode[1].type == CDISASM_OPERAND_IMMEDIATE &&
                           (d->name_id == CDISASM_X86_NAME_AND || d->name_id == CDISASM_X86_NAME_OR || d->name_id == CDISASM_X86_NAME_XOR)) {
                    char literal[64];
                    pc_literal(c, literal, sizeof(literal), d->opcode[1].imm, p->size * 8, false);
                    ok = xdc_printf(&c->out, "    %s = %s %c %s;\n", access, access,
                                    d->name_id == CDISASM_X86_NAME_AND  ? '&'
                                    : d->name_id == CDISASM_X86_NAME_OR ? '|'
                                                                        : '^',
                                    literal);
                } else ok = xdc_printf(&c->out, "    %s = (%sint%u_t)(%s);\n", access, pc_type_signed(type) ? "" : "u", p->size * 8, value);
            } else if (pc_structure_constant_store(c, d, p) || pc_structure_dynamic_store(c, d, p, value)) {
                ok = c->out.status == XXDECOMPILER_OK;
            } else if (pc_structure_bytes(c, d, p, access, sizeof(access), &global_index)) {
                c->used_globals |= UINT64_C(1) << global_index;
                size_t temporary = c->temporary++;
                ok = xdc_printf(&c->out,
                                "    uint%u_t fb%zu = (uint%u_t)(%s); for (unsigned fb_i=0; fb_i<%u; ++fb_i) %s[fb_i]=(unsigned char)((uint64_t)fb%zu >> (8 * fb_i));\n",
                                p->size * 8, temporary, p->size * 8, value, p->size, access, temporary);
            } else ok = xdc_printf(&c->out, "    store_le%u(%s, (uint%u_t)(%s));\n", p->size * 8, address, p->size * 8, value);
            if (c->display_names && !pc_frame_operand(c, p, &offset)) pc_memory_barrier(c);
            pc_store_barrier(c, p);
            return ok;
        }
    }
    return false;
}
static bool pc_write_partial(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p, const char *value, uint64_t defined)
{
    uint64_t mask = pc_mask(p->size), old = 0;
    int reg = pc_reg(p->reg);
    unsigned shift = pc_shift(p->reg);
    int64_t offset;
    size_t index = 0, i;
    bool partial_stack = false;
    if (p->type == CDISASM_OPERAND_MEMORY && (defined & mask) != mask) {
        if (!pc_frame_operand(c, p, &offset) || !pc_frame_range(offset, p->size, &index)) return false;
        partial_stack = true;
    }
    if (p->type == CDISASM_OPERAND_REGISTER && reg >= 0) old = c->known[reg];
    if (!pc_write(c, d, p, value)) return false;
    if (partial_stack) {
        pc_stack_invalidate(c, index, p->size);
        for (i = 0; i < p->size; i++) c->initialized[index + i] = (uint8_t)(defined >> (8 * i));
    }
    if (p->type == CDISASM_OPERAND_REGISTER && reg >= 0) {
        if (p->size < 4) c->known[reg] = (old & ~(mask << shift)) | ((defined & mask) << shift);
        else c->known[reg] = (defined & mask) | ~mask; /* 32-bit writes zero the upper half. */
    }
    return true;
}

/* Abstract stack offsets are not exposed as invented concrete guest addresses.
 * Saving/restoring an unknown callee register is allowed, but reading its saved
 * bytes as a local value is not. */
/* Four 32-bit definedness lanes per XMM register. Placeholder bits stay unreadable. */
static uint64_t pc_vector_mask(int reg, unsigned bytes)
{
    return ((UINT64_C(1) << (bytes / 4)) - 1) << (reg * 4);
}
static bool pc_vector_has(const pc_context *c, int reg, unsigned bytes)
{
    uint64_t mask = pc_vector_mask(reg, bytes);
    return (c->vector_known & mask) == mask;
}
static bool pc_vector_require(pc_context *c, int reg, unsigned bytes)
{
    if (pc_vector_has(c, reg, bytes)) return true;
    if (bytes <= 8) {
        uint64_t lanes = (c->vector_known >> (reg * 4)) & 3, defined = 0;
        if (lanes & 1) defined |= UINT32_MAX;
        if (lanes & 2) defined |= UINT64_C(0xffffffff00000000);
        pc_detail_input(&c->failure, (unsigned)reg + 16, pc_mask(bytes), defined);
    } else {
        /* The public scalar mask cannot describe a full 128-bit read. */
        pc_detail_stage(&c->failure, "dataflow", "undefined-input");
    }
    return false;
}
static void pc_vector_define(pc_context *c, int reg, unsigned bytes)
{
    c->vector_known |= pc_vector_mask(reg, bytes);
}
static bool pc_vector_move_name(unsigned name)
{
    return name == CDISASM_X86_NAME_MOVDQA || name == CDISASM_X86_NAME_MOVDQU || name == CDISASM_X86_NAME_MOVAPS || name == CDISASM_X86_NAME_MOVUPS ||
           name == CDISASM_X86_NAME_MOVAPD || name == CDISASM_X86_NAME_MOVUPD;
}
static int pc_vector_reg(const cdisasm_opcode *p)
{
    if (p->type != CDISASM_OPERAND_REGISTER || p->reg < CDISASM_X86_REG_XMM0 || p->reg > CDISASM_X86_REG_XMM15) return -1;
    return (int)(p->reg - CDISASM_X86_REG_XMM0);
}
/* Mutable vector lanes retain branch-selected values; knowledge intersects
 * at joins. Snapshot both source lanes before any destination write. */
static bool pc_vector_move(pc_context *c, const cdisasm_instruction *d)
{
    int src, dest;
    size_t n = c->temporary++;
    unsigned lane;
    char value[300];
    if (d->operand_count != 2 || d->opcode[0].size != 16 || d->opcode[1].size != 16) return false;
    src = pc_vector_reg(d->opcode + 1);
    dest = pc_vector_reg(d->opcode);
    if ((src < 0 && d->opcode[1].type != CDISASM_OPERAND_MEMORY) || (dest < 0 && d->opcode[0].type != CDISASM_OPERAND_MEMORY) || (src < 0 && dest < 0)) return false;
    /* Register copies may transport unknown lanes, but external stores may not
     * expose them. Replace destination knowledge instead of inventing bits. */
    if (src >= 0 && dest < 0 && !pc_vector_require(c, src, 16)) return false;
    uint64_t defined = src >= 0 ? (c->vector_known >> (src * 4)) & 15 : 15;
    for (lane = 0; lane < 2; lane++) {
        if (src >= 0) snprintf(value, sizeof(value), "vx[%d][%u]", src, lane);
        else {
            cdisasm_opcode p = d->opcode[1];
            p.size = 8;
            p.imm += lane * 8;
            if (!pc_read(c, d, &p, value, sizeof(value))) return false;
        }
        xdc_printf(&c->out, "    uint64_t vx%zu_%u = %s;\n", n, lane, value);
    }
    for (lane = 0; lane < 2; lane++) {
        if (dest >= 0) xdc_printf(&c->out, "    vx[%d][%u] = vx%zu_%u;\n", dest, lane, n, lane);
        else {
            cdisasm_opcode p = d->opcode[0];
            p.size = 8;
            p.imm += lane * 8;
            snprintf(value, sizeof(value), "vx%zu_%u", n, lane);
            if (!pc_write(c, d, &p, value)) return false;
        }
    }
    if (dest >= 0) c->vector_known = (c->vector_known & ~pc_vector_mask(dest, 16)) | (defined << (dest * 4));
    return c->out.status == XXDECOMPILER_OK;
}
static unsigned pc_vector_unpack_size(unsigned name)
{
    switch (name) {
        case CDISASM_X86_NAME_PUNPCKLBW:
        case CDISASM_X86_NAME_PUNPCKHBW: return 1;
        case CDISASM_X86_NAME_PUNPCKLWD:
        case CDISASM_X86_NAME_PUNPCKHWD: return 2;
        case CDISASM_X86_NAME_PUNPCKLDQ:
        case CDISASM_X86_NAME_PUNPCKHDQ: return 4;
        case CDISASM_X86_NAME_PUNPCKLQDQ:
        case CDISASM_X86_NAME_PUNPCKHQDQ: return 8;
        default: return 0;
    }
}
/* Interleave selected halves, snapshotting both inputs before any write. Each
 * output dword is defined only if all of its contributing input dwords are. */
static bool pc_vector_unpack(pc_context *c, const cdisasm_instruction *d, unsigned bytes)
{
    if (d->operand_count != 2 || d->opcode[0].size != 16 || d->opcode[1].size != 16) return false;
    int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || (src < 0 && d->opcode[1].type != CDISASM_OPERAND_MEMORY)) return false;
    bool high = d->name_id == CDISASM_X86_NAME_PUNPCKHBW || d->name_id == CDISASM_X86_NAME_PUNPCKHWD || d->name_id == CDISASM_X86_NAME_PUNPCKHDQ ||
                d->name_id == CDISASM_X86_NAME_PUNPCKHQDQ;
    unsigned left = (unsigned)(c->vector_known >> (dest * 4)) & 15;
    unsigned right = src >= 0 ? (unsigned)(c->vector_known >> (src * 4)) & 15 : 15, defined = 15;
    size_t n = c->temporary++;
    char value[300];
    for (unsigned lane = 0; lane < 2; lane++) {
        if (src >= 0) snprintf(value, sizeof(value), "vx[%d][%u]", src, lane);
        else {
            cdisasm_opcode operand = d->opcode[1];
            operand.size = 8;
            operand.imm += lane * 8;
            if (!pc_read(c, d, &operand, value, sizeof(value))) return false;
        }
        xdc_printf(&c->out, "    uint64_t ul%zu_%u=vx[%d][%u], ur%zu_%u=%s;\n", n, lane, dest, lane, n, lane, value);
    }
    xdc_printf(&c->out, "    uint64_t uv%zu_0=0, uv%zu_1=0;\n", n, n);
    for (unsigned output = 0; output < 16; output += bytes) {
        bool use_right = (output / bytes) & 1;
        unsigned input = (high ? 8 : 0) + (output / (2 * bytes)) * bytes;
        unsigned known = use_right ? right : left;
        for (unsigned b = 0; b < bytes; b++)
            if (!(known & (1u << ((input + b) / 4)))) defined &= ~(1u << ((output + b) / 4));
        xdc_printf(&c->out, "    uv%zu_%u |= ((u%c%zu_%u >> %u) & UINT64_C(%" PRIu64 ")) << %u;\n", n, output / 8, use_right ? 'r' : 'l', n, input / 8, (input % 8) * 8,
                   pc_mask(bytes), (output % 8) * 8);
    }
    xdc_printf(&c->out, "    vx[%d][0]=uv%zu_0; vx[%d][1]=uv%zu_1;\n", dest, n, dest, n);
    c->vector_known = (c->vector_known & ~pc_vector_mask(dest, 16)) | ((uint64_t)defined << (dest * 4));
    return c->out.status == XXDECOMPILER_OK;
}
/* Legacy MOVD/MOVQ zero the unused XMM bits; stores copy only the low scalar. */
static bool pc_vector_scalar_move(pc_context *c, const cdisasm_instruction *d)
{
    int src, dest;
    unsigned bytes = d->name_id == CDISASM_X86_NAME_MOVD ? 4 : 8;
    size_t n = c->temporary++;
    char value[300], temp[64];
    if (d->operand_count != 2) return false;
    src = pc_vector_reg(d->opcode + 1);
    dest = pc_vector_reg(d->opcode);
    if (src < 0 && dest < 0) return false; /* MMX is deliberately not accepted. */
    if (src >= 0) {
        if (!pc_vector_require(c, src, bytes)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else {
        if (d->opcode[1].size != bytes || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    }
    xdc_printf(&c->out, "    uint64_t vx%zu_0 = (uint%u_t)(%s);\n", n, bytes * 8, value);
    if (dest >= 0) {
        xdc_printf(&c->out, "    vx[%d][0] = vx%zu_0; vx[%d][1] = 0;\n", dest, n, dest);
        pc_vector_define(c, dest, 16);
    } else {
        if (d->opcode[0].size != bytes) return false;
        snprintf(temp, sizeof(temp), "vx%zu_0", n);
        if (!pc_write(c, d, d->opcode, temp)) return false;
    }
    return c->out.status == XXDECOMPILER_OK;
}
/* Scalar SSE register copies preserve upper bits; memory loads clear them. */
static bool pc_float_literal_nearest(uint64_t bits, unsigned bytes, char *out, size_t size)
{
    double value;
    if (FLT_RADIX != 2 || FLT_MANT_DIG != 24 || DBL_MANT_DIG != 53 || sizeof(float) != 4 || sizeof(double) != 8) return false;
    if (bytes == 4) {
        uint32_t raw = (uint32_t)bits;
        float f;
        if ((raw & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000)) return false;
        memcpy(&f, &raw, 4);
        value = f;
    } else {
        if ((bits & UINT64_C(0x7ff0000000000000)) == UINT64_C(0x7ff0000000000000)) return false;
        memcpy(&value, &bits, 8);
    }
    for (int precision = 1; precision <= (bytes == 4 ? 9 : 17); precision++) {
        char *end;
        uint64_t roundtrip = 0;
        snprintf(out, size, "%.*g", precision, value);
        /* Keep generated C independent of locale-specific decimal separators. */
        if (strspn(out, "-+0123456789.eE") != strlen(out)) return false;
        double parsed = strtod(out, &end);
        if (*end) return false;
        if (bytes == 4) {
            float f = (float)parsed;
            uint32_t raw;
            memcpy(&raw, &f, 4);
            roundtrip = raw;
        } else memcpy(&roundtrip, &parsed, 8);
        if (roundtrip == bits) {
            if (!strchr(out, '.') && !strchr(out, 'e') && !strchr(out, 'E')) {
                size_t length = strlen(out);
                if (length + 3 > size) return false;
                memcpy(out + length, ".0", 3);
            }
            /* A rounded double-to-float assignment could depend on the runtime
             * rounding mode. Use a float literal unless the double is exact. */
            if (bytes == 4 && parsed != value) {
                size_t length = strlen(out);
                if (length + 2 > size) return false;
                memcpy(out + length, "f", 2);
            }
            return true;
        }
    }
    return false;
}
static bool pc_float_literal(uint64_t bits, unsigned bytes, char *out, size_t size)
{
    fenv_t environment;
    if (fegetround() != FE_TONEAREST || feholdexcept(&environment)) return false;
    bool result = pc_float_literal_nearest(bits, bytes, out, size);
    if (fesetenv(&environment)) return false;
    return result;
}
/* Fold an immutable scalar load/store pair, possibly connected by same-width
 * scalar register copies. The load retains its original addressing metadata. */
static bool pc_float_literal_store(pc_context *c, const cdisasm_instruction *load, const cdisasm_instruction *store)
{
    unsigned bytes = load->name_id == CDISASM_X86_NAME_MOVSS ? 4 : 8;
    uint64_t value;
    char literal[64], access[180], address[200];
    xxdecompiler_type_kind type;
    size_t global_index = SIZE_MAX;
    if (store->name_id != load->name_id || store->operand_count != 2 || load->operand_count != 2 || pc_vector_reg(load->opcode) < 0 ||
        pc_vector_reg(store->opcode + 1) != pc_vector_reg(load->opcode) || load->opcode[1].type != CDISASM_OPERAND_MEMORY ||
        store->opcode[0].type != CDISASM_OPERAND_MEMORY || load->opcode[1].size != bytes || store->opcode[0].size != bytes ||
        (store->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_LOCK | CDISASM_PREFIX_HLE_MASK | CDISASM_PREFIX_APX_NDD | CDISASM_PREFIX_APX_NF | CDISASM_PREFIX_APX_ZU |
                                CDISASM_X86_INSTRUCTION_FLAG_OPERANDS_OPAQUE)) ||
        !pc_readonly_value(c, load, load->opcode + 1, &value) || !pc_float_literal(value, bytes, literal, sizeof(literal)) ||
        pc_readonly_store(c, store, store->opcode) || !pc_address(c, store, store->opcode, address, sizeof(address)) ||
        !pc_named_access(c, store, store->opcode, access, sizeof(access), &type, &global_index) || pc_float_bits(type) != bytes * 8)
        return false;
    if (global_index != SIZE_MAX) c->used_globals |= UINT64_C(1) << global_index;
    xdc_printf(&c->out, "    %s = %s;\n", access, literal);
    pc_store_barrier(c, store->opcode);
    return true;
}
static bool pc_vector_float_move(pc_context *c, const cdisasm_instruction *d)
{
    int src, dest;
    unsigned bytes = d->name_id == CDISASM_X86_NAME_MOVSS ? 4 : 8;
    size_t n = c->temporary++;
    char value[300], temp[64];
    if (d->operand_count != 2) return false;
    src = pc_vector_reg(d->opcode + 1);
    dest = pc_vector_reg(d->opcode);
    if (src < 0 && dest < 0) return false; /* Exclude string MOVSD. */
    if (src >= 0) {
        if (!pc_vector_require(c, src, bytes)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else {
        if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != bytes || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    }
    xdc_printf(&c->out, "    uint64_t vx%zu_0 = (uint%u_t)(%s);\n", n, bytes * 8, value);
    if (dest >= 0) {
        if (src >= 0 && bytes == 4) xdc_printf(&c->out, "    vx[%d][0] = (vx[%d][0] & UINT64_C(0xffffffff00000000)) | vx%zu_0;\n", dest, dest, n);
        else xdc_printf(&c->out, "    vx[%d][0] = vx%zu_0;\n", dest, n);
        if (src < 0) xdc_printf(&c->out, "    vx[%d][1] = 0;\n", dest);
        pc_vector_define(c, dest, src < 0 ? 16 : bytes);
    } else {
        if (d->opcode[0].type != CDISASM_OPERAND_MEMORY || d->opcode[0].size != bytes) return false;
        snprintf(temp, sizeof(temp), "vx%zu_0", n);
        if (!pc_write(c, d, d->opcode, temp)) return false;
    }
    return c->out.status == XXDECOMPILER_OK;
}
/* Construct IEEE-754 bits directly, independent of host floating-point mode. */
static bool pc_integer_to_float(pc_context *c, const cdisasm_instruction *d)
{
    int dest;
    unsigned bits, p, bias;
    size_t n = c->temporary++;
    char value[300];
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    dest = pc_vector_reg(d->opcode);
    bits = d->opcode[1].size * 8;
    if (dest < 0 || (bits != 32 && bits != 64) || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    p = d->name_id == CDISASM_X86_NAME_CVTSI2SS ? 23 : 52;
    bias = p == 23 ? 127 : 1023;
    xdc_printf(&c->out, "    {\n    uint64_t vxinput%zu = (uint%u_t)(%s);\n", n, bits, value);
    xdc_printf(&c->out, "    uint64_t vxsign%zu = vxinput%zu >> %u;\n", n, n, bits - 1);
    xdc_printf(&c->out, "    uint64_t vxmag%zu = vxsign%zu ? (uint%u_t)(UINT64_C(0) - vxinput%zu) : vxinput%zu;\n", n, n, bits, n, n);
    xdc_printf(&c->out, "    uint64_t vxresult%zu = 0;\n    if (vxmag%zu) {\n", n, n);
    xdc_printf(&c->out, "    unsigned vxexp%zu = 0;\n    for (uint64_t vxtop%zu = vxmag%zu; vxtop%zu >>= 1;) ++vxexp%zu;\n", n, n, n, n, n);
    xdc_printf(&c->out, "    uint64_t vxsig%zu;\n    if (vxexp%zu <= %u) vxsig%zu = vxmag%zu << (%u - vxexp%zu);\n    else {\n", n, n, p, n, n, p, n);
    xdc_printf(&c->out, "    unsigned vxshift%zu = vxexp%zu - %u;\n    vxsig%zu = vxmag%zu >> vxshift%zu;\n", n, n, p, n, n, n);
    xdc_printf(&c->out, "    uint64_t vxhalf%zu = UINT64_C(1) << (vxshift%zu - 1);\n    uint64_t vxrem%zu = vxmag%zu & ((vxhalf%zu << 1) - 1);\n", n, n, n, n, n);
    xdc_printf(&c->out, "    if (vxrem%zu > vxhalf%zu || (vxrem%zu == vxhalf%zu && (vxsig%zu & 1))) ++vxsig%zu;\n", n, n, n, n, n, n);
    xdc_printf(&c->out, "    if (vxsig%zu == (UINT64_C(1) << %u)) { vxsig%zu >>= 1; ++vxexp%zu; }\n    }\n", n, p + 1, n, n);
    xdc_printf(&c->out, "    vxresult%zu = (vxsign%zu << %u) | ((uint64_t)(vxexp%zu + %u) << %u) | (vxsig%zu & UINT64_C(0x%" PRIx64 "));\n    }\n", n, n,
               p == 23 ? 31 : 63, n, bias, p, n, (UINT64_C(1) << p) - 1);
    if (p == 23) xdc_printf(&c->out, "    vx[%d][0] = (vx[%d][0] & UINT64_C(0xffffffff00000000)) | vxresult%zu;\n", dest, dest, n);
    else xdc_printf(&c->out, "    vx[%d][0] = vxresult%zu;\n", dest, n);
    pc_vector_define(c, dest, p == 23 ? 4 : 8);
    xdc_append(&c->out, "    }\n");
    return c->out.status == XXDECOMPILER_OK;
}
/* Four signed dwords to IEEE single, with architectural nearest-even rounding.
 * Snapshot all source bits before writing a possibly aliased destination. */
static bool pc_packed_integer_to_float(pc_context *c, const cdisasm_instruction *d)
{
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || d->opcode[0].size != 16 || d->opcode[1].size != 16) return false;
    if (src >= 0 && !pc_vector_require(c, src, 16)) return false;
    if (src < 0 && d->opcode[1].type != CDISASM_OPERAND_MEMORY) return false;
    size_t n = c->temporary++;
    char value[300];
    for (unsigned lane = 0; lane < 2; lane++) {
        if (src >= 0) snprintf(value, sizeof(value), "vx[%d][%u]", src, lane);
        else {
            cdisasm_opcode p = d->opcode[1];
            p.size = 8;
            p.imm += lane * 8;
            if (!pc_read(c, d, &p, value, sizeof(value))) return false;
        }
        xdc_printf(&c->out, "    uint64_t vi%zu_%u = %s;\n", n, lane, value);
    }
    xdc_printf(&c->out, "    { uint64_t inputs[2] = {vi%zu_0,vi%zu_1}, outputs[2] = {0,0};\n", n, n);
    xdc_append(&c->out,
               "    for (unsigned lane=0; lane<4; lane++) {\n"
               "    uint32_t input=(uint32_t)(inputs[lane/2] >> ((lane%2)*32));\n"
               "    uint32_t sign=input>>31, mag=sign ? UINT32_C(0)-input : input, result=0;\n"
               "    if (mag) { unsigned exponent=0; for(uint32_t top=mag; top>>=1;) exponent++;\n"
               "    uint32_t sig; if(exponent<=23) sig=mag<<(23-exponent); else {\n"
               "    unsigned shift=exponent-23; sig=mag>>shift; uint32_t half=UINT32_C(1)<<(shift-1);\n"
               "    uint32_t remainder=mag&((half<<1)-1);\n"
               "    if(remainder>half || (remainder==half && (sig&1))) sig++;\n"
               "    if(sig==(UINT32_C(1)<<24)) {sig>>=1;exponent++;} }\n"
               "    result=(sign<<31)|((exponent+127)<<23)|(sig&UINT32_C(0x7fffff)); }\n"
               "    outputs[lane/2]|=(uint64_t)result<<((lane%2)*32); }\n");
    xdc_printf(&c->out, "    vx[%d][0]=outputs[0]; vx[%d][1]=outputs[1]; }\n", dest, dest);
    pc_vector_define(c, dest, 16);
    return c->out.status == XXDECOMPILER_OK;
}
/* Two signed dwords fit exactly in binary64; no rounding contract is needed. */
static bool pc_packed_integer_to_double(pc_context *c, const cdisasm_instruction *d)
{
    if (d->operand_count != 2) return false;
    int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
    char input[300];
    size_t n = c->temporary++;
    if (dest < 0 || d->opcode[0].size != 16) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, 8)) return false;
        snprintf(input, sizeof(input), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != 8 || !pc_read(c, d, d->opcode + 1, input, sizeof(input))) return false;
    xdc_printf(&c->out, "    uint64_t vi%zu = %s;\n", n, input);
    xdc_printf(&c->out,
               "    for (unsigned lane=0; lane<2; lane++) {\n"
               "    uint32_t input=(uint32_t)(vi%zu >> (lane*32));\n"
               "    uint32_t sign=input>>31, mag=sign ? UINT32_C(0)-input : input;\n"
               "    uint64_t result=0;\n"
               "    if (mag) { unsigned exponent=0; for(uint32_t top=mag; top>>=1;) exponent++;\n"
               "    result=((uint64_t)sign<<63)|((uint64_t)(exponent+1023)<<52)|\n"
               "        (((uint64_t)mag<<(52-exponent))&UINT64_C(0xfffffffffffff)); }\n"
               "    vx[%d][lane]=result; }\n",
               n, dest);
    pc_vector_define(c, dest, 16);
    return c->out.status == XXDECOMPILER_OK;
}
/* Truncating scalar conversions return integer-indefinite on invalid input. */
static bool pc_float_to_integer(pc_context *c, const cdisasm_instruction *d)
{
    int dest, src;
    unsigned width, p, bias;
    size_t n = c->temporary++;
    char input[300], result[64];
    bool single = d->name_id == CDISASM_X86_NAME_CVTTSS2SI;
    if (!pc_fp_contract(c) || d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER) return false;
    dest = pc_reg(d->opcode[0].reg);
    width = d->opcode[0].size * 8;
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || (width != 32 && width != 64)) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, single ? 4 : 8)) return false;
        snprintf(input, sizeof(input), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != (single ? 4 : 8) || !pc_read(c, d, d->opcode + 1, input, sizeof(input))) return false;
    p = single ? 23 : 52;
    bias = single ? 127 : 1023;
    snprintf(result, sizeof(result), "vxinteger%zu", n);
    xdc_printf(&c->out, "    uint64_t %s = UINT64_C(1) << %u;\n    {\n    uint64_t vx_input = (uint%u_t)(%s);\n", result, width - 1, single ? 32 : 64, input);
    xdc_printf(&c->out, "    unsigned vx_sign = vx_input >> %u;\n    int vx_exp = (int)((vx_input >> %u) & %u) - %u;\n", single ? 31 : 63, p, single ? 255 : 2047, bias);
    xdc_printf(&c->out, "    if (vx_exp < 0) %s = 0;\n    else if (vx_exp < %u) {\n", result, width);
    xdc_printf(&c->out, "    uint64_t vx_mag = (vx_input & UINT64_C(0x%" PRIx64 ")) | (UINT64_C(1) << %u);\n", (UINT64_C(1) << p) - 1, p);
    xdc_printf(&c->out, "    if (vx_exp > %u) vx_mag <<= vx_exp - %u;\n    else vx_mag >>= %u - vx_exp;\n", p, p, p);
    xdc_printf(&c->out,
               "    uint64_t vx_limit = UINT64_C(1) << %u;\n    if (vx_mag < vx_limit || (vx_sign && vx_mag == vx_limit)) %s = vx_sign ? UINT64_C(0) - vx_mag : "
               "vx_mag;\n    }\n    }\n",
               width - 1, result);
    return pc_write(c, d, d->opcode, result);
}
/* Scalar float format changes preserve the unused destination bits. */
static bool pc_convert_float(pc_context *c, const cdisasm_instruction *d)
{
    int dest, src;
    char value[300];
    bool widen = d->name_id == CDISASM_X86_NAME_CVTSS2SD;
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    dest = pc_vector_reg(d->opcode);
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, widen ? 4 : 8)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != (widen ? 4 : 8) || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    xdc_printf(&c->out, "    {\n    uint64_t vx_input = (uint%u_t)(%s);\n", widen ? 32 : 64, value);
    if (widen) {
        xdc_append(&c->out,
                   "    uint64_t vx_sign = (vx_input & UINT64_C(0x80000000)) << 32;\n"
                   "    unsigned vx_exp = (vx_input >> 23) & 255;\n"
                   "    uint64_t vx_fraction = vx_input & 0x7fffff, vx_result;\n"
                   "    if (vx_exp == 255) vx_result = vx_sign | UINT64_C(0x7ff0000000000000) | (vx_fraction << 29) | (vx_fraction ? UINT64_C(0x8000000000000) : 0);\n"
                   "    else if (vx_exp) vx_result = vx_sign | ((uint64_t)(vx_exp + 896) << 52) | (vx_fraction << 29);\n"
                   "    else if (!vx_fraction) vx_result = vx_sign;\n"
                   "    else {\n"
                   "        unsigned vx_top = 0;\n"
                   "        for (uint64_t vx_scan = vx_fraction; vx_scan >>= 1;) ++vx_top;\n"
                   "        vx_result = vx_sign | ((uint64_t)(vx_top + 874) << 52) | ((vx_fraction ^ (UINT64_C(1) << vx_top)) << (52 - vx_top));\n"
                   "    }\n");
        xdc_printf(&c->out, "    vx[%d][0] = vx_result;\n", dest);
    } else {
        xdc_append(&c->out,
                   "    uint64_t vx_sign = (vx_input >> 32) & UINT64_C(0x80000000);\n"
                   "    unsigned vx_exp = (vx_input >> 52) & 2047;\n"
                   "    uint64_t vx_fraction = vx_input & UINT64_C(0xfffffffffffff), vx_result;\n"
                   "    if (vx_exp == 2047) vx_result = vx_sign | 0x7f800000u | (vx_fraction ? ((vx_fraction >> 29) | 0x400000u) : 0);\n"
                   "    else if (!vx_exp && !vx_fraction) vx_result = vx_sign;\n"
                   "    else {\n"
                   "        uint64_t vx_mag = vx_fraction | (vx_exp ? (UINT64_C(1) << 52) : 0);\n"
                   "        int vx_scale = (vx_exp ? (int)vx_exp - 1023 : -1022) - 52;\n"
                   "        int vx_top = 0;\n"
                   "        for (uint64_t vx_scan = vx_mag; vx_scan >>= 1;) ++vx_top;\n"
                   "        int vx_output_exp = vx_top + vx_scale;\n"
                   "        int vx_shift = vx_output_exp < -126 ? -149 - vx_scale : vx_top - 23;\n"
                   "        uint64_t vx_sig;\n"
                   "        if (vx_shift <= 0) vx_sig = vx_mag << -vx_shift;\n"
                   "        else if (vx_shift >= 64) vx_sig = 0;\n"
                   "        else {\n"
                   "            uint64_t vx_half = UINT64_C(1) << (vx_shift - 1);\n"
                   "            uint64_t vx_rem = vx_mag & ((vx_half << 1) - 1);\n"
                   "            vx_sig = vx_mag >> vx_shift;\n"
                   "            if (vx_rem > vx_half || (vx_rem == vx_half && (vx_sig & 1))) ++vx_sig;\n"
                   "        }\n"
                   "        if (vx_output_exp < -126) vx_result = vx_sign | vx_sig;\n"
                   "        else {\n"
                   "            if (vx_sig >= 0x1000000u) {vx_sig >>= 1; ++vx_output_exp;}\n"
                   "            vx_result = vx_output_exp > 127 ? vx_sign | 0x7f800000u : vx_sign | ((uint64_t)(vx_output_exp + 127) << 23) | (vx_sig & 0x7fffffu);\n"
                   "        }\n"
                   "    }\n");
        xdc_printf(&c->out, "    vx[%d][0] = (vx[%d][0] & UINT64_C(0xffffffff00000000)) | vx_result;\n", dest, dest);
    }
    pc_vector_define(c, dest, widen ? 8 : 4);
    xdc_append(&c->out, "    }\n");
    return c->out.status == XXDECOMPILER_OK;
}
/* Guard/round/sticky arithmetic for nearest-even scalar addition/subtraction. */
static bool pc_float_add_name(unsigned name)
{
    return name == CDISASM_X86_NAME_ADDSS || name == CDISASM_X86_NAME_ADDSD || name == CDISASM_X86_NAME_SUBSS || name == CDISASM_X86_NAME_SUBSD;
}
static bool pc_add_float(pc_context *c, const cdisasm_instruction *d)
{
    int dest, src;
    char value[300];
    bool single = d->name_id == CDISASM_X86_NAME_ADDSS || d->name_id == CDISASM_X86_NAME_SUBSS;
    bool subtract = d->name_id == CDISASM_X86_NAME_SUBSS || d->name_id == CDISASM_X86_NAME_SUBSD;
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    dest = pc_vector_reg(d->opcode);
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || !pc_vector_require(c, dest, single ? 4 : 8)) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, single ? 4 : 8)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != (single ? 4 : 8) || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    xdc_printf(&c->out, "    {\n    const unsigned vx_p = %u, vx_subtract = %u;\n    uint64_t vx_a = (uint%u_t)vx[%d][0], vx_b = (uint%u_t)(%s);\n", single ? 23 : 52,
               subtract ? 1 : 0, single ? 32 : 64, dest, single ? 32 : 64, value);
    xdc_append(&c->out,
               "    uint64_t vx_signmask = UINT64_C(1) << (vx_p == 23 ? 31 : 63);\n"
               "    uint64_t vx_fractionmask = (UINT64_C(1) << vx_p) - 1;\n"
               "    unsigned vx_maxexp = vx_p == 23 ? 255 : 2047;\n"
               "    uint64_t vx_inf = (uint64_t)vx_maxexp << vx_p;\n"
               "    uint64_t vx_aa = vx_a & ~vx_signmask, vx_bb = vx_b & ~vx_signmask, vx_result;\n"
               "    if (vx_aa > vx_inf) vx_result = vx_a | (UINT64_C(1) << (vx_p - 1));\n"
               "    else if (vx_bb > vx_inf) vx_result = vx_b | (UINT64_C(1) << (vx_p - 1));\n"
               "    else {\n"
               "        if (vx_subtract) vx_b ^= vx_signmask;\n"
               "        uint64_t vx_sa = vx_a & vx_signmask, vx_sb = vx_b & vx_signmask;\n"
               "        if (vx_aa == vx_inf || vx_bb == vx_inf) {\n"
               "            if (vx_aa == vx_inf && vx_bb == vx_inf && vx_sa != vx_sb)\n"
               "                vx_result = vx_signmask | vx_inf | (UINT64_C(1) << (vx_p - 1));\n"
               "            else vx_result = vx_aa == vx_inf ? vx_a : vx_b;\n"
               "        } else {\n"
               "            unsigned vx_ea = vx_aa >> vx_p, vx_eb = vx_bb >> vx_p;\n"
               "            uint64_t vx_ma = (vx_aa & vx_fractionmask) | (vx_ea ? UINT64_C(1) << vx_p : 0);\n"
               "            uint64_t vx_mb = (vx_bb & vx_fractionmask) | (vx_eb ? UINT64_C(1) << vx_p : 0);\n"
               "            if (!vx_ea) vx_ea = 1;\n"
               "            if (!vx_eb) vx_eb = 1;\n"
               "            if (vx_ea < vx_eb || (vx_ea == vx_eb && vx_ma < vx_mb)) {\n"
               "                unsigned vx_et = vx_ea; vx_ea = vx_eb; vx_eb = vx_et;\n"
               "                uint64_t vx_mt = vx_ma; vx_ma = vx_mb; vx_mb = vx_mt;\n"
               "                uint64_t vx_st = vx_sa; vx_sa = vx_sb; vx_sb = vx_st;\n"
               "            }\n"
               "            vx_ma <<= 3; vx_mb <<= 3;\n"
               "            unsigned vx_distance = vx_ea - vx_eb;\n"
               "            if (vx_distance >= 64) vx_mb = vx_mb != 0;\n"
               "            else if (vx_distance) vx_mb = (vx_mb >> vx_distance) | ((vx_mb & ((UINT64_C(1) << vx_distance) - 1)) != 0);\n"
               "            uint64_t vx_sig = vx_sa == vx_sb ? vx_ma + vx_mb : vx_ma - vx_mb;\n"
               "            if (!vx_sig) vx_result = vx_sa == vx_sb ? vx_sa : 0;\n"
               "            else {\n"
               "                if (vx_sig >= (UINT64_C(1) << (vx_p + 4))) {\n"
               "                    vx_sig = (vx_sig >> 1) | (vx_sig & 1); ++vx_ea;\n"
               "                }\n"
               "                while (vx_ea > 1 && vx_sig < (UINT64_C(1) << (vx_p + 3))) { vx_sig <<= 1; --vx_ea; }\n"
               "                unsigned vx_round = vx_sig & 7;\n"
               "                vx_sig >>= 3;\n"
               "                if (vx_round > 4 || (vx_round == 4 && (vx_sig & 1))) ++vx_sig;\n"
               "                if (vx_sig >= (UINT64_C(1) << (vx_p + 1))) { vx_sig >>= 1; ++vx_ea; }\n"
               "                if (vx_ea >= vx_maxexp) vx_result = vx_sa | vx_inf;\n"
               "                else vx_result = vx_sa | ((vx_sig >= (UINT64_C(1) << vx_p) ? (uint64_t)vx_ea : 0) << vx_p) | (vx_sig & vx_fractionmask);\n"
               "            }\n"
               "        }\n"
               "    }\n");
    if (single) xdc_printf(&c->out, "    vx[%d][0] = (vx[%d][0] & UINT64_C(0xffffffff00000000)) | vx_result;\n", dest, dest);
    else xdc_printf(&c->out, "    vx[%d][0] = vx_result;\n", dest);
    xdc_append(&c->out, "    }\n");
    return c->out.status == XXDECOMPILER_OK;
}
/* Restoring binary division retains guard/round/sticky bits without host FP. */
static bool pc_divide_float(pc_context *c, const cdisasm_instruction *d)
{
    int dest, src;
    char value[300];
    bool single = d->name_id == CDISASM_X86_NAME_DIVSS;
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    dest = pc_vector_reg(d->opcode);
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || !pc_vector_require(c, dest, single ? 4 : 8)) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, single ? 4 : 8)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != (single ? 4 : 8) || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    xdc_printf(&c->out, "    {\n    const unsigned vx_p = %u;\n    uint64_t vx_a = (uint%u_t)vx[%d][0], vx_b = (uint%u_t)(%s);\n", single ? 23 : 52, single ? 32 : 64,
               dest, single ? 32 : 64, value);
    xdc_append(&c->out,
               "    uint64_t vx_signmask = UINT64_C(1) << (vx_p == 23 ? 31 : 63);\n"
               "    uint64_t vx_fractionmask = (UINT64_C(1) << vx_p) - 1;\n"
               "    int vx_maxexp = vx_p == 23 ? 255 : 2047, vx_bias = vx_maxexp / 2;\n"
               "    uint64_t vx_inf = (uint64_t)vx_maxexp << vx_p;\n"
               "    uint64_t vx_aa = vx_a & ~vx_signmask, vx_bb = vx_b & ~vx_signmask;\n"
               "    uint64_t vx_sign = (vx_a ^ vx_b) & vx_signmask, vx_result;\n"
               "    if (vx_aa > vx_inf) vx_result = vx_a | (UINT64_C(1) << (vx_p - 1));\n"
               "    else if (vx_bb > vx_inf) vx_result = vx_b | (UINT64_C(1) << (vx_p - 1));\n"
               "    else if ((!vx_aa && !vx_bb) || (vx_aa == vx_inf && vx_bb == vx_inf))\n"
               "        vx_result = vx_signmask | vx_inf | (UINT64_C(1) << (vx_p - 1));\n"
               "    else if (vx_aa == vx_inf || !vx_bb) vx_result = vx_sign | vx_inf;\n"
               "    else if (!vx_aa || vx_bb == vx_inf) vx_result = vx_sign;\n"
               "    else {\n"
               "        int vx_ea = vx_aa >> vx_p, vx_eb = vx_bb >> vx_p;\n"
               "        uint64_t vx_ma = (vx_aa & vx_fractionmask) | (vx_ea ? UINT64_C(1) << vx_p : 0);\n"
               "        uint64_t vx_mb = (vx_bb & vx_fractionmask) | (vx_eb ? UINT64_C(1) << vx_p : 0);\n"
               "        if (!vx_ea) vx_ea = 1;\n"
               "        if (!vx_eb) vx_eb = 1;\n"
               "        while (vx_ma < (UINT64_C(1) << vx_p)) { vx_ma <<= 1; --vx_ea; }\n"
               "        while (vx_mb < (UINT64_C(1) << vx_p)) { vx_mb <<= 1; --vx_eb; }\n"
               "        int vx_exp = vx_ea - vx_eb + vx_bias;\n"
               "        if (vx_ma < vx_mb) { vx_ma <<= 1; --vx_exp; }\n"
               "        uint64_t vx_sig = 0;\n"
               "        for (unsigned vx_i = 0; vx_i < vx_p + 4; ++vx_i) {\n"
               "            vx_sig <<= 1;\n"
               "            if (vx_ma >= vx_mb) { vx_sig |= 1; vx_ma -= vx_mb; }\n"
               "            vx_ma <<= 1;\n"
               "        }\n"
               "        vx_sig |= vx_ma != 0;\n"
               "        if (vx_exp < 1) {\n"
               "            unsigned vx_shift = 1 - vx_exp;\n"
               "            if (vx_shift >= 64) vx_sig = vx_sig != 0;\n"
               "            else vx_sig = (vx_sig >> vx_shift) | ((vx_sig & ((UINT64_C(1) << vx_shift) - 1)) != 0);\n"
               "            vx_exp = 1;\n"
               "        }\n"
               "        unsigned vx_round = vx_sig & 7;\n"
               "        vx_sig >>= 3;\n"
               "        if (vx_round > 4 || (vx_round == 4 && (vx_sig & 1))) ++vx_sig;\n"
               "        if (vx_sig >= (UINT64_C(1) << (vx_p + 1))) { vx_sig >>= 1; ++vx_exp; }\n"
               "        if (vx_exp >= vx_maxexp) vx_result = vx_sign | vx_inf;\n"
               "        else vx_result = vx_sign | ((vx_sig >= (UINT64_C(1) << vx_p) ? (uint64_t)vx_exp : 0) << vx_p) | (vx_sig & vx_fractionmask);\n"
               "    }\n");
    if (single) xdc_printf(&c->out, "    vx[%d][0] = (vx[%d][0] & UINT64_C(0xffffffff00000000)) | vx_result;\n", dest, dest);
    else xdc_printf(&c->out, "    vx[%d][0] = vx_result;\n", dest);
    xdc_append(&c->out, "    }\n");
    return c->out.status == XXDECOMPILER_OK;
}
/* Binary32 multiplication with gradual underflow and nearest-even rounding. */
static bool pc_multiply_float32(pc_context *c, const cdisasm_instruction *d)
{
    int dest, src;
    char value[300];
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    dest = pc_vector_reg(d->opcode);
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || !pc_vector_require(c, dest, 4)) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, 4)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != 4 || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    xdc_printf(&c->out, "    {\n    uint32_t vx_a = (uint32_t)vx[%d][0], vx_b = (uint32_t)(%s);\n", dest, value);
    xdc_append(&c->out,
               "    uint32_t vx_sign = (vx_a ^ vx_b) & 0x80000000u;\n"
               "    uint32_t vx_aa = vx_a & 0x7fffffffu, vx_bb = vx_b & 0x7fffffffu, vx_result;\n"
               "    if (vx_aa > 0x7f800000u) vx_result = vx_a | 0x00400000u;\n"
               "    else if (vx_bb > 0x7f800000u) vx_result = vx_b | 0x00400000u;\n"
               "    else if ((vx_aa == 0x7f800000u && !vx_bb) || (vx_bb == 0x7f800000u && !vx_aa)) vx_result = 0xffc00000u;\n"
               "    else if (vx_aa == 0x7f800000u || vx_bb == 0x7f800000u) vx_result = vx_sign | 0x7f800000u;\n"
               "    else if (!vx_aa || !vx_bb) vx_result = vx_sign;\n"
               "    else {\n"
               "        int vx_ea = vx_aa >> 23, vx_eb = vx_bb >> 23;\n"
               "        uint64_t vx_ma = (vx_aa & 0x7fffffu) | (vx_ea ? 0x800000u : 0);\n"
               "        uint64_t vx_mb = (vx_bb & 0x7fffffu) | (vx_eb ? 0x800000u : 0);\n"
               "        int vx_scale = (vx_ea ? vx_ea - 127 : -126) + (vx_eb ? vx_eb - 127 : -126) - 46;\n"
               "        uint64_t vx_product = vx_ma * vx_mb;\n"
               "        int vx_top = 0;\n"
               "        for (uint64_t vx_scan = vx_product; vx_scan >>= 1;) ++vx_top;\n"
               "        int vx_exp = vx_top + vx_scale;\n"
               "        int vx_shift = vx_exp < -126 ? -149 - vx_scale : vx_top - 23;\n"
               "        uint64_t vx_sig;\n"
               "        if (vx_shift <= 0) vx_sig = vx_product << -vx_shift;\n"
               "        else if (vx_shift >= 64) vx_sig = 0;\n"
               "        else {\n"
               "            uint64_t vx_half = UINT64_C(1) << (vx_shift - 1);\n"
               "            uint64_t vx_rem = vx_product & ((vx_half << 1) - 1);\n"
               "            vx_sig = vx_product >> vx_shift;\n"
               "            if (vx_rem > vx_half || (vx_rem == vx_half && (vx_sig & 1))) ++vx_sig;\n"
               "        }\n"
               "        if (vx_exp < -126) vx_result = vx_sign | (uint32_t)vx_sig;\n"
               "        else {\n"
               "            if (vx_sig >= 0x1000000u) { vx_sig >>= 1; ++vx_exp; }\n"
               "            vx_result = vx_exp > 127 ? vx_sign | 0x7f800000u : vx_sign | ((uint32_t)(vx_exp + 127) << 23) | ((uint32_t)vx_sig & 0x7fffffu);\n"
               "        }\n"
               "    }\n");
    xdc_printf(&c->out, "    vx[%d][0] = (vx[%d][0] & UINT64_C(0xffffffff00000000)) | vx_result;\n    }\n", dest, dest);
    return c->out.status == XXDECOMPILER_OK;
}
/* Binary64 product uses four 32-bit partial products, never host float or int128. */
static bool pc_multiply_float64(pc_context *c, const cdisasm_instruction *d)
{
    int dest, src;
    char value[300];
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    dest = pc_vector_reg(d->opcode);
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || !pc_vector_require(c, dest, 8)) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, 8)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != 8 || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    xdc_printf(&c->out, "    {\n    uint64_t vx_a = vx[%d][0], vx_b = (uint64_t)(%s);\n", dest, value);
    xdc_append(
        &c->out,
        "    uint64_t vx_sign = (vx_a ^ vx_b) & UINT64_C(0x8000000000000000);\n"
        "    uint64_t vx_aa = vx_a & UINT64_C(0x7fffffffffffffff), vx_bb = vx_b & UINT64_C(0x7fffffffffffffff), vx_result;\n"
        "    if (vx_aa > UINT64_C(0x7ff0000000000000)) vx_result = vx_a | UINT64_C(0x8000000000000);\n"
        "    else if (vx_bb > UINT64_C(0x7ff0000000000000)) vx_result = vx_b | UINT64_C(0x8000000000000);\n"
        "    else if ((vx_aa == UINT64_C(0x7ff0000000000000) && !vx_bb) || (vx_bb == UINT64_C(0x7ff0000000000000) && !vx_aa)) vx_result = UINT64_C(0xfff8000000000000);\n"
        "    else if (vx_aa == UINT64_C(0x7ff0000000000000) || vx_bb == UINT64_C(0x7ff0000000000000)) vx_result = vx_sign | UINT64_C(0x7ff0000000000000);\n"
        "    else if (!vx_aa || !vx_bb) vx_result = vx_sign;\n"
        "    else {\n"
        "        int vx_ea = vx_aa >> 52, vx_eb = vx_bb >> 52;\n"
        "        uint64_t vx_ma = (vx_aa & UINT64_C(0xfffffffffffff)) | (vx_ea ? UINT64_C(1) << 52 : 0);\n"
        "        uint64_t vx_mb = (vx_bb & UINT64_C(0xfffffffffffff)) | (vx_eb ? UINT64_C(1) << 52 : 0);\n"
        "        int vx_scale = (vx_ea ? vx_ea - 1023 : -1022) + (vx_eb ? vx_eb - 1023 : -1022) - 104;\n"
        "        uint64_t vx_p0 = (uint64_t)(uint32_t)vx_ma * (uint32_t)vx_mb;\n"
        "        uint64_t vx_p1 = (uint64_t)(uint32_t)vx_ma * (vx_mb >> 32);\n"
        "        uint64_t vx_p2 = (vx_ma >> 32) * (uint32_t)vx_mb;\n"
        "        uint64_t vx_mid = (vx_p0 >> 32) + (uint32_t)vx_p1 + (uint32_t)vx_p2;\n"
        "        uint64_t vx_lo = (vx_mid << 32) | (uint32_t)vx_p0;\n"
        "        uint64_t vx_hi = (vx_ma >> 32) * (vx_mb >> 32) + (vx_p1 >> 32) + (vx_p2 >> 32) + (vx_mid >> 32);\n"
        "        int vx_top = vx_hi ? 64 : 0;\n"
        "        for (uint64_t vx_scan = vx_hi ? vx_hi : vx_lo; vx_scan >>= 1;) ++vx_top;\n"
        "        int vx_exp = vx_top + vx_scale;\n"
        "        int vx_shift = vx_exp < -1022 ? -1074 - vx_scale : vx_top - 52;\n"
        "        uint64_t vx_sig;unsigned vx_above = 0, vx_tie = 0;\n"
        "        if (vx_shift <= 0) vx_sig = vx_lo << -vx_shift;\n"
        "        else if (vx_shift >= 128) vx_sig = 0;\n"
        "        else if (vx_shift < 64) {\n"
        "            uint64_t vx_half = UINT64_C(1) << (vx_shift - 1);\n"
        "            uint64_t vx_rem = vx_lo & ((vx_half << 1) - 1);\n"
        "            vx_sig = (vx_lo >> vx_shift) | (vx_hi << (64 - vx_shift));\n"
        "            vx_above = vx_rem > vx_half;vx_tie = vx_rem == vx_half;\n"
        "        } else if (vx_shift == 64) {\n"
        "            vx_sig = vx_hi;vx_above = vx_lo > (UINT64_C(1) << 63);vx_tie = vx_lo == (UINT64_C(1) << 63);\n"
        "        } else {\n"
        "            unsigned vx_distance = vx_shift - 64;\n"
        "            uint64_t vx_half = UINT64_C(1) << (vx_distance - 1);\n"
        "            uint64_t vx_rem = vx_hi & ((vx_half << 1) - 1);\n"
        "            vx_sig = vx_hi >> vx_distance;\n"
        "            vx_above = vx_rem > vx_half || (vx_rem == vx_half && vx_lo);vx_tie = vx_rem == vx_half && !vx_lo;\n"
        "        }\n"
        "        if (vx_above || (vx_tie && (vx_sig & 1))) ++vx_sig;\n"
        "        if (vx_exp < -1022) vx_result = vx_sign | vx_sig;\n"
        "        else {\n"
        "            if (vx_sig >= (UINT64_C(1) << 53)) {vx_sig >>= 1; ++vx_exp;}\n"
        "            vx_result = vx_exp > 1023 ? vx_sign | UINT64_C(0x7ff0000000000000) : vx_sign | ((uint64_t)(vx_exp + 1023) << 52) | (vx_sig & "
        "UINT64_C(0xfffffffffffff));\n"
        "        }\n"
        "    }\n");
    xdc_printf(&c->out, "    vx[%d][0] = vx_result;\n    }\n", dest);
    return c->out.status == XXDECOMPILER_OK;
}
/* Compare IEEE encodings directly: host rounding/NaN behavior is irrelevant.
 * The existing FP contract supplies masked exceptions and disables DAZ. */
static bool pc_float_compare(pc_context *c, const cdisasm_instruction *d)
{
    unsigned bytes = (d->name_id == CDISASM_X86_NAME_COMISS || d->name_id == CDISASM_X86_NAME_UCOMISS) ? 4 : 8;
    if (!pc_fp_contract(c) || d->operand_count != 2) return false;
    int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
    char value[300];
    if (dest < 0 || !pc_vector_require(c, dest, bytes)) return false;
    if (src >= 0) {
        if (!pc_vector_require(c, src, bytes)) return false;
        snprintf(value, sizeof(value), "vx[%d][0]", src);
    } else {
        if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || d->opcode[1].size != bytes || !pc_read(c, d, d->opcode + 1, value, sizeof(value))) return false;
    }
    size_t n = c->temporary++;
    unsigned bits = bytes * 8;
    uint64_t magnitude = bytes == 4 ? UINT64_C(0x7fffffff) : UINT64_C(0x7fffffffffffffff);
    uint64_t infinity = bytes == 4 ? UINT64_C(0x7f800000) : UINT64_C(0x7ff0000000000000);
    xdc_printf(&c->out, "    uint%u_t fa%zu=(uint%u_t)vx[%d][0], fb%zu=(uint%u_t)(%s);\n", bits, n, bits, dest, n, bits, value);
    xdc_printf(&c->out, "    uint%u_t fm%zu=fa%zu & UINT64_C(%" PRIu64 "), fn%zu=fb%zu & UINT64_C(%" PRIu64 ");\n", bits, n, n, magnitude, n, n, magnitude);
    xdc_printf(&c->out, "    uint8_t pf%zu=(fm%zu > UINT64_C(%" PRIu64 ") || fn%zu > UINT64_C(%" PRIu64 "));\n", n, n, infinity, n, infinity);
    xdc_printf(&c->out, "    uint8_t zf%zu=pf%zu || fa%zu==fb%zu || (!fm%zu && !fn%zu);\n", n, n, n, n, n, n);
    xdc_printf(&c->out, "    uint8_t cf%zu=pf%zu || (!zf%zu && (((fa%zu ^ fb%zu) >> %u) ? (fa%zu >> %u) : ((fa%zu >> %u) ? fa%zu > fb%zu : fa%zu < fb%zu)));\n", n, n, n,
               n, n, bits - 1, n, bits - 1, n, bits - 1, n, n, n, n);
    xdc_printf(&c->out, "    uint8_t sf%zu=0, of%zu=0;\n", n, n);
    c->comparison = n;
    c->comparison_valid = true;
    c->overflow_unknown = false;
    c->carry_unknown = false;
    c->result_flags_unknown = false;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    memset(&c->sign_test, 0, sizeof(c->sign_test));
    return c->out.status == XXDECOMPILER_OK;
}
/* Packed integer and floating-point logical instructions operate on raw bits. */
static int pc_vector_logic_kind(unsigned name)
{
    switch (name) {
        case CDISASM_X86_NAME_PXOR:
        case CDISASM_X86_NAME_XORPS:
        case CDISASM_X86_NAME_XORPD: return 1;
        case CDISASM_X86_NAME_PAND:
        case CDISASM_X86_NAME_ANDPS:
        case CDISASM_X86_NAME_ANDPD: return 2;
        case CDISASM_X86_NAME_POR:
        case CDISASM_X86_NAME_ORPS:
        case CDISASM_X86_NAME_ORPD: return 3;
        case CDISASM_X86_NAME_PANDN:
        case CDISASM_X86_NAME_ANDNPS:
        case CDISASM_X86_NAME_ANDNPD: return 4;
        default: return 0;
    }
}
static bool pc_vector_logic(pc_context *c, const cdisasm_instruction *d, int kind)
{
    int dest, src;
    unsigned lane;
    size_t n = c->temporary++;
    char value[300];
    bool zero;
    if (d->operand_count != 2 || d->opcode[0].size != 16 || d->opcode[1].size != 16) return false;
    dest = pc_vector_reg(d->opcode);
    src = pc_vector_reg(d->opcode + 1);
    if (dest < 0 || (src < 0 && d->opcode[1].type != CDISASM_OPERAND_MEMORY)) return false;
    zero = src == dest && (kind == 1 || kind == 4);
    uint64_t defined = zero ? 15 : ((c->vector_known >> (dest * 4)) & 15) & (src >= 0 ? ((c->vector_known >> (src * 4)) & 15) : 15);
    for (lane = 0; lane < 2; lane++) {
        if (zero) strcpy(value, "0");
        else if (src >= 0) snprintf(value, sizeof(value), "vx[%d][%u]", src, lane);
        else {
            cdisasm_opcode p = d->opcode[1];
            p.size = 8;
            p.imm += lane * 8;
            if (!pc_read(c, d, &p, value, sizeof(value))) return false;
        }
        /* Capture both lanes before replacing the destination, including aliasing. */
        if (zero) xdc_printf(&c->out, "    uint64_t vx%zu_%u = 0;\n", n, lane);
        else
            xdc_printf(&c->out, "    uint64_t vx%zu_%u = %svx[%d][%u] %s (%s);\n", n, lane, kind == 4 ? "~" : "", dest, lane,
                       kind == 1   ? "^"
                       : kind == 3 ? "|"
                                   : "&",
                       value);
    }
    for (lane = 0; lane < 2; lane++) xdc_printf(&c->out, "    vx[%d][%u] = vx%zu_%u;\n", dest, lane, n, lane);
    c->vector_known = (c->vector_known & ~pc_vector_mask(dest, 16)) | (defined << (dest * 4));
    return c->out.status == XXDECOMPILER_OK;
}
/* RET imm16 with a zero adjustment has the same ABI effect as RET. */
static bool pc_plain_return(const cdisasm_instruction *d)
{
    return d->name_id == CDISASM_X86_NAME_RET && (!d->operand_count || (d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE && !d->opcode[0].imm));
}
static const xxdecompiler_pseudoc_callee *pc_call_binding(const xxdecompiler_pseudoc_function *f, const cdisasm_instruction *d)
{
    if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) return NULL;
    for (size_t i = 0; i < f->callee_count; i++)
        if (f->callees[i].address == d->opcode[0].imm) return f->callees + i;
    return NULL;
}
/* Two independently lifted constant-use stages. Early immediate COPY inputs
 * retain their native (including CRmr32's 64-bit) widths. Typed CALL inputs
 * use the proven ABI widths after constant propagation. Their value IDs are
 * intentionally distinct. Only method-0 neighborhoods are certified here;
 * unrelated p-code is omitted and all open boundaries are marked incomplete. */
#define PC_HASH_OPERATIONS 1024
#define PC_HASH_VALUES (PC_HASH_OPERATIONS * 18)
#define PC_HASH_USES (PC_HASH_OPERATIONS * 16)
typedef struct pc_hash_stage {
    xdc_value values[PC_HASH_VALUES];
    xdc_value_operation operations[PC_HASH_OPERATIONS];
    xdc_value_id inputs[PC_HASH_OPERATIONS][17];
    size_t value_count, operation_count;
} pc_hash_stage;
typedef struct pc_hash_lift {
    pc_hash_stage early, calls;
    pc_hash_use uses[PC_HASH_USES];
    size_t use_count;
    bool unhandled[PC_HASH_OPERATIONS];
} pc_hash_lift;
typedef struct pc_hash_fact {
    bool known;
    uint64_t value;
    xdc_value_id origin;
} pc_hash_fact;
static xdc_value_id pc_hash_value(pc_hash_stage *stage, unsigned bytes, bool constant, uint64_t value)
{
    if (stage->value_count >= PC_HASH_VALUES) return XDC_VALUE_NONE;
    xdc_value_id id = (xdc_value_id)stage->value_count++;
    stage->values[id] = (xdc_value){bytes, constant, value, !constant};
    return id;
}
static bool pc_resolve_hashes(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, size_t *failure_offset)
{
    bool any = false, ok = false, returned = false, epilogue = false;
    for (size_t i = 0; i < f->value_selector_count; i++)
        if (f->value_selectors[i].kind == XXDECOMPILER_PC_SELECTOR_HASH) any = true;
    c->value_selectors = f->value_selectors;
    c->value_selector_count = f->value_selector_count;
    if (!any) return true;
    pc_hash_lift *lift = calloc(1, sizeof(*lift));
    if (!lift) return false;
    pc_hash_fact facts[16] = {0};
    uint32_t sequence = 0;
    size_t off = 0;
    for (unsigned r = 0; r < 16; r++) facts[r].origin = XDC_VALUE_NONE;
    while (off < f->code_size) {
        *failure_offset = off;
        cdisasm_instruction d;
        uint32_t len = xdc_x86_decode64(f->code + off, f->code_size - off, f->address + off, flags, &d);
        if (!len || d.last_error_id || len != d.opcode_size || len > f->code_size - off) goto done;
        if (f->code_valid)
            for (unsigned b = 0; b < len; b++)
                if (!f->code_valid[off + b]) goto done;
        const uint8_t *bytes = f->code + off;
        size_t prefix = 0;
        unsigned rex = 0;
        if (bytes[0] >= 0x40 && bytes[0] <= 0x4f) {
            rex = bytes[0];
            prefix++;
        }
        if (prefix >= len) goto done;
        unsigned opcode = bytes[prefix];
        if (len == 1 && opcode == 0xc3) {
            if (f->returns_value && facts[0].known && facts[0].origin != XDC_VALUE_NONE) lift->unhandled[facts[0].origin] = true;
            returned = true;
            break;
        }
        if (len == 1 && opcode == 0x90) {
            off += len;
            continue;
        }
        if (opcode >= 0x50 && opcode <= 0x57 && len == prefix + 1 && !(rex & 6) && !epilogue) {
            int reg = pc_reg(d.opcode[0].reg);
            if (reg < 0) goto done;
            if (facts[reg].known && facts[reg].origin != XDC_VALUE_NONE) lift->unhandled[facts[reg].origin] = true;
            sequence += 3;
        } else if (opcode >= 0x58 && opcode <= 0x5f && len == prefix + 1 && !(rex & 6)) {
            int reg = pc_reg(d.opcode[0].reg);
            if (reg < 0) goto done;
            facts[reg] = (pc_hash_fact){0, 0, XDC_VALUE_NONE};
            epilogue = true;
        } else if (!epilogue && opcode >= 0xb8 && opcode <= 0xbf && len == prefix + ((rex & 8) ? 9 : 5) && !(rex & 6)) {
            int reg = pc_reg(d.opcode[0].reg);
            if (reg < 0 || (d.opcode[0].size != 4 && d.opcode[0].size != 8)) goto done;
            pc_hash_stage *stage = &lift->early;
            if (stage->operation_count >= PC_HASH_OPERATIONS) goto done;
            xdc_value_id op = (xdc_value_id)stage->operation_count++;
            uint64_t value = d.opcode[1].imm & pc_mask(d.opcode[0].size);
            /* B8 r32 uses CRmr32, which exports the full 64-bit register in
             * long mode. This is one 64-bit COPY, not COPY32 plus INT_ZEXT. */
            xdc_value_id input = pc_hash_value(stage, 8, true, value), output = pc_hash_value(stage, 8, false, 0);
            if (input == XDC_VALUE_NONE || output == XDC_VALUE_NONE) goto done;
            stage->inputs[op][0] = input;
            stage->operations[op] = (xdc_value_operation){d.address, sequence, sequence, XDC_VALUE_COPY, stage->inputs[op], 1, output};
            facts[reg] = (pc_hash_fact){true, value, op};
            sequence++;
        } else if (!epilogue && (opcode == 0x89 || opcode == 0x8b) && (rex & 8) && len == prefix + 2 && (bytes[prefix + 1] & 0xc0) == 0xc0) {
            int dest = pc_reg(d.opcode[0].reg), src = pc_reg(d.opcode[1].reg);
            if (dest < 0 || src < 0) goto done;
            facts[dest] = facts[src];
            sequence++;
        } else if (!epilogue && opcode == 0xe8 && !prefix && len == 5 && d.name_id == CDISASM_X86_NAME_CALL) {
            const xxdecompiler_pseudoc_callee *callee = pc_call_binding(f, &d);
            if (!callee || callee->does_not_return || callee->parameter_count > 16) goto done;
            pc_hash_stage *stage = &lift->calls;
            if (stage->operation_count >= PC_HASH_OPERATIONS) goto done;
            xdc_value_id op = (xdc_value_id)stage->operation_count++;
            stage->inputs[op][0] = pc_hash_value(stage, 8, false, 0); /* RAM target, not constant space. */
            if (stage->inputs[op][0] == XDC_VALUE_NONE) goto done;
            for (size_t j = 0; j < callee->parameter_count; j++) {
                const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + j;
                unsigned bits = pc_type_bits(parameter->type), reg = (unsigned)parameter->reg;
                if (parameter->type < XXDECOMPILER_TYPE_I1 || !bits || reg >= 16 || parameter->buffer_size || parameter->pointee_type) goto done;
                uint64_t value = facts[reg].value & pc_mask(bits / 8);
                xdc_value_id input = pc_hash_value(stage, bits / 8, facts[reg].known, value);
                if (input == XDC_VALUE_NONE) goto done;
                stage->inputs[op][j + 1] = input;
                if (facts[reg].known) {
                    if (lift->use_count >= PC_HASH_USES) goto done;
                    lift->uses[lift->use_count++] = (pc_hash_use){d.address, value, bits, (unsigned)j, input, facts[reg].origin, {0, 0}};
                }
            }
            xdc_value_id output = XDC_VALUE_NONE;
            if (callee->return_type) {
                unsigned bits = pc_type_bits(callee->return_type);
                if (!bits) goto done;
                output = pc_hash_value(stage, bits / 8, false, 0);
                if (output == XDC_VALUE_NONE) goto done;
            }
            stage->operations[op] = (xdc_value_operation){d.address, sequence + 3, sequence + 3, XDC_VALUE_CALL, stage->inputs[op], callee->parameter_count + 1, output};
            for (unsigned reg = 0; reg < 16; reg++)
                if ((callee->clobbered_registers & (1u << reg)) || (reg == 0 && callee->return_type)) facts[reg] = (pc_hash_fact){0, 0, XDC_VALUE_NONE};
            sequence += 4;
        } else goto done;
        off += len;
    }
    if (!returned) goto done;
    for (size_t i = 0; i < f->value_selector_count; i++) {
        const xxdecompiler_pseudoc_value_selector *selector = f->value_selectors + i;
        if (selector->kind != XXDECOMPILER_PC_SELECTOR_HASH) continue;
        /* These stage builders certify only attached method-0 constant inputs.
         * The standalone resolver supports wider graphs, but those contracts
         * must not be inferred from a matching CRC. */
        unsigned method = (unsigned)((selector->identity >> 44) & 15), opcode = (unsigned)((selector->identity >> 37) & 127);
        if (method || (selector->identity & (UINT64_C(1) << 48)) || (opcode != XDC_VALUE_COPY && opcode != XDC_VALUE_CALL)) goto done;
        pc_hash_stage *stage = opcode == XDC_VALUE_COPY ? &lift->early : &lift->calls;
        xdc_value_graph graph = {stage->values, stage->value_count, stage->operations, stage->operation_count, 8, true};
        xdc_value_identity identity;
        if (xdc_value_resolve(&graph, selector->address, selector->identity, &identity) != XDC_VALUE_OK || identity.input_slot < 0 ||
            !stage->values[identity.value].is_constant || stage->values[identity.value].constant != selector->value)
            goto done;
        if (opcode == XDC_VALUE_COPY && lift->unhandled[identity.operation]) goto done;
        c->value_resolutions[i] = (xxdecompiler_pseudoc_value_resolution){
            i, selector->address, selector->identity, selector->value, stage->values[identity.value].size_bytes * 8, (uint32_t)identity.input_slot};
        for (size_t u = 0; u < lift->use_count; u++) {
            pc_hash_use *use = lift->uses + u;
            bool match = opcode == XDC_VALUE_COPY ? use->origin == identity.operation : use->call_value == identity.value;
            if (!match) continue;
            /* Width reduction is proven only when it preserves the complete
             * constant offset. A changed value needs separate symbol-copy
             * semantics; an origin alone does not authorize that conversion. */
            if (opcode == XDC_VALUE_COPY && use->value != selector->value) goto done;
            if ((selector->radix == 0 && ((use->bits != 8 && use->bits != 32) || use->value > 127)) || (use->bits == 64 && use->value == (UINT64_C(1) << 63))) goto done;
            use->selectors[i / 64] |= UINT64_C(1) << (i % 64);
            c->hash_expected[i]++;
        }
        if (!c->hash_expected[i]) goto done; /* Dead or overwritten constants have no rendered use. */
    }
    c->hash_uses = malloc(lift->use_count * sizeof(*c->hash_uses));
    if (lift->use_count && !c->hash_uses) goto done;
    memcpy(c->hash_uses, lift->uses, lift->use_count * sizeof(*c->hash_uses));
    c->hash_use_count = lift->use_count;
    ok = true;
done:
    free(lift);
    return ok;
}
static bool pc_noreturn(const xxdecompiler_pseudoc_function *f, const cdisasm_instruction *d)
{
    const xxdecompiler_pseudoc_callee *callee = pc_call_binding(f, d);
    return callee && callee->does_not_return;
}
/* Also accept the adjacent immediate definition of a call argument. This
 * bounded rule does not approximate Ghidra's general dynamic-hash selector. */
static bool pc_hint_address(const xxdecompiler_pseudoc_function *f, const cdisasm_instruction *call, const xxdecompiler_pseudoc_parameter *parameter, uint64_t address,
                            uint64_t value)
{
    if (address == call->address) return true;
    if (address < f->address || address >= call->address || call->address - address > 15 || address - f->address >= f->code_size) return false;
    size_t offset = (size_t)(address - f->address), length = (size_t)(call->address - address);
    if (length > f->code_size - offset) return false;
    if (f->code_valid)
        for (size_t i = 0; i < length; i++)
            if (!f->code_valid[offset + i]) return false;
    cdisasm_x86_decode_flags flags;
    cdisasm_instruction d;
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK) return false;
    if (xdc_x86_decode64(f->code + offset, length, address, &flags, &d) != length || d.last_error_id ||
        (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_MOVABS) || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER ||
        d.opcode[1].type != CDISASM_OPERAND_IMMEDIATE || (d.opcode[0].size != 4 && d.opcode[0].size != 8) || pc_reg(d.opcode[0].reg) != (int)parameter->reg)
        return false;
    return (d.opcode[1].imm & pc_mask(d.opcode[0].size) & pc_mask(pc_type_bits(parameter->type) / 8)) == value;
}
static void pc_call_literal(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_instruction *d, const xxdecompiler_pseudoc_callee *callee,
                            size_t parameter_index, uint64_t value, char *out, size_t size)
{
    const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + parameter_index;
    unsigned bits = pc_type_bits(parameter->type), radix = 0;
    bool selected = false;
    uint64_t mask = pc_mask(bits / 8);
    value &= mask;
    pc_literal(c, out, size, value, bits, pc_type_signed(parameter->type));
    for (size_t h = 0; h < f->literal_hint_count; h++) {
        const xxdecompiler_pseudoc_literal_hint *hint = f->literal_hints + h;
        if ((hint->value & mask) != value || !pc_hint_address(f, d, parameter, hint->address, value)) continue;
        unsigned matches = 0;
        for (size_t j = 0; j < callee->parameter_count; j++) {
            const xxdecompiler_pseudoc_parameter *p = callee->parameters + j;
            if (pc_float_bits(p->type) || p->buffer_size || p->reg >= 16) continue;
            uint64_t m = pc_mask(pc_type_bits(p->type) / 8);
            if (c->is_constant[p->reg] && (c->known[p->reg] & m) == m && (c->constant[p->reg] & m) == (hint->value & m)) matches++;
        }
        if (matches != 1 || selected) {
            selected = false;
            break;
        } /* Exact selectors below remain authoritative. */
        radix = hint->radix;
        selected = true;
    }
    for (size_t u = 0; u < c->hash_use_count; u++) {
        const pc_hash_use *use = c->hash_uses + u;
        if (use->address != d->address || use->parameter != parameter_index || use->bits != bits || use->value != value) continue;
        for (size_t i = 0; i < c->value_selector_count; i++)
            if (use->selectors[i / 64] & (UINT64_C(1) << (i % 64))) {
                radix = c->value_selectors[i].radix;
                selected = true;
                c->selector_applied[i] = true;
                c->hash_rendered[i]++;
            }
    }
    if (!selected) return;
    bool negative = pc_type_signed(parameter->type) && (value & (UINT64_C(1) << (bits - 1)));
    uint64_t magnitude = negative ? ((~value) & mask) + 1 : value;
    if (negative && bits == 64 && magnitude == (UINT64_C(1) << 63)) return; /* Keep INT64_MIN portable. */
    if (radix == 0) {
        if (negative || value > 127 || (bits != 8 && bits != 32)) return;
        const char *prefix = bits == 32 ? "L" : "";
        if (value == 39 || value == 92) snprintf(out, size, "%s'\\%c'", prefix, (int)value);
        else if (value >= 32 && value <= 126) snprintf(out, size, "%s'%c'", prefix, (int)value);
        else snprintf(out, size, "%s'\\%03o'", prefix, (unsigned)value);
    } else if (radix == 10) {
        if (!negative && value > INT64_MAX) snprintf(out, size, "UINT64_C(%" PRIu64 ")", value);
        else snprintf(out, size, "%s%" PRIu64, negative ? "-" : "", magnitude);
    } else if (radix == 16) snprintf(out, size, "%s0x%" PRIx64, negative ? "-" : "", magnitude);
    else if (radix == 8) snprintf(out, size, "%s0%" PRIo64, negative ? "-" : "", magnitude);
    else {
        char digits[65];
        unsigned n = 0;
        do {
            digits[n++] = (char)('0' + (magnitude & 1));
            magnitude >>= 1;
        } while (magnitude);
        char ordered[65];
        for (unsigned j = 0; j < n; j++) ordered[j] = digits[n - j - 1];
        ordered[n] = 0;
        snprintf(out, size, "%s0b%s", negative ? "-" : "", ordered);
    }
}
static bool pc_call(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_instruction *d)
{
    const xxdecompiler_pseudoc_callee *callee = NULL;
    size_t i, n, stack_index, buffer_index[16] = {0};
    bool stack_buffer[16] = {0}, literal_argument[16] = {0};
    char args[16][300];
    if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) || !c->relative[4])
        return false;
    for (i = 0; i < f->callee_count; i++)
        if (f->callees[i].address == d->opcode[0].imm) {
            callee = f->callees + i;
            break;
        }
    if (!callee) {
        pc_detail_contract(&c->failure, "callee prototype and memory effects", "missing-prototype");
        return false;
    }
    for (i = 0; i < callee->parameter_count; i++) {
        const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + i;
        cdisasm_opcode operand = {0};
        unsigned float_bits = pc_float_bits(parameter->type);
        if (float_bits) {
            unsigned reg = (unsigned)parameter->reg - 16;
            size_t temporary = c->temporary++;
            if (reg >= 16 || !pc_vector_require(c, reg, float_bits / 8)) return false;
            xdc_printf(&c->out, "    union { uint%u_t bits; %s value; } vx_call%zu = { .bits = (uint%u_t)vx[%u][0] };\n", float_bits,
                       float_bits == 32 ? "float" : "double", temporary, float_bits, reg);
            snprintf(args[i], sizeof(args[i]), "vx_call%zu.value", temporary);
            continue;
        }
        operand.type = CDISASM_OPERAND_REGISTER;
        operand.size = pc_type_bits(parameter->type) / 8;
        operand.reg = (operand.size == 8   ? CDISASM_X86_REG_RAX
                       : operand.size == 4 ? CDISASM_X86_REG_EAX
                       : operand.size == 2 ? CDISASM_X86_REG_AX
                                           : CDISASM_X86_REG_AL) +
                      parameter->reg;
        if (operand.size == 1 && parameter->reg >= 4) operand.reg = CDISASM_X86_REG_SPL + parameter->reg - 4;
        if (parameter->buffer_size && c->relative[parameter->reg]) {
            size_t index, j;
            int64_t offset = c->offset[parameter->reg];
            if (offset < c->offset[4] || !pc_frame_range(offset, parameter->buffer_size, &index)) return false;
            for (j = 0; j < parameter->buffer_size; j++) {
                if (c->saved[(index + j) / 8].active && c->saved[(index + j) / 8].relative) return false;
                if ((parameter->buffer_access & XXDECOMPILER_PC_BUFFER_INPUT) && c->initialized[index + j] != UINT8_MAX) return false;
            }
            snprintf(args[i], sizeof(args[i]), "&frame[%zu]", index);
            stack_buffer[i] = true;
            buffer_index[i] = index;
        } else {
            uint64_t value;
            if (!pc_read(c, d, &operand, args[i], sizeof(args[i]))) {
                if (c->relative[parameter->reg] && !parameter->buffer_size) {
                    memset(&c->failure, 0, sizeof(c->failure));
                    pc_detail_contract(&c->failure, "bounded callee buffer access for private stack address", "unknown-memory-effects");
                }
                return false;
            }
            if (!parameter->buffer_size && pc_constant_operand(c, &operand, &value)) {
                pc_call_literal(c, f, d, callee, i, value, args[i], sizeof(args[i]));
                literal_argument[i] = true;
            }
        }
    }
    n = c->temporary++;
    if (pc_float_bits(callee->return_type))
        xdc_printf(&c->out,
                   "    union { %s value; uint%u_t bits; } vx_return%zu;\n    vx_return%zu.value = ", callee->return_type == XXDECOMPILER_TYPE_F4 ? "float" : "double",
                   pc_float_bits(callee->return_type), n, n);
    else if (callee->return_type) xdc_printf(&c->out, "    uint64_t v%zu = (uint%u_t)", n, pc_type_bits(callee->return_type));
    else xdc_append(&c->out, "    ");
    xdc_printf(&c->out, "%s(", callee->name);
    for (i = 0; i < callee->parameter_count; i++) {
        const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + i;
        if (pc_float_bits(parameter->type) || literal_argument[i]) xdc_printf(&c->out, "%s%s", i ? ", " : "", args[i]);
        else if (parameter->buffer_size)
            xdc_printf(&c->out, "%s(%suint8_t *)(uintptr_t)(%s)", i ? ", " : "", parameter->buffer_access == XXDECOMPILER_PC_BUFFER_INPUT ? "const " : "", args[i]);
        else xdc_printf(&c->out, "%s(%sint%u_t)(%s)", i ? ", " : "", pc_type_signed(parameter->type) ? "" : "u", pc_type_bits(parameter->type), args[i]);
    }
    xdc_append(&c->out, ");\n");
    pc_memory_barrier(c);
    c->vector_known = 0;
    c->comparison_valid = false;
    memset(&c->equality, 0, sizeof(c->equality));
    for (i = 0; i < callee->parameter_count; i++) {
        const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + i;
        if (stack_buffer[i] && (parameter->buffer_access & XXDECOMPILER_PC_BUFFER_OUTPUT)) {
            size_t j, index = buffer_index[i];
            pc_stack_invalidate(c, index, parameter->buffer_size);
            for (j = 0; j < parameter->buffer_size; j++) {
                c->initialized[index + j] = UINT8_MAX;
                c->saved[(index + j) / 8].active = false;
            }
        }
    }
    for (i = 0; i < 16; i++)
        if ((callee->clobbered_registers & (1u << i)) || (i == 0 && callee->return_type && !pc_float_bits(callee->return_type))) {
            c->known[i] = 0;
            c->reg[i][0] = 0;
            c->symbol[i][0] = 0;
            c->relative[i] = false;
            c->is_constant[i] = false;
            memset(c->truth + i, 0, sizeof(c->truth[i]));
            memset(c->mod + i, 0, sizeof(c->mod[i]));
            memset(c->pointer + i, 0, sizeof(c->pointer[i]));
        }
    if (pc_float_bits(callee->return_type)) {
        xdc_printf(&c->out, "    vx[0][0] = vx_return%zu.bits;\n", n);
        pc_vector_define(c, 0, pc_float_bits(callee->return_type) / 8);
    } else if (callee->return_type) {
        snprintf(c->reg[0], sizeof(c->reg[0]), "v%zu", n);
        c->known[0] = pc_mask(pc_type_bits(callee->return_type) / 8);
    }
    /* A callee may overwrite the caller's red zone below its current RSP. */
    stack_index = (size_t)(PC_FRAME_ORIGIN + c->offset[4]);
    memset(c->initialized, 0, stack_index);
    pc_stack_invalidate(c, 0, (unsigned)stack_index);
    for (i = 0; i < PC_FRAME_ORIGIN / 8; i++)
        if (i * 8 < stack_index) c->saved[i].active = false;
    return c->out.status == XXDECOMPILER_OK;
}
static bool pc_push(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p)
{
    cdisasm_opcode memory = {0};
    char value[300];
    pc_frame_save saved = {0};
    size_t index;
    int reg;
    if (!c->relative[4] || (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) return false;
    if (!pc_frame_range(c->offset[4] - 8, 8, &index) || index % 8) return false;
    reg = p->type == CDISASM_OPERAND_REGISTER ? pc_reg(p->reg) : -1;
    if (reg >= 0) {
        saved.active = true;
        saved.known = c->known[reg];
        saved.relative = c->relative[reg];
        saved.offset = c->offset[reg];
        memcpy(saved.value, c->reg[reg], sizeof(saved.value));
    }
    /* Read before changing RSP (PUSH RSP and PUSH [RSP] use the old value). */
    if (!saved.active || (saved.known == UINT64_MAX && !saved.relative)) {
        if (!pc_read(c, d, p, value, sizeof(value))) return false;
        c->offset[4] -= 8;
        memory.type = CDISASM_OPERAND_MEMORY;
        memory.base_reg = CDISASM_X86_REG_RSP;
        memory.size = 8;
        if (!pc_write(c, d, &memory, value)) return false;
    } else {
        c->offset[4] -= 8;
        memset(c->initialized + index, 0, 8);
        pc_stack_invalidate(c, index, 8);
    }
    c->saved[index / 8] = saved;
    return true;
}
static bool pc_pop(pc_context *c, const cdisasm_instruction *d, const cdisasm_opcode *p)
{
    cdisasm_opcode memory = {0};
    char value[300];
    size_t index;
    int reg = pc_reg(p->reg);
    pc_frame_save saved;
    if (p->type != CDISASM_OPERAND_REGISTER || reg < 0 || reg == 4 || p->size != 8 || !c->relative[4] || (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) ||
        !pc_frame_range(c->offset[4], 8, &index) || index % 8)
        return false;
    saved = c->saved[index / 8];
    memset(c->display + reg, 0, sizeof(c->display[reg]));
    c->symbol[reg][0] = 0;
    c->is_constant[reg] = false;
    memset(c->truth + reg, 0, sizeof(c->truth[reg]));
    memset(c->mod + reg, 0, sizeof(c->mod[reg]));
    memset(c->pointer + reg, 0, sizeof(c->pointer[reg]));
    if (saved.active) {
        memcpy(c->reg[reg], saved.value, sizeof(saved.value));
        c->known[reg] = saved.known;
        c->relative[reg] = saved.relative;
        c->offset[reg] = saved.offset;
    } else {
        memory.type = CDISASM_OPERAND_MEMORY;
        memory.base_reg = CDISASM_X86_REG_RSP;
        memory.size = 8;
        if (!pc_read(c, d, &memory, value, sizeof(value)) || !pc_write(c, d, p, value)) return false;
    }
    c->offset[4] += 8;
    return true;
}
static bool pc_relative_operation(pc_context *c, const cdisasm_instruction *d)
{
    const cdisasm_opcode *a = d->opcode, *b = d->opcode + 1;
    int dest = pc_reg(a->reg), src = pc_reg(b->reg);
    int64_t offset;
    if (d->operand_count != 2 || a->type != CDISASM_OPERAND_REGISTER || a->size != 8 || dest < 0) return false;
    if (d->name_id == CDISASM_X86_NAME_MOV && b->type == CDISASM_OPERAND_REGISTER && src >= 0 && c->relative[src]) offset = c->offset[src];
    else if (d->name_id == CDISASM_X86_NAME_LEA && b->type == CDISASM_OPERAND_MEMORY) {
        if (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) return false;
        if (!pc_frame_operand(c, b, &offset)) return false;
    } else if ((d->name_id == CDISASM_X86_NAME_ADD || d->name_id == CDISASM_X86_NAME_SUB) && c->relative[dest] && b->type == CDISASM_OPERAND_IMMEDIATE) {
        int64_t displacement = (int64_t)b->imm;
        if (displacement < -PC_FRAME_ORIGIN || displacement > PC_FRAME_ORIGIN) return false;
        offset = c->offset[dest] + (d->name_id == CDISASM_X86_NAME_ADD ? displacement : -displacement);
        c->comparison_valid = false;
    } else return false;
    if (offset < -PC_FRAME_ORIGIN || offset > 0) return false;
    c->symbol[dest][0] = 0;
    c->is_constant[dest] = false;
    memset(c->truth + dest, 0, sizeof(c->truth[dest]));
    memset(c->mod + dest, 0, sizeof(c->mod[dest]));
    memset(c->pointer + dest, 0, sizeof(c->pointer[dest]));
    c->relative[dest] = true;
    c->offset[dest] = offset;
    c->known[dest] = 0;
    c->reg[dest][0] = 0;
    return true;
}
static int pc_loop_order(const void *left, const void *right)
{
    const pc_loop *a = (const pc_loop *)left, *b = (const pc_loop *)right;
    if (a->header != b->header) return a->header < b->header ? -1 : 1;
    return a->latch < b->latch ? -1 : a->latch > b->latch;
}
static size_t pc_terminal_end(const xxdecompiler_pseudoc_function *, const cdisasm_x86_decode_flags *, size_t, size_t, bool);
/* Decode the reachable graph rather than treating alignment padding or embedded
 * data after a return as instructions. Every discovered edge still has to land
 * on an instruction boundary; overlapping decodes are rejected. */
static bool pc_analyze_loops(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const xxdecompiler_options *o,
                             xxdecompiler_result *r)
{
    typedef struct pc_pending_edge {
        size_t source, target;
    } pc_pending_edge;
    uint8_t *boundary = (uint8_t *)calloc(f->code_size, 1);
    pc_pending_edge *pending = NULL;
    size_t pending_count = 0, pending_capacity = 0, entry_source = SIZE_MAX;
    size_t off = 0, count = 0, capacity = 0, i, limit = o && o->max_instructions ? o->max_instructions : 100000;
    xxdecompiler_status status = XXDECOMPILER_INVALID_IMAGE;
    const char *category = "decode";
    size_t diagnostic_off = SIZE_MAX;
    memset(&r->detail, 0, sizeof(r->detail));
    if (!boundary) {
        pc_detail_stage(&r->detail, "cfg-analysis", "resource-limit");
        xdc_fail(r, XXDECOMPILER_OUT_OF_MEMORY, 0, "instruction-boundary allocation failed");
        return false;
    }
    for (;;) {
        while (off < f->code_size) {
            cdisasm_instruction d;
            uint32_t length;
            bool jump;
            size_t target = 0;
            bool local = false;
            if (boundary[off] == 1) break;
            if (boundary[off] == 2) {
                category = "cfg-structuring";
                if (entry_source != SIZE_MAX) {
                    diagnostic_off = entry_source;
                    pc_detail_edge(&r->detail, f->address + entry_source, f->address + off);
                }
                goto failed;
            }
            if (count++ >= limit) {
                status = XXDECOMPILER_LIMIT_REACHED;
                goto failed;
            }
            size_t available = f->code_size - off;
            if (f->code_valid) {
                if (available > 15) available = 15;
                for (i = 0; i < available; i++)
                    if (!f->code_valid[off + i]) {
                        available = i;
                        break;
                    }
                if (!available) goto failed;
            }
            length = xdc_x86_decode64(f->code + off, available, f->address + off, flags, &d);
            if (!length || d.last_error_id || length != d.opcode_size || length > f->code_size - off) goto failed;
            for (i = 1; i < length; i++)
                if (boundary[off + i]) {
                    category = "cfg-structuring";
                    if (entry_source != SIZE_MAX) {
                        diagnostic_off = entry_source;
                        pc_detail_edge(&r->detail, f->address + entry_source, f->address + off);
                    }
                    goto failed;
                }
            entry_source = SIZE_MAX;
            boundary[off] = 1;
            for (i = 1; i < length; i++) boundary[off + i] = 2;
            jump = (d.opcode_groups & CDISASM_GROUP_JUMP) != 0;
            if (jump && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) &&
                d.opcode[0].imm >= f->address && d.opcode[0].imm - f->address < f->code_size) {
                target = (size_t)(d.opcode[0].imm - f->address);
                local = true;
                if (boundary[target] == 2) {
                    category = "cfg-structuring";
                    diagnostic_off = off;
                    pc_detail_edge(&r->detail, d.address, d.opcode[0].imm);
                    off = target;
                    goto failed;
                }
                if (!boundary[target]) {
                    if (pending_count == pending_capacity) {
                        size_t next = pending_capacity ? pending_capacity * 2 : 16;
                        pc_pending_edge *grown = (pc_pending_edge *)realloc(pending, next * sizeof(*grown));
                        if (!grown) {
                            status = XXDECOMPILER_OUT_OF_MEMORY;
                            goto failed;
                        }
                        pending = grown;
                        pending_capacity = next;
                    }
                    pending[pending_count++] = (pc_pending_edge){off, target};
                }
            }
            if (local && pc_condition_index(d.name_id) >= 0 && target < off && !pc_terminal_end(f, flags, target, off, false)) {
                pc_loop *loop;
                if (c->loop_count == capacity) {
                    size_t next = capacity ? capacity * 2 : 16;
                    pc_loop *grown = (pc_loop *)realloc(c->loops, next * sizeof(*grown));
                    if (!grown) {
                        status = XXDECOMPILER_OUT_OF_MEMORY;
                        goto failed;
                    }
                    c->loops = grown;
                    capacity = next;
                }
                loop = c->loops + c->loop_count++;
                loop->header = target;
                loop->latch = off;
                loop->after = off + length;
                loop->condition = d.name_id;
            }
            if ((d.opcode_groups & CDISASM_GROUP_RETURN) || (jump && pc_condition_index(d.name_id) < 0) || (d.name_id == CDISASM_X86_NAME_CALL && pc_noreturn(f, &d)))
                break;
            entry_source = off;
            off += length;
        }
        if (!pending_count) break;
        --pending_count;
        off = pending[pending_count].target;
        entry_source = pending[pending_count].source;
    }
    free(pending);
    free(boundary);
    if (c->loop_count) qsort(c->loops, c->loop_count, sizeof(*c->loops), pc_loop_order);
    return true;
failed:
    free(pending);
    free(boundary);
    xdc_fail(r, status, (uint32_t)off, "native control-flow analysis failed at byte %zu", off);
    pc_detail_stage(&r->detail, "cfg-analysis", status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY ? "resource-limit" : category);
    pc_detail_at(&r->detail, f, diagnostic_off == SIZE_MAX ? off : diagnostic_off);
    return false;
}
static const pc_loop *pc_loop_at(const pc_context *c, size_t off, size_t end)
{
    size_t lo = 0, hi = c->loop_count, i;
    const pc_loop *selected = NULL;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (c->loops[mid].header < off) lo = mid + 1;
        else hi = mid;
    }
    for (i = lo; i < c->loop_count && c->loops[i].header == off; i++)
        if (c->loops[i].after <= end) selected = c->loops + i;
    return selected;
}
/* Bound this optional shape recognition; failure just uses the generic path. */
static size_t pc_terminal_end_bounded(const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, size_t start, size_t end, bool allow_control,
                                      unsigned depth)
{
    if (depth >= 8) return 0;
    size_t off = start, seen = 0;
    while (off < end && seen++ < 256) {
        cdisasm_instruction d;
        uint32_t length = xdc_x86_decode64(f->code + off, end - off, f->address + off, flags, &d);
        if (!length || d.last_error_id || length != d.opcode_size || length > end - off) return 0;
        if (d.name_id == CDISASM_X86_NAME_RET || (d.name_id == CDISASM_X86_NAME_CALL && pc_noreturn(f, &d))) return off + length;
        if (d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
            (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) && (d.opcode[0].imm < f->address || d.opcode[0].imm - f->address >= f->code_size)) {
            for (size_t i = 0; i < f->callee_count; i++)
                if (f->callees[i].address == d.opcode[0].imm) return off + length;
        }
        if (!allow_control && d.name_id == CDISASM_X86_NAME_CALL && pc_call_binding(f, &d)) {
            off += length;
            continue;
        }
        if (!allow_control && d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
            (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) && d.opcode[0].imm >= f->address && d.opcode[0].imm - f->address < f->code_size &&
            pc_terminal_end_bounded(f, flags, (size_t)(d.opcode[0].imm - f->address), f->code_size, false, depth + 1))
            return off + length;
        if (!allow_control && (d.opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN))) return 0;
        off += length;
    }
    return 0;
}
static size_t pc_terminal_end(const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, size_t start, size_t end, bool allow_control)
{
    return pc_terminal_end_bounded(f, flags, start, end, allow_control, 0);
}
static bool pc_emit_loop(pc_context *, const xxdecompiler_pseudoc_function *, const cdisasm_x86_decode_flags *, const xxdecompiler_options *, xxdecompiler_result *,
                         const pc_loop *, size_t *, size_t *, unsigned);
static bool pc_emit_pretest(pc_context *, const xxdecompiler_pseudoc_function *, const cdisasm_x86_decode_flags *, const xxdecompiler_options *, xxdecompiler_result *,
                            const pc_loop *, size_t, size_t *, size_t *, unsigned);
/* Recognize a fallthrough arm ending in a jump over the else arm. Nested
 * forward branches must remain inside this arm; pc_emit_range validates and
 * structures them recursively before either arm's state is merged. */
static size_t pc_diamond_join(const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, size_t start, size_t target, size_t end, size_t *skip)
{
    size_t off = start, seen = 0;
    while (off < target && seen++ < 256) {
        cdisasm_instruction d;
        uint32_t len = xdc_x86_decode64(f->code + off, target - off, f->address + off, flags, &d);
        if (!len || d.last_error_id || len != d.opcode_size || len > target - off) return 0;
        if (d.name_id == CDISASM_X86_NAME_JMP && off + len == target && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
            (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) && d.opcode[0].imm > f->address + target && d.opcode[0].imm <= f->address + end) {
            *skip = off;
            return (size_t)(d.opcode[0].imm - f->address);
        }
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            if ((d.name_id != CDISASM_X86_NAME_JMP && pc_condition_index(d.name_id) < 0) || d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE ||
                !(d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) || d.opcode[0].imm <= f->address + off || d.opcode[0].imm >= f->address + target)
                return 0;
        }
        if ((d.opcode_groups & CDISASM_GROUP_RETURN) || (d.name_id == CDISASM_X86_NAME_CALL && pc_noreturn(f, &d))) return 0;
        off += len;
    }
    return 0;
}
static bool pc_emit_diamond(pc_context *, const xxdecompiler_pseudoc_function *, const cdisasm_x86_decode_flags *, const xxdecompiler_options *, xxdecompiler_result *,
                            size_t, size_t, size_t, size_t, const char *, size_t *, size_t *, unsigned);
/* Forward conditionals use explicit merge variables (phi lowering). Defined
 * bits and initialized stack bytes are intersected at joins. */
static bool pc_emit_range(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const xxdecompiler_options *o,
                          xxdecompiler_result *r, size_t off, size_t end, size_t *count, size_t *blocks, unsigned depth, bool require_return)
{
    bool returned = false;
    xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
    size_t limit = o && o->max_instructions ? o->max_instructions : 100000;
    size_t block_limit = o && o->max_blocks ? o->max_blocks : 4096;
    while (off < end) {
        memset(&c->failure, 0, sizeof(c->failure));
        const pc_loop *loop = pc_loop_at(c, off, end);
        cdisasm_instruction d;
        uint32_t len;
        char a[300], b[300], expr[2400];
        bool ok = false, flags_written = false;
        pc_truth next_truth = {0};
        pc_mod_value next_mod = {0};
        pc_pointer next_pointer = {0};
        pc_display_value next_display = {0};
        if (loop) {
            pc_display_clear(c);
            pc_memory_barrier(c);
            if (!pc_emit_loop(c, f, flags, o, r, loop, count, blocks, depth)) return false;
            off = loop->after;
            continue;
        }
        if ((*count)++ >= limit) {
            status = XXDECOMPILER_LIMIT_REACHED;
            goto failed;
        }
        len = xdc_x86_decode64(f->code + off, end - off, f->address + off, flags, &d);
        if (!len || d.last_error_id || len != d.opcode_size || len > end - off) {
            status = XXDECOMPILER_INVALID_IMAGE;
            goto failed;
        }
        /* ENDBR64 has no scalar effect outside CET control-flow tracking. */
        if (len == 4 && !memcmp(f->code + off, "\xf3\x0f\x1e\xfa", 4)) {
            off += len;
            continue;
        }
        /* F3 C3 is a near return with a prediction hint, with no scalar repeat. */
        if (len == 2 && f->code[off] == 0xf3 && f->code[off + 1] == 0xc3 && d.name_id == CDISASM_X86_NAME_RET) d.opcode_flags &= ~CDISASM_PREFIX_EFFECTIVE_REP;
        if (d.name_id == CDISASM_X86_NAME_MOVDQU || d.name_id == CDISASM_X86_NAME_MOVQ || d.name_id == CDISASM_X86_NAME_CVTDQ2PD)
            d.opcode_flags &= ~CDISASM_PREFIX_EFFECTIVE_REP;
        if ((d.name_id == CDISASM_X86_NAME_MOVSS || d.name_id == CDISASM_X86_NAME_MOVSD) && d.operand_count == 2 &&
            (pc_vector_reg(d.opcode) >= 0 || pc_vector_reg(d.opcode + 1) >= 0))
            d.opcode_flags &= ~(CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE);
        if (d.name_id == CDISASM_X86_NAME_CVTSI2SS || d.name_id == CDISASM_X86_NAME_CVTSI2SD || d.name_id == CDISASM_X86_NAME_MULSS ||
            d.name_id == CDISASM_X86_NAME_MULSD || d.name_id == CDISASM_X86_NAME_DIVSS || d.name_id == CDISASM_X86_NAME_DIVSD || d.name_id == CDISASM_X86_NAME_CVTSS2SD ||
            d.name_id == CDISASM_X86_NAME_CVTSD2SS || d.name_id == CDISASM_X86_NAME_CVTTSS2SI || d.name_id == CDISASM_X86_NAME_CVTTSD2SI || pc_float_add_name(d.name_id))
            d.opcode_flags &= ~(CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE);
        if (d.opcode_flags & (CDISASM_PREFIX_EFFECTIVE_LOCK | CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE | CDISASM_PREFIX_HLE_MASK |
                              CDISASM_PREFIX_APX_NDD | CDISASM_PREFIX_APX_NF | CDISASM_PREFIX_APX_ZU | CDISASM_X86_INSTRUCTION_FLAG_OPERANDS_OPAQUE))
            goto failed;
        if (!pc_require_radix_access(c, &d)) goto failed;
        if (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_MOVABS && d.name_id != CDISASM_X86_NAME_ADD && d.name_id != CDISASM_X86_NAME_SUB &&
            d.name_id != CDISASM_X86_NAME_SHL && d.name_id != CDISASM_X86_NAME_PUSH && d.name_id != CDISASM_X86_NAME_POP && d.name_id != CDISASM_X86_NAME_LEAVE &&
            d.name_id != CDISASM_X86_NAME_RET && d.name_id != CDISASM_X86_NAME_NOP &&
            /* Comparisons write only flags. Branches transfer this state to
             * each structured path; every join meets display facts below. */
            d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST &&
            !((d.opcode_groups & CDISASM_GROUP_JUMP) && (d.name_id == CDISASM_X86_NAME_JMP || pc_condition_index(d.name_id) >= 0)))
            pc_display_clear(c);
        if (d.name_id == CDISASM_X86_NAME_CVTDQ2PD) {
            if (!pc_packed_integer_to_double(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_CVTDQ2PS) {
            if (!pc_packed_integer_to_float(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_DIVSS || d.name_id == CDISASM_X86_NAME_DIVSD) {
            if (!pc_divide_float(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (pc_float_add_name(d.name_id)) {
            if (!pc_add_float(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_CVTTSS2SI || d.name_id == CDISASM_X86_NAME_CVTTSD2SI) {
            if (!pc_float_to_integer(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_CVTSS2SD || d.name_id == CDISASM_X86_NAME_CVTSD2SS) {
            if (!pc_convert_float(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_MULSD) {
            if (!pc_multiply_float64(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_MULSS) {
            if (!pc_multiply_float32(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_CVTSI2SS || d.name_id == CDISASM_X86_NAME_CVTSI2SD) {
            if (!pc_integer_to_float(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_MOVSS || d.name_id == CDISASM_X86_NAME_MOVSD) {
            if (!pc_vector_float_move(c, &d)) goto failed;
            uint64_t immutable_value;
            bool immutable_load = d.operand_count == 2 && pc_vector_reg(d.opcode) >= 0 && pc_readonly_value(c, &d, d.opcode + 1, &immutable_value);
            /* Retain the original instruction address for RIP-relative
             * immutable data while following only exact scalar copies. */
            cdisasm_instruction origin = d;
            for (unsigned copies = 0; immutable_load && copies < 16 && off + len < end && *count < limit && !pc_loop_at(c, off + len, end); copies++) {
                cdisasm_instruction store;
                uint32_t size = xdc_x86_decode64(f->code + off + len, end - off - len, f->address + off + len, flags, &store);
                if (!size || store.last_error_id || size != store.opcode_size || size > end - off - len) break;
                if (pc_float_literal_store(c, &origin, &store)) {
                    off += size;
                    ++*count;
                    break;
                }
                if (store.name_id != origin.name_id || store.operand_count != 2 || pc_vector_reg(store.opcode) < 0 ||
                    pc_vector_reg(store.opcode + 1) != pc_vector_reg(origin.opcode) ||
                    (store.opcode_flags & (CDISASM_PREFIX_EFFECTIVE_LOCK | CDISASM_PREFIX_HLE_MASK | CDISASM_PREFIX_APX_NDD | CDISASM_PREFIX_APX_NF |
                                           CDISASM_PREFIX_APX_ZU | CDISASM_X86_INSTRUCTION_FLAG_OPERANDS_OPAQUE)))
                    break;
                if (!pc_vector_float_move(c, &store)) goto failed;
                origin.opcode[0] = store.opcode[0];
                off += size;
                ++*count;
            }
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_MOVD || d.name_id == CDISASM_X86_NAME_MOVQ) {
            if (!pc_vector_scalar_move(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (pc_vector_unpack_size(d.name_id)) {
            if (!pc_vector_unpack(c, &d, pc_vector_unpack_size(d.name_id))) goto failed;
            off += len;
            continue;
        }
        if (pc_vector_move_name(d.name_id)) {
            if (!pc_vector_move(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_COMISS || d.name_id == CDISASM_X86_NAME_COMISD || d.name_id == CDISASM_X86_NAME_UCOMISS ||
            d.name_id == CDISASM_X86_NAME_UCOMISD) {
            if (!pc_float_compare(c, &d)) goto failed;
            off += len;
            continue;
        }
        if (pc_vector_logic_kind(d.name_id)) {
            if (!pc_vector_logic(c, &d, pc_vector_logic_kind(d.name_id))) goto failed;
            off += len;
            continue;
        }
        /* Resolve only proven scalar constants, never arbitrary function pointers.
         * Private stack reads must still be fully initialized. */
        if ((d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_JMP) && d.operand_count == 1 && d.opcode[0].size == 8 &&
            (d.opcode[0].type == CDISASM_OPERAND_REGISTER || d.opcode[0].type == CDISASM_OPERAND_MEMORY)) {
            pc_stack_value target = pc_value_read(c, d.opcode);
            bool bound = false;
            if (target.is_constant && pc_read(c, &d, d.opcode, a, sizeof(a))) {
                for (size_t i = 0; i < f->callee_count; i++)
                    if (f->callees[i].address == target.constant) {
                        bound = true;
                        break;
                    }
                /* The reachable CFG has not decoded an indirect local jump. */
                if (bound && (d.name_id == CDISASM_X86_NAME_CALL || target.constant < f->address || target.constant - f->address >= f->code_size)) {
                    memset(d.opcode, 0, sizeof(d.opcode[0]));
                    d.opcode[0].type = CDISASM_OPERAND_IMMEDIATE;
                    d.opcode[0].flags = CDISASM_OPERAND_FLAG_PC_RELATIVE;
                    d.opcode[0].size = 8;
                    d.opcode[0].imm = target.constant;
                }
            }
        }
        /* A direct jump outside this function is a tail call only with an
         * explicit callee binding and a fully restored caller stack. */
        if (d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
            (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) && (d.opcode[0].imm < f->address || d.opcode[0].imm - f->address >= f->code_size)) {
            bool no_return = pc_noreturn(f, &d);
            if (!c->relative[4] || (!no_return && c->offset[4] != 0) || !pc_call(c, f, &d)) goto failed;
            if (no_return) {
                returned = true;
                off = end;
                break;
            }
            /* Reuse normal return validation, including defined return bits. */
            d.name_id = CDISASM_X86_NAME_RET;
            d.operand_count = 0;
            d.opcode_groups = CDISASM_GROUP_RETURN;
        }
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            if (!pc_call(c, f, &d)) goto failed;
            if (pc_noreturn(f, &d)) {
                returned = true;
                off = end;
                break;
            }
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_PUSH && d.operand_count == 1) {
            if (!pc_push(c, &d, d.opcode)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_POP && d.operand_count == 1) {
            if (!pc_pop(c, &d, d.opcode)) goto failed;
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_LEAVE) {
            cdisasm_opcode rbp = {0};
            if (!c->relative[5] || (d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) goto failed;
            c->relative[4] = true;
            c->offset[4] = c->offset[5];
            rbp.type = CDISASM_OPERAND_REGISTER;
            rbp.reg = CDISASM_X86_REG_RBP;
            rbp.size = 8;
            if (!pc_pop(c, &d, &rbp)) goto failed;
            off += len;
            continue;
        }
        if (pc_relative_operation(c, &d)) {
            off += len;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_CBW || d.name_id == CDISASM_X86_NAME_CWDE || d.name_id == CDISASM_X86_NAME_CDQE || d.name_id == CDISASM_X86_NAME_CWD ||
            d.name_id == CDISASM_X86_NAME_CDQ || d.name_id == CDISASM_X86_NAME_CQO) {
            cdisasm_opcode source = {0}, dest = {0};
            bool high = d.name_id == CDISASM_X86_NAME_CWD || d.name_id == CDISASM_X86_NAME_CDQ || d.name_id == CDISASM_X86_NAME_CQO;
            unsigned bytes = (d.name_id == CDISASM_X86_NAME_CBW || d.name_id == CDISASM_X86_NAME_CWD)    ? 2
                             : (d.name_id == CDISASM_X86_NAME_CWDE || d.name_id == CDISASM_X86_NAME_CDQ) ? 4
                                                                                                         : 8;
            source.type = dest.type = CDISASM_OPERAND_REGISTER;
            dest.size = bytes;
            source.size = high ? bytes : bytes / 2;
            source.reg = source.size == 1 ? CDISASM_X86_REG_AL : source.size == 2 ? CDISASM_X86_REG_AX : source.size == 4 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX;
            dest.reg = high ? (bytes == 2   ? CDISASM_X86_REG_DX
                               : bytes == 4 ? CDISASM_X86_REG_EDX
                                            : CDISASM_X86_REG_RDX)
                            : (bytes == 2   ? CDISASM_X86_REG_AX
                               : bytes == 4 ? CDISASM_X86_REG_EAX
                                            : CDISASM_X86_REG_RAX);
            pc_mod_value sign_source = pc_mod_read(c, &source);
            if (!pc_read(c, &d, &source, a, sizeof(a))) goto failed;
            if (high) snprintf(expr, sizeof(expr), "UINT64_C(0) - ((uint64_t)(%s) >> %u)", a, bytes * 8 - 1);
            else snprintf(expr, sizeof(expr), "(uint64_t)(int64_t)(int%u_t)(%s)", source.size * 8, a);
            if (!pc_write(c, &d, &dest, expr)) goto failed;
            if (high && sign_source.kind == PC_MOD_BASE && sign_source.bits == bytes * 8) {
                sign_source.kind = PC_MOD_SIGN;
                c->mod[pc_reg(dest.reg)] = sign_source;
            }
            off += len;
            continue;
        }

        if (d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
            (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) {
            const pc_loop *entered = pc_loop_at(c, off + len, end);
            if (entered && d.opcode[0].imm >= f->address + entered->header && d.opcode[0].imm <= f->address + entered->latch) {
                if (!pc_emit_pretest(c, f, flags, o, r, entered, (size_t)(d.opcode[0].imm - f->address), count, blocks, depth)) return false;
                off = entered->after;
                continue;
            }
            if (d.opcode[0].imm >= f->address && d.opcode[0].imm < f->address + f->code_size) {
                size_t target = (size_t)(d.opcode[0].imm - f->address), terminal;
                if (*blocks >= block_limit) {
                    status = XXDECOMPILER_LIMIT_REACHED;
                    goto failed;
                }
                ++*blocks;
                if (target > off && target < end) {
                    off = target;
                    continue;
                }
                /* A shared terminal epilogue can lie beyond this branch's
                 * structured range. It executes with this path's state. */
                terminal = pc_terminal_end(f, flags, target, f->code_size, false);
                if (terminal) {
                    if (depth >= 32) {
                        status = XXDECOMPILER_LIMIT_REACHED;
                        goto failed;
                    }
                    return pc_emit_range(c, f, flags, o, r, target, terminal, count, blocks, depth + 1, true);
                }
            }
        }
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && pc_condition_index(d.name_id) >= 0) {
            pc_memory_barrier(c);
            size_t target, i;
            char condition[2048], merged[16][32] = {{0}};
            pc_context *body;
            bool merge_flags = false;
            size_t flag_merge = 0;
            if (d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) ||
                d.opcode[0].imm < f->address || d.opcode[0].imm - f->address > end || d.opcode[0].imm - f->address >= f->code_size ||
                !pc_condition(c, pc_condition_index(d.name_id), condition, sizeof(condition)))
                goto failed;
            target = (size_t)(d.opcode[0].imm - f->address);
            if (target == off + len) {
                off += len;
                continue;
            }
            if (target < off + len && !pc_terminal_end(f, flags, target, off, false)) goto failed;
            {
                size_t skip = 0, join = pc_diamond_join(f, flags, off + len, target, end, &skip);
                if (join && !pc_terminal_end(f, flags, join, f->code_size, false)) {
                    if (!pc_emit_diamond(c, f, flags, o, r, off + len, skip, target, join, condition, count, blocks, depth)) return false;
                    off = join;
                    continue;
                }
            }
            {
                size_t terminal = pc_terminal_end(f, flags, target, end, false);
                if (terminal && (target < off || terminal < end || pc_terminal_end(f, flags, off + len, target, true))) {
                    pc_context *guard;
                    if (depth >= 32 || *blocks + 2 > block_limit) {
                        status = XXDECOMPILER_LIMIT_REACHED;
                        goto failed;
                    }
                    *blocks += 2;
                    guard = (pc_context *)malloc(sizeof(*guard));
                    if (!guard) {
                        status = XXDECOMPILER_OUT_OF_MEMORY;
                        goto failed;
                    }
                    *guard = *c;
                    xdc_buffer_init(&guard->out, c->out.limit);
                    if (pc_condition_index(d.name_id) == 4) pc_assume_equal(guard);
                    if (!pc_emit_range(guard, f, flags, o, r, target, terminal, count, blocks, depth + 1, true)) {
                        xdc_buffer_free(&guard->out);
                        free(guard);
                        return false;
                    }
                    xdc_printf(&c->out, "    if (%s) {\n", condition);
                    xdc_append_n(&c->out, guard->out.data, guard->out.size);
                    xdc_append(&c->out, "    }\n");
                    c->used_globals |= guard->used_globals;
                    c->temporary = guard->temporary;
                    xdc_buffer_free(&guard->out);
                    free(guard);
                    if (pc_condition_index(d.name_id) == 9) pc_assume_equal(c);
                    if (c->out.status != XXDECOMPILER_OK) goto failed;
                    off += len;
                    continue;
                }
            }
            if (depth >= 32 || *blocks + 2 > block_limit) {
                status = XXDECOMPILER_LIMIT_REACHED;
                goto failed;
            }
            *blocks += 2;
            body = (pc_context *)malloc(sizeof(*body));
            if (!body) {
                status = XXDECOMPILER_OUT_OF_MEMORY;
                goto failed;
            }
            pc_memory_barrier(c);
            *body = *c;
            xdc_buffer_init(&body->out, c->out.limit);
            if (pc_condition_index(d.name_id) == 9) pc_assume_equal(body);
            if (!pc_emit_range(body, f, flags, o, r, off + len, target, count, blocks, depth + 1, false)) {
                xdc_buffer_free(&body->out);
                free(body);
                return false;
            }
            c->temporary = body->temporary;
            if (body->terminated && require_return) {
                pc_context *taken = (pc_context *)malloc(sizeof(*taken));
                if (!taken) {
                    xdc_buffer_free(&body->out);
                    free(body);
                    status = XXDECOMPILER_OUT_OF_MEMORY;
                    goto failed;
                }
                *taken = *c;
                xdc_buffer_init(&taken->out, c->out.limit);
                if (pc_condition_index(d.name_id) == 4) pc_assume_equal(taken);
                if (!pc_emit_range(taken, f, flags, o, r, target, end, count, blocks, depth + 1, true)) {
                    xdc_buffer_free(&taken->out);
                    free(taken);
                    xdc_buffer_free(&body->out);
                    free(body);
                    return false;
                }
                xdc_printf(&c->out, "    if (%s) {\n", condition);
                xdc_append_n(&c->out, taken->out.data, taken->out.size);
                xdc_append(&c->out, "    } else {\n");
                xdc_append_n(&c->out, body->out.data, body->out.size);
                xdc_append(&c->out, "    }\n");
                c->temporary = taken->temporary;
                c->used_globals |= taken->used_globals | body->used_globals;
                xdc_buffer_free(&taken->out);
                free(taken);
                xdc_buffer_free(&body->out);
                free(body);
                if (c->out.status != XXDECOMPILER_OK) goto failed;
                returned = true;
                off = end;
                break;
            }
            if (!body->terminated) {
                for (i = 0; i < 16; i++) {
                    if (c->relative[i] != body->relative[i] || (c->relative[i] && c->offset[i] != body->offset[i])) {
                        xdc_buffer_free(&body->out);
                        free(body);
                        goto failed;
                    }
                    if (!c->relative[i] && strcmp(c->reg[i], body->reg[i])) {
                        snprintf(merged[i], sizeof(merged[i]), "v%zu", c->temporary++);
                        xdc_printf(&c->out, "    uint64_t %s = %s;\n", merged[i], c->reg[i][0] ? c->reg[i] : "0");
                    }
                }
                merge_flags = c->comparison_valid && body->comparison_valid && c->comparison != body->comparison;
                if (merge_flags) {
                    flag_merge = c->temporary++;
                    xdc_printf(&c->out, "    uint8_t cf%zu=cf%zu, zf%zu=zf%zu, sf%zu=sf%zu, of%zu=of%zu, pf%zu=pf%zu;\n", flag_merge, c->comparison, flag_merge,
                               c->comparison, flag_merge, c->comparison, flag_merge, c->comparison, flag_merge, c->comparison);
                }
            }
            {
                static const int inverse[] = {3, 2, 1, 0, 9, 8, 7, 6, 5, 4, 13, 14, 15, 10, 11, 12};
                pc_condition(c, inverse[pc_condition_index(d.name_id)], condition, sizeof(condition));
            }
            xdc_printf(&c->out, "    if (%s) {\n", condition);
            xdc_append_n(&c->out, body->out.data, body->out.size);
            c->used_globals |= body->used_globals;
            if (!body->terminated) {
                for (i = 0; i < 16; i++) {
                    xdc_pc_bitvector facts = xdc_pc_bits_join(pc_register_facts(c, (unsigned)i), pc_register_facts(body, (unsigned)i));
                    if (merged[i][0]) {
                        xdc_printf(&c->out, "    %s = %s;\n", merged[i], body->reg[i][0] ? body->reg[i] : "0");
                        memcpy(c->reg[i], merged[i], sizeof(merged[i]));
                        c->symbol[i][0] = 0;
                        c->is_constant[i] = false;
                        memset(c->truth + i, 0, sizeof(c->truth[i]));
                        memset(c->mod + i, 0, sizeof(c->mod[i]));
                        memset(c->pointer + i, 0, sizeof(c->pointer[i]));
                    }
                    c->known[i] = facts.defined;
                    c->is_constant[i] = xdc_pc_bits_constant(facts);
                    if (c->is_constant[i]) c->constant[i] = facts.value;
                }
                for (i = 0; i < 16; i++)
                    if (memcmp(c->display + i, body->display + i, sizeof(c->display[i]))) memset(c->display + i, 0, sizeof(c->display[i]));
                c->display_blocked |= body->display_blocked;
                c->vector_known &= body->vector_known;
                pc_stack_merge(c, body);
                for (i = 0; i < PC_FRAME_BYTES; i++) c->initialized[i] &= body->initialized[i];
                for (i = 0; i < PC_FRAME_BYTES / 8; i++) {
                    pc_frame_save *a = c->saved + i, *b = body->saved + i;
                    if (a->active && (!b->active || a->relative != b->relative || a->offset != b->offset || a->known != b->known || strcmp(a->value, b->value)))
                        a->active = false;
                }
                if (merge_flags) {
                    xdc_printf(&c->out, "    cf%zu=cf%zu; zf%zu=zf%zu; sf%zu=sf%zu; of%zu=of%zu; pf%zu=pf%zu;\n", flag_merge, body->comparison, flag_merge,
                               body->comparison, flag_merge, body->comparison, flag_merge, body->comparison, flag_merge, body->comparison);
                    c->comparison = flag_merge;
                    c->equal_condition[0] = 0;
                    c->unequal_condition[0] = 0;
                }
                c->comparison_valid = c->comparison_valid && body->comparison_valid;
                c->overflow_unknown = c->overflow_unknown || body->overflow_unknown;
                c->carry_unknown = c->carry_unknown || body->carry_unknown;
                c->result_flags_unknown = c->result_flags_unknown || body->result_flags_unknown;
            }
            xdc_append(&c->out, "    }\n");
            xdc_buffer_free(&body->out);
            free(body);
            if (c->out.status != XXDECOMPILER_OK) goto failed;
            off = target;
            continue;
        }

        if (pc_plain_return(&d)) {
            if (d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) goto failed;
            if (!c->relative[4] || c->offset[4] != 0) goto failed;
            if (f->returns_value && (f->return_type == XXDECOMPILER_TYPE_F4 || f->return_type == XXDECOMPILER_TYPE_F8)) {
                unsigned width = f->return_type == XXDECOMPILER_TYPE_F4 ? 32 : 64;
                if (!pc_vector_require(c, 0, width / 8)) goto failed;
                xdc_printf(&c->out, "    union { uint%u_t bits; %s value; } vxreturn = { (uint%u_t)vx[0][0] };\n    return vxreturn.value;\n", width,
                           width == 32 ? "float" : "double", width);
                returned = true;
                off += len;
                break;
            }
            if ((f->returns_value && (c->known[0] & pc_mask(pc_type_bits(f->return_type) / 8)) != pc_mask(pc_type_bits(f->return_type) / 8))) {
                pc_detail_input(&c->failure, 0, pc_mask(pc_type_bits(f->return_type) / 8), c->known[0]);
                goto failed;
            }
            if (f->returns_value && c->is_constant[0]) {
                char value[64];
                pc_literal(c, value, sizeof(value), c->constant[0], pc_type_bits(f->return_type), pc_type_signed(f->return_type));
                if (f->return_type == XXDECOMPILER_TYPE_I8 && c->constant[0] == (UINT64_C(1) << 63)) snprintf(value, sizeof(value), "INT64_MIN");
                xdc_printf(&c->out, "    return %s;\n", value);
            } else if (f->returns_value && pc_display_render(c, c->display, f->return_type, expr, sizeof(expr))) {
                xdc_printf(&c->out, "  return %s;\n", expr);
            } else if (f->returns_value && (c->mod[0].kind == PC_MOD_REM || c->mod[0].kind == PC_MOD_DIV) && c->mod[0].bits == pc_type_bits(f->return_type)) {
                const pc_mod_value *value = c->mod;
                /* Only the signature pass for straight-line integer bodies
                 * requests refinement. Identity ties the proved arithmetic
                 * to the original parameter, not a later same-width value. */
                if (c->signature_feedback && value->scalar_base) {
                    for (size_t i = 0; i < f->parameter_count; i++) {
                        char identity[32];
                        snprintf(identity, sizeof(identity), "v%zu", i);
                        if (!strcmp(value->identity, identity) && pc_type_bits(f->parameters[i].type) == value->bits && !f->parameters[i].pointee_type) {
                            c->signature_feedback->matched = true;
                            c->signature_feedback->parameter = i;
                            c->signature_feedback->is_signed = !value->unsigned_result;
                            c->signature_feedback->bits = value->bits;
                        }
                    }
                }
                if (value->scalar_base && value->scalar_signed == !value->unsigned_result && pc_type_signed(f->return_type) == value->scalar_signed) {
                    char divisor[64];
                    pc_literal(c, divisor, sizeof(divisor), pc_mod_divisor(value), value->bits, value->scalar_signed);
                    xdc_printf(&c->out, "    return %s %c %s;\n", value->base, value->kind == PC_MOD_DIV ? '/' : '%', divisor);
                } else {
                    char remainder[240];
                    pc_mod_expression(value, remainder, sizeof(remainder));
                    xdc_printf(&c->out, "    return (%sint%u_t)%s;\n", pc_type_signed(f->return_type) ? "" : "u", pc_type_bits(f->return_type), remainder);
                }
            } else if (f->returns_value)
                xdc_printf(&c->out, "    return (%sint%u_t)%s;\n", pc_type_signed(f->return_type) ? "" : "u", pc_type_bits(f->return_type), c->reg[0]);
            else xdc_append(&c->out, "    return;\n");
            returned = true;
            off += len;
            break;
        }
        /* Full-width immediate assignments are immutable expressions;
         * retaining a declaration would leave dead locals before returns. */
        if ((d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_MOVABS) && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[0].size == 4 || d.opcode[0].size == 8)) {
            int reg = pc_reg(d.opcode[0].reg);
            if (reg < 0) goto failed;
            c->is_constant[reg] = true;
            c->constant[reg] = d.opcode[1].imm & pc_mask(d.opcode[0].size);
            c->display[reg] = pc_display_next(c, &d);
            c->known[reg] = UINT64_MAX;
            c->relative[reg] = false;
            c->symbol[reg][0] = 0;
            memset(c->truth + reg, 0, sizeof(c->truth[reg]));
            memset(c->mod + reg, 0, sizeof(c->mod[reg]));
            memset(c->pointer + reg, 0, sizeof(c->pointer[reg]));
            snprintf(c->reg[reg], sizeof(c->reg[reg]), "UINT64_C(0x%" PRIx64 ")", c->constant[reg]);
            off += len;
            continue;
        }
        /* Proven register counts use the same masked-count semantics as
         * immediates. Resolve before destination writes (e.g. SHL RCX,CL). */
        if (d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
            (d.name_id == CDISASM_X86_NAME_SHL || d.name_id == CDISASM_X86_NAME_SHR || d.name_id == CDISASM_X86_NAME_SAR || d.name_id == CDISASM_X86_NAME_ROL ||
             d.name_id == CDISASM_X86_NAME_ROR)) {
            uint64_t value;
            char checked[200];
            if (pc_constant_operand(c, d.opcode + 1, &value) && pc_read(c, &d, d.opcode + 1, checked, sizeof(checked))) {
                d.opcode[1].type = CDISASM_OPERAND_IMMEDIATE;
                d.opcode[1].imm = value;
                d.opcode[1].reg = 0;
                d.opcode[1].flags = 0;
            }
        }
        next_display = pc_display_next(c, &d);
        pc_stack_value copied = {0};
        if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].size == d.opcode[1].size) copied = pc_value_read(c, d.opcode + 1);
        bool symbol_copy =
            d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_MOVZX || d.name_id == CDISASM_X86_NAME_MOVSX || d.name_id == CDISASM_X86_NAME_MOVSXD;
        if (symbol_copy && d.name_id != CDISASM_X86_NAME_MOV && d.operand_count == 2) {
            copied = pc_value_read(c, d.opcode + 1);
            copied.is_constant = false;
            memset(&copied.pointer, 0, sizeof(copied.pointer));
        }
        /* Copies and extensions preserve a symbol only within its original
         * low-bit width. They do not establish a wider symbolic value. */
        if (symbol_copy && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && !pc_shift(d.opcode[0].reg) &&
            d.opcode[1].type == CDISASM_OPERAND_REGISTER && !pc_shift(d.opcode[1].reg)) {
            int src = pc_reg(d.opcode[1].reg);
            if (src >= 0 && !c->relative[src] && c->symbol[src][0] && c->symbol_bits[src] && c->symbol_bits[src] <= d.opcode[1].size * 8 &&
                c->symbol_bits[src] <= d.opcode[0].size * 8) {
                snprintf(copied.symbol, sizeof(copied.symbol), "%s", c->symbol[src]);
                copied.bits = c->symbol_bits[src];
                copied.is_signed = c->symbol_signed[src];
            }
        }
        if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].size == d.opcode[1].size && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            d.opcode[0].size >= 4) {
            uint64_t value;
            if (pc_readonly_value(c, &d, d.opcode + 1, &value)) {
                memset(&copied, 0, sizeof(copied));
                copied.is_constant = true;
                copied.constant = value;
            }
        }
        if (pc_constant_binary_name(d.name_id) && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER) copied = pc_constant_binary(c, &d);
        if (d.name_id == CDISASM_X86_NAME_LEA && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].size >= 4 &&
            d.opcode[1].type == CDISASM_OPERAND_MEMORY && d.opcode[1].base_reg == CDISASM_X86_REG_RIP && !d.opcode[1].index_reg &&
            !(d.opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) {
            copied.is_constant = true;
            copied.constant = (d.address + d.opcode_size + d.opcode[1].imm) & pc_mask(d.opcode[0].size);
        }
        bool constant_copy = false;
        uint64_t constant_value = 0;
        if (symbol_copy && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER) {
            int dest = pc_reg(d.opcode[0].reg);
            pc_stack_value source = pc_value_read(c, d.opcode + 1);
            if (!source.is_constant) source.is_constant = pc_readonly_value(c, &d, d.opcode + 1, &source.constant);
            if (dest >= 0 && source.is_constant) {
                unsigned bytes = d.opcode[0].size, source_bytes = d.opcode[1].size, shift = pc_shift(d.opcode[0].reg);
                uint64_t mask = pc_mask(bytes) << shift, value = source.constant & pc_mask(source_bytes);
                if ((d.name_id == CDISASM_X86_NAME_MOVSX || d.name_id == CDISASM_X86_NAME_MOVSXD) && (value & (UINT64_C(1) << (source_bytes * 8 - 1))))
                    value |= ~pc_mask(source_bytes);
                value &= pc_mask(bytes);
                if (bytes >= 4) {
                    constant_copy = true;
                    constant_value = value;
                } else if (c->is_constant[dest] && !c->relative[dest]) {
                    constant_copy = true;
                    constant_value = (c->constant[dest] & ~mask) | (value << shift);
                }
            }
        }
        if (pc_constant_binary_name(d.name_id) && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].size < 4 && copied.is_constant) {
            int dest = pc_reg(d.opcode[0].reg);
            unsigned shift = pc_shift(d.opcode[0].reg);
            uint64_t mask = pc_mask(d.opcode[0].size) << shift;
            if (dest >= 0 && c->is_constant[dest] && !c->relative[dest]) {
                constant_copy = true;
                constant_value = (c->constant[dest] & ~mask) | ((copied.constant << shift) & mask);
            }
        }
        if (d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            (d.name_id == CDISASM_X86_NAME_INC || d.name_id == CDISASM_X86_NAME_DEC || d.name_id == CDISASM_X86_NAME_NEG || d.name_id == CDISASM_X86_NAME_NOT)) {
            int dest = pc_reg(d.opcode[0].reg);
            pc_stack_value source = pc_value_read(c, d.opcode);
            if (dest >= 0 && source.is_constant) {
                unsigned bytes = d.opcode[0].size, shift = pc_shift(d.opcode[0].reg);
                uint64_t value = source.constant, mask = pc_mask(bytes);
                if (d.name_id == CDISASM_X86_NAME_INC) value++;
                else if (d.name_id == CDISASM_X86_NAME_DEC) value--;
                else if (d.name_id == CDISASM_X86_NAME_NEG) value = UINT64_C(0) - value;
                else value = ~value;
                value &= mask;
                constant_copy = true;
                constant_value = bytes >= 4 ? value : (c->constant[dest] & ~(mask << shift)) | (value << shift);
            }
        }
        if (d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE &&
            (d.name_id == CDISASM_X86_NAME_SHL || d.name_id == CDISASM_X86_NAME_SHR || d.name_id == CDISASM_X86_NAME_SAR || d.name_id == CDISASM_X86_NAME_ROL ||
             d.name_id == CDISASM_X86_NAME_ROR)) {
            int dest = pc_reg(d.opcode[0].reg);
            pc_stack_value source = pc_value_read(c, d.opcode);
            unsigned bytes = d.opcode[0].size, bits = bytes * 8;
            if (dest >= 0 && source.is_constant && (bits == 8 || bits == 16 || bits == 32 || bits == 64)) {
                unsigned count = (unsigned)d.opcode[1].imm & (bits == 64 ? 63 : 31), shift = pc_shift(d.opcode[0].reg);
                uint64_t value = source.constant, mask = pc_mask(bytes);
                /* Count zero and full rotations must never shift a host
                 * uint64_t by 64. SAR uses unsigned sign filling. */
                if (d.name_id == CDISASM_X86_NAME_ROL || d.name_id == CDISASM_X86_NAME_ROR) {
                    count %= bits;
                    if (count) value = d.name_id == CDISASM_X86_NAME_ROL ? (value << count) | (value >> (bits - count)) : (value >> count) | (value << (bits - count));
                } else if (count) {
                    bool negative = (value & (UINT64_C(1) << (bits - 1))) != 0;
                    if (count >= bits) value = d.name_id == CDISASM_X86_NAME_SAR && negative ? mask : 0;
                    else if (d.name_id == CDISASM_X86_NAME_SHL) value <<= count;
                    else {
                        value >>= count;
                        if (d.name_id == CDISASM_X86_NAME_SAR && negative) value |= mask ^ (mask >> count);
                    }
                }
                value &= mask;
                constant_copy = true;
                constant_value = bytes >= 4 ? value : (c->constant[dest] & ~(mask << shift)) | (value << shift);
            }
        }
        if (d.name_id == CDISASM_X86_NAME_IMUL && d.operand_count == 3 && d.opcode[0].type == CDISASM_OPERAND_REGISTER) {
            /* Three-operand IMUL reads operands 1 and 2, not the old
             * destination. Reuse the modular product proof before writing. */
            cdisasm_instruction product = d;
            product.opcode[0] = d.opcode[1];
            product.opcode[1] = d.opcode[2];
            pc_stack_value value = pc_constant_binary(c, &product);
            int dest = pc_reg(d.opcode[0].reg);
            unsigned bytes = d.opcode[0].size;
            if (dest >= 0 && value.is_constant) {
                if (bytes == 4 || bytes == 8) {
                    constant_copy = true;
                    constant_value = value.constant;
                } else if (bytes == 2 && c->is_constant[dest] && !c->relative[dest]) {
                    constant_copy = true;
                    constant_value = (c->constant[dest] & ~pc_mask(bytes)) | value.constant;
                }
            }
        }
        if (d.operand_count == 3 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && (d.name_id == CDISASM_X86_NAME_SHLD || d.name_id == CDISASM_X86_NAME_SHRD)) {
            int dest = pc_reg(d.opcode[0].reg);
            unsigned bytes = d.opcode[0].size, bits = bytes * 8;
            uint64_t raw_count;
            pc_stack_value a = pc_value_read(c, d.opcode), b = pc_value_read(c, d.opcode + 1);
            if (dest >= 0 && (bits == 16 || bits == 32 || bits == 64) && a.is_constant && pc_constant_operand(c, d.opcode + 2, &raw_count)) {
                unsigned count = (unsigned)raw_count & (bits == 64 ? 63 : 31);
                if (count <= bits && (!count || b.is_constant)) {
                    uint64_t value = a.constant, mask = pc_mask(bytes);
                    if (count == bits) value = b.constant;
                    else if (count)
                        value = d.name_id == CDISASM_X86_NAME_SHLD ? (a.constant << count) | (b.constant >> (bits - count))
                                                                   : (a.constant >> count) | (b.constant << (bits - count));
                    value &= mask;
                    if (bytes >= 4) {
                        constant_copy = true;
                        constant_value = value;
                    } else if (c->is_constant[dest] && !c->relative[dest]) {
                        constant_copy = true;
                        constant_value = (c->constant[dest] & ~mask) | value;
                    }
                }
            }
        }
        next_truth = pc_next_truth(c, &d);
        next_mod = pc_next_mod(c, &d);
        next_pointer = pc_next_pointer(c, &d);
        if (d.name_id == CDISASM_X86_NAME_NOP) ok = true;
        else if (d.operand_count == 2 && (d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_TEST)) {
            if (d.name_id == CDISASM_X86_NAME_CMP && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
                pc_reg(d.opcode[0].reg) >= 0 && d.opcode[0].reg == d.opcode[1].reg && d.opcode[0].size == d.opcode[1].size)
                ok = pc_compare(c, &d, "0", "0");
            else if (d.name_id == CDISASM_X86_NAME_TEST) {
                uint64_t left = 0, right = 0;
                ok = pc_read_partial(c, &d, d.opcode, a, sizeof(a), &left) && pc_read_partial(c, &d, d.opcode + 1, b, sizeof(b), &right);
                if (ok) {
                    uint64_t defined = pc_logic_defined(c, &d, left, right, '&');
                    ok = pc_compare(c, &d, a, b);
                    c->result_flags_unknown = defined != pc_mask(d.opcode[0].size);
                }
            } else ok = pc_read(c, &d, d.opcode, a, sizeof(a)) && pc_read(c, &d, d.opcode + 1, b, sizeof(b)) && pc_compare(c, &d, a, b);
        } else if (d.operand_count == 2 && (d.name_id == CDISASM_X86_NAME_ADC || d.name_id == CDISASM_X86_NAME_SBB)) {
            bool same = d.name_id == CDISASM_X86_NAME_SBB && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
                        d.opcode[0].reg == d.opcode[1].reg && d.opcode[0].size == d.opcode[1].size;
            if (same) {
                snprintf(a, sizeof(a), "0");
                snprintf(b, sizeof(b), "0");
            }
            if ((same || (pc_read(c, &d, d.opcode, a, sizeof(a)) && pc_read(c, &d, d.opcode + 1, b, sizeof(b)))) && pc_carry_arithmetic(c, &d, a, b)) {
                snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
                ok = pc_write(c, &d, d.opcode, expr);
                flags_written = ok;
            }
        } else if (d.operand_count == 1 && d.name_id >= CDISASM_X86_NAME_SETA && d.name_id <= CDISASM_X86_NAME_SETS) {
            ok = pc_condition(c, pc_condition_index(d.name_id), expr, sizeof(expr)) && pc_write(c, &d, d.opcode, expr);
        } else if (d.operand_count == 2 && d.name_id >= CDISASM_X86_NAME_CMOVA && d.name_id <= CDISASM_X86_NAME_CMOVS) {
            char condition[128];
            size_t temp = c->temporary++;
            if (pc_condition(c, pc_condition_index(d.name_id), condition, sizeof(condition)) && pc_read(c, &d, d.opcode, a, sizeof(a)) &&
                pc_read(c, &d, d.opcode + 1, b, sizeof(b))) {
                /* CMOV reads a memory source even when the condition is false. */
                xdc_printf(&c->out, "    uint64_t cm%zu = %s;\n", temp, b);
                snprintf(expr, sizeof(expr), "(%s) ? cm%zu : (%s)", condition, temp, a);
                ok = pc_write(c, &d, d.opcode, expr);
            }
        } else if (d.operand_count == 1 &&
                   (d.name_id == CDISASM_X86_NAME_NOT || d.name_id == CDISASM_X86_NAME_NEG || d.name_id == CDISASM_X86_NAME_INC || d.name_id == CDISASM_X86_NAME_DEC)) {
            if (pc_read(c, &d, d.opcode, a, sizeof(a))) {
                if (d.name_id == CDISASM_X86_NAME_NOT) snprintf(expr, sizeof(expr), "~(uint64_t)(%s)", a);
                else {
                    cdisasm_instruction arithmetic = d;
                    size_t carry = c->comparison;
                    bool carry_known = c->comparison_valid && !c->carry_unknown;
                    arithmetic.name_id = d.name_id == CDISASM_X86_NAME_INC ? CDISASM_X86_NAME_ADD : CDISASM_X86_NAME_SUB;
                    /* Clear operand metadata: this synthetic arithmetic has
                     * no source-level Boolean identity to propagate. */
                    arithmetic.opcode[1].type = CDISASM_OPERAND_IMMEDIATE;
                    arithmetic.opcode[1].imm = 1;
                    arithmetic.opcode[1].size = d.opcode[0].size;
                    if (!pc_compare(c, &arithmetic, d.name_id == CDISASM_X86_NAME_NEG ? "0" : a, d.name_id == CDISASM_X86_NAME_NEG ? a : "1")) goto failed;
                    if (d.name_id != CDISASM_X86_NAME_NEG) {
                        c->carry_unknown = !carry_known;
                        if (carry_known) xdc_printf(&c->out, "    cf%zu = cf%zu;\n", c->comparison, carry);
                        else xdc_printf(&c->out, "    cf%zu = 0;\n", c->comparison);
                    }
                    snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
                    flags_written = true;
                }
                ok = pc_write(c, &d, d.opcode, expr);
            }
        } else if (d.operand_count == 1 && (d.name_id == CDISASM_X86_NAME_MUL || d.name_id == CDISASM_X86_NAME_IMUL)) {
            cdisasm_opcode low = {0}, high = {0};
            unsigned bytes = d.opcode[0].size;
            size_t n = c->temporary++;
            bool is_signed = d.name_id == CDISASM_X86_NAME_IMUL;
            pc_mod_value product = {0};
            uint64_t multiplier = 0;
            if (bytes != 1 && bytes != 2 && bytes != 4 && bytes != 8) goto failed;
            low.type = high.type = CDISASM_OPERAND_REGISTER;
            low.size = high.size = bytes;
            low.reg = bytes == 1 ? CDISASM_X86_REG_AL : bytes == 2 ? CDISASM_X86_REG_AX : bytes == 4 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX;
            high.reg = bytes == 2 ? CDISASM_X86_REG_DX : bytes == 4 ? CDISASM_X86_REG_EDX : CDISASM_X86_REG_RDX;
            if (!pc_read(c, &d, &low, a, sizeof(a)) || !pc_read(c, &d, d.opcode, b, sizeof(b))) goto failed;
            if (bytes == 4 || bytes == 8) {
                if (pc_constant_operand(c, d.opcode, &multiplier)) product = pc_mod_read(c, &low);
                else if (pc_constant_operand(c, &low, &multiplier)) product = pc_mod_read(c, d.opcode);
                if ((product.kind != PC_MOD_BASE && !(product.kind == PC_MOD_PRESHIFT && !is_signed)) || product.bits != bytes * 8) memset(&product, 0, sizeof(product));
                else {
                    product.kind = PC_MOD_HIGH;
                    product.multiplier = multiplier & pc_mask(bytes);
                    product.unsigned_result = !is_signed;
                    product.post_shift = 0;
                    product.corrected = false;
                }
            }
            if (!pc_multiply(c, bytes, is_signed, a, b, n)) goto failed;
            flags_written = true;
            if (bytes == 1) {
                low.reg = CDISASM_X86_REG_AX;
                low.size = 2;
            }
            snprintf(expr, sizeof(expr), "ml%zu", n);
            ok = pc_write(c, &d, &low, expr);
            if (ok && bytes != 1) {
                snprintf(expr, sizeof(expr), "mh%zu", n);
                ok = pc_write(c, &d, &high, expr);
            }
            if (ok && product.kind) {
                if (product.unsigned_result) {
                    product.divisor = pc_reciprocal_divisor(product.bits, product.multiplier, 0, false, false, product.pre_shift);
                    if (product.divisor) product.kind = PC_MOD_DIV;
                }
                c->mod[2] = product;
            }
        } else if (d.operand_count == 3 && (d.name_id == CDISASM_X86_NAME_SHLD || d.name_id == CDISASM_X86_NAME_SHRD)) {
            unsigned bits = d.opcode[0].size * 8, count;
            uint64_t value;
            if ((bits != 16 && bits != 32 && bits != 64) || !pc_constant_operand(c, d.opcode + 2, &value) || !pc_read(c, &d, d.opcode, a, sizeof(a))) goto failed;
            if (d.opcode[2].type == CDISASM_OPERAND_REGISTER && !pc_read(c, &d, d.opcode + 2, b, sizeof(b))) goto failed;
            count = (unsigned)value & (bits == 64 ? 63 : 31);
            if (count > bits) goto failed;
            if (count) {
                if (!pc_read(c, &d, d.opcode + 1, b, sizeof(b)) || !pc_double_shift(c, &d, a, b, count)) goto failed;
                snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
            } else snprintf(expr, sizeof(expr), "%s", a);
            ok = pc_write(c, &d, d.opcode, expr);
            flags_written = ok;
        } else if (d.operand_count == 3 && d.name_id == CDISASM_X86_NAME_IMUL) {
            if (pc_read(c, &d, d.opcode + 1, a, sizeof(a)) && pc_read(c, &d, d.opcode + 2, b, sizeof(b))) {
                size_t n = c->temporary++;
                if (!pc_multiply(c, d.opcode[0].size, true, a, b, n)) goto failed;
                snprintf(expr, sizeof(expr), "ml%zu", n);
                flags_written = true;
                ok = pc_write(c, &d, d.opcode, expr);
            }
        } else if (d.operand_count == 2 && (d.opcode[0].type == CDISASM_OPERAND_REGISTER || d.opcode[0].type == CDISASM_OPERAND_MEMORY) &&
                   (d.opcode[1].type == CDISASM_OPERAND_REGISTER || d.opcode[1].type == CDISASM_OPERAND_MEMORY) &&
                   (d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_MOVZX || d.name_id == CDISASM_X86_NAME_MOVSX ||
                    d.name_id == CDISASM_X86_NAME_MOVSXD) &&
                   !pc_read(c, &d, d.opcode + 1, b, sizeof(b))) {
            uint64_t defined, source_mask = pc_mask(d.opcode[1].size), dest_mask = pc_mask(d.opcode[0].size);
            int source = pc_reg(d.opcode[1].reg), dest = pc_reg(d.opcode[0].reg);
            if ((d.opcode[1].type == CDISASM_OPERAND_REGISTER && (source < 0 || c->relative[source])) ||
                (d.opcode[0].type == CDISASM_OPERAND_REGISTER && (dest < 0 || dest == 4)) || !pc_read_partial(c, &d, d.opcode + 1, b, sizeof(b), &defined))
                goto failed;
            if (d.name_id == CDISASM_X86_NAME_MOVZX) {
                defined |= dest_mask & ~source_mask;
                snprintf(expr, sizeof(expr), "%s", b);
            } else if (d.name_id == CDISASM_X86_NAME_MOVSX || d.name_id == CDISASM_X86_NAME_MOVSXD) {
                if (defined & (UINT64_C(1) << (d.opcode[1].size * 8 - 1))) defined |= dest_mask & ~source_mask;
                snprintf(expr, sizeof(expr), "(uint64_t)(int64_t)(int%u_t)(%s)", d.opcode[1].size * 8, b);
            } else snprintf(expr, sizeof(expr), "%s", b);
            if (symbol_copy && copied.symbol[0] && copied.bits && (defined & pc_mask(copied.bits / 8)) == pc_mask(copied.bits / 8)) {
                copied.is_constant = false;
                memset(&copied.pointer, 0, sizeof(copied.pointer));
            } else memset(&copied, 0, sizeof(copied));
            ok = pc_write_partial(c, &d, d.opcode, expr, defined);
        } else if (d.operand_count == 2) {
            if (d.name_id == CDISASM_X86_NAME_LEA && d.opcode[1].type == CDISASM_OPERAND_MEMORY)
                ok = pc_address(c, &d, d.opcode + 1, b, sizeof(b)) && pc_write(c, &d, d.opcode, b);
            else if (d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_MOVABS || d.name_id == CDISASM_X86_NAME_MOVZX)
                ok = pc_read(c, &d, d.opcode + 1, b, sizeof(b)) && pc_write(c, &d, d.opcode, b);
            else if (d.name_id == CDISASM_X86_NAME_MOVSX || d.name_id == CDISASM_X86_NAME_MOVSXD) {
                if (pc_read(c, &d, d.opcode + 1, b, sizeof(b))) {
                    snprintf(expr, sizeof(expr), "(uint64_t)(int64_t)(int%u_t)(%s)", d.opcode[1].size * 8, b);
                    ok = pc_write(c, &d, d.opcode, expr);
                }
            } else if ((d.name_id == CDISASM_X86_NAME_XOR || d.name_id == CDISASM_X86_NAME_SUB) && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                       d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == d.opcode[1].reg) {
                if (pc_compare(c, &d, "0", "0")) {
                    ok = pc_write(c, &d, d.opcode, "0");
                    flags_written = ok;
                }
            } else if (d.name_id == CDISASM_X86_NAME_AND || d.name_id == CDISASM_X86_NAME_OR || d.name_id == CDISASM_X86_NAME_XOR) {
                uint64_t left, right, defined;
                if (pc_read_partial(c, &d, d.opcode, a, sizeof(a), &left) && pc_read_partial(c, &d, d.opcode + 1, b, sizeof(b), &right)) {
                    char op = d.name_id == CDISASM_X86_NAME_AND ? '&' : d.name_id == CDISASM_X86_NAME_OR ? '|' : '^';
                    defined = pc_logic_defined(c, &d, left, right, op);
                    snprintf(expr, sizeof(expr), "((uint64_t)(%s) %c (uint64_t)(%s))", a, op, b);
                    /* CF/OF are always cleared. Result flags require all
                     * result bits, even though placeholders can be emitted. */
                    if (!pc_compare(c, &d, a, b)) goto failed;
                    c->result_flags_unknown = (defined & pc_mask(d.opcode[0].size)) != pc_mask(d.opcode[0].size);
                    snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
                    flags_written = true;
                    ok = pc_write_partial(c, &d, d.opcode, expr, defined);
                }
            } else if (d.name_id == CDISASM_X86_NAME_ADD || d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_XOR || d.name_id == CDISASM_X86_NAME_AND ||
                       d.name_id == CDISASM_X86_NAME_OR || d.name_id == CDISASM_X86_NAME_IMUL) {
                if (pc_read(c, &d, d.opcode, a, sizeof(a)) && pc_read(c, &d, d.opcode + 1, b, sizeof(b))) {
                    char op = d.name_id == CDISASM_X86_NAME_ADD   ? '+'
                              : d.name_id == CDISASM_X86_NAME_SUB ? '-'
                              : d.name_id == CDISASM_X86_NAME_XOR ? '^'
                              : d.name_id == CDISASM_X86_NAME_AND ? '&'
                              : d.name_id == CDISASM_X86_NAME_OR  ? '|'
                                                                  : '*';
                    snprintf(expr, sizeof(expr), "((uint64_t)(%s) %c (uint64_t)(%s))", a, op, b);
                    if (d.name_id == CDISASM_X86_NAME_ADD || d.name_id == CDISASM_X86_NAME_SUB) {
                        if (!pc_compare(c, &d, a, b)) goto failed;
                        snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
                        flags_written = true;
                    } else if (d.name_id == CDISASM_X86_NAME_IMUL) {
                        size_t n = c->temporary++;
                        if (!pc_multiply(c, d.opcode[0].size, true, a, b, n)) goto failed;
                        snprintf(expr, sizeof(expr), "ml%zu", n);
                        flags_written = true;
                    }
                    ok = pc_write(c, &d, d.opcode, expr);
                }
            } else if (d.name_id == CDISASM_X86_NAME_ROL || d.name_id == CDISASM_X86_NAME_ROR) {
                unsigned bits = d.opcode[0].size * 8, count;
                if ((bits != 8 && bits != 16 && bits != 32 && bits != 64) || d.opcode[1].type != CDISASM_OPERAND_IMMEDIATE || !pc_read(c, &d, d.opcode, a, sizeof(a)))
                    goto failed;
                count = (unsigned)d.opcode[1].imm & (bits == 64 ? 63 : 31);
                if (count) {
                    if (!pc_rotate_constant(c, &d, a, count)) goto failed;
                    snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
                } else snprintf(expr, sizeof(expr), "%s", a);
                ok = pc_write(c, &d, d.opcode, expr);
                flags_written = ok;
            } else if (d.name_id == CDISASM_X86_NAME_SHL || d.name_id == CDISASM_X86_NAME_SHR || d.name_id == CDISASM_X86_NAME_SAR) {
                bool count_ok;
                if (d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && d.opcode[1].size == 0 && (d.opcode[1].flags & CDISASM_OPERAND_FLAG_IMPLICIT)) {
                    snprintf(b, sizeof(b), "UINT64_C(0x%" PRIx64 ")", d.opcode[1].imm);
                    count_ok = true;
                } else count_ok = pc_read(c, &d, d.opcode + 1, b, sizeof(b));
                uint64_t defined;
                if (count_ok && pc_read_partial(c, &d, d.opcode, a, sizeof(a), &defined)) {
                    unsigned bits = d.opcode[0].size * 8, mask = bits == 64 ? 63 : 31;
                    uint64_t widthmask = pc_mask(d.opcode[0].size), input_defined = defined;
                    if (d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
                        unsigned count = (unsigned)d.opcode[1].imm & mask;
                        if (count) {
                            if (d.name_id == CDISASM_X86_NAME_SHL) defined = (defined << count) | ((UINT64_C(1) << count) - 1);
                            else {
                                uint64_t top = count >= bits ? widthmask : (widthmask & ~(widthmask >> count));
                                bool sign_known = (defined & (UINT64_C(1) << (bits - 1))) != 0;
                                defined >>= count;
                                if (d.name_id == CDISASM_X86_NAME_SHR || sign_known) defined |= top;
                            }
                        }
                    } else if ((defined & widthmask) != widthmask) goto failed;
                    if (d.name_id == CDISASM_X86_NAME_SAR) {
                        /* Unsigned formulation: defined also for a masked count of zero. */
                        snprintf(expr, sizeof(expr),
                                 "(((uint64_t)(int64_t)(int%u_t)(%s) >> ((%s) & %u)) | (((%s) & %u) ? ((UINT64_C(0) - ((uint64_t)(int64_t)(int%u_t)(%s) >> 63)) << ((64 "
                                 "- ((%s) & %u)) & 63)) : 0))",
                                 bits, a, b, mask, b, mask, bits, a, b, mask);
                    } else snprintf(expr, sizeof(expr), "((uint64_t)(%s) %s ((%s) & %u))", a, d.name_id == CDISASM_X86_NAME_SHL ? "<<" : ">>", b, mask);
                    if (d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
                        unsigned count = (unsigned)d.opcode[1].imm & mask;
                        if (count == 0) flags_written = true; /* Preserve even an unknown incoming flag state. */
                        else if (count < bits && (input_defined & widthmask) == widthmask) {
                            if (!pc_shift_constant(c, &d, a, count)) goto failed;
                            snprintf(expr, sizeof(expr), "cv%zu", c->comparison);
                            flags_written = true;
                        }
                    }
                    ok = pc_write_partial(c, &d, d.opcode, expr, defined);
                }
            }
        }
        if (!ok) goto failed;
        if (d.opcode[0].type == CDISASM_OPERAND_REGISTER && pc_reg(d.opcode[0].reg) >= 0) c->display[pc_reg(d.opcode[0].reg)] = next_display;
        if ((d.name_id == CDISASM_X86_NAME_MOV || (pc_constant_binary_name(d.name_id) && d.operand_count == 2) || d.name_id == CDISASM_X86_NAME_LEA) &&
            d.opcode[0].type == CDISASM_OPERAND_REGISTER && !pc_shift(d.opcode[0].reg) && d.opcode[0].size >= 4) {
            int dest = pc_reg(d.opcode[0].reg);
            snprintf(c->symbol[dest], sizeof(c->symbol[dest]), "%s", copied.symbol);
            c->symbol_bits[dest] = copied.bits;
            c->symbol_signed[dest] = copied.is_signed;
            c->is_constant[dest] = copied.is_constant;
            c->constant[dest] = copied.constant;
            if (copied.pointer.type) c->pointer[dest] = copied.pointer;
        }
        if (symbol_copy && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && !pc_shift(d.opcode[0].reg) &&
            (d.name_id != CDISASM_X86_NAME_MOV || d.opcode[0].size < 4)) {
            int dest = pc_reg(d.opcode[0].reg);
            snprintf(c->symbol[dest], sizeof(c->symbol[dest]), "%s", copied.symbol);
            c->symbol_bits[dest] = copied.bits;
            c->symbol_signed[dest] = copied.is_signed;
            /* Partial writes must not describe untouched upper bits as a
             * whole-register constant or pointer. pc_write discarded these. */
        }
        if (constant_copy) {
            int dest = pc_reg(d.opcode[0].reg);
            if (c->known[dest] == UINT64_MAX) {
                c->is_constant[dest] = true;
                c->constant[dest] = constant_value;
            }
        }
        if (next_pointer.type) c->pointer[pc_reg(d.opcode[0].reg)] = next_pointer;
        if (next_mod.kind) c->mod[pc_reg(d.opcode[0].reg)] = next_mod;
        if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            (d.opcode[0].size == 4 || d.opcode[0].size == 8)) {
            char access[180];
            xxdecompiler_type_kind type;
            if (!d.opcode[1].index_reg && pc_typed_access(c, d.opcode + 1, access, sizeof(access), &type) && !pc_float_bits(type)) {
                int dest = pc_reg(d.opcode[0].reg);
                pc_mod_value *mod = c->mod + dest;
                mod->memory_offset = c->pointer[pc_reg(d.opcode[1].base_reg)].offset + (int64_t)d.opcode[1].imm;
                snprintf(mod->memory_origin, sizeof(mod->memory_origin), "%s", c->pointer[pc_reg(d.opcode[1].base_reg)].base);
                mod->kind = PC_MOD_BASE;
                mod->bits = mod->width = d.opcode[0].size * 8;
                mod->memory_base = true;
                mod->base_signed = pc_type_signed(type);
                snprintf(mod->identity, sizeof(mod->identity), "%s", c->reg[dest]);
                size_t length = strlen(access);
                if (length < sizeof(mod->base)) memcpy(mod->base, access, length + 1);
                else pc_use_identity_base(mod);
            }
        }
        if (next_truth.expression[0]) c->truth[pc_reg(d.opcode[0].reg)] = next_truth;
        if (!flags_written && d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST && d.name_id != CDISASM_X86_NAME_MOV &&
            d.name_id != CDISASM_X86_NAME_MOVABS && d.name_id != CDISASM_X86_NAME_MOVZX && d.name_id != CDISASM_X86_NAME_MOVSX && d.name_id != CDISASM_X86_NAME_MOVSXD &&
            d.name_id != CDISASM_X86_NAME_LEA && d.name_id != CDISASM_X86_NAME_NOP && d.name_id != CDISASM_X86_NAME_NOT && pc_condition_index(d.name_id) < 0)
            c->comparison_valid = false;
        if (c->out.status != XXDECOMPILER_OK) goto failed;
        off += len;
    }
    if (!returned && require_return) goto failed;
    c->terminated = returned;
    return true;
failed:
    if (c->out.status != XXDECOMPILER_OK) status = c->out.status;
    xdc_fail(r, status, (uint32_t)off, "pseudo-C: unsupported instruction, undefined register, invalid input, or resource limit at byte %zu", off);
    r->detail = c->failure;
    if (!r->detail.phase[0]) pc_detail_stage(&r->detail, "source-emission", "instruction-dataflow-control-flow-or-resource-limit");
    if (status == XXDECOMPILER_INVALID_IMAGE) pc_detail_stage(&r->detail, "decode", "decode");
    if (status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY)
        pc_detail_stage(&r->detail, c->out.status != XXDECOMPILER_OK ? "rendering" : "source-emission", "resource-limit");
    pc_detail_at(&r->detail, f, off);
    return false;
}

/* Merge both arms without assuming that either path ran. Mutable XMM/frame
 * storage already follows runtime branches; its definedness still needs a meet. */
static bool pc_emit_diamond(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const xxdecompiler_options *o,
                            xxdecompiler_result *r, size_t start, size_t skip, size_t target, size_t join, const char *condition, size_t *count, size_t *blocks,
                            unsigned depth)
{
    pc_context *left = NULL, *right = NULL;
    char merged[16][32] = {{0}};
    size_t flag = 0;
    xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
    size_t block_limit = o && o->max_blocks ? o->max_blocks : 4096, limit = o && o->max_instructions ? o->max_instructions : 100000;
    if (depth >= 32 || *blocks + 3 > block_limit || *count >= limit) {
        status = XXDECOMPILER_LIMIT_REACHED;
        goto failed;
    }
    *blocks += 3;
    ++*count; /* Account for the skipped unconditional branch. */
    left = malloc(sizeof(*left));
    right = malloc(sizeof(*right));
    if (!left || !right) {
        free(left);
        free(right);
        left = right = NULL;
        status = XXDECOMPILER_OUT_OF_MEMORY;
        goto failed;
    }
    *left = *c;
    *right = *c;
    xdc_buffer_init(&left->out, c->out.limit);
    xdc_buffer_init(&right->out, c->out.limit);
    if (!pc_emit_range(left, f, flags, o, r, start, skip, count, blocks, depth + 1, false)) goto preserve_error;
    right->temporary = left->temporary;
    if (!pc_emit_range(right, f, flags, o, r, target, join, count, blocks, depth + 1, false)) goto preserve_error;
    if (left->terminated || right->terminated) goto failed;
    c->temporary = right->temporary;
    for (size_t i = 0; i < 16; i++) {
        if (left->relative[i] != right->relative[i] || (left->relative[i] && left->offset[i] != right->offset[i])) goto failed;
        if (!left->relative[i] && strcmp(left->reg[i], right->reg[i])) {
            snprintf(merged[i], sizeof(merged[i]), "v%zu", c->temporary++);
            xdc_printf(&c->out, "    uint64_t %s = 0;\n", merged[i]);
        }
    }
    bool merge_flags = left->comparison_valid && right->comparison_valid;
    if (merge_flags) {
        flag = c->temporary++;
        xdc_printf(&c->out, "    uint8_t cf%zu=0,zf%zu=0,sf%zu=0,of%zu=0,pf%zu=0;\n", flag, flag, flag, flag, flag);
    }
    xdc_printf(&c->out, "    if (%s) {\n", condition);
    for (unsigned arm = 0; arm < 2; arm++) {
        pc_context *path = arm ? left : right;
        if (arm) xdc_append(&c->out, "    } else {\n");
        xdc_append_n(&c->out, path->out.data, path->out.size);
        for (size_t i = 0; i < 16; i++)
            if (merged[i][0]) xdc_printf(&c->out, "    %s = %s;\n", merged[i], path->reg[i][0] ? path->reg[i] : "0");
        if (merge_flags)
            xdc_printf(&c->out, "    cf%zu=cf%zu;zf%zu=zf%zu;sf%zu=sf%zu;of%zu=of%zu;pf%zu=pf%zu;\n", flag, path->comparison, flag, path->comparison, flag,
                       path->comparison, flag, path->comparison, flag, path->comparison);
    }
    xdc_append(&c->out, "    }\n");
    {
        xdc_buffer output = c->out;
        size_t temporary = c->temporary;
        *c = *left;
        c->out = output;
        c->temporary = temporary;
        c->used_globals |= right->used_globals;
    }
    for (size_t i = 0; i < 16; i++) {
        if (merged[i][0]) memcpy(c->reg[i], merged[i], sizeof(merged[i]));
        xdc_pc_bitvector facts = xdc_pc_bits_join(pc_register_facts(c, (unsigned)i), pc_register_facts(right, (unsigned)i));
        c->is_constant[i] = xdc_pc_bits_constant(facts);
        if (c->is_constant[i]) c->constant[i] = facts.value;
        c->known[i] = facts.defined;
        c->symbol[i][0] = 0;
        memset(c->truth + i, 0, sizeof(c->truth[i]));
        memset(c->mod + i, 0, sizeof(c->mod[i]));
        if (memcmp(c->pointer + i, right->pointer + i, sizeof(c->pointer[i]))) memset(c->pointer + i, 0, sizeof(c->pointer[i]));
    }
    for (size_t i = 0; i < 16; i++)
        if (memcmp(c->display + i, right->display + i, sizeof(c->display[i]))) memset(c->display + i, 0, sizeof(c->display[i]));
    c->display_blocked |= right->display_blocked;
    c->vector_known &= right->vector_known;
    pc_stack_merge(c, right);
    for (size_t i = 0; i < PC_FRAME_BYTES; i++) c->initialized[i] &= right->initialized[i];
    for (size_t i = 0; i < PC_FRAME_BYTES / 8; i++) {
        pc_frame_save *a = c->saved + i, *b = right->saved + i;
        if (a->active && (!b->active || a->relative != b->relative || a->offset != b->offset || a->known != b->known || strcmp(a->value, b->value))) a->active = false;
    }
    c->comparison_valid = merge_flags;
    if (merge_flags) c->comparison = flag;
    c->overflow_unknown |= right->overflow_unknown;
    c->carry_unknown |= right->carry_unknown;
    c->result_flags_unknown |= right->result_flags_unknown;
    c->equal_condition[0] = c->unequal_condition[0] = 0;
    memset(&c->equality, 0, sizeof(c->equality));
    memset(&c->sign_test, 0, sizeof(c->sign_test));
    xdc_buffer_free(&left->out);
    xdc_buffer_free(&right->out);
    free(left);
    free(right);
    if (c->out.status != XXDECOMPILER_OK) {
        memset(&r->detail, 0, sizeof(r->detail));
        pc_detail_stage(&r->detail, "rendering", "resource-limit");
        pc_detail_at(&r->detail, f, start);
        xdc_fail(r, c->out.status, (uint32_t)start, "if/else output limit exceeded");
        return false;
    }
    return true;
failed:
    xdc_fail(r, status, (uint32_t)start, "cannot merge native if/else at byte %zu", start);
    memset(&r->detail, 0, sizeof(r->detail));
    pc_detail_stage(&r->detail, "cfg-structuring", status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY ? "resource-limit" : "cfg-structuring");
    pc_detail_at(&r->detail, f, start);
    pc_detail_edge(&r->detail, f->address + skip, f->address + join);
preserve_error:
    if (left) {
        xdc_buffer_free(&left->out);
        free(left);
    }
    if (right) {
        xdc_buffer_free(&right->out);
        free(right);
    }
    return false;
}

/* Retain immutable parameter spill names only when the entire loop has no
 * memory writes, calls, or stack/frame-pointer changes. This deliberately
 * rejects uncertain effects instead of assuming a spill is loop-invariant. */
static void pc_loop_stack_metadata(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const pc_loop *loop)
{
    size_t off = loop->header, i;
    bool stable = true;
    while (off < loop->latch) {
        cdisasm_instruction d;
        uint32_t length = xdc_x86_decode64(f->code + off, loop->latch - off, f->address + off, flags, &d);
        if (!length || d.last_error_id || length > loop->latch - off) {
            stable = false;
            break;
        }
        /* Only these instructions have effects understood by this small scan. */
        switch (d.name_id) {
            case CDISASM_X86_NAME_MOV:
            case CDISASM_X86_NAME_MOVABS:
            case CDISASM_X86_NAME_MOVZX:
            case CDISASM_X86_NAME_MOVSX:
            case CDISASM_X86_NAME_MOVSXD:
            case CDISASM_X86_NAME_LEA:
            case CDISASM_X86_NAME_ADD:
            case CDISASM_X86_NAME_SUB:
            case CDISASM_X86_NAME_AND:
            case CDISASM_X86_NAME_OR:
            case CDISASM_X86_NAME_XOR:
            case CDISASM_X86_NAME_SHL:
            case CDISASM_X86_NAME_SHR:
            case CDISASM_X86_NAME_SAR:
            case CDISASM_X86_NAME_INC:
            case CDISASM_X86_NAME_DEC:
            case CDISASM_X86_NAME_NEG:
            case CDISASM_X86_NAME_NOT:
                if (!d.operand_count || d.opcode[0].type != CDISASM_OPERAND_REGISTER || pc_reg(d.opcode[0].reg) == 4 || pc_reg(d.opcode[0].reg) == 5) stable = false;
                break;
            case CDISASM_X86_NAME_CMP:
            case CDISASM_X86_NAME_TEST:
            case CDISASM_X86_NAME_NOP: break;
            default:
                if (!(d.opcode_groups & CDISASM_GROUP_JUMP)) stable = false;
                break;
        }
        if (!stable) break;
        off += length;
    }
    for (i = 0; i < PC_STACK_VALUES; i++) {
        pc_stack_value *v = c->stack_values + i;
        if (!stable || !v->symbol[0]) memset(v, 0, sizeof(*v));
        else {
            v->is_constant = false;
            v->constant = 0;
            memset(&v->pointer, 0, sizeof(v->pointer));
        }
    }
}

/* A single-entry back-edge uses mutable loop-carried variables. The first
 * iteration must be valid without assuming values defined by later ones. */
static bool pc_emit_loop(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const xxdecompiler_options *o,
                         xxdecompiler_result *r, const pc_loop *loop, size_t *count, size_t *blocks, unsigned depth)
{
    pc_context *body = NULL;
    size_t i, flag_merge, condition_id;
    char carried[16][32] = {{0}}, condition[2048];
    bool unknown_entry_overflow = false, unknown_entry_carry = false, unknown_entry_result = false, retry;
    size_t body_count, body_blocks;
    uint64_t entry_known[16];
    uint64_t entry_vector;
    xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
    size_t limit = o && o->max_instructions ? o->max_instructions : 100000;
    size_t block_limit = o && o->max_blocks ? o->max_blocks : 4096;
    if (depth >= 32 || *blocks + 2 > block_limit || *count >= limit) {
        status = XXDECOMPILER_LIMIT_REACHED;
        goto failed;
    }
    *blocks += 2;
    ++*count; /* The loop latch is not part of the body range. */
    body = (pc_context *)malloc(sizeof(*body));
    if (!body) {
        status = XXDECOMPILER_OUT_OF_MEMORY;
        goto failed;
    }
    pc_loop_stack_metadata(c, f, flags, loop);
    pc_memory_barrier(c);
    body_count = *count;
    body_blocks = *blocks;
    memcpy(entry_known, c->known, sizeof(entry_known));
    entry_vector = c->vector_known;
retry_entry:
    *body = *c;
    xdc_buffer_init(&body->out, c->out.limit);
    memcpy(body->known, entry_known, sizeof(entry_known));
    body->vector_known = entry_vector;
    if (unknown_entry_overflow) body->overflow_unknown = true;
    if (unknown_entry_carry) body->carry_unknown = true;
    if (unknown_entry_result) body->result_flags_unknown = true;
    for (i = 0; i < 16; i++) {
        body->symbol[i][0] = 0;
        body->is_constant[i] = false;
        memset(body->truth + i, 0, sizeof(body->truth[i]));
        memset(body->mod + i, 0, sizeof(body->mod[i]));
        memset(body->pointer + i, 0, sizeof(body->pointer[i]));
        if (!c->relative[i]) {
            snprintf(carried[i], sizeof(carried[i]), "v%zu", body->temporary++);
            memcpy(body->reg[i], carried[i], sizeof(carried[i]));
        }
    }
    flag_merge = body->temporary++;
    condition_id = body->temporary++;
    body->comparison = flag_merge;
    body->equal_condition[0] = 0;
    body->unequal_condition[0] = 0;
    if (!pc_emit_range(body, f, flags, o, r, loop->header, loop->latch, count, blocks, depth + 1, false)) {
        xdc_buffer_free(&body->out);
        free(body);
        return false;
    }
    if (body->terminated || !pc_condition(body, pc_condition_index(loop->condition), condition, sizeof(condition))) goto failed;
    retry = false;
    for (i = 0; i < 16; i++) {
        if (c->relative[i] != body->relative[i] || (c->relative[i] && c->offset[i] != body->offset[i])) goto failed;
        if ((body->known[i] & entry_known[i]) != entry_known[i]) {
            entry_known[i] &= body->known[i];
            retry = true;
        }
    }
    if ((body->vector_known & entry_vector) != entry_vector) {
        entry_vector &= body->vector_known;
        retry = true;
    }
    /* Meet entry and back-edge knowledge until stable. Each retry removes
     * register bits or flag knowledge, so at most 1091 weakenings are possible.
     * Reads requiring lost knowledge then correctly reject.
     * No output from the speculative body has reached the caller yet. */
    if (c->comparison_valid && !c->overflow_unknown && body->overflow_unknown && !unknown_entry_overflow) {
        unknown_entry_overflow = true;
        retry = true;
    }
    if (c->comparison_valid && !c->carry_unknown && body->carry_unknown && !unknown_entry_carry) {
        unknown_entry_carry = true;
        retry = true;
    }
    if (c->comparison_valid && !c->result_flags_unknown && body->result_flags_unknown && !unknown_entry_result) {
        unknown_entry_result = true;
        retry = true;
    }
    if (retry) {
        xdc_buffer_free(&body->out);
        *count = body_count;
        *blocks = body_blocks;
        goto retry_entry;
    }
    for (i = 0; i < PC_FRAME_BYTES; i++)
        if ((c->initialized[i] & body->initialized[i]) != c->initialized[i]) goto failed;
    for (i = 0; i < 16; i++)
        if (carried[i][0]) xdc_printf(&c->out, "    uint64_t %s = %s;\n", carried[i], c->reg[i][0] ? c->reg[i] : "0");
    if (c->comparison_valid)
        xdc_printf(&c->out, "    uint8_t cf%zu=cf%zu, zf%zu=zf%zu, sf%zu=sf%zu, of%zu=of%zu, pf%zu=pf%zu;\n", flag_merge, c->comparison, flag_merge, c->comparison,
                   flag_merge, c->comparison, flag_merge, c->comparison, flag_merge, c->comparison);
    else xdc_printf(&c->out, "    uint8_t cf%zu=0, zf%zu=0, sf%zu=0, of%zu=0, pf%zu=0;\n", flag_merge, flag_merge, flag_merge, flag_merge, flag_merge);
    xdc_printf(&c->out, "    uint8_t loop%zu;\n    do {\n", condition_id);
    if (body->out.size) xdc_append_n(&c->out, body->out.data, body->out.size);
    c->used_globals |= body->used_globals;
    xdc_printf(&c->out, "    loop%zu = (%s);\n", condition_id, condition);
    for (i = 0; i < 16; i++) {
        if (carried[i][0]) {
            xdc_printf(&c->out, "    %s = %s;\n", carried[i], body->reg[i][0] ? body->reg[i] : "0");
            memcpy(c->reg[i], carried[i], sizeof(carried[i]));
        }
        c->known[i] = body->known[i];
        c->symbol[i][0] = 0;
        c->is_constant[i] = false;
        memset(c->truth + i, 0, sizeof(c->truth[i]));
        memset(c->mod + i, 0, sizeof(c->mod[i]));
        memset(c->pointer + i, 0, sizeof(c->pointer[i]));
    }
    xdc_printf(&c->out, "    cf%zu=cf%zu; zf%zu=zf%zu; sf%zu=sf%zu; of%zu=of%zu; pf%zu=pf%zu;\n", flag_merge, body->comparison, flag_merge, body->comparison, flag_merge,
               body->comparison, flag_merge, body->comparison, flag_merge, body->comparison);
    xdc_printf(&c->out, "    } while (loop%zu);\n", condition_id);
    memcpy(c->initialized, body->initialized, sizeof(c->initialized));
    for (i = 0; i < PC_FRAME_BYTES / 8; i++) {
        pc_frame_save *a = c->saved + i, *b = body->saved + i;
        if (a->active && (!b->active || a->relative != b->relative || a->offset != b->offset || a->known != b->known || strcmp(a->value, b->value))) a->active = false;
    }
    c->vector_known = body->vector_known;
    c->overflow_unknown = body->overflow_unknown;
    c->carry_unknown = body->carry_unknown;
    c->result_flags_unknown = body->result_flags_unknown;
    c->comparison = flag_merge;
    c->comparison_valid = true;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    c->temporary = body->temporary;
    xdc_buffer_free(&body->out);
    free(body);
    if (c->out.status != XXDECOMPILER_OK) {
        status = c->out.status;
        body = NULL;
        goto failed;
    }
    return true;
failed:
    if (body) {
        xdc_buffer_free(&body->out);
        free(body);
    }
    xdc_fail(r, status, (uint32_t)loop->header, "cannot structure native loop at byte %zu", loop->header);
    memset(&r->detail, 0, sizeof(r->detail));
    pc_detail_stage(
        &r->detail, "cfg-structuring",
        status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY ? "resource-limit" : "instruction-dataflow-control-flow-or-resource-limit");
    pc_detail_at(&r->detail, f, loop->header);
    pc_detail_edge(&r->detail, f->address + loop->latch, f->address + loop->header);
    return false;
}

/* Prove a single CMP/TEST loop-entry condition from immutable constants.
 * Do not inspect later iterations or infer a range from sampled executions. */
static bool pc_pretest_enters(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const pc_loop *loop, size_t test)
{
    cdisasm_instruction d;
    uint32_t length;
    pc_stack_value a, b;
    unsigned bits;
    uint64_t mask, left, right, value, sign;
    bool cf, zf, sf, of, pf;
    int index;
    if (test >= loop->latch || loop->latch > f->code_size) return false;
    length = xdc_x86_decode64(f->code + test, loop->latch - test, f->address + test, flags, &d);
    if (!length || d.last_error_id || length != loop->latch - test || d.operand_count != 2 || (d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) ||
        (d.opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE))
        return false;
    bits = d.opcode[0].size * 8;
    if (bits != 8 && bits != 16 && bits != 32 && bits != 64) return false;
    a = pc_value_read(c, d.opcode);
    b = pc_value_read(c, d.opcode + 1);
    if (!a.is_constant || !b.is_constant) return false;
    mask = pc_mask(bits / 8);
    sign = UINT64_C(1) << (bits - 1);
    left = a.constant & mask;
    right = (d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE ? d.opcode[1].imm : b.constant) & mask;
    if (d.name_id == CDISASM_X86_NAME_CMP) {
        value = (left - right) & mask;
        cf = left < right;
        of = ((left ^ right) & (left ^ value) & sign) != 0;
    } else {
        value = left & right;
        cf = false;
        of = false;
    }
    zf = value == 0;
    sf = (value & sign) != 0;
    pf = ((UINT64_C(0x9669) >> ((value ^ (value >> 4)) & 15)) & 1) != 0;
    index = pc_condition_index(loop->condition);
    switch (index) {
        case 0: return !cf && !zf;
        case 1: return !cf;
        case 2: return cf;
        case 3: return cf || zf;
        case 4: return zf;
        case 5: return !zf && sf == of;
        case 6: return sf == of;
        case 7: return sf != of;
        case 8: return zf || sf != of;
        case 9: return !zf;
        case 10: return !of;
        case 11: return !pf;
        case 12: return !sf;
        case 13: return of;
        case 14: return pf;
        case 15: return sf;
        default: return false;
    }
}

/* Rotate an initial jump into a first condition evaluation and a guarded
 * do/while. Merge the zero-iteration path just like a forward conditional. */
static bool pc_emit_pretest(pc_context *c, const xxdecompiler_pseudoc_function *f, const cdisasm_x86_decode_flags *flags, const xxdecompiler_options *o,
                            xxdecompiler_result *r, const pc_loop *loop, size_t test, size_t *count, size_t *blocks, unsigned depth)
{
    pc_context *body = NULL;
    char condition[2048], merged[16][32] = {{0}};
    size_t i, flag_merge;
    xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
    size_t block_limit = o && o->max_blocks ? o->max_blocks : 4096;
    if (depth >= 32 || *blocks + 2 > block_limit) {
        status = XXDECOMPILER_LIMIT_REACHED;
        goto failed;
    }
    *blocks += 2;
    bool enters = pc_pretest_enters(c, f, flags, loop, test);
    if (!pc_emit_range(c, f, flags, o, r, test, loop->latch, count, blocks, depth + 1, false)) return false;
    if (enters) return pc_emit_loop(c, f, flags, o, r, loop, count, blocks, depth + 1);
    if (c->terminated || !pc_condition(c, pc_condition_index(loop->condition), condition, sizeof(condition))) goto failed;
    body = (pc_context *)malloc(sizeof(*body));
    if (!body) {
        status = XXDECOMPILER_OUT_OF_MEMORY;
        goto failed;
    }
    pc_loop_stack_metadata(c, f, flags, loop);
    pc_memory_barrier(c);
    *body = *c;
    xdc_buffer_init(&body->out, c->out.limit);
    if (!pc_emit_loop(body, f, flags, o, r, loop, count, blocks, depth + 1)) {
        xdc_buffer_free(&body->out);
        free(body);
        return false;
    }
    c->temporary = body->temporary;
    for (i = 0; i < 16; i++) {
        if (c->relative[i] != body->relative[i] || (c->relative[i] && c->offset[i] != body->offset[i])) goto failed;
        if (!c->relative[i] && strcmp(c->reg[i], body->reg[i])) {
            snprintf(merged[i], sizeof(merged[i]), "v%zu", c->temporary++);
            xdc_printf(&c->out, "    uint64_t %s = %s;\n", merged[i], c->reg[i][0] ? c->reg[i] : "0");
        }
    }
    flag_merge = c->temporary++;
    xdc_printf(&c->out, "    uint8_t cf%zu=cf%zu, zf%zu=zf%zu, sf%zu=sf%zu, of%zu=of%zu, pf%zu=pf%zu;\n", flag_merge, c->comparison, flag_merge, c->comparison,
               flag_merge, c->comparison, flag_merge, c->comparison, flag_merge, c->comparison);
    xdc_printf(&c->out, "    if (%s) {\n", condition);
    xdc_append_n(&c->out, body->out.data, body->out.size);
    c->used_globals |= body->used_globals;
    for (i = 0; i < 16; i++) {
        if (merged[i][0]) {
            xdc_printf(&c->out, "    %s = %s;\n", merged[i], body->reg[i][0] ? body->reg[i] : "0");
            memcpy(c->reg[i], merged[i], sizeof(merged[i]));
            c->symbol[i][0] = 0;
            c->is_constant[i] = false;
            memset(c->truth + i, 0, sizeof(c->truth[i]));
            memset(c->mod + i, 0, sizeof(c->mod[i]));
            memset(c->pointer + i, 0, sizeof(c->pointer[i]));
        }
        c->known[i] &= body->known[i];
    }
    pc_stack_merge(c, body);
    for (i = 0; i < PC_FRAME_BYTES; i++) c->initialized[i] &= body->initialized[i];
    for (i = 0; i < PC_FRAME_BYTES / 8; i++) {
        pc_frame_save *a = c->saved + i, *b = body->saved + i;
        if (a->active && (!b->active || a->relative != b->relative || a->offset != b->offset || a->known != b->known || strcmp(a->value, b->value))) a->active = false;
    }
    xdc_printf(&c->out, "    cf%zu=cf%zu; zf%zu=zf%zu; sf%zu=sf%zu; of%zu=of%zu; pf%zu=pf%zu;\n    }\n", flag_merge, body->comparison, flag_merge, body->comparison,
               flag_merge, body->comparison, flag_merge, body->comparison, flag_merge, body->comparison);
    c->vector_known &= body->vector_known;
    c->overflow_unknown = c->overflow_unknown || body->overflow_unknown;
    c->carry_unknown = c->carry_unknown || body->carry_unknown;
    c->result_flags_unknown = c->result_flags_unknown || body->result_flags_unknown;
    c->comparison = flag_merge;
    c->comparison_valid = true;
    c->equal_condition[0] = 0;
    c->unequal_condition[0] = 0;
    xdc_buffer_free(&body->out);
    free(body);
    body = NULL;
    if (c->out.status != XXDECOMPILER_OK) {
        status = c->out.status;
        goto failed;
    }
    return true;
failed:
    if (body) {
        xdc_buffer_free(&body->out);
        free(body);
    }
    xdc_fail(r, status, (uint32_t)test, "cannot structure pretested native loop at byte %zu", test);
    memset(&r->detail, 0, sizeof(r->detail));
    pc_detail_stage(
        &r->detail, "cfg-structuring",
        status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY ? "resource-limit" : "instruction-dataflow-control-flow-or-resource-limit");
    pc_detail_at(&r->detail, f, test);
    pc_detail_edge(&r->detail, f->address + loop->latch, f->address + loop->header);
    return false;
}

#endif
static xxdecompiler_status pc_decompile_impl(const xxdecompiler_pseudoc_function *f, const xxdecompiler_options *o, xxdecompiler_result *r,
                                             pc_signature_feedback *feedback)
{
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    pc_detail_stage(&r->detail, "validation", "metadata");
    if (!f || !f->code || !f->code_size || f->parameter_count > 16 || (f->parameter_count && !f->parameters) || f->global_count > 64 ||
        (f->global_count && !f->globals) || f->callee_count > 64 || (f->callee_count && !f->callees))
        return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid pseudo-C function");
    if (o && (o->max_instructions > 1000000 || o->max_blocks > 65536 || o->max_output_bytes > 256u * 1024u * 1024u))
        return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
    if (!pc_type_bits(f->return_type) && f->return_type != XXDECOMPILER_TYPE_F4 && f->return_type != XXDECOMPILER_TYPE_F8)
        return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "unsupported return type");
    if (f->family != XXDECOMPILER_FAMILY_X86 || (f->mode && f->mode != 64)) {
        pc_detail_stage(&r->detail, "source-backend", "source-backend");
        return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "source pseudo-C currently requires x86-64");
    }
    if (f->code_size > 16u * 1024u * 1024u || f->address > UINT64_MAX - f->code_size) {
        pc_detail_stage(&r->detail, "validation", "resource-limit");
        return xdc_fail(r, XXDECOMPILER_LIMIT_REACHED, 0, "native input size/address limit");
    }
    if (f->literal_hint_count > 128 || (f->literal_hint_count && !f->literal_hints)) return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid literal hints");
    for (size_t i = 0; i < f->literal_hint_count; i++) {
        const xxdecompiler_pseudoc_literal_hint *hint = f->literal_hints + i;
        if (hint->radix != 0 && hint->radix != 2 && hint->radix != 8 && hint->radix != 10 && hint->radix != 16)
            return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid literal radix");
    }
    if (f->value_selector_count > 128 || (f->value_selector_count && !f->value_selectors))
        return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid value selectors");
    for (size_t i = 0; i < f->value_selector_count; i++) {
        const xxdecompiler_pseudoc_value_selector *selector = f->value_selectors + i;
        if ((selector->kind != XXDECOMPILER_PC_SELECTOR_SEQUENCE && selector->kind != XXDECOMPILER_PC_SELECTOR_HASH) ||
            (selector->radix != 2 && selector->radix != 8 && selector->radix != 10 && selector->radix != 16 &&
             !(selector->kind == XXDECOMPILER_PC_SELECTOR_HASH && selector->radix == 0)))
            return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid exact value selector");
    }
    if (f->readonly_count > 128 || (f->readonly_count && !f->readonly_regions)) return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid immutable data regions");
    size_t readonly_bytes = 0;
    for (size_t i = 0; i < f->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *region = f->readonly_regions + i;
        if (!region->data || !region->size || region->size > 16u * 1024u * 1024u - readonly_bytes || region->address > UINT64_MAX - region->size)
            return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid immutable data range");
        readonly_bytes += region->size;
        for (size_t j = 0; j < i; j++) {
            const xxdecompiler_pseudoc_readonly *other = f->readonly_regions + j;
            if (region->address < other->address + other->size && other->address < region->address + region->size)
                return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "overlapping immutable data ranges");
        }
    }
#if XXDECOMPILER_ENABLE_X86
    {
        cdisasm_x86_decode_flags flags;
        pc_context c = {0};
        size_t off = 0, count = 0, i;
        char *name;
        pc_detail_stage(&r->detail, "binding", "metadata");
        c.signature_feedback = feedback;
        xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
        if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK)
            return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "decoder capabilities unavailable");
        xdc_buffer_init(&c.out, o && o->max_output_bytes ? o->max_output_bytes : 16u * 1024u * 1024u);
        c.relative[4] = true;
        c.offset[4] = 0;
        c.decimal_constants = o && o->pseudoc_decimal_constants;
        c.segment_bases = o && o->pseudoc_segment_bases;
        c.require_global_radix = o && o->pseudoc_require_global_radix;
        c.fp_nearest = o && o->pseudoc_fp_nearest;
        if (c.segment_bases) xdc_append(&c.out, "extern uint64_t load_le_fs_base(void);\nextern uint64_t load_le_gs_base(void);\n");
        c.globals = f->globals;
        c.global_count = f->global_count;
        c.display_names = f->display_scope != NULL;
        if (c.display_names) {
            if (!pc_display_bind(&c, f)) {
                status = XXDECOMPILER_UNSUPPORTED;
                snprintf(r->detail.missing_contract, sizeof(r->detail.missing_contract), "scalar namespace display binding");
                goto failed;
            }
            xdc_append(&c.out, "#ifndef XXDECOMPILER_DISPLAY_TYPES\n#define XXDECOMPILER_DISPLAY_TYPES\n");
            for (unsigned bits = 8; bits <= 64; bits *= 2) xdc_printf(&c.out, "typedef int%u_t int%u; typedef uint%u_t uint%u;\n", bits, bits / 8, bits, bits / 8);
            xdc_append(&c.out, "#endif\n");
        }
        c.readonly_regions = f->readonly_regions;
        c.readonly_count = f->readonly_count;
        for (i = 0; i < f->global_count; i++) {
            const xxdecompiler_pseudoc_global *g = f->globals + i;
            size_t j;
            unsigned bytes = pc_scalar_bits(g->type) / 8;
            uint64_t extent = pc_global_extent(g);
            if ((g->radix && g->radix != 2 && g->radix != 8 && g->radix != 10 && g->radix != 16) || (g->radix && (g->member_count || pc_float_bits(g->type)))) {
                status = XXDECOMPILER_INVALID_ARGUMENT;
                goto failed;
            }
            if (g->member_count) {
                unsigned alignment = 1;
                uint64_t offset = 0;
                if (g->type || g->element_count || g->member_count > 32 || !g->members) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
                for (size_t m = 0; m < g->member_count; m++) {
                    unsigned width = pc_scalar_bits(g->members[m].type) / 8;
                    if (!width || !g->members[m].type || offset % width || !pc_global_name(g->members[m].name)) {
                        status = XXDECOMPILER_INVALID_ARGUMENT;
                        goto failed;
                    }
                    for (size_t k = 0; k < m; k++)
                        if (!strcmp(g->members[k].name, g->members[m].name)) {
                            status = XXDECOMPILER_INVALID_ARGUMENT;
                            goto failed;
                        }
                    offset += width;
                    if (width > alignment) alignment = width;
                }
                if (offset % alignment) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            }
            if ((!g->member_count && (!g->type || !bytes || g->members)) || !extent || g->element_count > 1048576 ||
                !(c.display_names ? pc_display_identity(g->name) : pc_global_name(g->name)) || g->address > UINT64_MAX - extent ||
                (f->name && !strcmp(g->name, f->name))) {
                status = XXDECOMPILER_INVALID_ARGUMENT;
                goto failed;
            }
            if (!c.display_names) {
                char *function_name = xdc_identifier(f->name ? f->name : "decompiled", XXDECOMPILER_C);
                bool collision = function_name && !strcmp(function_name, g->name);
                free(function_name);
                if (collision) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            }
            for (j = 0; !c.display_names && j < f->parameter_count; j++) {
                char *parameter = xdc_identifier(f->parameters[j].name ? f->parameters[j].name : "param", XXDECOMPILER_C);
                bool collision = parameter && !strcmp(parameter, g->name);
                free(parameter);
                if (collision) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            }
            for (j = 0; j < i; j++) {
                const xxdecompiler_pseudoc_global *other = f->globals + j;
                uint64_t other_extent = pc_global_extent(other);
                if (!strcmp(g->name, other->name) || (g->address < other->address + other_extent && other->address < g->address + extent)) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            }
            if (g->member_count) {
                xdc_printf(&c.out, "#ifndef XXDECOMPILER_GLOBAL_%s\n#define XXDECOMPILER_GLOBAL_%s\nstruct xxdg_%s {\n", g->name, g->name, g->name);
                for (size_t m = 0; m < g->member_count; m++) {
                    const xxdecompiler_pseudoc_member *member = g->members + m;
                    if (pc_float_bits(member->type)) xdc_printf(&c.out, "    %s %s;\n", member->type == XXDECOMPILER_TYPE_F4 ? "float" : "double", member->name);
                    else xdc_printf(&c.out, "    %sint%u_t %s;\n", pc_type_signed(member->type) ? "" : "u", pc_scalar_bits(member->type), member->name);
                }
                xdc_printf(&c.out,
                           "};\n#endif\n#include <stddef.h>\n_Static_assert(sizeof(struct xxdg_%s)==%" PRIu64
                           ", \"global structure layout\");\nextern struct xxdg_%s %s;\n",
                           g->name, extent, g->name, g->name);
                uint64_t member_offset = 0;
                for (size_t m = 0; m < g->member_count; m++) {
                    const xxdecompiler_pseudoc_member *member = g->members + m;
                    xdc_printf(&c.out, "_Static_assert(offsetof(struct xxdg_%s,%s)==%" PRIu64 ", \"global member offset\");\n", g->name, member->name, member_offset);
                    xdc_printf(&c.out, "_Static_assert(_Generic(((struct xxdg_%s*)0)->%s, ", g->name, member->name);
                    if (pc_float_bits(member->type)) xdc_append(&c.out, member->type == XXDECOMPILER_TYPE_F4 ? "float" : "double");
                    else xdc_printf(&c.out, "%sint%u_t", pc_type_signed(member->type) ? "" : "u", pc_scalar_bits(member->type));
                    xdc_append(&c.out, ": 1, default: 0), \"global member type\");\n");
                    member_offset += pc_scalar_bits(member->type) / 8;
                }
                continue;
            }
            if (c.display_names) {
                const char *leaf;
                unsigned depth = pc_display_namespace(&c.out, g->name, &leaf);
                xdc_append(&c.out, "extern ");
                pc_display_type(&c.out, g->type);
                xdc_printf(&c.out, " %s", leaf);
                if (g->element_count) xdc_printf(&c.out, "[%u]", g->element_count);
                xdc_append(&c.out, ";");
                pc_display_close(&c.out, depth);
                continue;
            }
            if (pc_float_bits(g->type)) xdc_printf(&c.out, "extern %s %s", g->type == XXDECOMPILER_TYPE_F4 ? "float" : "double", g->name);
            else xdc_printf(&c.out, "extern %sint%u_t %s", pc_type_signed(g->type) ? "" : "u", bytes * 8, g->name);
            if (g->element_count) xdc_printf(&c.out, "[%u]", g->element_count);
            xdc_append(&c.out, ";\n");
        }
        for (i = 0; i < f->callee_count; i++) {
            const xxdecompiler_pseudoc_callee *callee = f->callees + i;
            size_t j, k;
            uint32_t used = 0;
            if (!pc_global_name(callee->name) || (!pc_type_bits(callee->return_type) && !pc_float_bits(callee->return_type)) || callee->parameter_count > 16 ||
                (callee->parameter_count && !callee->parameters) || (callee->does_not_return && callee->return_type != XXDECOMPILER_TYPE_VOID) ||
                (callee->clobbered_registers & ~UINT32_C(0xffef)) || (f->name && !strcmp(f->name, callee->name))) {
                status = XXDECOMPILER_INVALID_ARGUMENT;
                goto failed;
            }
            for (j = 0; j < i; j++)
                if (f->callees[j].address == callee->address || !strcmp(f->callees[j].name, callee->name)) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            for (j = 0; j < f->global_count; j++)
                if (!strcmp(f->globals[j].name, callee->name)) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            for (j = 0; j < f->parameter_count; j++) {
                char *parameter = xdc_identifier(f->parameters[j].name ? f->parameters[j].name : "param", XXDECOMPILER_C);
                bool collision = parameter && !strcmp(parameter, callee->name);
                free(parameter);
                if (collision) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
            }
            for (k = 0; k < callee->parameter_count; k++) {
                const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + k;
                unsigned reg = (unsigned)parameter->reg;
                if (parameter->stack_offset) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
                if (pc_float_bits(parameter->type)) {
                    if (reg < 16 || reg >= 32 || (used & (UINT32_C(1) << reg)) || parameter->pointee_type || parameter->buffer_size || parameter->buffer_access) {
                        status = XXDECOMPILER_INVALID_ARGUMENT;
                        goto failed;
                    }
                    used |= UINT32_C(1) << reg;
                    continue;
                }
                if (reg >= 16 || reg == 4 || (used & (1u << reg)) || !pc_type_bits(parameter->type) || parameter->pointee_type) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
                if ((parameter->buffer_size == 0) != (parameter->buffer_access == XXDECOMPILER_PC_BUFFER_NONE) ||
                    parameter->buffer_access < XXDECOMPILER_PC_BUFFER_NONE || parameter->buffer_access > XXDECOMPILER_PC_BUFFER_INOUT ||
                    parameter->buffer_size > PC_FRAME_ORIGIN || (parameter->buffer_size && parameter->type != XXDECOMPILER_TYPE_U8)) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
                used |= 1u << reg;
            }
            if (pc_float_bits(callee->return_type)) xdc_printf(&c.out, "extern %s %s(", callee->return_type == XXDECOMPILER_TYPE_F4 ? "float" : "double", callee->name);
            else if (callee->return_type)
                xdc_printf(&c.out, "extern %sint%u_t %s(", pc_type_signed(callee->return_type) ? "" : "u", pc_type_bits(callee->return_type), callee->name);
            else xdc_printf(&c.out, "%sextern void %s(", callee->does_not_return ? "_Noreturn " : "", callee->name);
            if (!callee->parameter_count) xdc_append(&c.out, "void");
            for (k = 0; k < callee->parameter_count; k++) {
                const xxdecompiler_pseudoc_parameter *parameter = callee->parameters + k;
                if (pc_float_bits(parameter->type)) xdc_printf(&c.out, "%s%s", k ? ", " : "", parameter->type == XXDECOMPILER_TYPE_F4 ? "float" : "double");
                else if (parameter->buffer_size)
                    xdc_printf(&c.out, "%s%suint8_t *", k ? ", " : "", parameter->buffer_access == XXDECOMPILER_PC_BUFFER_INPUT ? "const " : "");
                else xdc_printf(&c.out, "%s%sint%u_t", k ? ", " : "", pc_type_signed(parameter->type) ? "" : "u", pc_type_bits(parameter->type));
            }
            xdc_append(&c.out, ");\n");
        }
        if (c.display_names) {
            const char *leaf;
            unsigned depth = pc_display_namespace(&c.out, f->name, &leaf);
            pc_display_type(&c.out, f->returns_value ? f->return_type : XXDECOMPILER_TYPE_VOID);
            xdc_printf(&c.out, " %s(", leaf);
            for (size_t j = 0; j < f->parameter_count; j++) {
                if (j) xdc_append(&c.out, ", ");
                pc_display_type(&c.out, f->parameters[j].type);
            }
            xdc_append(&c.out, ");");
            pc_display_close(&c.out, depth);
            name = malloc(strlen(f->name) + 1);
            if (name) strcpy(name, f->name);
        } else name = xdc_identifier(f->name ? f->name : "decompiled", XXDECOMPILER_C);
        if (name && c.segment_bases && (!strcmp(name, "load_le_fs_base") || !strcmp(name, "load_le_gs_base"))) {
            free(name);
            status = XXDECOMPILER_INVALID_ARGUMENT;
            goto failed;
        }
        if (!name) {
            xdc_buffer_free(&c.out);
            return xdc_fail(r, XXDECOMPILER_OUT_OF_MEMORY, 0, "name allocation failed");
        }
        if (c.display_names) {
            pc_display_type(&c.out, f->returns_value ? f->return_type : XXDECOMPILER_TYPE_VOID);
            xdc_printf(&c.out, " %s(", name);
        } else if (f->returns_value && (f->return_type == XXDECOMPILER_TYPE_F4 || f->return_type == XXDECOMPILER_TYPE_F8))
            xdc_printf(&c.out, "%s %s(", f->return_type == XXDECOMPILER_TYPE_F4 ? "float" : "double", name);
        else if (f->returns_value) xdc_printf(&c.out, "%sint%u_t %s(", pc_type_signed(f->return_type) ? "" : "u", pc_type_bits(f->return_type), name);
        else xdc_printf(&c.out, "void %s(", name);
        free(name);
        for (i = 0; i < f->parameter_count; i++) {
            unsigned reg = (unsigned)f->parameters[i].reg;
            if (f->parameters[i].buffer_size || f->parameters[i].buffer_access) {
                status = XXDECOMPILER_INVALID_ARGUMENT;
                goto failed;
            }
            if (reg == XXDECOMPILER_PC_STACK) {
                const xxdecompiler_pseudoc_parameter *parameter = f->parameters + i;
                unsigned fp = pc_float_bits(parameter->type), bits = fp ? fp : pc_type_bits(parameter->type);
                size_t index;
                uint32_t offset = parameter->stack_offset;
                if (parameter->type == XXDECOMPILER_TYPE_VOID || !bits || parameter->pointee_type || offset % 8 || !pc_frame_range(offset, bits / 8, &index) ||
                    offset < 8) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
                for (unsigned b = 0; b < bits / 8; b++)
                    if (c.argument_bytes[offset + b]) {
                        status = XXDECOMPILER_INVALID_ARGUMENT;
                        goto failed;
                    }
                memset(c.argument_bytes + offset, 1, bits / 8);
                memset(c.initialized + index, UINT8_MAX, bits / 8);
                name = xdc_identifier(parameter->name ? parameter->name : "param", XXDECOMPILER_C);
                if (!name) {
                    status = XXDECOMPILER_OUT_OF_MEMORY;
                    goto failed;
                }
                if (fp) xdc_printf(&c.out, "%s%s arg%zu_%s", i ? ", " : "", fp == 32 ? "float" : "double", i, name);
                else xdc_printf(&c.out, "%s%sint%u_t arg%zu_%s", i ? ", " : "", pc_type_signed(parameter->type) ? "" : "u", bits, i, name);
                free(name);
                continue;
            }
            if (f->parameters[i].stack_offset) {
                status = XXDECOMPILER_INVALID_ARGUMENT;
                goto failed;
            }
            if (f->parameters[i].type == XXDECOMPILER_TYPE_F4 || f->parameters[i].type == XXDECOMPILER_TYPE_F8) {
                unsigned bytes = f->parameters[i].type == XXDECOMPILER_TYPE_F4 ? 4 : 8;
                if (reg < 16 || reg >= 32 || f->parameters[i].pointee_type || pc_vector_has(&c, reg - 16, 4)) {
                    status = XXDECOMPILER_INVALID_ARGUMENT;
                    goto failed;
                }
                name = xdc_identifier(f->parameters[i].name ? f->parameters[i].name : "param", XXDECOMPILER_C);
                if (!name) {
                    status = XXDECOMPILER_OUT_OF_MEMORY;
                    goto failed;
                }
                xdc_printf(&c.out, "%s%s arg%zu_%s", i ? ", " : "", bytes == 4 ? "float" : "double", i, name);
                free(name);
                pc_vector_define(&c, reg - 16, bytes);
                continue;
            }
            if (!pc_type_bits(f->parameters[i].type)) {
                status = XXDECOMPILER_UNSUPPORTED;
                goto failed;
            }
            if (f->parameters[i].pointee_type && (!pc_scalar_bits(f->parameters[i].pointee_type) || pc_type_bits(f->parameters[i].type) != 64)) {
                status = XXDECOMPILER_UNSUPPORTED;
                goto failed;
            }
            if (reg >= 16 || c.reg[reg][0]) {
                status = XXDECOMPILER_INVALID_ARGUMENT;
                goto failed;
            }
            name = xdc_identifier(f->parameters[i].name ? f->parameters[i].name : "param", XXDECOMPILER_C);
            if (!name) {
                status = XXDECOMPILER_OUT_OF_MEMORY;
                goto failed;
            }
            /* Prefix with position to avoid collisions with generated locals. */
            if (c.display_names) {
                if (i) xdc_append(&c.out, ", ");
                pc_display_type(&c.out, f->parameters[i].type);
                xdc_printf(&c.out, " %s", name);
                c.display[reg].bits = pc_type_bits(f->parameters[i].type);
                c.display[reg].count = 1;
                c.display[reg].terms[0].atom = (unsigned)i;
                c.display[reg].terms[0].factor = 1;
            } else
                xdc_printf(&c.out, "%s%sint%u_t arg%zu_%s", i ? ", " : "", pc_type_signed(f->parameters[i].type) ? "" : "u", pc_type_bits(f->parameters[i].type), i,
                           name);
            /* Readable aliases are optional. Avoid collisions with generated names. */
            if (f->parameters[i].type != XXDECOMPILER_TYPE_VOID && strlen(name) < sizeof(c.symbol[reg]) && strcmp(name, "frame") && strncmp(name, "fb", 2) &&
                strncmp(name, "arg", 3) && strncmp(name, "vx", 2) && !(name[0] == 'v' && name[1] >= '0' && name[1] <= '9') && strncmp(name, "cf", 2) &&
                strncmp(name, "zf", 2) && strncmp(name, "sf", 2) && strncmp(name, "of", 2) && strncmp(name, "pf", 2) && strncmp(name, "cl", 2) &&
                strncmp(name, "cr", 2) && strncmp(name, "cv", 2) && strncmp(name, "cm", 2) && strncmp(name, "ma", 2) && strncmp(name, "mb", 2) &&
                strncmp(name, "mp", 2) && strncmp(name, "mm", 2) && strncmp(name, "ml", 2) && strncmp(name, "mh", 2) && strncmp(name, "loop", 4) &&
                strncmp(name, "pb", 2)) {
                size_t j;
                bool unique = true;
                for (j = 0; j < 16; j++)
                    if (!strcmp(c.symbol[j], name)) unique = false;
                if (unique) snprintf(c.symbol[reg], sizeof(c.symbol[reg]), "%s", name);
            }
            c.symbol_bits[reg] = pc_type_bits(f->parameters[i].type);
            c.symbol_signed[reg] = pc_type_signed(f->parameters[i].type);
            if (f->parameters[i].pointee_type) {
                c.pointer[reg].type = f->parameters[i].pointee_type;
                if (c.symbol[reg][0]) memcpy(c.pointer[reg].base, c.symbol[reg], strlen(c.symbol[reg]) + 1);
                else snprintf(c.pointer[reg].base, sizeof(c.pointer[reg].base), "pb%zu", i);
                c.symbol_bits[reg] = 0;
            }
            free(name);
            snprintf(c.reg[reg], sizeof(c.reg[reg]), "v%zu", c.temporary++);
            c.known[reg] = pc_mask(pc_type_bits(f->parameters[i].type) / 8);
            c.relative[reg] = false;
        }
        if (!f->parameter_count) xdc_append(&c.out, "void");
        xdc_append(&c.out, ") {\n    uint8_t frame[8192] = {0};\n    uint64_t vx[16][2] = {{0}};\n");
        for (i = 0; i < f->parameter_count; i++) {
            name = xdc_identifier(f->parameters[i].name ? f->parameters[i].name : "param", XXDECOMPILER_C);
            if (!name) {
                status = XXDECOMPILER_OUT_OF_MEMORY;
                goto failed;
            }
            if (f->parameters[i].reg == XXDECOMPILER_PC_STACK) {
                const xxdecompiler_pseudoc_parameter *parameter = f->parameters + i;
                unsigned fp = pc_float_bits(parameter->type), bits = fp ? fp : pc_type_bits(parameter->type);
                size_t index = PC_FRAME_ORIGIN + parameter->stack_offset;
                if (fp)
                    xdc_printf(&c.out, "    union { %s value; uint%u_t bits; } stack_arg%zu = { .value = arg%zu_%s };\n", fp == 32 ? "float" : "double", bits, i, i,
                               name);
                else xdc_printf(&c.out, "    uint%u_t stack_arg%zu = (uint%u_t)arg%zu_%s;\n", bits, i, bits, i, name);
                for (unsigned b = 0; b < bits / 8; b++) xdc_printf(&c.out, "    frame[%zu] = (uint8_t)(stack_arg%zu%s >> %u);\n", index + b, i, fp ? ".bits" : "", b * 8);
                free(name);
                continue;
            }
            if (f->parameters[i].type == XXDECOMPILER_TYPE_F4 || f->parameters[i].type == XXDECOMPILER_TYPE_F8) {
                unsigned bits = f->parameters[i].type == XXDECOMPILER_TYPE_F4 ? 32 : 64;
                xdc_printf(&c.out, "    union { %s value; uint%u_t bits; } vx_arg%zu = { .value = arg%zu_%s };\n    vx[%u][0] = vx_arg%zu.bits;\n",
                           bits == 32 ? "float" : "double", bits, i, i, name, (unsigned)f->parameters[i].reg - 16, i);
                free(name);
                continue;
            }
            if (c.display_names) {
                xdc_printf(&c.out, "    uint64_t %s = (uint64_t)%s;\n", c.reg[f->parameters[i].reg], name);
                free(name);
                continue;
            }
            if (f->parameters[i].pointee_type) {
                unsigned reg = f->parameters[i].reg;
                xxdecompiler_type_kind type = f->parameters[i].pointee_type;
                if (pc_float_bits(type))
                    xdc_printf(&c.out, "    %s *%s = (%s*)(uintptr_t)arg%zu_%s;\n", type == XXDECOMPILER_TYPE_F4 ? "float" : "double", c.pointer[reg].base,
                               type == XXDECOMPILER_TYPE_F4 ? "float" : "double", i, name);
                else
                    xdc_printf(&c.out, "    %sint%u_t *%s = (%sint%u_t*)(uintptr_t)arg%zu_%s;\n", pc_type_signed(type) ? "" : "u", pc_type_bits(type),
                               c.pointer[reg].base, pc_type_signed(type) ? "" : "u", pc_type_bits(type), i, name);
            } else if (c.symbol[f->parameters[i].reg][0])
                xdc_printf(&c.out, "    %sint%u_t %s = arg%zu_%s;\n", pc_type_signed(f->parameters[i].type) ? "" : "u", pc_type_bits(f->parameters[i].type),
                           c.symbol[f->parameters[i].reg], i, name);
            xdc_printf(&c.out, "    uint64_t %s = (uint64_t)arg%zu_%s;\n", c.reg[f->parameters[i].reg], i, name);
            free(name);
        }
        if (!pc_resolve_sequences(&c, f, &flags, &off) || !pc_resolve_hashes(&c, f, &flags, &off)) {
            pc_detail_stage(&r->detail, "value-identity", "metadata");
            pc_detail_at(&r->detail, f, off);
            snprintf(r->detail.missing_contract, sizeof(r->detail.missing_contract), "exact constant value selector");
            goto failed;
        }
        {
            size_t blocks = 1;
            if (!pc_analyze_loops(&c, f, &flags, o, r) || !pc_emit_range(&c, f, &flags, o, r, 0, f->code_size, &count, &blocks, 0, true)) {
                free(c.hash_uses);
                free(c.loops);
                xdc_buffer_free(&c.out);
                return r->status;
            }
        }
        xdc_append(&c.out, "}\n");
        if (c.out.status != XXDECOMPILER_OK) goto failed;
        for (i = 0; i < c.value_selector_count; i++)
            if (!c.selector_applied[i] || c.hash_rendered[i] != c.hash_expected[i]) {
                pc_detail_stage(&r->detail, "value-identity", "metadata");
                snprintf(r->detail.missing_contract, sizeof(r->detail.missing_contract), "unrendered constant value selector");
                goto failed;
            }
        if (c.value_selector_count) {
            r->value_resolutions = malloc(c.value_selector_count * sizeof(*r->value_resolutions));
            if (!r->value_resolutions) {
                status = XXDECOMPILER_OUT_OF_MEMORY;
                goto failed;
            }
            memcpy(r->value_resolutions, c.value_resolutions, c.value_selector_count * sizeof(*r->value_resolutions));
            r->value_resolution_count = c.value_selector_count;
        }
        free(c.hash_uses);
        c.hash_uses = NULL;
        free(c.loops);
        c.loops = NULL;
        memset(&r->detail, 0, sizeof(r->detail));
        r->source_global_used_mask = c.used_globals;
        r->source = c.out.data;
        r->source_size = c.out.size;
        r->status = XXDECOMPILER_OK;
        return r->status;
    failed:
        if (c.out.status != XXDECOMPILER_OK) status = c.out.status;
        if (status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY) pc_detail_stage(&r->detail, "rendering", "resource-limit");
        free(c.hash_uses);
        free(c.loops);
        xdc_buffer_free(&c.out);
        return xdc_fail(r, status, (uint32_t)off, "pseudo-C: unsupported instruction, undefined register, invalid input, or resource limit at byte %zu", off);
    }
#else
    (void)o;
    (void)feedback;
    pc_detail_stage(&r->detail, "source-backend", "source-backend");
    return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "x86 backend disabled");
#endif
}

xxdecompiler_status xxdecompiler_decompile_pseudoc(const xxdecompiler_pseudoc_function *f, const xxdecompiler_options *o, xxdecompiler_result *r)
{
    return pc_decompile_impl(f, o, r, NULL);
}

#if XXDECOMPILER_ENABLE_X86
/* Minimal register-effect IR for signature recovery. Every accepted instruction
 * has an explicit read/write transfer; decoder operand ordering alone never
 * implies semantics. Unknown instructions fail closed. */
typedef struct pc_signature_effect {
    uint64_t read[32], write[32], kill[32];
    unsigned return_bytes, float_result;          /* 1=F4, 2=F8, 4=unknown */
    unsigned vector_copy_src, vector_copy_dest;   /* XMM index + 1, or zero. */
    unsigned vector_logic_src, vector_logic_dest; /* Demand on both low-lane operands. */
    unsigned integer_conversion_src;              /* XMM index + 1 for truncation into RAX. */
    unsigned char vector_type[16];                /* Typed low-lane writes; zero means no type evidence. */
} pc_signature_effect;
static bool pc_signature_address(pc_signature_effect *e, const cdisasm_opcode *p, unsigned bytes)
{
    unsigned regs[2] = {p->base_reg, p->index_reg};
    for (unsigned i = 0; i < 2; i++)
        if (regs[i] && regs[i] != CDISASM_X86_REG_RIP && regs[i] != CDISASM_X86_REG_EIP) {
            int reg = pc_reg(regs[i]);
            if (reg < 0) return false;
            e->read[reg] |= pc_mask(bytes);
        }
    return true;
}
static bool pc_signature_read(pc_signature_effect *e, const cdisasm_opcode *p, const cdisasm_instruction *d)
{
    if (p->type == CDISASM_OPERAND_MEMORY) return pc_signature_address(e, p, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8);
    if (p->type == CDISASM_OPERAND_IMMEDIATE) return true;
    int reg = pc_reg(p->reg);
    if (p->type != CDISASM_OPERAND_REGISTER || reg < 0 || (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8)) return false;
    e->read[reg] |= pc_mask(p->size) << pc_shift(p->reg);
    return true;
}
static bool pc_signature_write(pc_signature_effect *e, const cdisasm_opcode *p, const cdisasm_instruction *d)
{
    if (p->type == CDISASM_OPERAND_MEMORY) return pc_signature_address(e, p, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8);
    int reg = pc_reg(p->reg);
    if (p->type != CDISASM_OPERAND_REGISTER || reg < 0 || (p->size != 1 && p->size != 2 && p->size != 4 && p->size != 8)) return false;
    e->write[reg] |= p->size == 4 ? UINT64_MAX : pc_mask(p->size) << pc_shift(p->reg);
    if (reg == 0 && p->size >= 4) e->return_bytes = p->size;
    return true;
}
static bool pc_signature_float_read(pc_signature_effect *e, const cdisasm_opcode *p, const cdisasm_instruction *d, unsigned bytes)
{
    int reg = pc_vector_reg(p);
    if (reg >= 0) {
        e->read[reg + 16] |= pc_mask(bytes);
        return true;
    }
    return p->type == CDISASM_OPERAND_MEMORY && p->size == bytes && pc_signature_address(e, p, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8);
}
static bool pc_signature_float(const cdisasm_instruction *d, pc_signature_effect *e)
{
    unsigned name = d->name_id, read_bytes = 0, write_bytes = 0;
    bool read_dest = false, compare = false, integer = false;
    if (name == CDISASM_X86_NAME_CVTTSS2SI || name == CDISASM_X86_NAME_CVTTSD2SI) {
        unsigned bytes = name == CDISASM_X86_NAME_CVTTSS2SI ? 4 : 8;
        if (d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || (d->opcode[0].size != 4 && d->opcode[0].size != 8)) return false;
        if (!pc_signature_float_read(e, d->opcode + 1, d, bytes) || !pc_signature_write(e, d->opcode, d)) return false;
        /* A conversion from the floating return bank into the integer return
         * bank consumes that candidate. A subsequent floating write establishes
         * a new candidate; joins still retain any unconverted floating path. */
        if (pc_reg(d->opcode[0].reg) == 0 && pc_vector_reg(d->opcode + 1) >= 0) {
            e->integer_conversion_src = (unsigned)pc_vector_reg(d->opcode + 1) + 1;
            if (e->integer_conversion_src == 1) e->float_result = 4;
        }
        return true;
    }
    if (pc_vector_move_name(name) && d->operand_count == 2 && d->opcode[0].size == 16 && d->opcode[1].size == 16) {
        int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
        if (dest >= 0 && src >= 0) {
            e->vector_copy_src = (unsigned)src + 1;
            e->vector_copy_dest = (unsigned)dest + 1;
        } else {
            const cdisasm_opcode *memory = dest >= 0 ? d->opcode + 1 : d->opcode;
            if ((dest < 0 && src < 0) || memory->type != CDISASM_OPERAND_MEMORY ||
                !pc_signature_address(e, memory, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8))
                return false;
            if (src >= 0) e->read[src + 16] = UINT64_MAX; /* Full 128-bit store checked by emitter. */
        }
        if (dest >= 0) e->write[dest + 16] = UINT64_MAX;
        if (dest == 0) e->float_result = 4; /* A bit copy alone does not establish a return type. */
        return true;
    }
    if ((name == CDISASM_X86_NAME_MOVD || name == CDISASM_X86_NAME_MOVQ) && d->operand_count == 2) {
        unsigned bytes = name == CDISASM_X86_NAME_MOVD ? 4 : 8;
        int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
        if (dest < 0 && src < 0) return false;
        if (src >= 0) e->read[src + 16] = pc_mask(bytes);
        else if (d->opcode[1].size != bytes || !pc_signature_read(e, d->opcode + 1, d)) return false;
        if (dest >= 0) {
            e->write[dest + 16] = UINT64_MAX;
            if (dest == 0) e->float_result = 4;
            return true;
        }
        return d->opcode[0].size == bytes && pc_signature_write(e, d->opcode, d);
    }
    if ((name == CDISASM_X86_NAME_CVTDQ2PS || name == CDISASM_X86_NAME_CVTDQ2PD) && d->operand_count == 2 &&
        (d->opcode[1].size == 16 || (name == CDISASM_X86_NAME_CVTDQ2PD && d->opcode[1].size == 8))) {
        int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
        if (dest < 0) return false;
        if (src >= 0) e->read[src + 16] = UINT64_MAX;
        else if (d->opcode[1].type != CDISASM_OPERAND_MEMORY || !pc_signature_address(e, d->opcode + 1, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8))
            return false;
        e->write[dest + 16] = UINT64_MAX;
        e->vector_type[dest] = name == CDISASM_X86_NAME_CVTDQ2PD ? 2 : 1;
        if (dest == 0) e->float_result = e->vector_type[dest];
        return true;
    }
    switch (name) {
        case CDISASM_X86_NAME_MOVSS: read_bytes = write_bytes = 4; break;
        case CDISASM_X86_NAME_MOVSD: read_bytes = write_bytes = 8; break;
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
            read_bytes = write_bytes = 4;
            read_dest = true;
            break;
        case CDISASM_X86_NAME_ADDSD:
        case CDISASM_X86_NAME_SUBSD:
        case CDISASM_X86_NAME_MULSD:
        case CDISASM_X86_NAME_DIVSD:
            read_bytes = write_bytes = 8;
            read_dest = true;
            break;
        case CDISASM_X86_NAME_CVTSS2SD:
            read_bytes = 4;
            write_bytes = 8;
            break;
        case CDISASM_X86_NAME_CVTSD2SS:
            read_bytes = 8;
            write_bytes = 4;
            break;
        case CDISASM_X86_NAME_CVTSI2SS:
            write_bytes = 4;
            integer = true;
            break;
        case CDISASM_X86_NAME_CVTSI2SD:
            write_bytes = 8;
            integer = true;
            break;
        case CDISASM_X86_NAME_COMISS:
        case CDISASM_X86_NAME_UCOMISS:
            read_bytes = 4;
            compare = true;
            break;
        case CDISASM_X86_NAME_COMISD:
        case CDISASM_X86_NAME_UCOMISD:
            read_bytes = 8;
            compare = true;
            break;
        default: return false;
    }
    if (d->operand_count != 2) return false;
    int dest = pc_vector_reg(d->opcode);
    if (dest < 0) {
        if ((name != CDISASM_X86_NAME_MOVSS && name != CDISASM_X86_NAME_MOVSD) || d->opcode[0].type != CDISASM_OPERAND_MEMORY || d->opcode[0].size != write_bytes)
            return false;
        return pc_signature_float_read(e, d->opcode + 1, d, read_bytes) && pc_signature_address(e, d->opcode, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8);
    }
    if (integer) {
        if ((d->opcode[1].size != 4 && d->opcode[1].size != 8) || !pc_signature_read(e, d->opcode + 1, d)) return false;
    } else if (!pc_signature_float_read(e, d->opcode + 1, d, read_bytes)) return false;
    if (read_dest || compare) e->read[dest + 16] |= pc_mask(read_bytes);
    if (!compare) {
        e->write[dest + 16] = pc_mask(write_bytes);
        /* Scalar memory moves clear the remaining bits of the low qword. */
        if ((name == CDISASM_X86_NAME_MOVSS || name == CDISASM_X86_NAME_MOVSD) && d->opcode[1].type == CDISASM_OPERAND_MEMORY) e->write[dest + 16] = UINT64_MAX;
        e->vector_type[dest] = write_bytes == 4 ? 1 : 2;
        if (dest == 0) e->float_result = e->vector_type[dest];
    }
    return true;
}
static bool pc_signature_transfer(const cdisasm_instruction *d, pc_signature_effect *e)
{
    unsigned name = d->name_id;
    bool read_destination = true;
    memset(e, 0, sizeof(*e));
    int logic = pc_vector_logic_kind(name);
    if ((logic == 1 || logic == 4) && d->operand_count == 2 && pc_vector_reg(d->opcode) >= 0 && pc_vector_reg(d->opcode) == pc_vector_reg(d->opcode + 1)) {
        unsigned reg = (unsigned)pc_vector_reg(d->opcode) + 16;
        e->write[reg] = UINT64_MAX;
        if (reg == 16) e->float_result = 4; /* A raw zero idiom does not establish a return type. */
        return true;
    }
    if (logic && d->operand_count == 2 && d->opcode[0].size == 16 && d->opcode[1].size == 16) {
        int dest = pc_vector_reg(d->opcode), src = pc_vector_reg(d->opcode + 1);
        if (dest < 0) return false;
        if (src < 0 && (d->opcode[1].type != CDISASM_OPERAND_MEMORY || !pc_signature_address(e, d->opcode + 1, (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : 8)))
            return false;
        e->vector_logic_dest = (unsigned)dest + 1;
        e->vector_logic_src = src >= 0 ? (unsigned)src + 1 : 0;
        e->write[dest + 16] = UINT64_MAX;
        if (dest == 0) e->float_result = 4;
        return true;
    }
    if (pc_signature_float(d, e)) return true;
    memset(e, 0, sizeof(*e));
    if (name == CDISASM_X86_NAME_NOP || name == CDISASM_X86_NAME_ENDBR64) return true;
    if (name == CDISASM_X86_NAME_PUSH || name == CDISASM_X86_NAME_POP) {
        if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || d->opcode[0].size != 8) return false;
        int reg = pc_reg(d->opcode[0].reg);
        if (reg < 0 || reg == 4) return false;
        e->read[4] = e->write[4] = UINT64_MAX;
        if (name == CDISASM_X86_NAME_POP) e->kill[reg] = UINT64_MAX;
        /* Saving a callee-saved register is not evidence for an argument. Its
         * later use as data still needs validation by the source emitter. */
        else if (reg != 3 && reg != 5 && reg < 12) e->read[reg] = UINT64_MAX;
        return true;
    }
    if (name == CDISASM_X86_NAME_CBW || name == CDISASM_X86_NAME_CWDE || name == CDISASM_X86_NAME_CDQE || name == CDISASM_X86_NAME_CWD || name == CDISASM_X86_NAME_CDQ ||
        name == CDISASM_X86_NAME_CQO) {
        bool high = name == CDISASM_X86_NAME_CWD || name == CDISASM_X86_NAME_CDQ || name == CDISASM_X86_NAME_CQO;
        unsigned bytes = (name == CDISASM_X86_NAME_CBW || name == CDISASM_X86_NAME_CWD) ? 2 : (name == CDISASM_X86_NAME_CWDE || name == CDISASM_X86_NAME_CDQ) ? 4 : 8;
        e->read[0] = pc_mask(high ? bytes : bytes / 2);
        e->write[high ? 2 : 0] = bytes == 4 ? UINT64_MAX : pc_mask(bytes);
        if (!high && bytes >= 4) e->return_bytes = bytes;
        return true;
    }
    if ((name == CDISASM_X86_NAME_MUL || name == CDISASM_X86_NAME_IMUL) && d->operand_count == 1) {
        unsigned bytes = d->opcode[0].size;
        if ((bytes != 1 && bytes != 2 && bytes != 4 && bytes != 8) || !pc_signature_read(e, d->opcode, d)) return false;
        /* Both inputs are read before the implicit outputs are defined. Byte
         * multiplication writes AX; wider forms write DX:AX/EDX:EAX/RDX:RAX. */
        e->read[0] |= pc_mask(bytes);
        e->write[0] = bytes == 1 ? pc_mask(2) : bytes == 4 ? UINT64_MAX : pc_mask(bytes);
        if (bytes != 1) e->write[2] = bytes == 4 ? UINT64_MAX : pc_mask(bytes);
        if (bytes >= 4) e->return_bytes = bytes;
        return true;
    }
    if (name == CDISASM_X86_NAME_LEAVE) {
        if (d->operand_count) return false;
        e->read[5] = e->write[4] = e->kill[5] = UINT64_MAX;
        return true;
    }
    if (name == CDISASM_X86_NAME_LEA) {
        if (d->operand_count != 2 || d->opcode[1].type != CDISASM_OPERAND_MEMORY || (d->opcode[0].size != 4 && d->opcode[0].size != 8)) return false;
        unsigned bytes = (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) ? 4 : d->opcode[0].size;
        return pc_signature_address(e, d->opcode + 1, bytes) && pc_signature_write(e, d->opcode, d);
    }
    if (name == CDISASM_X86_NAME_MOV || name == CDISASM_X86_NAME_MOVABS || name == CDISASM_X86_NAME_MOVZX || name == CDISASM_X86_NAME_MOVSX ||
        name == CDISASM_X86_NAME_MOVSXD) {
        return d->operand_count == 2 && pc_signature_read(e, d->opcode + 1, d) && pc_signature_write(e, d->opcode, d);
    }
    if (name == CDISASM_X86_NAME_CMP || name == CDISASM_X86_NAME_TEST)
        return d->operand_count == 2 && pc_signature_read(e, d->opcode, d) && pc_signature_read(e, d->opcode + 1, d);
    if (name >= CDISASM_X86_NAME_SETA && name <= CDISASM_X86_NAME_SETS) return d->operand_count == 1 && pc_signature_write(e, d->opcode, d);
    if (name >= CDISASM_X86_NAME_CMOVA && name <= CDISASM_X86_NAME_CMOVS)
        return d->operand_count == 2 && pc_signature_read(e, d->opcode, d) && pc_signature_read(e, d->opcode + 1, d) && pc_signature_write(e, d->opcode, d);
    if (name == CDISASM_X86_NAME_INC || name == CDISASM_X86_NAME_DEC || name == CDISASM_X86_NAME_NEG || name == CDISASM_X86_NAME_NOT)
        return d->operand_count == 1 && pc_signature_read(e, d->opcode, d) && pc_signature_write(e, d->opcode, d);
    switch (name) {
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
        case CDISASM_X86_NAME_AND:
        case CDISASM_X86_NAME_OR:
        case CDISASM_X86_NAME_XOR:
        case CDISASM_X86_NAME_ADC:
        case CDISASM_X86_NAME_SBB:
        case CDISASM_X86_NAME_SHL:
        case CDISASM_X86_NAME_SHR:
        case CDISASM_X86_NAME_SAR:
        case CDISASM_X86_NAME_ROL:
        case CDISASM_X86_NAME_ROR:
            if (d->operand_count != 2) return false;
            break;
        case CDISASM_X86_NAME_IMUL:
            if (d->operand_count != 2 && d->operand_count != 3) return false;
            read_destination = d->operand_count == 2;
            break;
        case CDISASM_X86_NAME_SHLD:
        case CDISASM_X86_NAME_SHRD:
            if (d->operand_count != 3) return false;
            break;
        default: return false;
    }
    /* These zero idioms do not depend on the incoming register value. */
    if ((name == CDISASM_X86_NAME_XOR || name == CDISASM_X86_NAME_SUB) && d->opcode[0].type == CDISASM_OPERAND_REGISTER &&
        d->opcode[1].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == d->opcode[1].reg)
        return pc_signature_write(e, d->opcode, d);
    if (read_destination && !pc_signature_read(e, d->opcode, d)) return false;
    for (unsigned i = 1; i < d->operand_count; i++)
        if (!pc_signature_read(e, d->opcode + i, d)) return false;
    return pc_signature_write(e, d->opcode, d);
}
/* Calls consume only their declared inputs. A killed argument register is not
 * a new live-in: the graph separately tracks values destroyed on any path. */
static bool pc_signature_call(const xxdecompiler_pseudoc_callee *callee, pc_signature_effect *e)
{
    if (!callee || callee->parameter_count > 16 || (callee->parameter_count && !callee->parameters) || (callee->clobbered_registers & ~UINT32_C(0xffef)) ||
        (!pc_type_bits(callee->return_type) && !pc_float_bits(callee->return_type)) || (callee->does_not_return && callee->return_type != XXDECOMPILER_TYPE_VOID))
        return false;
    uint32_t used = 0;
    for (size_t i = 0; i < callee->parameter_count; i++) {
        const xxdecompiler_pseudoc_parameter *p = callee->parameters + i;
        unsigned reg = (unsigned)p->reg, bits = pc_type_bits(p->type);
        unsigned fp_bits = pc_float_bits(p->type);
        if (reg >= 32 || reg == 4 || (used & (UINT32_C(1) << reg)) || p->pointee_type || p->stack_offset) return false;
        if (fp_bits) {
            if (reg < 16 || p->buffer_size || p->buffer_access) return false;
            bits = fp_bits;
        } else if (reg >= 16 || !bits) return false;
        used |= UINT32_C(1) << reg;
        e->read[reg] = pc_mask(bits / 8);
    }
    for (unsigned reg = 0; reg < 16; reg++)
        if (callee->clobbered_registers & (1u << reg)) e->kill[reg] = UINT64_MAX;
    for (unsigned reg = 16; reg < 32; reg++) e->kill[reg] = UINT64_MAX;
    e->float_result = 4;
    unsigned fp_bits = pc_float_bits(callee->return_type);
    if (fp_bits) {
        e->write[16] = pc_mask(fp_bits / 8);
        e->float_result = fp_bits == 32 ? 1 : 2;
        e->vector_type[0] = (unsigned char)e->float_result;
    } else if (callee->return_type != XXDECOMPILER_TYPE_VOID) {
        unsigned bytes = pc_type_bits(callee->return_type) / 8;
        e->kill[0] = UINT64_MAX;
        e->write[0] = pc_mask(bytes);
        e->return_bytes = bytes == 4 ? 4 : 8;
    }
    return true;
}
typedef struct pc_signature_node {
    pc_signature_effect effect;
    uint64_t defined[32], destroyed[32], vector_live[16];
    size_t successors[2], offset;
    unsigned successor_count, float_result;
    uint16_t return_dependencies; /* Must derive from the current XMM0 candidate. */
    unsigned char vector_type[16];
    bool is_return, is_tail, narrow, queued, void_call, void_result;
    xxdecompiler_type_kind tail_type;
} pc_signature_node;
static void pc_signature_failure_edge(xxdecompiler_diagnostic_detail *detail, const xxdecompiler_pseudoc_function *f, const pc_signature_node *nodes, size_t count,
                                      size_t target)
{
    for (size_t i = 0; i < count && !detail->has_cfg_edge; i++)
        for (unsigned edge = 0; edge < nodes[i].successor_count; edge++)
            if (nodes[i].successors[edge] == target) {
                pc_detail_edge(detail, f->address + nodes[i].offset, f->address + target);
                break;
            }
}

/* Reachability first, then a monotone must-definition fixed point. An unknown
 * input is never made defined just because one predecessor writes it. */
static bool pc_signature_graph(const xxdecompiler_pseudoc_function *f, const xxdecompiler_options *o, uint32_t candidates, uint64_t incoming[32], unsigned *return_bytes,
                               bool *linear, xxdecompiler_result *r)
{
    size_t limit = o && o->max_instructions ? o->max_instructions : 100000;
    size_t maximum = f->code_size < limit ? f->code_size : limit;
    size_t block_limit = o && o->max_blocks ? o->max_blocks : 4096, blocks = 1;
    pc_signature_node *nodes = (pc_signature_node *)calloc(maximum, sizeof(*nodes));
    uint32_t *boundary = (uint32_t *)calloc(f->code_size, sizeof(*boundary));
    size_t *pending = (size_t *)malloc(maximum * sizeof(*pending));
    size_t count = 0, pending_count = 0, off = 0;
    xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
    const char *reason = "unsupported instruction or call";
    memset(&r->detail, 0, sizeof(r->detail));
    pc_detail_stage(&r->detail, "signature-recovery", "instruction-dataflow-control-flow-or-resource-limit");
    cdisasm_x86_decode_flags flags;
    bool success = false;
    *linear = true;
    *return_bytes = 0;
    if (!nodes || !boundary || !pending) {
        status = XXDECOMPILER_OUT_OF_MEMORY;
        reason = "graph allocation failed";
        goto done;
    }
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK) {
        reason = "decoder capabilities unavailable";
        goto done;
    }
    for (;;) {
        while (off < f->code_size) {
            if (boundary[off] == UINT32_MAX) {
                status = XXDECOMPILER_INVALID_IMAGE;
                reason = "branch into instruction interior";
                pc_signature_failure_edge(&r->detail, f, nodes, count, off);
                goto done;
            }
            if (boundary[off]) break;
            if (count >= maximum) {
                status = XXDECOMPILER_LIMIT_REACHED;
                reason = "instruction limit";
                goto done;
            }
            size_t available = f->code_size - off;
            if (available > 15) available = 15;
            if (f->code_valid)
                for (size_t i = 0; i < available; i++)
                    if (!f->code_valid[off + i]) {
                        available = i;
                        break;
                    }
            cdisasm_instruction d;
            uint32_t length = xdc_x86_decode64(f->code + off, available, f->address + off, &flags, &d);
            if (!length || d.last_error_id || length != d.opcode_size || length > available) {
                status = XXDECOMPILER_INVALID_IMAGE;
                reason = "invalid or unmapped instruction";
                goto done;
            }
            for (size_t i = 1; i < length; i++)
                if (boundary[off + i]) {
                    pc_signature_failure_edge(&r->detail, f, nodes, count, off);
                    status = XXDECOMPILER_INVALID_IMAGE;
                    reason = "overlapping instructions";
                    goto done;
                }
            pc_signature_node *node = nodes + count;
            node->offset = off;
            boundary[off] = (uint32_t)++count;
            for (size_t i = 1; i < length; i++) boundary[off + i] = UINT32_MAX;
            if (pc_plain_return(&d)) {
                if (d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) {
                    reason = "unsupported return convention";
                    goto done;
                }
                node->is_return = true;
                break;
            }
            if (d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE &&
                (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) && (d.opcode[0].imm < f->address || d.opcode[0].imm - f->address >= f->code_size)) {
                const xxdecompiler_pseudoc_callee *callee = pc_call_binding(f, &d);
                if (!pc_signature_call(callee, &node->effect)) {
                    if (!callee) pc_detail_contract(&r->detail, "callee prototype and memory effects", "missing-prototype");
                    goto done;
                }
                *linear = false;
                node->is_tail = true;
                node->is_return = !callee->does_not_return;
                node->tail_type = callee->return_type;
                break;
            }
            if (d.name_id == CDISASM_X86_NAME_CALL) {
                const xxdecompiler_pseudoc_callee *callee = pc_call_binding(f, &d);
                if (!pc_signature_call(callee, &node->effect)) {
                    if (!callee) pc_detail_contract(&r->detail, "callee prototype and memory effects", "missing-prototype");
                    goto done;
                }
                *linear = false;
                node->void_call = callee->return_type == XXDECOMPILER_TYPE_VOID;
                if (callee->does_not_return) break;
            } else if (d.opcode_groups & CDISASM_GROUP_JUMP) {
                if ((d.name_id != CDISASM_X86_NAME_JMP && pc_condition_index(d.name_id) < 0) || d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE ||
                    !(d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) || d.opcode[0].imm < f->address || d.opcode[0].imm - f->address >= f->code_size) {
                    reason = "indirect or external branch";
                    pc_detail_stage(&r->detail, "signature-recovery", "cfg-structuring");
                    if (d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE))
                        pc_detail_edge(&r->detail, d.address, d.opcode[0].imm);
                    goto done;
                }
                *linear = false;
                blocks += d.name_id == CDISASM_X86_NAME_JMP ? 1 : 2;
                if (blocks > block_limit) {
                    status = XXDECOMPILER_LIMIT_REACHED;
                    reason = "block limit";
                    goto done;
                }
                size_t target = (size_t)(d.opcode[0].imm - f->address);
                node->successors[node->successor_count++] = target;
                if (pending_count >= maximum) {
                    status = XXDECOMPILER_LIMIT_REACHED;
                    reason = "pending block limit";
                    goto done;
                }
                pending[pending_count++] = target;
                if (d.name_id == CDISASM_X86_NAME_JMP) break;
            } else if (!pc_signature_transfer(&d, &node->effect)) {
                pc_detail_stage(&r->detail, "signature-recovery", "unsupported-semantics");
                goto done;
            }
            node->successors[node->successor_count++] = off + length;
            off += length;
            if (off == f->code_size) {
                pc_detail_edge(&r->detail, d.address, f->address + off);
                status = XXDECOMPILER_INVALID_IMAGE;
                reason = "missing fallthrough";
                goto done;
            }
        }
        if (!pending_count) break;
        off = pending[--pending_count];
    }
    for (size_t i = 0; i < count; i++) {
        pc_signature_node *node = nodes + i;
        node->narrow = true;
        node->return_dependencies = UINT16_MAX;
        node->void_result = true;
        for (unsigned reg = 0; reg < 32; reg++) node->defined[reg] = UINT64_MAX;
        for (unsigned edge = 0; edge < node->successor_count; edge++) {
            size_t target = node->successors[edge];
            if (target >= f->code_size || !boundary[target] || boundary[target] == UINT32_MAX) {
                pc_detail_edge(&r->detail, f->address + node->offset, f->address + target);
                off = node->offset;
                status = XXDECOMPILER_INVALID_IMAGE;
                reason = "invalid successor boundary";
                goto done;
            }
            node->successors[edge] = boundary[target] - 1;
        }
    }
    /* Backward scalar-bit demand through full XMM register copies. Transporting
     * unknown lanes is legal; only later reads determine argument precision.
     * The source emitter still validates all 128-bit lane requirements. */
    bool has_copy = false;
    for (size_t i = 0; i < count; i++)
        if (nodes[i].effect.vector_copy_src || nodes[i].effect.vector_logic_dest) has_copy = true;
    if (has_copy) {
        bool changed = true;
        unsigned rounds = 0;
        while (changed) {
            if (++rounds > 64) {
                status = XXDECOMPILER_LIMIT_REACHED;
                reason = "vector demand iteration limit";
                goto done;
            }
            changed = false;
            for (size_t i = count; i--;) {
                pc_signature_node *node = nodes + i;
                uint64_t after[16] = {0};
                for (unsigned edge = 0; edge < node->successor_count; edge++)
                    for (unsigned reg = 0; reg < 16; reg++) after[reg] |= nodes[node->successors[edge]].vector_live[reg];
                for (unsigned reg = 0; reg < 16; reg++) {
                    uint64_t before = node->effect.read[reg + 16] | (after[reg] & ~(node->effect.write[reg + 16] | node->effect.kill[reg + 16]));
                    if (node->effect.vector_copy_src == reg + 1) before |= after[node->effect.vector_copy_dest - 1];
                    if (node->effect.vector_logic_dest && (node->effect.vector_logic_src == reg + 1 || node->effect.vector_logic_dest == reg + 1))
                        before |= after[node->effect.vector_logic_dest - 1];
                    uint64_t combined = node->vector_live[reg] | before;
                    if (combined != node->vector_live[reg]) {
                        node->vector_live[reg] = combined;
                        changed = true;
                    }
                }
            }
        }
        for (size_t i = 0; i < count; i++) {
            pc_signature_node *node = nodes + i;
            unsigned dest = node->effect.vector_copy_dest ? node->effect.vector_copy_dest : node->effect.vector_logic_dest;
            if (!dest) continue;
            uint64_t needed = 0;
            for (unsigned edge = 0; edge < node->successor_count; edge++) needed |= nodes[node->successors[edge]].vector_live[dest - 1];
            if (node->effect.vector_copy_src) node->effect.read[node->effect.vector_copy_src + 15] |= needed;
            if (node->effect.vector_logic_dest) {
                node->effect.read[dest + 15] |= needed;
                if (node->effect.vector_logic_src) node->effect.read[node->effect.vector_logic_src + 15] |= needed;
            }
        }
    }
    memset(nodes[0].defined, 0, sizeof(nodes[0].defined));
    nodes[0].defined[4] = UINT64_MAX;
    nodes[0].narrow = false;
    nodes[0].void_result = false;
    nodes[0].float_result = 4;
    nodes[0].return_dependencies = 0;
    memset(nodes[0].vector_type, 4, sizeof(nodes[0].vector_type));
    /* Reuse the discovery stack as a bounded ring worklist. */
    size_t head = 0, tail = count == 1 ? 0 : 1, queued = 1, steps = 0;
    pending[0] = 0;
    nodes[0].queued = true;
    while (queued) {
        size_t index = pending[head];
        head = (head + 1) % count;
        queued--;
        pc_signature_node *node = nodes + index;
        node->queued = false;
        if (++steps > limit * 64) {
            off = node->offset;
            status = XXDECOMPILER_LIMIT_REACHED;
            reason = "data-flow iteration limit";
            goto done;
        }
        uint64_t defined[32], destroyed[32];
        for (unsigned reg = 0; reg < 32; reg++) {
            defined[reg] = (node->defined[reg] & ~node->effect.kill[reg]) | node->effect.write[reg];
            destroyed[reg] = (node->destroyed[reg] | node->effect.kill[reg]) & ~node->effect.write[reg];
        }
        unsigned char vector_type[16];
        for (unsigned reg = 0; reg < 16; reg++) {
            vector_type[reg] = node->effect.vector_type[reg]                                   ? node->effect.vector_type[reg]
                               : (node->effect.write[reg + 16] || node->effect.kill[reg + 16]) ? 4
                                                                                               : node->vector_type[reg];
        }
        if (node->effect.vector_copy_src) vector_type[node->effect.vector_copy_dest - 1] = node->vector_type[node->effect.vector_copy_src - 1];
        unsigned float_result = node->effect.float_result ? node->effect.float_result : node->float_result;
        if (node->effect.vector_copy_dest == 1) float_result = vector_type[0];
        uint16_t dependencies = node->return_dependencies;
        bool reads_candidate = false;
        for (unsigned reg = 0; reg < 16; reg++)
            if (node->effect.read[reg + 16] && (node->return_dependencies & (1u << reg))) reads_candidate = true;
        for (unsigned reg = 0; reg < 16; reg++) {
            if (node->effect.write[reg + 16] || node->effect.kill[reg + 16]) {
                dependencies &= (uint16_t)~(1u << reg);
                if (node->effect.vector_type[reg] && reads_candidate) dependencies |= (uint16_t)(1u << reg);
            }
        }
        if (node->effect.vector_copy_src) {
            unsigned dest = node->effect.vector_copy_dest - 1, src = node->effect.vector_copy_src - 1;
            dependencies &= (uint16_t)~(1u << dest);
            if (node->return_dependencies & (1u << src)) dependencies |= (uint16_t)(1u << dest);
        }
        /* A new XMM0 value invalidates relations to its previous value. */
        if (node->effect.write[16] || node->effect.kill[16]) dependencies = node->effect.write[16] ? 1 : 0;
        if (node->effect.integer_conversion_src && (node->return_dependencies & (1u << (node->effect.integer_conversion_src - 1)))) float_result = 4;
        bool narrow = node->effect.return_bytes ? node->effect.return_bytes == 4 : node->narrow;
        bool void_result = node->void_result;
        if (node->void_call && node->effect.kill[0] == UINT64_MAX && node->effect.kill[16] == UINT64_MAX && !node->effect.write[0] && !node->effect.write[16])
            void_result = true;
        else if (node->effect.write[0] || node->effect.write[16] || node->effect.kill[0] || node->effect.kill[16]) void_result = false;
        for (unsigned edge = 0; edge < node->successor_count; edge++) {
            size_t successor = node->successors[edge];
            pc_signature_node *next = nodes + successor;
            bool changed = false;
            for (unsigned reg = 0; reg < 32; reg++) {
                uint64_t common = next->defined[reg] & defined[reg];
                if (common != next->defined[reg]) {
                    next->defined[reg] = common;
                    changed = true;
                }
                uint64_t lost = next->destroyed[reg] | destroyed[reg];
                if (lost != next->destroyed[reg]) {
                    next->destroyed[reg] = lost;
                    changed = true;
                }
            }
            for (unsigned reg = 0; reg < 16; reg++) {
                unsigned char merged = next->vector_type[reg] | vector_type[reg];
                if (merged != next->vector_type[reg]) {
                    next->vector_type[reg] = merged;
                    changed = true;
                }
            }
            uint16_t common_dependencies = next->return_dependencies & dependencies;
            if (common_dependencies != next->return_dependencies) {
                next->return_dependencies = common_dependencies;
                changed = true;
            }
            unsigned combined = next->float_result | float_result;
            if (combined != next->float_result) {
                next->float_result = combined;
                changed = true;
            }
            if (next->narrow && !narrow) {
                next->narrow = false;
                changed = true;
            }
            if (next->void_result && !void_result) {
                next->void_result = false;
                changed = true;
            }
            if (changed && !next->queued) {
                pending[tail] = successor;
                tail = (tail + 1) % count;
                queued++;
                next->queued = true;
            }
        }
    }
    bool void_only = o && o->pseudoc_infer_void, saw_return = false;
    for (size_t i = 0; i < count; i++) {
        const pc_signature_effect *effect = &nodes[i].effect;
        /* An explicitly void call may destroy return-register contents without
         * producing a candidate result. Reads after that kill still fail below. */
        if (effect->write[0] || effect->write[16] || nodes[i].is_tail || (!nodes[i].void_call && (effect->kill[0] || effect->kill[16]))) void_only = false;
    }
    bool all_void_calls = o && o->pseudoc_infer_void;
    for (size_t i = 0; i < count; i++)
        if (nodes[i].is_return && (nodes[i].is_tail || !nodes[i].void_result)) all_void_calls = false;
    void_only = void_only || all_void_calls;
    for (size_t i = 0; i < count; i++) {
        const pc_signature_node *node = nodes + i;
        off = node->offset;
        for (unsigned reg = 0; reg < 32; reg++) {
            uint64_t missing = node->effect.read[reg] & ~node->defined[reg];
            if (missing & node->destroyed[reg]) {
                reason = "read of a destroyed register value";
                pc_detail_input(&r->detail, reg, node->effect.read[reg], node->defined[reg]);
                goto done;
            }
            if (missing && !(candidates & (1u << reg))) {
                reason = "non-argument register live-in";
                pc_detail_input(&r->detail, reg, node->effect.read[reg], node->defined[reg]);
                goto done;
            }
            incoming[reg] |= missing;
        }
        if (node->is_return) {
            saw_return = true;
            if (void_only) continue;
            unsigned width;
            if (node->is_tail) {
                unsigned bits = pc_float_bits(node->tail_type);
                if (bits) width = 16 + bits / 8;
                else {
                    bits = pc_type_bits(node->tail_type);
                    if (node->tail_type == XXDECOMPILER_TYPE_VOID || (bits != 32 && bits != 64)) {
                        reason = "unsupported tail-call result type";
                        goto done;
                    }
                    width = bits / 8;
                }
            } else {
                width = node->narrow ? 4 : 8;
                bool integer = (node->defined[0] & pc_mask(width)) == pc_mask(width);
                unsigned fp_width = node->float_result == 1 ? 4 : node->float_result == 2 ? 8 : 0;
                bool floating = fp_width && (node->defined[16] & pc_mask(fp_width)) == pc_mask(fp_width);
                if (integer && (node->float_result & 3)) {
                    reason = "ambiguous integer and floating-point return registers";
                    goto done;
                }
                if (!integer && !floating) {
                    reason = "requires a defined unambiguous scalar result on every return path";
                    goto done;
                }
                if (floating) width = 16 + fp_width;
            }
            if (*return_bytes && ((*return_bytes > 16) != (width > 16) || (width > 16 && *return_bytes != width))) {
                reason = "conflicting return representations";
                goto done;
            }
            if (width > *return_bytes) *return_bytes = width;
        }
    }
    if (!saw_return) {
        reason = "no reachable return";
        goto done;
    }
    success = true;
done:
    free(nodes);
    free(boundary);
    free(pending);
    if (!success) {
        xdc_fail(r, status, (uint32_t)off, "signature inference: %s", reason);
        if (status == XXDECOMPILER_INVALID_IMAGE) pc_detail_stage(&r->detail, "cfg-analysis", r->detail.has_cfg_edge ? "cfg-structuring" : "decode");
        if (status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_OUT_OF_MEMORY) pc_detail_stage(&r->detail, "signature-recovery", "resource-limit");
        pc_detail_at(&r->detail, f, r->detail.has_cfg_edge ? (size_t)(r->detail.cfg_source - f->address) : off);
    }
    return success;
}

/* Narrow Windows leaf ABI recovery: contiguous stack slots directly consumed by
 * signed scalar conversions, with no stack adjustment, escape, store, or alias. */
static void pc_signature_windows_conversion_stack(const xxdecompiler_pseudoc_function *f, xxdecompiler_pseudoc_signature *signature, const char *const *names)
{
    unsigned bytes[12] = {0}, highest = 0;
    uint32_t first_four = 0;
    for (size_t i = 0; i < signature->parameter_count; i++) {
        unsigned reg = (unsigned)signature->parameters[i].reg;
        if (reg == 1 || reg == 16) first_four |= 1;
        if (reg == 2 || reg == 17) first_four |= 2;
        if (reg == 8 || reg == 18) first_four |= 4;
        if (reg == 9 || reg == 19) first_four |= 8;
    }
    if (first_four != 15 || signature->parameter_count != 4) return;
    cdisasm_x86_decode_flags flags;
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &flags) != CDISASM_STATUS_OK) return;
    for (size_t off = 0; off < f->code_size;) {
        cdisasm_instruction d;
        pc_signature_effect effect;
        uint32_t length = xdc_x86_decode64(f->code + off, f->code_size - off, f->address + off, &flags, &d);
        if (!length || d.last_error_id) return;
        if (pc_plain_return(&d)) break;
        if (!pc_signature_transfer(&d, &effect) || effect.write[4] || effect.kill[4]) return;
        if (effect.read[4]) {
            if ((d.name_id != CDISASM_X86_NAME_CVTSI2SS && d.name_id != CDISASM_X86_NAME_CVTSI2SD) || d.operand_count != 2) return;
            const cdisasm_opcode *p = d.opcode + 1;
            if (p->type != CDISASM_OPERAND_MEMORY || p->base_reg != CDISASM_X86_REG_RSP || p->index_reg || p->segment_reg ||
                (d.opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) || (p->size != 4 && p->size != 8) || p->imm < 40 || p->imm > 128 || (p->imm - 40) % 8)
                return;
            unsigned slot = (unsigned)(p->imm - 40) / 8;
            if (bytes[slot] && bytes[slot] != p->size) return;
            bytes[slot] = p->size;
            if (slot + 1 > highest) highest = slot + 1;
        }
        off += length;
    }
    for (unsigned slot = 0; slot < highest; slot++)
        if (!bytes[slot]) return;
    for (unsigned slot = 0; slot < highest; slot++) {
        xxdecompiler_pseudoc_parameter *p = signature->parameters + signature->parameter_count++;
        p->reg = XXDECOMPILER_PC_STACK;
        p->name = names[slot + 4];
        p->stack_offset = 40 + slot * 8;
        p->type = bytes[slot] == 4 ? XXDECOMPILER_TYPE_I4 : XXDECOMPILER_TYPE_I8;
    }
}

#endif

xxdecompiler_status xxdecompiler_infer_pseudoc_signature(const xxdecompiler_pseudoc_function *f, xxdecompiler_pseudoc_abi abi, const xxdecompiler_options *o,
                                                         xxdecompiler_pseudoc_signature *signature, xxdecompiler_result *r)
{
    if (signature) memset(signature, 0, sizeof(*signature));
    if (!r) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(r, 0, sizeof(*r));
    pc_detail_stage(&r->detail, "validation", "metadata");
    if (!signature || !f || !f->code || !f->code_size || f->parameter_count || f->callee_count > 64 || (f->callee_count && !f->callees) ||
        (abi != XXDECOMPILER_PC_ABI_SYSV_X64 && abi != XXDECOMPILER_PC_ABI_WINDOWS_X64))
        return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid signature inference input or ABI");
    if (f->family != XXDECOMPILER_FAMILY_X86 || (f->mode && f->mode != 64)) {
        pc_detail_stage(&r->detail, "source-backend", "source-backend");
        return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "signature inference currently requires x86-64");
    }
    if (f->code_size > 16u * 1024u * 1024u || f->address > UINT64_MAX - f->code_size) {
        pc_detail_stage(&r->detail, "validation", "resource-limit");
        return xdc_fail(r, XXDECOMPILER_LIMIT_REACHED, 0, "signature inference input size/address limit");
    }
    if (o && (o->max_instructions > 1000000 || o->max_blocks > 65536 || o->max_output_bytes > 256u * 1024u * 1024u))
        return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
#if XXDECOMPILER_ENABLE_X86
    static const unsigned sysv[] = {7, 6, 2, 1, 8, 9, 16, 17, 18, 19, 20, 21, 22, 23}, windows[] = {1, 16, 2, 17, 8, 18, 9, 19};
    static const char *const names[] = {"param_1", "param_2",  "param_3",  "param_4",  "param_5",  "param_6",  "param_7",  "param_8",
                                        "param_9", "param_10", "param_11", "param_12", "param_13", "param_14", "param_15", "param_16"};
    const unsigned *registers = abi == XXDECOMPILER_PC_ABI_SYSV_X64 ? sysv : windows;
    size_t slots = abi == XXDECOMPILER_PC_ABI_SYSV_X64 ? 14 : 8;
    uint64_t incoming[32] = {0};
    uint32_t candidates = 0;
    unsigned return_bytes;
    bool linear;
    for (size_t i = 0; i < slots; i++) candidates |= 1u << registers[i];
    if (!pc_signature_graph(f, o, candidates, incoming, &return_bytes, &linear, r)) return r->status;
    if (abi == XXDECOMPILER_PC_ABI_WINDOWS_X64)
        for (size_t i = 0; i < slots; i += 2)
            if (incoming[registers[i]] && incoming[registers[i + 1]])
                return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "signature inference: conflicting Windows argument slot");
    xxdecompiler_pseudoc_signature inferred = {0};
    for (size_t i = 0; i < slots; i++)
        if (incoming[registers[i]]) {
            xxdecompiler_pseudoc_parameter *p = inferred.parameters + inferred.parameter_count++;
            p->reg = (xxdecompiler_pseudoc_register)registers[i];
            p->name = names[abi == XXDECOMPILER_PC_ABI_WINDOWS_X64 ? i / 2 : i];
            p->type = registers[i] >= 16 ? ((incoming[registers[i]] >> 32) ? XXDECOMPILER_TYPE_F8 : XXDECOMPILER_TYPE_F4)
                                         : ((incoming[registers[i]] >> 32) ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4);
        }
    if (linear && abi == XXDECOMPILER_PC_ABI_WINDOWS_X64) pc_signature_windows_conversion_stack(f, &inferred, names);
    inferred.return_type = !return_bytes       ? XXDECOMPILER_TYPE_VOID
                           : return_bytes > 16 ? (return_bytes == 20 ? XXDECOMPILER_TYPE_F4 : XXDECOMPILER_TYPE_F8)
                                               : (return_bytes == 8 ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4);
    /* Signedness refinement currently requires one straight-line result. */
    bool scalar_integer_only = true;
    for (unsigned reg = 16; reg < 32; reg++)
        if (incoming[reg]) scalar_integer_only = false;
    if (linear && scalar_integer_only && return_bytes && return_bytes <= 8) {
        xxdecompiler_pseudoc_function probe = *f;
        xxdecompiler_result analysis = {0};
        pc_signature_feedback feedback = {0};
        probe.parameters = inferred.parameters;
        probe.parameter_count = inferred.parameter_count;
        probe.return_type = inferred.return_type;
        probe.returns_value = true;
        if (pc_decompile_impl(&probe, o, &analysis, &feedback) == XXDECOMPILER_OK && feedback.matched) {
            xxdecompiler_type_kind type = feedback.bits == 64 ? (feedback.is_signed ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_U8)
                                                              : (feedback.is_signed ? XXDECOMPILER_TYPE_I4 : XXDECOMPILER_TYPE_U4);
            inferred.parameters[feedback.parameter].type = type;
            inferred.return_type = type;
        }
        xxdecompiler_result_free(&analysis);
    }
    memset(&r->detail, 0, sizeof(r->detail));
    *signature = inferred;
    return r->status = XXDECOMPILER_OK;
#else
    (void)o;
    pc_detail_stage(&r->detail, "source-backend", "source-backend");
    return xdc_fail(r, XXDECOMPILER_UNSUPPORTED, 0, "x86 backend disabled");
#endif
}
