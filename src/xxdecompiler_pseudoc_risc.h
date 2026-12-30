/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_RISC_H
#define XXDECOMPILER_PSEUDOC_RISC_H
#include "xxdecompiler_pseudoc_arm64.h"
#include "xxdecompiler_pseudoc_arm64_calls.h"
#include "xxdecompiler_pseudoc_risc_callee.h"

/* RISC-V and MIPS. A decoder turns one instruction into a few plain
 * operations; the lifter, the callee scan and the switch resolver share them.
 *
 * Registers live in the storage the ARM64 source path uses: general ones in
 * slots 0..30 with the arguments first, slot 29 the frame pointer, slot 30
 * the return address, XDC_A64_SP the stack pointer; floating ones in slots
 * 32..63 with the arguments first (XDC_A64_V0 + slot - 32 in a graph). */
enum { XDC_ROP_ZERO = 255, XDC_ROP_FLAG = 254 }; /* The constant zero; MIPS's condition flag. */
/* One-bit registers of a target with `fields`: thirty-two condition bits (on
 * PowerPC CR0's LT, GT, EQ, SO first), then the carry. The callee scan and
 * the switch resolver leave every slot from 64 on alone. */
enum { XDC_ROP_FIELD0 = 64, XDC_ROP_CARRY = 96, XDC_ROP_SHADOW = 97 };
typedef enum xdc_rop_kind {
    XDC_ROP_SET,      /* rd = imm */
    XDC_ROP_ALU,      /* rd = rs ir (rt or imm), computed in `bits`, then sign extended */
    XDC_ROP_SCALED_ADD, /* rd = rt + (rs << imm) */
    XDC_ROP_TEST,     /* rd = rs ir (rt or imm) as 0 or 1, the whole register compared */
    XDC_ROP_REST,     /* rd = rs % rt; `sign` */
    XDC_ROP_HIGH,     /* rd = the high half of rs * rt; `sign`: rs signed, `sign2`: rt signed */
    XDC_ROP_TURN,     /* rd = rs rotated right by rt or imm */
    XDC_ROP_FIELD,    /* rd = rs[imm + bytes - 1 : imm], `bytes` a number of bits; `sign` */
    XDC_ROP_PLACE,    /* rd[imm + bytes - 1 : imm] = rs */
    XDC_ROP_SWAP,     /* rd = the bytes of every halfword of rs exchanged */
    XDC_ROP_CHOOSE,   /* rd = (rt ir 0) ? rs : ru */
    XDC_ROP_LOAD,     /* rd = memory at rs + ru + imm; `sign`; `sign2`: of any alignment */
    XDC_ROP_STORE,    /* memory at rs + ru + imm = rt; `sign2` likewise */
    XDC_ROP_SQRT,     /* rd = square root of rs */
    XDC_ROP_FLOAT,    /* rd = rs ir rt, floating */
    XDC_ROP_FUSED,    /* rd = +-(rs * rt) +- ru; `sign`: product negated, `sign2`: ru negated */
    XDC_ROP_SIGN,     /* rd = rs with the sign of rt; `sign`: inverted, `sign2`: exclusive or */
    XDC_ROP_COMPARE,  /* rd = rs ir rt of floating values: EQ, SLT, SLE; `sign`: unordered counts, `sign2`: quiet */
    XDC_ROP_MULTIPLY_ADD, /* rd = +-(rs * rt +- ru), the product rounded; `sign`: the sum negated, `sign2`: ru subtracted */
    XDC_ROP_WIDE_ADD, /* The pair ru:rd += rs * rt; `sign`: signed, `sign2`: subtracted */
    XDC_ROP_TOP,      /* rd = the high half of the floating rs */
    XDC_ROP_SET_TOP,  /* The high half of the floating rd = rs */
    XDC_ROP_MOVE,     /* Between the register files, the bits unchanged */
    XDC_ROP_TO_FLOAT, /* rd (`bits`) = the integer rs of `bytes` * 8 bits; `sign` */
    XDC_ROP_TO_INT,   /* rd (`bytes` * 8 bits) = the floating rs, truncated; `sign` */
    XDC_ROP_RESIZE,   /* rd (`bits`) = the floating rs of the other size */
    XDC_ROP_OPAQUE,   /* rd changes, how is not stated: refused */
    /* Those of xxdecompiler_pseudoc_risc_more.h. */
    XDC_ROP_COUNT,    /* CLZ or population count of each word of rs. */
    XDC_ROP_UNKNOWN,  /* rd holds what is not described: a use of it is refused */
    XDC_ROP_RELATE,   /* The bits rd (less), rd + 1 (greater), rd + 2 (equal) = rs against rt or imm in `bits`; `sign`; rd + 3 unknown, or unordered for floating ones (`sign2`: quiet) */
    XDC_ROP_SUM,      /* rd = rs (`sign`: inverted) + (rt or imm) + (`bytes` 1: one, 2: the carry); the carry = that out of the register */
    XDC_ROP_SHIFT,    /* rd = rs shifted by rt or imm, which counts to 2 * `bits` - 1; ASHR also sets the carry: a negative value lost ones */
    XDC_ROP_MASK,     /* rd = (rs turned left by `bytes`, or by rt when `sign2`) & imm, in `bits` and never sign extended; `sign`: only those bits of rd change */
    XDC_ROP_LOGIC,    /* rd = rs ir rt, `sign2`: rt inverted, `sign`: the result inverted; of any registers */
    XDC_ROP_READ_CR,  /* Snapshot the condition bits selected by imm. */
    XDC_ROP_WRITE_CR, /* Restore one field of a saved condition register. */
    XDC_ROP_BIT,      /* rd = the one-bit rs shifted left by imm */
    XDC_ROP_TEST_LOW, /* rd = the low `bits` of rs ir (rt or imm) as 0 or 1 */
    XDC_ROP_PRODUCT,  /* rd = the low `bits` of rs times those of rt, as wide as the register; `sign` */
    XDC_ROP_REVERSE,  /* rd = the low `bytes` bytes of rs in the other order, then zeros */
    XDC_ROP_STORE_REVERSED, /* memory at rs + ru + imm = the low `bytes` bytes of rt in the other order */
    XDC_ROP_PACK_SINGLE, /* PowerPC: pack a single held as a double into the low word. */
    XDC_ROP_SINGLE    /* rd = rs ir rt (FUSED: * rt + ru, `sign2`: - ru; conversions: of rs, an integer of `bytes` bytes) computed as a single, registers holding doubles */
} xdc_rop_kind;
typedef struct xdc_rop {
    uint8_t kind, ir, bits, bytes;
    uint8_t rd, rs, rt, ru;
    bool constant, sign, sign2; /* `constant`: imm instead of rt. */
    int64_t imm;
} xdc_rop;
typedef enum xdc_risc_end {
    XDC_END_NONE,
    XDC_END_JUMP,      /* target */
    XDC_END_BRANCH,    /* rs ir rt: target, else on */
    XDC_END_CALL,      /* target */
    XDC_END_CALL_REG,  /* rs */
    XDC_END_RETURN,
    XDC_END_JUMP_REG,  /* rs */
    XDC_END_TRAP
} xdc_risc_end;
typedef struct xdc_risc_instruction {
    uint64_t address;
    uint8_t size, count;
    bool refused; /* Not described at all. */
    bool return_taken; /* The taken branch returns directly, without a target instruction. */
    bool delayed; /* The end's registers are read before the operations. */
    xdc_rop op[4];
    uint8_t end, ir, rs, rt;
    uint64_t target;
} xdc_risc_instruction;
typedef struct xdc_risc_expected {
    xdc_ir_id value;
    uint64_t constant;
} xdc_risc_expected;
typedef struct xdc_risc_target xdc_risc_target;
typedef struct xdc_risc_image {
    const xdc_risc_target *target;
    xdc_arm64_code code;
    xxdecompiler_family family;
    unsigned bits;
    bool big; /* Most significant byte first. */
    bool has_global;
    bool mips_pic; /* On entry, t9 holds the address of this function. */
    uint64_t global; /* What gp holds everywhere. */
    uint64_t body, body_size; /* The function decompiled. */
    uint8_t *seen;   /* A bit per halfword where an instruction was read. */
    xdc_risc_expected *expected; /* What the lifted graph has to show. */
    size_t expected_count;
} xdc_risc_image;
struct xdc_risc_target {
    bool (*decode)(const xdc_risc_image *, uint64_t address, xdc_risc_instruction *);
    unsigned step;             /* Bytes between instruction addresses. */
    uint32_t volatile_general; /* What a call may change, the return address included. */
    uint32_t volatile_float;
    uint32_t preserved_general;
    uint32_t preserved_float;
    unsigned global;           /* Slot of gp. */
    unsigned result, result_high, float_result;
    unsigned arguments, floats;
    bool pairs; /* Floating slot n + 16 is the high half of slot n. */
    bool fields;  /* Has the one-bit registers from XDC_ROP_FIELD0 on. */
    bool doubles; /* A floating register holds a single as the double of the same value. */
    uint8_t link; /* Bytes at the entry's stack pointer that are the callee's to write: not arguments. */
    uint8_t window; /* SPARC: a call's arguments and result are in the slots this many after the argument ones; the lifter and the callee scan trade the two sets around a call. */
};

/* The first argument beyond the registers, measured from the incoming
 * (unbiased) stack pointer. ELFv2 PPC64 reserves eight GPR homes. */
static inline unsigned xdc_risc_stack_start(const xdc_risc_target *t, unsigned width)
{
    if (t->pairs) return 16;
    if (t->window) return t->link + 48;
    return t->link + (t->doubles && width == 64 ? 64 : 0);
}
static inline unsigned xdc_risc_float_return(const xdc_risc_target *t, unsigned bits)
{
    if (bits == 32 && t->window) return XDC_A64_V0 + 16; /* SPARC %f0 high word. */
    return (t->pairs && bits == 32 ? XDC_A64_HIGH0 : XDC_A64_V0) + t->float_result;
}

const xdc_risc_target *xdc_risc_target_of(xxdecompiler_family family, xxdecompiler_mode mode);
unsigned xdc_risc_bits(xxdecompiler_family family, xxdecompiler_mode mode);
/* Loads the image's bytes with the target's byte order. */
bool xdc_risc_word(const xdc_risc_image *, uint64_t address, unsigned bytes, uint32_t *value);
bool xdc_riscv_decode(const xdc_risc_image *, uint64_t address, xdc_risc_instruction *);
bool xdc_mips_decode(const xdc_risc_image *, uint64_t address, xdc_risc_instruction *);
bool xdc_ppc_decode(const xdc_risc_image *, uint64_t address, xdc_risc_instruction *);
bool xdc_sparc_decode(const xdc_risc_image *, uint64_t address, xdc_risc_instruction *);
/* Whether the function decompiled has no register window of its own. */
bool xdc_sparc_leaf(const xdc_risc_image *);

/* False on allocation failure; release with xdc_risc_image_free. */
bool xdc_risc_image_init(xdc_risc_image *, xxdecompiler_family family, xxdecompiler_mode mode, const xdc_arm64_code *code);
void xdc_risc_image_free(xdc_risc_image *);
bool xdc_risc_contract(const xdc_risc_image *, uint64_t entry, xdc_x86_callee_contract *);
/* The direct call targets of a body, and the prototype its own sites show. */
bool xdc_risc_call_targets(const xdc_risc_image *, uint64_t entry, size_t size, uint64_t *targets, size_t capacity, size_t *count, const char **error);
bool xdc_risc_call_prototype(const xdc_risc_image *, uint64_t entry, size_t size, uint64_t target, unsigned caller_return_bits, xdc_a64_call_prototype *);
/* Calls and tail calls through a register: address, and the slot holding the target. */
typedef struct xdc_risc_indirect {
    uint64_t address;
    unsigned slot;
    bool stacked; /* It leaves arguments on the stack. */
    bool unary_tail; /* Pointer saved from slot 0, slot 1 copied over it. */
} xdc_risc_indirect;
bool xdc_risc_indirect_sites(const xdc_risc_image *, uint64_t entry, size_t size, xdc_risc_indirect *, size_t capacity, size_t *count);
bool xdc_risc_site_at(const xdc_risc_image *, uint64_t entry, uint64_t site, xdc_risc_site *);
/* One block per instruction, as xdc_arm64_lift_instructions. */
bool xdc_risc_lift(const xdc_arm64_input *, xdc_risc_image *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *diagnostic);
/* Whether a call or tail call of an analysed graph goes through a table of
 * places inside the body of `size` bytes: a switch, or a computed goto, whose
 * table was set up too far before it. 32-bit ARM and AArch64 ask too. */
bool xdc_risc_calls_case(const xdc_arm64_code *, bool big, unsigned bits, uint64_t body, uint64_t size, const xdc_ir_graph *);
/* After the analysis of the graph: what its switches took for granted holds. */
bool xdc_risc_confirm(const xdc_risc_image *, const xdc_ir_graph *);
#endif
