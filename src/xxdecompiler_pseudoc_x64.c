/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_x86_decode.h"
#include <xxdecompiler/xxdecompiler_dos_fp.h>
#include "xxdecompiler_pseudoc_x86_win16.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include "xxdecompiler_pseudoc_x86_handler.h"
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_call_arguments.h"
#include "xxdecompiler_pseudoc_x64_machine.h"
#include "xxdecompiler_pseudoc_x64_calls.h"
#include "xxdecompiler_pseudoc_readonly.h"
#include "xxdecompiler_pseudoc_returns.h"
#include "xxdecompiler_pseudoc_jumptable.h"
#include "xxdecompiler_pseudoc_intrinsic.h"
#include "xxdecompiler_internal.h"
#include <cdisasm/cdisasm_x86.h>
#include <cdisasm/cdisasm_format.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct x64_site {
    uint64_t address, target;
    xdc_ir_id value;
    bool resolved;
} x64_site;
typedef struct x64_jump_site {
    uint64_t address, load_address, default_address;
    xdc_ir_id value, selector, sp;
    bool data; /* Real mode: the table is in the data segment. */
    bool sparse16; /* A complete Borland search loop, including its default edge. */
    cdisasm_opcode key16;
    bool loads16; /* The loop reads the table into AX. */
    uint64_t dispatch16; /* Address of the actual indirect jump for callee analysis. */
    xdc_ir_origin selector_origin;
    xdc_ir_op selector_op;
    uint64_t selector_immediate, selector_block;
    unsigned selector_bits;
    xdc_jumptable_proof proof;
    uint32_t helpers[XDC_JUMPTABLE_MAX_CASES];
    bool resolved;
    bool closure_single; /* Partial-CFG closure step only; never output. */
} x64_jump_site;
typedef struct x64_divide_site {
    uint64_t address;
    xdc_ir_id low, high, divisor, quotient;
    unsigned bits;
} x64_divide_site;
/* A repeated string operation, whose element count is RCX at the instruction.
 * The count is not known while the instruction is first lowered, so the site
 * records the value to prove and the proven count is used on the re-lift. */
typedef struct x64_string_site {
    uint64_t address;
    xdc_ir_id count;
    unsigned bytes;
    uint64_t repeats;
    bool proven;
    uint32_t loop[2]; /* Test and body blocks of a count known only at run time (C modes). */
    bool structure_push; /* By-value copies need no expansion when their consumer is known. */
} x64_string_site;
/* BSF or BSR: whether its operand is proved not to be 0. */
typedef struct x64_scan_site {
    uint64_t address;
    xdc_ir_id source, old;
    bool nonzero;
    bool stale; /* The destination still held what the function was entered with in (R)AX, which is no argument. */
} x64_scan_site;
#define X64_STRING_ELEMENT_LIMIT 64u
#define X64_NO_PLACE INT32_MIN
typedef struct x64_lifter {
    const xdc_x64_input *input;
    xdc_ir_graph *graph;
    xxdecompiler_result *diagnostic;
    cdisasm_instruction *instructions;
    const cdisasm_instruction *instruction;
    uint32_t *map, *blocks, *covered;
    size_t instruction_count;
    unsigned char *false_branches;
    x64_site *sites;
    size_t site_count;
    x64_jump_site *jumps;
    size_t jump_count;
    uint32_t *destinations; /* One-based override index at each instruction offset, or zero. */
    xdc_ir_id *import_values; /* Register value per override, for proof against the import slot. */
    /* x86-32: the stack pointer at each RET (the first 64). */
    struct {
        uint64_t address;
        xdc_ir_id value;
    } returns[64];
    size_t return_count;
    x64_divide_site *divides;
    size_t divide_count;
    x64_string_site *strings;
    size_t string_count;
    x64_scan_site scans[32];
    size_t scan_count;
    bool lower_tables, lower_strings, writes_flag_word;
    xxdecompiler_pseudoc_readonly *table_regions;
    size_t table_count;
    uint8_t *table_data;
    uint32_t sequence;
    bool probe;
    bool ymm, wide_unsigned;
    bool machine; /* Complete architectural context; ordinary ABI path stays false. */
    /* Inlining: the decoded image may extend below the entry to cover spliced
     * callee bodies. original is the caller's own input. */
    const xdc_x64_input *original;
    size_t entry;
    unsigned char inline_kind[64]; /* 0 none, 1 cloned (EZ), 2 spliced once. */
    struct {
        uint64_t call, continuation;
        size_t callee;
        uint8_t owner;
    } spliced[64];
    size_t spliced_count;
    uint8_t *owner; /* Per offset: 0 the caller, k spliced[k-1]. */
    uint8_t enqueue_owner;
    uint64_t inlined, refused[64];
    size_t refused_count;
    uint64_t cookie_store;   /* The prologue's store of the stack cookie, once found. */
    uint64_t origin_address; /* Nonzero: origin of cloned instructions. */
    /* x87 register stack as SSA values (st0 first), carried only along a
     * single-predecessor straight line in build order; empty elsewhere. */
    xdc_ir_id x87[8];
    unsigned x87_depth;
    unsigned char *x87_carry; /* Per offset: the previous built instruction is the only predecessor. */
    size_t x87_previous;
    /* States waiting at branch targets, for a block all of whose predecessors
     * are built before it and leave the same values. */
    struct x87_waiting {
        size_t at;
        unsigned depth, seen;
        bool same;
        xdc_ir_id x87[8], cc[3];
    } *x87_waiting;
    size_t x87_waiting_count;
    uint64_t pair_first, pair_at; /* The second MOV of a double stored in two halves. */
    xdc_ir_id pair_value;
    uint64_t x87_chopped; /* The FISTP whose value __CHP has just truncated. */
    /* Joins where different values meet take them from slot variables. */
    unsigned char *x87_need;  /* Per offset: its predecessors write the slots. */
    int32_t *sp_places;       /* Per offset (x86-32): ESP there relative to the entry, or X64_NO_PLACE. */
    int32_t bp_place;         /* The same for EBP after the one MOV EBP, ESP. */
    signed char *x87_depths;  /* Per offset: the depth every path agrees on, or -1. */
    bool x87_joined, x87_again;
    unsigned x87_wide;        /* Bit i: slot i holds an 80-bit value somewhere, not always an exact double. */
    unsigned char *x87_preds;
    unsigned gpr;                  /* GPR, address and SP width: 64, 32 for x86-32, or 16 for real mode. */
    /* Real mode, carried along a straight line only (as the x87 stack is):
     * ES holds the data segment, and what the previous instruction did with a
     * segment register (1 pushed DS or SS, 2 copied one to seg_register,
     * 3 pushed CS). */
    bool es_data, code_read;
    xdc_ir_id es_value, ds_value; /* Explicit segment values, or NONE. */
    unsigned char seg_last, seg_previous, seg_register, data_regs; /* Bit i: register i still holds DS or SS. */
    /* Real mode, along a straight line as well: what the word at SP + 2i was
     * pushed as (0 not known, 1 DS or SS, 2 the value). Borland's SCOPY@
     * takes its two far pointers from there. */
    struct {
        unsigned char kind;
        xdc_ir_id value;
    } pushed[8];
    xdc_ir_id structure_source[8];
    unsigned structure_mask;
    uint64_t structure_call;
    unsigned pushed_structure; /* The words from SP to the end of what SPUSH@ left there, or 0. */
    /* Real mode: the frame of a far function of Windows, when the function begins with one. */
    xdc_x86_win16_frame win16;
    bool win16_known;
    uint32_t dirty_slots; /* Real mode: stack words at SP + 2i a callee may have written. */
    /* Real mode: the bytes last written to AL..BL and AH..BH on the straight
     * line that leads here, and the word each write left in the register. A
     * word built from two such bytes does not contain what it held before. */
    xdc_ir_id half[4][2], half_word[4];
    xdc_x64_node_storage *storage; /* Optional per-node register report. */
    size_t storage_capacity;
    /* x87 condition codes C0, C2, C3 of the last compare (1-bit values), or
     * NONE; carried like the register stack. */
    xdc_ir_id x87_cc[3];
    uint64_t x87_status; /* Address after an FNSTSW AX: what SAHF there loads is x87_cc. */
    /* x87 control word, along a straight line only: which locals and registers
     * hold the function's own word (1) or that word with the rounding set to
     * truncation (2), and whether the second one is loaded now. */
    struct x87_control {
        struct {
            unsigned base;
            uint32_t disp;
            unsigned char kind;
        } slot[4];
        unsigned char reg[8];
        bool truncating;
        bool storing; /* The store being lifted writes one of these words. */
    } control;
    uint32_t control_words[4]; /* Static truncation words to check for overlapping writes. */
    unsigned control_count;
    uint32_t call_pop; /* Bytes the last call lifted removes. */
} x64_lifter;
static xdc_ir_type integer(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_INTEGER, false, 0, false};
}
static xdc_ir_type memory_type(void)
{
    return (xdc_ir_type){0, XDC_IR_MEMORY, false, 0, false};
}
static xdc_ir_type float_type(unsigned bits)
{
    return (xdc_ir_type){bits, XDC_IR_FLOAT, false, 0, false};
}
static bool scalar(xdc_ir_type t, bool allow_void)
{
    return (t.kind == XDC_IR_INTEGER || t.kind == XDC_IR_POINTER) &&
           ((allow_void && !t.bits) || t.bits == 1 || t.bits == 8 || t.bits == 16 || t.bits == 32 || t.bits == 64) &&
           (t.kind != XDC_IR_POINTER || t.bits == 64 || t.bits == 32) &&
           (!t.pointee_bits || t.pointee_bits == 8 || t.pointee_bits == 16 || t.pointee_bits == 32 || t.pointee_bits == 64);
}
static bool return_type(xdc_ir_type t)
{
    return scalar(t, true) || (t.kind == XDC_IR_FLOAT && (t.bits == 32 || t.bits == 64) && !t.pointee_bits);
}
static bool parameter_storage(unsigned gpr, unsigned reg, xdc_ir_type type)
{
    if (type.kind == XDC_IR_POINTER && type.bits != gpr) return false;
    return type.kind == XDC_IR_FLOAT ? reg >= XDC_X64_XMM0 && reg < XDC_X64_FP_STATE && return_type(type)
                                     : reg < (gpr != 64 ? 8u : 16u) && reg != XDC_X64_SP && scalar(type, false) && type.bits <= gpr;
}
/* Static TLS in a linked Linux x86-64 program is addressed at a
 * negative displacement from FS. Clang also loads the thread pointer
 * itself at FS:0 and adds the displacement in a separate instruction. */
static bool linux_tls_access(const x64_lifter *l)
{
    if (!l->input->linux_tls || !l->instruction) return false;
    for (unsigned i = 0; i < l->instruction->operand_count; ++i) {
        const cdisasm_opcode *p = l->instruction->opcode + i;
        if (p->type == CDISASM_OPERAND_MEMORY && p->segment_reg == CDISASM_X86_REG_FS && !p->base_reg && !p->index_reg &&
            !(p->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) && (p->imm >> 63 || (!p->imm && p->size == 8 && (p->access & CDISASM_OPERAND_ACCESS_READ))))
            return true;
    }
    return false;
}
static bool error_at(x64_lifter *l, xxdecompiler_status status, const char *category, const char *message, uint64_t address)
{
    /* This lowering serves both widths, so a refusal names the one it was
     * reading: a reader told "x64" about 32-bit code looks for the wrong
     * instruction encoding. */
    const char *mode = l->gpr == 32 ? "x86-32" : l->gpr == 16 ? "x86-16" : "x64";
    if (l->diagnostic) {
        xxdecompiler_diagnostic_detail *d = &l->diagnostic->detail;
        snprintf(d->phase, sizeof(d->phase), "%s-lifting", mode);
        snprintf(d->category, sizeof(d->category), "%s", category);
        const bool in_body = address >= l->input->address && address - l->input->address < l->input->code_size;
        if (in_body) {
            d->has_instruction = true;
            d->instruction_address = address;
            if (l->instruction && l->instruction->address == address) {
                d->has_opcode = true;
                d->opcode_id = l->instruction->name_id;
                d->opcode[0] = 0;
#if USE_DISASM_FORMAT
                cdisasm_x86_format(l->instruction, 0, d->opcode, sizeof(d->opcode));
#endif
            }
        }
        /* A generic lifting refusal also appears in --all, where the
         * diagnostic detail is not printed. Identify the decoded operation
         * there too, including the particular operand form. */
        const uint32_t offset = (uint32_t)(address - l->input->address);
        if (l->gpr == 16 && l->input->dos_fp_emulator && in_body && status == XXDECOMPILER_UNSUPPORTED &&
            xxdecompiler_dos_fp_interrupt(l->input->code + offset, l->input->code_size - offset))
            xdc_fail(l->diagnostic, status, offset, "%s: floating-point emulator interrupt 0x%x: %s", mode, l->input->code[offset + 1],
                     message ? message : d->opcode[0] ? d->opcode : "unsupported instruction");
        else if (message) xdc_fail(l->diagnostic, status, offset, "%s: %s", mode, message);
        else if (linux_tls_access(l))
            xdc_fail(l->diagnostic, status, offset, "%s: thread-local storage is not supported%s%s", mode, d->opcode[0] ? " in " : "", d->opcode);
        else if (d->opcode[0]) xdc_fail(l->diagnostic, status, offset, "%s: unsupported instruction %s", mode, d->opcode);
        else xdc_fail(l->diagnostic, status, offset, "%s: unsupported instruction (opcode %u)", mode, (unsigned)d->opcode_id);
    }
    return false;
}
static xdc_ir_origin origin(x64_lifter *l, unsigned operand)
{
    return (xdc_ir_origin){l->origin_address ? l->origin_address : l->instruction ? l->instruction->address : l->original->address, l->sequence++, (uint16_t)operand};
}
static xdc_ir_id make(x64_lifter *l, xdc_ir_op op, unsigned bits, const xdc_ir_id *in, size_t count, uint64_t imm, unsigned operand)
{
    return xdc_ir_make(l->graph, op, integer(bits), in, count, imm, origin(l, operand));
}
static xdc_ir_id binary(x64_lifter *l, xdc_ir_op op, unsigned bits, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id in[] = {a, b};
    return make(l, op, bits, in, 2, 0, 0);
}
static xdc_ir_id resize(x64_lifter *l, xdc_ir_id value, unsigned from, unsigned to, bool sign)
{
    if (from == to) return value;
    return make(l, from > to ? XDC_IR_TRUNC : sign ? XDC_IR_SEXT : XDC_IR_ZEXT, to, &value, 1, 0, 0);
}
static xdc_ir_id bitcast(x64_lifter *l, xdc_ir_id value, xdc_ir_type type)
{
    return xdc_ir_make(l->graph, XDC_IR_BITCAST, type, &value, 1, 0, origin(l, 0));
}
static const cdisasm_instruction *instruction_before(const x64_lifter *, uint64_t);
static bool straight_line(const x64_lifter *, uint64_t, uint64_t);
static int xmm_storage(unsigned reg)
{
    return reg >= CDISASM_X86_REG_XMM0 && reg < CDISASM_X86_REG_XMM0 + 16 ? (int)(XDC_X64_XMM0 + reg - CDISASM_X86_REG_XMM0) : -1;
}
static xdc_ir_id read_xmm(x64_lifter *l, unsigned reg, unsigned bits)
{
    int index = xmm_storage(reg);
    if (index < 0) return XDC_IR_NONE;
    return resize(l, xdc_ir_read(l->graph, (unsigned)index), 64, bits, false);
}
static bool write_xmm_low(x64_lifter *l, unsigned reg, unsigned bits, xdc_ir_id value, bool clear_high)
{
    int index = xmm_storage(reg);
    if (index < 0 || value >= l->graph->node_count || l->graph->nodes[value].type.bits != bits) return false;
    if (l->graph->nodes[value].type.kind == XDC_IR_FLOAT) value = bitcast(l, value, integer(bits));
    if (bits < 64) {
        xdc_ir_id in[] = {clear_high ? xdc_ir_constant(l->graph, 64, 0) : xdc_ir_read(l->graph, (unsigned)index), value};
        value = make(l, XDC_IR_INSERT, 64, in, 2, 0, 0);
    }
    return xdc_ir_write(l->graph, (unsigned)index, value);
}
static bool write_xmm(x64_lifter *l, unsigned reg, unsigned bits, xdc_ir_id value, bool clear_high)
{
    if (!write_xmm_low(l, reg, bits, value, clear_high)) return false;
    int index = xmm_storage(reg);
    unsigned high = XDC_X64_XMM_HIGH0 + (unsigned)index - XDC_X64_XMM0;
    if (clear_high && !xdc_ir_write(l->graph, high, xdc_ir_constant(l->graph, 64, 0))) return false;
    if (!clear_high && !l->machine && !xdc_ir_write(l->graph, high, make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, high))) return false;
    return true;
}
static int storage(const x64_lifter *l, unsigned reg, unsigned *bits, unsigned *shift)
{
    *shift = 0;
    if (l->gpr != 64) {
        /* Neither mode has REX registers. In a 16-bit code segment, the
         * operand-size override still selects EAX..EDI. */
        if (reg >= CDISASM_X86_REG_EAX && reg < CDISASM_X86_REG_EAX + 8) {
            *bits = 32;
            return (int)(reg - CDISASM_X86_REG_EAX);
        }
        if (reg >= CDISASM_X86_REG_AX && reg < CDISASM_X86_REG_AX + 8) {
            *bits = 16;
            return (int)(reg - CDISASM_X86_REG_AX);
        }
        if (reg >= CDISASM_X86_REG_AL && reg <= CDISASM_X86_REG_BL) {
            *bits = 8;
            return (int)(reg - CDISASM_X86_REG_AL);
        }
        if (reg >= CDISASM_X86_REG_AH && reg <= CDISASM_X86_REG_BH) {
            *bits = 8;
            *shift = 8;
            return (int)(reg - CDISASM_X86_REG_AH);
        }
        return -1;
    }
    if (reg >= CDISASM_X86_REG_RAX && reg <= CDISASM_X86_REG_R15) {
        *bits = 64;
        return (int)(reg - CDISASM_X86_REG_RAX);
    }
    if (reg >= CDISASM_X86_REG_EAX && reg <= CDISASM_X86_REG_R15D) {
        *bits = 32;
        return (int)(reg - CDISASM_X86_REG_EAX);
    }
    if (reg >= CDISASM_X86_REG_AX && reg <= CDISASM_X86_REG_R15W) {
        *bits = 16;
        return (int)(reg - CDISASM_X86_REG_AX);
    }
    if (reg >= CDISASM_X86_REG_AL && reg <= CDISASM_X86_REG_BL) {
        *bits = 8;
        return (int)(reg - CDISASM_X86_REG_AL);
    }
    if (reg >= CDISASM_X86_REG_AH && reg <= CDISASM_X86_REG_BH) {
        *bits = 8;
        *shift = 8;
        return (int)(reg - CDISASM_X86_REG_AH);
    }
    if (reg >= CDISASM_X86_REG_SPL && reg <= CDISASM_X86_REG_R15B) {
        *bits = 8;
        return (int)(reg - CDISASM_X86_REG_SPL + 4);
    }
    return -1;
}
/* In 16-bit mode the eight unused R8..R15 slots hold bits 16..31 of
 * EAX..EDI. AX and AL writes naturally preserve those bits. The stack
 * pointer, frame addressing and argument registers remain 16-bit. */
static xdc_ir_id join_words16(x64_lifter *l, xdc_ir_id low, xdc_ir_id high)
{
    if (low == XDC_IR_NONE || high == XDC_IR_NONE) return XDC_IR_NONE;
    xdc_ir_id words[] = {resize(l, low, 16, 32, false), high};
    return make(l, XDC_IR_INSERT, 32, words, 2, 16, 0);
}
static xdc_ir_id read_register(x64_lifter *l, unsigned reg)
{
    unsigned bits = 0, shift;
    int index = storage(l, reg, &bits, &shift);
    if (index < 0) return XDC_IR_NONE;
    xdc_ir_id value = xdc_ir_read(l->graph, (unsigned)index);
    if (l->gpr == 16 && bits == 32) return join_words16(l, value, xdc_ir_read(l->graph, 8 + (unsigned)index));
    return shift ? make(l, XDC_IR_EXTRACT, bits, &value, 1, shift, 0) : resize(l, value, l->gpr, bits, false);
}
/* Records which register slice a value is, when a raw dump asked for it. */
static bool record_storage(x64_lifter *l, xdc_ir_id value, int index, unsigned bits, unsigned shift)
{
    if (!l->input->node_storage || value >= l->graph->node_count) return true;
    if (l->graph->nodes[value].type.bits != bits) return true;
    if (value >= l->storage_capacity) {
        size_t want = value + 64;
        xdc_x64_node_storage *grown = realloc(l->storage, want * sizeof(*grown));
        if (!grown) return false;
        memset(grown + l->storage_capacity, 0, (want - l->storage_capacity) * sizeof(*grown));
        l->storage = grown;
        l->storage_capacity = want;
    }
    if (!l->storage[value].valid) l->storage[value] = (xdc_x64_node_storage){(unsigned char)index, (unsigned char)shift, 1, (unsigned short)bits};
    return true;
}
static bool write_register(x64_lifter *l, unsigned reg, xdc_ir_id value)
{
    unsigned bits = 0, shift;
    int index = storage(l, reg, &bits, &shift);
    if (index < 0 || value >= l->graph->node_count) return false;
    value = resize(l, value, l->graph->nodes[value].type.bits, bits, false);
    /* Report, for a raw p-code dump, which register slice each value is: the
     * resized value is exactly the slice this instruction writes. */
    if (!record_storage(l, value, index, bits, shift)) return false;
    xdc_ir_id slice = value;
    if (l->gpr == 16 && bits == 32) {
        const xdc_ir_id high = make(l, XDC_IR_EXTRACT, 16, &value, 1, 16, 0);
        if (high == XDC_IR_NONE || !xdc_ir_write(l->graph, 8 + (unsigned)index, high)) return false;
        if (index < 4) l->half[index][0] = l->half[index][1] = XDC_IR_NONE;
    }
    if (bits == 32) value = resize(l, value, 32, l->gpr, false);
    else if (bits < l->gpr) {
        xdc_ir_id in[] = {xdc_ir_read(l->graph, (unsigned)index), value};
        /* Real mode builds a word from its halves (mov al, x; mov ah, 0): the
         * other half is the byte written before, whatever the register held
         * earlier. */
        if (l->gpr == 16 && bits == 8 && index < 4) {
            xdc_ir_id other = l->half[index][shift ? 0 : 1];
            if (other != XDC_IR_NONE) {
                other = resize(l, other, 8, 16, false);
                if (!shift) {
                    xdc_ir_id by[] = {other, xdc_ir_constant(l->graph, 8, 8)};
                    other = make(l, XDC_IR_SHL, 16, by, 2, 0, 0);
                }
                in[0] = other;
            }
            l->half[index][shift ? 1 : 0] = value;
        }
        value = make(l, XDC_IR_INSERT, l->gpr, in, 2, shift, 0);
        if (l->gpr == 16 && bits == 8 && index < 4) l->half_word[index] = value;
    } else if (l->gpr == 16 && index < 4) l->half[index][0] = l->half[index][1] = XDC_IR_NONE;
    /* The widened value is the whole register. */
    if (value != slice && !record_storage(l, value, index, l->gpr, 0)) return false;
    return xdc_ir_write(l->graph, (unsigned)index, value);
}
/* The whole register of variable `index` at this lifter's width. */
static unsigned gp(const x64_lifter *l, unsigned index)
{
    return (l->gpr == 64 ? CDISASM_X86_REG_RAX : l->gpr == 32 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_AX) + index;
}
/* One shared identity per segment so equal accesses compare equal. */
static xdc_ir_id segment_base(x64_lifter *l, unsigned segment)
{
    xdc_ir_graph *g = l->graph;
    for (size_t i = 0; i < g->node_count; i++)
        if (g->nodes[i].op == XDC_IR_SEGMENT_BASE && g->nodes[i].immediate == segment) return (xdc_ir_id)i;
    return xdc_ir_make(g, XDC_IR_SEGMENT_BASE, integer(l->gpr), NULL, 0, segment, (xdc_ir_origin){0});
}
/* A 32-bit address-size override on a pure displacement (moffs32): the
 * zero-extended absolute address. Any base or index keeps the refusal. */
static bool absolute_address32(const cdisasm_opcode *p)
{
    return p->type == CDISASM_OPERAND_MEMORY && !p->base_reg && !p->index_reg && !p->segment_reg;
}
/* ... and of 32-bit registers (Pelles C): their wrapped sum, zero-extended. */
static bool register_address32(const x64_lifter *l, const cdisasm_opcode *p)
{
    unsigned bits, shift;
    if (p->type != CDISASM_OPERAND_MEMORY || (!p->base_reg && !p->index_reg) || p->segment_reg || p->base_reg == CDISASM_X86_REG_RIP) return false;
    if (p->base_reg && (storage(l, p->base_reg, &bits, &shift) < 0 || bits != 32 || shift || p->base_reg == CDISASM_X86_REG_ESP)) return false;
    if (p->index_reg && (storage(l, p->index_reg, &bits, &shift) < 0 || bits != 32 || shift)) return false;
    return !p->index_reg || p->scale == 1 || p->scale == 2 || p->scale == 4 || p->scale == 8;
}
static bool address_size_supported(const x64_lifter *l, const cdisasm_instruction *d)
{
    for (unsigned k = 0; k < d->operand_count; k++)
        if (d->opcode[k].type == CDISASM_OPERAND_MEMORY && !absolute_address32(d->opcode + k) && !register_address32(l, d->opcode + k)) return false;
    return true;
}
static bool absolute_address16(const cdisasm_opcode *p)
{
    return (p->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) && !p->base_reg && !p->index_reg;
}
/* The second word of a far pointer or long. Address displacement
 * wraps within the original segment. */
static cdisasm_opcode next_word16(cdisasm_opcode offset)
{
    if (absolute_address16(&offset)) offset.address = (offset.address + 2) & 0xffff;
    else offset.imm = (offset.imm + 2) & 0xffff;
    return offset;
}
static xdc_ir_id intrinsic(x64_lifter *, unsigned, unsigned, const xdc_ir_id *, size_t, unsigned);
/* Form the offset with 16-bit wrap before interpreting the segment.
 * BP-relative operands default to SS even after LDS. A known copy of
 * the original DS or SS keeps the ordinary near-data representation. */
static xdc_ir_id address16(x64_lifter *l, const cdisasm_opcode *p)
{
    unsigned bits = 0, shift;
    if (p->type != CDISASM_OPERAND_MEMORY || (l->instruction->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return XDC_IR_NONE;
    xdc_ir_id segment = XDC_IR_NONE;
    if (l->instruction->name_id != CDISASM_X86_NAME_LEA) {
        if (p->segment_reg == CDISASM_X86_REG_ES) {
            if (!l->es_data && l->es_value == XDC_IR_NONE) return XDC_IR_NONE;
            segment = l->es_value;
        } else if (p->segment_reg == CDISASM_X86_REG_CS) {
            if (!l->code_read) return XDC_IR_NONE;
        } else if (p->segment_reg == CDISASM_X86_REG_DS || (!p->segment_reg && p->base_reg != CDISASM_X86_REG_BP && p->index_reg != CDISASM_X86_REG_BP))
            segment = l->ds_value;
        else if (p->segment_reg && p->segment_reg != CDISASM_X86_REG_SS) return XDC_IR_NONE;
    }
    xdc_ir_id value = xdc_ir_constant(l->graph, 16, (absolute_address16(p) ? p->address : p->imm) & 0xffff);
    if (p->base_reg) {
        if (storage(l, p->base_reg, &bits, &shift) < 0 || bits != 16 || shift) return XDC_IR_NONE;
        const xdc_ir_id base = read_register(l, p->base_reg);
        value = segment != XDC_IR_NONE && !(p->imm & 0xffff) ? base : binary(l, XDC_IR_ADD, 16, base, value);
    }
    if (p->index_reg) {
        if (storage(l, p->index_reg, &bits, &shift) < 0 || bits != 16 || shift || p->scale > 1) return XDC_IR_NONE;
        value = binary(l, XDC_IR_ADD, 16, value, read_register(l, p->index_reg));
    }
    if (segment != XDC_IR_NONE) {
        const xdc_ir_id args[] = {segment, value};
        value = intrinsic(l, XDC_INTRINSIC_FAR16, 32, args, 2, 0);
        if (value != XDC_IR_NONE) l->graph->nodes[value].type.kind = XDC_IR_POINTER;
    }
    return value;
}
static bool ends_program(const x64_lifter *, const cdisasm_instruction *);
static xdc_ir_id thread_offset(x64_lifter *, const cdisasm_opcode *, bool);
static xdc_ir_id thread_read(x64_lifter *, xdc_ir_id, unsigned);
static bool thread_write(x64_lifter *, xdc_ir_id, xdc_ir_id, unsigned);
static xdc_ir_id address(x64_lifter *l, const cdisasm_opcode *p)
{
    const unsigned w = l->gpr;
    if (w == 16) return address16(l, p);
    if (w == 32 && (p->type != CDISASM_OPERAND_MEMORY || (l->instruction->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) || p->base_reg == CDISASM_X86_REG_RIP ||
                    (p->segment_reg && p->segment_reg != CDISASM_X86_REG_DS && p->segment_reg != CDISASM_X86_REG_SS &&
                     !(p->segment_reg == CDISASM_X86_REG_CS && l->code_read)))) /* Flat model: Watcom reads its jump tables through CS, the same bytes. */
        return XDC_IR_NONE;
    /* [index + EBP - 12]: the displacement belongs to the frame pointer. */
    cdisasm_opcode swapped;
    if (p->type == CDISASM_OPERAND_MEMORY && p->base_reg && p->scale == 1 && !p->segment_reg &&
        (p->index_reg == CDISASM_X86_REG_EBP || p->index_reg == CDISASM_X86_REG_RBP) && p->base_reg != CDISASM_X86_REG_RIP && p->base_reg != CDISASM_X86_REG_ESP &&
        p->base_reg != CDISASM_X86_REG_RSP) {
        swapped = *p;
        swapped.base_reg = p->index_reg;
        swapped.index_reg = p->base_reg;
        p = &swapped;
    }
    if (w == 32) {
        /* Flat 32-bit model: DS/SS have base zero. */
        xdc_ir_id value =
            xdc_ir_constant(l->graph, 32, ((p->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) && !p->base_reg && !p->index_reg ? p->address : p->imm) & UINT32_MAX);
        unsigned bits = 0, shift;
        if (p->base_reg) {
            if (storage(l, p->base_reg, &bits, &shift) < 0 || bits != 32 || shift) return XDC_IR_NONE;
            value = binary(l, XDC_IR_ADD, 32, read_register(l, p->base_reg), value);
        }
        if (p->index_reg) {
            if (storage(l, p->index_reg, &bits, &shift) < 0 || bits != 32 || shift || (p->scale != 1 && p->scale != 2 && p->scale != 4 && p->scale != 8))
                return XDC_IR_NONE;
            xdc_ir_id index = read_register(l, p->index_reg);
            if (p->scale != 1) index = binary(l, XDC_IR_MUL, 32, index, xdc_ir_constant(l->graph, 32, p->scale));
            value = binary(l, XDC_IR_ADD, 32, value, index);
        }
        return value;
    }
    if (p->type == CDISASM_OPERAND_MEMORY && (l->instruction->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) && absolute_address32(p))
        return xdc_ir_constant(l->graph, 64, ((p->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? p->address : p->imm) & UINT64_C(0xffffffff));
    if ((l->instruction->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) && register_address32(l, p)) {
        xdc_ir_id value = xdc_ir_constant(l->graph, 32, p->imm & UINT32_MAX);
        if (p->base_reg) value = binary(l, XDC_IR_ADD, 32, read_register(l, p->base_reg), value);
        if (p->index_reg) {
            xdc_ir_id index = read_register(l, p->index_reg);
            if (p->scale != 1) index = binary(l, XDC_IR_MUL, 32, index, xdc_ir_constant(l->graph, 32, p->scale));
            value = binary(l, XDC_IR_ADD, 32, value, index);
        }
        return resize(l, value, 32, 64, false);
    }
    if (p->type != CDISASM_OPERAND_MEMORY || (l->instruction->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) return XDC_IR_NONE;
    if (p->segment_reg && p->segment_reg != CDISASM_X86_REG_FS && p->segment_reg != CDISASM_X86_REG_GS) return XDC_IR_NONE;
    if (p->segment_reg && (p->base_reg == CDISASM_X86_REG_RIP || (l->input->c_division && !l->machine))) return XDC_IR_NONE; /* C has no such base: see thread_offset. */
    xdc_ir_id value = xdc_ir_constant(l->graph, 64, p->imm);
    if (p->segment_reg) value = binary(l, XDC_IR_ADD, 64, segment_base(l, p->segment_reg == CDISASM_X86_REG_GS), value);
    if (p->base_reg) {
        xdc_ir_id base;
        if (p->base_reg == CDISASM_X86_REG_RIP) base = xdc_ir_constant(l->graph, 64, l->instruction->address + l->instruction->opcode_size);
        else {
            unsigned bits = 0, shift;
            if (storage(l, p->base_reg, &bits, &shift) < 0 || bits != 64) return XDC_IR_NONE;
            base = read_register(l, p->base_reg);
        }
        value = binary(l, XDC_IR_ADD, 64, base, value);
    }
    if (p->index_reg) {
        unsigned bits = 0, shift;
        if (storage(l, p->index_reg, &bits, &shift) < 0 || bits != 64 || (p->scale != 1 && p->scale != 2 && p->scale != 4 && p->scale != 8)) return XDC_IR_NONE;
        xdc_ir_id index = read_register(l, p->index_reg);
        if (p->scale != 1) index = binary(l, XDC_IR_MUL, 64, index, xdc_ir_constant(l->graph, 64, p->scale));
        value = binary(l, XDC_IR_ADD, 64, value, index);
    }
    return value;
}
/* A dword spanning two argument slots must be proved against each
 * 16-bit stack object. A non-stack dword stays a single memory access. */
static bool stack_pair16(const x64_lifter *l, const cdisasm_opcode *p)
{
    return l->gpr == 16 && p->size == 4 && p->base_reg == CDISASM_X86_REG_BP && !p->index_reg &&
           (!p->segment_reg || p->segment_reg == CDISASM_X86_REG_SS);
}
static xdc_ir_id read_operand(x64_lifter *l, const cdisasm_opcode *p, unsigned bits)
{
    if (p->type == CDISASM_OPERAND_IMMEDIATE) return make(l, XDC_IR_CONSTANT, bits, NULL, 0, p->imm, 1);
    if (p->type == CDISASM_OPERAND_REGISTER) {
        unsigned width = 0, shift;
        if (storage(l, p->reg, &width, &shift) < 0 || width != bits) return XDC_IR_NONE;
        return read_register(l, p->reg);
    }
    if (p->type != CDISASM_OPERAND_MEMORY || p->size * 8 != bits || !bits || bits > 64) return XDC_IR_NONE;
    /* The x87 reads a single float spanning both words. */
    if (stack_pair16(l, p) && !xdc_x86_real_floating_access(l->instruction)) {
        cdisasm_opcode lo = *p;
        lo.size = 2;
        const cdisasm_opcode hi = next_word16(lo);
        const xdc_ir_id low = read_operand(l, &lo, 16);
        return join_words16(l, low, read_operand(l, &hi, 16));
    }
    const xdc_ir_id thread = p->segment_reg ? thread_offset(l, p, false) : XDC_IR_NONE;
    if (thread != XDC_IR_NONE) return thread_read(l, thread, bits);
    /* Real mode: a constant the compiler keeps in the code segment
     * (IMUL WORD PTR CS:[n], Mark Williams C) is the bytes of the program
     * there: in the small and medium models no data pointer reaches the code
     * segment, as for a jump table in it. Not where the loader relocates. */
    if (l->gpr == 16 && p->segment_reg == CDISASM_X86_REG_CS && !p->base_reg && !p->index_reg && !l->code_read && l->original->image_code &&
        (bits == 8 || bits == 16 || ((bits == 32 || bits == 64) && cdisasm_instruction_has_x86_group(l->instruction, CDISASM_X86_GROUP_X87))) &&
        !(l->instruction->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE)) {
        const uint64_t offset = ((p->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? p->address : p->imm) & 0xffff, at = l->original->segment_base + offset;
        const size_t bytes = bits / 8;
        if (at < l->original->image_address || at - l->original->image_address > l->original->image_size || l->original->image_size - (at - l->original->image_address) < bytes) return XDC_IR_NONE;
        const size_t index = (size_t)(at - l->original->image_address);
        uint64_t value = 0;
        for (size_t i = 0; i < bytes; i++) {
            if (l->original->image_valid && l->original->image_valid[index + i] != 1) return XDC_IR_NONE;
            value |= (uint64_t)l->original->image_code[index + i] << (8 * i);
        }
        return make(l, XDC_IR_CONSTANT, bits, NULL, 0, value, 1);
    }
    xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), address(l, p)};
    if (l->lower_tables)
        for (size_t j = 0; j < l->jump_count; j++) {
            const x64_jump_site *site = l->jumps + j;
            const xdc_jumptable_proof *proof = &site->proof;
            if (site->resolved && !proof->keep_load && site->load_address == l->instruction->address && bits == proof->element_bits) {
                xdc_ir_id value = xdc_ir_constant(l->graph, bits, 0);
                /* The final complete-CFG proof makes the fallback unreachable.
                 * Preserve the loaded scalar for every other architectural use. */
                for (unsigned k = proof->count; k-- > 0;) {
                    xdc_ir_id args[] = {binary(l, XDC_IR_EQ, 1, in[1], xdc_ir_constant(l->graph, l->gpr == 16 ? 16 : 64, proof->table_base + (uint64_t)k * (bits / 8))),
                                        xdc_ir_constant(l->graph, bits, proof->values[k]), value};
                    value = make(l, XDC_IR_SELECT, bits, args, 3, 0, 1);
                }
                return value;
            }
        }
    xdc_ir_id load = make(l, XDC_IR_LOAD, bits, in, 2, 0, 1);
    if (load != XDC_IR_NONE) l->graph->nodes[load].effects = XDC_IR_EFFECT_READ;
    return load;
}
static bool store_at(x64_lifter *l, xdc_ir_id at, xdc_ir_id value)
{
    xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), at, value};
    xdc_ir_id store = xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0));
    if (store == XDC_IR_NONE) return false;
    l->graph->nodes[store].effects = XDC_IR_EFFECT_WRITE;
    if (l->control.storing) l->graph->nodes[store].immediate = XDC_IR_STORE_CONTROL_WORD;
    return xdc_ir_write(l->graph, XDC_X64_MEMORY, store);
}
static bool write_operand(x64_lifter *l, const cdisasm_opcode *p, xdc_ir_id value)
{
    if (p->type == CDISASM_OPERAND_REGISTER) return write_register(l, p->reg, value);
    if (p->type != CDISASM_OPERAND_MEMORY || value >= l->graph->node_count || p->size * 8 != l->graph->nodes[value].type.bits) return false;
    if (stack_pair16(l, p)) {
        cdisasm_opcode lo = *p;
        lo.size = 2;
        const cdisasm_opcode hi = next_word16(lo);
        return write_operand(l, &lo, resize(l, value, 32, 16, false)) && write_operand(l, &hi, make(l, XDC_IR_EXTRACT, 16, &value, 1, 16, 0));
    }
    const xdc_ir_id thread = p->segment_reg ? thread_offset(l, p, true) : XDC_IR_NONE;
    if (thread != XDC_IR_NONE) return thread_write(l, thread, value, p->size * 8);
    return store_at(l, address(l, p), value);
}
static xdc_ir_id read_fp_operand(x64_lifter *l, const cdisasm_opcode *p, unsigned bits)
{
    xdc_ir_id value = p->type == CDISASM_OPERAND_REGISTER ? read_xmm(l, p->reg, bits) : read_operand(l, p, bits);
    return value == XDC_IR_NONE ? value : bitcast(l, value, float_type(bits));
}
static bool scalar_sse(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const bool root = d->name_id == CDISASM_X86_NAME_SQRTSS || d->name_id == CDISASM_X86_NAME_SQRTSD;
    const bool round = d->name_id == CDISASM_X86_NAME_ROUNDSS || d->name_id == CDISASM_X86_NAME_ROUNDSD;
    if (d->operand_count != (round ? 3 : 2) || p->type != CDISASM_OPERAND_REGISTER || xmm_storage(p->reg) < 0) return false;
    /* Only a fixed rounding direction toward minus infinity means floor.
     * Bit 3 controls the precision exception and leaves the value unchanged. */
    if (round && (p[2].type != CDISASM_OPERAND_IMMEDIATE || (p[2].imm & 7) != 1)) return false;
    unsigned bits = (d->name_id == CDISASM_X86_NAME_SQRTSS || d->name_id == CDISASM_X86_NAME_ROUNDSS ||
                     d->name_id == CDISASM_X86_NAME_CVTSI2SS || d->name_id == CDISASM_X86_NAME_CVTSD2SS || d->name_id == CDISASM_X86_NAME_MULSS ||
                     d->name_id == CDISASM_X86_NAME_ADDSS || d->name_id == CDISASM_X86_NAME_SUBSS || d->name_id == CDISASM_X86_NAME_DIVSS)
                        ? 32
                        : 64;
    xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[3] = {state, XDC_IR_NONE, XDC_IR_NONE};
    size_t count;
    xdc_ir_op op;
    if (root || round) {
        if (!l->input->c_division || l->machine) return false;
        args[1] = read_fp_operand(l, p + 1, bits);
        count = 2;
        op = root ? XDC_IR_FP_SQRT : XDC_IR_FP_FLOOR;
    } else if (d->name_id == CDISASM_X86_NAME_CVTSI2SS || d->name_id == CDISASM_X86_NAME_CVTSI2SD) {
        unsigned from = p[1].size * 8;
        if (from != 32 && from != 64) return false;
        xdc_ir_id raw = read_operand(l, p + 1, from);
        xdc_ir_type signed_type = integer(from);
        signed_type.is_signed = true;
        args[1] = xdc_ir_make(l->graph, XDC_IR_COPY, signed_type, &raw, 1, 0, origin(l, 1));
        count = 2;
        op = XDC_IR_FP_I_TO_F;
    } else if (d->name_id == CDISASM_X86_NAME_CVTSS2SD || d->name_id == CDISASM_X86_NAME_CVTSD2SS) {
        args[1] = read_fp_operand(l, p + 1, bits == 64 ? 32 : 64);
        count = 2;
        op = XDC_IR_FP_F_TO_F;
    } else {
        args[1] = read_fp_operand(l, p, bits);
        args[2] = read_fp_operand(l, p + 1, bits);
        count = 3;
        op = d->name_id == CDISASM_X86_NAME_ADDSS || d->name_id == CDISASM_X86_NAME_ADDSD   ? XDC_IR_FP_ADD
             : d->name_id == CDISASM_X86_NAME_SUBSS || d->name_id == CDISASM_X86_NAME_SUBSD ? XDC_IR_FP_SUB
             : d->name_id == CDISASM_X86_NAME_DIVSS || d->name_id == CDISASM_X86_NAME_DIVSD ? XDC_IR_FP_DIV
                                                                                            : XDC_IR_FP_MUL;
    }
    xdc_ir_id result = xdc_ir_make(l->graph, op, float_type(bits), args, count, 0, origin(l, 0));
    xdc_ir_id after[] = {state, result};
    /* Legacy scalar SSE writes keep the upper double, which a following
     * packed conversion can read. */
    return result != XDC_IR_NONE && write_xmm_low(l, p->reg, bits, result, false) &&
           xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0)));
}
/* The upper half of this register is still what the caller left in it: no C
 * argument, whose value nothing states. */
static bool caller_high(const x64_lifter *l, const cdisasm_opcode *p, uint64_t at)
{
    if (p->type != CDISASM_OPERAND_REGISTER || l->spliced_count) return false;
    const bool first = straight_line(l, l->input->address, at); /* Nothing later comes before it. */
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *d = l->instructions + i;
        if (first && d->address >= at) continue;
        if (d->opcode_groups & CDISASM_GROUP_CALL) return false;
        for (unsigned k = 0; k < d->operand_count; k++) {
            if (d->opcode[k].type != CDISASM_OPERAND_REGISTER || xmm_storage(d->opcode[k].reg) != xmm_storage(p->reg) || !(d->opcode[k].access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
            switch (d->name_id) { /* These keep it. */
                case CDISASM_X86_NAME_ADDSD:
                case CDISASM_X86_NAME_SUBSD:
                case CDISASM_X86_NAME_MULSD:
                case CDISASM_X86_NAME_DIVSD: break;
                default: return false;
            }
        }
    }
    return true;
}
/* Two adjacent elements at the operand address. Keep each element at
 * its natural width for the C array view, including unaligned qwords. */
static bool read_pair(x64_lifter *l, const cdisasm_opcode *p, unsigned bits, xdc_ir_id values[2])
{
    const xdc_ir_id at = address(l, p);
    if (at == XDC_IR_NONE) return false;
    for (unsigned i = 0; i < 2; i++) {
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), i ? binary(l, XDC_IR_ADD, l->gpr, at, xdc_ir_constant(l->graph, l->gpr, bits / 8)) : at};
        values[i] = make(l, XDC_IR_LOAD, bits, in, 2, 0, 1);
        if (values[i] == XDC_IR_NONE) return false;
        l->graph->nodes[values[i]].effects = XDC_IR_EFFECT_READ;
    }
    return true;
}
/* Packed conversions as lanes of the low/high XMM halves: CVTDQ2PS (four
 * int32 to float), CVTDQ2PD (two int32 to double), CVTPS2PD (two float to
 * double), CVTPD2PS (two doubles to float). CVTDQ2PD also takes a memory
 * pair. Lanes convert in order through the FP state. */
static bool packed_convert(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    if (d->operand_count != 2 || p[0].type != CDISASM_OPERAND_REGISTER || xmm_storage(p[0].reg) < 0 || l->machine) return false;
    const int to = xmm_storage(p[0].reg);
    const bool memory = p[1].type == CDISASM_OPERAND_MEMORY;
    xdc_ir_id parts[2];
    if (memory) {
        if (d->name_id != CDISASM_X86_NAME_CVTDQ2PD || p[1].size != 8 || !read_pair(l, p + 1, 32, parts)) return false;
    } else {
        const int from = p[1].type == CDISASM_OPERAND_REGISTER ? xmm_storage(p[1].reg) : -1;
        if (from < 0) return false;
        parts[0] = xdc_ir_read(l->graph, (unsigned)from);
        parts[1] = xdc_ir_read(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)from - XDC_X64_XMM0);
    }
    xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), lanes[4];
    unsigned count, in_bits, out_bits;
    const bool narrow = d->name_id == CDISASM_X86_NAME_CVTPD2PS;
    if (narrow) {
        count = 2;
        in_bits = 64;
        out_bits = 32;
    } else if (d->name_id == CDISASM_X86_NAME_CVTDQ2PS) {
        count = 4;
        in_bits = 32;
        out_bits = 32;
    } else {
        count = 2;
        in_bits = 32;
        out_bits = 64;
    }
    /* (double)(int)x as Clang has it, CVTTPD2DQ and CVTDQ2PD of a scalar, or the same of a float. */
    const cdisasm_instruction *before = !memory && !narrow && d->name_id != CDISASM_X86_NAME_CVTPS2PD ? instruction_before(l, d->address) : NULL;
    const bool scalar = before && before->name_id == (out_bits == 64 ? CDISASM_X86_NAME_CVTTPD2DQ : CDISASM_X86_NAME_CVTTPS2DQ) && before->operand_count == 2 && before->opcode[0].type == CDISASM_OPERAND_REGISTER &&
                        before->opcode[0].reg == p[1].reg && caller_high(l, before->opcode + 1, before->address) && straight_line(l, before->address, d->address);
    for (unsigned k = 0; k < count; k++) {
        if (k && (scalar || (narrow && caller_high(l, p + 1, d->address)))) {
            lanes[k] = make(l, XDC_IR_UNDEFINED, out_bits, NULL, 0, 0, k);
            continue;
        }
        xdc_ir_id raw = parts[memory || narrow ? k : k / 2];
        if (!memory && !narrow) {
            if (k % 2) raw = binary(l, XDC_IR_LSHR, 64, raw, xdc_ir_constant(l->graph, 8, 32));
            raw = resize(l, raw, 64, in_bits, false);
        }
        xdc_ir_id args[2] = {state, XDC_IR_NONE};
        xdc_ir_op op;
        if (narrow || d->name_id == CDISASM_X86_NAME_CVTPS2PD) {
            args[1] = bitcast(l, raw, float_type(in_bits));
            op = XDC_IR_FP_F_TO_F;
        } else {
            xdc_ir_type signed_type = integer(32);
            signed_type.is_signed = true;
            args[1] = xdc_ir_make(l->graph, XDC_IR_COPY, signed_type, &raw, 1, 0, origin(l, 1));
            op = XDC_IR_FP_I_TO_F;
        }
        lanes[k] = xdc_ir_make(l->graph, op, float_type(out_bits), args, 2, 0, origin(l, 0));
        if (lanes[k] == XDC_IR_NONE) return false;
        xdc_ir_id after[] = {state, lanes[k]};
        state = xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0));
        lanes[k] = bitcast(l, lanes[k], integer(out_bits));
    }
    xdc_ir_id low, high;
    if (out_bits == 64) {
        low = lanes[0];
        high = lanes[1];
    } else if (narrow) {
        xdc_ir_id in[] = {resize(l, lanes[0], 32, 64, false), lanes[1]};
        low = make(l, XDC_IR_INSERT, 64, in, 2, 32, 0);
        high = xdc_ir_constant(l->graph, 64, 0);
    } else {
        /* Lane 0 inserted into zero (as scalar writes do), then lane 1. */
        xdc_ir_id lo0[] = {xdc_ir_constant(l->graph, 64, 0), lanes[0]}, hi0[] = {xdc_ir_constant(l->graph, 64, 0), lanes[2]};
        xdc_ir_id lo_in[] = {make(l, XDC_IR_INSERT, 64, lo0, 2, 0, 0), lanes[1]}, hi_in[] = {make(l, XDC_IR_INSERT, 64, hi0, 2, 0, 0), lanes[3]};
        low = make(l, XDC_IR_INSERT, 64, lo_in, 2, 32, 0);
        high = make(l, XDC_IR_INSERT, 64, hi_in, 2, 32, 0);
    }
    return low != XDC_IR_NONE && high != XDC_IR_NONE && xdc_ir_write(l->graph, XDC_X64_FP_STATE, state) && xdc_ir_write(l->graph, (unsigned)to, low) &&
           xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)to - XDC_X64_XMM0, high);
}
static unsigned immutable_vector(x64_lifter *, const cdisasm_opcode *, uint64_t halves[2]);
/* Both 64-bit halves of a 128-bit operand. */
static bool read_vector(x64_lifter *l, const cdisasm_opcode *p, xdc_ir_id halves[2])
{
    int reg = p->type == CDISASM_OPERAND_REGISTER ? xmm_storage(p->reg) : -1;
    uint64_t bits[2];
    if (reg >= 0) {
        halves[0] = xdc_ir_read(l->graph, (unsigned)reg);
        halves[1] = xdc_ir_read(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)reg - XDC_X64_XMM0);
    } else if (p->type != CDISASM_OPERAND_MEMORY || p->size != 16) return false;
    else if (immutable_vector(l, p, bits)) {
        for (unsigned h = 0; h < 2; h++) halves[h] = xdc_ir_constant(l->graph, 64, bits[h]);
    } else return read_pair(l, p, 64, halves);
    return halves[0] != XDC_IR_NONE && halves[1] != XDC_IR_NONE;
}
static bool write_vector(x64_lifter *l, int reg, const xdc_ir_id halves[2])
{
    return halves[0] != XDC_IR_NONE && halves[1] != XDC_IR_NONE && xdc_ir_write(l->graph, (unsigned)reg, halves[0]) &&
           xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)reg - XDC_X64_XMM0, halves[1]);
}
static void split_lanes(x64_lifter *l, const xdc_ir_id halves[2], xdc_ir_id lanes[4])
{
    for (unsigned k = 0; k < 4; k++)
        lanes[k] = resize(l, k % 2 ? binary(l, XDC_IR_LSHR, 64, halves[k / 2], xdc_ir_constant(l->graph, 8, 32)) : halves[k / 2], 64, 32, false);
}
static void join_lanes(x64_lifter *l, const xdc_ir_id lanes[4], xdc_ir_id halves[2])
{
    for (unsigned h = 0; h < 2; h++) {
        xdc_ir_id in[] = {resize(l, lanes[2 * h], 32, 64, false), lanes[2 * h + 1]};
        halves[h] = make(l, XDC_IR_INSERT, 64, in, 2, 32, 0);
    }
}
/* The first four lanes alias XMM. Keep the extra two qwords per register
 * only in graphs which actually use a YMM operand. The ABI treats every
 * upper half as volatile, including those of XMM6..15 on Windows. */
enum { YMM_UPPER = XDC_X64_X87_SLOT0 + 8, YMM_END = YMM_UPPER + 32 };

static bool upper_half(x64_lifter *l, unsigned n, xdc_ir_id halves[2], bool write)
{
    if (!l->ymm || n >= 16) return false;
    for (unsigned h = 0; h < 2; h++) {
        const unsigned slot = YMM_UPPER + 2 * n + h;
        if (!write) halves[h] = xdc_ir_read(l->graph, slot);
        if (halves[h] == XDC_IR_NONE || (write && !xdc_ir_write(l->graph, slot, halves[h]))) return false;
    }
    return true;
}

/* Model eight unrolled dword lanes, or four for the VEX.128 tail.
 * Memory operands use the element width, so even unaligned VMOVDQU
 * needs no more alignment than an ordinary array access. */
static bool dword_lanes(x64_lifter *l, const cdisasm_opcode *p, xdc_ir_id lanes[8], unsigned count, bool write)
{
    if (p->size != count * 4) return false;
    if (p->type == CDISASM_OPERAND_MEMORY) {
        cdisasm_opcode element = *p;
        element.size = 4;
        for (unsigned i = 0; i < count; i++, element.imm += 4) {
            if (write) {
                if (!write_operand(l, &element, lanes[i])) return false;
            } else if ((lanes[i] = read_operand(l, &element, 32)) == XDC_IR_NONE) return false;
        }
        return true;
    }
    const unsigned base = count == 8 ? CDISASM_X86_REG_YMM0 : CDISASM_X86_REG_XMM0;
    if (p->type != CDISASM_OPERAND_REGISTER || p->reg < base || p->reg >= base + 16) return false;
    unsigned n = p->reg - base;
    xdc_ir_id halves[2];
    if (write) {
        join_lanes(l, lanes, halves);
        if (!write_vector(l, XDC_X64_XMM0 + n, halves)) return false;
        if (count == 8) join_lanes(l, lanes + 4, halves);
        return count == 4 || upper_half(l, n, halves, true);
    }
    cdisasm_opcode low = *p;
    low.reg = CDISASM_X86_REG_XMM0 + n;
    low.size = 16;
    if (!read_vector(l, &low, halves)) return false;
    split_lanes(l, halves, lanes);
    if (count == 8) {
        if (!upper_half(l, n, halves, false)) return false;
        split_lanes(l, halves, lanes + 4);
    }
    return true;
}

static bool avx_dwords(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    xdc_ir_id a[8], b[8], out[8];
    const unsigned count = p->size == 32 ? 8 : 4;
    if (d->operand_count < 2 || (count == 8 && !l->ymm) || (d->opcode_flags & CDISASM_PREFIX_EVEX)) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_VMOVAPS:
        case CDISASM_X86_NAME_VMOVAPD:
        case CDISASM_X86_NAME_VMOVUPS:
        case CDISASM_X86_NAME_VMOVUPD:
        case CDISASM_X86_NAME_VMOVDQU:
        case CDISASM_X86_NAME_VMOVDQA:
            return d->operand_count == 2 && dword_lanes(l, p + 1, out, count, false) && dword_lanes(l, p, out, count, true);
        case CDISASM_X86_NAME_VPBROADCASTD:
            if (d->operand_count != 2) return false;
            out[0] = p[1].type == CDISASM_OPERAND_REGISTER ? read_xmm(l, p[1].reg, 32) : read_operand(l, p + 1, 32);
            if (out[0] == XDC_IR_NONE) return false;
            for (unsigned i = 1; i < count; i++) out[i] = out[0];
            break;
        case CDISASM_X86_NAME_VPSRLD:
        case CDISASM_X86_NAME_VPSLLD:
            if (d->operand_count != 3 || p[2].type != CDISASM_OPERAND_IMMEDIATE || !dword_lanes(l, p + 1, a, count, false)) return false;
            for (unsigned i = 0; i < count; i++)
                out[i] = p[2].imm >= 32 ? xdc_ir_constant(l->graph, 32, 0) :
                         binary(l, d->name_id == CDISASM_X86_NAME_VPSRLD ? XDC_IR_LSHR : XDC_IR_SHL, 32, a[i], xdc_ir_constant(l->graph, 8, p[2].imm));
            break;
        case CDISASM_X86_NAME_VPCMPEQD:
        case CDISASM_X86_NAME_VPADDD:
        case CDISASM_X86_NAME_VPSUBD:
        case CDISASM_X86_NAME_VPMULLD:
        case CDISASM_X86_NAME_VPXOR:
        case CDISASM_X86_NAME_VXORPS:
        case CDISASM_X86_NAME_VXORPD: {
            if (d->operand_count != 3) return false;
            const bool equal = d->name_id == CDISASM_X86_NAME_VPCMPEQD;
            const xdc_ir_op op = equal ? XDC_IR_EQ : d->name_id == CDISASM_X86_NAME_VPADDD ? XDC_IR_ADD :
                                 d->name_id == CDISASM_X86_NAME_VPSUBD ? XDC_IR_SUB : d->name_id == CDISASM_X86_NAME_VPMULLD ? XDC_IR_MUL : XDC_IR_XOR;
            if ((equal || op == XDC_IR_XOR) && p[1].type == CDISASM_OPERAND_REGISTER && p[2].type == CDISASM_OPERAND_REGISTER && p[1].reg == p[2].reg) {
                for (unsigned i = 0; i < count; i++) out[i] = xdc_ir_constant(l->graph, 32, equal ? UINT32_MAX : 0);
                break;
            }
            if (!dword_lanes(l, p + 1, a, count, false) || !dword_lanes(l, p + 2, b, count, false)) return false;
            for (unsigned i = 0; i < count; i++)
                out[i] = equal ? resize(l, binary(l, XDC_IR_EQ, 1, a[i], b[i]), 1, 32, true) : binary(l, op, 32, a[i], b[i]);
            break;
        }
        default: return false;
    }
    return dword_lanes(l, p, out, count, true);
}

/* Follows this function's branches out of its code: into code another function
 * shares with it, up to a small total. 1 with the wider input in *merged. */
static bool direct_target(const cdisasm_instruction *, uint64_t *);
static const xdc_x64_callee *callee_at(const x64_lifter *, uint64_t);
static const xxdecompiler_source_dest_override *dest_override(const x64_lifter *, uint64_t);
static bool adjust_sp(x64_lifter *, int64_t);
static bool real_data_table(const x64_lifter *l, const cdisasm_opcode *p);
static bool call_return_at(const x64_lifter *, uint64_t);
static bool truncation_tail(const x64_lifter *, const cdisasm_instruction *);
static int widen_shared_ends(x64_lifter *l, xdc_x64_input *merged, uint8_t **code, uint8_t **valid)
{
    enum { SHARED_LIMIT = 256, SHARED_REACH = 65536 };
    const xdc_x64_input *in = l->input;
    cdisasm_x86_decode_flags flags;
    if (in->address < in->image_address || in->address - in->image_address >= in->image_size) return 0;
    const uint64_t first = in->image_address, last = in->image_address + in->image_size, end = in->address + in->code_size;
    unsigned char *seen = calloc(in->code_size, 1);
    size_t *queue = malloc((in->code_size + 1) * sizeof(*queue));
    uint64_t *outside = malloc(SHARED_LIMIT * sizeof(*outside));
    unsigned char lengths[SHARED_LIMIT];
    size_t head = 0, tail = 0, count = 0, done = 0;
    bool fits = seen && queue && outside && cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, l->gpr, &flags) == CDISASM_STATUS_OK;
    int result = fits ? 0 : -1;
    if (fits) queue[tail++] = 0, seen[0] = 1;
    while (fits && (head < tail || done < count)) {
        const bool inner = head < tail;
        const uint64_t at = inner ? in->address + queue[head++] : outside[done++];
        const uint8_t *bytes = inner ? in->code + (at - in->address) : in->image_code + (at - first);
        const uint8_t *known = inner ? (in->code_valid ? in->code_valid + (at - in->address) : NULL) : in->image_valid ? in->image_valid + (at - first) : NULL;
        size_t available = (size_t)((inner ? end : last) - at);
        if (available > 15) available = 15;
        if (!inner && in->shared_fallthrough && at - in->segment_base + available > 65536)
            available = (size_t)(65536 - (at - in->segment_base));
        for (size_t i = 0; known && i < available; i++)
            if (!known[i]) available = i;
        cdisasm_instruction d;
        uint64_t next[2];
        unsigned follow = 0;
        uint32_t length = available ? xdc_x86_cached_decode(in->cache, l->gpr, at & ~UINT64_C(0xffff), in->dos_fp_emulator, bytes, available, at, &d) : 0;
        if (!length || d.last_error_id || length > available) {
            if (!inner) fits = false;
            continue;
        }
        if (!inner) lengths[done - 1] = (unsigned char)length;
        /* A detached exit can end at a known nonreturning call. As in
         * ordinary CFG discovery, nothing following it belongs to this path. */
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            uint64_t target;
            const xdc_x64_callee *callee = direct_target(&d, &target) ? callee_at(l, target) : NULL;
            if (callee && callee->does_not_return && !dest_override(l, at)) continue;
        }
        if (d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2 || ends_program(l, &d) || call_return_at(l, at) || truncation_tail(l, &d)) continue;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            uint64_t target;
            if (!direct_target(&d, &target)) {
                if (!inner) fits = false;
                continue;
            }
            next[follow++] = target;
        }
        if (d.name_id != CDISASM_X86_NAME_JMP) next[follow++] = at + length;
        for (unsigned i = 0; fits && i < follow; i++) {
            const uint64_t to = next[i];
            if (to >= in->address && to < end) {
                const size_t off = (size_t)(to - in->address);
                if (!seen[off]) seen[off] = 1, queue[tail++] = off;
                continue;
            }
            /* Watcom can share the next symbol's return by falling into
             * it. Follow it only when the body scan accounted for the path. */
            if (inner && (i || !(d.opcode_groups & CDISASM_GROUP_JUMP)) && !in->shared_fallthrough) continue;
            if (in->shared_fallthrough && (to < in->segment_base || to - in->segment_base >= 65536)) {
                fits = false;
                break;
            }
            if (to < first || to >= last || (to < in->address ? in->address - to : to - end) > SHARED_REACH) {
                fits = false;
                break;
            }
            bool old = false;
            for (size_t k = 0; k < count && !old; k++) old = outside[k] == to;
            if (old) continue;
            if (count == SHARED_LIMIT) fits = false;
            else outside[count++] = to;
        }
    }
    if (fits && count) {
        uint64_t low = in->address, high = end;
        for (size_t k = 0; k < count; k++) {
            if (outside[k] < low) low = outside[k];
            if (outside[k] + lengths[k] > high) high = outside[k] + lengths[k];
        }
        *code = calloc((size_t)(high - low), 1);
        *valid = calloc((size_t)(high - low), 1);
        if (!*code || !*valid) result = -1;
        else {
            for (size_t k = 0; k < in->code_size; k++) {
                (*code)[in->address - low + k] = in->code[k];
                (*valid)[in->address - low + k] = !in->code_valid || in->code_valid[k];
            }
            for (size_t k = 0; k < count; k++)
                for (unsigned i = 0; i < lengths[k]; i++) {
                    (*code)[outside[k] - low + i] = in->image_code[outside[k] - first + i];
                    (*valid)[outside[k] - low + i] = 1;
                }
            *merged = *in;
            merged->code = *code;
            merged->code_valid = *valid;
            merged->code_size = (size_t)(high - low);
            merged->address = low;
            l->entry = (size_t)(in->address - low);
            result = 1;
        }
        if (result < 0) {
            free(*code);
            free(*valid);
            *code = *valid = NULL;
        }
    }
    free(seen);
    free(queue);
    free(outside);
    return result;
}
/* A flat program's data selector: DS, ES or SS as this instruction reads it. */
static bool flat_selector(const cdisasm_opcode *p)
{
    return p->type == CDISASM_OPERAND_REGISTER && (p->reg == CDISASM_X86_REG_ES || p->reg == CDISASM_X86_REG_DS || p->reg == CDISASM_X86_REG_SS);
}
static const cdisasm_instruction *instruction_before(const x64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->instruction_count; i++)
        if (l->instructions[i].address + l->instructions[i].opcode_size == address) return l->instructions + i;
    return NULL;
}
/* Control comes to (from, to] only by running on from `from`. */
static bool straight_line(const x64_lifter *l, uint64_t from, uint64_t to)
{
    if (l->jump_count) return false;
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *d = l->instructions + i;
        if (d->address > from && d->address < to && (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN))) return false;
        if (!(d->opcode_groups & CDISASM_GROUP_JUMP) || !d->operand_count) continue;
        const uint64_t target = (d->opcode[0].flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? d->opcode[0].address : d->opcode[0].imm;
        if (target > from && target <= to) return false;
    }
    return true;
}
/* Flat 32-bit code that saves ES, loads it from DS and restores it, as
 * Watcom's string functions do: ES stays a flat data selector throughout. What
 * a selector is as a number is never stated. 1 lifted, -1 refused, 0 not one. */
static int flat_segment(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    if (l->gpr != 32 || !d->operand_count) return 0;
    if (d->name_id == CDISASM_X86_NAME_PUSH && flat_selector(p)) {
        xdc_ir_id sp = binary(l, XDC_IR_SUB, 32, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, 32, 4));
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), sp, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 0)};
        return xdc_ir_write(l->graph, XDC_X64_SP, sp) &&
                       xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, XDC_IR_STORE_CONTROL_WORD, origin(l, 0)))
                   ? 1
                   : -1;
    }
    if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && flat_selector(p + 1) && p->type == CDISASM_OPERAND_REGISTER)
        return p->size == 4 && write_register(l, p->reg, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 0)) ? 1 : -1;
    if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_ES) {
        /* MOV r, DS just before. */
        const cdisasm_instruction *before = instruction_before(l, d->address);
        unsigned bits, shift;
        return p[1].type == CDISASM_OPERAND_REGISTER && before && before->name_id == CDISASM_X86_NAME_MOV && before->operand_count == 2 && flat_selector(before->opcode + 1) &&
                       before->opcode[0].type == CDISASM_OPERAND_REGISTER && storage(l, before->opcode[0].reg, &bits, &shift) >= 0 &&
                       storage(l, before->opcode[0].reg, &bits, &shift) == storage(l, p[1].reg, &bits, &shift) && straight_line(l, before->address, d->address)
                   ? 1
                   : -1;
    }
    if (d->name_id == CDISASM_X86_NAME_POP && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_ES) {
        /* The slot a PUSH of a selector on the same straight line made. */
        const cdisasm_instruction *q = instruction_before(l, d->address);
        for (unsigned above = 0, steps = 0; q && steps < 256; steps++, q = instruction_before(l, q->address)) {
            if (q->name_id == CDISASM_X86_NAME_POP) above++;
            else if (q->name_id == CDISASM_X86_NAME_PUSH) {
                if (above) above--;
                else return flat_selector(q->opcode) && straight_line(l, q->address, d->address) && adjust_sp(l, 8) ? 1 : -1; /* One slot. */
            } else if (q->name_id == CDISASM_X86_NAME_LEAVE || q->name_id == CDISASM_X86_NAME_ENTER || q->name_id == CDISASM_X86_NAME_PUSHF || q->name_id == CDISASM_X86_NAME_POPF ||
                       q->name_id == CDISASM_X86_NAME_PUSHFD || q->name_id == CDISASM_X86_NAME_POPFD)
                break;
            for (unsigned k = 0; k < q->operand_count; k++) /* ESP as an operand: moved some other way. */
                if (q->opcode[k].type == CDISASM_OPERAND_REGISTER && (q->opcode[k].reg == CDISASM_X86_REG_ESP || q->opcode[k].reg == CDISASM_X86_REG_SP)) return -1;
        }
        return -1;
    }
    return 0;
}
static int condition_index(unsigned name);
static xdc_ir_id invert(x64_lifter *, xdc_ir_id);
/* Instructions a C compiler emits that the Ghidra-conformant set leaves out.
 * 1 lifted, -1 refused, 0 not one of these. */
/* A vector as lanes of 8 or 16 bits, and back. */
static void split_small(x64_lifter *l, const xdc_ir_id halves[2], unsigned width, xdc_ir_id *lanes)
{
    const unsigned each = 64 / width;
    for (unsigned k = 0; k < 2 * each; k++) {
        const unsigned by = k % each * width;
        lanes[k] = resize(l, by ? binary(l, XDC_IR_LSHR, 64, halves[k / each], xdc_ir_constant(l->graph, 8, by)) : halves[k / each], 64, width, false);
    }
}
static void join_small(x64_lifter *l, const xdc_ir_id *lanes, unsigned width, xdc_ir_id halves[2])
{
    const unsigned each = 64 / width;
    for (unsigned h = 0; h < 2; h++) {
        halves[h] = resize(l, lanes[h * each], width, 64, false);
        for (unsigned k = 1; k < each; k++) {
            xdc_ir_id in[] = {halves[h], lanes[h * each + k]};
            halves[h] = make(l, XDC_IR_INSERT, 64, in, 2, k * width, 0);
        }
    }
}
/* Sixteen bytes from byte `from` on of the 32 in whole[], zero past them. */
static void align_bytes(x64_lifter *l, const xdc_ir_id whole[4], unsigned from, xdc_ir_id out[2])
{
    for (unsigned h = 0; h < 2; h++) {
        const unsigned word = from / 8 + h, by = from % 8 * 8;
        const xdc_ir_id zero = xdc_ir_constant(l->graph, 64, 0), low = word < 4 ? whole[word] : zero, high = word + 1 < 4 ? whole[word + 1] : zero;
        out[h] = by ? binary(l, XDC_IR_OR, 64, binary(l, XDC_IR_LSHR, 64, low, xdc_ir_constant(l->graph, 8, by)), binary(l, XDC_IR_SHL, 64, high, xdc_ir_constant(l->graph, 8, 64 - by))) : low;
    }
}
/* Packed bytes, words and doubles of SSE2, each lane by itself. 1 lifted, 0
 * not one of them, -1 a form not handled. */
static int small_lanes(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const unsigned name = d->name_id;
    const int to = d->operand_count && p->type == CDISASM_OPERAND_REGISTER ? xmm_storage(p->reg) : -1;
    unsigned width = 0;
    enum { LOW, HIGH, PACK, MATH, SHIFT, SHUFFLE, ALIGN, REAL, DOUBLED, WHOLE } kind = MATH;
    switch (name) {
        case CDISASM_X86_NAME_PUNPCKLBW: width = 8, kind = LOW; break;
        case CDISASM_X86_NAME_PUNPCKLWD: width = 16, kind = LOW; break;
        case CDISASM_X86_NAME_PUNPCKHBW: width = 8, kind = HIGH; break;
        case CDISASM_X86_NAME_PUNPCKHWD: width = 16, kind = HIGH; break;
        case CDISASM_X86_NAME_PUNPCKLDQ:
        case CDISASM_X86_NAME_UNPCKLPS: width = 32, kind = LOW; break;
        case CDISASM_X86_NAME_PUNPCKHDQ: width = 32, kind = HIGH; break;
        case CDISASM_X86_NAME_PACKUSWB:
        case CDISASM_X86_NAME_PACKSSWB: width = 16, kind = PACK; break;
        case CDISASM_X86_NAME_PACKSSDW: width = 32, kind = PACK; break;
        case CDISASM_X86_NAME_PADDB:
        case CDISASM_X86_NAME_PSUBB:
        case CDISASM_X86_NAME_PMINUB:
        case CDISASM_X86_NAME_PMAXUB:
        case CDISASM_X86_NAME_PCMPEQB:
        case CDISASM_X86_NAME_PCMPGTB: width = 8; break;
        case CDISASM_X86_NAME_PADDW:
        case CDISASM_X86_NAME_PSUBW:
        case CDISASM_X86_NAME_PMULLW:
        case CDISASM_X86_NAME_PMINSW:
        case CDISASM_X86_NAME_PMAXSW:
        case CDISASM_X86_NAME_PCMPEQW:
        case CDISASM_X86_NAME_PCMPGTW: width = 16; break;
        case CDISASM_X86_NAME_PSLLW:
        case CDISASM_X86_NAME_PSRLW:
        case CDISASM_X86_NAME_PSRAW: width = 16, kind = SHIFT; break;
        case CDISASM_X86_NAME_PSHUFLW:
        case CDISASM_X86_NAME_PSHUFHW: width = 16, kind = SHUFFLE; break;
        case CDISASM_X86_NAME_PALIGNR:
        case CDISASM_X86_NAME_PSLLDQ: kind = ALIGN; break;
        case CDISASM_X86_NAME_ADDPD:
        case CDISASM_X86_NAME_SUBPD:
        case CDISASM_X86_NAME_MULPD:
        case CDISASM_X86_NAME_DIVPD: width = 64, kind = REAL; break;
        case CDISASM_X86_NAME_CVTTPS2DQ: width = 32, kind = WHOLE; break;
        case CDISASM_X86_NAME_CVTTPD2DQ: width = 64, kind = WHOLE; break;
        case CDISASM_X86_NAME_MOVSLDUP:
        case CDISASM_X86_NAME_MOVSHDUP: width = 32, kind = DOUBLED; break;
        default: return 0;
    }
    xdc_ir_id a[2], b[2], out[2], la[16], lb[16], lanes[16];
    if (to < 0) return -1;
    if (kind == ALIGN) {
        const bool left = name == CDISASM_X86_NAME_PSLLDQ; /* The bytes below are zero. */
        const cdisasm_opcode *by = p + (left ? 1 : 2);
        const xdc_ir_id zero = xdc_ir_constant(l->graph, 64, 0);
        if (d->operand_count != (left ? 2 : 3) || by->type != CDISASM_OPERAND_IMMEDIATE || !read_vector(l, p, a) || (!left && !read_vector(l, p + 1, b))) return -1;
        const unsigned count = by->imm & 0xff;
        const xdc_ir_id whole[4] = {left ? zero : b[0], left ? zero : b[1], a[0], a[1]};
        align_bytes(l, whole, left ? (count < 16 ? 16 - count : 0) : count < 32 ? count : 32, out);
        return write_vector(l, to, out) ? 1 : -1;
    }
    const unsigned count = 128 / width;
    if (kind == SHIFT || kind == SHUFFLE || kind == DOUBLED) {
        const cdisasm_opcode *by = p + d->operand_count - 1;
        if (d->operand_count != (kind == SHUFFLE ? 3 : 2) || (kind != DOUBLED && by->type != CDISASM_OPERAND_IMMEDIATE) || !read_vector(l, kind == SHIFT ? p : p + 1, a)) return -1;
        if (kind == DOUBLED) split_lanes(l, a, la);
        else split_small(l, a, width, la);
        const unsigned imm = by->imm & 0xff, first = name == CDISASM_X86_NAME_PSHUFHW ? 4 : 0;
        for (unsigned k = 0; k < count; k++)
            if (kind == DOUBLED) lanes[k] = la[name == CDISASM_X86_NAME_MOVSLDUP ? k & ~1u : k | 1];
            else if (kind == SHUFFLE) lanes[k] = k - first < 4 ? la[first + (imm >> 2 * (k - first) & 3)] : la[k];
            else if (imm > 15 && name != CDISASM_X86_NAME_PSRAW) lanes[k] = xdc_ir_constant(l->graph, 16, 0);
            else lanes[k] = binary(l, name == CDISASM_X86_NAME_PSLLW ? XDC_IR_SHL : name == CDISASM_X86_NAME_PSRLW ? XDC_IR_LSHR : XDC_IR_ASHR, 16, la[k], xdc_ir_constant(l->graph, 8, imm > 15 ? 15 : imm));
        if (kind == DOUBLED) join_lanes(l, lanes, out);
        else join_small(l, lanes, width, out);
        return write_vector(l, to, out) ? 1 : -1;
    }
    if (kind == WHOLE) {
        /* Each lane truncated to int32, as CVTTSS2SI and CVTTSD2SI do one. */
        if (d->operand_count != 2 || !read_vector(l, p + 1, b)) return -1;
        if (width == 32) split_lanes(l, b, lb);
        for (unsigned k = 0; k < count; k++) {
            if (k && caller_high(l, p + 1, d->address)) {
                for (; k < count; k++) lanes[k] = make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, k + 1);
                break;
            }
            xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, bitcast(l, width == 32 ? lb[k] : b[k], float_type(width))};
            xdc_ir_type type = integer(32);
            type.is_signed = true;
            xdc_ir_id result = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_I, type, args, 2, 1, origin(l, k)), after[] = {state, result};
            if (result == XDC_IR_NONE || !xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, k)))) return -1;
            lanes[k] = result;
        }
        for (unsigned k = count; k < 4; k++) lanes[k] = xdc_ir_constant(l->graph, 32, 0);
        join_lanes(l, lanes, out);
        return write_vector(l, to, out) ? 1 : -1;
    }
    if (d->operand_count != 2 || !read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
    if (kind == REAL) {
        const xdc_ir_op op = name == CDISASM_X86_NAME_ADDPD ? XDC_IR_FP_ADD : name == CDISASM_X86_NAME_SUBPD ? XDC_IR_FP_SUB : name == CDISASM_X86_NAME_MULPD ? XDC_IR_FP_MUL : XDC_IR_FP_DIV;
        for (unsigned h = 0; h < 2; h++) {
            xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, bitcast(l, a[h], float_type(64)), bitcast(l, b[h], float_type(64))};
            xdc_ir_id result = xdc_ir_make(l->graph, op, float_type(64), args, 3, 0, origin(l, h)), after[] = {state, result};
            if (result == XDC_IR_NONE || !xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, h)))) return -1;
            out[h] = bitcast(l, result, integer(64));
        }
        return write_vector(l, to, out) ? 1 : -1;
    }
    if (width == 32) split_lanes(l, a, la), split_lanes(l, b, lb);
    else split_small(l, a, width, la), split_small(l, b, width, lb);
    if (kind == LOW || kind == HIGH) {
        for (unsigned k = 0; k < count; k++) lanes[k] = (k & 1 ? lb : la)[k / 2 + (kind == HIGH ? count / 2 : 0)];
        if (width == 32) join_lanes(l, lanes, out);
        else join_small(l, lanes, width, out);
        return write_vector(l, to, out) ? 1 : -1;
    }
    if (kind == PACK) {
        /* Each signed lane at half its width, held at the ends of the range. */
        const unsigned half = width / 2;
        const bool natural = name == CDISASM_X86_NAME_PACKUSWB;
        const uint64_t mask = xdc_pc_width_mask(width), most = natural ? 0xff : (UINT64_C(1) << (half - 1)) - 1, least = natural ? 0 : mask - most;
        for (unsigned k = 0; k < 2 * count; k++) {
            const xdc_ir_id from = k < count ? la[k] : lb[k - count], top = xdc_ir_constant(l->graph, width, most), bottom = xdc_ir_constant(l->graph, width, least);
            xdc_ir_id below[] = {binary(l, XDC_IR_SLT, 1, top, from), top, from};
            xdc_ir_id held = make(l, XDC_IR_SELECT, width, below, 3, 0, 0);
            xdc_ir_id above[] = {binary(l, XDC_IR_SLT, 1, from, bottom), bottom, held};
            lanes[k] = resize(l, make(l, XDC_IR_SELECT, width, above, 3, 0, 0), width, half, false);
        }
        join_small(l, lanes, half, out);
        return write_vector(l, to, out) ? 1 : -1;
    }
    for (unsigned k = 0; k < count; k++) {
        const bool equal = name == CDISASM_X86_NAME_PCMPEQB || name == CDISASM_X86_NAME_PCMPEQW, greater = name == CDISASM_X86_NAME_PCMPGTB || name == CDISASM_X86_NAME_PCMPGTW;
        const bool natural = name == CDISASM_X86_NAME_PMINUB || name == CDISASM_X86_NAME_PMAXUB, maximum = name == CDISASM_X86_NAME_PMAXUB || name == CDISASM_X86_NAME_PMAXSW;
        if (equal || greater) {
            xdc_ir_id in[] = {equal ? binary(l, XDC_IR_EQ, 1, la[k], lb[k]) : binary(l, XDC_IR_SLT, 1, lb[k], la[k]), xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)), xdc_ir_constant(l->graph, width, 0)};
            lanes[k] = make(l, XDC_IR_SELECT, width, in, 3, 0, 0);
        } else if (natural || maximum || name == CDISASM_X86_NAME_PMINSW) {
            xdc_ir_id in[] = {binary(l, natural ? XDC_IR_ULT : XDC_IR_SLT, 1, maximum ? lb[k] : la[k], maximum ? la[k] : lb[k]), la[k], lb[k]};
            lanes[k] = make(l, XDC_IR_SELECT, width, in, 3, 0, 0);
        } else
            lanes[k] = binary(l, name == CDISASM_X86_NAME_PADDB || name == CDISASM_X86_NAME_PADDW ? XDC_IR_ADD : name == CDISASM_X86_NAME_PMULLW ? XDC_IR_MUL : XDC_IR_SUB, width, la[k], lb[k]);
    }
    join_small(l, lanes, width, out);
    return write_vector(l, to, out) ? 1 : -1;
}
static int msvc_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    int to = d->operand_count && p->type == CDISASM_OPERAND_REGISTER ? xmm_storage(p->reg) : -1;
    unsigned bits = d->operand_count ? p->size * 8u : 0;
    if (l->machine) return 0;
    const int selector = flat_segment(l);
    if (selector) return selector;
    switch (d->name_id) {
        case CDISASM_X86_NAME_BSWAP: {
            if (d->operand_count != 1 || (bits != 32 && bits != 64)) return -1;
            xdc_ir_id value = read_operand(l, p, bits), in[8];
            uint64_t offsets = 0;
            for (unsigned i = 0; i < bits / 8; i++) {
                in[i] = value;
                offsets |= (uint64_t)(bits / 8 - 1 - i) << (3 * i);
            }
            return write_operand(l, p, make(l, XDC_IR_BYTE_JOIN, bits, in, bits / 8, offsets, 0)) ? 1 : -1;
        }
        case CDISASM_X86_NAME_SAR: {
            /* Borland's signed halving: sar r,1; jns +3; adc r,0. */
            const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
            const uint8_t *c = l->input->code + next;
            cdisasm_instruction after;
            cdisasm_x86_decode_flags flags;
            unsigned width, shift;
            if (l->gpr != 32 || bits != 32 || p->type != CDISASM_OPERAND_REGISTER || d->operand_count < 2 || p[1].type != CDISASM_OPERAND_IMMEDIATE || p[1].imm != 1 ||
                next + 6 > l->input->code_size)
                return 0;
            for (unsigned i = 0; l->input->code_valid && i < 6; i++)
                if (!l->input->code_valid[next + i]) return 0;
            if (c[0] != 0x79 || c[1] != 3 || c[2] != 0x83 || (c[3] & 0xf8) != 0xd0 || c[4] || storage(l, p->reg, &width, &shift) != (c[3] & 7) || shift)
                return 0;
            if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 32, &flags) != CDISASM_STATUS_OK) return 0;
            size_t left = l->input->code_size - next - 5;
            if (!xdc_x86_decode(32, c + 5, left > 15 ? 15 : left, d->address + d->opcode_size + 5, &flags, &after) || (after.opcode_groups & CDISASM_GROUP_CONDITIONAL) ||
                condition_index(after.name_id) >= 0 || after.name_id == CDISASM_X86_NAME_ADC || after.name_id == CDISASM_X86_NAME_SBB)
                return 0;
            xdc_ir_id x = read_operand(l, p, 32);
            xdc_ir_id rounded = binary(l, XDC_IR_ADD, 32, x, binary(l, XDC_IR_LSHR, 32, x, xdc_ir_constant(l->graph, 32, 31)));
            /* The halved value on both paths: the branch and the carry add nothing. */
            return write_operand(l, p, binary(l, XDC_IR_ASHR, 32, rounded, xdc_ir_constant(l->graph, 32, 1))) && xdc_ir_write(l->graph, XDC_X64_CF, xdc_ir_constant(l->graph, 1, 0)) &&
                           xdc_ir_write(l->graph, XDC_X64_SF, xdc_ir_constant(l->graph, 1, 0))
                       ? 1
                       : -1;
        }
        case CDISASM_X86_NAME_SAHF: {
            static const struct { unsigned flag, bit; } map[] = {{XDC_X64_CF, 0}, {XDC_X64_PF, 2}, {XDC_X64_ZF, 6}, {XDC_X64_SF, 7}};
            if (l->x87_status && l->x87_status == d->address && l->x87_cc[0] != XDC_IR_NONE)
                return xdc_ir_write(l->graph, XDC_X64_CF, l->x87_cc[0]) && xdc_ir_write(l->graph, XDC_X64_PF, l->x87_cc[1]) && xdc_ir_write(l->graph, XDC_X64_ZF, l->x87_cc[2]) &&
                               xdc_ir_write(l->graph, XDC_X64_SF, xdc_ir_constant(l->graph, 1, 0))
                           ? 1
                           : -1;
            xdc_ir_id value = read_register(l, CDISASM_X86_REG_AH);
            for (unsigned i = 0; i < 4; i++)
                if (value == XDC_IR_NONE || !xdc_ir_write(l->graph, map[i].flag, make(l, XDC_IR_EXTRACT, 1, &value, 1, map[i].bit, 0))) return -1;
            return 1;
        }
        case CDISASM_X86_NAME_MOVSB:
        case CDISASM_X86_NAME_MOVSW:
        case CDISASM_X86_NAME_MOVSQ:
        case CDISASM_X86_NAME_MOVSD: {
            /* One step of a string copy, upwards as the ABI has it. */
            if (l->gpr == 64 && d->operand_count == 2 && p[0].type == CDISASM_OPERAND_MEMORY && p[1].type == CDISASM_OPERAND_MEMORY && !(d->opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE)) &&
                (p[0].base_reg != CDISASM_X86_REG_RDI || p[1].base_reg != CDISASM_X86_REG_RSI))
                return -1; /* Of 32-bit addresses. */
            if ((d->opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE)) || d->operand_count != 2 || p[0].type != CDISASM_OPERAND_MEMORY ||
                p[1].type != CDISASM_OPERAND_MEMORY)
                return d->operand_count == 2 && p[0].type == CDISASM_OPERAND_MEMORY && p[1].type == CDISASM_OPERAND_MEMORY && l->gpr != 64 ? -1 : 0; /* The repeated forms of x64 are met later. */
            if (l->gpr == 16 && (!l->es_data || bits > 16)) return -1; /* The destination is in ES. */
            cdisasm_opcode to_memory = p[0], from_memory = p[1]; /* Flat segments. */
            to_memory.segment_reg = from_memory.segment_reg = 0;
            if (!write_operand(l, &to_memory, read_operand(l, &from_memory, bits))) return -1;
            xdc_ir_id step = xdc_ir_constant(l->graph, l->gpr, bits / 8);
            return write_register(l, gp(l, 6), binary(l, XDC_IR_ADD, l->gpr, read_register(l, gp(l, 6)), step)) &&
                           write_register(l, gp(l, 7), binary(l, XDC_IR_ADD, l->gpr, read_register(l, gp(l, 7)), step))
                       ? 1
                       : -1;
        }
        case CDISASM_X86_NAME_STOSB:
        case CDISASM_X86_NAME_STOSW:
        case CDISASM_X86_NAME_STOSD:
        case CDISASM_X86_NAME_STOSQ: {
            /* One step of a string fill, upwards as the ABI has it. */
            const unsigned size = d->name_id == CDISASM_X86_NAME_STOSB ? 8 : d->name_id == CDISASM_X86_NAME_STOSW ? 16 : d->name_id == CDISASM_X86_NAME_STOSD ? 32 : 64;
            if (l->gpr == 16 || size > l->gpr || (d->opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE)) || !d->operand_count || p[0].type != CDISASM_OPERAND_MEMORY || p[0].size * 8u != size) return 0;
            cdisasm_opcode to_memory = p[0]; /* A flat segment. */
            to_memory.segment_reg = 0;
            return write_operand(l, &to_memory, resize(l, xdc_ir_read(l->graph, 0), l->gpr, size, false)) &&
                           write_register(l, gp(l, 7), binary(l, XDC_IR_ADD, l->gpr, read_register(l, gp(l, 7)), xdc_ir_constant(l->graph, l->gpr, size / 8)))
                       ? 1
                       : -1;
        }
        case CDISASM_X86_NAME_CMPSS:
        case CDISASM_X86_NAME_CMPSD: {
            /* A scalar compare writes all ones or zero over the low lane; the
             * predicate is a function of less, equal and unordered. The name is
             * also the string compare, which has two memory operands. */
            const unsigned width = d->name_id == CDISASM_X86_NAME_CMPSD ? 64 : 32;
            if (d->operand_count != 3 || to < 0 || p[2].type != CDISASM_OPERAND_IMMEDIATE || p[2].imm > 7) return d->operand_count == 3 ? -1 : 0;
            const unsigned kind = p[2].imm & 3;
            /* EQ, UNORD, NEQ and ORD are quiet; LT, LE, NLT and NLE signal. */
            xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, read_fp_operand(l, p, width), read_fp_operand(l, p + 1, width)};
            if (args[1] == XDC_IR_NONE || args[2] == XDC_IR_NONE) return -1;
            xdc_ir_id order = xdc_ir_make(l->graph, XDC_IR_FP_COMPARE, integer(8), args, 3, kind == 0 || kind == 3, origin(l, 0));
            if (order == XDC_IR_NONE) return -1;
            xdc_ir_id less = make(l, XDC_IR_EXTRACT, 1, &order, 1, 0, 0), unordered = make(l, XDC_IR_EXTRACT, 1, &order, 1, 1, 0);
            xdc_ir_id equal = make(l, XDC_IR_EXTRACT, 1, &order, 1, 2, 0), after[] = {state, order};
            /* As UCOMISD has it, less and equal are both set for unordered ones. */
            xdc_ir_id holds = kind == 3 ? unordered : binary(l, XDC_IR_AND, 1, invert(l, unordered), kind == 0 ? equal : kind == 1 ? less : binary(l, XDC_IR_OR, 1, less, equal));
            if (p[2].imm & 4) holds = invert(l, holds);
            xdc_ir_id in[] = {holds, xdc_ir_constant(l->graph, width, xdc_pc_width_mask(width)), xdc_ir_constant(l->graph, width, 0)};
            return xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0))) &&
                           write_xmm(l, p->reg, width, make(l, XDC_IR_SELECT, width, in, 3, 0, 0), false)
                       ? 1
                       : -1;
        }
        case CDISASM_X86_NAME_LAHF: {
            /* AH = SF:ZF:0:AF:0:PF:1:CF; AF is not modelled and stays undefined. */
            static const struct { unsigned flag, bit; } map[] = {{XDC_X64_CF, 0}, {XDC_X64_PF, 2}, {XDC_X64_ZF, 6}, {XDC_X64_SF, 7}};
            xdc_ir_id value = xdc_ir_constant(l->graph, 8, 2);
            for (unsigned i = 0; i < 4; i++) {
                xdc_ir_id in[] = {value, xdc_ir_read(l->graph, map[i].flag)};
                value = make(l, XDC_IR_INSERT, 8, in, 2, map[i].bit, 0);
            }
            xdc_ir_id af[] = {value, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0)};
            return write_register(l, CDISASM_X86_REG_AH, make(l, XDC_IR_INSERT, 8, af, 2, 4, 0)) ? 1 : -1;
        }
        case CDISASM_X86_NAME_SHLD:
        case CDISASM_X86_NAME_SHRD: {
            if (d->operand_count != 3 || (bits != 32 && bits != 64) || p[1].type != CDISASM_OPERAND_REGISTER) return -1;
            bool left = d->name_id == CDISASM_X86_NAME_SHLD;
            xdc_ir_id a = read_operand(l, p, bits), b = read_operand(l, p + 1, bits), count;
            if (p[2].type == CDISASM_OPERAND_IMMEDIATE) count = xdc_ir_constant(l->graph, 8, p[2].imm & (bits - 1));
            else count = binary(l, XDC_IR_AND, 8, read_operand(l, p + 2, 8), xdc_ir_constant(l->graph, 8, bits - 1));
            /* The other register moves by width - count, as one step and then
             * width - 1 - count, which stays in range for a zero count. */
            xdc_ir_op by = left ? XDC_IR_SHL : XDC_IR_LSHR, in = left ? XDC_IR_LSHR : XDC_IR_SHL;
            xdc_ir_id rest = binary(l, XDC_IR_XOR, 8, count, xdc_ir_constant(l->graph, 8, bits - 1));
            xdc_ir_id moved = binary(l, in, bits, binary(l, in, bits, b, xdc_ir_constant(l->graph, 8, 1)), rest);
            xdc_ir_id value = binary(l, XDC_IR_OR, bits, binary(l, by, bits, a, count), moved);
            for (unsigned f = XDC_X64_CF; f <= XDC_X64_PF; f++)
                if (!xdc_ir_write(l->graph, f, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, f))) return -1;
            return write_operand(l, p, value) ? 1 : -1;
        }
        case CDISASM_X86_NAME_XORPD:
            if (d->operand_count == 2 && to >= 0 && p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == p[1].reg)
                return write_xmm(l, p[0].reg, 64, xdc_ir_constant(l->graph, 64, 0), true) ? 1 : -1;
            /* fallthrough */
        case CDISASM_X86_NAME_XORPS:
        case CDISASM_X86_NAME_PXOR:
            if (p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == p[1].reg) return 0;
            /* fallthrough */
        case CDISASM_X86_NAME_ANDPD:
        case CDISASM_X86_NAME_ANDPS:
        case CDISASM_X86_NAME_ORPD:
        case CDISASM_X86_NAME_ORPS:
        case CDISASM_X86_NAME_PAND:
        case CDISASM_X86_NAME_POR: {
            xdc_ir_id a[2], b[2], out[2];
            if (d->operand_count != 2 || to < 0 || !read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
            const unsigned name = d->name_id;
            xdc_ir_op op = name == CDISASM_X86_NAME_XORPS || name == CDISASM_X86_NAME_XORPD || name == CDISASM_X86_NAME_PXOR   ? XDC_IR_XOR
                           : name == CDISASM_X86_NAME_ANDPS || name == CDISASM_X86_NAME_ANDPD || name == CDISASM_X86_NAME_PAND ? XDC_IR_AND
                                                                                                         : XDC_IR_OR;
            for (unsigned h = 0; h < 2; h++) out[h] = binary(l, op, 64, a[h], b[h]);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PINSRD: {
            if (d->operand_count != 3 || to < 0 || p[1].size != 4 ||
                (p[1].type != CDISASM_OPERAND_REGISTER && p[1].type != CDISASM_OPERAND_MEMORY) || p[2].type != CDISASM_OPERAND_IMMEDIATE)
                return -1;
            /* Only imm8[1:0] selects a lane. The other three dwords survive. */
            unsigned half = (unsigned)to + ((p[2].imm & 2) ? XDC_X64_XMM_HIGH0 - XDC_X64_XMM0 : 0);
            xdc_ir_id in[] = {xdc_ir_read(l->graph, half), read_operand(l, p + 1, 32)};
            if (in[0] == XDC_IR_NONE || in[1] == XDC_IR_NONE) return -1;
            return xdc_ir_write(l->graph, half, make(l, XDC_IR_INSERT, 64, in, 2, (p[2].imm & 1) * 32, 0)) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PSHUFD:
        case CDISASM_X86_NAME_SHUFPS: {
            xdc_ir_id a[2], b[2], la[4], lb[4], lanes[4], out[2];
            if (d->operand_count != 3 || to < 0 || p[2].type != CDISASM_OPERAND_IMMEDIATE || !read_vector(l, p + 1, b)) return -1;
            split_lanes(l, b, lb);
            if (d->name_id == CDISASM_X86_NAME_SHUFPS) {
                if (!read_vector(l, p, a)) return -1;
                split_lanes(l, a, la);
            } else memcpy(la, lb, sizeof(la));
            for (unsigned k = 0; k < 4; k++) lanes[k] = (k < 2 ? la : lb)[(p[2].imm >> (2 * k)) & 3];
            join_lanes(l, lanes, out);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PSRLDQ: {
            xdc_ir_id a[2], la[4], lanes[4], out[2];
            if (d->operand_count != 2 || to < 0 || p[1].type != CDISASM_OPERAND_IMMEDIATE || !read_vector(l, p, a)) return -1;
            if (p[1].imm & 3) {
                const xdc_ir_id zero = xdc_ir_constant(l->graph, 64, 0), whole[4] = {a[0], a[1], zero, zero};
                align_bytes(l, whole, (p[1].imm & 0xff) < 16 ? p[1].imm & 0xff : 16, out);
                return write_vector(l, to, out) ? 1 : -1;
            }
            split_lanes(l, a, la);
            for (unsigned k = 0; k < 4; k++) lanes[k] = k + p[1].imm / 4 < 4 ? la[k + p[1].imm / 4] : xdc_ir_constant(l->graph, 32, 0);
            join_lanes(l, lanes, out);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_MULPS:
        case CDISASM_X86_NAME_ADDPS:
        case CDISASM_X86_NAME_SUBPS: {
            xdc_ir_id a[2], b[2], la[4], lb[4], lanes[4], out[2];
            if (d->operand_count != 2 || to < 0 || !read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
            split_lanes(l, a, la);
            split_lanes(l, b, lb);
            for (unsigned k = 0; k < 4; k++) {
                xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, bitcast(l, la[k], float_type(32)), bitcast(l, lb[k], float_type(32))};
                xdc_ir_id result = xdc_ir_make(l->graph,
                                               d->name_id == CDISASM_X86_NAME_MULPS   ? XDC_IR_FP_MUL
                                               : d->name_id == CDISASM_X86_NAME_ADDPS ? XDC_IR_FP_ADD
                                                                                      : XDC_IR_FP_SUB,
                                               float_type(32), args, 3, 0, origin(l, k));
                xdc_ir_id after[] = {state, result};
                if (result == XDC_IR_NONE ||
                    !xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, k))))
                    return -1;
                lanes[k] = bitcast(l, result, integer(32));
            }
            join_lanes(l, lanes, out);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PANDN:
        case CDISASM_X86_NAME_ANDNPD:
        case CDISASM_X86_NAME_ANDNPS: {
            xdc_ir_id a[2], b[2], out[2];
            if (d->operand_count != 2 || to < 0 || !read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
            for (unsigned h = 0; h < 2; h++) out[h] = binary(l, XDC_IR_AND, 64, binary(l, XDC_IR_XOR, 64, a[h], xdc_ir_constant(l->graph, 64, UINT64_MAX)), b[h]);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PCMPEQD:
        case CDISASM_X86_NAME_PCMPGTD: {
            xdc_ir_id a[2], b[2], la[4], lb[4], lanes[4], out[2];
            const bool equal = d->name_id == CDISASM_X86_NAME_PCMPEQD;
            if (d->operand_count != 2 || to < 0) return -1;
            if (equal && p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == p[1].reg) {
                out[0] = out[1] = xdc_ir_constant(l->graph, 64, UINT64_MAX);
                return write_vector(l, to, out) ? 1 : -1;
            }
            if (!read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
            split_lanes(l, a, la);
            split_lanes(l, b, lb);
            for (unsigned k = 0; k < 4; k++) {
                xdc_ir_id in[] = {equal ? binary(l, XDC_IR_EQ, 1, la[k], lb[k]) : binary(l, XDC_IR_SLT, 1, lb[k], la[k]), xdc_ir_constant(l->graph, 32, UINT32_MAX),
                                  xdc_ir_constant(l->graph, 32, 0)};
                lanes[k] = make(l, XDC_IR_SELECT, 32, in, 3, 0, 0);
            }
            join_lanes(l, lanes, out);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_MOVDDUP:
        case CDISASM_X86_NAME_MOVLHPS:
        case CDISASM_X86_NAME_MOVHLPS:
        case CDISASM_X86_NAME_UNPCKLPD:
        case CDISASM_X86_NAME_UNPCKHPD:
        case CDISASM_X86_NAME_PUNPCKHQDQ:
        case CDISASM_X86_NAME_MOVLPS:
        case CDISASM_X86_NAME_MOVLPD:
        case CDISASM_X86_NAME_MOVHPS:
        case CDISASM_X86_NAME_MOVHPD: {
            /* Whole 64-bit halves change places; nothing is computed. */
            const unsigned name = d->name_id;
            const bool high = name == CDISASM_X86_NAME_MOVHPS || name == CDISASM_X86_NAME_MOVHPD, half = high || name == CDISASM_X86_NAME_MOVLPS || name == CDISASM_X86_NAME_MOVLPD;
            xdc_ir_id a[2], b[2] = {XDC_IR_NONE, XDC_IR_NONE}, out[2];
            if (d->operand_count != 2) return -1;
            if (half && p[0].type == CDISASM_OPERAND_MEMORY)
                return p[0].size == 8 && read_vector(l, p + 1, b) && write_operand(l, p, b[high]) ? 1 : -1;
            if (to < 0 || !read_vector(l, p, a)) return -1;
            if (p[1].type == CDISASM_OPERAND_MEMORY && p[1].size == 8) {
                if (!half && name != CDISASM_X86_NAME_MOVDDUP) return -1;
                b[0] = read_operand(l, p + 1, 64);
            } else if (half || !read_vector(l, p + 1, b)) return -1;
            out[0] = name == CDISASM_X86_NAME_MOVDDUP || (half && !high)                                     ? b[0]
                     : name == CDISASM_X86_NAME_MOVHLPS                                                      ? b[1]
                     : name == CDISASM_X86_NAME_UNPCKHPD || name == CDISASM_X86_NAME_PUNPCKHQDQ              ? a[1]
                                                                                                             : a[0];
            out[1] = name == CDISASM_X86_NAME_MOVHLPS || (half && !high)                                     ? a[1]
                     : name == CDISASM_X86_NAME_UNPCKHPD || name == CDISASM_X86_NAME_PUNPCKHQDQ              ? b[1]
                                                                                                             : b[0];
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PADDQ:
        case CDISASM_X86_NAME_PSUBQ:
        case CDISASM_X86_NAME_PMULUDQ: {
            xdc_ir_id a[2], b[2], out[2];
            if (d->operand_count != 2 || to < 0 || !read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
            for (unsigned h = 0; h < 2; h++) {
                if (d->name_id == CDISASM_X86_NAME_PMULUDQ) { /* The low dwords of each half, as a full product. */
                    a[h] = resize(l, resize(l, a[h], 64, 32, false), 32, 64, false);
                    b[h] = resize(l, resize(l, b[h], 64, 32, false), 32, 64, false);
                }
                out[h] = binary(l, d->name_id == CDISASM_X86_NAME_PADDQ ? XDC_IR_ADD : d->name_id == CDISASM_X86_NAME_PSUBQ ? XDC_IR_SUB : XDC_IR_MUL, 64, a[h], b[h]);
            }
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PSLLQ:
        case CDISASM_X86_NAME_PSRLQ:
        case CDISASM_X86_NAME_PSLLD:
        case CDISASM_X86_NAME_PSRLD:
        case CDISASM_X86_NAME_PSRAD: {
            /* Each lane by one count: the immediate or the whole low half of
             * the source. A count past the lane gives zero (PSRAD: the sign). */
            const bool wide = d->name_id == CDISASM_X86_NAME_PSLLQ || d->name_id == CDISASM_X86_NAME_PSRLQ, sign = d->name_id == CDISASM_X86_NAME_PSRAD;
            const unsigned width = wide ? 64 : 32;
            const xdc_ir_op op = sign ? XDC_IR_ASHR : d->name_id == CDISASM_X86_NAME_PSLLQ || d->name_id == CDISASM_X86_NAME_PSLLD ? XDC_IR_SHL : XDC_IR_LSHR;
            xdc_ir_id a[2], b[2], lanes[4], out[2], count, fits = XDC_IR_NONE;
            if (d->operand_count != 2 || to < 0 || !read_vector(l, p, a)) return -1;
            if (p[1].type == CDISASM_OPERAND_IMMEDIATE) {
                const unsigned by = p[1].imm & 0xff;
                count = xdc_ir_constant(l->graph, 8, by < width ? by : width - 1);
                if (by >= width) fits = xdc_ir_constant(l->graph, 1, 0);
            } else {
                if (!read_vector(l, p + 1, b)) return -1;
                fits = binary(l, XDC_IR_ULT, 1, b[0], xdc_ir_constant(l->graph, 64, width));
                count = binary(l, XDC_IR_AND, 8, resize(l, b[0], 64, 8, false), xdc_ir_constant(l->graph, 8, width - 1));
            }
            if (wide) lanes[0] = a[0], lanes[1] = a[1];
            else split_lanes(l, a, lanes);
            for (unsigned k = 0; k < (wide ? 2u : 4u); k++) {
                xdc_ir_id moved = binary(l, op, width, lanes[k], count);
                if (fits != XDC_IR_NONE) {
                    xdc_ir_id in[] = {fits, moved, sign ? binary(l, op, width, lanes[k], xdc_ir_constant(l->graph, 8, width - 1)) : xdc_ir_constant(l->graph, width, 0)};
                    moved = make(l, XDC_IR_SELECT, width, in, 3, 0, 0);
                }
                lanes[k] = moved;
            }
            if (wide) out[0] = lanes[0], out[1] = lanes[1];
            else join_lanes(l, lanes, out);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_PADDD:
        case CDISASM_X86_NAME_PSUBD:
        case CDISASM_X86_NAME_PMULLD:
        case CDISASM_X86_NAME_PMAXSD:
        case CDISASM_X86_NAME_PMINSD: {
            xdc_ir_id a[2], b[2], la[4], lb[4], lanes[4], out[2];
            if (d->operand_count != 2 || to < 0 || !read_vector(l, p, a) || !read_vector(l, p + 1, b)) return -1;
            split_lanes(l, a, la);
            split_lanes(l, b, lb);
            for (unsigned k = 0; k < 4; k++) {
                if (d->name_id == CDISASM_X86_NAME_PMAXSD || d->name_id == CDISASM_X86_NAME_PMINSD) {
                    bool maximum = d->name_id == CDISASM_X86_NAME_PMAXSD;
                    xdc_ir_id in[] = {binary(l, XDC_IR_SLT, 1, maximum ? lb[k] : la[k], maximum ? la[k] : lb[k]), la[k], lb[k]};
                    lanes[k] = make(l, XDC_IR_SELECT, 32, in, 3, 0, 0);
                } else
                    lanes[k] = binary(l, d->name_id == CDISASM_X86_NAME_PADDD ? XDC_IR_ADD : d->name_id == CDISASM_X86_NAME_PSUBD ? XDC_IR_SUB : XDC_IR_MUL, 32, la[k], lb[k]);
            }
            join_lanes(l, lanes, out);
            return write_vector(l, to, out) ? 1 : -1;
        }
        case CDISASM_X86_NAME_MAXSD:
        case CDISASM_X86_NAME_MINSD:
        case CDISASM_X86_NAME_MAXSS:
        case CDISASM_X86_NAME_MINSS: {
            bool maximum = d->name_id == CDISASM_X86_NAME_MAXSD || d->name_id == CDISASM_X86_NAME_MAXSS;
            unsigned width = d->name_id == CDISASM_X86_NAME_MAXSD || d->name_id == CDISASM_X86_NAME_MINSD ? 64 : 32;
            if (d->operand_count != 2 || to < 0) return -1;
            xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), a = read_fp_operand(l, p, width), b = read_fp_operand(l, p + 1, width);
            /* a > b ? a : b (or <), the second operand for unordered or equal
             * ones: "b < a" is the ordered less with the operands exchanged. */
            xdc_ir_id args[] = {state, maximum ? b : a, maximum ? a : b};
            xdc_ir_id order = xdc_ir_make(l->graph, XDC_IR_FP_COMPARE, integer(8), args, 3, 0, origin(l, 0));
            if (order == XDC_IR_NONE) return -1;
            xdc_ir_id less = make(l, XDC_IR_EXTRACT, 1, &order, 1, 0, 0), unordered = make(l, XDC_IR_EXTRACT, 1, &order, 1, 1, 0), after[] = {state, order};
            xdc_ir_id ordered = binary(l, XDC_IR_XOR, 1, unordered, xdc_ir_constant(l->graph, 1, 1));
            xdc_ir_id in[] = {binary(l, XDC_IR_AND, 1, less, ordered), bitcast(l, a, integer(width)), bitcast(l, b, integer(width))};
            return xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0))) &&
                           write_xmm(l, p->reg, width, make(l, XDC_IR_SELECT, width, in, 3, 0, 0), false)
                       ? 1
                       : -1;
        }
        default: return small_lanes(l);
    }
}
/* CVTT converts independently of MXCSR rounding control, but consumes and
 * updates the same exception environment. Invalid conversion and masked
 * integer-indefinite results belong to the helper, never a host C cast. */
static bool float_to_integer_sse(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    unsigned bits, shift;
    if (d->operand_count != 2 || p[0].type != CDISASM_OPERAND_REGISTER || storage(l, p[0].reg, &bits, &shift) < 0 || shift || (bits != 32 && bits != 64)) return false;
    unsigned from = d->name_id == CDISASM_X86_NAME_CVTTSS2SI ? 32 : 64;
    xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, read_fp_operand(l, p + 1, from)};
    xdc_ir_type result_type = integer(bits);
    result_type.is_signed = true;
    xdc_ir_id result = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_I, result_type, args, 2, 1, origin(l, 0)), after[] = {state, result};
    return result != XDC_IR_NONE && write_register(l, p[0].reg, result) &&
           xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0)));
}
static bool compare_sse(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    if (d->operand_count != 2 || p->type != CDISASM_OPERAND_REGISTER || xmm_storage(p->reg) < 0) return false;
    unsigned bits = d->name_id == CDISASM_X86_NAME_COMISS || d->name_id == CDISASM_X86_NAME_UCOMISS ? 32 : 64;
    unsigned unordered = d->name_id == CDISASM_X86_NAME_UCOMISS || d->name_id == CDISASM_X86_NAME_UCOMISD;
    xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, read_fp_operand(l, p, bits), read_fp_operand(l, p + 1, bits)};
    xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_FP_COMPARE, integer(8), args, 3, unordered, origin(l, 0));
    if (value == XDC_IR_NONE) return false;
    xdc_ir_id after[] = {state, value};
    return xdc_ir_write(l->graph, XDC_X64_CF, make(l, XDC_IR_EXTRACT, 1, &value, 1, 0, 0)) &&
           xdc_ir_write(l->graph, XDC_X64_PF, make(l, XDC_IR_EXTRACT, 1, &value, 1, 1, 0)) &&
           xdc_ir_write(l->graph, XDC_X64_ZF, make(l, XDC_IR_EXTRACT, 1, &value, 1, 2, 0)) && xdc_ir_write(l->graph, XDC_X64_OF, xdc_ir_constant(l->graph, 1, 0)) &&
           xdc_ir_write(l->graph, XDC_X64_SF, xdc_ir_constant(l->graph, 1, 0)) &&
           xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0)));
}
/* Packed bitwise memory operands read a complete aligned 128-bit object.
 * Until vector storage exists, only immutable fully mapped operands can be
 * projected to low64; a missing or dynamic upper half is not ignored. */
static xdc_ir_id immutable_vector_low(x64_lifter *l, const cdisasm_opcode *p)
{
    uint64_t halves[2];
    return immutable_vector(l, p, halves) ? xdc_ir_constant(l->graph, 64, halves[0]) : XDC_IR_NONE;
}
static unsigned immutable_vector(x64_lifter *l, const cdisasm_opcode *p, uint64_t halves[2])
{
    if (p->type != CDISASM_OPERAND_MEMORY || p->segment_reg || p->index_reg || (p->base_reg && p->base_reg != CDISASM_X86_REG_RIP)) return 0;
    uint64_t at = p->imm;
    if (p->base_reg == CDISASM_X86_REG_RIP) at += l->instruction->address + l->instruction->opcode_size;
    if ((at & 15) || at > UINT64_MAX - 15) return 0;
    halves[0] = halves[1] = 0;
    for (unsigned byte = 0; byte < 16; byte++) {
        bool found = false;
        for (size_t i = 0; i < l->input->readonly_count; i++) {
            const xxdecompiler_pseudoc_readonly *r = l->input->readonly_regions + i;
            if (at + byte >= r->address && at + byte - r->address < r->size) {
                halves[byte / 8] |= (uint64_t)r->data[(size_t)(at + byte - r->address)] << (byte % 8 * 8);
                found = true;
                break;
            }
        }
        if (!found) return 0;
    }
    return 1;
}
static xdc_ir_id invert(x64_lifter *l, xdc_ir_id value)
{
    return binary(l, XDC_IR_XOR, 1, value, xdc_ir_constant(l->graph, 1, 1));
}
/* The five flags an integer operation defines, in register order CF, ZF, SF,
 * OF, PF. `defined` selects the ones this instruction writes: a flag the
 * manual calls unaffected is left out, so its previous definition stands,
 * which is what INC and DEC do to the carry. */
#define X64_FLAG_CF 1u
#define X64_FLAG_OF 8u
#define X64_FLAG_ALL 0x1fu
static bool flags_defined(x64_lifter *l, xdc_ir_id a, xdc_ir_id b, xdc_ir_id result, unsigned bits, int arithmetic, unsigned defined)
{
    xdc_ir_id out[5];
    out[0] = arithmetic ? binary(l, arithmetic < 0 ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY, 1, a, b) : xdc_ir_constant(l->graph, 1, 0);
    out[1] = binary(l, XDC_IR_EQ, 1, result, xdc_ir_constant(l->graph, bits, 0));
    out[2] = make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 1, 0);
    out[3] = arithmetic ? binary(l, arithmetic < 0 ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW, 1, a, b) : xdc_ir_constant(l->graph, 1, 0);
    out[4] = xdc_ir_constant(l->graph, 1, 1);
    for (unsigned i = 0; i < 8; i++) out[4] = binary(l, XDC_IR_XOR, 1, out[4], make(l, XDC_IR_EXTRACT, 1, &result, 1, i, 0));
    for (unsigned i = 0; i < 5; i++)
        if ((defined >> i) & 1u)
            if (!xdc_ir_write(l->graph, XDC_X64_CF + i, out[i])) return false;
    return true;
}
static bool flags(x64_lifter *l, xdc_ir_id a, xdc_ir_id b, xdc_ir_id result, unsigned bits, int arithmetic)
{
    return flags_defined(l, a, b, result, bits, arithmetic, X64_FLAG_ALL);
}
#include "xxdecompiler_pseudoc_x64_intrinsic.h"
static int condition_index(unsigned name)
{
    switch (name) {
        case CDISASM_X86_NAME_JA:
        case CDISASM_X86_NAME_SETA:
        case CDISASM_X86_NAME_CMOVA: return 0;
        case CDISASM_X86_NAME_JAE:
        case CDISASM_X86_NAME_SETAE:
        case CDISASM_X86_NAME_CMOVAE: return 1;
        case CDISASM_X86_NAME_JB:
        case CDISASM_X86_NAME_SETB:
        case CDISASM_X86_NAME_CMOVB: return 2;
        case CDISASM_X86_NAME_JBE:
        case CDISASM_X86_NAME_SETBE:
        case CDISASM_X86_NAME_CMOVBE: return 3;
        case CDISASM_X86_NAME_JE:
        case CDISASM_X86_NAME_SETE:
        case CDISASM_X86_NAME_CMOVE: return 4;
        case CDISASM_X86_NAME_JG:
        case CDISASM_X86_NAME_SETG:
        case CDISASM_X86_NAME_CMOVG: return 5;
        case CDISASM_X86_NAME_JGE:
        case CDISASM_X86_NAME_SETGE:
        case CDISASM_X86_NAME_CMOVGE: return 6;
        case CDISASM_X86_NAME_JL:
        case CDISASM_X86_NAME_SETL:
        case CDISASM_X86_NAME_CMOVL: return 7;
        case CDISASM_X86_NAME_JLE:
        case CDISASM_X86_NAME_SETLE:
        case CDISASM_X86_NAME_CMOVLE: return 8;
        case CDISASM_X86_NAME_JNE:
        case CDISASM_X86_NAME_SETNE:
        case CDISASM_X86_NAME_CMOVNE: return 9;
        case CDISASM_X86_NAME_JNO:
        case CDISASM_X86_NAME_SETNO:
        case CDISASM_X86_NAME_CMOVNO: return 10;
        case CDISASM_X86_NAME_JNP:
        case CDISASM_X86_NAME_SETNP:
        case CDISASM_X86_NAME_CMOVNP: return 11;
        case CDISASM_X86_NAME_JNS:
        case CDISASM_X86_NAME_SETNS:
        case CDISASM_X86_NAME_CMOVNS: return 12;
        case CDISASM_X86_NAME_JO:
        case CDISASM_X86_NAME_SETO:
        case CDISASM_X86_NAME_CMOVO: return 13;
        case CDISASM_X86_NAME_JP:
        case CDISASM_X86_NAME_SETP:
        case CDISASM_X86_NAME_CMOVP: return 14;
        case CDISASM_X86_NAME_JS:
        case CDISASM_X86_NAME_SETS:
        case CDISASM_X86_NAME_CMOVS: return 15;
        default: return -1;
    }
}
static const cdisasm_instruction *opposite_move(const x64_lifter *l, const cdisasm_instruction *d)
{
    static const signed char opposite[] = {3, 2, 1, 0, 9, 8, 7, 6, 5, 4, 13, 14, 15, 10, 11, 12};
    const cdisasm_instruction *first = NULL;
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *other = l->instructions + i;
        if (other->address + other->opcode_size == d->address) first = other;
        if (!(other->opcode_groups & CDISASM_GROUP_JUMP)) continue;
        /* Nothing may jump between the two. */
        if (!other->operand_count || other->opcode[0].type == CDISASM_OPERAND_REGISTER || other->opcode[0].type == CDISASM_OPERAND_MEMORY) return NULL;
        if (((other->opcode[0].flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? other->opcode[0].address : other->opcode[0].imm) == d->address) return NULL;
    }
    if (!first || first->operand_count != 2 || (first->opcode_groups & CDISASM_GROUP_JUMP) || condition_index(first->name_id) < 0 ||
        opposite[condition_index(first->name_id)] != condition_index(d->name_id) || first->opcode[0].reg != d->opcode[0].reg ||
        first->opcode[1].type != CDISASM_OPERAND_REGISTER || d->opcode[1].type != CDISASM_OPERAND_REGISTER)
        return NULL;
    unsigned bits, shift;
    const int target = storage(l, d->opcode[0].reg, &bits, &shift);
    return target < 0 || storage(l, d->opcode[1].reg, &bits, &shift) == target || storage(l, first->opcode[1].reg, &bits, &shift) == target ? NULL : first;
}
static xdc_ir_id condition(x64_lifter *l, int index)
{
    xdc_ir_id c = xdc_ir_read(l->graph, XDC_X64_CF), z = xdc_ir_read(l->graph, XDC_X64_ZF), s = xdc_ir_read(l->graph, XDC_X64_SF);
    xdc_ir_id o = xdc_ir_read(l->graph, XDC_X64_OF), p = xdc_ir_read(l->graph, XDC_X64_PF);
    switch (index) {
        case 0: return binary(l, XDC_IR_AND, 1, invert(l, c), invert(l, z));
        case 1: return invert(l, c);
        case 2: return c;
        case 3: return binary(l, XDC_IR_OR, 1, c, z);
        case 4: return z;
        case 5: return binary(l, XDC_IR_AND, 1, invert(l, z), binary(l, XDC_IR_EQ, 1, s, o));
        case 6: return binary(l, XDC_IR_EQ, 1, s, o);
        case 7: return binary(l, XDC_IR_NE, 1, s, o);
        case 8: return binary(l, XDC_IR_OR, 1, z, binary(l, XDC_IR_NE, 1, s, o));
        case 9: return invert(l, z);
        case 10: return invert(l, o);
        case 11: return invert(l, p);
        case 12: return invert(l, s);
        case 13: return o;
        case 14: return p;
        case 15: return s;
        default: return XDC_IR_NONE;
    }
}
static const xdc_x64_callee *callee_at(const x64_lifter *l, uint64_t target)
{
    for (size_t i = 0; i < l->input->callee_count; i++)
        if (l->input->callees[i].address == target) return l->input->callees + i;
    return NULL;
}
static bool direct_target(const cdisasm_instruction *d, uint64_t *target)
{
    if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) return false;
    *target = d->opcode[0].imm;
    return true;
}
static bool real_byte_push(const x64_lifter *l)
{
    const cdisasm_instruction *push = l->instruction;
    const xdc_x64_input *o = l->original;
    if (l->gpr != 16 || !l->input->c_division) return false;
    if (l->machine || !o->image_code || l->origin_address || push->opcode[0].type != CDISASM_OPERAND_REGISTER || push->opcode[0].reg != CDISASM_X86_REG_AX ||
        l->half[0][0] == XDC_IR_NONE || l->half[0][1] != XDC_IR_NONE || l->graph->nodes[l->half[0][0]].op != XDC_IR_LOAD) return false;
    const uint64_t at = push->address + push->opcode_size - l->input->address;
    if (at >= l->input->code_size || l->map[at] == XDC_IR_NONE || !l->x87_carry[at]) return false;
    const cdisasm_instruction *call = l->instructions + l->map[at];
    uint64_t target;
    if (call->name_id != CDISASM_X86_NAME_CALL || !direct_target(call, &target) || dest_override(l, call->address)) return false;
    const xdc_x64_callee *c = callee_at(l, target);
    if (!c || c->variadic || c->stack_pop || c->parameter_count != 1 || c->parameters[0].reg != 64 || c->parameters[0].structure16_bytes ||
        c->parameters[0].type.kind != XDC_IR_INTEGER || c->parameters[0].type.bits != 16) return false;
    const xdc_x86_image image = {o->image_code, o->image_valid, o->image_size, o->image_address, 16, false, false, false, o->segment_base, .dos_fp_emulator = o->dos_fp_emulator, .cache = o->cache};
    return xdc_x86_byte_argument16(&image, call->address, target);
}
/* x86-32: a register pushed for a direct call, with no intervening
 * access to its slot. Only the bits the callee reads need a value
 * when the slot is discarded at the call or immediately after it. */
static bool pushed_argument_bits(const x64_lifter *l, unsigned *bits)
{
    const cdisasm_instruction *q = l->instruction;
    uint32_t above = 0; /* Bytes on the stack above the word. */
    if (l->gpr != 32 || q->operand_count != 1 || q->opcode[0].type != CDISASM_OPERAND_REGISTER || q->opcode[0].reg == CDISASM_X86_REG_ESP) return false;
    for (unsigned steps = 0; steps < 64; steps++) {
        const uint64_t at = q->address + q->opcode_size - l->input->address;
        if (at >= l->input->code_size || l->map[at] == UINT32_MAX) return false;
        q = l->instructions + l->map[at];
        for (unsigned k = 0; k < q->operand_count; k++) {
            const cdisasm_opcode *o = q->opcode + k;
            const bool sp = o->type == CDISASM_OPERAND_REGISTER && (o->reg == CDISASM_X86_REG_ESP || o->reg == CDISASM_X86_REG_SP);
            if (sp && !(k == 0 && (q->name_id == CDISASM_X86_NAME_ADD || q->name_id == CDISASM_X86_NAME_SUB) && q->opcode[1].type == CDISASM_OPERAND_IMMEDIATE)) return false;
            if (o->type == CDISASM_OPERAND_MEMORY && (o->index_reg == CDISASM_X86_REG_ESP ||
                (o->base_reg == CDISASM_X86_REG_ESP && (o->index_reg || (int32_t)o->imm < (int32_t)above + 4)))) return false;
        }
        if (q->name_id == CDISASM_X86_NAME_PUSH && !(q->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) above += 4;
        else if (q->name_id == CDISASM_X86_NAME_POP && !(q->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) {
            if (!above) return false;
            above -= 4;
        } else if (q->name_id == CDISASM_X86_NAME_ADD && q->opcode[0].type == CDISASM_OPERAND_REGISTER && q->opcode[0].reg == CDISASM_X86_REG_ESP) {
            if (q->opcode[1].imm > above) return false;
            above -= (uint32_t)q->opcode[1].imm;
        } else if (q->name_id == CDISASM_X86_NAME_SUB && q->opcode[0].type == CDISASM_OPERAND_REGISTER && q->opcode[0].reg == CDISASM_X86_REG_ESP) {
            if (q->opcode[1].imm > 4096) return false;
            above += (uint32_t)q->opcode[1].imm;
        } else if (q->name_id == CDISASM_X86_NAME_CALL) {
            uint64_t target = 0;
            const xdc_x64_callee *const c = direct_target(q, &target) ? callee_at(l, target) : NULL;
            if (!c || c->variadic) return false;
            for (size_t i = 0; i < c->parameter_count; i++) {
                const xdc_x64_parameter *p = c->parameters + i;
                if (p->reg != 64 + above / 4) continue;
                if ((above & 3) || p->type.kind != XDC_IR_INTEGER) return false;
                *bits = p->unread && l->input->zero_unread ? 0 : p->type.bits;
                if (*bits != 0 && *bits != 8 && *bits != 16) return false;
                if (c->stack_pop > above) return true;
                const uint64_t next = at + q->opcode_size;
                if (c->stack_pop || next >= l->input->code_size || l->map[next] == UINT32_MAX) return false;
                const cdisasm_instruction *add = l->instructions + l->map[next];
                return add->name_id == CDISASM_X86_NAME_ADD && add->operand_count == 2 && add->opcode[0].type == CDISASM_OPERAND_REGISTER &&
                       add->opcode[0].reg == CDISASM_X86_REG_ESP && add->opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (int32_t)add->opcode[1].imm >= (int32_t)above + 4;
            }
            if (c->stack_pop > above) return false;
            above -= c->stack_pop;
        } else if ((q->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CONDITIONAL)) || q->name_id == CDISASM_X86_NAME_RET || q->name_id == CDISASM_X86_NAME_LEAVE || q->name_id == CDISASM_X86_NAME_ENTER ||
                   q->name_id == CDISASM_X86_NAME_PUSHFD || q->name_id == CDISASM_X86_NAME_POPFD || q->name_id == CDISASM_X86_NAME_PUSH || q->name_id == CDISASM_X86_NAME_POP)
            return false;
    }
    return false;
}
/* The compiler's own helper this instruction calls or jumps to, by the bytes
 * there, or 0: a call in code another function shares has no prototype. */
static unsigned helper_call(const x64_lifter *l, const cdisasm_instruction *d)
{
    const xdc_x64_input *o = l->original;
    uint64_t target;
    if (l->gpr != 32 || l->machine || !l->input->c_division || !o->image_code || (d->name_id != CDISASM_X86_NAME_CALL && d->name_id != CDISASM_X86_NAME_JMP) || !direct_target(d, &target)) return 0;
    const xdc_x86_image image = {o->image_code, o->image_valid, o->image_size, o->image_address, 32, false, false, false, 0, .cache = o->cache};
    return xdc_x86_runtime_helper(&image, target);
}
/* Its kind where it is a conversion (__ftol). */
static unsigned truncation_call(const x64_lifter *l, const cdisasm_instruction *d)
{
    const unsigned kind = helper_call(l, d);
    return xdc_x86_truncation_helper(kind) ? kind : 0;
}
/* A jump to a helper that returns for this function. */
static bool truncation_tail(const x64_lifter *l, const cdisasm_instruction *d)
{
    if (d->name_id != CDISASM_X86_NAME_JMP) return false;
    const unsigned kind = helper_call(l, d);
    return xdc_x86_truncation_helper(kind) || (xdc_x86_wide_helper(kind) && !(kind & XDC_X86_HELPER32_STACK));
}
static bool x87_after(x64_lifter *, xdc_ir_id, xdc_ir_id);
static bool x87_pop(x64_lifter *);
/* ST0 or XMM0 truncated into EDX:EAX, or EAX alone. */
static bool truncation(x64_lifter *l, unsigned kind)
{
    const bool xmm = kind == XDC_X86_HELPER_DTOL3;
    if (!xmm && !l->x87_depth) return false;
    const unsigned bits = kind == XDC_X86_HELPER_FTOL32 ? 32 : 64;
    xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), xmm ? bitcast(l, xdc_ir_read(l->graph, XDC_X64_XMM0), float_type(64)) : l->x87[0]};
    xdc_ir_type whole = integer(bits);
    whole.is_signed = true;
    xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_I, whole, args, 2, 1, origin(l, 0));
    if (value == XDC_IR_NONE || !x87_after(l, args[0], value) || (!xmm && !x87_pop(l))) return false;
    if (xmm && (!xdc_ir_write(l->graph, XDC_X64_XMM0, make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, XDC_X64_XMM0)) ||
                !xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0, make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, XDC_X64_XMM_HIGH0)))) return false;
    xdc_ir_id high = bits == 64 ? resize(l, binary(l, XDC_IR_LSHR, 64, value, xdc_ir_constant(l->graph, 8, 32)), 64, 32, false) : make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 2);
    if (!xdc_ir_write(l->graph, 0, bits == 64 ? resize(l, value, 64, 32, false) : value) || !xdc_ir_write(l->graph, 2, high) ||
        (kind != XDC_X86_HELPER_FTOL_ECX && !xdc_ir_write(l->graph, 1, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 1))))
        return false;
    static const unsigned status[] = {XDC_X64_CF, XDC_X64_PF, XDC_X64_ZF, XDC_X64_SF, XDC_X64_OF};
    for (unsigned i = 0; i < sizeof(status) / sizeof(*status); i++)
        if (!xdc_ir_write(l->graph, status[i], make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, status[i]))) return false;
    return true;
}
static xdc_ir_id wide_pair(x64_lifter *l, unsigned low, unsigned high)
{
    xdc_ir_id in[] = {resize(l, xdc_ir_read(l->graph, low), 32, 64, false), xdc_ir_read(l->graph, high)};
    return make(l, XDC_IR_INSERT, 64, in, 2, 32, 0);
}
static bool wide_write(x64_lifter *l, unsigned low, unsigned high, xdc_ir_id value)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, low, resize(l, value, 64, 32, false)) &&
           xdc_ir_write(l->graph, high, resize(l, binary(l, XDC_IR_LSHR, 64, value, xdc_ir_constant(l->graph, 8, 32)), 64, 32, false));
}
/* A 64-bit routine of the compiler's library, known by its exact bytes, as
 * the operation it performs. A count of 128 or more in CL is undefined in C;
 * a division's conditions are the source program's own, as for IDIV. */
static bool wide_helper(x64_lifter *l, unsigned helper)
{
    xdc_ir_graph *g = l->graph;
    const unsigned kind = helper & 0xff, lost = helper >> 8 & 0xff;
    const bool stack = (helper & XDC_X86_HELPER32_STACK) != 0;
    const bool stacked_pair = (helper & XDC_X86_HELPER32_STACK_PAIR) != 0;
    xdc_ir_id first = stacked_pair ? XDC_IR_NONE : wide_pair(l, 0, 2);
    xdc_ir_id result = XDC_IR_NONE, remainder = XDC_IR_NONE;
    if (kind == XDC_X86_HELPER32_SHL || kind == XDC_X86_HELPER32_LSHR || kind == XDC_X86_HELPER32_ASHR) {
        const unsigned op = kind == XDC_X86_HELPER32_SHL ? XDC_IR_SHL : kind == XDC_X86_HELPER32_LSHR ? XDC_IR_LSHR : XDC_IR_ASHR;
        const bool modulo = (helper & XDC_X86_HELPER32_COUNT_BL) != 0;
        xdc_ir_id amount = resize(l, xdc_ir_read(g, modulo ? 3 : 1), 32, 8, false);
        if (modulo) result = binary(l, op, 64, first, binary(l, XDC_IR_AND, 8, amount, xdc_ir_constant(g, 8, 63)));
        else {
            const xdc_ir_id beyond = op == XDC_IR_ASHR ? binary(l, XDC_IR_ASHR, 64, first, xdc_ir_constant(g, 8, 63)) : xdc_ir_constant(g, 64, 0);
            xdc_ir_id in[] = {binary(l, XDC_IR_ULT, 1, amount, xdc_ir_constant(g, 8, 64)), binary(l, op, 64, first, binary(l, XDC_IR_AND, 8, amount, xdc_ir_constant(g, 8, 63))), beyond};
            result = make(l, XDC_IR_SELECT, 64, in, 3, 0, 0);
        }
    } else {
        xdc_ir_id second;
        if (stack) {
            xdc_ir_id in[] = {xdc_ir_read(g, XDC_X64_MEMORY), xdc_ir_read(g, XDC_X64_SP)};
            if (stacked_pair) {
                first = make(l, XDC_IR_LOAD, 64, in, 2, 0, 0);
                if (first == XDC_IR_NONE) return false;
                g->nodes[first].effects = XDC_IR_EFFECT_READ;
                in[1] = binary(l, XDC_IR_ADD, 32, in[1], xdc_ir_constant(g, 32, 8));
            }
            second = make(l, XDC_IR_LOAD, 64, in, 2, 0, 0);
            if (second == XDC_IR_NONE) return false;
            g->nodes[second].effects = XDC_IR_EFFECT_READ;
        } else second = wide_pair(l, 3, 1);
        if (kind == XDC_X86_HELPER32_MUL) result = binary(l, XDC_IR_MUL, 64, first, second);
        else {
            const bool is_signed = kind == XDC_X86_HELPER32_SDIV || kind == XDC_X86_HELPER32_SREM;
            xdc_ir_id pair[] = {first, second};
            const xdc_ir_id quotient = make(l, is_signed ? XDC_IR_SDIV : XDC_IR_UDIV, 64, pair, 2, is_signed, 0);
            remainder = binary(l, XDC_IR_SUB, 64, first, binary(l, XDC_IR_MUL, 64, quotient, second));
            if (quotient == XDC_IR_NONE || remainder == XDC_IR_NONE) return false;
            result = kind == XDC_X86_HELPER32_SREM || kind == XDC_X86_HELPER32_UREM ? remainder : quotient;
        }
    }
    if (result == XDC_IR_NONE) return false;
    for (unsigned i = 0; i < 4; i++)
        if ((lost >> i & 1) && !xdc_ir_write(g, i, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, i))) return false;
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(g, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
    const bool bc = (helper & XDC_X86_HELPER32_REMAINDER_BC) != 0;
    if ((helper & XDC_X86_HELPER32_REMAINDER) && !wide_write(l, bc ? 1 : 3, bc ? 3 : 1, remainder)) return false;
    if (stack && !(helper & XDC_X86_HELPER32_CALLER_POP) && !xdc_ir_write(g, XDC_X64_SP, binary(l, XDC_IR_ADD, 32, xdc_ir_read(g, XDC_X64_SP), xdc_ir_constant(g, 32, stacked_pair ? 16 : 8)))) return false;
    return wide_write(l, 0, 2, result);
}
static bool call_return_at(const x64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->input->call_return_count; i++)
        if (l->input->call_returns[i] == address) return true;
    return false;
}
/* A call at the end of the function's code, behind which another one begins. */
static bool call_ends_at(const x64_lifter *l, const cdisasm_instruction *d)
{
    return l->gpr == 64 && d->name_id == CDISASM_X86_NAME_CALL && l->input->code_valid &&
           xdc_x86_call_ends(l->input->code, l->input->code_valid, l->input->code_size, (size_t)(d->address - l->input->address) + d->opcode_size);
}
static bool return_value(x64_lifter *l)
{
    xdc_ir_type type = l->input->return_type;
    if (l->gpr == 32 && l->return_count < 64 && l->instruction->name_id == CDISASM_X86_NAME_RET) {
        l->returns[l->return_count].address = l->instruction->address;
        l->returns[l->return_count++].value = xdc_ir_read(l->graph, XDC_X64_SP);
    }
    if ((l->gpr != 64 || type.bits == 80) && type.kind == XDC_IR_FLOAT && !l->input->xmm_result) {
        /* The caller reads ST0. The register holds the 80-bit value; the C
         * result type narrows it, which the narrowing's own rounding states. */
        if (l->x87_depth != 1) return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "x87 stack depth at return is not 1", l->instruction->address);
        xdc_ir_id wide = l->x87[0];
        if (type.bits == 80) return xdc_ir_return(l->graph, wide);
        const xdc_ir_node *n = l->graph->nodes + wide;
        if (n->op == XDC_IR_FP_F_TO_F && n->input_count == 2 && l->graph->nodes[n->inputs[1]].type.bits == type.bits) return xdc_ir_return(l->graph, n->inputs[1]);
        xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), wide};
        xdc_ir_id narrow = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_F, type, args, 2, 0, origin(l, 0)), after[] = {args[0], narrow};
        return narrow != XDC_IR_NONE &&
               xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0))) &&
               xdc_ir_return(l->graph, narrow);
    }
    if (l->gpr != 64 && type.bits == l->gpr * 2) {
        /* EDX:EAX, or DX:AX in real mode. */
        xdc_ir_id in[] = {resize(l, xdc_ir_read(l->graph, 0), l->gpr, l->gpr * 2, false), xdc_ir_read(l->graph, 2)};
        return xdc_ir_return(l->graph, make(l, XDC_IR_INSERT, l->gpr * 2, in, 2, l->gpr, 0));
    }
    xdc_ir_id value = type.bits
                          ? resize(l, xdc_ir_read(l->graph, type.kind == XDC_IR_FLOAT ? XDC_X64_XMM0 : 0), type.kind == XDC_IR_FLOAT ? 64 : l->gpr, type.bits, false)
                          : XDC_IR_NONE;
    if (type.kind == XDC_IR_FLOAT) value = bitcast(l, value, type);
    return xdc_ir_return(l->graph, value);
}
static const xxdecompiler_source_dest_override *dest_override(const x64_lifter *l, uint64_t address)
{
    const uint64_t offset = address - l->input->address;
    if (!l->destinations) {
        /* Shared exits are found before the instruction maps are allocated. */
        for (size_t i = 0; i < l->input->dest_override_count; i++)
            if (l->input->dest_overrides[i].address == address) return l->input->dest_overrides + i;
        return NULL;
    }
    if (offset >= l->input->code_size || !l->destinations[offset]) return NULL;
    return l->input->dest_overrides + (l->destinations[offset] - 1);
}
static const xdc_x64_callee *indirect_contract(const x64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->input->indirect_call_count; i++)
        if (l->input->indirect_calls[i].address == address) return l->input->indirect_calls + i;
    return NULL;
}
static xdc_ir_id x87_widen(x64_lifter *, xdc_ir_id);
static bool x87_push(x64_lifter *, xdc_ir_id);
static bool adjust_sp(x64_lifter *l, int64_t delta);
static bool real_helper(x64_lifter *l, unsigned kind, bool far_call, bool dx_data);
static xdc_ir_id watcom_pair(x64_lifter *l, unsigned low, unsigned high)
{
    xdc_ir_id parts[] = {resize(l, xdc_ir_read(l->graph, low), 32, 64, false), xdc_ir_read(l->graph, high)};
    return make(l, XDC_IR_INSERT, 64, parts, 2, 32, 0);
}
static bool watcom_write_pair(x64_lifter *l, unsigned low, unsigned high, xdc_ir_id value)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, low, resize(l, value, 64, 32, false)) &&
           xdc_ir_write(l->graph, high, resize(l, binary(l, XDC_IR_LSHR, 64, value, xdc_ir_constant(l->graph, 8, 32)), 64, 32, false));
}
/* 32-bit Watcom's 64-bit routines (xdc_x86_watcom_helper), as the operations
 * their whole bodies perform. */
static bool watcom_helper(x64_lifter *l, unsigned kind)
{
    const xdc_ir_id a = watcom_pair(l, 0, 2);
    xdc_ir_id result, rest = XDC_IR_NONE;
    if (kind == XDC_X86_HELPER_WATCOM_MUL) result = binary(l, XDC_IR_MUL, 64, a, watcom_pair(l, 3, 1));
    else if (kind == XDC_X86_HELPER_WATCOM_UDIV || kind == XDC_X86_HELPER_WATCOM_SDIV) {
        const bool is_signed = kind == XDC_X86_HELPER_WATCOM_SDIV;
        xdc_ir_id pair[] = {a, watcom_pair(l, 3, 1)};
        if (!l->input->c_division) return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-instruction", "a division routine outside a C mode", l->instruction->address);
        result = make(l, is_signed ? XDC_IR_SDIV : XDC_IR_UDIV, 64, pair, 2, is_signed, 0);
        rest = binary(l, XDC_IR_SUB, 64, a, binary(l, XDC_IR_MUL, 64, result, pair[1]));
    } else {
        xdc_ir_id amount = binary(l, XDC_IR_AND, 8, resize(l, xdc_ir_read(l->graph, 3), 32, 8, false), xdc_ir_constant(l->graph, 8, 63));
        result = binary(l, kind == XDC_X86_HELPER_WATCOM_SHL ? XDC_IR_SHL : kind == XDC_X86_HELPER_WATCOM_LSHR ? XDC_IR_LSHR : XDC_IR_ASHR, 64, a, amount);
    }
    if (rest != XDC_IR_NONE) {
        if (!watcom_write_pair(l, 3, 1, rest)) return false;
    } else if (!xdc_ir_write(l->graph, 1, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 1)) ||
               (kind != XDC_X86_HELPER_WATCOM_MUL && !xdc_ir_write(l->graph, 3, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 3))))
        return false;
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
    return watcom_write_pair(l, 0, 2, result);
}
static bool call_clobbers(x64_lifter *l, const xdc_x64_callee *callee, uint32_t clobbered)
{
    for (unsigned i = 0; i < 16; i++)
        if (clobbered & (UINT32_C(1) << i))
            if (!xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, i))) return false;
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
    /* Microsoft x64 callees preserve XMM6..15. */
    unsigned volatile_xmm = l->input->microsoft_abi ? 6 : 16;
    const uint32_t preserved_xmm = callee ? callee->preserved_xmm : 0;
    for (unsigned i = XDC_X64_XMM0; i < XDC_X64_FP_STATE; i++)
        if (i - XDC_X64_XMM0 < volatile_xmm && !(preserved_xmm >> (i - XDC_X64_XMM0) & 1) && !xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, i))) return false;
    for (unsigned i = XDC_X64_XMM_HIGH0; !l->machine && i < XDC_X64_XMM_HIGH0 + 16; i++)
        if (i - XDC_X64_XMM_HIGH0 < volatile_xmm && !(preserved_xmm >> (i - XDC_X64_XMM_HIGH0) & 1) && !xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, i))) return false;
    for (unsigned i = YMM_UPPER; l->ymm && i < YMM_END; i++)
        if (!xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, i))) return false;
    return true;
}

/* GCC's Win64 TI mode is passed indirectly, even for an operand that
 * fits in 64 bits. Both qwords of each reference are ordinary loads,
 * subject to the same initialization and alias proofs as other reads. */
static bool unsigned_remainder(x64_lifter *l, const xdc_x64_callee *callee)
{
    xdc_ir_id in[4], out[2];
    if (!l->input->microsoft_abi || l->machine || l->instruction->name_id != CDISASM_X86_NAME_CALL ||
        callee->parameter_count != 2 || callee->parameters[0].reg != 1 || callee->parameters[1].reg != 2 ||
        !callee->name || strcmp(callee->name, "__umodti3")) return false;
    for (unsigned i = 0; i < 2; i++) {
        const cdisasm_opcode p = {.type = CDISASM_OPERAND_MEMORY, .size = 16, .base_reg = i ? CDISASM_X86_REG_RDX : CDISASM_X86_REG_RCX};
        if (!read_pair(l, &p, 64, in + 2 * i)) return false;
    }
    for (unsigned h = 0; h < 2; h++) out[h] = make(l, XDC_IR_UREM128, 64, in, 4, h, 0);
    return call_clobbers(l, callee, callee->clobbered_registers) && write_vector(l, XDC_X64_XMM0, out);
}
static bool call(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    uint64_t target = 0;
    bool direct = direct_target(d, &target);
    for (unsigned k = 0; k < 3; k++) l->x87_cc[k] = XDC_IR_NONE;
    /* An overridden destination replaces the architectural one. */
    const xxdecompiler_source_dest_override *override = dest_override(l, d->address);
    if (override && override->kind != XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH) {
        target = override->target;
        direct = true;
        if (l->input->import_slot_count && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_REGISTER) {
            const size_t i = (size_t)(override - l->input->dest_overrides);
            l->import_values[i] = read_operand(l, d->opcode, l->gpr);
            if (l->import_values[i] == XDC_IR_NONE) return false;
        }
    }
    /* Real mode: a call that lands inside the calling function is no call of
     * a C function (an external the linker left unresolved calls the next
     * instruction): what runs there has no contract. */
    if (l->gpr == 16 && direct && target > l->original->address && target - l->original->address < l->original->code_size)
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "call into the calling function's own body", d->address);
    x64_site *site = NULL;
    for (size_t i = 0; i < l->site_count; i++)
        if (l->sites[i].address == d->address) {
            site = l->sites + i;
            break;
        }
    /* A typed (or, for discovery, opaque) indirect call keeps its target value. */
    const xdc_x64_callee *typed = override ? NULL : indirect_contract(l, d->address);
    xdc_ir_id indirect_target = XDC_IR_NONE;
    /* An opaque site still follows the ABI: only its volatile registers change. */
    xdc_x64_callee opaque = {0,    NULL, NULL, 0, {0}, l->gpr == 16 ? UINT32_C(0xf) : l->gpr == 32 ? UINT32_C(0x7) : l->input->microsoft_abi ? UINT32_C(0xf07) : UINT32_C(0xfc7), 7, false, false,
                             NULL, NULL, 0,    0, 0, 0, 0, 0, false};
    /* A call fixup dispatcher (Ghidra guard_dispatch_icall) transfers to the
     * address held in its dispatch register. */
    const xdc_x64_callee *dispatcher = direct && !override ? callee_at(l, target) : NULL;
    if (l->gpr == 16) {
        /* A callee is free to load ES. PUSH CS before a near call makes it the
         * far call its callee returns from: the pushed word is the callee's
         * to remove, exactly as a far call's own. */
        const bool far_call = xdc_x86_far(d) || l->seg_previous == 3, dx_data = (l->data_regs >> 2 & 1) != 0;
        l->es_data = false;
        l->es_value = XDC_IR_NONE;
        l->data_regs = 0;
        if (l->seg_previous == 3 && !xdc_x86_far(d)) {
            /* Only where the callee's own returns are far ones on every path
             * found: before a callee that returns near, the pushed CS is a
             * word the caller keeps. */
            const xdc_x64_input *o = l->original;
            xdc_x86_callee_contract far = {0};
            bool proven = dispatcher && dispatcher->runtime_helper;
            if (!proven && direct && o->image_code && target >= o->image_address && target - o->image_address < o->image_size) {
                const xdc_x86_image image = {o->image_code, o->image_valid, o->image_size, o->image_address, 16, false, false, false, o->segment_base, .dos_fp_emulator = o->dos_fp_emulator, .cache = o->cache};
                if (!xdc_x86_callee_scan(&image, target, &far)) return error_at(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "callee body scan allocation", d->address);
                proven = far.returns && far.far_return && !far.far_mixed;
            }
            if (!proven) return error_at(l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "PUSH CS before a near call whose callee is not proven to return far", d->address);
            if (!adjust_sp(l, 8)) return false;
        }
        if (dispatcher && dispatcher->runtime_helper) return real_helper(l, dispatcher->runtime_helper, far_call, dx_data);
    }
    if (!dispatcher && direct && !override && l->gpr == 32 && l->input->image_code) {
        /* In the tail of another function that this one jumps into, whose
         * calls are not in the list of this one's: the body says what it is. */
        const xdc_x86_image image = {l->input->image_code, l->input->image_valid, l->input->image_size, l->input->image_address, 32, false, false, false, 0, .cache = l->input->cache};
        const unsigned kind = xdc_x86_watcom_helper(&image, target);
        if (kind) return watcom_helper(l, kind);
    }
    if (direct && !override && l->gpr == 32 && l->input->image_code && !l->machine && d->name_id == CDISASM_X86_NAME_CALL) {
        const xdc_x86_image image = {l->input->image_code, l->input->image_valid, l->input->image_size, l->input->image_address, 32, false, false, false, 0, .cache = l->input->cache};
        /* Watcom's stack check in such a tail: it removes its one word. */
        if (xdc_x86_is_stack_check(&image, target)) {
            for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
                if (!xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
            return adjust_sp(l, 8);
        }
    }
    if (l->gpr != 16 && !override && !l->machine && direct && l->original->image_code) {
        const xdc_x64_input *o = l->original;
        const xdc_x86_image image = {o->image_code, o->image_valid, o->image_size, o->image_address, l->gpr, false, false, false, 0, .cache = o->cache};
        const unsigned probe = xdc_x86_stack_probe(&image, target);
        if (probe && d->name_id != CDISASM_X86_NAME_CALL) return error_at(l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "a jump to the stack probe", d->address);
        if (probe) {
            for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
                if (!xdc_ir_write(l->graph, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
            if (probe == XDC_X86_PROBE_KEEPS) return true;
            return xdc_ir_write(l->graph, XDC_X64_SP, binary(l, XDC_IR_SUB, l->gpr, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_read(l->graph, 0))) &&
                   xdc_ir_write(l->graph, 0, make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0));
        }
    }
    const unsigned helper = l->gpr != 32 || override || l->machine ? 0 : dispatcher ? dispatcher->runtime_helper : helper_call(l, d);
    if (helper == 4) return true;
    if (xdc_x86_truncation_helper(helper)) return truncation(l, helper);
    if (helper >= XDC_X86_HELPER_WATCOM_MUL && helper <= XDC_X86_HELPER_WATCOM_ASHR) return watcom_helper(l, helper);
    if (xdc_x86_wide_helper(helper)) return wide_helper(l, helper);
    if (helper == XDC_X86_HELPER_CHOP) {
        /* ST0 truncated: stated only for the conversion that reads it next. */
        const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
        if (!l->x87_depth || l->machine || next >= l->input->code_size || l->map[next] == XDC_IR_NONE || !l->x87_carry[next] ||
            l->instructions[l->map[next]].name_id != CDISASM_X86_NAME_FISTP)
            return false;
        l->x87_chopped = d->address + d->opcode_size;
        return true;
    }
    if (helper) {
        const unsigned kind = helper;
        xdc_ir_id parts[] = {resize(l, xdc_ir_read(l->graph, 0), 32, 64, false), xdc_ir_read(l->graph, 2)};
        xdc_ir_id value = make(l, XDC_IR_INSERT, 64, parts, 2, 32, 0), amount = resize(l, xdc_ir_read(l->graph, 1), 32, 8, false);
        xdc_ir_id beyond = kind == 3 ? binary(l, XDC_IR_ASHR, 64, value, xdc_ir_constant(l->graph, 8, 63)) : xdc_ir_constant(l->graph, 64, 0);
        /* Only a count below 64 is ever taken from it, which the mask says. */
        xdc_ir_id shifted = binary(l, kind == 1 ? XDC_IR_SHL : kind == 2 ? XDC_IR_LSHR : XDC_IR_ASHR, 64, value, binary(l, XDC_IR_AND, 8, amount, xdc_ir_constant(l->graph, 8, 63)));
        xdc_ir_id in[] = {binary(l, XDC_IR_ULT, 1, amount, xdc_ir_constant(l->graph, 8, 64)), shifted, beyond};
        xdc_ir_id result = make(l, XDC_IR_SELECT, 64, in, 3, 0, 0);
        if (result == XDC_IR_NONE || !xdc_ir_write(l->graph, 0, resize(l, result, 64, 32, false)) ||
            !xdc_ir_write(l->graph, 2, resize(l, binary(l, XDC_IR_LSHR, 64, result, xdc_ir_constant(l->graph, 8, 32)), 64, 32, false)) ||
            !xdc_ir_write(l->graph, 1, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 1)))
            return false;
        static const unsigned status[] = {XDC_X64_CF, XDC_X64_PF, XDC_X64_ZF, XDC_X64_SF, XDC_X64_OF};
        for (unsigned i = 0; i < sizeof(status) / sizeof(*status); i++)
            if (!xdc_ir_write(l->graph, status[i], make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, status[i]))) return false;
        return true;
    }
    const xdc_x64_callee *probed = NULL;
    bool dispatch = dispatcher && dispatcher->dispatch_register;
    if (!direct || dispatch) {
        /* Real mode: CALL FAR through memory takes offset and segment, one 32-bit far pointer. */
        const bool far_pointer = !direct && l->gpr == 16 && l->input->c_division && xdc_x86_far(d) && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_MEMORY && d->opcode[0].size == 4;
        if (!direct && !far_pointer && (d->operand_count != 1 || d->opcode[0].size * 8 != l->gpr)) return false;
        cdisasm_opcode offset = d->opcode[0];
        offset.size = 2;
        xdc_ir_id value = dispatch ? xdc_ir_read(l->graph, dispatcher->dispatch_register - 1) : read_operand(l, far_pointer ? &offset : d->opcode, l->gpr);
        if (far_pointer) { /* Its two words, each a stack slot or parameter of its own. */
            const cdisasm_opcode segment = next_word16(offset);
            const xdc_ir_id above = value == XDC_IR_NONE ? value : read_operand(l, &segment, 16);
            if (above == XDC_IR_NONE) return false;
            value = join_words16(l, value, above);
        }
        if (value == XDC_IR_NONE) return false;
        if (l->probe && site) {
            site->value = value;
            direct = false;
            probed = typed; /* What it leaves on the stacks holds before its target does. */
            typed = NULL;
        } else {
            bool resolved = false;
            if (site) site->value = value;
            if (site && site->resolved) {
                const xdc_x64_callee *next = callee_at(l, site->target);
                if (next && next->dispatch_register) value = xdc_ir_read(l->graph, next->dispatch_register - 1);
                else {
                    target = site->target;
                    direct = true;
                    resolved = true;
                    typed = NULL;
                }
            }
            if (!resolved) {
                if (!typed && l->input->opaque_indirect) typed = &opaque;
                if (!typed) return error_at(l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "indirect target is not a proven bound constant", d->address);
                indirect_target = value;
                direct = true;
            }
        }
    } else typed = NULL;
    const xdc_x64_callee *callee = typed ? typed : direct || !l->probe ? callee_at(l, target) : NULL;
    if (!callee && (!l->probe || direct)) return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "explicit callee prototype", d->address);
    if (l->gpr == 64 && callee && callee->runtime_helper == 1 && direct && indirect_target == XDC_IR_NONE) return unsigned_remainder(l, callee);
    if (callee && callee->by_format)
        for (size_t i = 0; i < l->input->call_site_count; i++)
            if (l->input->call_sites[i].address == d->address) callee = l->input->call_sites + i;
    unsigned structure = 0, extent = 0, extra = 0;
    for (unsigned i = 0; l->gpr == 16 && callee && i < callee->parameter_count && i < 8; i++) {
        const unsigned bytes = callee->parameters[i].structure16_bytes;
        if (!bytes) continue;
        structure |= 1u << i;
        extra += bytes / 2 - 1;
        extent = i + 1 + extra;
    }
    const unsigned skip_cs = l->gpr == 16 && l->seg_previous == 3 && !xdc_x86_far(d);
    const size_t call_off = (size_t)(d->address - l->input->address);
    uint16_t pair_offset;
    const bool pair = structure == 1 && extent == 2 && !skip_cs && !l->pushed_structure && xdc_x86_word_pair16(l->input->code, call_off, &pair_offset);
    /* Both stores must actually reach the call, with the original DS.
     * A prefix, a join or a jump into the pair invalidates the copy. */
    if (pair && (l->map[call_off - 8] == XDC_IR_NONE || l->map[call_off - 4] == XDC_IR_NONE || !l->x87_carry[call_off - 4] || !l->x87_carry[call_off] ||
                 l->ds_value != XDC_IR_NONE || l->pushed[0].kind != 2 || l->pushed[1].kind != 2))
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a structure argument without both direct pushes", d->address);
    if (structure && !pair && l->lower_strings && (l->structure_call != d->address || l->structure_mask != structure || l->pushed_structure != extent + skip_cs))
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a structure argument without its matching copy", d->address);
    if (l->gpr == 16 && l->pushed_structure && !structure) {
        /* The words SPUSH@ left are arguments of this call, all of them. A
         * prototype of fewer words would drop the rest of the structure: it
         * is made of the words the callee's body reads, or for a variadic
         * callee of the words pushed in front of the call. */
        unsigned covered = 0;
        for (size_t i = 0; callee && i < callee->parameter_count; i++) {
            const xdc_x64_parameter *p = callee->parameters + i;
            if (p->reg >= 64 && p->reg < 80 && p->reg - 64 + (p->type.bits + 15) / 16 > covered) covered = p->reg - 64 + (p->type.bits + 15) / 16;
        }
        /* With the CS that was pushed to make a near call a far one. */
        if (covered + (l->seg_previous == 3 && !xdc_x86_far(d) ? 1 : 0) < l->pushed_structure)
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a structure argument that the callee's prototype does not cover", d->address);
    }
    xdc_ir_id inputs[32], mem = xdc_ir_read(l->graph, XDC_X64_MEMORY);
    size_t count = 1;
    inputs[0] = mem;
    unsigned effects = callee ? callee->memory_effects : 7;
    uint32_t clobbered = callee ? callee->clobbered_registers : UINT32_C(0xffef);
    extra = 0;
    if (callee)
        for (size_t i = 0; i < callee->parameter_count; i++) {
            const xdc_x64_parameter *p = callee->parameters + i;
            if (i < 8 && (structure >> i & 1)) {
                /* The first pass establishes the size of the copy. The
                 * second uses its source, passed by value at this call. */
                inputs[count++] = pair ? xdc_ir_constant(l->graph, 16, pair_offset) : l->lower_strings ? l->structure_source[i] : xdc_ir_constant(l->graph, 16, 0);
                extra += p->structure16_bytes / 2 - 1;
                effects |= XDC_IR_EFFECT_READ;
                continue;
            }
            if (p->unread && l->input->zero_unread && p->type.kind == XDC_IR_INTEGER) {
                inputs[count++] = xdc_ir_constant(l->graph, p->type.bits, 0);
                continue;
            }
            if (p->reg >= 64 && p->reg < (l->gpr == 32 ? 96u : 80u)) {
                /* Stack argument: the bytes at the call's SP + 8k (x86-32: 4k),
                 * past the return address where a jump makes the call. */
                const bool jumped = d->name_id == CDISASM_X86_NAME_JMP;
                if (jumped && l->gpr == 16) return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a jump to a function that takes arguments on the stack", d->address);
                xdc_ir_id at = binary(l, XDC_IR_ADD, l->gpr, xdc_ir_read(l->graph, XDC_X64_SP),
                                      xdc_ir_constant(l->graph, l->gpr, (l->gpr / 8) * (uint64_t)(p->reg - 64 + (jumped ? 1 : 0) + extra)));
                xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), at};
                bool x87 = p->type.kind == XDC_IR_FLOAT && p->type.bits == 80;
                xdc_ir_id loaded = x87 ? xdc_ir_make(l->graph, XDC_IR_LOAD, float_type(80), in, 2, 0, origin(l, (unsigned)i))
                                       : make(l, XDC_IR_LOAD, p->type.bits, in, 2, 0, (unsigned)i);
                if (loaded == XDC_IR_NONE) return false;
                l->graph->nodes[loaded].effects = XDC_IR_EFFECT_READ;
                inputs[count++] = x87                            ? loaded
                                  : p->type.kind == XDC_IR_FLOAT ? bitcast(l, loaded, p->type)
                                                                 : xdc_ir_make(l->graph, XDC_IR_COPY, p->type, &loaded, 1, 0, origin(l, (unsigned)i));
                continue;
            }
            xdc_ir_id held = xdc_ir_read(l->graph, p->reg);
            if (p->unread && held != XDC_IR_NONE && (l->graph->nodes[held].op == XDC_IR_UNDEFINED || l->graph->nodes[held].op == XDC_IR_PHI || l->graph->nodes[held].op == XDC_IR_INSERT))
                held = xdc_ir_constant(l->graph, l->gpr, 0);
            xdc_ir_id value = resize(l, held, p->reg >= XDC_X64_XMM0 ? 64 : l->gpr, p->type.bits, false);
            inputs[count++] =
                p->type.kind == XDC_IR_FLOAT ? bitcast(l, value, p->type) : xdc_ir_make(l->graph, XDC_IR_COPY, p->type, &value, 1, 0, origin(l, (unsigned)i));
        }
    else
        for (unsigned i = 0; i < (l->gpr != 64 ? 8u : 16u); i++)
            if (i != XDC_X64_SP) inputs[count++] = xdc_ir_read(l->graph, i);
    if (callee && callee->variadic && !callee->by_format) {
        /* Promoted variadic integer arguments follow the fixed GPR arguments
         * in canonical order up to the last one this call site prepares. */
        static const unsigned sysv_order[6] = {7, 6, 2, 1, 8, 9}, microsoft_order[6] = {1, 2, 8, 9, 0, 0};
        const unsigned *order = l->input->microsoft_abi ? microsoft_order : sysv_order;
        /* Microsoft positions count every fixed parameter, floating or not. */
        unsigned fixed = 0;
        for (size_t i = 0; i < callee->parameter_count; i++)
            if (l->input->microsoft_abi || callee->parameters[i].type.kind != XDC_IR_FLOAT) fixed++;
        unsigned gpr[16], xmm[16];
        const char *problem = NULL;
        if (!xdc_x64_call_site_registers(l->original->code, l->original->code_valid, l->original->code_size, l->original->address, l->input->call_returns,
                                         l->input->call_return_count, d->address, gpr, xmm, &problem, l->original->cache))
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", problem ? problem : "variadic call site arguments", d->address);
        unsigned limit = l->input->microsoft_abi ? 4 : 6;
        unsigned last = fixed;
        for (unsigned i = fixed; i < limit; i++)
            if (gpr[order[i]]) last = i + 1;
        for (unsigned i = fixed; i < last && count < 32; i++) {
            unsigned width = gpr[order[i]] == 32 ? 32 : 64;
            xdc_ir_id value = resize(l, xdc_ir_read(l->graph, order[i]), 64, width, false);
            inputs[count++] = xdc_ir_make(l->graph, XDC_IR_COPY, integer(width), &value, 1, 0, origin(l, (unsigned)(callee->parameter_count + i - fixed)));
        }
    }
    xdc_ir_type type = callee ? callee->return_type : probed && l->gpr == 32 ? probed->return_type : integer(l->gpr);
    if (!type.bits) type = memory_type();
    if (indirect_target != XDC_IR_NONE) {
        if (count >= 32) return false;
        inputs[count++] = indirect_target;
        target = 0;
    }
    xdc_ir_id result = xdc_ir_make(l->graph, XDC_IR_CALL, type, inputs, count, target, origin(l, 0));
    if (result == XDC_IR_NONE) return false;
    if (callee && l->gpr == 64 && l->input->microsoft_abi && callee->runtime_helper == 2) {
        if (l->machine || d->name_id != CDISASM_X86_NAME_CALL || !callee->name || strcmp(callee->name, "setjmp")) return false;
        l->graph->nodes[result].intrinsic = XDC_INTRINSIC_SETJMP;
        effects |= XDC_IR_EFFECT_UNKNOWN;
    } else if (callee && l->gpr == 64 && l->input->microsoft_abi && !l->machine && callee->does_not_return && callee->name &&
               !strcmp(callee->name, "longjmp") && callee->parameter_count == 2 && callee->parameters[0].type.kind == XDC_IR_POINTER &&
               callee->parameters[1].type.bits == 32)
        l->graph->nodes[result].intrinsic = XDC_INTRINSIC_LONGJMP;
    l->graph->nodes[result].effects = effects;
    const bool final = (callee && callee->does_not_return) || last_call(l, d);
    l->graph->nodes[result].does_not_return = (callee && callee->does_not_return) || (final && indirect_target != XDC_IR_NONE);
    l->graph->nodes[result].indirect_call = indirect_target != XDC_IR_NONE;
    if (callee && callee->name && !xdc_ir_name(l->graph, result, callee->name)) return false;
    /* A typed indirect call has a known signature (an internal name; never printed). */
    if (indirect_target != XDC_IR_NONE && callee != &opaque && !xdc_ir_name(l->graph, result, "indirect")) return false;
    if (effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id deps[] = {mem, result};
        if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_MEMORY_CLOBBER, memory_type(), deps, 2, 0, origin(l, 0)))) return false;
    }
    /* A 16-bit calling convention promises no upper halves. */
    if (l->gpr == 16) clobbered |= UINT32_C(0xff00);
    if (!call_clobbers(l, callee, clobbered)) return false;
    /* Real mode: the stack arguments belong to the callee, which may change a
     * parameter in place; where it leaves them to the caller (cdecl) the
     * slots it writes no longer hold what was pushed. A body the image does
     * not hold, or one not read to its end, may write any of them. The slots
     * are remembered (dirty_slots, bit i: the word at SP + 2i) along the
     * straight line after the call: a POP of one gives an undefined value. */
    if (l->gpr == 16 && callee && !callee->stack_pop) {
        const xdc_x64_input *o = l->original;
        unsigned written = ~0u;
        if (direct && o->image_code && target >= o->image_address && target - o->image_address < o->image_size) {
            const xdc_x86_image image = {o->image_code, o->image_valid, o->image_size, o->image_address, 16, false, false, false, o->segment_base, .dos_fp_emulator = o->dos_fp_emulator, .cache = o->cache};
            xdc_x86_callee_contract body = {0};
            if (!xdc_x86_callee_scan(&image, target, &body)) return error_at(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "callee body scan allocation", d->address);
            if (body.complete && !body.frame_address) written = body.stack_written;
        }
        uint32_t dirty = 0;
        for (size_t i = 0; written && i < callee->parameter_count; i++) {
            const xdc_x64_parameter *p = callee->parameters + i;
            if (p->reg < 64 || p->reg >= 80) continue;
            for (unsigned k = 0; k < (p->type.bits + 15) / 16; k++)
                if (p->reg - 64 + k < 32 && (written >> (p->reg - 64 + k) & 1)) dirty |= UINT32_C(1) << (p->reg - 64 + k);
        }
        l->dirty_slots |= structure ? written : dirty;
    } else if (l->gpr == 16 && callee && callee->stack_pop) l->dirty_slots = callee->stack_pop >= 64 ? 0 : l->dirty_slots >> (callee->stack_pop / 2);
    /* A callee that removes its own stack arguments leaves ESP above them. */
    if (!callee && probed) callee = probed;
    if (callee) l->call_pop = callee->stack_pop;
    if (callee && callee->stack_pop && l->gpr != 64 &&
        !xdc_ir_write(l->graph, XDC_X64_SP, binary(l, XDC_IR_ADD, l->gpr, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, l->gpr, callee->stack_pop))))
        return false;
    xdc_ir_id fp_deps[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), result};
    if (!xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_CLOBBER, memory_type(), fp_deps, 2, 0, origin(l, 0)))) return false;
    if (callee && callee->return_stack_offset && type.kind == XDC_IR_INTEGER) {
        /* The result lives in memory at the callee's incoming SP + offset. */
        xdc_ir_id at =
            binary(l, XDC_IR_ADD, l->gpr, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, l->gpr, (uint64_t)callee->return_stack_offset - l->gpr / 8));
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), at, result};
        xdc_ir_id store = xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0));
        if (store == XDC_IR_NONE) return false;
        l->graph->nodes[store].effects = XDC_IR_EFFECT_WRITE;
        if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, store)) return false;
        return !final || xdc_ir_noreturn(l->graph);
    }
    if (type.kind != XDC_IR_MEMORY) {
        if (type.kind == XDC_IR_FLOAT && l->gpr != 64 && !(callee && callee->xmm_result)) {
            /* x86-16 and x86-32 return a floating result in ST0. */
            if (!x87_push(l, x87_widen(l, result))) return false;
            return !final || xdc_ir_noreturn(l->graph);
        }
        if (type.kind == XDC_IR_FLOAT) {
            if (!write_xmm(l, CDISASM_X86_REG_XMM0, type.bits, result, false)) return false;
            return !final || xdc_ir_noreturn(l->graph);
        }
        xdc_ir_id value = result;
        if (type.bits == 1) value = resize(l, value, 1, 8, false);
        if (l->gpr != 64 && type.bits == l->gpr * 2) {
            /* EDX:EAX, or DX:AX in real mode. */
            const unsigned w = l->gpr;
            if (!xdc_ir_write(l->graph, 0, resize(l, value, w * 2, w, false)) ||
                !xdc_ir_write(l->graph, 2, resize(l, binary(l, XDC_IR_LSHR, w * 2, value, xdc_ir_constant(l->graph, 8, w)), w * 2, w, false)))
                return false;
            return !final || xdc_ir_noreturn(l->graph);
        }
        if (type.bits < l->gpr) {
            if (l->gpr == 64 && type.bits == 32 && callee && callee->upper_zero) value = resize(l, value, 32, 64, false);
            else {
                const bool declared = l->gpr == 64 && type.bits == 32 && callee && (!direct || callee->imported);
                xdc_ir_id in[] = {make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, declared ? XDC_X64_DECLARED_HALF : 0, 0), value};
                value = make(l, XDC_IR_INSERT, l->gpr, in, 2, 0, 0);
            }
        }
        if (!xdc_ir_write(l->graph, 0, value)) return false;
    }
    return !final || xdc_ir_noreturn(l->graph);
}
static x64_jump_site *jump_at(x64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->jump_count; i++)
        if (l->jumps[i].address == address) return l->jumps + i;
    return NULL;
}
static xdc_ir_id remap_selector(x64_lifter *l, const x64_jump_site *site)
{
    xdc_ir_id result = XDC_IR_NONE;
    for (size_t i = 0; i < l->graph->node_count; i++) {
        const xdc_ir_node *n = l->graph->nodes + i;
        uint64_t block = n->block == XDC_IR_NONE ? UINT64_MAX : l->graph->blocks[n->block].address;
        if (n->op == site->selector_op && n->immediate == site->selector_immediate && n->type.bits == site->selector_bits && block == site->selector_block &&
            n->origin.address == site->selector_origin.address && n->origin.sequence == site->selector_origin.sequence &&
            n->origin.operand == site->selector_origin.operand) {
            if (result != XDC_IR_NONE) return XDC_IR_NONE;
            result = (xdc_ir_id)i;
        }
    }
    return result;
}
static bool jump_chain(x64_lifter *l, x64_jump_site *site, unsigned index)
{
    const xdc_jumptable_proof *p = &site->proof;
    if (!index && p->assumed) l->graph->blocks[l->graph->current_block].assumed_cases = p->count;
    uint64_t target = p->targets[index];
    if (target < l->input->address || target - l->input->address >= l->input->code_size) return false;
    uint32_t yes = l->blocks[target - l->input->address];
    /* A complete intrinsic interval has no default edge. After all earlier
     * equality tests fail, the final table entry is the only remaining index.
     * Keep an explicit final jump; never manufacture an out-of-range target. */
    if (!site->sparse16 && p->guard == XDC_IR_NONE && index + 1 == p->count)
        return yes != XDC_IR_NONE && site->selector != XDC_IR_NONE && xdc_ir_jump(l->graph, yes);
    uint32_t no = index + 1 < p->count ? site->helpers[index + 1] : l->blocks[site->default_address - l->input->address];
    uint64_t key = site->sparse16 ? p->values[index] : (p->first + index) & xdc_pc_width_mask(site->selector_bits);
    return yes != XDC_IR_NONE && no != XDC_IR_NONE && site->selector != XDC_IR_NONE &&
           xdc_ir_branch(l->graph, binary(l, XDC_IR_EQ, 1, site->selector, xdc_ir_constant(l->graph, site->selector_bits, key)), yes, no);
}
static int inline_callee(const x64_lifter *l, uint64_t target)
{
    for (size_t i = 0; i < l->input->callee_count; i++)
        if (l->input->callees[i].address == target && l->inline_kind[i]) return (int)i;
    return -1;
}
static int spliced_site(const x64_lifter *l, uint64_t call)
{
    for (size_t i = 0; i < l->spliced_count; i++)
        if (l->spliced[i].call == call) return (int)i;
    return -1;
}
/* x87 (80-bit extended precision) arithmetic on the register stack. Memory
 * operands of 32/64 bits convert exactly to the 80-bit format; FADD/FSUB/
 * FMUL/FDIV in both operand orders, with and without pop. */
static bool x87_after(x64_lifter *l, xdc_ir_id state, xdc_ir_id value)
{
    xdc_ir_id after[] = {state, value};
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, XDC_X64_FP_STATE, xdc_ir_make(l->graph, XDC_IR_FP_STATE_AFTER, memory_type(), after, 2, 0, origin(l, 0)));
}
static xdc_ir_id x87_widen(x64_lifter *l, xdc_ir_id raw)
{
    if (raw == XDC_IR_NONE) return raw;
    xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), raw};
    xdc_ir_id wide = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_F, float_type(80), args, 2, 0, origin(l, 1));
    return x87_after(l, args[0], wide) ? wide : XDC_IR_NONE;
}
static xdc_ir_id x87_memory(x64_lifter *l, const cdisasm_opcode *p)
{
    if (p->type != CDISASM_OPERAND_MEMORY) return XDC_IR_NONE;
    if (p->size == 10) {
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), address(l, p)};
        if (in[1] == XDC_IR_NONE) return XDC_IR_NONE;
        xdc_ir_id load = xdc_ir_make(l->graph, XDC_IR_LOAD, float_type(80), in, 2, 0, origin(l, 1));
        if (load != XDC_IR_NONE) l->graph->nodes[load].effects = XDC_IR_EFFECT_READ;
        return load;
    }
    if (p->size != 4 && p->size != 8) return XDC_IR_NONE;
    return x87_widen(l, read_fp_operand(l, p, p->size * 8));
}
static bool x87_push(x64_lifter *l, xdc_ir_id value)
{
    if (value == XDC_IR_NONE || l->x87_depth >= 8) return false;
    for (unsigned i = 7; i > 0; i--) l->x87[i] = l->x87[i - 1];
    l->x87[0] = value;
    l->x87_depth++;
    return true;
}
static bool x87_pop(x64_lifter *l)
{
    if (!l->x87_depth) return false;
    for (unsigned i = 0; i < 7; i++) l->x87[i] = l->x87[i + 1];
    l->x87[7] = XDC_IR_NONE;
    l->x87_depth--;
    return true;
}
static int x87_index(x64_lifter *l, const cdisasm_opcode *p)
{
    if (p->type != CDISASM_OPERAND_REGISTER || p->reg < CDISASM_X86_REG_ST0 || p->reg > CDISASM_X86_REG_ST7) return -1;
    unsigned i = (unsigned)(p->reg - CDISASM_X86_REG_ST0);
    return i < l->x87_depth ? (int)i : -1;
}
static xdc_ir_id x87_arith(x64_lifter *l, xdc_ir_op op, xdc_ir_id left, xdc_ir_id right)
{
    xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), left, right};
    xdc_ir_id result = xdc_ir_make(l->graph, op, float_type(80), args, 3, 0, origin(l, 0));
    return x87_after(l, args[0], result) ? result : XDC_IR_NONE;
}
static bool string_instruction(unsigned name)
{
    switch (name) {
        case CDISASM_X86_NAME_MOVSB:
        case CDISASM_X86_NAME_MOVSW:
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_MOVSQ:
        case CDISASM_X86_NAME_STOSB:
        case CDISASM_X86_NAME_STOSW:
        case CDISASM_X86_NAME_STOSD:
        case CDISASM_X86_NAME_STOSQ:
        case CDISASM_X86_NAME_SCASB:
        case CDISASM_X86_NAME_CMPSB: return true;
        default: return false;
    }
}
/* A repeated string instruction as the loop it is:
 * while (ecx) { step; ecx--; if (compared and decided) break; } */
static bool string_loop(x64_lifter *l, const x64_string_site *site, bool from_esi, bool compares, bool until_equal)
{
    const cdisasm_instruction *d = l->instruction;
    const unsigned bits = site->bytes * 8;
    const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
    const unsigned w = l->gpr;
    if (l->spliced_count || next >= l->input->code_size || l->blocks[next] == XDC_IR_NONE || site->loop[0] == XDC_IR_NONE || site->loop[1] == XDC_IR_NONE ||
        !xdc_ir_jump(l->graph, site->loop[0]) || !xdc_ir_begin_block(l->graph, site->loop[0]))
        return false;
    xdc_ir_id count = read_register(l, gp(l, 1));
    if (count == XDC_IR_NONE || !xdc_ir_branch(l->graph, binary(l, XDC_IR_NE, 1, count, xdc_ir_constant(l->graph, w, 0)), site->loop[1], l->blocks[next]) ||
        !xdc_ir_begin_block(l->graph, site->loop[1]))
        return false;
    count = read_register(l, gp(l, 1));
    xdc_ir_id step = xdc_ir_constant(l->graph, w, site->bytes), to = read_register(l, gp(l, 7));
    xdc_ir_id from = from_esi ? read_register(l, gp(l, 6)) : XDC_IR_NONE, value;
    if (from_esi) {
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), from};
        value = make(l, XDC_IR_LOAD, bits, in, 2, 0, 0);
    } else value = resize(l, read_register(l, gp(l, 0)), w, bits, false);
    if (value == XDC_IR_NONE || to == XDC_IR_NONE) return false;
    if (compares) {
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), to};
        xdc_ir_id other = make(l, XDC_IR_LOAD, bits, in, 2, 0, 0);
        if (other == XDC_IR_NONE || !flags(l, value, other, binary(l, XDC_IR_SUB, bits, value, other), bits, -1)) return false;
    } else {
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), to, value};
        if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0)))) return false;
    }
    if (!write_register(l, gp(l, 7), binary(l, XDC_IR_ADD, w, to, step)) ||
        (from_esi && !write_register(l, gp(l, 6), binary(l, XDC_IR_ADD, w, from, step))) ||
        !write_register(l, gp(l, 1), binary(l, XDC_IR_SUB, w, count, xdc_ir_constant(l->graph, w, 1))))
        return false;
    if (!compares) return xdc_ir_jump(l->graph, site->loop[0]);
    return xdc_ir_branch(l->graph, xdc_ir_read(l->graph, XDC_X64_ZF), until_equal ? l->blocks[next] : site->loop[0], until_equal ? site->loop[0] : l->blocks[next]);
}
/* The IEEE double a register-stack value was widened from exactly; NONE when it is a computed 80-bit value. */
static xdc_ir_id x87_double(x64_lifter *l, xdc_ir_id wide)
{
    const xdc_ir_node *n = l->graph->nodes + wide;
    if (n->op == XDC_IR_FP_I_TO_F && n->input_count == 2 && l->graph->nodes[n->inputs[1]].type.bits == 32) {
        /* Every 32-bit integer is an exact double. */
        xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), n->inputs[1]};
        xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_FP_I_TO_F, float_type(64), args, 2, 0, origin(l, 0));
        return x87_after(l, args[0], value) ? value : XDC_IR_NONE;
    }
    if (n->op != XDC_IR_FP_F_TO_F || n->input_count != 2) return XDC_IR_NONE;
    xdc_ir_id narrow = n->inputs[1];
    if (l->graph->nodes[narrow].type.bits == 32) {
        xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), narrow};
        narrow = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_F, float_type(64), args, 2, 0, origin(l, 0));
        if (!x87_after(l, args[0], narrow)) return XDC_IR_NONE;
    }
    return l->graph->nodes[narrow].type.bits == 64 ? narrow : XDC_IR_NONE;
}
static bool x87_is_zero(const x64_lifter *l, xdc_ir_id value)
{
    const xdc_ir_graph *g = l->graph;
    for (unsigned steps = 0; steps < 4 && value < g->node_count; steps++) {
        const xdc_ir_node *n = g->nodes + value;
        if (n->op == XDC_IR_BITCAST && n->input_count == 1) value = n->inputs[0];
        else if (n->op == XDC_IR_FP_F_TO_F && n->input_count == 2) value = n->inputs[1];
        else break;
    }
    if (value >= g->node_count) return false;
    const xdc_ir_node *n = g->nodes + value;
    if (n->op != XDC_IR_LOAD) return n->op == XDC_IR_CONSTANT && !n->immediate;
    if (n->input_count != 2 || g->nodes[n->inputs[1]].op != XDC_IR_CONSTANT) return false;
    /* A constant of the image nothing writes. */
    const uint64_t at = g->nodes[n->inputs[1]].immediate;
    for (unsigned byte = 0; byte < n->type.bits / 8; byte++) {
        bool zero = false;
        for (size_t i = 0; i < l->input->readonly_count && !zero; i++) {
            const xxdecompiler_pseudoc_readonly *r = l->input->readonly_regions + i;
            zero = at + byte >= r->address && at + byte - r->address < r->size && !r->data[(size_t)(at + byte - r->address)];
        }
        if (!zero) return false;
    }
    return true;
}
/* For a comparison with zero, the sum or difference of two doubles may be
 * the double one: any rounding keeps its sign, and makes it zero only when it
 * is (the least double is below no difference of two), or not a number. */
static xdc_ir_id x87_signed(x64_lifter *l, xdc_ir_id wide)
{
    const xdc_ir_node *n = l->graph->nodes + wide;
    if ((n->op != XDC_IR_FP_SUB && n->op != XDC_IR_FP_ADD) || n->type.bits != 80 || n->input_count != 3) return x87_double(l, wide);
    const xdc_ir_op op = (xdc_ir_op)n->op;
    const xdc_ir_id from[] = {n->inputs[1], n->inputs[2]};
    xdc_ir_id a = x87_double(l, from[0]), b = x87_double(l, from[1]);
    if (a == XDC_IR_NONE || b == XDC_IR_NONE) return XDC_IR_NONE;
    xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), a, b};
    xdc_ir_id value = xdc_ir_make(l->graph, op, float_type(64), args, 3, 0, origin(l, 0));
    return x87_after(l, args[0], value) ? value : XDC_IR_NONE;
}
static xdc_ir_id x87_double_bits(x64_lifter *l, xdc_ir_id wide)
{
    xdc_ir_id narrow = x87_double(l, wide);
    return narrow == XDC_IR_NONE ? narrow : bitcast(l, narrow, integer(64));
}
static bool control_local(const cdisasm_opcode *p)
{
    return p->type == CDISASM_OPERAND_MEMORY && !p->index_reg &&
           ((p->base_reg == CDISASM_X86_REG_BP && (!p->segment_reg || p->segment_reg == CDISASM_X86_REG_SS)) ||
            ((p->base_reg == CDISASM_X86_REG_EBP || p->base_reg == CDISASM_X86_REG_ESP) && !p->segment_reg));
}
static unsigned char control_loaded(const x64_lifter *l, const cdisasm_opcode *p)
{
    for (unsigned k = 0; k < 4; k++)
        if (l->control.slot[k].kind && l->control.slot[k].base == p->base_reg && l->control.slot[k].disp == (uint32_t)p->imm) return control_local(p) ? l->control.slot[k].kind : 0;
    return 0;
}
/* Digital Mars and Tiny C use a control word in the image. Only the
 * rounding bits matter for FIST(P). There must still be a saved local
 * control word to restore before leaving this straight line. */
static bool control_truncation(x64_lifter *l, const cdisasm_opcode *p)
{
    if (l->gpr != 32 || p->type != CDISASM_OPERAND_MEMORY || p->size != 2 || p->base_reg || p->index_reg || p->segment_reg) return false;
    const uint32_t address = (uint32_t)p->imm;
    if (address == UINT32_MAX) return false;
    const xdc_x64_input *o = l->original;
    for (size_t i = 0; i < o->readonly_count; i++) {
        const xxdecompiler_pseudoc_readonly *r = o->readonly_regions + i;
        if (address >= r->address && r->size >= 2 && address - r->address <= r->size - 2)
            return (r->data[address - r->address + 1] & 0x0c) == 0x0c;
    }
    /* Some compilers keep the constant in an ordinary data section. */
    if (!o->image_code || address < o->image_address || o->image_size < 2 || address - o->image_address > o->image_size - 2) return false;
    const size_t at = (size_t)(address - o->image_address);
    if (o->image_valid && (o->image_valid[at] != 1 || o->image_valid[at + 1] != 1)) return false;
    if ((o->image_code[at + 1] & 0x0c) != 0x0c) return false;
    for (unsigned i = 0; i < l->control_count; i++)
        if (l->control_words[i] == address) return true;
    if (l->control_count == sizeof(l->control_words) / sizeof(*l->control_words)) return false;
    l->control_words[l->control_count++] = address;
    return true;
}
/* A store of `size` bytes forgets the control words it may overwrite; one of
 * a control word (kind nonzero) is remembered. */
static void control_store(x64_lifter *l, const cdisasm_opcode *p, unsigned char kind)
{
    const bool local = control_local(p) && p->size;
    unsigned room = 4;
    for (unsigned k = 0; k < 4; k++) {
        const uint32_t apart = l->control.slot[k].disp - (uint32_t)p->imm;
        if (!local || l->control.slot[k].base != p->base_reg || apart < p->size || (uint32_t)(0u - apart) < 2) l->control.slot[k].kind = 0;
        if (!l->control.slot[k].kind) room = k;
    }
    l->control.storing = local && kind;
    if (!local || !kind || room == 4) return;
    l->control.slot[room].base = p->base_reg;
    l->control.slot[room].disp = (uint32_t)p->imm;
    l->control.slot[room].kind = kind;
}
/* Follow the control word through one instruction. False: it runs while the
 * rounding is truncation and is not known to be independent of that. */
static bool control_follow(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    unsigned bits = 0, shift = 0;
    const int to = d->operand_count && p->type == CDISASM_OPERAND_REGISTER ? storage(l, p->reg, &bits, &shift) : -1;
    const bool constant = d->operand_count == 2 && p[1].type == CDISASM_OPERAND_IMMEDIATE;
    l->control.storing = false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_FNSTCW:
        case CDISASM_X86_NAME_FSTCW:
        case CDISASM_X86_NAME_FLDCW:
        case CDISASM_X86_NAME_WAIT:
        case CDISASM_X86_NAME_FIST:
        case CDISASM_X86_NAME_FISTP: return true; /* x87_c_instruction */
        case CDISASM_X86_NAME_FLD: return true;
        case CDISASM_X86_NAME_FST:
        case CDISASM_X86_NAME_FSTP:
            if (d->operand_count && p->type == CDISASM_OPERAND_MEMORY) control_store(l, p, 0);
            return !l->control.truncating;
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVZX:
            if (d->operand_count != 2) break;
            if (p->type == CDISASM_OPERAND_MEMORY) {
                const int from = p[1].type == CDISASM_OPERAND_REGISTER ? storage(l, p[1].reg, &bits, &shift) : -1;
                control_store(l, p, from >= 0 && from < 8 && bits >= 16 && !shift ? l->control.reg[from] : 0);
                return true;
            }
            if (to < 0 || to > 7 || to == 4) break;
            /* mov ah, 0xc: the low byte stays, precision does not matter to a conversion. */
            if (bits == 8 && shift == 8 && constant && d->name_id == CDISASM_X86_NAME_MOV && ((uint32_t)p[1].imm & 0xff) == 0xc && l->control.reg[to]) l->control.reg[to] = 2;
            else l->control.reg[to] = bits >= 16 && p[1].size >= 2 ? control_loaded(l, p + 1) : 0;
            return true;
        case CDISASM_X86_NAME_OR:
            if (to < 0 || to > 7 || to == 4) break;
            if (l->control.reg[to] && constant && ((bits == 8 && shift == 8 && ((uint32_t)p[1].imm & 0xff) == 0xc) || (bits >= 16 && (uint32_t)p[1].imm == 0xc00))) l->control.reg[to] = 2;
            else l->control.reg[to] = 0;
            return true;
        case CDISASM_X86_NAME_LEA:
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
        case CDISASM_X86_NAME_AND:
        case CDISASM_X86_NAME_XOR:
            if (to < 0 || to > 7 || to == 4 || to == 5) break;
            l->control.reg[to] = 0;
            return true;
        case CDISASM_X86_NAME_CMP:
        case CDISASM_X86_NAME_TEST: return true;
        case CDISASM_X86_NAME_FADD:
        case CDISASM_X86_NAME_FADDP:
        case CDISASM_X86_NAME_FSUB:
        case CDISASM_X86_NAME_FSUBP:
        case CDISASM_X86_NAME_FSUBR:
        case CDISASM_X86_NAME_FSUBRP:
        case CDISASM_X86_NAME_FMUL:
        case CDISASM_X86_NAME_FMULP:
        case CDISASM_X86_NAME_FDIV:
        case CDISASM_X86_NAME_FDIVP:
        case CDISASM_X86_NAME_FDIVR:
        case CDISASM_X86_NAME_FDIVRP:
        case CDISASM_X86_NAME_FIADD:
        case CDISASM_X86_NAME_FIMUL:
        case CDISASM_X86_NAME_FISUB:
        case CDISASM_X86_NAME_FISUBR:
        case CDISASM_X86_NAME_FIDIV:
        case CDISASM_X86_NAME_FIDIVR:
        case CDISASM_X86_NAME_FILD:
        case CDISASM_X86_NAME_FLDZ:
        case CDISASM_X86_NAME_FLD1:
        case CDISASM_X86_NAME_FXCH:
        case CDISASM_X86_NAME_FCHS:
        case CDISASM_X86_NAME_FABS:
        case CDISASM_X86_NAME_FSQRT:
        case CDISASM_X86_NAME_FSIN:
        case CDISASM_X86_NAME_FCOS:
        case CDISASM_X86_NAME_FSINCOS:
        case CDISASM_X86_NAME_FPTAN:
        case CDISASM_X86_NAME_FPATAN:
            /* Neither a general register nor memory changes, but they round. */
            return !l->control.truncating;
        default: break;
    }
    if (l->control.truncating) return false;
    memset(&l->control, 0, sizeof(l->control));
    return true;
}
/* A signed 16, 32 or 64 bit integer in memory, exactly, as an 80-bit value. */
static xdc_ir_id x87_whole(x64_lifter *l, const cdisasm_opcode *p)
{
    const unsigned from = p->size * 8u;
    if (p->type != CDISASM_OPERAND_MEMORY || (from != 16 && from != 32 && from != 64)) return XDC_IR_NONE;
    xdc_ir_id raw = read_operand(l, p, from);
    if (from == 16) raw = resize(l, raw, 16, 32, true);
    xdc_ir_type whole = integer(from == 64 ? 64 : 32);
    whole.is_signed = true;
    xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), xdc_ir_make(l->graph, XDC_IR_COPY, whole, &raw, 1, 0, origin(l, 1))};
    xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_FP_I_TO_F, float_type(80), args, 2, 0, origin(l, 0));
    return x87_after(l, args[0], value) ? value : XDC_IR_NONE;
}
/* The forms C compilers of x86-16 and x86-32 use beyond the Ghidra-conformant set. */
static int x87_c_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    switch (d->name_id) {
        case CDISASM_X86_NAME_WAIT: return 1;
        case CDISASM_X86_NAME_FCMOVB:
        case CDISASM_X86_NAME_FCMOVBE:
        case CDISASM_X86_NAME_FCMOVE:
        case CDISASM_X86_NAME_FCMOVU:
        case CDISASM_X86_NAME_FCMOVNB:
        case CDISASM_X86_NAME_FCMOVNBE:
        case CDISASM_X86_NAME_FCMOVNE:
        case CDISASM_X86_NAME_FCMOVNU: {
            const unsigned name = d->name_id;
            const int when = name == CDISASM_X86_NAME_FCMOVB || name == CDISASM_X86_NAME_FCMOVNB     ? 2
                             : name == CDISASM_X86_NAME_FCMOVBE || name == CDISASM_X86_NAME_FCMOVNBE ? 3
                             : name == CDISASM_X86_NAME_FCMOVE || name == CDISASM_X86_NAME_FCMOVNE   ? 4
                                                                                                     : 11;
            const bool negated = name == CDISASM_X86_NAME_FCMOVNB || name == CDISASM_X86_NAME_FCMOVNBE || name == CDISASM_X86_NAME_FCMOVNE || name == CDISASM_X86_NAME_FCMOVU;
            const cdisasm_opcode *other = p + (d->operand_count ? d->operand_count - 1 : 0);
            if (!d->operand_count || other->type != CDISASM_OPERAND_REGISTER || other->reg < CDISASM_X86_REG_ST0 || (unsigned)(other->reg - CDISASM_X86_REG_ST0) >= l->x87_depth) return -1;
            xdc_ir_id test = condition(l, when), in[3];
            in[0] = negated ? invert(l, test) : test;
            in[1] = x87_double_bits(l, l->x87[other->reg - CDISASM_X86_REG_ST0]);
            in[2] = x87_double_bits(l, l->x87[0]);
            xdc_ir_id wide;
            if (in[1] != XDC_IR_NONE && in[2] != XDC_IR_NONE)
                wide = x87_widen(l, bitcast(l, make(l, XDC_IR_SELECT, 64, in, 3, 0, 0), float_type(64)));
            else {
                /* A conditional move after FCOMI keeps the selected value
                 * in the register stack, without rounding it to double. */
                in[1] = l->x87[other->reg - CDISASM_X86_REG_ST0];
                in[2] = l->x87[0];
                wide = xdc_ir_make(l->graph, XDC_IR_SELECT, float_type(80), in, 3, 0, origin(l, 0));
            }
            if (wide == XDC_IR_NONE) return -1;
            l->x87[0] = wide;
            return 1;
        }
        case CDISASM_X86_NAME_FIADD:
        case CDISASM_X86_NAME_FIMUL:
        case CDISASM_X86_NAME_FISUB:
        case CDISASM_X86_NAME_FISUBR:
        case CDISASM_X86_NAME_FIDIV:
        case CDISASM_X86_NAME_FIDIVR: {
            const bool reverse = d->name_id == CDISASM_X86_NAME_FISUBR || d->name_id == CDISASM_X86_NAME_FIDIVR;
            const xdc_ir_op op = d->name_id == CDISASM_X86_NAME_FIADD ? XDC_IR_FP_ADD : d->name_id == CDISASM_X86_NAME_FIMUL ? XDC_IR_FP_MUL
                                 : d->name_id == CDISASM_X86_NAME_FISUB || d->name_id == CDISASM_X86_NAME_FISUBR ? XDC_IR_FP_SUB : XDC_IR_FP_DIV;
            const xdc_ir_id value = d->operand_count && l->x87_depth ? x87_whole(l, p + d->operand_count - 1) : XDC_IR_NONE;
            if (value == XDC_IR_NONE) return -1;
            l->x87[0] = reverse ? x87_arith(l, op, value, l->x87[0]) : x87_arith(l, op, l->x87[0], value);
            return l->x87[0] != XDC_IR_NONE ? 1 : -1;
        }
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVZX:
            /* The control word read back, by GCC 2 with the two bytes above it. */
            if (d->operand_count != 2 || p->type != CDISASM_OPERAND_REGISTER || p->size < 2 || p[1].type != CDISASM_OPERAND_MEMORY || p[1].size < 2 || !control_loaded(l, p + 1)) return 0;
            return write_register(l, p->reg, make(l, XDC_IR_UNDEFINED, p->size * 8u, NULL, 0, 0, 0)) ? 1 : -1;
        case CDISASM_X86_NAME_FNSTCW:
        case CDISASM_X86_NAME_FSTCW:
            /* What the word holds is not modelled, only where it goes. */
            if (l->control.truncating || !d->operand_count || p->size != 2 || !control_local(p)) return -1;
            control_store(l, p, 1);
            return write_operand(l, p, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, 0, 0)) ? 1 : -1;
        case CDISASM_X86_NAME_FLDCW: {
            unsigned char kind = d->operand_count ? control_loaded(l, p) : 0;
            if (!kind && d->operand_count && control_truncation(l, p)) kind = 2;
            if (!kind) return -1;
            l->control.truncating = kind == 2;
            return 1;
        }
        case CDISASM_X86_NAME_FIST:
        case CDISASM_X86_NAME_FISTP:
            if ((!l->control.truncating && l->x87_chopped != d->address) || !d->operand_count) return -1;
            control_store(l, p, 0);
            /* fall through */
        case CDISASM_X86_NAME_FISTTP: {
            const unsigned to = d->operand_count ? p->size * 8u : 0;
            if (p->type != CDISASM_OPERAND_MEMORY || (to != 32 && to != 64 && !(to == 16 && l->gpr == 16)) || !l->x87_depth) return -1;
            xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), l->x87[0]};
            xdc_ir_type whole = integer(to);
            whole.is_signed = true;
            xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_I, whole, args, 2, 1, origin(l, 0));
            return x87_after(l, args[0], value) && write_operand(l, p, value) && (d->name_id == CDISASM_X86_NAME_FIST || x87_pop(l)) ? 1 : -1;
        }
        case CDISASM_X86_NAME_FCHS:
        case CDISASM_X86_NAME_FABS: {
            /* On an exact widening: the sign bit of the narrow original. */
            const bool negate = d->name_id == CDISASM_X86_NAME_FCHS;
            if (!l->x87_depth) return -1;
            const xdc_ir_node *n = l->graph->nodes + l->x87[0];
            const unsigned bits = n->op == XDC_IR_FP_F_TO_F && n->input_count == 2 ? l->graph->nodes[n->inputs[1]].type.bits : 0;
            if (bits == 32 || bits == 64) {
                const uint64_t sign = UINT64_C(1) << (bits - 1);
                xdc_ir_id raw = bitcast(l, n->inputs[1], integer(bits));
                raw = binary(l, negate ? XDC_IR_XOR : XDC_IR_AND, bits, raw, xdc_ir_constant(l->graph, bits, negate ? sign : sign - 1));
                xdc_ir_id wide = x87_widen(l, bitcast(l, raw, float_type(bits)));
                if (wide == XDC_IR_NONE) return -1;
                l->x87[0] = wide;
                return 1;
            }
            if (!negate) return -1;
            xdc_ir_id minus = x87_widen(l, bitcast(l, xdc_ir_constant(l->graph, 64, UINT64_C(0xbff0000000000000)), float_type(64)));
            xdc_ir_id value = minus == XDC_IR_NONE ? minus : x87_arith(l, XDC_IR_FP_MUL, l->x87[0], minus);
            if (value == XDC_IR_NONE) return -1;
            l->graph->nodes[value].immediate = 1; /* A NaN changes its sign too: printed as a negation. */
            l->x87[0] = value;
            return 1;
        }
        default: return 0;
    }
}
/* The register stack as this instruction leaves it, for each successor. */
static bool x87_leave(x64_lifter *l, size_t off)
{
    enum { WAITING = 512 };
    const cdisasm_instruction *d = l->instruction;
    const bool jump = (d->opcode_groups & CDISASM_GROUP_JUMP) != 0;
    size_t to[2];
    unsigned count = 0;
    uint64_t target;
    if (d->name_id == CDISASM_X86_NAME_RET || call_return_at(l, d->address) || truncation_tail(l, d)) return true;
    if (jump && direct_target(d, &target) && target >= l->input->address && target - l->input->address < l->input->code_size)
        to[count++] = (size_t)(target - l->input->address);
    if (!jump || d->name_id != CDISASM_X86_NAME_JMP) to[count++] = off + d->opcode_size;
    for (unsigned i = 0; i < count; i++) {
        size_t k = 0;
        if (to[i] <= off || to[i] >= l->input->code_size || l->x87_carry[to[i]] || l->spliced_count) continue;
        if (!l->x87_waiting && !(l->x87_waiting = calloc(WAITING, sizeof(*l->x87_waiting)))) return false;
        while (k < l->x87_waiting_count && l->x87_waiting[k].at != to[i]) k++;
        if (k == WAITING) continue;
        struct x87_waiting *w = l->x87_waiting + k;
        if (k == l->x87_waiting_count) {
            l->x87_waiting_count++;
            w->at = to[i];
            w->depth = l->x87_depth;
            w->seen = 0;
            w->same = true;
            memcpy(w->x87, l->x87, sizeof(w->x87));
            memcpy(w->cc, l->x87_cc, sizeof(w->cc));
        }
        w->seen++;
        if (w->depth != l->x87_depth || memcmp(w->x87, l->x87, sizeof(w->x87[0]) * w->depth)) w->same = false;
        if (memcmp(w->cc, l->x87_cc, sizeof(w->cc)))
            for (unsigned c = 0; c < 3; c++) w->cc[c] = XDC_IR_NONE;
    }
    return true;
}
/* Where control goes from an instruction, by offset: at most `room`. */
static size_t x87_successors(const x64_lifter *l, size_t off, size_t *to, size_t room)
{
    const cdisasm_instruction *d = l->instructions + l->map[off];
    const bool jump = (d->opcode_groups & CDISASM_GROUP_JUMP) != 0;
    size_t count = 0;
    uint64_t target;
    if (d->name_id == CDISASM_X86_NAME_RET || d->name_id == CDISASM_X86_NAME_INT3 || ends_program(l, d) || call_return_at(l, d->address) || truncation_tail(l, d)) return 0;
    if (jump && direct_target(d, &target)) {
        if (target >= l->input->address && target - l->input->address < l->input->code_size) to[count++] = (size_t)(target - l->input->address);
    } else if (jump)
        for (size_t j = 0; j < l->jump_count; j++) {
            const x64_jump_site *site = l->jumps + j;
            if (site->address != d->address || !site->resolved) continue;
            for (unsigned k = 0; k <= site->proof.count && count < room; k++) {
                const uint64_t at = k < site->proof.count ? site->proof.targets[k] : site->default_address;
                if (at >= l->input->address && at - l->input->address < l->input->code_size) to[count++] = (size_t)(at - l->input->address);
            }
        }
    if (d->name_id != CDISASM_X86_NAME_JMP && off + d->opcode_size < l->input->code_size && count < room) to[count++] = off + d->opcode_size;
    return count;
}
/* Where ESP stands at every instruction, for telling which operands name one
 * frame slot. Only a choice of width rests on it, never a value. */
static bool find_places(x64_lifter *l)
{
    const size_t size = l->input->code_size;
    size_t *queue = malloc(size * 2 * sizeof(*queue)), to[XDC_JUMPTABLE_MAX_CASES + 2], head = 0, tail = 0;
    unsigned char *seen = calloc(size, 1);
    free(l->sp_places);
    l->sp_places = malloc(size * sizeof(*l->sp_places));
    if (!queue || !seen || !l->sp_places) {
        free(queue);
        free(seen);
        return false;
    }
    for (size_t i = 0; i < size; i++) l->sp_places[i] = X64_NO_PLACE;
    l->bp_place = X64_NO_PLACE;
    unsigned frames = 0;
    l->sp_places[l->entry] = 0;
    seen[l->entry] = 1;
    queue[tail++] = l->entry;
    while (head < tail) {
        const size_t off = queue[head++];
        const cdisasm_instruction *d = l->instructions + l->map[off];
        const cdisasm_opcode *p = d->opcode;
        const bool to_sp = d->operand_count && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_ESP;
        int32_t at = l->sp_places[off];
        uint64_t target;
        if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_EBP &&
            p[1].type == CDISASM_OPERAND_REGISTER && p[1].reg == CDISASM_X86_REG_ESP)
            l->bp_place = frames++ ? X64_NO_PLACE : at;
        if (at == X64_NO_PLACE) {
        } else if (d->name_id == CDISASM_X86_NAME_PUSH) at -= 4;
        else if (d->name_id == CDISASM_X86_NAME_POP) at = to_sp ? X64_NO_PLACE : at + 4;
        else if (d->name_id == CDISASM_X86_NAME_CALL) {
            const xdc_x64_callee *callee = indirect_contract(l, d->address);
            if (!callee && direct_target(d, &target)) callee = callee_at(l, target);
            if (callee) at += (int32_t)callee->stack_pop;
        } else if (to_sp && (d->name_id == CDISASM_X86_NAME_ADD || d->name_id == CDISASM_X86_NAME_SUB) && p[1].type == CDISASM_OPERAND_IMMEDIATE &&
                   (uint32_t)p[1].imm + 0x100000u < 0x200000u && at > -0x1000000 && at < 0x1000000)
            at += d->name_id == CDISASM_X86_NAME_ADD ? (int32_t)(uint32_t)p[1].imm : -(int32_t)(uint32_t)p[1].imm;
        else if ((to_sp && d->name_id != CDISASM_X86_NAME_CMP && d->name_id != CDISASM_X86_NAME_TEST) || d->name_id == CDISASM_X86_NAME_LEAVE) at = X64_NO_PLACE;
        const size_t count = x87_successors(l, off, to, sizeof(to) / sizeof(*to));
        for (size_t i = 0; i < count; i++) {
            if (l->map[to[i]] == XDC_IR_NONE || seen[to[i]]) continue;
            seen[to[i]] = 1;
            l->sp_places[to[i]] = at;
            queue[tail++] = to[i];
        }
    }
    free(queue);
    free(seen);
    return true;
}
/* The x87 stack depth at every instruction: 0 at the entry, changed by each
 * instruction the same way whatever path came to it; -1 where two paths
 * disagree or it is not known. */
static bool x87_find_depths(x64_lifter *l)
{
    const size_t size = l->input->code_size;
    enum { UNSEEN = -2, UNKNOWN = -1 };
    size_t *queue = malloc(size * 10 * sizeof(*queue)), to[XDC_JUMPTABLE_MAX_CASES + 2], head = 0, tail = 0;
    free(l->x87_depths);
    l->x87_depths = malloc(size);
    if (!l->x87_need) l->x87_need = calloc(size, 1);
    if (!queue || !l->x87_depths || !l->x87_need) {
        free(queue);
        return false;
    }
    memset(l->x87_depths, UNSEEN, size);
    l->x87_depths[l->entry] = 0;
    queue[tail++] = l->entry;
    /* Each offset is queued when first reached and when it becomes unknown. */
    while (head < tail) {
        const size_t off = queue[head++];
        const cdisasm_instruction *d = l->instructions + l->map[off];
        int depth = l->x87_depths[off];
        if (depth >= 0) {
            int effect = 0;
            if (d->name_id == CDISASM_X86_NAME_CALL) {
                uint64_t target;
                const xdc_x64_callee *callee = indirect_contract(l, d->address);
                if (!callee && direct_target(d, &target)) callee = callee_at(l, target);
                effect = callee && callee->return_type.kind == XDC_IR_FLOAT && !callee->xmm_result;
                const unsigned conversion = truncation_call(l, d);
                if (conversion) effect = conversion == XDC_X86_HELPER_DTOL3 ? 0 : -1;
            } else effect = xdc_x86_x87_effect(d, (unsigned)depth);
            depth = effect == XDC_X86_X87_UNKNOWN || depth + effect < 0 || depth + effect > 8 ? UNKNOWN : depth + effect;
        }
        const size_t count = x87_successors(l, off, to, sizeof(to) / sizeof(*to));
        for (size_t i = 0; i < count; i++) {
            const int old = l->x87_depths[to[i]];
            if (l->map[to[i]] == XDC_IR_NONE || old == UNKNOWN || old == depth) continue;
            l->x87_depths[to[i]] = (signed char)(old == UNSEEN ? depth : UNKNOWN);
            queue[tail++] = to[i];
        }
    }
    free(queue);
    return true;
}
/* Before control leaves this instruction for a join that takes its values from
 * the slot variables, write them: the raw bits of a double where the value is
 * exactly one, else the 80-bit value itself. */
static bool x87_write_slots(x64_lifter *l, size_t off)
{
    size_t to[XDC_JUMPTABLE_MAX_CASES + 2];
    bool needed = false;
    if (!l->x87_joined) return true;
    const size_t count = x87_successors(l, off, to, sizeof(to) / sizeof(*to));
    for (size_t i = 0; i < count; i++)
        if (l->x87_need[to[i]]) {
            if (l->x87_depths[to[i]] != (int)l->x87_depth) return false;
            needed = true;
        }
    for (unsigned i = 0; needed && i < l->x87_depth; i++) {
        const unsigned slot = l->x87_depth - 1 - i;
        const bool wide = l->x87_wide >> slot & 1;
        const xdc_ir_id value = wide ? l->x87[i] : x87_double_bits(l, l->x87[i]);
        if (value == XDC_IR_NONE) {
            if (l->graph->error || wide) return false;
            l->x87_wide |= 1u << slot;
            l->x87_again = true;
            return false;
        }
        if (!xdc_ir_write(l->graph, XDC_X64_X87_SLOT0 + slot, value)) return false;
    }
    return true;
}
/* At a join: what the predecessors wrote. The first time a join is met it is
 * only noted, and the graph is built again with those writes. */
static bool x87_read_slots(x64_lifter *l, size_t off)
{
    const int depth = l->x87_depths ? l->x87_depths[off] : -1;
    if (depth <= 0) return true;
    if (!l->x87_need[off]) {
        l->x87_need[off] = 1;
        l->x87_joined = l->x87_again = true;
        return false;
    }
    for (int i = 0; i < depth; i++) {
        const unsigned slot = (unsigned)(depth - 1 - i);
        const xdc_ir_id raw = xdc_ir_read(l->graph, XDC_X64_X87_SLOT0 + slot);
        l->x87[i] = l->x87_wide >> slot & 1 ? raw : x87_widen(l, bitcast(l, raw, float_type(64)));
        if (l->x87[i] == XDC_IR_NONE) return false;
    }
    l->x87_depth = (unsigned)depth;
    return true;
}
static xdc_ir_id x87_math(x64_lifter *l, xdc_ir_op op, xdc_ir_id a, xdc_ir_id b)
{
    xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), a, b};
    xdc_ir_id result = xdc_ir_make(l->graph, op, float_type(80), args, op == XDC_IR_FP_ATAN2 ? 3 : 2, 0, origin(l, 0));
    return x87_after(l, args[0], result) ? result : XDC_IR_NONE;
}
/* As with SSE math, DISPLAY assumes ordinary math inputs. C2 range
 * handling and the x87 approximation error are not C library operations. */
static int x87_math_instruction(x64_lifter *l, unsigned name)
{
    xdc_ir_op op;
    switch (name) {
        case CDISASM_X86_NAME_FSQRT: op = XDC_IR_FP_SQRT; break;
        case CDISASM_X86_NAME_FSIN:
        case CDISASM_X86_NAME_FSINCOS: op = XDC_IR_FP_SIN; break;
        case CDISASM_X86_NAME_FCOS: op = XDC_IR_FP_COS; break;
        case CDISASM_X86_NAME_FPTAN: op = XDC_IR_FP_TAN; break;
        case CDISASM_X86_NAME_FPATAN: op = XDC_IR_FP_ATAN2; break;
        default: return 0;
    }
    if (!l->x87_depth || (op == XDC_IR_FP_ATAN2 && l->x87_depth < 2)) return -1;
    for (unsigned i = 0; i < 3; i++) l->x87_cc[i] = XDC_IR_NONE;
    xdc_ir_id x = l->x87[0];
    if (op == XDC_IR_FP_ATAN2) {
        if (!x87_pop(l)) return -1;
        l->x87[0] = x87_math(l, op, l->x87[0], x);
        return l->x87[0] != XDC_IR_NONE ? 1 : -1;
    }
    l->x87[0] = x87_math(l, op, x, XDC_IR_NONE);
    if (l->x87[0] == XDC_IR_NONE) return -1;
    /* FSINCOS leaves cos above sin. FPTAN leaves 1 above tan. */
    if (name == CDISASM_X86_NAME_FSINCOS) return x87_push(l, x87_math(l, XDC_IR_FP_COS, x, XDC_IR_NONE)) ? 1 : -1;
    if (name == CDISASM_X86_NAME_FPTAN) {
        xdc_ir_id one = bitcast(l, xdc_ir_constant(l->graph, 64, UINT64_C(0x3ff0000000000000)), float_type(64));
        return x87_push(l, x87_widen(l, one)) ? 1 : -1;
    }
    return 1;
}
/* 1 lifted, 0 not an x87 instruction handled here, -1 unsupported form. */
static int x87_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    unsigned name = d->name_id;
    bool arith = name == CDISASM_X86_NAME_FADD || name == CDISASM_X86_NAME_FADDP || name == CDISASM_X86_NAME_FSUB || name == CDISASM_X86_NAME_FSUBP ||
                 name == CDISASM_X86_NAME_FSUBR || name == CDISASM_X86_NAME_FSUBRP || name == CDISASM_X86_NAME_FMUL || name == CDISASM_X86_NAME_FMULP ||
                 name == CDISASM_X86_NAME_FDIV || name == CDISASM_X86_NAME_FDIVP || name == CDISASM_X86_NAME_FDIVR || name == CDISASM_X86_NAME_FDIVRP;
    /* FCOMI: the comparison goes to the integer flags instead. */
    const bool flags = l->input->c_division && l->gpr != 64 && (name == CDISASM_X86_NAME_FCOMI || name == CDISASM_X86_NAME_FCOMIP || name == CDISASM_X86_NAME_FUCOMI || name == CDISASM_X86_NAME_FUCOMIP);
    bool compare = name == CDISASM_X86_NAME_FCOM || name == CDISASM_X86_NAME_FCOMP || name == CDISASM_X86_NAME_FCOMPP || name == CDISASM_X86_NAME_FUCOM ||
                   name == CDISASM_X86_NAME_FUCOMP || name == CDISASM_X86_NAME_FUCOMPP || flags;
    /* FTST: against +0.0; FICOM: against an integer in memory. */
    const bool whole = l->input->c_division && l->gpr != 64 && (name == CDISASM_X86_NAME_FICOM || name == CDISASM_X86_NAME_FICOMP), zero = l->input->c_division && l->gpr != 64 && name == CDISASM_X86_NAME_FTST;
    compare = compare || whole || zero;
    if (l->input->c_division && !l->machine && l->gpr != 64) {
        if (!control_follow(l)) return -1;
        const int c_form = x87_c_instruction(l);
        if (c_form) return c_form;
    }
    if (l->input->c_division && !l->machine) {
        const int math = x87_math_instruction(l, name);
        if (math) return math;
    }
    /* FILD converts a signed memory integer directly to extended precision
     * in all three modes, including a System V red-zone spill. */
    if (name == CDISASM_X86_NAME_FILD && l->input->c_division && !l->machine)
        return d->operand_count == 1 && x87_push(l, x87_whole(l, p)) ? 1 : -1;
    if (name != CDISASM_X86_NAME_FLD && name != CDISASM_X86_NAME_FST && name != CDISASM_X86_NAME_FSTP && name != CDISASM_X86_NAME_FXCH && name != CDISASM_X86_NAME_FLDZ &&
        name != CDISASM_X86_NAME_FLD1 && !arith && !compare && name != CDISASM_X86_NAME_FNSTSW && name != CDISASM_X86_NAME_FSTSW)
        return 0;
    if (l->machine) return -1;
    if (compare) {
        /* C0/C2/C3 from ST0 against the source (memory, st(i), default st1):
         * the comparison byte uses the comiss encoding (bit0 less or
         * unordered, bit1 unordered, bit2 equal or unordered), which is
         * C0, C2, C3. FUCOM* is the quiet form. Exact widenings of equal
         * width on both sides compare their narrow originals. */
        bool pop2 = name == CDISASM_X86_NAME_FCOMPP || name == CDISASM_X86_NAME_FUCOMPP;
        bool pop = pop2 || name == CDISASM_X86_NAME_FCOMIP || name == CDISASM_X86_NAME_FUCOMIP || name == CDISASM_X86_NAME_FCOMP || name == CDISASM_X86_NAME_FUCOMP || name == CDISASM_X86_NAME_FICOMP;
        bool quiet = name == CDISASM_X86_NAME_FUCOMI || name == CDISASM_X86_NAME_FUCOMIP || name == CDISASM_X86_NAME_FUCOM || name == CDISASM_X86_NAME_FUCOMP || name == CDISASM_X86_NAME_FUCOMPP;
        if (!l->x87_depth) return -1;
        xdc_ir_id right;
        if (zero) right = x87_widen(l, bitcast(l, xdc_ir_constant(l->graph, 64, 0), float_type(64)));
        else if (d->operand_count && p[d->operand_count - 1].type == CDISASM_OPERAND_MEMORY) {
            if (pop2) return -1;
            right = whole ? x87_whole(l, p + d->operand_count - 1) : x87_memory(l, p + d->operand_count - 1);
        } else {
            int i = d->operand_count ? x87_index(l, p + d->operand_count - 1) : l->x87_depth > 1 ? 1 : -1;
            if (i < 0 || (!i && !l->input->c_division)) return -1; /* Against itself: is it a NaN. */
            right = l->x87[i];
        }
        xdc_ir_id left = l->x87[0];
        if (right == XDC_IR_NONE || (pop2 && l->x87_depth < 2)) return -1;
        const xdc_ir_node *a = l->graph->nodes + left, *b = l->graph->nodes + right;
        if (a->op == XDC_IR_FP_F_TO_F && b->op == XDC_IR_FP_F_TO_F && a->input_count == 2 && b->input_count == 2 &&
            l->graph->nodes[a->inputs[1]].type.bits == l->graph->nodes[b->inputs[1]].type.bits) {
            left = a->inputs[1];
            right = b->inputs[1];
        } else if (l->input->c_division && l->gpr != 64 && !l->machine) {
            const xdc_ir_id narrow_right = x87_is_zero(l, left) ? x87_signed(l, right) : x87_double(l, right), narrow_left = x87_is_zero(l, right) ? x87_signed(l, left) : x87_double(l, left);
            /* A product or a carried x87 value need not be representable
             * as a double. Keep both original operands in that case. */
            if (narrow_left != XDC_IR_NONE && narrow_right != XDC_IR_NONE) {
                left = narrow_left;
                right = narrow_right;
            } else if (l->graph->error) return -1;
        }
        xdc_ir_id state = xdc_ir_read(l->graph, XDC_X64_FP_STATE), args[] = {state, left, right};
        xdc_ir_id value = xdc_ir_make(l->graph, XDC_IR_FP_COMPARE, integer(8), args, 3, quiet, origin(l, 0));
        if (value == XDC_IR_NONE || !x87_after(l, state, value)) return -1;
        if (flags) {
            if (!xdc_ir_write(l->graph, XDC_X64_CF, make(l, XDC_IR_EXTRACT, 1, &value, 1, 0, 0)) ||
                !xdc_ir_write(l->graph, XDC_X64_PF, make(l, XDC_IR_EXTRACT, 1, &value, 1, 1, 0)) ||
                !xdc_ir_write(l->graph, XDC_X64_ZF, make(l, XDC_IR_EXTRACT, 1, &value, 1, 2, 0)) ||
                !xdc_ir_write(l->graph, XDC_X64_OF, xdc_ir_constant(l->graph, 1, 0)) || !xdc_ir_write(l->graph, XDC_X64_SF, xdc_ir_constant(l->graph, 1, 0)))
                return -1;
        } else
            for (unsigned k = 0; k < 3; k++) l->x87_cc[k] = make(l, XDC_IR_EXTRACT, 1, &value, 1, k, 0);
        if (pop && !x87_pop(l)) return -1;
        if (pop2 && !x87_pop(l)) return -1;
        return 1;
    }
    if (name == CDISASM_X86_NAME_FNSTSW || name == CDISASM_X86_NAME_FSTSW) {
        /* The status word into AX: C0 bit 8, C2 bit 10, C3 bit 14; the
         * other bits (TOP, exception flags) are not modelled. */
        if (d->operand_count != 1 || p->type != CDISASM_OPERAND_REGISTER || p->reg != CDISASM_X86_REG_AX || l->x87_cc[0] == XDC_IR_NONE) return -1;
        static const unsigned position[3] = {8, 10, 14};
        /* Its unmodelled fields are no part of an ABI result when AL
         * subsequently receives a byte. A real read still needs proof. */
        xdc_ir_id word = make(l, XDC_IR_UNDEFINED, 16, NULL, 0, XDC_X64_NO_RESULT, 0);
        for (unsigned k = 0; k < 3; k++) {
            xdc_ir_id in[] = {word, l->x87_cc[k]};
            word = make(l, XDC_IR_INSERT, 16, in, 2, position[k], 0);
        }
        l->x87_status = d->address + d->opcode_size;
        return word != XDC_IR_NONE && write_register(l, CDISASM_X86_REG_AX, word) ? 1 : -1;
    }
    if (name == CDISASM_X86_NAME_FLDZ || name == CDISASM_X86_NAME_FLD1) {
        xdc_ir_id raw = bitcast(l, xdc_ir_constant(l->graph, 64, name == CDISASM_X86_NAME_FLD1 ? UINT64_C(0x3ff0000000000000) : 0), float_type(64));
        return x87_push(l, x87_widen(l, raw)) ? 1 : -1;
    }
    if (name == CDISASM_X86_NAME_FLD) {
        if (d->operand_count != 1) return -1;
        if (p->type == CDISASM_OPERAND_REGISTER) {
            int i = x87_index(l, p);
            return i >= 0 && x87_push(l, l->x87[i]) ? 1 : -1;
        }
        return x87_push(l, x87_memory(l, p)) ? 1 : -1;
    }
    if (name == CDISASM_X86_NAME_FXCH) {
        int i = d->operand_count ? x87_index(l, p + d->operand_count - 1) : l->x87_depth > 1 ? 1 : -1;
        if (i < 0 || !l->x87_depth) return -1;
        xdc_ir_id t = l->x87[0];
        l->x87[0] = l->x87[i];
        l->x87[i] = t;
        return 1;
    }
    if (name == CDISASM_X86_NAME_FST || name == CDISASM_X86_NAME_FSTP) {
        if (d->operand_count != 1 || !l->x87_depth) return -1;
        xdc_ir_id value = l->x87[0];
        if (p->type == CDISASM_OPERAND_REGISTER) {
            if (p->reg < CDISASM_X86_REG_ST0 || p->reg > CDISASM_X86_REG_ST7) return -1;
            unsigned i = (unsigned)(p->reg - CDISASM_X86_REG_ST0);
            /* FST(P) writes the destination without reading it. Keep the
             * live slots contiguous, including when ST(1) was empty. */
            if (xdc_x86_x87_store_extends(d, l->x87_depth)) l->x87_depth++;
            if (i >= l->x87_depth) return -1;
            l->x87[i] = value;
        } else if (p->type == CDISASM_OPERAND_MEMORY && p->size == 10) {
            xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), address(l, p), value};
            if (in[1] == XDC_IR_NONE) return -1;
            xdc_ir_id store = xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0));
            if (store == XDC_IR_NONE) return -1;
            l->graph->nodes[store].effects = XDC_IR_EFFECT_WRITE;
            if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, store)) return -1;
        } else if (p->type == CDISASM_OPERAND_MEMORY && (p->size == 4 || p->size == 8)) {
            xdc_ir_id args[] = {xdc_ir_read(l->graph, XDC_X64_FP_STATE), value};
            xdc_ir_id narrow = xdc_ir_make(l->graph, XDC_IR_FP_F_TO_F, float_type(p->size * 8), args, 2, 0, origin(l, 0));
            if (!x87_after(l, args[0], narrow) || !write_operand(l, p, bitcast(l, narrow, integer(p->size * 8)))) return -1;
        } else return -1;
        return name == CDISASM_X86_NAME_FSTP && !x87_pop(l) ? -1 : 1;
    }
    xdc_ir_op op = name == CDISASM_X86_NAME_FADD || name == CDISASM_X86_NAME_FADDP                                                                        ? XDC_IR_FP_ADD
                   : name == CDISASM_X86_NAME_FMUL || name == CDISASM_X86_NAME_FMULP                                                                      ? XDC_IR_FP_MUL
                   : name == CDISASM_X86_NAME_FSUB || name == CDISASM_X86_NAME_FSUBP || name == CDISASM_X86_NAME_FSUBR || name == CDISASM_X86_NAME_FSUBRP ? XDC_IR_FP_SUB
                                                                                                                                                          : XDC_IR_FP_DIV;
    bool reverse = name == CDISASM_X86_NAME_FSUBR || name == CDISASM_X86_NAME_FSUBRP || name == CDISASM_X86_NAME_FDIVR || name == CDISASM_X86_NAME_FDIVRP;
    bool pop = name == CDISASM_X86_NAME_FADDP || name == CDISASM_X86_NAME_FSUBP || name == CDISASM_X86_NAME_FSUBRP || name == CDISASM_X86_NAME_FMULP ||
               name == CDISASM_X86_NAME_FDIVP || name == CDISASM_X86_NAME_FDIVRP;
    if (!l->x87_depth) return -1;
    const cdisasm_opcode *memory = NULL;
    int destination = 0, source = -1;
    for (unsigned k = 0; k < d->operand_count; k++)
        if (p[k].type == CDISASM_OPERAND_MEMORY) memory = p + k;
    if (memory) {
        if (pop) return -1;
        xdc_ir_id value = x87_memory(l, memory);
        if (value == XDC_IR_NONE) return -1;
        xdc_ir_id result = reverse ? x87_arith(l, op, value, l->x87[0]) : x87_arith(l, op, l->x87[0], value);
        if (result == XDC_IR_NONE) return -1;
        l->x87[0] = result;
        return 1;
    }
    if (d->operand_count == 2) {
        destination = x87_index(l, p);
        source = x87_index(l, p + 1);
    } else if (d->operand_count == 1) {
        destination = 0;
        source = x87_index(l, p);
    } else if (pop && l->x87_depth >= 2) {
        destination = 1;
        source = 0;
    }
    if (destination < 0 || source < 0) return -1;
    /* SLEIGH order: a st(i) destination computes st0 OP st(i) for the
     * commutative forms (FADD/FMUL); SUB/DIV keep the architectural order. */
    bool commutative = op == XDC_IR_FP_ADD || op == XDC_IR_FP_MUL;
    xdc_ir_id left = reverse ? l->x87[source] : l->x87[destination], right = reverse ? l->x87[destination] : l->x87[source];
    if (commutative && destination && !source) {
        xdc_ir_id t = left;
        left = right;
        right = t;
    }
    xdc_ir_id result = x87_arith(l, op, left, right);
    if (result == XDC_IR_NONE) return -1;
    l->x87[destination] = result;
    return pop && !x87_pop(l) ? -1 : 1;
}
static bool instruction(x64_lifter *l);
/* SP +/- 8 for an inlined call's return-address push and its RET's pop. */
static bool adjust_sp(x64_lifter *l, int64_t delta)
{
    if (l->gpr == 32) delta /= 2;
    if (l->gpr == 16) delta /= 4;
    return xdc_ir_write(l->graph, XDC_X64_SP,
                        binary(l, XDC_IR_ADD, l->gpr, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, l->gpr, (uint64_t)delta & xdc_pc_width_mask(l->gpr))));
}
/* What real mode adds to the shared lowering: segment registers, the string
 * steps, LOOP and JCXZ, word and byte shifts by CL, and rotates through the
 * carry. 1 lowered, -1 refused, 0 not one of these.
 *
 * The incoming segment numbers are unspecified. ES can be the original
 * data segment, an explicit value from a far pointer, or unknown. Track
 * explicit values along one straight line, as for the near-data fact. */
static bool real_segment(const cdisasm_opcode *p)
{
    return p->type == CDISASM_OPERAND_REGISTER && p->reg >= CDISASM_X86_REG_ES && p->reg <= CDISASM_X86_REG_DS;
}
/* A changed DS cannot silently become the default data segment at a
 * join, call or implicit string operation. */
static bool real_data_flow(const x64_lifter *l, size_t off)
{
    const cdisasm_instruction *d = l->instruction;
    if (l->ds_value == XDC_IR_NONE) return true;
    if (!l->x87_carry[off] || (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL))) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_LODSB: case CDISASM_X86_NAME_LODSW:
        case CDISASM_X86_NAME_MOVSB: case CDISASM_X86_NAME_MOVSW:
        case CDISASM_X86_NAME_CMPSB: case CDISASM_X86_NAME_CMPSW: return false;
        case CDISASM_X86_NAME_PUSH: return !d->operand_count || !real_segment(d->opcode) || d->opcode[0].reg != CDISASM_X86_REG_DS;
        default: return true;
    }
}
static xdc_ir_id real_pair(x64_lifter *l, unsigned low, unsigned high)
{
    return join_words16(l, xdc_ir_read(l->graph, low), xdc_ir_read(l->graph, high));
}
static bool real_write_pair(x64_lifter *l, unsigned low, unsigned high, xdc_ir_id value)
{
    return value != XDC_IR_NONE && xdc_ir_write(l->graph, low, resize(l, value, 32, 16, false)) &&
           xdc_ir_write(l->graph, high, resize(l, binary(l, XDC_IR_LSHR, 32, value, xdc_ir_constant(l->graph, 8, 16)), 32, 16, false));
}
static xdc_ir_id real_stack_long(x64_lifter *l, unsigned offset)
{
    xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), binary(l, XDC_IR_ADD, 16, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, 16, offset))};
    xdc_ir_id value = make(l, XDC_IR_LOAD, 32, in, 2, 0, 0);
    if (value != XDC_IR_NONE) l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
    return value;
}
/* One end of a structure copy, `step` bytes on: an offset in the near data
 * (DS or SS as the function was entered with), or the far pointer that an
 * explicit segment makes of it, as address16() has it. */
static xdc_ir_id real_copy_at(x64_lifter *l, xdc_ir_id segment, xdc_ir_id offset, xdc_ir_id step)
{
    xdc_ir_id value = step == XDC_IR_NONE ? offset : binary(l, XDC_IR_ADD, 16, offset, step);
    if (segment != XDC_IR_NONE && value != XDC_IR_NONE) {
        const xdc_ir_id args[] = {segment, value};
        value = intrinsic(l, XDC_INTRINSIC_FAR16, 32, args, 2, 0);
        if (value != XDC_IR_NONE) l->graph->nodes[value].type.kind = XDC_IR_POINTER;
    }
    return value;
}
static bool real_copy_step(x64_lifter *l, const xdc_ir_id *segment, const xdc_ir_id *offset, xdc_ir_id step, unsigned bits)
{
    xdc_ir_id from[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), real_copy_at(l, segment[0], offset[0], step)};
    const xdc_ir_id value = from[1] == XDC_IR_NONE ? XDC_IR_NONE : make(l, XDC_IR_LOAD, bits, from, 2, 0, 0);
    if (value == XDC_IR_NONE) return false;
    l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
    const xdc_ir_id to = real_copy_at(l, segment[1], offset[1], step);
    return to != XDC_IR_NONE && store_at(l, to, value);
}
/* Borland's SCOPY@ and SPUSH@ (xxdecompiler_pseudoc_x86_real.c): CX bytes
 * from one far pointer to another. SCOPY@ finds both on the stack, the source
 * pushed last, and removes them; SPUSH@ takes the source in DX:AX and makes
 * the destination itself, CX bytes below the stack pointer, where they stay
 * as the structure argument of the call that follows.
 *
 * The segment half of a pointer has no value in C. It is the near data
 * segment where it was pushed or copied from DS or SS on the straight line
 * that leads here, a far pointer's where it has a value of its own (a word
 * of an argument, LES, a far result), and anything else refuses.
 *
 * The size is the constant the compiler loaded into CX. A small copy is
 * stated word by word and then the odd byte, in the order of the routine; a
 * large one as the loop over its bytes, which CX counts down. Turbo C 1.0
 * copies bytes, and from the end where the source lies above the destination:
 * the same result unless the two overlap without being the same object, which
 * no structure assignment of C does. */
static bool real_copy(x64_lifter *l, unsigned code, bool far_call, bool dx_data)
{
    const cdisasm_instruction *d = l->instruction;
    xdc_ir_graph *g = l->graph;
    const bool push = (code & 0xff) == XDC_X86_HELPER16_PUSH;
    const unsigned lost = code >> 8 & 0xff;
    const xdc_ir_id count = xdc_ir_read(g, 1);
    xdc_ir_id sp = xdc_ir_read(g, XDC_X64_SP);
    if (far_call == ((code & XDC_X86_HELPER16_NEAR) != 0))
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "a structure copy routine called near at its far entry, or far at its near one", d->address);
    const x64_string_site *site = NULL;
    uint64_t size = 0;
    xdc_ir_id segment[2] = {XDC_IR_NONE, XDC_IR_NONE}, offset[2] = {XDC_IR_NONE, XDC_IR_NONE};
    if (!l->lower_strings) {
        /* The size is not proved yet: record it, as a repeated string
         * instruction does, and say no more than that memory changed. */
        if (l->string_count >= l->input->code_size) return false;
        l->strings[l->string_count++] = (x64_string_site){d->address, count, 1, 0, false, {XDC_IR_NONE, XDC_IR_NONE}, push};
        xdc_ir_id deps[] = {xdc_ir_read(g, XDC_X64_MEMORY), count};
        if (!xdc_ir_write(g, XDC_X64_MEMORY, xdc_ir_make(g, XDC_IR_MEMORY_CLOBBER, memory_type(), deps, 2, 0, origin(l, 0)))) return false;
        sp = push ? binary(l, XDC_IR_SUB, 16, sp, count) : binary(l, XDC_IR_ADD, 16, sp, xdc_ir_constant(g, 16, 8));
    } else {
        for (size_t i = 0; i < l->string_count; i++)
            if (l->strings[i].address == d->address) site = l->strings + i;
        if (!site) return false;
        if (!site->proven && !site->repeats)
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "a structure copy whose size is not a constant", d->address);
        size = site->repeats;
        /* The signed 16-bit stack depth must describe the entire copy. */
        if (push && (!size || (size & 1) || size > INT16_MAX || !site->proven))
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "a structure argument of an odd size, or too large to state as its words", d->address);
        if (push) {
            /* A DX that no value was put into makes a pointer that is refused where it is read. */
            if (!dx_data) segment[0] = xdc_ir_read(g, 2);
            offset[0] = xdc_ir_read(g, 0);
            offset[1] = sp = binary(l, XDC_IR_SUB, 16, sp, xdc_ir_constant(g, 16, size));
            l->dirty_slots = size >= 64 ? 0 : l->dirty_slots << (size / 2);
        } else {
            /* Above the CS that was pushed in front of a near call. */
            const unsigned first = far_call && !xdc_x86_far(d);
            for (unsigned i = 0; i < 2; i++) {
                if (l->pushed[first + 2 * i].kind != 2 || !l->pushed[first + 2 * i + 1].kind)
                    return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "a structure copy through a segment of unknown origin", d->address);
                offset[i] = l->pushed[first + 2 * i].value;
                if (l->pushed[first + 2 * i + 1].kind == 2) segment[i] = l->pushed[first + 2 * i + 1].value;
            }
            sp = binary(l, XDC_IR_ADD, 16, sp, xdc_ir_constant(g, 16, 8));
            l->dirty_slots >>= 4;
        }
    }
    /* What the routine leaves in the registers is the same before and after
     * the bytes are copied, and the loop below ends in another block. It is
     * a segment or a return address: left in AX it is no result. */
    for (unsigned i = 0; i < 8; i++)
        if ((lost >> i & 1) && !xdc_ir_write(g, i, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, XDC_X64_NO_RESULT, i))) return false;
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(g, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
    if (sp == XDC_IR_NONE || !xdc_ir_write(g, XDC_X64_SP, sp)) return false;
    if (site && !site->proven) {
        /* CX is the size already: while (cx) { to[size - cx] = from[size - cx]; cx--; } */
        const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
        if (l->spliced_count || next >= l->input->code_size || l->blocks[next] == XDC_IR_NONE || site->loop[0] == XDC_IR_NONE || site->loop[1] == XDC_IR_NONE ||
            !xdc_ir_jump(g, site->loop[0]) || !xdc_ir_begin_block(g, site->loop[0]))
            return false;
        xdc_ir_id left = xdc_ir_read(g, 1);
        if (!xdc_ir_branch(g, binary(l, XDC_IR_NE, 1, left, xdc_ir_constant(g, 16, 0)), site->loop[1], l->blocks[next]) || !xdc_ir_begin_block(g, site->loop[1])) return false;
        left = xdc_ir_read(g, 1);
        return real_copy_step(l, segment, offset, binary(l, XDC_IR_SUB, 16, xdc_ir_constant(g, 16, size), left), 8) &&
               xdc_ir_write(g, 1, binary(l, XDC_IR_SUB, 16, left, xdc_ir_constant(g, 16, 1))) && xdc_ir_jump(g, site->loop[0]);
    }
    /* The later copies and pushes prepare earlier arguments. Count the
     * copies up to the direct consumer, without crossing stores or branches.
     * Each source must match its own parameter, even for equal-sized copies. */
    if (push && site) {
        size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
        const size_t start = next;
        unsigned earlier = 0;
        while (next < l->input->code_size && next - start <= 192 && l->map[next] != XDC_IR_NONE) {
            const cdisasm_instruction *call = l->instructions + l->map[next];
            next += call->opcode_size;
            if (call->name_id == CDISASM_X86_NAME_PUSH) continue;
            if ((call->name_id == CDISASM_X86_NAME_MOV || call->name_id == CDISASM_X86_NAME_LEA) &&
                call->operand_count == 2 && call->opcode[0].type == CDISASM_OPERAND_REGISTER &&
                call->opcode[0].reg >= CDISASM_X86_REG_AX && call->opcode[0].reg <= CDISASM_X86_REG_BX) continue;
            uint64_t target;
            const xdc_x64_callee *callee = call->name_id == CDISASM_X86_NAME_CALL && direct_target(call, &target) ? callee_at(l, target) : NULL;
            if (!callee) break;
            if ((callee->runtime_helper & 0xff) == XDC_X86_HELPER16_PUSH) {
                earlier++;
                continue;
            }
            for (unsigned i = 0; i < callee->parameter_count && i < 8; i++) {
                const unsigned bytes = callee->parameters[i].structure16_bytes;
                if (!bytes) continue;
                if (earlier) { earlier--; continue; }
                if (bytes != size) break;
                if (l->structure_call != call->address) l->structure_mask = 0;
                l->structure_call = call->address;
                l->structure_mask |= 1u << i;
                l->structure_source[i] = real_copy_at(l, segment[0], offset[0], XDC_IR_NONE);
                return l->structure_source[i] != XDC_IR_NONE && xdc_ir_write(g, 1, xdc_ir_constant(g, 16, 0));
            }
            break;
        }
        if (size > X64_STRING_ELEMENT_LIMIT)
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "missing-prototype", "a large structure argument without a proven consumer", d->address);
    }
    for (uint64_t at = 0; at < size; at += at + 1 < size ? 2 : 1)
        if (!real_copy_step(l, segment, offset, at ? xdc_ir_constant(g, 16, at) : XDC_IR_NONE, at + 1 < size ? 16 : 8)) return false;
    return xdc_ir_write(g, 1, xdc_ir_constant(g, 16, 0));
}
/* A call of one of the compilers' long-arithmetic routines, known by its
 * exact bytes (xdc_x86_runtime_helper), as the operation it performs.
 * A division's conditions are the source program's own, as for the instruction. */
static bool real_helper(x64_lifter *l, unsigned code, bool far_call, bool dx_data)
{
    const unsigned kind = code & 0xff, lost = code >> 8 & 0xff;
    xdc_ir_graph *g = l->graph;
    if (kind == XDC_X86_HELPER16_COPY || kind == XDC_X86_HELPER16_PUSH) return real_copy(l, code, far_call, dx_data);
    xdc_ir_id result = XDC_IR_NONE, second = XDC_IR_NONE;
    unsigned pop = 0;
    const unsigned low = code & XDC_X86_HELPER16_PAIR_BC ? 1 : 3, high = low ^ 2;
    switch (kind) {
        case XDC_X86_HELPER16_MUL: result = binary(l, XDC_IR_MUL, 32, real_pair(l, 0, 2), real_pair(l, low, high)); break;
        case XDC_X86_HELPER16_SHL:
        case XDC_X86_HELPER16_LSHR:
        case XDC_X86_HELPER16_ASHR: {
            /* The helpers take all of CL (early Turbo C: CX). Keep the
             * full count for the guard and bound the C shift itself. */
            const unsigned bits = code & XDC_X86_HELPER16_COUNT_CX ? 16 : 8;
            xdc_ir_id value = real_pair(l, 0, 2), count = resize(l, xdc_ir_read(g, 1), 16, bits, false);
            xdc_ir_id within = binary(l, XDC_IR_AND, bits, count, xdc_ir_constant(g, bits, 31));
            xdc_ir_id shifted = binary(l, kind == XDC_X86_HELPER16_SHL ? XDC_IR_SHL : kind == XDC_X86_HELPER16_LSHR ? XDC_IR_LSHR : XDC_IR_ASHR, 32, value, within);
            xdc_ir_id beyond = kind == XDC_X86_HELPER16_ASHR ? binary(l, XDC_IR_ASHR, 32, value, xdc_ir_constant(g, bits, 31)) : xdc_ir_constant(g, 32, 0);
            xdc_ir_id in[] = {binary(l, XDC_IR_ULT, 1, count, xdc_ir_constant(g, bits, 32)), shifted, beyond};
            result = make(l, XDC_IR_SELECT, 32, in, 3, 0, 0);
            break;
        }
        case XDC_X86_HELPER16_SDIV:
        case XDC_X86_HELPER16_UDIV:
        case XDC_X86_HELPER16_SREM:
        case XDC_X86_HELPER16_UREM:
        case XDC_X86_HELPER16_MUL_STACK:
        case XDC_X86_HELPER16_SDIV_REG:
        case XDC_X86_HELPER16_UDIV_REG:
        case XDC_X86_HELPER16_SREM_REG:
        case XDC_X86_HELPER16_UREM_REG: {
            const bool registers = kind >= XDC_X86_HELPER16_SDIV_REG && kind <= XDC_X86_HELPER16_UREM_REG;
            const bool is_signed = kind == XDC_X86_HELPER16_SDIV || kind == XDC_X86_HELPER16_SREM || kind == XDC_X86_HELPER16_SDIV_REG || kind == XDC_X86_HELPER16_SREM_REG;
            xdc_ir_id pair[] = {registers ? real_pair(l, 0, 2) : real_stack_long(l, 0), registers ? real_pair(l, low, high) : real_stack_long(l, 4)};
            if (pair[0] == XDC_IR_NONE || pair[1] == XDC_IR_NONE) return false;
            if (!registers) pop = 8;
            if (kind == XDC_X86_HELPER16_MUL_STACK) {
                result = binary(l, XDC_IR_MUL, 32, pair[0], pair[1]);
                break;
            }
            xdc_ir_id quotient = make(l, is_signed ? XDC_IR_SDIV : XDC_IR_UDIV, 32, pair, 2, is_signed && l->input->c_division, 0);
            xdc_ir_id remainder = binary(l, XDC_IR_SUB, 32, pair[0], binary(l, XDC_IR_MUL, 32, quotient, pair[1]));
            if (!l->input->c_division || quotient == XDC_IR_NONE || remainder == XDC_IR_NONE) return false;
            const bool rest = kind == XDC_X86_HELPER16_SREM || kind == XDC_X86_HELPER16_UREM || kind == XDC_X86_HELPER16_SREM_REG || kind == XDC_X86_HELPER16_UREM_REG;
            result = rest ? remainder : quotient;
            if (registers && !rest && !(lost & 0xa)) second = remainder;
            break;
        }
        default: return false;
    }
    if (result == XDC_IR_NONE) return false;
    for (unsigned i = 0; i < 8; i++)
        if ((lost >> i & 1) && !xdc_ir_write(g, i, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, 0, i))) return false;
    for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++)
        if (!xdc_ir_write(g, i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i))) return false;
    if (second != XDC_IR_NONE && !real_write_pair(l, low, high, second)) return false;
    if (pop && !xdc_ir_write(g, XDC_X64_SP, binary(l, XDC_IR_ADD, 16, xdc_ir_read(g, XDC_X64_SP), xdc_ir_constant(g, 16, pop)))) return false;
    return real_write_pair(l, 0, 2, result);
}
static bool real_loop(unsigned name)
{
    return name == CDISASM_X86_NAME_LOOP || name == CDISASM_X86_NAME_JCXZ;
}
/* The frame of a far function of Windows (xxdecompiler_pseudoc_x86_win16.h):
 * 1 for an instruction of it that does nothing C can see, -1 for one that
 * breaks the shape the others are read by, 0 for any other instruction. */
static int real_win16_frame(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const size_t off = (size_t)(d->address - l->input->address), size = l->input->code_size;
    const uint8_t *code = l->input->code, *valid = l->input->code_valid;
    xdc_ir_graph *g = l->graph;
    if (!l->win16_known) {
        l->win16_known = true;
        /* Entered at its first byte only, and run through as it stands. */
        if (xdc_x86_win16_prologue(code, valid, size, &l->win16) && l->x87_preds && l->x87_preds[0] == 0) {
            for (size_t at = 1; at < l->win16.length; at++)
                if (l->map[at] != XDC_IR_NONE && !l->x87_carry[at]) memset(&l->win16, 0, sizeof(l->win16));
        } else memset(&l->win16, 0, sizeof(l->win16));
    }
    const xdc_x86_win16_frame *f = &l->win16;
    if (!f->length) return 0;
    if (off < f->length) {
        if (f->counted && off == f->inc_bp) return 1;
        if (!f->data) return 0;
        if (off == f->load_ds) return 1; /* AX is DS since the first instruction. */
        /* The caller's DS is saved as a preserved register is. */
        if (off == f->push_ds) {
            xdc_ir_id sp = binary(l, XDC_IR_SUB, 16, xdc_ir_read(g, XDC_X64_SP), xdc_ir_constant(g, 16, 2));
            xdc_ir_id in[] = {xdc_ir_read(g, XDC_X64_MEMORY), sp, xdc_ir_read(g, XDC_X86_REAL_DS)};
            return xdc_ir_write(g, XDC_X64_SP, sp) && xdc_ir_write(g, XDC_X64_MEMORY, xdc_ir_make(g, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0))) ? 1 : -1;
        }
        /* The first line: AX is DS, which is no value of C either, and no result where it stays. */
        if (!off && code[0] == 0x1e) return 1;
        if ((!off && code[0] == 0x8c) || (off == 1 && code[0] == 0x1e)) return xdc_ir_write(g, 0, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, XDC_X64_NO_RESULT, 0)) ? 1 : -1;
        return 0;
    }
    const bool pop_bp = (d->name_id == CDISASM_X86_NAME_POP && d->operand_count == 1 && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_BP) ||
                        d->name_id == CDISASM_X86_NAME_LEAVE;
    const size_t next = off + d->opcode_size;
    /* A return follows the instructions that take the frame down, and is
     * reached from them only: POP BP / DEC BP, POP BP, or POP DS alone. */
    if (d->name_id == CDISASM_X86_NAME_RET) {
        const bool counted = off >= 2 && code[off - 1] == 0x4d && (code[off - 2] == 0x5d || code[off - 2] == 0xc9) && l->map[off - 1] != XDC_IR_NONE && l->map[off - 2] != XDC_IR_NONE;
        const bool plain = off >= 1 && (code[off - 1] == 0x5d || code[off - 1] == 0xc9) && l->map[off - 1] != XDC_IR_NONE;
        const bool bare = off >= 1 && code[off - 1] == 0x1f && l->map[off - 1] != XDC_IR_NONE;
        return l->x87_carry[off] && (f->counted ? counted : f->framed ? plain : bare) ? 0 : -1;
    }
    if (f->counted) {
        /* The saved word is BP + 1: whatever takes it back counts it down, at once. */
        if (pop_bp) return next < size && code[next] == 0x4d && (!valid || valid[next] == 1) ? 0 : -1;
        /* DEC BP reached from the one-byte POP BP or LEAVE before it, and from nowhere else. */
        if (code[off] == 0x4d && d->opcode_size == 1 && off && l->x87_carry[off] && l->map[off - 1] != XDC_IR_NONE && (code[off - 1] == 0x5d || code[off - 1] == 0xc9))
            return 1;
        /* BP is counted nowhere else. */
        if (d->name_id == CDISASM_X86_NAME_POPA || ((d->name_id == CDISASM_X86_NAME_INC || d->name_id == CDISASM_X86_NAME_DEC) && d->operand_count == 1 &&
                                                    p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_BP))
            return -1;
    }
    if (f->data) {
        /* POP DS where the frame is taken down: before POP BP, or before the
         * RETF of a function without one. What it loads is DS at the return,
         * which the proof of the preserved registers compares with the
         * caller's. */
        if (code[off] == 0x1f && d->opcode_size == 1) {
            if (next >= size || (valid && valid[next] != 1) || (f->framed ? code[next] != 0x5d : code[next] != 0xcb && code[next] != 0xca)) return -1;
            xdc_ir_id sp = xdc_ir_read(g, XDC_X64_SP), in[] = {xdc_ir_read(g, XDC_X64_MEMORY), sp};
            return xdc_ir_write(g, XDC_X86_REAL_DS, make(l, XDC_IR_LOAD, 16, in, 2, 0, 0)) && xdc_ir_write(g, XDC_X64_SP, binary(l, XDC_IR_ADD, 16, sp, xdc_ir_constant(g, 16, 2))) ? 1 : -1;
        }
        /* Nothing else names the saved word. */
        if (f->framed && d->name_id != CDISASM_X86_NAME_LEA)
            for (unsigned i = 0; i < d->operand_count; i++)
                if (p[i].type == CDISASM_OPERAND_MEMORY && p[i].base_reg == CDISASM_X86_REG_BP && !p[i].index_reg) {
                    const int64_t at = (int16_t)p[i].imm, bytes = p[i].size ? p[i].size : 2;
                    if (at < 0 && at + bytes > -2) return -1;
                }
    }
    return 0;
}
/* A 386 dword push occupies two ordinary 16-bit argument slots, with
 * the low word at the new SP. Keep the two words visible to calls. */
static bool real_stack_dword(x64_lifter *l, const cdisasm_opcode *p, bool push)
{
    xdc_ir_graph *g = l->graph;
    if (p->type != CDISASM_OPERAND_IMMEDIATE && p->size != 4) return false;
    const xdc_ir_id four = xdc_ir_constant(g, 16, 4), two = xdc_ir_constant(g, 16, 2);
    xdc_ir_id sp = xdc_ir_read(g, XDC_X64_SP);
    if (push) {
        const xdc_ir_id value = read_operand(l, p, 32);
        if (value == XDC_IR_NONE) return false;
        sp = binary(l, XDC_IR_SUB, 16, sp, four);
        return xdc_ir_write(g, XDC_X64_SP, sp) && store_at(l, sp, resize(l, value, 32, 16, false)) &&
               store_at(l, binary(l, XDC_IR_ADD, 16, sp, two), make(l, XDC_IR_EXTRACT, 16, &value, 1, 16, 0));
    }
    if (p->type != CDISASM_OPERAND_REGISTER || p->reg == CDISASM_X86_REG_ESP) return false;
    xdc_ir_id in[] = {xdc_ir_read(g, XDC_X64_MEMORY), sp};
    const xdc_ir_id low = make(l, XDC_IR_LOAD, 16, in, 2, 0, 0);
    in[1] = binary(l, XDC_IR_ADD, 16, sp, two);
    const xdc_ir_id high = make(l, XDC_IR_LOAD, 16, in, 2, 0, 0);
    return write_register(l, p->reg, join_words16(l, low, high)) && xdc_ir_write(g, XDC_X64_SP, binary(l, XDC_IR_ADD, 16, sp, four));
}
static int real_mode_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const unsigned name = d->name_id;
    xdc_ir_graph *g = l->graph;
    unsigned bits = 0, shift = 0;
    {
        const int frame = real_win16_frame(l);
        if (frame) return frame;
    }
    if ((name == CDISASM_X86_NAME_PUSH || name == CDISASM_X86_NAME_POP) && (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE))
        return d->operand_count == 1 && real_stack_dword(l, p, name == CDISASM_X86_NAME_PUSH) ? 1 : -1;
    if (name == CDISASM_X86_NAME_PUSH && d->operand_count == 1 && real_segment(p)) {
        xdc_ir_id sp = binary(l, XDC_IR_SUB, 16, xdc_ir_read(g, XDC_X64_SP), xdc_ir_constant(g, 16, 2));
        xdc_ir_id in[] = {xdc_ir_read(g, XDC_X64_MEMORY), sp, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, 0, 0)};
        l->seg_last = p->reg == CDISASM_X86_REG_DS || p->reg == CDISASM_X86_REG_SS ? 1 : p->reg == CDISASM_X86_REG_CS ? 3 : 0;
        /* PUSH CS right before a near call is the half of a far call's return
         * address that CALL does not push: linkage as the other half is, and no
         * stored value. The call is refused unless its callee returns far. */
        {
            const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
            if (p->reg == CDISASM_X86_REG_CS && next < l->input->code_size && l->input->code[next] == 0xe8 && (!l->input->code_valid || l->input->code_valid[next] == 1) &&
                l->map[next] != XDC_IR_NONE && l->x87_carry[next])
                return in[2] != XDC_IR_NONE && xdc_ir_write(g, XDC_X64_SP, sp) ? 1 : -1;
        }
        /* PUSH DS or SS with POP ES straight after it only copies the segment:
         * the word lies below the stack pointer again and nothing can read it. */
        {
            const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
            if (l->seg_last == 1 && next < l->input->code_size && l->input->code[next] == 0x07 && (!l->input->code_valid || l->input->code_valid[next] == 1) &&
                l->map[next] != XDC_IR_NONE && l->x87_carry[next])
                return in[2] != XDC_IR_NONE && xdc_ir_write(g, XDC_X64_SP, sp) ? 1 : -1;
        }
        return in[2] != XDC_IR_NONE && xdc_ir_write(g, XDC_X64_SP, sp) && xdc_ir_write(g, XDC_X64_MEMORY, xdc_ir_make(g, XDC_IR_STORE, memory_type(), in, 3, XDC_IR_STORE_CONTROL_WORD, origin(l, 0))) ? 1 : -1; /* Only a read back wants it. */
    }
    if (name == CDISASM_X86_NAME_POP && d->operand_count == 1 && real_segment(p)) {
        if (p->reg != CDISASM_X86_REG_ES) return -1;
        l->es_data = l->seg_previous == 1;
        l->es_value = XDC_IR_NONE;
        return xdc_ir_write(g, XDC_X64_SP, binary(l, XDC_IR_ADD, 16, xdc_ir_read(g, XDC_X64_SP), xdc_ir_constant(g, 16, 2))) ? 1 : -1;
    }
    if (name == CDISASM_X86_NAME_MOV && d->operand_count == 2 && (real_segment(p) || real_segment(p + 1))) {
        if (real_segment(p + 1)) {
            if (p[1].reg == CDISASM_X86_REG_ES && l->es_value != XDC_IR_NONE) return write_operand(l, p, l->es_value) ? 1 : -1;
            if (p[1].reg == CDISASM_X86_REG_DS && l->ds_value != XDC_IR_NONE) return write_operand(l, p, l->ds_value) ? 1 : -1;
            if (real_segment(p)) return -1;
            if (p->type == CDISASM_OPERAND_REGISTER) {
                int index = storage(l, p->reg, &bits, &shift);
                if (index < 0 || bits != 16) return -1;
                if (p[1].reg == CDISASM_X86_REG_DS || p[1].reg == CDISASM_X86_REG_SS) l->seg_last = 2, l->seg_register = (unsigned char)index;
            }
            /* The high word in DX:AX carries DS after relocation. Copying
             * DS via AX to set up ES leaves AX without a C result. */
            const bool high = l->input->c_division && !l->machine && p[1].reg == CDISASM_X86_REG_DS &&
                              p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_DX;
            const xdc_ir_id value = high ? segment_base(l, XDC_SEGMENT_DS16) : make(l, XDC_IR_UNDEFINED, 16, NULL, 0, XDC_X64_NO_RESULT, 0);
            return value != XDC_IR_NONE && write_operand(l, p, value) ? 1 : -1;
        }
        if (p->reg != CDISASM_X86_REG_ES && p->reg != CDISASM_X86_REG_DS) return -1;
        const int index = p[1].type == CDISASM_OPERAND_REGISTER ? storage(l, p[1].reg, &bits, &shift) : -1;
        const bool data = index >= 0 && bits == 16 && (l->data_regs & (1u << index));
        const xdc_ir_id value = data ? XDC_IR_NONE : read_operand(l, p + 1, 16);
        if (!data && (!l->input->c_division || value == XDC_IR_NONE)) return -1;
        if (p->reg == CDISASM_X86_REG_ES) {
            l->es_data = data;
            l->es_value = value;
        } else l->ds_value = value;
        return 1;
    }
    if (name == CDISASM_X86_NAME_LES || name == CDISASM_X86_NAME_LDS) {
        if (!l->input->c_division || d->operand_count != 2 || p->type != CDISASM_OPERAND_REGISTER || p->size != 2 || p[1].type != CDISASM_OPERAND_MEMORY || p[1].size != 4) return -1;
        /* Read both words through the old registers before writing either
         * destination. Each half can be a separate stack argument. */
        cdisasm_opcode offset = p[1];
        offset.size = 2;
        const cdisasm_opcode segment = next_word16(offset);
        const xdc_ir_id low = read_operand(l, &offset, 16);
        const xdc_ir_id high = read_operand(l, &segment, 16);
        if (low == XDC_IR_NONE || high == XDC_IR_NONE || !write_register(l, p->reg, low)) return -1;
        if (name == CDISASM_X86_NAME_LES) {
            l->es_data = false;
            l->es_value = high;
        } else l->ds_value = high;
        return 1;
    }
    if (name == CDISASM_X86_NAME_CWD) {
        if (d->operand_count) return -1;
        return write_register(l, CDISASM_X86_REG_DX, binary(l, XDC_IR_ASHR, 16, read_register(l, CDISASM_X86_REG_AX), xdc_ir_constant(g, 8, 15))) ? 1 : -1;
    }
    if ((name == CDISASM_X86_NAME_LODSB || name == CDISASM_X86_NAME_LODSW || name == CDISASM_X86_NAME_STOSB || name == CDISASM_X86_NAME_STOSW) &&
        !(d->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE | CDISASM_PREFIX_SEGMENT | CDISASM_PREFIX_ADDRESS_SIZE))) {
        /* One step, upwards: the direction flag is clear, as for the repeated forms. */
        const bool load = name == CDISASM_X86_NAME_LODSB || name == CDISASM_X86_NAME_LODSW;
        const unsigned width = name == CDISASM_X86_NAME_LODSB || name == CDISASM_X86_NAME_STOSB ? 8 : 16;
        const unsigned accumulator = width == 8 ? CDISASM_X86_REG_AL : CDISASM_X86_REG_AX, pointer = load ? CDISASM_X86_REG_SI : CDISASM_X86_REG_DI;
        xdc_ir_id at = read_register(l, pointer);
        if (l->writes_flag_word || !l->input->c_division || (!load && !l->es_data) || at == XDC_IR_NONE) return -1;
        if (load) {
            xdc_ir_id in[] = {xdc_ir_read(g, XDC_X64_MEMORY), at};
            xdc_ir_id value = make(l, XDC_IR_LOAD, width, in, 2, 0, 1);
            if (value == XDC_IR_NONE) return -1;
            g->nodes[value].effects = XDC_IR_EFFECT_READ;
            if (!write_register(l, accumulator, value)) return -1;
        } else {
            xdc_ir_id in[] = {xdc_ir_read(g, XDC_X64_MEMORY), at, read_register(l, accumulator)};
            xdc_ir_id store = xdc_ir_make(g, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0));
            if (store == XDC_IR_NONE) return -1;
            g->nodes[store].effects = XDC_IR_EFFECT_WRITE;
            if (!xdc_ir_write(g, XDC_X64_MEMORY, store)) return -1;
        }
        return write_register(l, pointer, binary(l, XDC_IR_ADD, 16, at, xdc_ir_constant(g, 16, width / 8))) ? 1 : -1;
    }
    if (real_loop(name)) {
        uint64_t target;
        const size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
        xdc_ir_id count = read_register(l, CDISASM_X86_REG_CX);
        if (!direct_target(d, &target) || target < l->input->address || target - l->input->address >= l->input->code_size || next >= l->input->code_size ||
            l->blocks[target - l->input->address] == XDC_IR_NONE || l->blocks[next] == XDC_IR_NONE || (d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE))
            return -1;
        if (name == CDISASM_X86_NAME_LOOP) {
            count = binary(l, XDC_IR_SUB, 16, count, xdc_ir_constant(g, 16, 1));
            if (!write_register(l, CDISASM_X86_REG_CX, count)) return -1;
        }
        return xdc_ir_branch(g, binary(l, name == CDISASM_X86_NAME_LOOP ? XDC_IR_NE : XDC_IR_EQ, 1, count, xdc_ir_constant(g, 16, 0)), l->blocks[target - l->input->address],
                             l->blocks[next])
                   ? 1
                   : -1;
    }
    bits = d->operand_count ? p->size * 8u : 0;
    if ((name == CDISASM_X86_NAME_SHR || name == CDISASM_X86_NAME_SHL || name == CDISASM_X86_NAME_SAR || name == CDISASM_X86_NAME_ROR || name == CDISASM_X86_NAME_ROL) &&
        d->operand_count == 2 && p[1].type == CDISASM_OPERAND_REGISTER && p[1].reg == CDISASM_X86_REG_CL && (bits == 8 || bits == 16)) {
        /* The count is taken modulo 32, so it may reach the width and beyond:
         * a shift then leaves nothing, or the sign. The flags after a count
         * that is not zero are not stated; what reads them is refused. */
        const bool rotate = name == CDISASM_X86_NAME_ROR || name == CDISASM_X86_NAME_ROL, left = name == CDISASM_X86_NAME_SHL || name == CDISASM_X86_NAME_ROL;
        xdc_ir_id value = read_operand(l, p, bits), count = read_operand(l, p + 1, 8), result;
        if (value == XDC_IR_NONE || count == XDC_IR_NONE) return -1;
        xdc_ir_id masked = binary(l, XDC_IR_AND, 8, count, xdc_ir_constant(g, 8, 31));
        xdc_ir_id within = binary(l, XDC_IR_AND, 8, count, xdc_ir_constant(g, 8, bits - 1));
        xdc_ir_id unchanged = binary(l, XDC_IR_EQ, 1, masked, xdc_ir_constant(g, 8, 0));
        if (rotate) {
            xdc_ir_id complement = binary(l, XDC_IR_AND, 8, binary(l, XDC_IR_SUB, 8, xdc_ir_constant(g, 8, bits), within), xdc_ir_constant(g, 8, bits - 1));
            result = binary(l, XDC_IR_OR, bits, binary(l, left ? XDC_IR_SHL : XDC_IR_LSHR, bits, value, within), binary(l, left ? XDC_IR_LSHR : XDC_IR_SHL, bits, value, complement));
        } else {
            xdc_ir_id beyond = name == CDISASM_X86_NAME_SAR ? binary(l, XDC_IR_ASHR, bits, value, xdc_ir_constant(g, 8, bits - 1)) : xdc_ir_constant(g, bits, 0);
            xdc_ir_id in[] = {binary(l, XDC_IR_ULT, 1, masked, xdc_ir_constant(g, 8, bits)),
                              binary(l, left ? XDC_IR_SHL : name == CDISASM_X86_NAME_SAR ? XDC_IR_ASHR : XDC_IR_LSHR, bits, value, within), beyond};
            result = make(l, XDC_IR_SELECT, bits, in, 3, 0, 0);
        }
        if (result == XDC_IR_NONE) return -1;
        for (unsigned i = XDC_X64_CF; i <= XDC_X64_PF; i++) {
            if (rotate && i != XDC_X64_CF && i != XDC_X64_OF) continue;
            xdc_ir_id in[] = {unchanged, xdc_ir_read(g, i), make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, i)};
            if (!xdc_ir_write(g, i, make(l, XDC_IR_SELECT, 1, in, 3, 0, 0))) return -1;
        }
        return write_operand(l, p, result) ? 1 : -1;
    }
    return 0;
}
/* Real mode: the instruction holds a word the loader relocates (the valid map
 * says 2) elsewhere than in the segment of a direct far call, whose target is
 * right for load segment 0. Such a word is the load segment plus a constant:
 * no immediate, displacement or opcode of the program as it runs. */
static bool real_relocated(const x64_lifter *l, uint64_t address, uint32_t length, const cdisasm_instruction *d)
{
    const xdc_x64_input *o = l->original;
    if (l->gpr != 16 || !o->image_valid || address < o->image_address) return false;
    const uint64_t first = address - o->image_address;
    const bool far_call = d->name_id == CDISASM_X86_NAME_CALL && xdc_x86_far(d) && length >= 5 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE;
    for (uint32_t i = 0; i < length && first + i < o->image_size; i++)
        if (o->image_valid[first + i] == 2 && !(far_call && i + 2 >= length)) return true;
    return false;
}
static uint32_t lifter_decode(const x64_lifter *l, const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    if (l->gpr == 16 && l->original->image_code) {
        /* The stack probe of Lattice C 2 is its comparison alone. */
        const xdc_x86_image image = {l->original->image_code, l->original->image_valid, l->original->image_size, l->original->image_address, 16, false, false, false, l->original->segment_base, .cache = l->original->cache};
        const uint32_t probe = xdc_x86_real_probe(&image, address, d);
        if (probe && probe <= size) return probe;
    }
    (void)flags;
    const uint32_t length = xdc_x86_cached_decode(l->original->cache, l->gpr, l->original->segment_base, l->original->dos_fp_emulator, code, size, address, d);
    if (l->gpr != 16) return length;
    if (length && !d->last_error_id && real_relocated(l, address, length, d)) d->last_error_id = 1; /* Refused: see the caller. */
    return length;
}
/* EZ clone: the straight-line body runs in the call's block, origins at the call. */
static bool clone_inline(x64_lifter *l, const xdc_x64_callee *c)
{
    cdisasm_x86_decode_flags flags;
    cdisasm_instruction body = {0};
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, l->gpr, &flags) != CDISASM_STATUS_OK || !adjust_sp(l, -8)) return false;
    const cdisasm_instruction *call = l->instruction;
    bool ok = true;
    for (size_t off = 0, steps = 0; ok && off < c->inline_size && steps < 64; steps++) {
        size_t available = c->inline_size - off;
        if (available > 15) available = 15;
        if (c->inline_valid)
            for (size_t i = 0; i < available; i++)
                if (!c->inline_valid[off + i]) {
                    available = i;
                    break;
                }
        uint32_t length = available ? lifter_decode(l, c->inline_code + off, available, c->address + off, &flags, &body) : 0;
        if (!length || body.last_error_id || length > available) {
            ok = false;
            break;
        }
        if (body.name_id == CDISASM_X86_NAME_RET) {
            l->instruction = call;
            l->origin_address = 0;
            return !body.operand_count && adjust_sp(l, 8);
        }
        l->instruction = &body;
        l->origin_address = call->address;
        ok = instruction(l) && l->graph->blocks[l->graph->current_block].terminator == XDC_IR_OPEN;
        off += length;
    }
    l->instruction = call;
    l->origin_address = 0;
    return false;
}
/* 32-bit registers: the first instruction behind d that names reg or a part of
 * it, where only simple moves and arithmetic on others, which no jump reaches,
 * lie between. */
static const cdisasm_instruction *next_use(const x64_lifter *l, const cdisasm_instruction *d, unsigned reg)
{
    const unsigned index = reg - CDISASM_X86_REG_EAX;
    if (index > 7) return NULL;
    for (unsigned n = 0; n < 5; n++) {
        const uint64_t next = d->address + d->opcode_size - l->input->address;
        if (next >= l->input->code_size || l->map[next] == XDC_IR_NONE || l->x87_preds[next] != 1) return NULL;
        d = l->instructions + l->map[next];
        for (unsigned i = 0; i < d->operand_count; i++) {
            const cdisasm_opcode *o = d->opcode + i;
            const unsigned r = o->type == CDISASM_OPERAND_REGISTER ? o->reg : 0;
            if (r == reg || r == CDISASM_X86_REG_AX + index || (index < 4 && (r == CDISASM_X86_REG_AL + index || r == CDISASM_X86_REG_AH + index))) return d;
            if (o->type == CDISASM_OPERAND_MEMORY && (o->base_reg == reg || o->index_reg == reg)) return d;
        }
        switch (d->name_id) {
            case CDISASM_X86_NAME_MOV:
            case CDISASM_X86_NAME_MOVZX:
            case CDISASM_X86_NAME_MOVSX:
            case CDISASM_X86_NAME_LEA:
            case CDISASM_X86_NAME_ADD:
            case CDISASM_X86_NAME_SUB:
            case CDISASM_X86_NAME_AND:
            case CDISASM_X86_NAME_OR:
            case CDISASM_X86_NAME_XOR:
            case CDISASM_X86_NAME_INC:
            case CDISASM_X86_NAME_DEC:
            case CDISASM_X86_NAME_SHL:
            case CDISASM_X86_NAME_SHR:
            case CDISASM_X86_NAME_SAR: break;
            default: return NULL;
        }
    }
    return NULL;
}
/* The operand of `u` is [base + disp] as the instruction in hand has it: ESP
 * may have moved between the two. */
static bool same_place(const x64_lifter *l, const cdisasm_instruction *u, const cdisasm_opcode *o, unsigned base, uint32_t disp)
{
    if (!control_local(o) || o->base_reg != base) return false;
    uint32_t moved = 0;
    if (base == CDISASM_X86_REG_ESP && l->sp_places) {
        const int32_t here = l->sp_places[(size_t)(l->instruction->address - l->input->address)], there = l->sp_places[(size_t)(u->address - l->input->address)];
        if (here != X64_NO_PLACE && there != X64_NO_PLACE) moved = (uint32_t)there - (uint32_t)here;
    }
    return (uint32_t)o->imm + moved == disp;
}
/* The function uses the frame slot at this place as a double. */
static bool double_slot(const x64_lifter *l, unsigned base, uint32_t disp)
{
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *u = l->instructions + i;
        for (unsigned k = 0; k < u->operand_count; k++)
            if (u->opcode[k].size == 8 && same_place(l, u, u->opcode + k, base, disp)) return true;
    }
    return false;
}
/* The same, and the slot is a local: the body writes it. */
static bool double_local(const x64_lifter *l, unsigned base, uint32_t disp)
{
    if (!double_slot(l, base, disp)) return false;
    if (base == CDISASM_X86_REG_EBP) return (int32_t)disp < 0;
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *u = l->instructions + i;
        const cdisasm_opcode *o = u->opcode;
        if (u->operand_count && same_place(l, u, o, base, disp) &&
            (u->name_id == CDISASM_X86_NAME_MOV || u->name_id == CDISASM_X86_NAME_FSTP || u->name_id == CDISASM_X86_NAME_FST || u->name_id == CDISASM_X86_NAME_MOVSD)) return true;
    }
    return false;
}
/* A plain frame operand and the dword at `disp` from the same base share bytes. */
static bool frame_overlap(const cdisasm_opcode *o, uint32_t disp)
{
    return (uint32_t)o->imm - disp < 4 || disp - (uint32_t)o->imm < (o->size ? o->size : 1u);
}
/* Some register other than ESP and EBP may get an address in the frame. */
static bool frame_escapes(const x64_lifter *l)
{
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *u = l->instructions + i;
        const cdisasm_opcode *o = u->opcode;
        if (u->name_id == CDISASM_X86_NAME_CALL || u->name_id == CDISASM_X86_NAME_POP || u->name_id == CDISASM_X86_NAME_LEAVE || u->name_id == CDISASM_X86_NAME_RET) continue;
        if (u->name_id == CDISASM_X86_NAME_PUSH && o->type == CDISASM_OPERAND_REGISTER && o->reg == CDISASM_X86_REG_EBP) continue;
        const bool frame = u->operand_count && o->type == CDISASM_OPERAND_REGISTER && (o->reg == CDISASM_X86_REG_ESP || o->reg == CDISASM_X86_REG_EBP);
        for (unsigned k = 0; k < u->operand_count; k++) {
            if (o[k].type == CDISASM_OPERAND_REGISTER && (o[k].reg == CDISASM_X86_REG_ESP || o[k].reg == CDISASM_X86_REG_EBP) && !frame) return true;
            if (u->name_id == CDISASM_X86_NAME_LEA && !frame && o[k].type == CDISASM_OPERAND_MEMORY &&
                (o[k].base_reg == CDISASM_X86_REG_ESP || o[k].base_reg == CDISASM_X86_REG_EBP || o[k].index_reg == CDISASM_X86_REG_EBP)) return true;
        }
    }
    return false;
}
/* A double local written as two dwords one after the other (Watcom's zero, a
 * copy through EAX): nothing can look at memory between the two, so they are
 * one qword store. Only where the function uses that slot as a double: then
 * the slot has one width. 1 done, 0 not this, -1 failed. */
static int double_halves(x64_lifter *l);
/* A dword store into half of a double local, the other half's store not next
 * to it (Watcom shares the second one among several first ones). The other
 * half keeps its bits; where every path from here only loads registers from
 * elsewhere until it is written, nobody sees them, and zero stands there. */
static int double_half(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || p->size != 4 || !control_local(p) ||
        p[1].type == CDISASM_OPERAND_MEMORY || l->spliced_count || l->control.storing)
        return 0;
    const uint32_t at = (uint32_t)p->imm;
    const bool upper = !double_local(l, p->base_reg, at);
    if (upper && !double_local(l, p->base_reg, at - 4)) return 0;
    const uint32_t other = upper ? at - 4 : at + 4;
    bool unseen = false;
    size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
    for (unsigned steps = 0; steps < 16 && next < l->input->code_size && l->map[next] != XDC_IR_NONE; steps++) {
        const cdisasm_instruction *u = l->instructions + l->map[next];
        const cdisasm_opcode *o = u->opcode;
        uint64_t target;
        next += u->opcode_size;
        if (u->name_id == CDISASM_X86_NAME_JMP) {
            if (!direct_target(u, &target) || target < l->input->address || target - l->input->address >= l->input->code_size) break;
            next = (size_t)(target - l->input->address);
            continue;
        }
        if ((u->name_id == CDISASM_X86_NAME_AND || u->name_id == CDISASM_X86_NAME_OR || u->name_id == CDISASM_X86_NAME_XOR || u->name_id == CDISASM_X86_NAME_ADD ||
             u->name_id == CDISASM_X86_NAME_SUB || u->name_id == CDISASM_X86_NAME_SHL || u->name_id == CDISASM_X86_NAME_SHR) &&
            u->operand_count == 2 && o->type == CDISASM_OPERAND_REGISTER && o->reg != CDISASM_X86_REG_ESP && o->reg != CDISASM_X86_REG_EBP && o[1].type != CDISASM_OPERAND_MEMORY)
            continue; /* Registers only. */
        if ((u->name_id == CDISASM_X86_NAME_FSTP || u->name_id == CDISASM_X86_NAME_FST) && u->operand_count == 1 && control_local(o) && o->base_reg == p->base_reg &&
            !frame_overlap(o, at) && !frame_overlap(o, other))
            continue; /* Written elsewhere in the frame. */
        if (u->name_id != CDISASM_X86_NAME_MOV || u->operand_count != 2) break;
        if (o->type == CDISASM_OPERAND_MEMORY) {
            unseen = control_local(o) && o->base_reg == p->base_reg && o->size == 4 && (uint32_t)o->imm == other && o[1].type != CDISASM_OPERAND_MEMORY;
            if (!unseen && control_local(o) && o->base_reg == p->base_reg && !frame_overlap(o, at) && !frame_overlap(o, other)) continue; /* Another slot. */
            break;
        }
        if (o->type != CDISASM_OPERAND_REGISTER || o->reg == CDISASM_X86_REG_ESP || o->reg == CDISASM_X86_REG_EBP) break;
        if (o[1].type == CDISASM_OPERAND_MEMORY && (control_local(o + 1) && o[1].base_reg == p->base_reg ? frame_overlap(o + 1, other) : frame_escapes(l))) break;
    }
    cdisasm_opcode whole = *p;
    whole.size = 8;
    whole.imm = (whole.imm & ~UINT64_C(0xffffffff)) | (upper ? other : at);
    xdc_ir_id value = read_operand(l, p + 1, 32), old = unseen ? xdc_ir_constant(l->graph, 64, 0) : read_operand(l, &whole, 64);
    if (value == XDC_IR_NONE || old == XDC_IR_NONE) return -1;
    xdc_ir_id parts[] = {old, value};
    return write_operand(l, &whole, unseen && !upper ? resize(l, value, 32, 64, false) : make(l, XDC_IR_INSERT, 64, parts, 2, upper ? 32 : 0, 0)) ? 1 : -1;
}
/* POP ECX that only takes down the frame (Borland): the slot it pops is one
 * of a double, and nothing but the way out follows. ECX is then no value of
 * the program: undefined, so that a use of it would be refused. */
static int double_popped(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    size_t next = (size_t)(d->address - l->input->address);
    if (d->name_id != CDISASM_X86_NAME_POP || d->operand_count != 1 || d->opcode->type != CDISASM_OPERAND_REGISTER || d->opcode->reg != CDISASM_X86_REG_ECX || l->spliced_count ||
        !l->sp_places || l->sp_places[next] == X64_NO_PLACE || l->bp_place == X64_NO_PLACE)
        return 0;
    const uint32_t at = (uint32_t)l->sp_places[next] - (uint32_t)l->bp_place;
    if (!double_local(l, CDISASM_X86_REG_EBP, at) && !double_local(l, CDISASM_X86_REG_EBP, at - 4)) return 0;
    for (;;) {
        next += l->instructions[l->map[next]].opcode_size;
        if (next >= l->input->code_size || l->map[next] == XDC_IR_NONE) return 0;
        const cdisasm_instruction *u = l->instructions + l->map[next];
        if (u->name_id == CDISASM_X86_NAME_RET) break;
        if (u->name_id != CDISASM_X86_NAME_POP) return 0;
    }
    return adjust_sp(l, 8) && write_register(l, CDISASM_X86_REG_ECX, make(l, XDC_IR_UNDEFINED, 32, NULL, 0, 0, 0)) ? 1 : -1;
}
/* XOR of the byte that holds a double local's sign: that bit of the whole. */
static int double_sign(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    if (d->name_id != CDISASM_X86_NAME_XOR || d->operand_count != 2 || p->size != 1 || !control_local(p) || p[1].type != CDISASM_OPERAND_IMMEDIATE || l->spliced_count ||
        (d->opcode_flags & CDISASM_PREFIX_EFFECTIVE_LOCK) || !double_local(l, p->base_reg, (uint32_t)p->imm - 7))
        return 0;
    cdisasm_opcode whole = *p;
    whole.size = 8;
    whole.imm = (whole.imm & ~UINT64_C(0xffffffff)) | (uint32_t)((uint32_t)p->imm - 7);
    const uint64_t with = p[1].imm & 0xff;
    xdc_ir_id old = read_operand(l, &whole, 64);
    if (old == XDC_IR_NONE) return -1;
    xdc_ir_id value = binary(l, XDC_IR_XOR, 64, old, xdc_ir_constant(l->graph, 64, with << 56));
    xdc_ir_id byte = make(l, XDC_IR_EXTRACT, 8, &old, 1, 56, 0), changed = make(l, XDC_IR_EXTRACT, 8, &value, 1, 56, 0);
    return flags(l, byte, xdc_ir_constant(l->graph, 8, with), changed, 8, 0) && write_operand(l, &whole, value) ? 1 : -1;
}
static int double_halves(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const size_t off = (size_t)(d->address - l->input->address), next = off + d->opcode_size;
    if (d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && p->type == CDISASM_OPERAND_REGISTER && p->size == 4 && control_local(p + 1) && p[1].size == 4 &&
        !l->spliced_count) {
        /* A half read back is that half of the whole double. */
        const uint32_t at = (uint32_t)p[1].imm;
        const bool upper = !double_local(l, p[1].base_reg, at);
        if (upper && !double_local(l, p[1].base_reg, at - 4)) return 0;
        cdisasm_opcode whole = p[1];
        whole.size = 8;
        whole.imm = (whole.imm & ~UINT64_C(0xffffffff)) | (upper ? at - 4 : at);
        xdc_ir_id value = read_operand(l, &whole, 64);
        return value != XDC_IR_NONE && write_register(l, p->reg, make(l, XDC_IR_EXTRACT, 32, &value, 1, upper ? 32 : 0, 0)) ? 1 : -1;
    }
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || p->size != 4 || !control_local(p) || p[1].type == CDISASM_OPERAND_MEMORY || l->spliced_count) return 0;
    if (l->pair_at == d->address && l->pair_value != XDC_IR_NONE) {
        const cdisasm_instruction *first = l->instructions + l->map[(size_t)(l->pair_first - l->input->address)];
        const bool upward = (uint32_t)p->imm == (uint32_t)first->opcode[0].imm + 4;
        xdc_ir_id mine = read_operand(l, p + 1, 32), half[] = {upward ? l->pair_value : mine, upward ? mine : l->pair_value};
        if (mine == XDC_IR_NONE) return -1;
        half[0] = resize(l, half[0], 32, 64, false);
        cdisasm_opcode whole = upward ? first->opcode[0] : *p;
        whole.size = 8;
        l->pair_value = XDC_IR_NONE;
        return write_operand(l, &whole, make(l, XDC_IR_INSERT, 64, half, 2, 32, 0)) ? 1 : -1;
    }
    if (next >= l->input->code_size || l->map[next] == XDC_IR_NONE || !l->x87_carry[next] || l->control.storing) return 0;
    const cdisasm_instruction *second = l->instructions + l->map[next];
    /* Only register loads may stand between, and none that can see the first
     * half: from another place of the frame, or through a pointer where the
     * body never takes an address in its frame. */
    for (unsigned steps = 0; steps < 3 && second->name_id == CDISASM_X86_NAME_MOV && second->operand_count == 2 && second->opcode[0].type == CDISASM_OPERAND_REGISTER; steps++) {
        const cdisasm_opcode *from = second->opcode + 1;
        if (second->opcode[0].reg == CDISASM_X86_REG_ESP || second->opcode[0].reg == CDISASM_X86_REG_EBP) return 0;
        if (from->type == CDISASM_OPERAND_MEMORY && (control_local(from) && from->base_reg == p->base_reg ? frame_overlap(from, (uint32_t)p->imm) : frame_escapes(l))) return 0;
        const size_t after = (size_t)(second->address - l->input->address) + second->opcode_size;
        if (after >= l->input->code_size || l->map[after] == XDC_IR_NONE || !l->x87_carry[after]) return 0;
        second = l->instructions + l->map[after];
    }
    const cdisasm_opcode *q = second->opcode;
    if (second->name_id != CDISASM_X86_NAME_MOV || second->operand_count != 2 || q->size != 4 || !control_local(q) || q->base_reg != p->base_reg || q[1].type == CDISASM_OPERAND_MEMORY) return 0;
    const uint32_t apart = (uint32_t)q->imm - (uint32_t)p->imm, low = apart == 4 ? (uint32_t)p->imm : (uint32_t)q->imm;
    if (apart != 4 && apart != (uint32_t)-4) return 0;
    if (!double_slot(l, p->base_reg, low)) return 0;
    l->pair_value = read_operand(l, p + 1, 32);
    l->pair_first = d->address;
    l->pair_at = second->address;
    return l->pair_value != XDC_IR_NONE ? 1 : -1;
}
static const cdisasm_instruction *instruction_at(const x64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->instruction_count; ++i)
        if (l->instructions[i].address == address) return l->instructions + i;
    return NULL;
}
/* The next store of the register with the cookie, before it is written again. */
static void find_cookie_store(x64_lifter *l, uint64_t next, uint32_t reg)
{
    for (unsigned steps = 0; steps < 24 && !l->cookie_store; steps++) {
        const cdisasm_instruction *q = instruction_at(l, next);
        if (!q || (q->opcode_groups & CDISASM_GROUP_JUMP) || q->name_id == CDISASM_X86_NAME_CALL || q->name_id == CDISASM_X86_NAME_RET) break;
        if (q->name_id == CDISASM_X86_NAME_MOV && q->operand_count == 2 && q->opcode[0].type == CDISASM_OPERAND_MEMORY &&
            q->opcode[1].type == CDISASM_OPERAND_REGISTER && q->opcode[1].reg == reg &&
            (q->opcode[0].base_reg == CDISASM_X86_REG_RSP || q->opcode[0].base_reg == CDISASM_X86_REG_ESP || q->opcode[0].base_reg == CDISASM_X86_REG_RBP ||
             q->opcode[0].base_reg == CDISASM_X86_REG_EBP))
            l->cookie_store = q->address;
        if (q->name_id == CDISASM_X86_NAME_PUSH && q->opcode[0].type == CDISASM_OPERAND_REGISTER && q->opcode[0].reg == reg) break;
        if (!l->cookie_store && q->operand_count && q->opcode[0].type == CDISASM_OPERAND_REGISTER && q->opcode[0].reg == reg &&
            (q->opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE))
            break;
        next += q->opcode_size;
    }
}
/* Linux stack protector guard load: MOV r, fs:[0x28] on x64 or MOV r, gs:[0x14]
 * on x86-32. The value is the compiler's canary, never a source variable: it
 * is stored in a frame slot and compared before the check call, both removed
 * from the body already. Lift it as nothing so the prologue reads. */
static bool linux_guard_load(const x64_lifter *l, const cdisasm_instruction *d)
{

    if (!l->input->linux_guard || !l->input->c_division || l->machine || l->gpr == 16) return false;
    if (d->operand_count != 2 || d->name_id != CDISASM_X86_NAME_MOV) return false;
    const cdisasm_opcode *a = d->opcode, *b = d->opcode + 1;
    if (a->type != CDISASM_OPERAND_REGISTER || a->size != (l->gpr == 32 ? 4 : 8)) return false;
    if (b->type != CDISASM_OPERAND_MEMORY || b->base_reg || b->index_reg || b->size != a->size) return false;
    if (b->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) return false;
    if (l->gpr == 64)
        return b->segment_reg == CDISASM_X86_REG_FS && b->imm == 0x28;
    /* x86-32: MOV r, gs:[0x14], including the moffs A1 form clang emits. */
    return b->segment_reg == CDISASM_X86_REG_GS && ((b->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? b->address : b->imm) == 0x14;
}
/* The load of the Windows stack cookie: the frame's cookie is stored and
 * read again by the check, never a source value. It is UNDEFINED like the
 * frame's copy, with the same width and read. A COFF object names the
 * cookie only as an imported symbol: the 64-bit RIP-relative load before
 * the XOR with the frame is the cookie. Other loads (a global constant
 * read into a register the body uses elsewhere) keep their own meaning. */
static bool cookie_global_load(x64_lifter *l, const cdisasm_instruction *d)
{
    if (!l->input->cookie_check || l->input->cookie_address || l->gpr != 64) return false;
    if (d->operand_count != 2 || d->name_id != CDISASM_X86_NAME_MOV) return false;
    const cdisasm_opcode *a = d->opcode, *b = d->opcode + 1;
    if (a->type != CDISASM_OPERAND_REGISTER || a->size != 8 || b->type != CDISASM_OPERAND_MEMORY || b->size != 8 || b->index_reg || b->segment_reg) return false;
    if (!b->base_reg || b->base_reg != CDISASM_X86_REG_RIP) return false;
    if (b->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) return false;
    const cdisasm_instruction *next = instruction_at(l, d->address + d->opcode_size);
    /* Match only a global immediately mixed with the frame register. */
    if (!next || next->name_id != CDISASM_X86_NAME_XOR || next->operand_count != 2 || next->opcode[0].type != CDISASM_OPERAND_REGISTER ||
        next->opcode[0].reg != a->reg || next->opcode[1].type != CDISASM_OPERAND_REGISTER ||
        (next->opcode[1].reg != CDISASM_X86_REG_RSP && next->opcode[1].reg != CDISASM_X86_REG_RBP &&
         next->opcode[1].reg != CDISASM_X86_REG_ESP && next->opcode[1].reg != CDISASM_X86_REG_EBP))
        return false;
    return true;
}
static bool plain_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    unsigned bits = p->size * 8;
    uint64_t target;
    { /* An overridden other-operation destination is a call or a branch. */
        const xxdecompiler_source_dest_override *override = dest_override(l, d->address);
        if (override && override->kind == XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH) {
            if (override->target < l->input->address || override->target - l->input->address >= l->input->code_size) return false;
            uint32_t block = l->blocks[override->target - l->input->address];
            return block != XDC_IR_NONE && xdc_ir_jump(l->graph, block);
        }
        if (override && override->kind == XXDECOMPILER_SOURCE_DEST_CALLOTHER_CALL) return call(l);
    }
    if (l->gpr == 16) {
        int real = real_mode_instruction(l);
        if (real) return real > 0;
    }
    {
        int x87 = x87_instruction(l);
        if (x87) return x87 > 0;
    }
    /* The canary itself is never a source value: the store into the frame
     * slot and the check that reads it back are removed before lifting.
     * A defined zero keeps signature inference from rejecting an undefined
     * register live-in on the 32-bit frame ABI, where a register is not one
     * of the graph's entry values. */
    if (linux_guard_load(l, d)) return write_operand(l, p, make(l, XDC_IR_CONSTANT, l->gpr, NULL, 0, 0, 0));
    if (cookie_global_load(l, d)) {
        return write_operand(l, p, make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0));
    }
    {
        const int named = intrinsic_instruction(l);
        if (named) return named > 0;
    }
    if (l->gpr == 32 && l->input->c_division && !l->machine) {
        int halves = double_halves(l);
        if (!halves) halves = double_half(l);
        if (!halves) halves = double_popped(l);
        if (!halves) halves = double_sign(l);
        if (halves) return halves > 0;
    }
    /* The ABI leaves the x87 stack empty across calls and returns here. */
    bool float_result = (l->gpr != 64 || l->input->return_type.bits == 80) && l->input->return_type.kind == XDC_IR_FLOAT && !l->input->xmm_result;
    /* Only the two checks that touch nothing may run with values on it. */
    bool check = false;
    if (l->x87_depth && d->name_id == CDISASM_X86_NAME_CALL && direct_target(d, &target)) {
        const xdc_x64_callee *callee = callee_at(l, target);
        check = (l->input->cookie_check && target == l->input->cookie_check) || (callee && (callee->runtime_helper == 4 || callee->runtime_helper == 5 || callee->runtime_helper == XDC_X86_HELPER_CHOP)) || helper_call(l, d) >= 4;
    }
    if (l->x87_depth && d->name_id == CDISASM_X86_NAME_CALL && !check) return false;
    if (l->x87_depth && d->name_id == CDISASM_X86_NAME_RET && !float_result)
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics",
                        l->x87_depth > 1 ? "x87 stack depth at return is not 1" : "x87 value at return without a floating result", d->address);
    if (l->input->cookie_check) {
        if (d->name_id == CDISASM_X86_NAME_CALL && direct_target(d, &target) && target == l->input->cookie_check) {
            /* Older Clang saves a returned call result across the helper
             * and restores EAX explicitly. A void caller has no restore. */
            if (l->input->cookie_preserves_result) {
                const cdisasm_instruction *next = instruction_at(l, d->address + d->opcode_size);
                if (next && next->name_id == CDISASM_X86_NAME_MOV && next->operand_count == 2 &&
                    next->opcode->type == CDISASM_OPERAND_REGISTER && next->opcode->reg == CDISASM_X86_REG_EAX &&
                    next->opcode[1].type == CDISASM_OPERAND_REGISTER && next->opcode[1].reg != CDISASM_X86_REG_EAX)
                    *l->input->cookie_preserves_result = true;
            }
            return true;
        }
        /* XOR of the cookie with the frame: still nothing but the cookie,
         * at the prologue and at the check. */
        if (d->name_id == CDISASM_X86_NAME_XOR && d->operand_count == 2 && p[0].type == CDISASM_OPERAND_REGISTER && p[1].type == CDISASM_OPERAND_REGISTER &&
            (p[1].reg == CDISASM_X86_REG_RSP || p[1].reg == CDISASM_X86_REG_RBP || p[1].reg == CDISASM_X86_REG_ESP || p[1].reg == CDISASM_X86_REG_EBP))
        {
            /* The prologue XOR (its frame pointer may be RBP as well as
             * RSP, at -O2 with a frame) is the only one that feeds the
             * store; the check's XOR has the store already known. */
            if (!l->cookie_store) find_cookie_store(l, d->address + d->opcode_size, p[0].reg);
            return write_register(l, p[0].reg, make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0));
        }
        /* The slot that keeps it is no variable of the source: the store
         * holds a constant so that nothing in it is undefined. */
        if (l->cookie_store && d->address == l->cookie_store) {
            xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), address(l, p), xdc_ir_constant(l->graph, l->gpr, 0)};
            if (l->input->cookie_store) *l->input->cookie_store = d->address;
            return xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0)));
        }
    }
    if (d->name_id == CDISASM_X86_NAME_CALL && direct_target(d, &target) && !call_return_at(l, d->address) && !l->origin_address) {
        int site = spliced_site(l, d->address), k = inline_callee(l, target);
        if (site >= 0) {
            if (target < l->input->address || target - l->input->address >= l->input->code_size || l->blocks[target - l->input->address] == XDC_IR_NONE) return false;
            return adjust_sp(l, -8) && xdc_ir_jump(l->graph, l->blocks[target - l->input->address]);
        }
        if (k >= 0 && l->inline_kind[k] == 1) return clone_inline(l, l->input->callees + k);
    }
    if (d->name_id == CDISASM_X86_NAME_RET && l->owner && !l->origin_address && l->owner[d->address - l->input->address]) {
        uint64_t next = l->spliced[l->owner[d->address - l->input->address] - 1].continuation;
        if (d->operand_count || next < l->input->address || next - l->input->address >= l->input->code_size || l->blocks[next - l->input->address] == XDC_IR_NONE)
            return false;
        return adjust_sp(l, 8) && xdc_ir_jump(l->graph, l->blocks[next - l->input->address]);
    }
    /* The direction flag is clear already, as below. */
    if (l->input->c_division && d->name_id == CDISASM_X86_NAME_CLD) return !d->operand_count;
    if (d->name_id == CDISASM_X86_NAME_ENDBR64 || (l->gpr == 32 && d->name_id == CDISASM_X86_NAME_ENDBR32)) return !d->operand_count && !(d->opcode_flags & ~(CDISASM_PREFIX_REP | CDISASM_PREFIX_EFFECTIVE_REP));
    /* "rep ret" (AMD branch-predictor idiom) is an ordinary return. */
    if (d->name_id == CDISASM_X86_NAME_RET && !d->operand_count && !(d->opcode_flags & ~(CDISASM_PREFIX_REP | CDISASM_PREFIX_EFFECTIVE_REP)) &&
        !call_return_at(l, d->address))
        return return_value(l);
    /* String instructions of another segment, or with the other counter. */
    if (l->input->c_division && (d->opcode_flags & (CDISASM_PREFIX_SEGMENT | CDISASM_PREFIX_ADDRESS_SIZE)) && string_instruction(d->name_id)) return false;
    /* A repeated copy or fill, stated as the repetitions it performs.
     *
     * The direction flag is taken to be clear. Both calling conventions
     * require it clear at a call boundary, and no instruction this lifter
     * accepts can change it: CLD, STD, IRET and the flag-word POP all refuse,
     * which is checked here rather than assumed (writes_flag_word). The count
     * is RCX, which must be a proved constant within the element limit --
     * see prove_strings; the loop a run-time count would need is not
     * constructible, because one instruction owns one physical block.
     *
     * REPE and REPNE forms of CMPS and SCAS are not these: they leave the
     * loop on a comparison, so their count is not the whole story. They keep
     * refusing. */
    /* A move or fill compares nothing: with REPNE, as Watcom 10 writes it, it
     * is the same repetition. */
    if ((d->opcode_flags & (l->input->c_division ? CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE : CDISASM_PREFIX_EFFECTIVE_REP)) && d->operand_count <= 2 &&
        !(d->opcode_flags & ((l->input->c_division ? 0 : CDISASM_PREFIX_EFFECTIVE_REPNE) | CDISASM_PREFIX_EFFECTIVE_LOCK)) &&
        (d->name_id == CDISASM_X86_NAME_MOVSB || d->name_id == CDISASM_X86_NAME_MOVSW || d->name_id == CDISASM_X86_NAME_MOVSD || d->name_id == CDISASM_X86_NAME_MOVSQ ||
         d->name_id == CDISASM_X86_NAME_STOSB || d->name_id == CDISASM_X86_NAME_STOSW || d->name_id == CDISASM_X86_NAME_STOSD || d->name_id == CDISASM_X86_NAME_STOSQ)) {
        bool copy =
            d->name_id == CDISASM_X86_NAME_MOVSB || d->name_id == CDISASM_X86_NAME_MOVSW || d->name_id == CDISASM_X86_NAME_MOVSD || d->name_id == CDISASM_X86_NAME_MOVSQ;
        unsigned bytes = d->name_id == CDISASM_X86_NAME_MOVSB || d->name_id == CDISASM_X86_NAME_STOSB   ? 1
                         : d->name_id == CDISASM_X86_NAME_MOVSW || d->name_id == CDISASM_X86_NAME_STOSW ? 2
                         : d->name_id == CDISASM_X86_NAME_MOVSD || d->name_id == CDISASM_X86_NAME_STOSD ? 4
                                                                                                        : 8;
        const unsigned w = l->gpr;
        if (l->writes_flag_word || (w != 64 && (!l->input->c_division || l->machine))) return false;
        if (w == 16 && (!l->es_data || bytes > 2)) return false; /* The destination is in ES. */
        const unsigned rcx = gp(l, 1), rsi = gp(l, 6), rdi = gp(l, 7), rax = gp(l, 0);
        xdc_ir_id count = read_register(l, rcx);
        if (count == XDC_IR_NONE) return false;
        if (!l->lower_strings) {
            /* The count is not known yet, so record the site and
             * over-approximate: memory unknown, the pointers unknown, the
             * counter emptied. Sound for the proof that follows. */
            if (l->string_count >= l->input->code_size) return false;
            l->strings[l->string_count++] = (x64_string_site){d->address, count, bytes, 0, false, {XDC_IR_NONE, XDC_IR_NONE}};
            xdc_ir_id deps[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), count};
            if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_MEMORY_CLOBBER, memory_type(), deps, 2, 0, origin(l, 0)))) return false;
            if (copy && !write_register(l, rsi, make(l, XDC_IR_UNDEFINED, w, NULL, 0, 0, 0))) return false;
            return write_register(l, rdi, make(l, XDC_IR_UNDEFINED, w, NULL, 0, 0, 0)) &&
                   write_register(l, rcx, xdc_ir_constant(l->graph, w, 0));
        }
        const x64_string_site *site = NULL;
        for (size_t i = 0; i < l->string_count; i++)
            if (l->strings[i].address == d->address) site = l->strings + i;
        if (!site || site->bytes != bytes) return false;
        if (!site->proven) return string_loop(l, site, copy, false, false);
        uint64_t repeats = site->repeats;
        xdc_ir_id source = copy ? read_register(l, rsi) : XDC_IR_NONE;
        xdc_ir_id destination = read_register(l, rdi);
        xdc_ir_id element = copy ? XDC_IR_NONE : resize(l, read_register(l, rax), w, bytes * 8, false);
        if (destination == XDC_IR_NONE || (copy && source == XDC_IR_NONE) || (!copy && element == XDC_IR_NONE)) return false;
        for (uint64_t k = 0; k < repeats; k++) {
            xdc_ir_id step = xdc_ir_constant(l->graph, w, k * bytes);
            xdc_ir_id value = element;
            if (copy) {
                xdc_ir_id from[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), binary(l, XDC_IR_ADD, w, source, step)};
                value = make(l, XDC_IR_LOAD, bytes * 8, from, 2, 0, 0);
            }
            xdc_ir_id into[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), binary(l, XDC_IR_ADD, w, destination, step), value};
            if (value == XDC_IR_NONE || into[1] == XDC_IR_NONE) return false;
            if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), into, 3, 0, origin(l, 0)))) return false;
        }
        xdc_ir_id advance = xdc_ir_constant(l->graph, w, repeats * bytes);
        if (copy && !write_register(l, rsi, binary(l, XDC_IR_ADD, w, source, advance))) return false;
        return write_register(l, rdi, binary(l, XDC_IR_ADD, w, destination, advance)) &&
               write_register(l, rcx, xdc_ir_constant(l->graph, w, 0));
    }
    /* REPE/REPNE SCASB and REPE CMPSB: the loop leaves on the comparison too. */
    if (l->input->c_division && !l->machine && !l->writes_flag_word && !l->spliced_count && !(d->opcode_flags & CDISASM_PREFIX_EFFECTIVE_LOCK) &&
        (d->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE)) && (d->name_id == CDISASM_X86_NAME_SCASB || d->name_id == CDISASM_X86_NAME_CMPSB)) {
        const bool pair = d->name_id == CDISASM_X86_NAME_CMPSB;
        if (l->gpr == 16 && !l->es_data) return false; /* ES:[DI] is compared. */
        if (!l->lower_strings) {
            static const unsigned lost[] = {XDC_X64_CF, XDC_X64_ZF, XDC_X64_SF, XDC_X64_OF, XDC_X64_PF};
            if (l->string_count >= l->input->code_size) return false;
            l->strings[l->string_count++] = (x64_string_site){d->address, make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0), 1, 0, false, {XDC_IR_NONE, XDC_IR_NONE}};
            for (unsigned i = 0; i < 5; i++)
                if (!xdc_ir_write(l->graph, lost[i], make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0))) return false;
            return (!pair || write_register(l, gp(l, 6), make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0))) &&
                   write_register(l, gp(l, 7), make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0)) &&
                   write_register(l, gp(l, 1), make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, 0));
        }
        for (size_t i = 0; i < l->string_count; i++)
            if (l->strings[i].address == d->address) return string_loop(l, l->strings + i, pair, true, (d->opcode_flags & CDISASM_PREFIX_EFFECTIVE_REPNE) != 0);
        return false;
    }
    /* CMPSB alone: one step of the loop above, the byte at SI against the one at DI. */
    if (l->input->c_division && !l->machine && !l->writes_flag_word && d->name_id == CDISASM_X86_NAME_CMPSB &&
        !(d->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_LOCK | CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE | CDISASM_PREFIX_ADDRESS_SIZE)) && d->opcode_size == 1) {
        if (l->gpr == 16 && !l->es_data) return false;
        xdc_ir_id at[] = {read_register(l, gp(l, 6)), read_register(l, gp(l, 7))}, byte[2];
        for (unsigned i = 0; i < 2; i++) {
            xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), at[i]};
            byte[i] = at[i] == XDC_IR_NONE ? XDC_IR_NONE : make(l, XDC_IR_LOAD, 8, in, 2, 0, 0);
            if (byte[i] == XDC_IR_NONE || !write_register(l, gp(l, 6 + i), binary(l, XDC_IR_ADD, l->gpr, at[i], xdc_ir_constant(l->graph, l->gpr, 1)))) return false;
        }
        return flags(l, byte[0], byte[1], binary(l, XDC_IR_SUB, 8, byte[0], byte[1]), 8, -1);
    }
    /* Refused on purpose, not for want of the arithmetic. A LOCK-prefixed
     * read-modify-write is atomic against other processors, and the C this
     * library emits cannot state that: lowering it to the same arithmetic
     * without the prefix would describe a different program. A repeated string
     * operation is a loop over the direction flag and an implicit counter,
     * which is a control-flow mechanism rather than an instruction. APX and
     * opaque operand forms are simply not modelled. Each stays a refusal with
     * a diagnostic until the mechanism behind it exists. */
    if (d->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_LOCK | CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE | CDISASM_PREFIX_HLE_MASK |
                           CDISASM_PREFIX_APX_NDD | CDISASM_PREFIX_APX_NF | CDISASM_PREFIX_APX_ZU | CDISASM_X86_INSTRUCTION_FLAG_OPERANDS_OPAQUE))
        return false;
    if ((d->opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) && !address_size_supported(l, d)) return false;
    if (l->gpr == 64 && !l->machine && (d->opcode_flags & CDISASM_PREFIX_VEX)) {
        if (d->name_id == CDISASM_X86_NAME_VZEROUPPER) {
            for (unsigned i = YMM_UPPER; l->ymm && i < YMM_END; i++)
                if (!xdc_ir_write(l->graph, i, xdc_ir_constant(l->graph, 64, 0))) return false;
            return true;
        }
        if (!xdc_x86_vex_xmm(d) || d->name_id == CDISASM_X86_NAME_VPBROADCASTD || d->name_id == CDISASM_X86_NAME_VPCMPEQD ||
            d->name_id == CDISASM_X86_NAME_VPSRLD || d->name_id == CDISASM_X86_NAME_VPSLLD)
            return avx_dwords(l);
    }
    if (d->name_id == CDISASM_X86_NAME_NOP) return true;
    /* Hints with no architectural effect: a prefetch moves no data and cannot
     * fault, and PAUSE only tells the processor this is a spin. Nothing of the
     * program's state depends on them, so they state nothing. */
    if (d->name_id == CDISASM_X86_NAME_PREFETCH || d->name_id == CDISASM_X86_NAME_PREFETCHW || d->name_id == CDISASM_X86_NAME_PREFETCHNTA ||
        d->name_id == CDISASM_X86_NAME_PREFETCHT0 || d->name_id == CDISASM_X86_NAME_PREFETCHT1 || d->name_id == CDISASM_X86_NAME_PREFETCHT2 ||
        d->name_id == CDISASM_X86_NAME_PAUSE)
        return true;
    if (l->input->c_division) {
        int done = msvc_instruction(l);
        if (done) return done > 0;
    }
    if (d->name_id == CDISASM_X86_NAME_PXOR || d->name_id == CDISASM_X86_NAME_XORPS) {
        if (d->operand_count != 2 || p[0].type != CDISASM_OPERAND_REGISTER || p[1].type != CDISASM_OPERAND_REGISTER || p[0].reg != p[1].reg || xmm_storage(p[0].reg) < 0)
            return false;
        return write_xmm(l, p[0].reg, 64, xdc_ir_constant(l->graph, 64, 0), true);
    }
    if (d->name_id == CDISASM_X86_NAME_MOVAPS || d->name_id == CDISASM_X86_NAME_MOVAPD || d->name_id == CDISASM_X86_NAME_MOVUPS ||
        d->name_id == CDISASM_X86_NAME_MOVUPD || d->name_id == CDISASM_X86_NAME_MOVDQA || d->name_id == CDISASM_X86_NAME_MOVDQU) {
        /* Whole 128-bit moves: low and high halves travel together. */
        if (d->operand_count != 2) return false;
        int to = p[0].type == CDISASM_OPERAND_REGISTER ? xmm_storage(p[0].reg) : -1, from = p[1].type == CDISASM_OPERAND_REGISTER ? xmm_storage(p[1].reg) : -1;
        if (to >= 0 && from >= 0) {
            xdc_ir_id high = xdc_ir_read(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)from - XDC_X64_XMM0);
            return write_xmm(l, p[0].reg, 64, read_xmm(l, p[1].reg, 64), false) &&
                   (l->machine || xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)to - XDC_X64_XMM0, high));
        }
        if (l->machine) return false;
        if (to >= 0 && p[1].type == CDISASM_OPERAND_MEMORY && p[1].size == 16) {
            xdc_ir_id at = address(l, p + 1);
            if (at == XDC_IR_NONE) return false;
            xdc_ir_id low_in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), at}, high_in[] = {low_in[0], binary(l, XDC_IR_ADD, l->gpr, at, xdc_ir_constant(l->graph, l->gpr, 8))};
            xdc_ir_id low = make(l, XDC_IR_LOAD, 64, low_in, 2, 0, 1), high = make(l, XDC_IR_LOAD, 64, high_in, 2, 0, 1);
            if (low == XDC_IR_NONE || high == XDC_IR_NONE) return false;
            l->graph->nodes[low].effects = l->graph->nodes[high].effects = XDC_IR_EFFECT_READ;
            return write_xmm(l, p[0].reg, 64, low, false) && xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)to - XDC_X64_XMM0, high);
        }
        if (from >= 0 && p[0].type == CDISASM_OPERAND_MEMORY && p[0].size == 16) {
            xdc_ir_id at = address(l, p);
            if (at == XDC_IR_NONE) return false;
            xdc_ir_id halves[2] = {read_xmm(l, p[1].reg, 64), xdc_ir_read(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)from - XDC_X64_XMM0)};
            for (unsigned h = 0; h < 2; h++) {
                xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), h ? binary(l, XDC_IR_ADD, l->gpr, at, xdc_ir_constant(l->graph, l->gpr, 8)) : at, halves[h]};
                xdc_ir_id store = xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0));
                if (store == XDC_IR_NONE) return false;
                l->graph->nodes[store].effects = XDC_IR_EFFECT_WRITE;
                if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, store)) return false;
            }
            return true;
        }
        return false;
    }
    /* MOVD/MOVQ between a general register or memory and an XMM register:
     * a load into XMM zeroes every higher bit; a store copies the low scalar. */
    if ((d->name_id == CDISASM_X86_NAME_MOVD || d->name_id == CDISASM_X86_NAME_MOVQ) && d->operand_count == 2 && !l->machine) {
        unsigned width = d->name_id == CDISASM_X86_NAME_MOVD ? 32 : 64;
        int to = p[0].type == CDISASM_OPERAND_REGISTER ? xmm_storage(p[0].reg) : -1, from = p[1].type == CDISASM_OPERAND_REGISTER ? xmm_storage(p[1].reg) : -1;
        if (to >= 0 && from >= 0) return width == 64 && write_xmm(l, p[0].reg, 64, read_xmm(l, p[1].reg, 64), true);
        if (to >= 0) {
            if (p[1].size * 8 != width) return false;
            xdc_ir_id value = read_operand(l, p + 1, width);
            return value != XDC_IR_NONE && write_xmm(l, p[0].reg, width, value, true);
        }
        if (from >= 0 && p[0].size * 8 == width) return write_operand(l, p, read_xmm(l, p[1].reg, width));
        return false;
    }
    /* Low interleaves of two XMM registers: PUNPCKLDQ pairs the low dwords
     * (a0,b0,a1,b1), PUNPCKLQDQ the low qwords (a.low, b.low). */
    if ((d->name_id == CDISASM_X86_NAME_PUNPCKLDQ || d->name_id == CDISASM_X86_NAME_PUNPCKLQDQ) && d->operand_count == 2 && !l->machine &&
        p[0].type == CDISASM_OPERAND_REGISTER && p[1].type == CDISASM_OPERAND_REGISTER && xmm_storage(p[0].reg) >= 0 && xmm_storage(p[1].reg) >= 0) {
        int to = xmm_storage(p[0].reg);
        xdc_ir_id a = read_xmm(l, p[0].reg, 64), b = read_xmm(l, p[1].reg, 64), low, high;
        if (d->name_id == CDISASM_X86_NAME_PUNPCKLQDQ) {
            low = a;
            high = b;
        } else {
            xdc_ir_id a0 = resize(l, a, 64, 32, false), b0 = resize(l, b, 64, 32, false);
            xdc_ir_id a1 = resize(l, binary(l, XDC_IR_LSHR, 64, a, xdc_ir_constant(l->graph, 8, 32)), 64, 32, false);
            xdc_ir_id b1 = resize(l, binary(l, XDC_IR_LSHR, 64, b, xdc_ir_constant(l->graph, 8, 32)), 64, 32, false);
            xdc_ir_id lo_in[] = {resize(l, a0, 32, 64, false), b0}, hi_in[] = {resize(l, a1, 32, 64, false), b1};
            low = make(l, XDC_IR_INSERT, 64, lo_in, 2, 32, 0);
            high = make(l, XDC_IR_INSERT, 64, hi_in, 2, 32, 0);
        }
        if (low == XDC_IR_NONE || high == XDC_IR_NONE) return false;
        return write_xmm(l, p[0].reg, 64, low, false) && xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + (unsigned)to - XDC_X64_XMM0, high);
    }
    if (d->name_id == CDISASM_X86_NAME_XORPD || d->name_id == CDISASM_X86_NAME_ANDPD) {
        if (d->operand_count != 2 || p[0].type != CDISASM_OPERAND_REGISTER || xmm_storage(p[0].reg) < 0) return false;
        xdc_ir_id left = read_xmm(l, p[0].reg, 64), right = p[1].type == CDISASM_OPERAND_REGISTER ? read_xmm(l, p[1].reg, 64) : immutable_vector_low(l, p + 1);
        return left != XDC_IR_NONE && right != XDC_IR_NONE &&
               write_xmm(l, p[0].reg, 64, binary(l, d->name_id == CDISASM_X86_NAME_XORPD ? XDC_IR_XOR : XDC_IR_AND, 64, left, right), false);
    }
    if (d->name_id == CDISASM_X86_NAME_CVTTSS2SI || d->name_id == CDISASM_X86_NAME_CVTTSD2SI) return float_to_integer_sse(l);
    if (d->name_id == CDISASM_X86_NAME_CVTDQ2PS || d->name_id == CDISASM_X86_NAME_CVTDQ2PD || d->name_id == CDISASM_X86_NAME_CVTPS2PD ||
        d->name_id == CDISASM_X86_NAME_CVTPD2PS)
        return packed_convert(l);
    if (d->name_id == CDISASM_X86_NAME_COMISS || d->name_id == CDISASM_X86_NAME_COMISD || d->name_id == CDISASM_X86_NAME_UCOMISS ||
        d->name_id == CDISASM_X86_NAME_UCOMISD)
        return compare_sse(l);
    if (d->name_id == CDISASM_X86_NAME_CVTSI2SS || d->name_id == CDISASM_X86_NAME_CVTSI2SD || d->name_id == CDISASM_X86_NAME_CVTSS2SD ||
        d->name_id == CDISASM_X86_NAME_CVTSD2SS || d->name_id == CDISASM_X86_NAME_SUBSS || d->name_id == CDISASM_X86_NAME_SUBSD || d->name_id == CDISASM_X86_NAME_DIVSS ||
        d->name_id == CDISASM_X86_NAME_DIVSD || d->name_id == CDISASM_X86_NAME_MULSS || d->name_id == CDISASM_X86_NAME_MULSD || d->name_id == CDISASM_X86_NAME_ADDSS ||
        d->name_id == CDISASM_X86_NAME_ADDSD || d->name_id == CDISASM_X86_NAME_SQRTSS || d->name_id == CDISASM_X86_NAME_SQRTSD ||
        d->name_id == CDISASM_X86_NAME_ROUNDSS || d->name_id == CDISASM_X86_NAME_ROUNDSD)
        return scalar_sse(l);
    if (d->name_id == CDISASM_X86_NAME_MOVSS || d->name_id == CDISASM_X86_NAME_MOVSD) {
        unsigned width = d->name_id == CDISASM_X86_NAME_MOVSS ? 32 : 64;
        if (d->operand_count != 2) return false;
        if (p[0].type == CDISASM_OPERAND_REGISTER && xmm_storage(p[0].reg) >= 0) {
            xdc_ir_id value = p[1].type == CDISASM_OPERAND_REGISTER ? read_xmm(l, p[1].reg, width) : read_operand(l, p + 1, width);
            return write_xmm(l, p[0].reg, width, value, p[1].type == CDISASM_OPERAND_MEMORY);
        }
        if (p[0].type == CDISASM_OPERAND_MEMORY && p[1].type == CDISASM_OPERAND_REGISTER && xmm_storage(p[1].reg) >= 0)
            return write_operand(l, p, read_xmm(l, p[1].reg, width));
        return false;
    }
    /* A jump to __ftol: its call, and the return it makes for this function. */
    if (truncation_tail(l, d)) return (truncation_call(l, d) ? truncation(l, truncation_call(l, d)) : wide_helper(l, helper_call(l, d))) && return_value(l);
    if (call_return_at(l, d->address)) {
        /* Flow override: a direct call (or tail jump) that then returns. */
        if (d->name_id != CDISASM_X86_NAME_CALL && d->name_id != CDISASM_X86_NAME_JMP) return false;
        const bool jumped = d->name_id == CDISASM_X86_NAME_JMP && l->gpr == 32 && !l->machine;
        const xdc_ir_id entered = jumped ? xdc_ir_read(l->graph, XDC_X64_SP) : XDC_IR_NONE;
        l->call_pop = 0;
        if (!call(l)) return false;
        if (l->graph->blocks[l->graph->current_block].terminator != XDC_IR_OPEN) return true;
        if (jumped && l->original->tail_pop) {
            /* What it removes are the arguments of this function, which its
             * return would have removed: nothing here moves ESP. */
            uint32_t *pop = l->original->tail_pop;
            *pop = *pop && *pop != l->call_pop + 1 ? UINT32_MAX : l->call_pop + 1;
            if (l->call_pop && !xdc_ir_write(l->graph, XDC_X64_SP, entered)) return false;
        }
        return return_value(l);
    }
    if (d->name_id == CDISASM_X86_NAME_RET) {
        if (d->operand_count && (d->operand_count != 1 || p[0].type != CDISASM_OPERAND_IMMEDIATE || (p[0].imm && l->gpr == 64))) return false;
        return return_value(l);
    }
    if (d->name_id == CDISASM_X86_NAME_CALL && call_ends_at(l, d)) return call(l) && (l->graph->blocks[l->graph->current_block].terminator != XDC_IR_OPEN || xdc_ir_noreturn(l->graph));
    if (d->name_id == CDISASM_X86_NAME_CALL) return call(l);
    if (d->name_id == CDISASM_X86_NAME_CBW || d->name_id == CDISASM_X86_NAME_CWDE || d->name_id == CDISASM_X86_NAME_CDQE) {
        if (d->operand_count) return false;
        unsigned from = d->name_id == CDISASM_X86_NAME_CBW ? 8 : d->name_id == CDISASM_X86_NAME_CWDE ? 16 : 32;
        unsigned src = from == 8 ? CDISASM_X86_REG_AL : from == 16 ? CDISASM_X86_REG_AX : CDISASM_X86_REG_EAX;
        unsigned dst = from == 8 ? CDISASM_X86_REG_AX : from == 16 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX;
        return write_register(l, dst, resize(l, read_register(l, src), from, from * 2, true));
    }
    if (d->name_id == CDISASM_X86_NAME_CWD)
        return !d->operand_count && write_register(l, CDISASM_X86_REG_DX, binary(l, XDC_IR_ASHR, 16, read_register(l, CDISASM_X86_REG_AX), xdc_ir_constant(l->graph, 8, 15)));
    if (d->name_id == CDISASM_X86_NAME_CDQ || d->name_id == CDISASM_X86_NAME_CQO) {
        if (d->operand_count) return false;
        unsigned width = d->name_id == CDISASM_X86_NAME_CQO ? 64 : 32;
        xdc_ir_id low = read_register(l, width == 64 ? CDISASM_X86_REG_RAX : CDISASM_X86_REG_EAX);
        return write_register(l, width == 64 ? CDISASM_X86_REG_RDX : CDISASM_X86_REG_EDX, binary(l, XDC_IR_ASHR, width, low, xdc_ir_constant(l->graph, 8, width - 1)));
    }
    /* BSF and BSR have no case either. The IR has no bit-scan primitive, and
     * a faithful expansion is a select tree one level per bit -- about a
     * hundred and thirty nodes for a 64-bit operand -- whose printed form
     * would say less than the instruction's name does. The mechanism this
     * waits for is an IR primitive for it.
     *
     * Unsigned DIV has a case only for a compiler's C, and that is a proof gap rather than an
     * arithmetic one: the quotient is only statable where the high half of the
     * dividend is proved zero and the divisor proved nonzero, and
     * prove_divides accepts a nonzero *constant* divisor only. Real callers
     * divide by a register whose nonzeroness a dominating test establishes,
     * which needs that proof to read the flow. Until it does, DIV refuses.
     * INT other than 3 is the same kind of decision: an interrupt transfers to
     * a handler whose behaviour is an operating-system contract, not an
     * architectural one, so `int 0x29` is not modelled as a trap that ends the
     * flow the way a breakpoint is. CPUID would have to invent values that the
     * program does not determine. */
    if (d->name_id == CDISASM_X86_NAME_IDIV || (d->name_id == CDISASM_X86_NAME_DIV && l->input->c_division)) {
        if (d->operand_count != 1 || (bits != 32 && bits != 64 && !((bits == 16 || bits == 8) && l->input->c_division && !l->machine) && !(bits == 16 && l->gpr == 16))) return false;
        bool is_signed = d->name_id == CDISASM_X86_NAME_IDIV;
        unsigned a = bits == 64 ? CDISASM_X86_REG_RAX : bits == 32 ? CDISASM_X86_REG_EAX : bits == 16 ? CDISASM_X86_REG_AX : CDISASM_X86_REG_AL;
        unsigned dreg = bits == 64 ? CDISASM_X86_REG_RDX : bits == 32 ? CDISASM_X86_REG_EDX : bits == 16 ? CDISASM_X86_REG_DX : CDISASM_X86_REG_AH;
        xdc_ir_id low = read_register(l, a), high = read_register(l, dreg), divisor = read_operand(l, p, bits);
        xdc_ir_id pair[] = {low, divisor};
        xdc_ir_id quotient = make(l, is_signed ? XDC_IR_SDIV : XDC_IR_UDIV, bits, pair, 2, is_signed && l->input->c_division, 0);
        xdc_ir_id remainder = binary(l, XDC_IR_SUB, bits, low, binary(l, XDC_IR_MUL, bits, quotient, divisor));
        l->divides[l->divide_count++] = (x64_divide_site){d->address, low, high, divisor, quotient, bits};
        for (unsigned f = XDC_X64_CF; f <= XDC_X64_PF; f++)
            if (!xdc_ir_write(l->graph, f, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, f))) return false;
        return write_register(l, a, quotient) && write_register(l, dreg, remainder);
    }
    if (condition_index(d->name_id) >= 0 && d->operand_count == 2 && !(d->opcode_groups & CDISASM_GROUP_JUMP)) {
        if (p->type != CDISASM_OPERAND_REGISTER || (bits != 16 && bits != 32 && bits != 64)) return false;
        /* CMOV reads its source even when the predicate is false. The normal
         * dword writer clears upper32 on both predicate outcomes. */
        xdc_ir_id value = read_operand(l, p + 1, bits), old = read_operand(l, p, bits);
        /* CMOVcc and its opposite in a row, to one register: one of the two
         * always happens, and what the register held before is not read. */
        const cdisasm_instruction *first = opposite_move(l, d);
        if (first) old = read_operand(l, first->opcode + 1, bits);
        xdc_ir_id args[] = {condition(l, condition_index(d->name_id)), value, old};
        /* Origin operand 2 marks a conditional move (DISPLAY: guarded assignment). */
        return write_operand(l, p, make(l, XDC_IR_SELECT, bits, args, 3, 0, 2));
    }
    if (condition_index(d->name_id) >= 0 && !(d->opcode_groups & CDISASM_GROUP_JUMP)) {
        if (d->operand_count != 1 || p->size != 1) return false;
        return write_operand(l, p, resize(l, condition(l, condition_index(d->name_id)), 1, 8, false));
    }
    if (d->name_id == CDISASM_X86_NAME_JMP || condition_index(d->name_id) >= 0) {
        if (!direct_target(d, &target)) {
            x64_jump_site *site = jump_at(l, d->address);
            if (d->name_id != CDISASM_X86_NAME_JMP || !site || d->operand_count != 1 || p->size * 8 != l->gpr) return false;
            l->code_read = !site->data; /* Real mode: the table is in the code segment. */
            if (site->data) site->sp = xdc_ir_read(l->graph, XDC_X64_SP);
            site->value = read_operand(l, p, l->gpr);
            l->code_read = false;
            if (site->value == XDC_IR_NONE) return false;
            if (!site->resolved) return xdc_ir_noreturn(l->graph); /* discovery only, never exported */
            if (site->closure_single) {
                if (!l->probe) return false;
                uint64_t only = site->proof.targets[0];
                if (only < l->input->address || only - l->input->address >= l->input->code_size || l->blocks[only - l->input->address] == XDC_IR_NONE)
                    return xdc_ir_noreturn(l->graph);
                return xdc_ir_jump(l->graph, l->blocks[only - l->input->address]);
            }
            if (l->gpr == 32 && !l->probe && !l->machine) l->graph->nodes[site->value].table_target = true;
            site->selector = remap_selector(l, site);
            return jump_chain(l, site, 0);
        }
        if (target < l->input->address || target - l->input->address >= l->input->code_size) return false;
        uint32_t block = l->blocks[target - l->input->address];
        if (block == XDC_IR_NONE) return false;
        if (d->name_id == CDISASM_X86_NAME_JMP) return xdc_ir_jump(l->graph, block);
        size_t next = (size_t)(d->address - l->input->address) + d->opcode_size;
        if (l->false_branches && l->false_branches[d->address - l->input->address])
            return next < l->input->code_size && xdc_ir_jump(l->graph, l->blocks[next]);
        return next < l->input->code_size && xdc_ir_branch(l->graph, condition(l, condition_index(d->name_id)), block, l->blocks[next]);
    }
    for (size_t i = 0; i < l->input->room_count; i++)
        if (l->input->room[i] == d->address && d->name_id == CDISASM_X86_NAME_PUSH) return adjust_sp(l, -8); /* One slot. */
    if (d->name_id == CDISASM_X86_NAME_PUSH) {
        if (d->operand_count != 1 || (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) return false;
        const unsigned w = l->gpr;
        unsigned bits = w;
        if ((l->input->zero_unread || l->input->c_division) && pushed_argument_bits(l, &bits)) {
            if (!bits) return adjust_sp(l, -8);
        } else bits = w;
        xdc_ir_id value = real_byte_push(l) ? resize(l, l->half[0][0], 8, 16, false) : read_operand(l, p, w);
        if (value != XDC_IR_NONE && bits < w) value = resize(l, resize(l, value, w, bits, false), bits, w, false);
        xdc_ir_id sp = binary(l, XDC_IR_SUB, w, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, w, w / 8));
        if (value == XDC_IR_NONE) return false;
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), sp, value};
        return xdc_ir_write(l->graph, XDC_X64_SP, sp) &&
               xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0)));
    }
    if (d->name_id == CDISASM_X86_NAME_ENTER) { /* PUSH EBP; MOV EBP, ESP; SUB ESP, n */
        const unsigned w = l->gpr;
        if (w == 64 || d->operand_count != 2 || (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) || (p[1].imm & 31)) return false;
        xdc_ir_id frame = binary(l, XDC_IR_SUB, w, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, w, w / 8));
        xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), frame, xdc_ir_read(l->graph, XDC_X64_BP)};
        return xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0))) &&
               write_register(l, gp(l, 5), frame) &&
               xdc_ir_write(l->graph, XDC_X64_SP, binary(l, XDC_IR_SUB, w, frame, xdc_ir_constant(l->graph, w, p->imm & 0xffff)));
    }
    if (d->name_id == CDISASM_X86_NAME_PUSHFQ || d->name_id == CDISASM_X86_NAME_POPFQ) {
        /* The flag word, over the five flags this library carries: CF at bit
         * 0, PF at 2, ZF at 6, SF at 7, OF at 11, with bit 1 architecturally
         * one. The other bits -- AF, the direction, interrupt and trap flags,
         * and the reserved ones -- are not state this library models, so the
         * pushed word leaves them undefined rather than inventing zeros, and
         * the popped word is read for the five only. A save and restore pair
         * therefore round-trips exactly what is modelled, and a program that
         * reads the word as a number meets the ordinary refusal for reading
         * undefined bits. */
        const unsigned w = l->gpr;
        if (d->operand_count || (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) || w != 64) return false;
        /* A restored flag word could carry a direction this library does not
         * model, so a function that does it may not also assume the direction
         * is clear for a string operation. */
        if (d->name_id == CDISASM_X86_NAME_POPFQ) l->writes_flag_word = true;
        static const unsigned carried[] = {XDC_X64_CF, XDC_X64_PF, XDC_X64_ZF, XDC_X64_SF, XDC_X64_OF};
        static const unsigned position[] = {0, 2, 6, 7, 11};
        uint64_t defined = UINT64_C(1) << 1;
        for (unsigned i = 0; i < 5; i++) defined |= UINT64_C(1) << position[i];
        if (d->name_id == CDISASM_X86_NAME_PUSHFQ) {
            xdc_ir_id word = xdc_ir_constant(l->graph, w, UINT64_C(1) << 1);
            for (unsigned i = 0; i < 5; i++) {
                xdc_ir_id bit = resize(l, xdc_ir_read(l->graph, carried[i]), 1, w, false);
                word = binary(l, XDC_IR_OR, w, word, binary(l, XDC_IR_SHL, w, bit, xdc_ir_constant(l->graph, 8, position[i])));
            }
            word = binary(l, XDC_IR_OR, w, word,
                          binary(l, XDC_IR_AND, w, make(l, XDC_IR_UNDEFINED, w, NULL, 0, 0, 0), xdc_ir_constant(l->graph, w, ~defined & xdc_pc_width_mask(w))));
            xdc_ir_id sp = binary(l, XDC_IR_SUB, w, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, w, w / 8));
            xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), sp, word};
            if (word == XDC_IR_NONE || sp == XDC_IR_NONE) return false;
            return xdc_ir_write(l->graph, XDC_X64_SP, sp) &&
                   xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_STORE, memory_type(), in, 3, 0, origin(l, 0)));
        }
        xdc_ir_id sp = xdc_ir_read(l->graph, XDC_X64_SP), in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), sp};
        xdc_ir_id word = make(l, XDC_IR_LOAD, w, in, 2, 0, 0);
        if (word == XDC_IR_NONE) return false;
        if (!xdc_ir_write(l->graph, XDC_X64_SP, binary(l, XDC_IR_ADD, w, sp, xdc_ir_constant(l->graph, w, w / 8)))) return false;
        for (unsigned i = 0; i < 5; i++) {
            xdc_ir_id bit = make(l, XDC_IR_EXTRACT, 1, &word, 1, position[i], 0);
            if (bit == XDC_IR_NONE || !xdc_ir_write(l->graph, carried[i], bit)) return false;
        }
        return true;
    }
    if (d->name_id == CDISASM_X86_NAME_POP || d->name_id == CDISASM_X86_NAME_LEAVE) {
        bool leave = d->name_id == CDISASM_X86_NAME_LEAVE;
        const unsigned w = l->gpr;
        if ((d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) || (!leave && (d->operand_count != 1 || p->type != CDISASM_OPERAND_REGISTER || p->size * 8 != w)))
            return false;
        xdc_ir_id sp = xdc_ir_read(l->graph, leave ? XDC_X64_BP : XDC_X64_SP), in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), sp};
        /* Clang gives back the room of a pushed RAX by a POP of RCX, whose
         * value is made of two locals and belongs to nobody. */
        bool room = !leave && w == 64 && l->input->room_count && l->input->microsoft_abi && p->reg == CDISASM_X86_REG_RCX;
        /* The same with (R)AX itself. A final POP into the result
         * register leaves no integer result, also for void x86-32 calls. */
        bool result_room = false;
        if (!leave && l->input->room_count && l->input->room[0] == l->input->address && (p->reg == CDISASM_X86_REG_RAX || p->reg == CDISASM_X86_REG_EAX))
            for (size_t i = 0; i < l->instruction_count; i++)
                if (l->instructions[i].address == d->address + d->opcode_size && l->instructions[i].name_id == CDISASM_X86_NAME_RET) room = result_room = true;
        /* An allocated local can itself have been filled with a result.
         * In that case keep the actual read for the stack analysis. */
        if (result_room && w == 32)
            for (size_t i = 0; i < l->instruction_count; ++i) {
                const cdisasm_instruction *q = l->instructions + i;
                if (q->operand_count && q->opcode[0].type == CDISASM_OPERAND_MEMORY && (q->opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE) &&
                    (q->opcode[0].base_reg == CDISASM_X86_REG_ESP || q->opcode[0].base_reg == CDISASM_X86_REG_EBP)) {
                    room = false;
                    break;
                }
            }
        xdc_ir_id value = room ? make(l, XDC_IR_UNDEFINED, w, NULL, 0, result_room ? XDC_X64_NO_RESULT : 0, 0) : make(l, XDC_IR_LOAD, w, in, 2, 0, 0);
        if (!xdc_ir_write(l->graph, XDC_X64_SP, binary(l, XDC_IR_ADD, w, sp, xdc_ir_constant(l->graph, w, w / 8)))) return false;
        return write_register(l, leave ? gp(l, 5) : p->reg, value);
    }
    if ((d->name_id == CDISASM_X86_NAME_IMUL || d->name_id == CDISASM_X86_NAME_MUL) && d->operand_count == 1) {
        /* Widening multiply: rDX:rAX (AX for bytes) = rAX * source. */
        bool sign = d->name_id == CDISASM_X86_NAME_IMUL;
        /* The 64-bit form needs a 128-bit product whose reciprocal idioms the
         * AST does not yet recover; it stays unsupported here. Measured, with
         * the form enabled: where the high half is dead the output is the
         * product itself, but a division by three through the usual reciprocal
         * prints its whole synthesis -- one 336-character expression where the
         * division is what the program means. Refusing says that plainly;
         * printing it would raise the coverage number and lower the output's
         * worth. The mechanism this waits for is reciprocal recovery in the
         * AST, not arithmetic here. For a known C compiler the C is what is
         * asked for, long or not (as ARM64's UMULH). */
        if ((p->type != CDISASM_OPERAND_REGISTER && p->type != CDISASM_OPERAND_MEMORY) || (bits != 8 && bits != 16 && bits != 32 && (bits != 64 || !l->input->c_division))) return false;
        xdc_ir_id b = read_operand(l, p, bits), rax = xdc_ir_read(l->graph, 0);
        xdc_ir_id a = l->gpr == 16 && bits == 32 ? read_register(l, CDISASM_X86_REG_EAX) : resize(l, rax, l->gpr, bits, false);
        if (a == XDC_IR_NONE || b == XDC_IR_NONE) return false;
        xdc_ir_id low, high;
        if (bits < 64) {
            xdc_ir_id product = binary(l, XDC_IR_MUL, bits * 2, resize(l, a, bits, bits * 2, sign), resize(l, b, bits, bits * 2, sign));
            /* High half as trunc(shift(product, w)): the canonical form of a
             * reciprocal-division multiply. */
            low = resize(l, product, bits * 2, bits, false);
            high = resize(l, binary(l, sign ? XDC_IR_ASHR : XDC_IR_LSHR, bits * 2, product, xdc_ir_constant(l->graph, 8, bits)), bits * 2, bits, false);
            if (bits == 8) {
                xdc_ir_id in[] = {rax, product};
                if (!xdc_ir_write(l->graph, 0, make(l, XDC_IR_INSERT, l->gpr, in, 2, 0, 0))) return false;
            }
        } else if (l->wide_unsigned && !sign) {
            low = binary(l, XDC_IR_MUL, 64, a, b);
            high = binary(l, XDC_IR_UMULH, 64, a, b);
        } else {
            xdc_ir_id mask = xdc_ir_constant(l->graph, 64, UINT32_MAX), shift = xdc_ir_constant(l->graph, 8, 32);
            xdc_ir_id a0 = binary(l, XDC_IR_AND, 64, a, mask), a1 = binary(l, XDC_IR_LSHR, 64, a, shift);
            xdc_ir_id b0 = binary(l, XDC_IR_AND, 64, b, mask), b1 = binary(l, XDC_IR_LSHR, 64, b, shift);
            xdc_ir_id p00 = binary(l, XDC_IR_MUL, 64, a0, b0), p01 = binary(l, XDC_IR_MUL, 64, a0, b1);
            xdc_ir_id p10 = binary(l, XDC_IR_MUL, 64, a1, b0), p11 = binary(l, XDC_IR_MUL, 64, a1, b1);
            xdc_ir_id middle = binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_LSHR, 64, p00, shift),
                                      binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_AND, 64, p01, mask), binary(l, XDC_IR_AND, 64, p10, mask)));
            high = binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_ADD, 64, p11, binary(l, XDC_IR_LSHR, 64, p01, shift)),
                          binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_LSHR, 64, p10, shift), binary(l, XDC_IR_LSHR, 64, middle, shift)));
            if (sign) {
                xdc_ir_id zero = xdc_ir_constant(l->graph, 64, 0), asign = make(l, XDC_IR_EXTRACT, 1, &a, 1, 63, 0), bsign = make(l, XDC_IR_EXTRACT, 1, &b, 1, 63, 0);
                xdc_ir_id acorrection[] = {asign, b, zero}, bcorrection[] = {bsign, a, zero};
                high = binary(l, XDC_IR_SUB, 64, binary(l, XDC_IR_SUB, 64, high, make(l, XDC_IR_SELECT, 64, acorrection, 3, 0, 0)),
                              make(l, XDC_IR_SELECT, 64, bcorrection, 3, 0, 0));
            }
            low = binary(l, XDC_IR_MUL, 64, a, b);
        }
        if (low == XDC_IR_NONE || high == XDC_IR_NONE) return false;
        xdc_ir_id overflow = sign ? binary(l, XDC_IR_NE, 1, high, binary(l, XDC_IR_ASHR, bits, low, xdc_ir_constant(l->graph, 8, bits - 1)))
                                  : binary(l, XDC_IR_NE, 1, high, xdc_ir_constant(l->graph, bits, 0));
        if (!xdc_ir_write(l->graph, XDC_X64_CF, overflow) || !xdc_ir_write(l->graph, XDC_X64_OF, overflow)) return false;
        const unsigned undefined_flags[] = {XDC_X64_ZF, XDC_X64_SF, XDC_X64_PF};
        for (unsigned i = 0; i < sizeof(undefined_flags) / sizeof(*undefined_flags); i++)
            if (!xdc_ir_write(l->graph, undefined_flags[i], make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0))) return false;
        if (bits == 8) return true;
        unsigned base = bits == 16 ? CDISASM_X86_REG_AX : bits == 32 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX;
        unsigned high_reg = bits == 16 ? CDISASM_X86_REG_DX : bits == 32 ? CDISASM_X86_REG_EDX : CDISASM_X86_REG_RDX;
        return write_register(l, base, low) && write_register(l, high_reg, high);
    }
    if (d->name_id == CDISASM_X86_NAME_IMUL) {
        if ((d->operand_count != 2 && d->operand_count != 3) || p->type != CDISASM_OPERAND_REGISTER || (bits != 16 && bits != 32 && bits != 64)) return false;
        unsigned source = d->operand_count == 3 ? 1 : 0;
        if ((p[1].type != CDISASM_OPERAND_REGISTER && p[1].type != CDISASM_OPERAND_MEMORY) || (d->operand_count == 3 && p[2].type != CDISASM_OPERAND_IMMEDIATE))
            return false;
        xdc_ir_id a = read_operand(l, p + source, bits), b = read_operand(l, p + source + 1, bits);
        if (a == XDC_IR_NONE || b == XDC_IR_NONE) return false;
        xdc_ir_id low, overflow;
        if (bits < 64) {
            xdc_ir_id left = resize(l, a, bits, bits * 2, true), right = resize(l, b, bits, bits * 2, true);
            xdc_ir_id product = binary(l, XDC_IR_MUL, bits * 2, left, right);
            low = resize(l, product, bits * 2, bits, false);
            overflow = binary(l, XDC_IR_NE, 1, product, resize(l, low, bits, bits * 2, true));
        } else {
            /* Compute the unsigned high product with 32-bit limbs, then
             * subtract the two signed corrections modulo2^64. Every
             * intermediate fits its declared bitvector; no host128 type or
             * signed overflowing arithmetic is needed. */
            xdc_ir_id mask = xdc_ir_constant(l->graph, 64, UINT32_MAX), shift = xdc_ir_constant(l->graph, 8, 32);
            xdc_ir_id a0 = binary(l, XDC_IR_AND, 64, a, mask), a1 = binary(l, XDC_IR_LSHR, 64, a, shift);
            xdc_ir_id b0 = binary(l, XDC_IR_AND, 64, b, mask), b1 = binary(l, XDC_IR_LSHR, 64, b, shift);
            xdc_ir_id p00 = binary(l, XDC_IR_MUL, 64, a0, b0), p01 = binary(l, XDC_IR_MUL, 64, a0, b1);
            xdc_ir_id p10 = binary(l, XDC_IR_MUL, 64, a1, b0), p11 = binary(l, XDC_IR_MUL, 64, a1, b1);
            xdc_ir_id middle = binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_LSHR, 64, p00, shift),
                                      binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_AND, 64, p01, mask), binary(l, XDC_IR_AND, 64, p10, mask)));
            xdc_ir_id high = binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_ADD, 64, p11, binary(l, XDC_IR_LSHR, 64, p01, shift)),
                                    binary(l, XDC_IR_ADD, 64, binary(l, XDC_IR_LSHR, 64, p10, shift), binary(l, XDC_IR_LSHR, 64, middle, shift)));
            xdc_ir_id zero = xdc_ir_constant(l->graph, 64, 0), asign = make(l, XDC_IR_EXTRACT, 1, &a, 1, 63, 0), bsign = make(l, XDC_IR_EXTRACT, 1, &b, 1, 63, 0);
            xdc_ir_id acorrection[] = {asign, b, zero}, bcorrection[] = {bsign, a, zero};
            high = binary(l, XDC_IR_SUB, 64, binary(l, XDC_IR_SUB, 64, high, make(l, XDC_IR_SELECT, 64, acorrection, 3, 0, 0)),
                          make(l, XDC_IR_SELECT, 64, bcorrection, 3, 0, 0));
            low = binary(l, XDC_IR_MUL, 64, a, b);
            overflow = binary(l, XDC_IR_NE, 1, high, binary(l, XDC_IR_ASHR, 64, low, xdc_ir_constant(l->graph, 8, 63)));
        }
        if (!xdc_ir_write(l->graph, XDC_X64_CF, overflow) || !xdc_ir_write(l->graph, XDC_X64_OF, overflow)) return false;
        const unsigned undefined_flags[] = {XDC_X64_ZF, XDC_X64_SF, XDC_X64_PF};
        for (unsigned i = 0; i < sizeof(undefined_flags) / sizeof(*undefined_flags); i++)
            if (!xdc_ir_write(l->graph, undefined_flags[i], make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0))) return false;
        return write_register(l, p->reg, low);
    }
    if (d->name_id == CDISASM_X86_NAME_INT3 || (d->name_id == CDISASM_X86_NAME_INT && d->operand_count == 1 && p->type == CDISASM_OPERAND_IMMEDIATE && p->imm == 3)) {
        /* A breakpoint transfers to the handler and nothing of this function
         * continues after it. Its state is the handler's business, so none of
         * this function's own is stated past this point; the block ends. */
        return xdc_ir_noreturn(l->graph);
    }
    if (d->name_id == CDISASM_X86_NAME_INC || d->name_id == CDISASM_X86_NAME_DEC || d->name_id == CDISASM_X86_NAME_NEG || d->name_id == CDISASM_X86_NAME_NOT) {
        /* One operand, read and written back. INC and DEC are the addition
         * and the subtraction of one that leave CF exactly as they found it;
         * NEG is the subtraction from zero, whose borrow and overflow are the
         * carry and overflow the manual defines for it; NOT defines no flag
         * at all, so it writes none. */
        if (d->operand_count != 1 || (bits != 8 && bits != 16 && bits != 32 && bits != 64)) return false;
        xdc_ir_id value = read_operand(l, p, bits);
        if (value == XDC_IR_NONE) return false;
        if (d->name_id == CDISASM_X86_NAME_NOT) return write_operand(l, p, binary(l, XDC_IR_XOR, bits, value, xdc_ir_constant(l->graph, bits, xdc_pc_width_mask(bits))));
        bool negate = d->name_id == CDISASM_X86_NAME_NEG, down = d->name_id == CDISASM_X86_NAME_DEC;
        xdc_ir_id a = negate ? xdc_ir_constant(l->graph, bits, 0) : value;
        xdc_ir_id b = negate ? value : xdc_ir_constant(l->graph, bits, 1);
        xdc_ir_id result = binary(l, negate || down ? XDC_IR_SUB : XDC_IR_ADD, bits, a, b);
        return result != XDC_IR_NONE && flags_defined(l, a, b, result, bits, negate || down ? -1 : 1, negate ? X64_FLAG_ALL : X64_FLAG_ALL & ~X64_FLAG_CF) &&
               write_operand(l, p, result);
    }
    if (d->operand_count != 2 || (bits != 8 && bits != 16 && bits != 32 && bits != 64)) return false;
    if (d->name_id == CDISASM_X86_NAME_LEA) {
        if (p->type != CDISASM_OPERAND_REGISTER || (bits != 16 && bits != 32 && bits != 64)) return false;
        cdisasm_opcode place = p[1];
        if (l->input->c_division) place.segment_reg = 0; /* An address is computed without its segment: GCC pads code so. */
        return write_register(l, p->reg, address(l, &place));
    }
    if (d->name_id == CDISASM_X86_NAME_MOV && l->gpr == 32 && bits == 32 && p->type == CDISASM_OPERAND_REGISTER && p[1].type == CDISASM_OPERAND_MEMORY && l->x87_preds && !l->origin_address &&
        (p[1].base_reg == CDISASM_X86_REG_ESP || p[1].base_reg == CDISASM_X86_REG_EBP || p[1].index_reg == CDISASM_X86_REG_EBP) && !p[1].segment_reg) {
        /* Watcom reads a narrow argument, local or element so that it is the top of the
         * word (MOV EAX, [ESP + 1]; SAR EAX, 24). The shift, which nothing
         * else reaches, drops the bytes below it: they are not read. */
        const cdisasm_instruction *shift = next_use(l, d, p->reg);
        if (shift && (shift->name_id == CDISASM_X86_NAME_SAR || shift->name_id == CDISASM_X86_NAME_SHR) && shift->operand_count == 2 && shift->opcode[0].type == CDISASM_OPERAND_REGISTER &&
            shift->opcode[0].reg == p->reg && shift->opcode[0].size == 4 && shift->opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (shift->opcode[1].imm == 24 || shift->opcode[1].imm == 16)) {
            const unsigned low = (unsigned)shift->opcode[1].imm;
            cdisasm_opcode part = p[1];
            part.imm += low / 8;
            part.size = (unsigned)(4 - low / 8);
            return write_operand(l, p, binary(l, XDC_IR_SHL, 32, resize(l, read_operand(l, &part, 32 - low), 32 - low, 32, false), xdc_ir_constant(l->graph, 8, low)));
        }
    }
    if (d->name_id == CDISASM_X86_NAME_MOV || d->name_id == CDISASM_X86_NAME_MOVABS) return write_operand(l, p, read_operand(l, p + 1, bits));
    if (d->name_id == CDISASM_X86_NAME_MOVZX || d->name_id == CDISASM_X86_NAME_MOVSX || d->name_id == CDISASM_X86_NAME_MOVSXD) {
        unsigned from = p[1].size * 8;
        if (p->type != CDISASM_OPERAND_REGISTER || !from || from >= bits) return false;
        return write_register(l, p->reg, resize(l, read_operand(l, p + 1, from), from, bits, d->name_id != CDISASM_X86_NAME_MOVZX));
    }
    if ((d->name_id == CDISASM_X86_NAME_SHR || d->name_id == CDISASM_X86_NAME_SHL || d->name_id == CDISASM_X86_NAME_SAR || d->name_id == CDISASM_X86_NAME_ROR ||
         d->name_id == CDISASM_X86_NAME_ROL) &&
        p[1].type == CDISASM_OPERAND_REGISTER && p[1].reg == CDISASM_X86_REG_CL) {
        /* A count held in CL is masked to five bits, six at sixty-four, and a
         * masked count of zero affects no flag at all -- so each flag this
         * operation defines is a choice between the definition it had and the
         * new one. Only the widths at which a masked count is always below
         * the operand width are stated: at eight and sixteen bits a masked
         * count can exceed it, and what the flags hold then is not something
         * this lowering can state, so it refuses. */
        if (l->input->c_division && !l->machine && l->gpr != 16 && (bits == 8 || bits == 16) && (d->name_id == CDISASM_X86_NAME_ROR || d->name_id == CDISASM_X86_NAME_ROL)) {
            /* By the count modulo the width; CF and OF are left unstated. */
            const bool left = d->name_id == CDISASM_X86_NAME_ROL;
            const xdc_ir_id value = read_operand(l, p, bits), count = read_operand(l, p + 1, 8);
            if (value == XDC_IR_NONE || count == XDC_IR_NONE) return false;
            const xdc_ir_id low = xdc_ir_constant(l->graph, 8, bits - 1), by = binary(l, XDC_IR_AND, 8, count, low);
            const xdc_ir_id back = binary(l, XDC_IR_AND, 8, binary(l, XDC_IR_SUB, 8, xdc_ir_constant(l->graph, 8, bits), by), low);
            const xdc_ir_id result = binary(l, XDC_IR_OR, bits, binary(l, left ? XDC_IR_SHL : XDC_IR_LSHR, bits, value, by), binary(l, left ? XDC_IR_LSHR : XDC_IR_SHL, bits, value, back));
            return result != XDC_IR_NONE && undefined_flags(l, X64_FLAG_CF | X64_FLAG_OF) && write_operand(l, p, result);
        }
        if (l->input->c_division && !l->machine && l->gpr != 16 && (bits == 8 || bits == 16)) {
            /* A masked count of 0..31 on the operand widened to 32 bits is
             * exactly the narrow shift. Its carry is left unstated. */
            const bool sign = d->name_id == CDISASM_X86_NAME_SAR;
            const xdc_ir_id value = read_operand(l, p, bits), count = read_operand(l, p + 1, 8);
            if (value == XDC_IR_NONE || count == XDC_IR_NONE) return false;
            const xdc_ir_id masked = binary(l, XDC_IR_AND, 8, count, xdc_ir_constant(l->graph, 8, 31)), unchanged = binary(l, XDC_IR_EQ, 1, masked, xdc_ir_constant(l->graph, 8, 0));
            const xdc_ir_id result = resize(l, binary(l, d->name_id == CDISASM_X86_NAME_SHL ? XDC_IR_SHL : sign ? XDC_IR_ASHR : XDC_IR_LSHR, 32, resize(l, value, bits, 32, sign), masked), 32, bits, false);
            if (result == XDC_IR_NONE) return false;
            xdc_ir_id before[3];
            for (unsigned i = 0; i < 3; i++) before[i] = xdc_ir_read(l->graph, i == 0 ? XDC_X64_ZF : i == 1 ? XDC_X64_SF : XDC_X64_PF);
            if (!flags(l, value, value, result, bits, 0) || !undefined_flags(l, X64_FLAG_CF | X64_FLAG_OF)) return false;
            for (unsigned i = 0; i < 3; i++) {
                const unsigned flag = i == 0 ? XDC_X64_ZF : i == 1 ? XDC_X64_SF : XDC_X64_PF;
                xdc_ir_id args[] = {unchanged, before[i], xdc_ir_read(l->graph, flag)};
                if (!xdc_ir_write(l->graph, flag, make(l, XDC_IR_SELECT, 1, args, 3, 0, 0))) return false;
            }
            return write_operand(l, p, result);
        }
        if (bits != 32 && bits != 64) return false;
        bool rotate = d->name_id == CDISASM_X86_NAME_ROR || d->name_id == CDISASM_X86_NAME_ROL;
        bool left = d->name_id == CDISASM_X86_NAME_SHL || d->name_id == CDISASM_X86_NAME_ROL;
        bool arithmetic = d->name_id == CDISASM_X86_NAME_SAR;
        xdc_ir_id value = read_operand(l, p, bits), count = read_operand(l, p + 1, 8);
        if (value == XDC_IR_NONE || count == XDC_IR_NONE) return false;
        unsigned width_mask = bits - 1;
        xdc_ir_id masked = binary(l, XDC_IR_AND, 8, count, xdc_ir_constant(l->graph, 8, width_mask));
        xdc_ir_id unchanged = binary(l, XDC_IR_EQ, 1, masked, xdc_ir_constant(l->graph, 8, 0));
        xdc_ir_id single = binary(l, XDC_IR_EQ, 1, masked, xdc_ir_constant(l->graph, 8, 1));
        /* The complementary amount, itself masked, so that a zero count never
         * asks for a shift by the whole width. */
        xdc_ir_id complement = binary(l, XDC_IR_AND, 8, binary(l, XDC_IR_SUB, 8, xdc_ir_constant(l->graph, 8, bits), masked), xdc_ir_constant(l->graph, 8, width_mask));
        xdc_ir_id result, carry;
        if (rotate) {
            result = binary(l, XDC_IR_OR, bits, binary(l, left ? XDC_IR_SHL : XDC_IR_LSHR, bits, value, masked),
                            binary(l, left ? XDC_IR_LSHR : XDC_IR_SHL, bits, value, complement));
            if (result == XDC_IR_NONE) return false;
            carry = make(l, XDC_IR_EXTRACT, 1, &result, 1, left ? 0 : bits - 1, 0);
        } else {
            result = binary(l, left ? XDC_IR_SHL : arithmetic ? XDC_IR_ASHR : XDC_IR_LSHR, bits, value, masked);
            /* The last bit shifted out, whose index a zero count would put
             * out of range, so it is masked too and the choice below discards
             * it. */
            xdc_ir_id index =
                left ? complement : binary(l, XDC_IR_AND, 8, binary(l, XDC_IR_SUB, 8, masked, xdc_ir_constant(l->graph, 8, 1)), xdc_ir_constant(l->graph, 8, width_mask));
            carry = binary(l, XDC_IR_NE, 1, binary(l, XDC_IR_AND, bits, binary(l, XDC_IR_LSHR, bits, value, index), xdc_ir_constant(l->graph, bits, 1)),
                           xdc_ir_constant(l->graph, bits, 0));
        }
        if (result == XDC_IR_NONE || carry == XDC_IR_NONE) return false;
        /* OF is architecturally defined for a count of one only. */
        xdc_ir_id top = make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 1, 0);
        xdc_ir_id single_of = rotate ? (left ? binary(l, XDC_IR_XOR, 1, top, carry) : binary(l, XDC_IR_XOR, 1, top, make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 2, 0)))
                              : arithmetic ? xdc_ir_constant(l->graph, 1, 0)
                              : left       ? binary(l, XDC_IR_XOR, 1, top, carry)
                                           : make(l, XDC_IR_EXTRACT, 1, &value, 1, bits - 1, 0);
        xdc_ir_id of_args[] = {single, single_of, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0)};
        xdc_ir_id overflow = make(l, XDC_IR_SELECT, 1, of_args, 3, 0, 0);
        if (top == XDC_IR_NONE || single_of == XDC_IR_NONE || overflow == XDC_IR_NONE) return false;
        /* Each flag: its previous definition where the masked count is zero,
         * the new one otherwise. A rotate defines only CF and OF; a shift
         * defines ZF, SF and PF from its result as well. */
        unsigned registers[5];
        xdc_ir_id values[5];
        unsigned written = 0;
        registers[written] = XDC_X64_CF;
        values[written++] = carry;
        registers[written] = XDC_X64_OF;
        values[written++] = overflow;
        if (!rotate) {
            xdc_ir_id zero = binary(l, XDC_IR_EQ, 1, result, xdc_ir_constant(l->graph, bits, 0));
            xdc_ir_id parity = xdc_ir_constant(l->graph, 1, 1);
            for (unsigned i = 0; i < 8; i++) parity = binary(l, XDC_IR_XOR, 1, parity, make(l, XDC_IR_EXTRACT, 1, &result, 1, i, 0));
            registers[written] = XDC_X64_ZF;
            values[written++] = zero;
            registers[written] = XDC_X64_SF;
            values[written++] = top;
            registers[written] = XDC_X64_PF;
            values[written++] = parity;
        }
        for (unsigned i = 0; i < written; i++) {
            xdc_ir_id args[] = {unchanged, xdc_ir_read(l->graph, registers[i]), values[i]};
            xdc_ir_id chosen = make(l, XDC_IR_SELECT, 1, args, 3, 0, 0);
            if (values[i] == XDC_IR_NONE || chosen == XDC_IR_NONE) return false;
            if (!xdc_ir_write(l->graph, registers[i], chosen)) return false;
        }
        return write_operand(l, p, result);
    }
    if ((d->name_id == CDISASM_X86_NAME_RCL || d->name_id == CDISASM_X86_NAME_RCR) && (bits == 8 || bits == 16 || bits == 32) &&
        (d->operand_count == 1 || (d->operand_count == 2 && p[1].type == CDISASM_OPERAND_IMMEDIATE && p[1].imm == 1))) {
        /* Through the carry by one place: the second half of a long shift. */
        xdc_ir_graph *g = l->graph;
        const bool left = d->name_id == CDISASM_X86_NAME_RCL;
        xdc_ir_id value = read_operand(l, p, bits), carry = resize(l, xdc_ir_read(g, XDC_X64_CF), 1, bits, false);
        if (value == XDC_IR_NONE || carry == XDC_IR_NONE) return false;
        xdc_ir_id result = left ? binary(l, XDC_IR_OR, bits, binary(l, XDC_IR_SHL, bits, value, xdc_ir_constant(g, 8, 1)), carry)
                                : binary(l, XDC_IR_OR, bits, binary(l, XDC_IR_LSHR, bits, value, xdc_ir_constant(g, 8, 1)),
                                         binary(l, XDC_IR_SHL, bits, carry, xdc_ir_constant(g, 8, bits - 1)));
        xdc_ir_id out = make(l, XDC_IR_EXTRACT, 1, &value, 1, left ? bits - 1 : 0, 0);
        if (result == XDC_IR_NONE || out == XDC_IR_NONE) return false;
        xdc_ir_id top = make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 1, 0);
        xdc_ir_id overflow = left ? binary(l, XDC_IR_XOR, 1, top, out) : binary(l, XDC_IR_XOR, 1, top, make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 2, 0));
        return xdc_ir_write(g, XDC_X64_CF, out) && xdc_ir_write(g, XDC_X64_OF, overflow) && write_operand(l, p, result);
    }
    if (d->name_id == CDISASM_X86_NAME_SHR || d->name_id == CDISASM_X86_NAME_SHL || d->name_id == CDISASM_X86_NAME_SAR) {
        if (p[1].type != CDISASM_OPERAND_IMMEDIATE) return false;
        bool left = d->name_id == CDISASM_X86_NAME_SHL, arithmetic = d->name_id == CDISASM_X86_NAME_SAR;
        unsigned shift = (unsigned)p[1].imm & (bits == 64 ? 63 : 31);
        xdc_ir_id value = read_operand(l, p, bits), result = value;
        if (shift) {
            /* Single-width shifts repeat the one-bit operation: logical
             * results become zero and arithmetic results sign-fill when a
             * masked byte/word count reaches its width. SHL/SHR CF is then
             * architecturally undefined, while SAR retains the sign bit. */
            xdc_ir_op op = left ? XDC_IR_SHL : arithmetic ? XDC_IR_ASHR : XDC_IR_LSHR;
            result = shift < bits ? binary(l, op, bits, value, xdc_ir_constant(l->graph, 8, shift))
                     : arithmetic ? binary(l, XDC_IR_ASHR, bits, value, xdc_ir_constant(l->graph, 8, bits - 1))
                                  : xdc_ir_constant(l->graph, bits, 0);
            if (!flags(l, value, value, result, bits, 0)) return false;
            xdc_ir_id carry = (shift < bits || arithmetic) ? make(l, XDC_IR_EXTRACT, 1, &value, 1,
                                                                  left           ? bits - shift
                                                                  : shift < bits ? shift - 1
                                                                                 : bits - 1,
                                                                  0)
                                                           : make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0);
            xdc_ir_id overflow = make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0);
            if (shift == 1) {
                if (arithmetic) overflow = xdc_ir_constant(l->graph, 1, 0);
                else if (left) overflow = binary(l, XDC_IR_XOR, 1, carry, make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 1, 0));
                else overflow = make(l, XDC_IR_EXTRACT, 1, &value, 1, bits - 1, 0);
            }
            if (!xdc_ir_write(l->graph, XDC_X64_CF, carry) || !xdc_ir_write(l->graph, XDC_X64_OF, overflow)) return false;
        }
        /* Even a zero-count 32-bit register operation writes the low dword,
         * clearing the architectural high dword while preserving all flags. */
        return write_operand(l, p, result);
    }
    if (d->name_id == CDISASM_X86_NAME_ROR || d->name_id == CDISASM_X86_NAME_ROL) {
        /* A rotate affects CF and OF and nothing else: SF, ZF, AF and PF are
         * unaffected, so they keep their previous definitions. A zero masked
         * count affects no flag at all. OF is architecturally defined only
         * for a count of one, and a count held in CL is not a constant this
         * lowering can state, so it is refused rather than guessed. */
        if (p[1].type != CDISASM_OPERAND_IMMEDIATE) return false;
        bool left = d->name_id == CDISASM_X86_NAME_ROL;
        unsigned count = (unsigned)p[1].imm & (bits == 64 ? 63 : 31), rotate = count % bits;
        xdc_ir_id value = read_operand(l, p, bits), result = value;
        if (value == XDC_IR_NONE) return false;
        if (count) {
            if (rotate) {
                xdc_ir_id away = binary(l, left ? XDC_IR_SHL : XDC_IR_LSHR, bits, value, xdc_ir_constant(l->graph, 8, rotate));
                xdc_ir_id back = binary(l, left ? XDC_IR_LSHR : XDC_IR_SHL, bits, value, xdc_ir_constant(l->graph, 8, bits - rotate));
                result = binary(l, XDC_IR_OR, bits, away, back);
            }
            if (result == XDC_IR_NONE) return false;
            /* The bit that came round: the low bit of a left rotate's result,
             * the high bit of a right rotate's. */
            xdc_ir_id carry = make(l, XDC_IR_EXTRACT, 1, &result, 1, left ? 0 : bits - 1, 0);
            xdc_ir_id overflow = make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, 0);
            if (count == 1) {
                xdc_ir_id top = make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 1, 0);
                overflow = left ? binary(l, XDC_IR_XOR, 1, top, carry) : binary(l, XDC_IR_XOR, 1, top, make(l, XDC_IR_EXTRACT, 1, &result, 1, bits - 2, 0));
            }
            if (carry == XDC_IR_NONE || overflow == XDC_IR_NONE) return false;
            if (!xdc_ir_write(l->graph, XDC_X64_CF, carry) || !xdc_ir_write(l->graph, XDC_X64_OF, overflow)) return false;
        }
        return write_operand(l, p, result);
    }
    if (d->name_id == CDISASM_X86_NAME_BT || d->name_id == CDISASM_X86_NAME_BTS || d->name_id == CDISASM_X86_NAME_BTR || d->name_id == CDISASM_X86_NAME_BTC) {
        /* The selected bit goes to CF; ZF is unaffected and the rest are
         * architecturally undefined. A register destination takes the offset
         * modulo its width. With a memory destination a register index is
         * signed and selects a word before or after the base. */
        if (bits != 16 && bits != 32 && bits != 64) return false;
        bool immediate = p[1].type == CDISASM_OPERAND_IMMEDIATE;
        const xdc_ir_id offset = immediate ? XDC_IR_NONE : read_operand(l, p + 1, bits);
        if (!immediate && offset == XDC_IR_NONE) return false;
        xdc_ir_id value, at = XDC_IR_NONE;
        if (!immediate && p[0].type == CDISASM_OPERAND_MEMORY) {
            if (l->gpr == 16 || l->machine || p->segment_reg || p[1].type != CDISASM_OPERAND_REGISTER) return false;
            const xdc_ir_id base = address(l, p);
            if (base == XDC_IR_NONE) return false;
            /* Arithmetic shift rounds down. Index -1 addresses the final bit
             * of the preceding word, with the same address for read and write. */
            const unsigned shift = bits == 16 ? 4 : bits == 32 ? 5 : 6;
            const xdc_ir_id word = binary(l, XDC_IR_ASHR, bits, offset, xdc_ir_constant(l->graph, 8, shift));
            const xdc_ir_id delta = binary(l, XDC_IR_MUL, l->gpr, resize(l, word, bits, l->gpr, true), xdc_ir_constant(l->graph, l->gpr, bits / 8));
            at = binary(l, XDC_IR_ADD, l->gpr, base, delta);
            if (at == XDC_IR_NONE) return false;
            xdc_ir_id in[] = {xdc_ir_read(l->graph, XDC_X64_MEMORY), at};
            value = make(l, XDC_IR_LOAD, bits, in, 2, 0, 0);
            if (value != XDC_IR_NONE) l->graph->nodes[value].effects = XDC_IR_EFFECT_READ;
        } else value = read_operand(l, p, bits);
        if (value == XDC_IR_NONE) return false;
        unsigned width_mask = bits - 1;
        xdc_ir_id selected, one = xdc_ir_constant(l->graph, bits, 1), bit;
        if (immediate) {
            unsigned index = (unsigned)p[1].imm & width_mask;
            selected = make(l, XDC_IR_EXTRACT, 1, &value, 1, index, 0);
            bit = xdc_ir_constant(l->graph, bits, UINT64_C(1) << index);
        } else {
            xdc_ir_id index = resize(l, binary(l, XDC_IR_AND, bits, offset, xdc_ir_constant(l->graph, bits, width_mask)), bits, 8, false);
            selected = binary(l, XDC_IR_NE, 1, binary(l, XDC_IR_AND, bits, binary(l, XDC_IR_LSHR, bits, value, index), one), xdc_ir_constant(l->graph, bits, 0));
            bit = binary(l, XDC_IR_SHL, bits, one, index);
        }
        if (selected == XDC_IR_NONE || bit == XDC_IR_NONE) return false;
        if (!xdc_ir_write(l->graph, XDC_X64_CF, selected)) return false;
        const unsigned undefined[] = {XDC_X64_SF, XDC_X64_OF, XDC_X64_PF};
        for (unsigned i = 0; i < sizeof(undefined) / sizeof(*undefined); i++)
            if (!xdc_ir_write(l->graph, undefined[i], make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, undefined[i]))) return false;
        if (d->name_id == CDISASM_X86_NAME_BT) return true;
        xdc_ir_op op = d->name_id == CDISASM_X86_NAME_BTS ? XDC_IR_OR : d->name_id == CDISASM_X86_NAME_BTC ? XDC_IR_XOR : XDC_IR_AND;
        xdc_ir_id operand = d->name_id == CDISASM_X86_NAME_BTR ? binary(l, XDC_IR_XOR, bits, bit, xdc_ir_constant(l->graph, bits, xdc_pc_width_mask(bits))) : bit;
        xdc_ir_id result = binary(l, op, bits, value, operand);
        return result != XDC_IR_NONE && (at == XDC_IR_NONE ? write_operand(l, p, result) : store_at(l, at, result));
    }
    if (d->name_id == CDISASM_X86_NAME_XCHG) {
        /* Two locations exchange their values and no flag is affected. The
         * values read are the ones written across, so a register exchanged
         * with itself is the no-operation it is. */
        xdc_ir_id a = read_operand(l, p, bits), b = read_operand(l, p + 1, bits);
        if (a == XDC_IR_NONE || b == XDC_IR_NONE) return false;
        return write_operand(l, p, b) && write_operand(l, p + 1, a);
    }
    if (d->name_id == CDISASM_X86_NAME_SBB && p[0].type == CDISASM_OPERAND_REGISTER && p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == p[1].reg &&
        p[0].size == p[1].size) {
        /* sbb r, r is exactly 0 - CF (all flags as for that subtraction);
         * the incoming register value cancels. */
        xdc_ir_id cf = xdc_ir_read(l->graph, XDC_X64_CF), zero = xdc_ir_constant(l->graph, bits, 0);
        xdc_ir_id borrow = resize(l, cf, 1, bits, false), value = binary(l, XDC_IR_SUB, bits, zero, borrow);
        return value != XDC_IR_NONE && flags(l, zero, borrow, value, bits, -1) && write_operand(l, p, value);
    }
    if (d->name_id == CDISASM_X86_NAME_ADC || d->name_id == CDISASM_X86_NAME_SBB) {
        /* The operation with the carry in, as the two stages it is. Their
         * carries cannot both fire -- the second can only carry out of a sum
         * the first left just below the width -- so the carry out is their
         * disjunction; their overflows compose by exclusive or, which is the
         * carry into the sign bit against the carry out of it. */
        bool down = d->name_id == CDISASM_X86_NAME_SBB;
        xdc_ir_op op = down ? XDC_IR_SUB : XDC_IR_ADD;
        xdc_ir_op carry_op = down ? XDC_IR_SUB_BORROW : XDC_IR_ADD_CARRY;
        xdc_ir_op over_op = down ? XDC_IR_SUB_OVERFLOW : XDC_IR_ADD_OVERFLOW;
        xdc_ir_id a = read_operand(l, p, bits), b = read_operand(l, p + 1, bits);
        xdc_ir_id carry = resize(l, xdc_ir_read(l->graph, XDC_X64_CF), 1, bits, false);
        if (a == XDC_IR_NONE || b == XDC_IR_NONE || carry == XDC_IR_NONE) return false;
        xdc_ir_id first = binary(l, op, bits, a, b), result = binary(l, op, bits, first, carry);
        xdc_ir_id out = binary(l, XDC_IR_OR, 1, binary(l, carry_op, 1, a, b), binary(l, carry_op, 1, first, carry));
        xdc_ir_id over = binary(l, XDC_IR_XOR, 1, binary(l, over_op, 1, a, b), binary(l, over_op, 1, first, carry));
        if (result == XDC_IR_NONE || out == XDC_IR_NONE || over == XDC_IR_NONE) return false;
        return flags_defined(l, a, b, result, bits, 0, X64_FLAG_ALL & ~(X64_FLAG_CF | X64_FLAG_OF)) && xdc_ir_write(l->graph, XDC_X64_CF, out) &&
               xdc_ir_write(l->graph, XDC_X64_OF, over) && write_operand(l, p, result);
    }
    xdc_ir_op op;
    int arithmetic = 0;
    bool store = true;
    switch (d->name_id) {
        case CDISASM_X86_NAME_ADD:
            op = XDC_IR_ADD;
            arithmetic = 1;
            break;
        case CDISASM_X86_NAME_SUB:
            op = XDC_IR_SUB;
            arithmetic = -1;
            break;
        case CDISASM_X86_NAME_CMP:
            op = XDC_IR_SUB;
            arithmetic = -1;
            store = false;
            break;
        case CDISASM_X86_NAME_AND: op = XDC_IR_AND; break;
        case CDISASM_X86_NAME_OR: op = XDC_IR_OR; break;
        case CDISASM_X86_NAME_XOR: op = XDC_IR_XOR; break;
        case CDISASM_X86_NAME_TEST:
            op = XDC_IR_AND;
            store = false;
            break;
        default: return false;
    }
    xdc_ir_id a = read_operand(l, p, bits), b = read_operand(l, p + 1, bits);
    /* This architectural idiom defines the written slice independently of
     * its incoming bits. Exact register IDs distinguish AL from AH and the
     * normal register writer retains untouched bits for byte/word writes. */
    bool zero = (op == XDC_IR_XOR || (op == XDC_IR_SUB && l->input->c_division && !l->machine)) && p[0].type == CDISASM_OPERAND_REGISTER && p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == p[1].reg && p[0].size == p[1].size;
    xdc_ir_id value = zero ? xdc_ir_constant(l->graph, bits, 0) : binary(l, op, bits, a, b);
    if (zero) a = b = value;
    /* Aligning the stack pointer down changes nothing when the caller's was
     * aligned already, and what the body computes cannot depend on which. */
    if (op == XDC_IR_AND && store && l->input->c_division && !l->machine && p[0].type == CDISASM_OPERAND_REGISTER &&
        (p[0].reg == CDISASM_X86_REG_ESP || p[0].reg == CDISASM_X86_REG_RSP) && p[1].type == CDISASM_OPERAND_IMMEDIATE) {
        const uint32_t low = 0 - (uint32_t)p[1].imm;
        if (low && low <= 64 && !(low & (low - 1))) return value != XDC_IR_NONE && flags(l, a, b, value, bits, arithmetic);
    }
    return value != XDC_IR_NONE && flags(l, a, b, value, bits, arithmetic) && (!store || write_operand(l, p, value));
}
static bool enqueue(x64_lifter *l, size_t off, size_t *queue, size_t *tail, unsigned char *queued, size_t limit, uint64_t source)
{
    if (off >= l->input->code_size) return error_at(l, XXDECOMPILER_INVALID_IMAGE, "decode", "missing fallthrough bytes", source);
    /* Spliced callee code belongs to exactly one flow (its RETs continue there). */
    if (l->owner && queued[off] && l->owner[off] != l->enqueue_owner)
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "inlined body shares code with another flow", source);
    if (queued[off]) return true;
    if (*tail >= limit) return error_at(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "instruction limit", source);
    if (l->owner) l->owner[off] = l->enqueue_owner;
    queued[off] = 1;
    queue[(*tail)++] = off;
    return true;
}
/* Turbo C searches one word per iteration. A long uses parallel low
 * and high tables; the target column always contains near offsets. */
static unsigned borland_word(const uint8_t *p)
{
    return p[0] | (unsigned)p[1] << 8;
}
static size_t borland_column(const uint8_t *p, size_t left, unsigned op, unsigned displacement)
{
    if (left < 4 || p[0] != 0x2e || p[1] != op) return 0;
    unsigned modrm = op == 0xff ? 0x27 : 0x07;
    if (p[2] == modrm + 0x40 && displacement < 128 && p[3] == displacement) return 4;
    if (left >= 5 && p[2] == modrm + 0x80 && borland_word(p + 3) == displacement) return 5;
    return 0;
}
static bool borland_stack_cmp(const x64_lifter *l, size_t off, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *cmp)
{
    const uint8_t *p = l->input->code + off;
    size_t left = l->input->code_size - off;
    if (left < 3 || p[0] != 0x3b || (p[1] != 0x46 && p[1] != 0x86)) return false;
    uint32_t size = p[1] == 0x46 ? 3 : 4;
    return left >= size && lifter_decode(l, p, size, l->input->address + off, flags, cmp) == size && !cmp->last_error_id;
}
static bool borland_switch(x64_lifter *l, size_t off, cdisasm_instruction *d, const cdisasm_x86_decode_flags *flags)
{
    const xdc_x64_input *o = l->original;
    const uint8_t *p = l->input->code + off;
    size_t left = l->input->code_size - off;
    if (left < 21 || p[0] != 0xb9 || p[3] != 0xbb || p[6] != 0x2e || !o->image_code ||
        l->jump_count >= 64 || l->machine || l->input->dest_override_count) return false;
    unsigned count = borland_word(p + 1), base = borland_word(p + 4);
    if (!count || count > XDC_JUMPTABLE_MAX_CASES) return false;
    size_t i = 6;
    cdisasm_instruction cmp;
    cdisasm_opcode key;
    const bool loads = p[i + 1] == 0x8b;
    bool wide = false;
    if (loads) {
        /* Turbo C++ loads the word: MOV AX,CS:[BX]; CMP AX,reg or CMP AX,[BP+n]. */
        if (p[i + 2] != 7) return false;
        i += 3;
        if (p[i] == 0x3b && (p[i + 1] & 0xf8) == 0xc0) {
            if (lifter_decode(l, p + i, 2, d->address + i, flags, &cmp) != 2 || cmp.last_error_id) return false;
            key = cmp.opcode[1];
            if (key.type != CDISASM_OPERAND_REGISTER || key.reg == CDISASM_X86_REG_AX || key.reg == CDISASM_X86_REG_BX || key.reg == CDISASM_X86_REG_CX) return false;
        } else {
            if (!borland_stack_cmp(l, off + i, flags, &cmp)) return false;
            key = cmp.opcode[1];
        }
        i += cmp.opcode_size;
        if (i >= left) return false;
        wide = p[i] == 0x75;
    }
    if (wide) {
        /* A long: JNE next; MOV AX,CS:[BX+2*count]; CMP AX,[BP+n+2] */
        if (key.type == CDISASM_OPERAND_REGISTER) return false;
        key.size = 4;
        size_t next = i + 2;
        if (next >= left || p[i] != 0x75) return false;
        size_t column = borland_column(p + next, left - next, 0x8b, 2 * count);
        if (!column || next + column >= left) return false;
        i = next + column;
        if (!borland_stack_cmp(l, off + i, flags, &cmp) || (uint16_t)cmp.opcode[1].imm != (uint16_t)(key.imm + 2)) return false;
        i += cmp.opcode_size;
        if (next + p[next - 1] != i + 2) return false;
    } else if (!loads) {
        /* CMP reg,CS:[BX] or CMP CS:[BX],reg. */
        if ((p[7] != 0x39 && p[7] != 0x3b) || (p[8] & 0xc7) != 7 ||
            lifter_decode(l, p + i, 3, d->address + i, flags, &cmp) != 3 || cmp.last_error_id) return false;
        key = cmp.opcode[p[7] == 0x39];
        if (key.type != CDISASM_OPERAND_REGISTER || key.reg == CDISASM_X86_REG_BX || key.reg == CDISASM_X86_REG_CX) return false;
        i += 3;
    }
    /* JE dispatch; INC BX; INC BX; LOOP compare; JMP default. */
    if (i + 8 > left || p[i] != 0x74 || p[i + 2] != 0x43 || p[i + 3] != 0x43 || p[i + 4] != 0xe2 ||
        (int8_t)p[i + 5] != -(int)i) return false;
    size_t dispatch = i + 2 + p[i + 1];
    if (dispatch > left) return false;
    int delta;
    if (p[i + 6] == 0xeb && dispatch == i + 8) delta = (int8_t)p[i + 7];
    else if (p[i + 6] == 0xe9 && dispatch == i + 9) delta = (int16_t)borland_word(p + i + 7);
    else return false;
    size_t jump = borland_column(p + dispatch, left - dispatch, 0xff, (wide ? 4 : 2) * count);
    if (!jump) return false;
    size_t span = dispatch + jump, bytes = (wide ? 6 : 4) * count;
    uint64_t table = o->segment_base + base;
    if (d->address < o->image_address || d->address - o->image_address > o->image_size ||
        span > o->image_size - (d->address - o->image_address)) return false;
    if (base + bytes > 65536 || table < o->image_address || table - o->image_address > o->image_size ||
        bytes > o->image_size - (table - o->image_address)) return false;
    for (size_t j = 0; j < span; j++)
        if ((j >= d->opcode_size && l->covered[off + j] != XDC_IR_NONE) ||
            (l->input->code_valid && l->input->code_valid[off + j] != 1) ||
            (o->image_valid && o->image_valid[d->address - o->image_address + j] != 1)) return false;
    for (size_t j = 0; j < bytes; j++)
        if (o->image_valid && o->image_valid[table - o->image_address + j] != 1) return false;
    x64_jump_site *site = l->jumps + l->jump_count;
    const uint8_t *data = o->image_code + (table - o->image_address);
    /* The search stops at the first match. Turbo C 2.0 can compare just
     * the low word of a long, so distinct cases can have the same key.
     * Compact the reachable edges, keeping the original column offsets. */
    unsigned unique = 0;
    for (unsigned j = 0; j < count; ++j) {
        uint64_t value = borland_word(data + 2 * j);
        if (wide) value |= (uint64_t)borland_word(data + 2 * count + 2 * j) << 16;
        unsigned k = 0;
        while (k < unique && site->proof.values[k] != value) k++;
        if (k < unique) continue;
        site->proof.values[unique] = value;
        site->proof.targets[unique++] = o->segment_base + borland_word(data + bytes - 2 * count + 2 * j);
    }
    site->resolved = site->sparse16 = true;
    site->address = d->address;
    site->dispatch16 = d->address + dispatch;
    site->default_address = site->dispatch16 + delta;
    site->key16 = key;
    site->loads16 = loads;
    site->selector_bits = wide ? 32 : 16;
    site->proof.count = unique;
    site->proof.keep_load = true;
    site->proof.table_base = base;
    site->proof.entries = (unsigned)bytes / 2;
    site->proof.element_bits = 16;
    l->jump_count++;
    for (size_t j = d->opcode_size; j < span; j++) l->covered[off + j] = (uint32_t)off;
    /* Treat the loop as one indirect transfer. Cover all bytes so that
     * decoding an external branch into its interior still fails. */
    d->name_id = CDISASM_X86_NAME_JMP;
    d->operand_count = 0;
    d->opcode_groups |= CDISASM_GROUP_JUMP;
    return true;
}
static bool cookie_register(const cdisasm_opcode *p, unsigned reg, unsigned word)
{
    return p->type == CDISASM_OPERAND_REGISTER && p->reg == reg && p->size == word;
}
static bool cookie_slot(const cdisasm_opcode *p, unsigned sp, unsigned word, uint64_t displacement)
{
    return p->type == CDISASM_OPERAND_MEMORY && p->size == word && p->base_reg == sp && !p->index_reg && !p->segment_reg && p->imm == displacement;
}
static bool cookie_global(const cdisasm_instruction *d, unsigned word, uint64_t *address)
{
    const cdisasm_opcode *p = d->opcode + 1;
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || d->opcode->type != CDISASM_OPERAND_REGISTER || d->opcode->size != word ||
        p->type != CDISASM_OPERAND_MEMORY || p->size != word || p->segment_reg || p->index_reg || p->base_reg != (word == 8 ? CDISASM_X86_REG_RIP : 0)) return false;
    *address = p->imm + (word == 8 ? d->address + d->opcode_size : 0);
    return true;
}
/* Clang COFF can compare the saved cookie inline and call the imported
 * helper only on mismatch. The comparison may use the result register.
 * Treat the verified frame check as one operation, preserving the value
 * from the body, just as for an unconditional call to the helper. */
static bool inline_cookie_check(const x64_lifter *l, const cdisasm_instruction *branch)
{
    if (!l->input->cookie_check || l->input->cookie_address || l->machine || l->gpr == 16 ||
        branch->name_id != CDISASM_X86_NAME_JNE || l->instruction_count < 8) return false;
    const unsigned word = l->gpr / 8, sp = word == 8 ? CDISASM_X86_REG_RSP : CDISASM_X86_REG_ESP;
    const unsigned cx = word == 8 ? CDISASM_X86_REG_RCX : CDISASM_X86_REG_ECX;
    const cdisasm_instruction *load = branch - 4, *mix = load + 1, *global = mix + 1, *cmp = global + 1;
    const uint64_t slot = load->opcode[1].imm;
    uint64_t variable, fail, target;
    if (load->name_id != CDISASM_X86_NAME_MOV || load->operand_count != 2 || load->opcode->type != CDISASM_OPERAND_REGISTER ||
        load->opcode->size != word || !cookie_slot(load->opcode + 1, sp, word, slot) || load->opcode->reg == sp ||
        mix->name_id != CDISASM_X86_NAME_XOR || mix->operand_count != 2 ||
        !cookie_register(mix->opcode, load->opcode->reg, word) || !cookie_register(mix->opcode + 1, sp, word) ||
        !cookie_global(global, word, &variable) || global->opcode->reg == load->opcode->reg || global->opcode->reg == sp ||
        cmp->name_id != CDISASM_X86_NAME_CMP || cmp->operand_count != 2 || !cookie_register(cmp->opcode, global->opcode->reg, word) ||
        !cookie_register(cmp->opcode + 1, load->opcode->reg, word) || !direct_target(branch, &fail)) return false;

    /* Only a straight-line function with a matching prologue, frame size
     * and slot. The instructions are still in discovery order here. */
    const cdisasm_instruction *frame = l->instructions;
    if (frame->name_id != CDISASM_X86_NAME_SUB || frame->operand_count != 2 || !cookie_register(frame->opcode, sp, word) ||
        frame->opcode[1].type != CDISASM_OPERAND_IMMEDIATE || frame->opcode[1].imm < word || slot > frame->opcode[1].imm - word) return false;
    for (const cdisasm_instruction *p = frame; p < branch; ++p)
        if (p->address + p->opcode_size != p[1].address || (p->opcode_groups & CDISASM_GROUP_JUMP)) return false;

    const xdc_x86_image image = {l->input->code, l->input->code_valid, l->input->code_size, l->input->address, l->gpr, .cache = l->original->cache};
    cdisasm_instruction d;
    uint64_t at = branch->address + branch->opcode_size;
    /* Only stack cleanup and RET on success. A different condition, slot,
     * global or call target must remain part of the ordinary control flow. */
    if (!xdc_x86_decode_at(&image, at, &d) || d.name_id != CDISASM_X86_NAME_ADD || d.operand_count != 2 ||
        !cookie_register(d.opcode, sp, word) || d.opcode[1].type != CDISASM_OPERAND_IMMEDIATE || d.opcode[1].imm != frame->opcode[1].imm ||
        !xdc_x86_decode_at(&image, at + d.opcode_size, &d) || d.name_id != CDISASM_X86_NAME_RET || d.operand_count ||
        d.address + d.opcode_size != fail) return false;
    if (!xdc_x86_decode_at(&image, fail, &d) || d.name_id != CDISASM_X86_NAME_MOV || d.operand_count != 2 ||
        !cookie_register(d.opcode, cx, word) || !cookie_slot(d.opcode + 1, sp, word, slot)) return false;
    fail += d.opcode_size;
    if (!xdc_x86_decode_at(&image, fail, &d) || d.name_id != CDISASM_X86_NAME_XOR || d.operand_count != 2 ||
        !cookie_register(d.opcode, cx, word) || !cookie_register(d.opcode + 1, sp, word)) return false;
    fail += d.opcode_size;
    if (!xdc_x86_decode_at(&image, fail, &d) || d.name_id != CDISASM_X86_NAME_CALL || !direct_target(&d, &target) || target != l->input->cookie_check) return false;
    /* Require the corresponding load, XOR and save in this prologue. */
    for (const cdisasm_instruction *get = frame + 1; get + 2 < load && get - frame < 24; ++get) {
        const cdisasm_instruction *key = get + 1, *save = get + 2;
        uint64_t source;
        if (cookie_global(get, word, &source) && source == variable && get->opcode->reg != sp &&
            key->name_id == CDISASM_X86_NAME_XOR && key->operand_count == 2 && cookie_register(key->opcode, get->opcode->reg, word) &&
            cookie_register(key->opcode + 1, sp, word) && save->name_id == CDISASM_X86_NAME_MOV && save->operand_count == 2 &&
            cookie_slot(save->opcode, sp, word, slot) && cookie_register(save->opcode + 1, get->opcode->reg, word)) return true;
    }
    return false;
}
static bool decode(x64_lifter *l, size_t limit)
{
    size_t capacity = l->input->code_size < limit ? l->input->code_size : limit, head = 0, tail = 0;
    size_t *queue = malloc(capacity * sizeof(*queue));
    unsigned char *queued = calloc(l->input->code_size, 1);
    if (!l->instructions) l->instructions = calloc(capacity, sizeof(*l->instructions));
    cdisasm_x86_decode_flags flags;
    bool ok = queue && queued && l->instructions && cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, l->gpr, &flags) == CDISASM_STATUS_OK;
    if (!ok) error_at(l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "decode allocation", l->input->address);
    if (ok)
        for (size_t off = 0; off < l->input->code_size; off++)
            if (l->map[off] != XDC_IR_NONE) queued[off] = 1;
    l->enqueue_owner = 0;
    if (ok && !l->instruction_count) ok = enqueue(l, l->entry, queue, &tail, queued, capacity, l->original->address);
    for (size_t j = 0; ok && j < l->jump_count; j++)
        if (l->jumps[j].resolved)
            for (unsigned k = 0; ok && k < l->jumps[j].proof.count; k++) {
                uint64_t target = l->jumps[j].proof.targets[k];
                if (target < l->input->address || target - l->input->address >= l->input->code_size) {
                    const xdc_jumptable_proof *p = &l->jumps[j].proof;
                    if (l->original->table_tail && l->jump_count == 1 && !p->assumed && !p->keep_load && p->element_bits == 64 &&
                        !p->target_base && !p->first && p->guard == XDC_IR_NONE && p->count >= 2 && p->count == p->entries)
                        *l->original->table_tail = (xdc_x64_table_tail){l->jumps[j].address, p->table_base, p->count};
                    ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "jump-table target outside supplied code", l->jumps[j].address);
                } else ok = enqueue(l, (size_t)(target - l->input->address), queue, &tail, queued, capacity, l->jumps[j].address);
            }
    while (ok && head < tail) {
        size_t off = queue[head++], available = l->input->code_size - off;
        if (available > 15) available = 15;
        l->enqueue_owner = l->owner ? l->owner[off] : 0;
        if (l->input->code_valid)
            for (size_t i = 0; i < available; i++)
                if (!l->input->code_valid[off + i]) {
                    available = i;
                    break;
                }
        if (l->instruction_count >= capacity) {
            ok = error_at(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "instruction limit", l->input->address + off);
            break;
        }
        cdisasm_instruction *d = l->instructions + l->instruction_count;
        l->instruction = NULL;
        uint32_t length = available ? lifter_decode(l, l->input->code + off, available, l->input->address + off, &flags, d) : 0;
        if (length && d->last_error_id && length == d->opcode_size && real_relocated(l, l->input->address + off, length, d)) {
            ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "decode", "instruction holds a word the loader relocates (a segment value)", l->input->address + off);
            break;
        }
        if (!length || d->last_error_id || length != d->opcode_size || length > available) {
            if (l->gpr == 16 && l->input->dos_fp_emulator && xxdecompiler_dos_fp_interrupt(l->input->code + off, available))
                ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "decode", "invalid or incomplete x87 encoding", l->input->address + off);
            else ok = error_at(l, XXDECOMPILER_INVALID_IMAGE, "decode", "invalid or unmapped instruction", l->input->address + off);
            break;
        }
        l->instruction = d;
        for (unsigned i = 0; i < length; i++)
            if (l->covered[off + i] != XDC_IR_NONE) {
                ok = error_at(l, XXDECOMPILER_INVALID_IMAGE, "cfg-structuring", "overlapping decoded instructions", d->address);
                break;
            }
        if (!ok) break;
        if (l->gpr == 32 && l->input->c_division && !l->machine) {
            const xdc_x64_input *o = l->original;
            const xdc_x86_image image = {o->image_code, o->image_valid, o->image_size, o->image_address, 32, .cache = o->cache};
            uint64_t helper;
            if (xdc_x86_stores_handler(d) || (o->image_code && (d->name_id == CDISASM_X86_NAME_CALL || d->name_id == CDISASM_X86_NAME_JMP) && direct_target(d, &helper) && xdc_x86_handler_helper(&image, helper))) {
                ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", XDC_X86_HANDLES_EXCEPTIONS, d->address);
                break;
            }
        }
        if (inline_cookie_check(l, d)) {
            const unsigned ax = l->gpr == 64 ? CDISASM_X86_REG_RAX : CDISASM_X86_REG_EAX;
            if (l->input->cookie_preserves_result && d[-4].opcode->reg != ax && d[-2].opcode->reg != ax)
                *l->input->cookie_preserves_result = true;
            /* Keep instruction boundaries and the original decode cache. */
            for (cdisasm_instruction *p = d - 4; p <= d; ++p) {
                p->name_id = CDISASM_X86_NAME_NOP;
                p->operand_count = 0;
                p->opcode_groups = 0;
            }
        }
        l->map[off] = (uint32_t)l->instruction_count++;
        for (unsigned i = 0; i < length; i++) l->covered[off + i] = (uint32_t)off;
        if (l->gpr == 16 && borland_switch(l, off, d, &flags)) {
            const x64_jump_site *site = l->jumps + l->jump_count - 1;
            for (unsigned k = 0; ok && k <= site->proof.count; ++k) {
                uint64_t dest = k == site->proof.count ? site->default_address : site->proof.targets[k];
                ok = enqueue(l, (size_t)(dest - l->input->address), queue, &tail, queued, capacity, d->address);
            }
            continue;
        }
        /* A breakpoint ends the flow where it stands: the compiler emits
         * INT3 to be reached -- after a tail call, on a path it has proved
         * impossible, and as the padding between functions -- so demanding
         * bytes after it would refuse functions over their own padding. UD2
         * is deliberately NOT one of these: its purpose is to be invalid, so
         * reaching it is evidence that the analysis went wrong, and this
         * library refuses that rather than ending a path on it (see
         * private_tests/test_noreturn.py, which pins both halves). */
        bool trap = d->name_id == CDISASM_X86_NAME_INT3 ||
                    (d->name_id == CDISASM_X86_NAME_INT && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE && d->opcode[0].imm == 3) || ends_program(l, d);
        uint64_t target;
        bool jump = (d->opcode_groups & CDISASM_GROUP_JUMP) != 0, terminal = d->name_id == CDISASM_X86_NAME_RET || trap;
        const xxdecompiler_source_dest_override *override = dest_override(l, d->address);
        if (override && override->kind == XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH) {
            /* The operation branches inside this function instead. */
            if (override->target < l->input->address || override->target - l->input->address >= l->input->code_size) {
                ok = error_at(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "overridden branch destination outside the function", d->address);
                break;
            }
            ok = enqueue(l, (size_t)(override->target - l->input->address), queue, &tail, queued, capacity, d->address);
            if (!ok) break;
            continue; /* Terminal: no fallthrough. */
        }
        /* A jump the flow override has made a call that returns is a call,
         * so a destination override may name where it goes. */
        if (override && override->kind == XXDECOMPILER_SOURCE_DEST_CALL_CALL && d->name_id != CDISASM_X86_NAME_CALL &&
            !(d->name_id == CDISASM_X86_NAME_JMP && call_return_at(l, d->address))) {
            ok = error_at(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "call destination override at a non-call", d->address);
            break;
        }
        if (call_return_at(l, d->address)) {
            /* The architectural destination is needed only when none is
             * stated: a tail jump through a table the loader fills has no
             * destination of its own until the override supplies it, which is
             * the shape of every call to an imported function. */
            bool stated = override && override->kind == XXDECOMPILER_SOURCE_DEST_CALL_CALL;
            if ((d->name_id != CDISASM_X86_NAME_CALL && d->name_id != CDISASM_X86_NAME_JMP) || (!stated && !direct_target(d, &target) && !indirect_contract(l, d->address))) {
                ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "metadata", "callreturn requires a direct call or jump", d->address);
                break;
            }
            jump = false;
            terminal = true;
        }
        if (jump && truncation_tail(l, d)) {
            jump = false;
            terminal = true;
        }
        if (jump) {
            if (!direct_target(d, &target)) {
                if (d->name_id != CDISASM_X86_NAME_JMP || d->operand_count != 1 || d->opcode[0].size * 8 != l->gpr || l->jump_count >= 64 ||
                    (l->gpr == 16 && (d->opcode[0].type != CDISASM_OPERAND_MEMORY || (d->opcode[0].segment_reg != CDISASM_X86_REG_CS && !real_data_table(l, d->opcode))))) {
                    ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "unsupported branch target", d->address);
                    break;
                }
                x64_jump_site *site = l->jumps + l->jump_count++;
                site->address = d->address;
                site->value = site->selector = site->sp = XDC_IR_NONE;
                site->data = l->gpr == 16 && d->opcode[0].segment_reg != CDISASM_X86_REG_CS;
                terminal = true;
            } else {
                if ((d->name_id != CDISASM_X86_NAME_JMP && condition_index(d->name_id) < 0 && !(l->gpr == 16 && real_loop(d->name_id))) || target < l->input->address ||
                    target - l->input->address >= l->input->code_size) {
                    ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "unsupported branch target", d->address);
                    break;
                }
                ok = enqueue(l, (size_t)(target - l->input->address), queue, &tail, queued, capacity, d->address);
                terminal = d->name_id == CDISASM_X86_NAME_JMP;
            }
        }
        if (d->name_id == CDISASM_X86_NAME_CALL && !call_return_at(l, d->address)) {
            if (override) { /* The override supplies the destination. */
            } else if (!direct_target(d, &target)) l->sites[l->site_count++] = (x64_site){d->address, 0, XDC_IR_NONE, false};
            else {
                const xdc_x64_callee *c = callee_at(l, target);
                int k = inline_callee(l, target);
                if (c && c->dispatch_register) l->sites[l->site_count++] = (x64_site){d->address, 0, XDC_IR_NONE, false};
                if (k >= 0 && l->inline_kind[k] == 2 && spliced_site(l, d->address) < 0) {
                    bool used = false;
                    for (size_t i = 0; i < l->spliced_count; i++)
                        if (l->spliced[i].callee == (size_t)k) used = true;
                    bool here = target >= l->input->address && target - l->input->address < l->input->code_size;
                    if (!used && here && target != l->original->address && l->spliced_count < 64 && l->owner) {
                        /* Splice: the body runs here; its RETs continue after the call. */
                        l->spliced[l->spliced_count].call = d->address;
                        l->spliced[l->spliced_count].continuation = d->address + length;
                        l->spliced[l->spliced_count].callee = (size_t)k;
                        l->spliced[l->spliced_count].owner = l->enqueue_owner;
                        uint8_t mine = l->enqueue_owner;
                        l->enqueue_owner = (uint8_t)(++l->spliced_count);
                        ok = enqueue(l, (size_t)(target - l->input->address), queue, &tail, queued, capacity, d->address);
                        l->enqueue_owner = mine;
                        terminal = true;
                        l->inlined |= UINT64_C(1) << k;
                    } else {
                        bool known = false;
                        for (size_t i = 0; i < l->refused_count; i++)
                            if (l->refused[i] == d->address) known = true;
                        if (!known && l->refused_count < 64) l->refused[l->refused_count++] = d->address;
                    }
                } else if (k >= 0 && l->inline_kind[k] == 1) l->inlined |= UINT64_C(1) << k;
                if (!terminal && spliced_site(l, d->address) < 0 && c && c->does_not_return) terminal = true;
                if (spliced_site(l, d->address) >= 0) terminal = true;
            }
            if (call_ends_at(l, d)) terminal = true;
        }
        if (d->name_id == CDISASM_X86_NAME_RET && l->owner && l->owner[off]) {
            /* A spliced body's return continues after its call site. */
            uint8_t site = l->owner[off];
            l->enqueue_owner = l->spliced[site - 1].owner;
            uint64_t next = l->spliced[site - 1].continuation;
            if (next < l->input->address || next - l->input->address >= l->input->code_size) {
                ok = error_at(l, XXDECOMPILER_INVALID_IMAGE, "decode", "missing fallthrough bytes", d->address);
                break;
            }
            ok = enqueue(l, (size_t)(next - l->input->address), queue, &tail, queued, capacity, d->address);
            l->enqueue_owner = site;
        }
        if (ok && !terminal) ok = enqueue(l, off + length, queue, &tail, queued, capacity, d->address);
    }
    l->instruction = NULL;
    free(queue);
    free(queued);
    return ok;
}
/* A 128-bit VEX instruction runs as its SSE form after a register move; the
 * last source goes through a register neither names when the move would
 * overwrite it. BMI2 shifts take their count modulo the width and no flags. */
/* Real mode: follow the stack words a callee may have written (dirty_slots)
 * through the instruction. 1: it was a POP of such a word and is done (the
 * register is undefined), 0: lift it as usual, -1: refused. */
static int real_dirty(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    unsigned bits = 0, shift = 0;
    if (d->name_id == CDISASM_X86_NAME_CALL) return 0; /* call() adds its own. */
    if (d->name_id == CDISASM_X86_NAME_PUSH || d->name_id == CDISASM_X86_NAME_PUSHF) {
        l->dirty_slots <<= (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) ? 2 : 1;
        return 0;
    }
    if (d->name_id == CDISASM_X86_NAME_POP || d->name_id == CDISASM_X86_NAME_POPF) {
        const bool wide = (d->opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) != 0;
        const bool dirty = l->dirty_slots & (wide ? 3 : 1);
        l->dirty_slots >>= wide ? 2 : 1;
        if (!dirty) return 0;
        if (d->name_id != CDISASM_X86_NAME_POP || d->operand_count != 1 || p->type != CDISASM_OPERAND_REGISTER || p->size != 2) return -1;
        const int index = storage(l, p->reg, &bits, &shift);
        if (index < 0 || bits != 16 || shift || index == XDC_X64_SP) return -1;
        return xdc_ir_write(l->graph, (unsigned)index, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, 0, (unsigned)index)) &&
                       xdc_ir_write(l->graph, XDC_X64_SP, binary(l, XDC_IR_ADD, 16, xdc_ir_read(l->graph, XDC_X64_SP), xdc_ir_constant(l->graph, 16, 2)))
                   ? 1
                   : -1;
    }
    if ((d->name_id == CDISASM_X86_NAME_ADD || d->name_id == CDISASM_X86_NAME_SUB) && d->operand_count == 2 && p[0].type == CDISASM_OPERAND_REGISTER &&
        storage(l, p[0].reg, &bits, &shift) == XDC_X64_SP && p[1].type == CDISASM_OPERAND_IMMEDIATE && !(p[1].imm & 1) && (p[1].imm & 0xffff) < 64) {
        const unsigned words = (unsigned)(p[1].imm & 0xffff) / 2;
        l->dirty_slots = d->name_id == CDISASM_X86_NAME_ADD ? l->dirty_slots >> words : l->dirty_slots << words;
        return 0;
    }
    /* Anything else that moves SP ends the knowledge: MOV SP, BP and the
     * like leave the words below it. */
    for (unsigned i = 0; i < d->operand_count; i++)
        if (p[i].type == CDISASM_OPERAND_REGISTER && (p[i].access & CDISASM_OPERAND_ACCESS_WRITE) && storage(l, p[i].reg, &bits, &shift) == XDC_X64_SP) l->dirty_slots = 0;
    if (d->name_id == CDISASM_X86_NAME_RET || d->name_id == CDISASM_X86_NAME_LEAVE) l->dirty_slots = 0;
    return 0;
}
/* Real mode: what SP is a constant away from, and how far. */
static xdc_ir_id real_sp_base(const xdc_ir_graph *g, xdc_ir_id sp, int32_t *offset)
{
    for (*offset = 0;;) {
        const xdc_ir_node *n = g->nodes + sp;
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || n->input_count != 2 || g->nodes[n->inputs[1]].op != XDC_IR_CONSTANT) return sp;
        *offset += n->op == XDC_IR_ADD ? (int16_t)g->nodes[n->inputs[1]].immediate : -(int16_t)g->nodes[n->inputs[1]].immediate;
        sp = n->inputs[0];
    }
}
/* Real mode: keep `pushed` true after the instruction that was just lifted;
 * `before` is SP in front of it, NONE where it ended its block. The words
 * move with SP; a PUSH adds the one it stored; anything else that changes SP
 * forgets them all. They are words of no object of C, so no store of the
 * function changes one: only a callee does, to its own arguments
 * (dirty_slots), and a callee nothing is known of to any. */
static void real_pushed(x64_lifter *l, xdc_ir_id before)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const xdc_ir_graph *g = l->graph;
    const xdc_ir_id sp = before == XDC_IR_NONE ? before : xdc_ir_read(l->graph, XDC_X64_SP);
    const size_t all = sizeof(l->pushed) / sizeof(l->pushed[0]), one = sizeof(l->pushed[0]);
    int32_t was = 0, is = 0;
    uint64_t target;
    const xdc_x64_callee *callee = d->name_id == CDISASM_X86_NAME_CALL && direct_target(d, &target) ? callee_at(l, target) : NULL;
    if (sp == XDC_IR_NONE || real_sp_base(g, before, &was) != real_sp_base(g, sp, &is) || ((is - was) & 1)) {
        memset(l->pushed, 0, sizeof(l->pushed));
        l->pushed_structure = 0;
        return;
    }
    const int words = (is - was) / 2;
    /* A structure argument lies there until SP has passed it. */
    if (!l->pushed_structure && callee && (callee->runtime_helper & 0xff) == XDC_X86_HELPER16_PUSH) {
        /* SPUSH@ returns past a preceding PUSH CS. Its net stack growth
         * then understates the copy by one word. */
        const int copied = (l->seg_previous == 3 && !xdc_x86_far(d)) - words;
        l->pushed_structure = copied > 0 ? (unsigned)copied : 0;
    } else if (l->pushed_structure) l->pushed_structure = words < (int)l->pushed_structure ? (unsigned)((int)l->pushed_structure - words) : 0;
    if (words <= -(int)all || words >= (int)all || (d->name_id == CDISASM_X86_NAME_CALL && !callee)) {
        memset(l->pushed, 0, sizeof(l->pushed));
        return;
    }
    if (words > 0) {
        memmove(l->pushed, l->pushed + words, (all - (size_t)words) * one);
        memset(l->pushed + all - (size_t)words, 0, (size_t)words * one);
    } else if (words < 0) {
        memmove(l->pushed - words, l->pushed, (all - (size_t)-words) * one);
        memset(l->pushed, 0, (size_t)-words * one);
    }
    for (size_t i = 0; i < all; i++)
        if (l->dirty_slots >> i & 1) l->pushed[i].kind = 0;
    if (d->name_id != CDISASM_X86_NAME_PUSH || d->operand_count != 1 || words != -1) return;
    const xdc_ir_node *stored = g->nodes + xdc_ir_read(l->graph, XDC_X64_MEMORY);
    unsigned bits = 0, shift = 0;
    if (real_segment(p)) {
        const xdc_ir_id value = p->reg == CDISASM_X86_REG_DS ? l->ds_value : p->reg == CDISASM_X86_REG_ES ? l->es_value : XDC_IR_NONE;
        const bool data = p->reg == CDISASM_X86_REG_SS || (p->reg == CDISASM_X86_REG_DS && value == XDC_IR_NONE) || (p->reg == CDISASM_X86_REG_ES && l->es_data);
        l->pushed[0].kind = data ? 1 : value != XDC_IR_NONE ? 2 : 0;
        l->pushed[0].value = value;
    } else if (p->type == CDISASM_OPERAND_REGISTER && storage(l, p->reg, &bits, &shift) >= 0 && bits == 16 && (l->data_regs >> storage(l, p->reg, &bits, &shift) & 1)) l->pushed[0].kind = 1;
    else if (stored->op == XDC_IR_STORE && stored->input_count == 3 && stored->inputs[1] == sp && g->nodes[stored->inputs[2]].type.bits == 16) {
        l->pushed[0].kind = 2;
        l->pushed[0].value = stored->inputs[2];
    }
}
static bool instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    if (l->gpr == 16 && d->name_id == CDISASM_X86_NAME_JMP) {
        x64_jump_site *site = jump_at(l, d->address);
        if (site && site->sparse16) {
            site->selector = read_operand(l, &site->key16, site->selector_bits);
            const unsigned clobbers[] = {3, 1, 0}; /* BX, CX and the AX of a loop that loads */
            for (unsigned i = 0; i < (site->loads16 ? 3u : 2u); ++i)
                if (!xdc_ir_write(l->graph, clobbers[i], make(l, XDC_IR_UNDEFINED, 16, NULL, 0, 0, clobbers[i]))) return false;
            return undefined_flags(l, X64_FLAG_ALL) && jump_chain(l, site, 0);
        }
    }
    /* Legacy SSE preserves the top 128 bits. A VEX.128 write always
     * clears them, including forms normalized to SSE by the decoder. */
    if (l->ymm && (d->opcode_flags & CDISASM_PREFIX_VEX) && d->operand_count && p->type == CDISASM_OPERAND_REGISTER &&
        (p->access & CDISASM_OPERAND_ACCESS_WRITE) && xmm_storage(p->reg) >= 0) {
        xdc_ir_id zero = xdc_ir_constant(l->graph, 64, 0), halves[] = {zero, zero};
        if (!upper_half(l, p->reg - CDISASM_X86_REG_XMM0, halves, true)) return false;
    }
    if (l->gpr == 16 && l->dirty_slots) {
        const int done = real_dirty(l);
        if (done) return done > 0;
    }
    /* PUSH SP stores the new SP on an 8086 and the old one from the 80286 on:
     * the program's meaning depends on the processor. */
    if (l->gpr == 16 && d->name_id == CDISASM_X86_NAME_PUSH && d->operand_count == 1 && p->type == CDISASM_OPERAND_REGISTER && p->reg == CDISASM_X86_REG_SP)
        return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "PUSH SP differs between the 8086 and later processors", d->address);
    if ((d->name_id == CDISASM_X86_NAME_SHLX || d->name_id == CDISASM_X86_NAME_SHRX || d->name_id == CDISASM_X86_NAME_SARX) && d->operand_count == 3) {
        const unsigned bits = p[0].size * 8;
        xdc_ir_id value = read_operand(l, p + 1, bits), count = read_operand(l, p + 2, bits);
        if (value == XDC_IR_NONE || count == XDC_IR_NONE) return false;
        count = binary(l, XDC_IR_AND, 8, resize(l, count, bits, 8, false), xdc_ir_constant(l->graph, 8, bits - 1));
        xdc_ir_id result = binary(l, d->name_id == CDISASM_X86_NAME_SHLX ? XDC_IR_SHL : d->name_id == CDISASM_X86_NAME_SHRX ? XDC_IR_LSHR : XDC_IR_ASHR, bits, value, count);
        return result != XDC_IR_NONE && write_operand(l, p, result);
    }
    bool three;
    const unsigned name = xdc_x86_legacy_sse(d->name_id, &three);
    if (!name || !three || d->operand_count < 3 || !xdc_x86_vex_xmm(d) || p[0].type != CDISASM_OPERAND_REGISTER || p[1].type != CDISASM_OPERAND_REGISTER ||
        p[0].reg < CDISASM_X86_REG_XMM0 || p[0].reg > CDISASM_X86_REG_XMM15 || p[1].reg < CDISASM_X86_REG_XMM0 || p[1].reg > CDISASM_X86_REG_XMM15)
        return plain_instruction(l);
    cdisasm_instruction move = *d, body = *d;
    move.name_id = CDISASM_X86_NAME_MOVAPS;
    move.operand_count = 2;
    body.name_id = name;
    for (unsigned i = 1; i + 1 < d->operand_count; i++) body.opcode[i] = body.opcode[i + 1];
    body.operand_count--;
    unsigned spare = 0;
    xdc_ir_id kept[2] = {XDC_IR_NONE, XDC_IR_NONE};
    if (body.opcode[1].type == CDISASM_OPERAND_REGISTER && body.opcode[1].reg == p[0].reg) {
        while (CDISASM_X86_REG_XMM0 + spare == p[0].reg || CDISASM_X86_REG_XMM0 + spare == p[1].reg) spare++;
        kept[0] = xdc_ir_read(l->graph, XDC_X64_XMM0 + spare);
        kept[1] = xdc_ir_read(l->graph, XDC_X64_XMM_HIGH0 + spare);
        if (!xdc_ir_write(l->graph, XDC_X64_XMM0 + spare, xdc_ir_read(l->graph, XDC_X64_XMM0 + (p[0].reg - CDISASM_X86_REG_XMM0))) ||
            !xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + spare, xdc_ir_read(l->graph, XDC_X64_XMM_HIGH0 + (p[0].reg - CDISASM_X86_REG_XMM0))))
            return false;
        body.opcode[1].reg = CDISASM_X86_REG_XMM0 + spare;
    }
    l->instruction = &move;
    bool ok = plain_instruction(l);
    l->instruction = &body;
    ok = ok && plain_instruction(l);
    l->instruction = d;
    if (ok && kept[0] != XDC_IR_NONE) ok = xdc_ir_write(l->graph, XDC_X64_XMM0 + spare, kept[0]) && xdc_ir_write(l->graph, XDC_X64_XMM_HIGH0 + spare, kept[1]);
    return ok;
}
static bool build_once(x64_lifter *l, size_t limit, size_t block_limit)
{
    xdc_ir_graph *g = l->graph;
    unsigned widths[YMM_END];
    for (size_t i = 0; l->gpr == 64 && l->input->microsoft_abi && i < l->input->callee_count; i++)
        if (l->input->callees[i].runtime_helper == 1) l->wide_unsigned = true;
    for (size_t i = 0; l->gpr == 64 && !l->machine && i < l->instruction_count; i++)
        if ((l->instructions[i].opcode_flags & CDISASM_PREFIX_VEX) && !xdc_x86_vex_xmm(l->instructions + i)) l->ymm = true;
    for (unsigned i = YMM_UPPER; i < YMM_END; i++) widths[i] = 64;
    const unsigned variables = l->ymm ? YMM_END : XDC_X64_VARIABLES + (l->x87_joined ? 8u : 0u);
    l->divide_count = 0;
    l->return_count = 0;
    l->sequence = 0;
    l->instruction = NULL;
    /* The proven string counts belong to the pass that lowers them, so the
     * list is cleared only while it is being recorded. */
    if (!l->lower_strings) l->string_count = 0;
    /* Each build starts a fresh graph, so the per-node report restarts too. */
    if (l->storage) memset(l->storage, 0, l->storage_capacity * sizeof(*l->storage));
    for (unsigned i = 0; i < XDC_X64_VARIABLES; i++)
        widths[i] = i < 16 ? l->gpr : ((i >= XDC_X64_XMM0 && i < XDC_X64_FP_STATE) || i >= XDC_X64_XMM_HIGH0) ? 64 : i < 21 ? 1 : 0;
    for (unsigned i = 0; i < 8; i++) widths[XDC_X64_X87_SLOT0 + i] = l->x87_wide >> i & 1 ? 80 : 64;
    if (!xdc_ir_graph_init(g, widths, variables, limit * 128 + 128, block_limit)) return false;
    g->address16 = l->gpr == 16;
    g->external_objects = l->input->c_object_model;
    if (!xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, memory_type(), NULL, 0, 0, origin(l, 0)))) return false;
    for (size_t i = 0; i < l->input->parameter_count; i++) {
        const xdc_x64_parameter *p = l->input->parameters + i;
        xdc_ir_id value = xdc_ir_parameter(g, p->type, p->name);
        if (p->type.kind == XDC_IR_FLOAT) value = bitcast(l, value, integer(p->type.bits));
        if (p->type.bits == 1) value = resize(l, value, 1, 8, false);
        unsigned carrier = p->reg >= XDC_X64_XMM0 ? 64 : l->gpr;
        if (p->type.bits < carrier) {
            xdc_ir_id in[] = {g->initial[p->reg], value};
            value = make(l, XDC_IR_INSERT, carrier, in, 2, 0, (unsigned)i);
        }
        if (!xdc_ir_set_initial(g, p->reg, value)) return false;
    }
    for (unsigned i = 0; i < 16; i++)
        if ((l->input->undefined_registers >> i & 1) && !xdc_ir_set_initial(g, i, make(l, XDC_IR_UNDEFINED, l->gpr, NULL, 0, 0, i))) return false;
    for (unsigned i = 0; i < 16; i++)
        if ((l->input->saved_registers >> i & 1) && !xdc_ir_set_initial(g, i, make(l, XDC_IR_CONSTANT, l->gpr, NULL, 0, 0, i))) return false;
    if (l->gpr == 16)
        for (unsigned i = 8; i < 16; ++i)
            if (!xdc_ir_set_initial(g, i, make(l, XDC_IR_UNDEFINED, 16, NULL, 0, 0, i))) return false;
    xdc_ir_type pointer = integer(l->gpr);
    pointer.kind = XDC_IR_POINTER;
    if (!xdc_ir_set_initial(g, XDC_X64_SP, xdc_ir_make(g, XDC_IR_STACK_ADDRESS, pointer, NULL, 0, 0, origin(l, 0)))) return false;
    /* The entry is block 0 even when spliced bodies lie below it. */
    l->blocks[l->entry] = xdc_ir_add_block(g, l->input->address + l->entry);
    if (l->blocks[l->entry] == XDC_IR_NONE) return false;
    for (size_t off = 0; off < l->input->code_size; off++)
        if (l->map[off] != XDC_IR_NONE && off != l->entry) {
            l->blocks[off] = xdc_ir_add_block(g, l->input->address + off);
            if (l->blocks[off] == XDC_IR_NONE) return false;
        }
    for (size_t j = 0; j < l->jump_count; j++)
        if (l->jumps[j].resolved) {
            x64_jump_site *site = l->jumps + j;
            site->helpers[0] = l->blocks[site->address - l->input->address];
            for (unsigned k = 1; k < site->proof.count; k++)
                if ((site->helpers[k] = xdc_ir_add_control_block(g, site->helpers[0])) == XDC_IR_NONE) return false;
        }
    for (size_t i = 0; l->lower_strings && i < l->string_count; i++) {
        x64_string_site *site = l->strings + i;
        for (unsigned k = 0; !site->proven && k < 2; k++) {
            if ((site->loop[k] = xdc_ir_add_control_block(g, l->blocks[site->address - l->input->address])) == XDC_IR_NONE) return false;
            g->blocks[site->loop[k]].instruction_step = true;
        }
    }
    /* x87 values flow only from the previous built instruction when it is the
     * single predecessor (fallthrough or direct jump). */
    free(l->x87_carry);
    l->x87_carry = calloc(l->input->code_size, 1);
    unsigned char *preds = calloc(l->input->code_size, 1);
    size_t *from = malloc(l->input->code_size * sizeof(*from));
    if (!l->x87_carry || !preds || !from) {
        free(preds);
        free(from);
        return false;
    }
    bool track_x87 = l->gpr == 32 || (l->gpr == 16 && l->input->return_type.kind == XDC_IR_FLOAT);
    for (size_t off = 0; off < l->input->code_size; off++)
        if (l->map[off] != XDC_IR_NONE) {
            const cdisasm_instruction *d = l->instructions + l->map[off];
            if (l->gpr == 16 && !track_x87 && cdisasm_instruction_has_x86_group(d, CDISASM_X86_GROUP_X87)) track_x87 = true;
            uint64_t target;
            bool jump = (d->opcode_groups & CDISASM_GROUP_JUMP) != 0, conditional = jump && d->name_id != CDISASM_X86_NAME_JMP;
            size_t next = off + d->opcode_size;
            bool falls = d->name_id != CDISASM_X86_NAME_RET && !ends_program(l, d) && !(jump && !conditional) && !call_return_at(l, d->address) && !call_ends_at(l, d);
            if (falls && next < l->input->code_size) {
                if (preds[next] < 255) preds[next]++;
                from[next] = off;
            }
            if (jump && direct_target(d, &target) && target >= l->input->address && target - l->input->address < l->input->code_size) {
                size_t t = (size_t)(target - l->input->address);
                if (preds[t] < 255) preds[t]++;
                from[t] = off;
            } else if (jump)
                for (size_t t = 0; t < l->input->code_size; t++)
                    if (l->map[t] != XDC_IR_NONE) preds[t] = 255; /* Tables: no carry. */
        }
    if (track_x87 && l->input->c_division && !l->machine && !l->spliced_count && (!x87_find_depths(l) || (l->gpr == 32 && !find_places(l)))) {
        free(preds);
        free(from);
        return false;
    }
    l->pair_at = 0;
    l->pair_value = XDC_IR_NONE;
    l->x87_previous = SIZE_MAX;
    for (size_t off = 0; off < l->input->code_size; off++)
        if (l->map[off] != XDC_IR_NONE) {
            l->x87_carry[off] = preds[off] == 1 && l->x87_previous != SIZE_MAX && from[off] == l->x87_previous && !l->spliced_count;
            l->x87_previous = off;
        }
    free(from);
    free(l->x87_preds);
    l->x87_preds = preds;
    l->win16_known = false;
    l->es_value = l->ds_value = XDC_IR_NONE;
    l->x87_waiting_count = 0;
    l->x87_depth = 0;
    for (size_t off = 0; off < l->input->code_size; off++)
        if (l->map[off] != XDC_IR_NONE) {
            l->instruction = l->instructions + l->map[off];
            l->sequence = 0;
            bool x87_known = true;
            if (!l->x87_carry[off]) {
                if (l->control.truncating) {
                    error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "x87 rounding control across blocks", l->instruction->address);
                    return false;
                }
                memset(&l->control, 0, sizeof(l->control));
                l->x87_depth = 0;
                for (unsigned k = 0; k < 8; k++) l->x87[k] = XDC_IR_NONE;
                for (unsigned k = 0; k < 3; k++) l->x87_cc[k] = XDC_IR_NONE;
                x87_known = false;
                for (size_t k = 0; k < l->x87_waiting_count; k++) {
                    const struct x87_waiting *w = l->x87_waiting + k;
                    if (w->at != off || !w->same || w->seen != l->x87_preds[off]) continue;
                    l->x87_depth = w->depth;
                    memcpy(l->x87, w->x87, sizeof(l->x87[0]) * w->depth);
                    memcpy(l->x87_cc, w->cc, sizeof(l->x87_cc));
                    x87_known = true;
                }
            }
            if (l->gpr == 16) {
                if (!l->x87_carry[off]) {
                    l->es_data = false;
                    l->es_value = XDC_IR_NONE;
                    l->seg_last = l->data_regs = 0;
                    l->dirty_slots = 0;
                    memset(l->pushed, 0, sizeof(l->pushed));
                    l->pushed_structure = 0;
                }
                l->seg_previous = l->seg_last;
                l->seg_last = 0;
            }
            l->code_read = false;
            if (l->gpr == 16 && !l->x87_carry[off]) memset(l->half, 0xff, sizeof(l->half));
            xdc_ir_id word_before[8];
            bool begun = xdc_ir_begin_block(g, l->blocks[off]);
            for (unsigned k = 0; begun && l->gpr == 16 && k < 8; k++) word_before[k] = xdc_ir_read(g, k);
            begun = begun && (x87_known || x87_read_slots(l, off));
            const bool jumps = (l->instruction->opcode_groups & CDISASM_GROUP_JUMP) != 0;
            if (begun && jumps) begun = x87_write_slots(l, off);
            bool lifted = begun && (l->gpr != 16 || real_data_flow(l, off)) && instruction(l);
            if (lifted && !jumps && l->x87_joined && g->blocks[l->blocks[off]].terminator == XDC_IR_OPEN) lifted = x87_write_slots(l, off);
            if (l->x87_again) return false;
            if (!lifted) {
                /* An operand form that has no value here is what an unsupported instruction looks like, no limit. */
                const bool limit = g->error && strcmp(g->error, "invalid SSA operand");
                if (!l->diagnostic || l->diagnostic->status == XXDECOMPILER_OK)
                    error_at(l, limit ? XXDECOMPILER_LIMIT_REACHED : XXDECOMPILER_UNSUPPORTED, limit ? "resource-limit" : "unsupported-semantics",
                             limit ? g->error : NULL, l->instruction->address);
                return false;
            }
            if (track_x87 && !x87_leave(l, off)) return false;
            /* A copy of DS or SS survives unrelated instructions. Compare
             * whole register values so implicit and partial writes count. */
            if (l->gpr == 16) {
                real_pushed(l, g->current_block == l->blocks[off] ? word_before[XDC_X64_SP] : XDC_IR_NONE);
                for (unsigned k = 0; l->data_regs && k < 8; k++)
                    if (g->current_block != l->blocks[off] || xdc_ir_read(g, k) != word_before[k]) l->data_regs &= (unsigned char)~(1u << k);
                if (l->seg_last == 2) l->data_regs |= (unsigned char)(1u << l->seg_register);
            }
            /* A byte stays known only while the register holds the word its
             * write made: any other write, and any other block, forgets it. */
            for (unsigned k = 0; l->gpr == 16 && k < 4; k++)
                if ((l->half[k][0] != XDC_IR_NONE || l->half[k][1] != XDC_IR_NONE) &&
                    (g->current_block != l->blocks[off] || (xdc_ir_read(g, k) != word_before[k] && xdc_ir_read(g, k) != l->half_word[k])))
                    l->half[k][0] = l->half[k][1] = XDC_IR_NONE;
            if (g->blocks[l->blocks[off]].terminator == XDC_IR_OPEN) {
                size_t next = off + l->instruction->opcode_size;
                if (next >= l->input->code_size || l->blocks[next] == XDC_IR_NONE || !xdc_ir_jump(g, l->blocks[next])) return false;
            }
        }
    for (size_t j = 0; j < l->jump_count; j++)
        if (l->jumps[j].resolved) {
            x64_jump_site *site = l->jumps + j;
            l->instruction = l->instructions + l->map[site->address - l->input->address];
            for (unsigned k = 1; k < site->proof.count; k++) {
                l->sequence = UINT32_C(0x80000000) + k * 4;
                if (!xdc_ir_begin_block(g, site->helpers[k]) || !jump_chain(l, site, k)) return false;
            }
        }
    l->instruction = NULL;
    return true;
}
/* A join of x87 values found on the way asks for another build in which its
 * predecessors write them; each one is found once, and each slot widened once. */
static bool block_limit_error(x64_lifter *l)
{
    char message[96];
    const size_t limit = l->graph->block_limit;
    snprintf(message, sizeof(message), "more than %zu block%s (--max-blocks)", limit, limit == 1 ? "" : "s");
    return error_at(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", message, l->input->address);
}

static bool build(x64_lifter *l, size_t limit, size_t block_limit)
{
    for (unsigned tries = 0; tries < 256; tries++) {
        l->x87_again = false;
        const bool ok = build_once(l, limit, block_limit);
        /* Capture the cause before a speculative build releases its graph. */
        if (!ok && l->graph->block_limit_hit) return block_limit_error(l);
        if (!l->x87_again) return ok;
        xdc_ir_graph_free(l->graph);
    }
    return false;
}
static bool metadata(x64_lifter *l)
{
    uint64_t bound = 0;
    for (size_t i = 0; i < l->input->parameter_count; i++) {
        const xdc_x64_parameter *p = l->input->parameters + i;
        if (!parameter_storage(l->gpr, p->reg, p->type) || !p->name || !*p->name || (bound & (UINT64_C(1) << p->reg))) return false;
        bound |= UINT64_C(1) << p->reg;
    }
    for (size_t i = 0; i < l->input->callee_count; i++) {
        const xdc_x64_callee *c = l->input->callees + i;
        bound = 0;
        if (!c->name || !*c->name || c->parameter_count > 31 || (c->parameter_count && !c->parameters) || !return_type(c->return_type) ||
            (c->clobbered_registers & ~UINT32_C(0xffef)) || (c->memory_effects & ~15u) || (c->does_not_return && c->return_type.bits) ||
            (!c->inline_code) != (!c->inline_size) || c->inline_size > 16u * 1024u * 1024u || (c->inline_size && c->address > UINT64_MAX - c->inline_size) ||
            (c->return_stack_offset && (c->return_stack_offset < 8 || c->return_stack_offset > 4096 || c->return_type.kind != XDC_IR_INTEGER || !c->return_type.bits ||
                                        c->return_type.bits > 64 || c->return_type.bits % 8)))
            return false;
        for (size_t j = 0; j < i; j++)
            if (l->input->callees[j].address == c->address || !strcmp(l->input->callees[j].name, c->name)) return false;
        for (size_t j = 0; j < c->parameter_count; j++) {
            const xdc_x64_parameter *p = c->parameters + j;
            /* Stack argument slot at SP + 8k: Microsoft integers (positions 5..);
             * SysV integers or x87 extended values. */
            if (p->reg >= (l->input->microsoft_abi ? 68u : 64u) && p->reg < (l->gpr == 32 ? 96u : 80u)) {
                bool x87 = !l->input->microsoft_abi && p->type.kind == XDC_IR_FLOAT && p->type.bits == 80;
                if (!x87 && ((p->type.kind == XDC_IR_FLOAT && l->gpr == 64) || !p->type.bits || p->type.bits > 64 || p->type.bits % 8)) return false;
                continue;
            }
            if (!parameter_storage(l->gpr, p->reg, p->type) || p->type.bits == 1 || (bound & (UINT64_C(1) << p->reg))) return false;
            bound |= UINT64_C(1) << p->reg;
        }
    }
    if (l->input->dest_override_count > l->input->code_size || (l->input->dest_override_count && !l->input->dest_overrides)) return false;
    for (size_t i = 0; i < l->input->dest_override_count; i++) {
        const xxdecompiler_source_dest_override *o = l->input->dest_overrides + i;
        if (o->kind != XXDECOMPILER_SOURCE_DEST_CALL_CALL && o->kind != XXDECOMPILER_SOURCE_DEST_CALLOTHER_CALL && o->kind != XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH) return false;
        if (o->kind != XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH && !callee_at(l, o->target)) return false;
    }
    /* Indirect site prototypes: scalar contracts at distinct decoded sites. */
    if (l->input->indirect_call_count > 64 || (l->input->indirect_call_count && !l->input->indirect_calls)) return false;
    for (size_t i = 0; i < l->input->indirect_call_count; i++) {
        const xdc_x64_callee *c = l->input->indirect_calls + i;
        bound = 0;
        if (c->parameter_count > 31 || (c->parameter_count && !c->parameters) || !return_type(c->return_type) || c->inline_size || c->return_stack_offset ||
            (c->clobbered_registers & ~UINT32_C(0xffef)) || (c->memory_effects & ~15u) || (c->does_not_return && c->return_type.bits))
            return false;
        for (size_t j = 0; j < i; j++)
            if (l->input->indirect_calls[j].address == c->address) return false;
        for (size_t j = 0; j < c->parameter_count; j++) {
            const xdc_x64_parameter *p = c->parameters + j;
            if (p->reg >= (l->input->microsoft_abi ? 68u : 64u) && p->reg < (l->gpr == 32 ? 96u : 80u)) {
                if ((p->type.kind == XDC_IR_FLOAT && l->gpr == 64) || !p->type.bits || p->type.bits > 64 || p->type.bits % 8) return false;
                continue;
            }
            if (!parameter_storage(l->gpr, p->reg, p->type) || p->type.bits == 1 || (bound & (UINT64_C(1) << p->reg))) return false;
            bound |= UINT64_C(1) << p->reg;
        }
    }
    return true;
}
/* Immutable image metadata cannot contradict an explicit reachable write.
 * This checks bytes without replacing any LOAD, including j-only mappings.
 * As for general readonly folding, unknown addresses do not invent an alias
 * or a disjointness proof; the supplied immutable contract remains explicit. */
static bool table_regions_writes(x64_lifter *l)
{
    if (!l->table_count && !l->control_count) return true;
    const xdc_ir_graph *g = l->graph;
    size_t work = 10000000;
    for (size_t i = 0; i < g->node_count; i++) {
        if (!work--) return error_at(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "immutable table write proof limit", l->input->address);
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_STORE || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        const xdc_ir_node *a = g->nodes + n->inputs[1];
        unsigned bits = g->nodes[n->inputs[2]].type.bits;
        if (!a->facts_reached || !xdc_pc_bits_constant(a->facts) || !bits || bits % 8) continue;
        for (unsigned j = 0; j < l->control_count; j++) {
            const uint32_t delta = l->control_words[j] - (uint32_t)a->facts.value;
            if (delta < bits / 8 || delta == UINT32_MAX)
                return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "write overlaps x87 control word", n->origin.address);
        }
        if (a->type.bits != 64 || bits > 64) continue;
        for (unsigned b = 0; b < bits / 8; b++) {
            uint64_t address = a->facts.value + b;
            for (size_t j = 0; j < l->table_count; j++) {
                if (!work--) return error_at(l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "immutable table write proof limit", n->origin.address);
                const xxdecompiler_pseudoc_readonly *r = l->table_regions + j;
                if (address >= r->address && address - r->address < r->size)
                    return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "write overlaps immutable table bytes", n->origin.address);
            }
        }
    }
    return true;
}
/* Table candidates only extend decoding. Every candidate is independently
 * re-proved on the final CFG; no incomplete-CFG constant survives closure. */
/* Evaluate a dispatch target whose table address is already fixed by the
 * partial closure graph. Follow only the single mapped entry until the
 * loop backedge supplies the other possible selector values. */
static bool closure_target(const x64_lifter *l, xdc_ir_id value, uint64_t *target)
{
    const xdc_ir_graph *g = l->graph;
    value = xdc_ir_resolve(g, value);
    if (value >= g->node_count) return false;
    const xdc_ir_node *n = g->nodes + value;
    if (n->facts_reached && xdc_pc_bits_constant(n->facts)) {
        *target = n->facts.value;
        return true;
    }
    const unsigned bits = n->type.bits;
    if (bits != 32 && bits != 64) return false;
    unsigned bytes = bits / 8;
    uint64_t base = 0;
    const bool subtract = bits == 32 && n->op == XDC_IR_SUB;
    bool sign_extend = false;
    if ((n->op == XDC_IR_ADD || subtract) && n->input_count == 2) {
        for (unsigned side = 0; side < (subtract ? 1u : 2u); side++) {
            const xdc_ir_node *c = g->nodes + xdc_ir_resolve(g, n->inputs[side]), *e = g->nodes + xdc_ir_resolve(g, n->inputs[side ^ 1]);
            if (!c->facts_reached || !xdc_pc_bits_constant(c->facts)) continue;
            if (bits == 32 && e->op == XDC_IR_LOAD) n = e;
            else if (bits == 64 && e->op == XDC_IR_SEXT && e->input_count == 1) {
                sign_extend = true;
                n = g->nodes + xdc_ir_resolve(g, e->inputs[0]);
            } else continue;
            base = c->facts.value;
            bytes = 4;
            break;
        }
    }
    if (n->op != XDC_IR_LOAD || n->type.bits != bytes * 8) return false;
    const xdc_ir_node *address = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
    if (!address->facts_reached || !xdc_pc_bits_constant(address->facts)) return false;
    uint64_t at = address->facts.value, raw = 0;
    if (address->type.bits != bits || at > xdc_pc_width_mask(bits) - (bytes - 1)) return false;
    for (unsigned b = 0; b < bytes; b++) {
        bool found = false;
        for (size_t r = 0; r < l->table_count && !found; r++)
            if (at + b >= l->table_regions[r].address && at + b - l->table_regions[r].address < l->table_regions[r].size) {
                raw |= (uint64_t)l->table_regions[r].data[(size_t)(at + b - l->table_regions[r].address)] << (8 * b);
                found = true;
            }
        if (!found) return false;
    }
    if (sign_extend && (raw & UINT64_C(0x80000000))) raw |= UINT64_C(0xffffffff00000000);
    *target = (subtract ? base - raw : base + raw) & xdc_pc_width_mask(bits);
    return true;
}
/* A jump through DS, [bx + table] or [di + table]: Zortech C's switch. */
static bool real_data_table(const x64_lifter *l, const cdisasm_opcode *p)
{
    return l->original->has_data_segment && l->input->c_division && (!p->segment_reg || p->segment_reg == CDISASM_X86_REG_DS) && p->base_reg != CDISASM_X86_REG_BP && (p->base_reg || p->index_reg);
}
/* Whether SP is below its value at entry on every path to here: there are
 * saved registers or locals over the return address, so a jump is no tail call. */
static bool sp_below_entry(const xdc_ir_graph *g, xdc_ir_id value, unsigned depth)
{
    int64_t delta = 0;
    for (unsigned step = 0; step < 64; step++) {
        value = xdc_ir_resolve(g, value);
        if (value >= g->node_count) return false;
        const xdc_ir_node *n = g->nodes + value;
        if (n->op == XDC_IR_STACK_ADDRESS) return delta + (int16_t)n->immediate < 0;
        if (n->op == XDC_IR_PHI) { /* A loop's is not followed. */
            if (delta || depth >= 4) return false;
            for (size_t i = 0; i < n->input_count; i++)
                if (!sp_below_entry(g, n->inputs[i], depth + 1)) return false;
            return n->input_count != 0;
        }
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || n->input_count != 2) return false;
        const xdc_ir_id right = xdc_ir_resolve(g, n->inputs[1]);
        if (right >= g->node_count || g->nodes[right].op != XDC_IR_CONSTANT) return false;
        const int16_t by = (int16_t)g->nodes[right].immediate;
        delta += n->op == XDC_IR_ADD ? by : -by;
        value = n->inputs[0];
    }
    return false;
}
/* Whether SP is surely not its value at entry on some path to here. */
static bool sp_off_entry(const xdc_ir_graph *g, xdc_ir_id value, uint32_t delta, unsigned depth, unsigned *work)
{
    while (*work && (*work)--) {
        value = xdc_ir_resolve(g, value);
        if (value >= g->node_count) return false;
        const xdc_ir_node *n = g->nodes + value;
        if (n->op == XDC_IR_STACK_ADDRESS) return delta + (uint32_t)n->immediate != 0;
        if (n->op == XDC_IR_PHI) {
            for (size_t i = 0; depth < 4 && i < n->input_count; i++)
                if (sp_off_entry(g, n->inputs[i], delta, depth + 1, work)) return true;
            return false;
        }
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || n->input_count != 2) return false;
        const xdc_ir_id right = xdc_ir_resolve(g, n->inputs[1]);
        if (right >= g->node_count || g->nodes[right].op != XDC_IR_CONSTANT) return false;
        delta += n->op == XDC_IR_ADD ? (uint32_t)g->nodes[right].immediate : 0u - (uint32_t)g->nodes[right].immediate;
        value = n->inputs[0];
    }
    return false;
}
static bool prove_tables(x64_lifter *l, bool require_same)
{
    xdc_ir_graph *g = l->graph;
    if (!table_regions_writes(l)) return false;
    /* In the final graph omit the very same impossible edges as in
     * the table proof. Keep discovery conservative until CFG closure. */
    if (require_same && l->gpr == 32 && l->jump_count && !l->machine) {
        if (!l->false_branches) l->false_branches = calloc(l->input->code_size, 1);
        for (size_t i = 0; l->false_branches && i < g->block_count; ++i) {
            const xdc_ir_block *b = g->blocks + i;
            const uint64_t offset = b->address - l->input->address;
            if (b->reachable && b->synthetic_parent == XDC_IR_NONE && offset < l->input->code_size && l->map[offset] != XDC_IR_NONE &&
                l->instructions[l->map[offset]].name_id == CDISASM_X86_NAME_JB && xdc_jumptable_false_branch(g, b))
                l->false_branches[offset] = 1;
        }
    }
    /* On every path the register has what the loader put into that slot. */
    for (size_t j = 0; l->import_values && j < l->input->dest_override_count; j++) {
        const xxdecompiler_source_dest_override *o = l->input->dest_overrides + j;
        if (l->import_values[j] != XDC_IR_NONE && xdc_import_called(g, l->import_values[j], l->input->import_slots, l->input->import_slot_count) != o->target)
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "a call through a register that not every path loads from the import's slot", o->address);
    }
    for (size_t j = 0; j < l->jump_count; j++) {
        x64_jump_site *site = l->jumps + j;
        xdc_jumptable_proof proof;
        if (site->sparse16) {
            uint64_t table = l->original->segment_base + site->proof.table_base;
            for (unsigned k = 0; k < site->proof.entries * 2; k++) {
                uint64_t pos = table + k - l->input->address;
                if (pos < l->input->code_size && l->covered[pos] != XDC_IR_NONE)
                    return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "decoded instruction overlaps switch data", site->address);
            }
            continue;
        }
        /* Real mode: the table is read through CS, so its elements are bytes
         * of the code segment at their offsets in it, as fixed as the code.
         * Or through DS, at a place the startup code fixes. C has no name for
         * a jump table, so nothing writes one; an array of function pointers
         * can be written, but a jump through it is a tail call, which leaves
         * SP as it was at entry. */
        xxdecompiler_pseudoc_readonly code_segment = {0, NULL, 0};
        const xdc_x64_input *o = l->original;
        const uint64_t segment = site->data ? o->data_segment : o->segment_base;
        if (site->data && !sp_below_entry(g, site->sp, 0)) return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "a jump through data may be a tail call", site->address);
        if (l->gpr == 16 && o->image_code && segment >= o->image_address && segment - o->image_address < o->image_size) {
            const size_t left = o->image_size - (size_t)(segment - o->image_address);
            code_segment.data = o->image_code + (segment - o->image_address);
            code_segment.size = left < 0x10000 ? left : 0x10000;
        }
        const xxdecompiler_pseudoc_readonly *regions = l->gpr == 16 ? &code_segment : l->table_regions;
        const size_t region_count = l->gpr == 16 ? (code_segment.size ? 1 : 0) : l->table_count;
        const size_t offset = (size_t)(site->address - l->input->address);
        const uint32_t dispatch = l->blocks[offset];
        bool proved = o->local_cases_end
                      ? xdc_jumptable_display_x86(g, dispatch, site->value, regions, region_count, l->input->signature_probe,
                                                   site->address + l->instructions[l->map[offset]].opcode_size, o->local_cases_end, &proof)
                      : (l->input->signature_probe ? xdc_jumptable_recover_probe : xdc_jumptable_recover)(g, dispatch, site->value, regions, region_count, 0, &proof);
        /* A table byte that the loader changes (a relocation) is not one. */
        for (uint64_t k = 0; proved && l->gpr == 16 && o->image_valid && k < (uint64_t)proof.entries * (proof.element_bits / 8); k++)
            if (o->image_valid[(size_t)(segment - o->image_address + proof.table_base + k)] != 1) {
                proved = false;
                proof.error = "jump-table element is relocated";
            }
        if (!proved && l->original->tail && l->input->import_slot_count) {
            const uint64_t target = xdc_import_called(g, site->value, l->input->import_slots, l->input->import_slot_count);
            if (target && callee_at(l, target)) l->original->tail[0] = site->address, l->original->tail[1] = target, l->original->tail[2] = 1;
            /* What the register holds may show only when a call before is known to keep it. */
            for (size_t k = 0; !target && l->probe && k < l->site_count; k++) {
                if (l->sites[k].value == XDC_IR_NONE || dest_override(l, l->sites[k].address)) continue;
                const uint64_t called = xdc_import_called(g, l->sites[k].value, l->input->import_slots, l->input->import_slot_count);
                if (!called || !callee_at(l, called)) continue;
                l->original->tail[0] = l->sites[k].address, l->original->tail[1] = called, l->original->tail[2] = 0;
                break;
            }
        }
        if (!proved) {
            /* During CFG closure a partial graph can fix the selector (for
             * example a loop index before its back edge is decoded). Follow
             * that single proven target; the complete graph must later prove
             * the whole table before any output is built. */
            uint64_t single;
            if (l->probe && !require_same && closure_target(l, site->value, &single)) {
                if (l->gpr == 16) single = l->original->segment_base + (single & 0xffff);
                memset(&proof, 0, sizeof(proof));
                proof.count = 1;
                proof.targets[0] = single;
                proof.selector = proof.load = site->value;
                proof.default_block = XDC_IR_NONE;
                proof.guard = XDC_IR_NONE;
                site->load_address = 0;
                site->default_address = proof.targets[0];
                site->proof = proof;
                site->resolved = true;
                site->closure_single = true;
                continue;
            }
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", proof.error ? proof.error : "jump-table proof", site->address);
        }
        /* Real mode: an entry is an offset in the code segment. */
        for (unsigned k = 0; l->gpr == 16 && k < proof.count; k++) proof.targets[k] = l->original->segment_base + (proof.targets[k] & 0xffff);
        if (require_same &&
            (!site->resolved || proof.assumed != site->proof.assumed || proof.count != site->proof.count || proof.first != site->proof.first || proof.table_base != site->proof.table_base || proof.target_base != site->proof.target_base ||
             proof.element_bits != site->proof.element_bits || proof.entries != site->proof.entries || memcmp(proof.targets, site->proof.targets, proof.count * sizeof(*proof.targets)) ||
             memcmp(proof.values, site->proof.values, proof.count * sizeof(*proof.values))))
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "jump table changed after complete-CFG proof", site->address);
        for (size_t k = 0; k < l->instruction_count; k++) {
            const cdisasm_instruction *d = l->instructions + k;
            const uint64_t table_start = proof.table_base + (l->gpr == 16 ? segment : 0);
            uint64_t table_end = table_start + (uint64_t)proof.entries * (proof.element_bits / 8);
            if (d->address < table_end && table_start < d->address + d->opcode_size)
                return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "decoded instruction overlaps jump-table data", d->address);
        }
        const xdc_ir_node *selector = g->nodes + proof.selector;
        site->selector_origin = selector->origin;
        site->selector_op = selector->op;
        site->selector_immediate = selector->immediate;
        site->selector_bits = selector->type.bits;
        site->selector_block = selector->block == XDC_IR_NONE ? UINT64_MAX : g->blocks[selector->block].address;
        site->load_address = g->nodes[proof.load].origin.address;
        site->default_address = proof.default_block == XDC_IR_NONE ? proof.targets[proof.count - 1] : g->blocks[proof.default_block].address;
        /* One architectural read must have one immutable interpretation. */
        for (size_t k = 0; k < j; k++)
            if (l->jumps[k].load_address == site->load_address &&
                (l->jumps[k].proof.count != proof.count || l->jumps[k].proof.table_base != proof.table_base || l->jumps[k].proof.element_bits != proof.element_bits))
                return error_at(l, XXDECOMPILER_UNSUPPORTED, "cfg-structuring", "ambiguous shared jump-table load", site->address);
        site->proof = proof;
        site->resolved = true;
        site->closure_single = false;
    }
    return true;
}
/* A repeated string operation is stated by repeating its one element, which
 * needs the count the machine will use. RCX must be a proved constant within
 * the element limit; anything else -- a count computed at run time, or one too
 * large to state as repetitions -- refuses rather than being approximated,
 * because the alternative is a loop and the block model gives one instruction
 * one physical address. */
static bool prove_strings(x64_lifter *l)
{
    const xdc_ir_graph *g = l->graph;
    for (size_t i = 0; i < l->string_count; i++) {
        x64_string_site *site = l->strings + i;
        xdc_pc_bitvector facts = g->nodes[site->count].facts;
        if (!xdc_pc_bits_constant(facts) || (facts.value > X64_STRING_ELEMENT_LIMIT && !site->structure_push))
        {
            if (xdc_pc_bits_constant(facts)) site->repeats = facts.value; /* The size of a structure copy that is stated as a loop (real_copy). */
            if ((l->gpr != 64 || (l->input->c_division && !l->machine)) && !l->spliced_count) continue; /* Stated as a loop. */
            return error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "a repeated string operation needs a proved constant count within the element limit",
                            site->address);
        }
        site->repeats = facts.value;
        site->proven = true;
    }
    return true;
}
/* Two expressions with one value: equal operations on equal values, a load
 * also with no store between the two (one memory state). */
static bool same_value(const xdc_ir_graph *g, xdc_ir_id a, xdc_ir_id b, unsigned depth)
{
    a = xdc_ir_resolve(g, a);
    b = xdc_ir_resolve(g, b);
    if (a == b) return a < g->node_count;
    if (a >= g->node_count || b >= g->node_count || !depth) return false;
    const xdc_ir_node *x = g->nodes + a, *y = g->nodes + b;
    if (x->op != y->op || x->type.bits != y->type.bits || x->type.kind != y->type.kind || x->immediate != y->immediate || x->input_count != y->input_count) return false;
    switch (x->op) {
        case XDC_IR_CONSTANT: return true;
        case XDC_IR_LOAD:
            if (x->input_count != 2 || xdc_ir_resolve(g, x->inputs[0]) != xdc_ir_resolve(g, y->inputs[0])) return false;
            return same_value(g, x->inputs[1], y->inputs[1], depth - 1);
        case XDC_IR_COPY:
        case XDC_IR_ADD:
        case XDC_IR_SUB:
        case XDC_IR_MUL:
        case XDC_IR_AND:
        case XDC_IR_OR:
        case XDC_IR_XOR:
        case XDC_IR_SHL:
        case XDC_IR_LSHR:
        case XDC_IR_ASHR:
        case XDC_IR_ZEXT:
        case XDC_IR_SEXT:
        case XDC_IR_TRUNC:
        case XDC_IR_EXTRACT:
        case XDC_IR_INSERT: break;
        default: return false;
    }
    for (size_t i = 0; i < x->input_count; i++)
        if (!same_value(g, x->inputs[i], y->inputs[i], depth - 1)) return false;
    return x->input_count != 0;
}
/* The value and the bit of it that one bit of a value is a copy of. */
static void bit_home(const xdc_ir_graph *g, xdc_ir_id *id, unsigned *bit)
{
    for (unsigned depth = 0; depth < 32; depth++) {
        *id = xdc_ir_resolve(g, *id);
        if (*id >= g->node_count) return;
        const xdc_ir_node *n = g->nodes + *id;
        if (!n->input_count) return;
        const xdc_ir_node *x = g->nodes + xdc_ir_resolve(g, n->inputs[0]);
        if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC || (n->op == XDC_IR_ZEXT && *bit < x->type.bits)) *id = n->inputs[0];
        else if (n->op == XDC_IR_EXTRACT) *id = n->inputs[0], *bit += (unsigned)n->immediate;
        else if (n->op == XDC_IR_SEXT) {
            *id = n->inputs[0];
            if (*bit >= x->type.bits) *bit = x->type.bits - 1;
        } else if (n->op == XDC_IR_INSERT && n->input_count == 2) {
            const unsigned at = (unsigned)n->immediate, width = g->nodes[xdc_ir_resolve(g, n->inputs[1])].type.bits;
            if (*bit >= at && *bit - at < width) *id = n->inputs[1], *bit -= at;
            else *id = n->inputs[0];
        } else if ((n->op == XDC_IR_ASHR || n->op == XDC_IR_LSHR) && n->input_count == 2) {
            const xdc_ir_node *c = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
            if (c->op != XDC_IR_CONSTANT || c->immediate >= n->type.bits) return;
            const unsigned from = *bit + (unsigned)c->immediate;
            if (from >= n->type.bits && n->op == XDC_IR_LSHR) return;
            *id = n->inputs[0];
            *bit = from >= n->type.bits ? n->type.bits - 1 : from;
        } else return;
    }
}
/* Every bit of `high` is a copy of the top bit of `low`. */
static bool sign_extends(const xdc_ir_graph *g, xdc_ir_id low, xdc_ir_id high, unsigned width)
{
    unsigned top = width - 1;
    bit_home(g, &low, &top);
    for (unsigned i = 0; i < width; i++) {
        xdc_ir_id from = high;
        unsigned bit = i;
        bit_home(g, &from, &bit);
        if (bit != top || !same_value(g, from, low, 16)) return false;
    }
    return true;
}
static bool prove_divides(x64_lifter *l)
{
    xdc_ir_graph *g = l->graph;
    xdc_ast ast = {0};
    if (!l->divide_count) return true;
    if (!xdc_ast_init(&ast, g, 100000)) return false;
    ast.preserve_scalar_phis = true;
    bool ok = true;
    for (size_t i = 0; ok && i < l->divide_count; i++) {
        const x64_divide_site *site = l->divides + i;
        const xdc_ir_node *q = g->nodes + site->quotient;
        if (q->block != XDC_IR_NONE && !g->blocks[q->block].reachable) continue;
        if (q->op == XDC_IR_UDIV) {
            xdc_pc_bitvector high_bits = g->nodes[site->high].facts;
            if (!xdc_pc_bits_constant(high_bits) || high_bits.value)
                ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "DIV requires a dividend whose high half is proved zero", site->address);
            continue;
        }
        xdc_ast_id low = xdc_ast_value(&ast, site->low), high = xdc_ast_value(&ast, site->high);
        bool sign = false;
        if (low < ast.count && high < ast.count) {
            const xdc_ast_expression *h = ast.expressions + high;
            unsigned w = site->bits ? site->bits : 32;
            uint64_t top = UINT64_C(1) << (w - 1), mask = xdc_pc_width_mask(w);
            sign = h->op == XDC_IR_ASHR && h->inputs[0] == low && ast.expressions[h->inputs[1]].op == XDC_IR_CONSTANT && ast.expressions[h->inputs[1]].immediate == w - 1;
            if (!sign && h->op == XDC_IR_CONSTANT) {
                const xdc_pc_bitvector f = g->nodes[site->low].facts;
                sign = (f.known & top) && h->immediate == ((f.value & top) ? mask : 0);
            }
        }
        if (!sign) sign = sign_extends(g, site->low, site->high, site->bits ? site->bits : 32);
        xdc_pc_bitvector divisor = g->nodes[site->divisor].facts;
        if (sign && q->immediate) continue;
        if (!sign || !xdc_pc_bits_constant(divisor) || !divisor.value || q->facts.defined != xdc_pc_width_mask(site->bits ? site->bits : 32))
            ok = error_at(l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "IDIV requires exact sign extension and a proved nonfaulting divisor", site->address);
    }
    if (ast.error) ok = false;
    xdc_ast_free(&ast);
    return ok;
}
/* Build one disjoint byte-consistent view for table recovery only. Each
 * original array is validated even if no table uses it. The normal readonly
 * array remains unchanged for scalar and vector folding elsewhere. */
static int region_order(const void *left, const void *right)
{
    const xxdecompiler_pseudoc_readonly *a = left, *b = right;
    return a->address < b->address ? -1 : a->address > b->address ? 1 : 0;
}
static bool table_regions_init(x64_lifter *l, const char **error)
{
    const xdc_x64_input *input = l->input;
    if (input->table_count > 64 || !xdc_readonly_validate(input->readonly_regions, input->readonly_count, 64, error) ||
        !xdc_readonly_validate(input->table_regions, input->table_count, 64, error))
        return false;
    size_t count = input->readonly_count + input->table_count, total = 0;
    if (!count) return true;
    xxdecompiler_pseudoc_readonly *sorted = malloc(count * sizeof(*sorted));
    l->table_regions = calloc(count, sizeof(*l->table_regions));
    if (!sorted || !l->table_regions) {
        free(sorted);
        *error = "immutable table union allocation failed";
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        sorted[i] = i < input->readonly_count ? input->readonly_regions[i] : input->table_regions[i - input->readonly_count];
        total += sorted[i].size;
    }
    qsort(sorted, count, sizeof(*sorted), region_order);
    l->table_data = malloc(total);
    if (!l->table_data) {
        free(sorted);
        *error = "immutable table byte allocation failed";
        return false;
    }
    size_t used = 0;
    bool ok = true;
    for (size_t i = 0; i < count; i++) {
        const xxdecompiler_pseudoc_readonly *region = sorted + i;
        xxdecompiler_pseudoc_readonly *last = l->table_count ? l->table_regions + l->table_count - 1 : NULL;
        uint64_t offset = last ? region->address - last->address : 0;
        if (last && offset <= last->size) {
            size_t overlap = last->size - (size_t)offset;
            if (overlap > region->size) overlap = region->size;
            if (overlap && memcmp(last->data + (size_t)offset, region->data, overlap)) {
                *error = "conflicting immutable table bytes";
                ok = false;
                break;
            }
            if (region->size > overlap) {
                memcpy(l->table_data + used, region->data + overlap, region->size - overlap);
                used += region->size - overlap;
                last->size += region->size - overlap;
            }
        } else {
            l->table_regions[l->table_count++] = (xxdecompiler_pseudoc_readonly){region->address, l->table_data + used, region->size};
            memcpy(l->table_data + used, region->data, region->size);
            used += region->size;
        }
    }
    free(sorted);
    return ok && xdc_readonly_validate(l->table_regions, l->table_count, 64, error);
}
static uint64_t table_regions_used(const x64_lifter *l)
{
    uint64_t used = 0;
    for (size_t i = 0; i < l->input->table_count; i++) {
        const xxdecompiler_pseudoc_readonly *r = l->input->table_regions + i;
        for (size_t j = 0; j < l->jump_count; j++) {
            const x64_jump_site *site = l->jumps + j;
            const xdc_jumptable_proof *proof = &site->proof;
            uint64_t bytes = (uint64_t)proof->entries * (proof->element_bits / 8);
            if (site->resolved && bytes && (r->address <= proof->table_base ? proof->table_base - r->address < r->size : r->address - proof->table_base < bytes))
                used |= UINT64_C(1) << i;
        }
    }
    return used;
}
/* Every override states something of an instruction this body has. */
static bool overrides_met(x64_lifter *l)
{
    const xdc_x64_input *input = l->input;
    for (size_t i = 0; i < input->call_return_count; i++) {
        const uint64_t at = input->call_returns[i];
        if (i < 64 && (input->optional_returns >> i & 1)) continue;
        if (at < input->address || at - input->address >= input->code_size || l->map[at - input->address] == XDC_IR_NONE)
            return error_at(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "unresolved flow override", at);
    }
    for (size_t i = 0; i < input->dest_override_count; i++) {
        const uint64_t at = input->dest_overrides[i].address;
        if (at < input->address || at - input->address >= input->code_size || l->map[at - input->address] == XDC_IR_NONE)
            return error_at(l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "unresolved destination override", at);
    }
    return true;
}
bool xdc_x64_lift(const xdc_x64_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xxdecompiler_result *diagnostic)
{
    if (input && input->table_used_mask) *input->table_used_mask = 0;
    if (diagnostic) memset(diagnostic, 0, sizeof(*diagnostic));
    if (!g) return false;
    memset(g, 0, sizeof(*g));
    if (!input || !input->code || !input->code_size || input->code_size > 16u * 1024u * 1024u || input->address > UINT64_MAX - input->code_size ||
        input->parameter_count > 31 || (input->parameter_count && !input->parameters) || input->callee_count > 64 || (input->callee_count && !input->callees) ||
        (!return_type(input->return_type) && !((input->x86_32 || (!input->x86_16 && !input->microsoft_abi)) && !input->xmm_result && input->return_type.kind == XDC_IR_FLOAT &&
                                               input->return_type.bits == 80 && !input->return_type.pointee_bits))) {
        xdc_fail(diagnostic, XXDECOMPILER_INVALID_ARGUMENT, 0, "x64: invalid function input");
        return false;
    }
    if (input->inlined_callees) *input->inlined_callees = 0;
    if (input->refused_inline_count) *input->refused_inline_count = 0;
    x64_lifter l = {0};
    l.input = input;
    l.original = input;
    l.graph = g;
    l.diagnostic = diagnostic;
    l.gpr = input->x86_16 ? 16 : input->x86_32 ? 32 : 64;
    memset(l.half, 0xff, sizeof(l.half));
    for (unsigned k = 0; k < 3; k++) l.x87_cc[k] = XDC_IR_NONE;
    if (input->x86_32 && (input->microsoft_abi || input->address > UINT32_MAX || input->code_size - 1 > UINT32_MAX - input->address)) {
        xdc_fail(diagnostic, XXDECOMPILER_INVALID_ARGUMENT, 0, "x64: invalid x86-32 function input");
        return false;
    }
    size_t limit = options && options->max_instructions ? options->max_instructions : 100000, block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    const char *problem = NULL;
    if (limit > 1000000 || block_limit > 65536 || !metadata(&l) || !table_regions_init(&l, &problem)) {
        free(l.table_regions);
        free(l.table_data);
        return error_at(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", problem ? problem : "invalid scalar binding or limits", input->address);
    }
    /* Inline bodies: EZ (straight line to one RET) clone at each site; others
     * splice once into one image spanning the caller and those bodies. */
    xdc_x64_input merged;
    uint8_t *merged_code = NULL, *merged_valid = NULL;
    bool splice = false;
    for (size_t i = 0; i < input->callee_count; i++) {
        const xdc_x64_callee *c = input->callees + i;
        if (!c->inline_size) continue;
        cdisasm_x86_decode_flags flags;
        cdisasm_instruction body = {0};
        bool ez = false;
        if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, l.gpr, &flags) != CDISASM_STATUS_OK) break;
        for (size_t off = 0, steps = 0; off < c->inline_size && steps < 64; steps++) {
            size_t available = c->inline_size - off;
            if (available > 15) available = 15;
            if (c->inline_valid)
                for (size_t k = 0; k < available; k++)
                    if (!c->inline_valid[off + k]) {
                        available = k;
                        break;
                    }
            uint32_t length = available ? lifter_decode(&l, c->inline_code + off, available, c->address + off, &flags, &body) : 0;
            if (!length || body.last_error_id || length > available) break;
            if (body.name_id == CDISASM_X86_NAME_RET) {
                ez = !body.operand_count;
                break;
            }
            if (body.opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN | CDISASM_GROUP_INTERRUPT)) break;
            off += length;
        }
        l.inline_kind[i] = ez ? 1 : 2;
        if (!ez && c->address != input->address) splice = true;
    }
    if (splice) {
        uint64_t low = input->address, high = input->address + input->code_size;
        for (size_t i = 0; i < input->callee_count; i++)
            if (l.inline_kind[i] == 2 && input->callees[i].address != input->address) {
                const xdc_x64_callee *c = input->callees + i;
                if (c->address < low) low = c->address;
                if (c->address + c->inline_size > high) high = c->address + c->inline_size;
            }
        if (high - low > 16u * 1024u * 1024u) return error_at(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "inlined image size", input->address);
        merged_code = calloc((size_t)(high - low), 1);
        merged_valid = calloc((size_t)(high - low), 1);
        l.owner = calloc((size_t)(high - low), 1);
        if (!merged_code || !merged_valid || !l.owner) {
            free(merged_code);
            free(merged_valid);
            free(l.owner);
            free(l.table_regions);
            free(l.table_data);
            return error_at(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "inlined image", input->address);
        }
        for (size_t k = 0; k < input->code_size; k++) {
            merged_code[input->address - low + k] = input->code[k];
            merged_valid[input->address - low + k] = !input->code_valid || input->code_valid[k];
        }
        for (size_t i = 0; i < input->callee_count; i++)
            if (l.inline_kind[i] == 2 && input->callees[i].address != input->address) {
                const xdc_x64_callee *c = input->callees + i;
                for (size_t k = 0; k < c->inline_size; k++) {
                    size_t at = (size_t)(c->address - low) + k;
                    bool valid = !c->inline_valid || c->inline_valid[k];
                    if (!valid) continue;
                    if (merged_valid[at] && merged_code[at] != c->inline_code[k]) {
                        free(merged_code);
                        free(merged_valid);
                        free(l.owner);
                        free(l.table_regions);
                        free(l.table_data);
                        return error_at(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "inline body bytes contradict the image", c->address + k);
                    }
                    merged_code[at] = c->inline_code[k];
                    merged_valid[at] = 1;
                }
            }
        merged = *input;
        merged.code = merged_code;
        merged.code_valid = merged_valid;
        merged.code_size = (size_t)(high - low);
        merged.address = low;
        l.input = &merged;
        l.entry = (size_t)(input->address - low);
        input = &merged;
    }
    if (!splice && input->image_code) {
        const int shared = widen_shared_ends(&l, &merged, &merged_code, &merged_valid);
        if (shared < 0) {
            free(l.table_regions);
            free(l.table_data);
            return error_at(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "shared code image", input->address);
        }
        if (shared) input = l.input = &merged;
    }
    l.map = malloc(input->code_size * sizeof(*l.map));
    l.blocks = malloc(input->code_size * sizeof(*l.blocks));
    l.covered = malloc(input->code_size * sizeof(*l.covered));
    l.sites = calloc(limit, sizeof(*l.sites));
    l.jumps = calloc(64, sizeof(*l.jumps));
    l.divides = calloc(limit, sizeof(*l.divides));
    l.strings = calloc(limit, sizeof(*l.strings));
    bool ok = l.map && l.blocks && l.covered && l.sites && l.jumps && l.divides && l.strings;
    if (input->dest_override_count) {
        l.destinations = calloc(input->code_size, sizeof(*l.destinations));
        if (input->import_slot_count) l.import_values = malloc(input->dest_override_count * sizeof(*l.import_values));
        ok = ok && l.destinations && (!input->import_slot_count || l.import_values);
    }
    if (!ok) error_at(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "instruction maps", input->address);
    for (size_t i = 0; ok && i < input->dest_override_count; i++) {
        const uint64_t at = input->dest_overrides[i].address, offset = at - input->address;
        if (offset >= input->code_size || l.destinations[offset])
            ok = error_at(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid or duplicate destination override", at);
        else l.destinations[offset] = (uint32_t)i + 1;
        if (l.import_values) l.import_values[i] = XDC_IR_NONE;
    }
    if (ok)
        for (size_t i = 0; i < input->code_size; i++) l.map[i] = l.blocks[i] = l.covered[i] = XDC_IR_NONE;
    if (ok) ok = decode(&l, limit);
    /* Behind a jump table they are met only when it is proven. */
    if (ok && !l.jump_count) ok = overrides_met(&l);
    bool imports = false;
    uint64_t off_entry = 0; /* A return where SP is not what it was at entry. */
    for (size_t i = 0; ok && i < input->dest_override_count && input->import_slot_count; i++) {
        const size_t place = (size_t)(input->dest_overrides[i].address - input->address);
        if (place >= input->code_size || l.map[place] == XDC_IR_NONE) continue; /* Behind a table. */
        const cdisasm_instruction *d = l.instructions + l.map[place];
        imports = imports || (d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_REGISTER);
    }
    if (ok && (l.jump_count || l.site_count || imports)) {
        l.probe = true;
        bool closed = false;
        for (unsigned round = 0; ok && !closed && round < 65; round++) {
            ok = build(&l, limit, block_limit) && xdc_ir_finalize(g) && xdc_ir_analyze(g, 0) && prove_tables(&l, false);
            size_t before = l.instruction_count;
            if (ok) ok = decode(&l, limit);
            closed = ok && l.instruction_count == before;
            if (!closed) xdc_ir_graph_free(g);
        }
        if (ok && !closed) ok = error_at(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "jump-table closure limit", input->address);
        if (ok && l.jump_count) ok = overrides_met(&l);
        /* A body returns with SP as it was at entry. Where it is not, an
         * indirect call's callee removed words that its prototype does not
         * have (PUSH ECX, no room but a __stdcall argument). */
        for (size_t i = 0; ok && !off_entry && l.site_count && i < l.return_count; i++) {
            unsigned work = 4096;
            if (sp_off_entry(g, l.returns[i].value, 0, 0, &work)) off_entry = l.returns[i].address;
        }
        /* Indirect calls use conservative clobbers throughout table closure. */
        /* Real mode names no immutable region. */
        if (ok && l.site_count && l.gpr != 16) ok = xdc_readonly_apply(g, input->readonly_regions, input->readonly_count, l.gpr, 0, &problem);
        xdc_memory memory = {0};
        if (ok && l.site_count) ok = xdc_memory_init(&memory, g, NULL, 0, 0);
        for (size_t i = 0; ok && i < l.site_count; i++) {
            x64_site *site = l.sites + i;
            xdc_pc_bitvector facts;
            ok = xdc_memory_value_facts(&memory, site->value, &facts);
            if (ok && xdc_pc_bits_constant(facts) && callee_at(&l, facts.value)) {
                site->target = facts.value;
                site->resolved = true;
            } else if (ok && !indirect_contract(&l, site->address) && !input->opaque_indirect)
                ok = error_at(&l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "indirect target is not a proven bound constant", site->address);
        }
        if (!ok && diagnostic && diagnostic->status == XXDECOMPILER_OK)
            error_at(&l, XXDECOMPILER_UNSUPPORTED, "dataflow",
                     problem        ? problem
                     : memory.error ? memory.error
                     : g->error     ? g->error
                                    : "indirect target proof",
                     input->address);
        xdc_memory_free(&memory);
        xdc_ir_graph_free(g);
        l.probe = false;
        l.instruction = NULL;
        l.sequence = 0;
    }
    if (ok && off_entry) {
        /* Not where a pointer turns out to be an import's: the function is
         * read again with its prototype. A register that holds it across
         * another call shows it only in the graph that is not a probe. */
        bool again = false;
        for (size_t i = 0; i < l.site_count; i++) l.sites[i].value = XDC_IR_NONE;
        ok = build(&l, limit, block_limit) && xdc_ir_finalize(g) && xdc_ir_analyze(g, 0);
        for (size_t i = 0; ok && !again && i < l.site_count; i++) {
            const uint64_t called = l.sites[i].value == XDC_IR_NONE ? 0 : xdc_import_called(g, l.sites[i].value, input->import_slots, input->import_slot_count);
            for (size_t k = 0; called && k < input->callee_count; k++) again = again || input->callees[k].address == called;
        }
        if (ok && !again) ok = error_at(&l, XXDECOMPILER_UNSUPPORTED, "unknown-callee", "an indirect call whose callee removes arguments that are not known", off_entry);
        xdc_ir_graph_free(g);
        l.instruction = NULL;
    }
    if (ok) ok = build(&l, limit, block_limit);
    if (ok && (l.jump_count || l.divide_count || l.string_count || l.scan_count || l.control_count)) {
        ok = xdc_ir_finalize(g) && xdc_ir_analyze(g, 0) && prove_tables(&l, true) && prove_divides(&l) && prove_strings(&l);
        if (ok) prove_scans(&l);
        xdc_ir_graph_free(g);
        l.instruction = NULL;
        l.lower_tables = true;
        l.lower_strings = true;
        if (ok) ok = build(&l, limit, block_limit);
    }
    if (!ok && diagnostic && diagnostic->status == XXDECOMPILER_OK)
        error_at(&l, XXDECOMPILER_UNSUPPORTED, "dataflow", g->error ? g->error : "graph proof or construction", input->address);
    if (ok && input->table_used_mask) *input->table_used_mask = table_regions_used(&l);
    if (ok && l.original->inlined_callees) *l.original->inlined_callees = l.inlined;
    if (ok && l.original->refused_inline_sites && l.original->refused_inline_count) {
        for (size_t i = 0; i < l.refused_count; i++) l.original->refused_inline_sites[i] = l.refused[i];
        *l.original->refused_inline_count = l.refused_count;
    }
    if (ok && l.jump_count && l.original->jump_edges) {
        size_t room = 0, used = 0;
        for (size_t j = 0; j < l.jump_count; j++) room += l.jumps[j].proof.count;
        xdc_x86_jump_edge *edges = malloc((room ? room : 1) * sizeof(*edges));
        if (!edges) ok = error_at(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "jump edges", input->address);
        for (size_t j = 0; edges && j < l.jump_count; j++) {
            const x64_jump_site *site = l.jumps + j;
            if (!site->resolved) continue;
            for (unsigned k = 0; k < site->proof.count; k++) edges[used++] = (xdc_x86_jump_edge){site->sparse16 ? site->dispatch16 : site->address, site->proof.targets[k]};
        }
        *l.original->jump_edges = edges;
        *l.original->jump_edge_count = used;
    }
    if (ok && input->node_storage) {
        *input->node_storage = l.storage;
        if (input->node_storage_count) *input->node_storage_count = l.storage_capacity;
        l.storage = NULL;
    }
    free(l.storage);
    free(merged_code);
    free(merged_valid);
    free(l.owner);
    free(l.x87_carry);
    free(l.x87_waiting);
    free(l.x87_need);
    free(l.x87_depths);
    free(l.sp_places);
    free(l.x87_preds);
    free(l.table_regions);
    free(l.table_data);
    free(l.map);
    free(l.blocks);
    free(l.covered);
    free(l.false_branches);
    free(l.instructions);
    free(l.sites);
    free(l.destinations);
    free(l.import_values);
    free(l.jumps);
    free(l.divides);
    free(l.strings);
    return ok;
}
bool xdc_x64_returns_validate(const xdc_ir_graph *g, const xdc_stack_proof *stack, xxdecompiler_result *diagnostic)
{
    return xdc_x64_returns_validate_abi(g, stack, UINT64_C(0xf028), diagnostic);
}
bool xdc_x64_returns_validate_abi(const xdc_ir_graph *g, const xdc_stack_proof *stack, uint64_t preserved, xxdecompiler_result *diagnostic)
{
    const char *problem = NULL;
    uint64_t address = 0;
    xdc_ir_id failed = XDC_IR_NONE;
    uint32_t block = XDC_IR_NONE;
    bool ok = g && g->finalized && !g->error && stack && !stack->error && stack->graph == g && (stack->address_bits == 64 || stack->address_bits == 32 || (stack->address_bits == 16 && g->address16));
    if (!ok) problem = "invalid x64 return-frame proof";
    xdc_memory memory = {0};
    if (ok && !xdc_memory_init_with_frames(&memory, g, NULL, 0, stack->has_frame ? &stack->frame : NULL, stack->has_frame ? 1 : 0, 0)) {
        ok = false;
        problem = memory.error;
    }
    /* Under the explicit C object model an escaped frame address designates
     * frame objects only; no C object extends over the return continuation.
     * Stores within this function still need stack-access proofs below. */
    if (ok && memory.stack_escaped && !g->external_objects) {
        ok = false;
        problem = "escaped frame may expose the return continuation";
    }
    for (size_t i = 0; ok && i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        xdc_memory_address dest;
        /* Constant addresses designate static storage, never the run-time
         * stack holding the return continuation; computed addresses may. */
        bool stack_value = true;
        /* An indexed access is bounded by its frame object (C object model). */
        bool indexed = stack->accesses && stack->accesses[i].indexed && stack->accesses[i].object_size;
        xdc_memory_address anchor;
        if (!indexed && n->op == XDC_IR_STORE && g->external_objects && n->block != XDC_IR_NONE && g->blocks[n->block].reachable &&
            !xdc_stack_get_access(stack, (xdc_ir_id)i))
            indexed = xdc_memory_frame_anchor(&memory, n->inputs[1], &anchor);
        if (n->op == XDC_IR_STORE && n->block != XDC_IR_NONE && g->blocks[n->block].reachable && !xdc_stack_get_access(stack, (xdc_ir_id)i) && !indexed && !(g->external_objects && xdc_ir_window_pointer(g, n->inputs[1])) &&
            !(xdc_memory_resolve_address(&memory, n->inputs[1], &dest) && dest.kind == XDC_MEMORY_ABSOLUTE) &&
            !(g->external_objects && dest.kind != XDC_MEMORY_STACK_RELATIVE && xdc_memory_may_be_stack(&memory, n->inputs[1], &stack_value) && !stack_value) &&
            !(dest.kind != XDC_MEMORY_STACK_RELATIVE && xdc_memory_foreign_pointer(&memory, n->inputs[1]))) {
            ok = false;
            problem = "write is not proven disjoint from the return continuation";
            address = n->origin.address;
        }
    }
    if (ok)
        ok = xdc_registers_preserved_validate_with_frames(g, preserved, stack->has_frame ? &stack->frame : NULL, stack->has_frame ? 1 : 0, NULL, 0, &failed, &block,
                                                          &problem);
    if (!ok && g && failed < g->node_count) address = g->nodes[failed].origin.address;
    xdc_memory_free(&memory);
    if (!ok) {
        const char *cpu = stack && stack->address_bits != 64 ? "x86" : "x64";
        xdc_fail(diagnostic, XXDECOMPILER_UNSUPPORTED, 0, "%s: %s", cpu, problem ? problem : "return continuation proof");
        if (diagnostic) {
            snprintf(diagnostic->detail.phase, sizeof(diagnostic->detail.phase), "%s-return-proof", cpu);
            snprintf(diagnostic->detail.category, sizeof(diagnostic->detail.category), "unsupported-semantics");
            snprintf(diagnostic->detail.missing_contract, sizeof(diagnostic->detail.missing_contract), "%s", problem ? problem : "return continuation proof");
            if (address) {
                diagnostic->detail.has_instruction = true;
                diagnostic->detail.instruction_address = address;
            }
        }
    }
    return ok;
}

void xdc_x64_machine_program_free(xdc_x64_machine_program *program)
{
    if (program) {
        free(program->steps);
        memset(program, 0, sizeof(*program));
    }
}
static void machine_state(const xdc_ir_id *values, xdc_x64_machine_state *state)
{
    for (unsigned i = 0; i < 16; i++) {
        state->gpr[i] = values[i];
        state->xmm_low[i] = values[XDC_X64_XMM0 + i];
        state->xmm_high[i] = values[XDC_X64_MACHINE_XMM_HIGH0 + i];
    }
    state->rflags = values[XDC_X64_MACHINE_RFLAGS];
    state->memory = values[XDC_X64_MEMORY];
    state->fp_state = values[XDC_X64_FP_STATE];
}
/* Reject ignored/duplicate legacy prefixes as well as unsupported effective
 * forms. This keeps the first runner contract independent of prefix priority
 * and feature mechanisms outside the ordinary legacy scalar subset. */
static bool machine_prefixes(const x64_lifter *l, unsigned mandatory, bool word_optional)
{
    const cdisasm_instruction *d = l->instruction;
    const uint8_t *bytes = l->input->code + (size_t)(d->address - l->input->address);
    unsigned legacy = 0, rex = 0, at = 0;
    while (at < d->opcode_size) {
        unsigned b = bytes[at];
        if (b == 0x66 || b == 0xf2 || b == 0xf3) {
            if (legacy || rex) return false;
            legacy = b;
            at++;
        } else if (b >= 0x40 && b <= 0x4f) {
            if (rex) return false;
            rex = b;
            at++;
        } else break;
    }
    if (mandatory ? legacy != mandatory : legacy && !(word_optional && legacy == 0x66)) return false;
    uint32_t allowed = CDISASM_PREFIX_REX | CDISASM_PREFIX_REX_W;
    if (legacy == 0x66) allowed |= CDISASM_PREFIX_OPERAND_SIZE;
    if (legacy == 0xf2) allowed |= CDISASM_PREFIX_REPNE;
    if (legacy == 0xf3) allowed |= CDISASM_PREFIX_REP;
    return !(d->opcode_flags & ~allowed);
}
static bool machine_scope(const x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVABS: return d->operand_count == 2 && machine_prefixes(l, 0, p[0].size == 2);
        case CDISASM_X86_NAME_PUSH:
        case CDISASM_X86_NAME_POP: {
            unsigned bits, shift;
            return d->operand_count == 1 && p[0].type == CDISASM_OPERAND_REGISTER && storage(l, p[0].reg, &bits, &shift) >= 0 && bits == 64 &&
                   machine_prefixes(l, 0, false);
        }
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_DIVSS: return machine_prefixes(l, 0xf3, false);
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_DIVSD: return machine_prefixes(l, 0xf2, false);
        case CDISASM_X86_NAME_PXOR: return machine_prefixes(l, 0x66, false);
        case CDISASM_X86_NAME_NOP: return !d->opcode_flags;
        case CDISASM_X86_NAME_RET: return !d->operand_count && d->opcode_size == 1 && !d->opcode_flags && l->input->code[d->address - l->input->address] == 0xc3;
        default: return false;
    }
}
bool xdc_x64_machine_lift(const xdc_x64_machine_input *input, const xxdecompiler_options *options, xdc_ir_graph *g, xdc_x64_machine_program *program,
                          xxdecompiler_result *diagnostic)
{
    if (diagnostic) memset(diagnostic, 0, sizeof(*diagnostic));
    if (g) memset(g, 0, sizeof(*g));
    if (program) memset(program, 0, sizeof(*program));
    if (!g || !program || !input || !input->code || !input->code_size || input->code_size > 16u * 1024u * 1024u || input->address > UINT64_MAX - input->code_size) {
        xdc_fail(diagnostic, XXDECOMPILER_INVALID_ARGUMENT, 0, "x64 machine: invalid input");
        return false;
    }
    size_t limit = options && options->max_instructions ? options->max_instructions : 100000;
    size_t block_limit = options && options->max_blocks ? options->max_blocks : 4096;
    xdc_x64_input scalar_input = {0};
    scalar_input.code = input->code;
    scalar_input.code_valid = input->code_valid;
    scalar_input.code_size = input->code_size;
    scalar_input.address = input->address;
    x64_lifter l = {0};
    l.input = &scalar_input;
    l.original = &scalar_input;
    l.graph = g;
    l.diagnostic = diagnostic;
    l.machine = true;
    l.gpr = 64;
    for (unsigned k = 0; k < 3; k++) l.x87_cc[k] = XDC_IR_NONE;
    if (limit > 1000000 || block_limit > 65536) return error_at(&l, XXDECOMPILER_INVALID_ARGUMENT, "metadata", "invalid runner limits", input->address);
    size_t capacity = input->code_size;
    if (capacity > limit) capacity = limit;
    if (capacity > block_limit) capacity = block_limit;
    l.instructions = calloc(capacity, sizeof(*l.instructions));
    program->steps = calloc(capacity, sizeof(*program->steps));
    cdisasm_x86_decode_flags decode_flags;
    bool ok = l.instructions && program->steps && cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, 64, &decode_flags) == CDISASM_STATUS_OK;
    if (!ok) error_at(&l, XXDECOMPILER_OUT_OF_MEMORY, "resource-limit", "runner instruction allocation", input->address);
    bool returned = false;
    size_t off = 0;
    while (ok && !returned) {
        if (off >= input->code_size) {
            ok = error_at(&l, XXDECOMPILER_INVALID_IMAGE, "decode", "runner has no complete RET", input->address + off);
            break;
        }
        if (l.instruction_count >= capacity) {
            ok = error_at(&l, XXDECOMPILER_LIMIT_REACHED, "resource-limit", "runner instruction/block limit", input->address + off);
            break;
        }
        size_t available = input->code_size - off;
        if (available > 15) available = 15;
        if (input->code_valid)
            for (size_t i = 0; i < available; i++)
                if (!input->code_valid[off + i]) {
                    available = i;
                    break;
                }
        cdisasm_instruction *d = l.instructions + l.instruction_count;
        l.instruction = NULL;
        uint32_t length = available ? xdc_x86_decode64(input->code + off, available, input->address + off, &decode_flags, d) : 0;
        if (!length || d->last_error_id || length != d->opcode_size || length > available) {
            ok = error_at(&l, XXDECOMPILER_INVALID_IMAGE, "decode", "invalid or unmapped runner instruction", input->address + off);
            break;
        }
        l.instruction = d;
        if (!machine_scope(&l)) {
            ok = error_at(&l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", "instruction outside machine runner scope", d->address);
            break;
        }
        returned = d->name_id == CDISASM_X86_NAME_RET;
        l.instruction_count++;
        off += length;
    }
    if (ok) {
        unsigned widths[XDC_X64_MACHINE_VARIABLES];
        for (unsigned i = 0; i < XDC_X64_MACHINE_VARIABLES; i++) widths[i] = (i >= 16 && i <= 20) ? 1 : (i == XDC_X64_MEMORY || i == XDC_X64_FP_STATE) ? 0 : 64;
        ok = xdc_ir_graph_init(g, widths, XDC_X64_MACHINE_VARIABLES, limit * 128 + 128, block_limit);
        l.instruction = NULL;
        l.sequence = 0;
        if (ok) ok = xdc_ir_set_initial(g, XDC_X64_FP_STATE, xdc_ir_make(g, XDC_IR_FP_STATE_ENTRY, memory_type(), NULL, 0, 0, origin(&l, 0)));
        for (unsigned i = 0; ok && i < XDC_X64_MACHINE_VARIABLES; i++)
            if (widths[i] == 64) {
                char name[48];
                snprintf(name, sizeof(name), "xdc_machine_entry_%u", i);
                ok = xdc_ir_set_initial(g, i, xdc_ir_parameter(g, integer(64), name));
            }
        const unsigned flag_bit[] = {0, 6, 7, 11, 2};
        for (unsigned i = 0; ok && i < 5; i++) {
            xdc_ir_id flags = g->initial[XDC_X64_MACHINE_RFLAGS];
            ok = xdc_ir_set_initial(g, XDC_X64_CF + i, make(&l, XDC_IR_EXTRACT, 1, &flags, 1, flag_bit[i], i));
        }
        for (size_t i = 0; ok && i < l.instruction_count; i++) {
            program->steps[i].block = xdc_ir_add_block(g, l.instructions[i].address);
            ok = program->steps[i].block != XDC_IR_NONE;
            if (!ok && g->block_limit_hit) block_limit_error(&l);
        }
        if (ok) machine_state(g->initial, &program->entry);
    }
    for (size_t i = 0; ok && i < l.instruction_count; i++) {
        xdc_x64_machine_step *step = program->steps + i;
        l.instruction = l.instructions + i;
        l.sequence = 0;
        step->address = l.instruction->address;
        step->next_address = step->address + l.instruction->opcode_size;
        step->returns = l.instruction->name_id == CDISASM_X86_NAME_RET;
        ok = xdc_ir_begin_block(g, step->block);
        if (!ok) break;
        machine_state(g->blocks[step->block].entry, &step->before);
        step->node_begin = g->node_count;
        ok = step->returns ? xdc_ir_noreturn(g) : instruction(&l);
        if (ok && !step->returns) ok = i + 1 < l.instruction_count && xdc_ir_jump(g, program->steps[i + 1].block);
        step->node_end = g->node_count;
        machine_state(g->blocks[step->block].output, &step->after);
        if (!ok && (!diagnostic || diagnostic->status == XXDECOMPILER_OK))
            error_at(&l, XXDECOMPILER_UNSUPPORTED, "unsupported-semantics", g->error ? g->error : "machine instruction operands", step->address);
    }
    if (ok) ok = xdc_ir_finalize(g) && xdc_ir_analyze(g, 0);
    if (ok) {
        program->graph = g;
        program->step_count = l.instruction_count;
    } else {
        if (!diagnostic || diagnostic->status == XXDECOMPILER_OK)
            error_at(&l, XXDECOMPILER_UNSUPPORTED, "dataflow", g->error ? g->error : "machine graph construction",
                     l.instruction ? l.instruction->address : input->address);
        xdc_x64_machine_program_free(program);
    }
    free(l.instructions);
    return ok;
}
