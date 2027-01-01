/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM32_CODE_H
#define XXDECOMPILER_PSEUDOC_ARM32_CODE_H
#include "xxdecompiler_pseudoc_risc_callee.h"

/* One instruction of 32-bit ARM code, A32 or T32, in one form for both: what
 * the lowering of compiled C, the contract scan and the switch resolver read. */
typedef enum xdc_a32_kind {
    XDC_A32_UNKNOWN,
    XDC_A32_NOTHING,       /* NOP, IT, hints, prefetches. */
    XDC_A32_DATA,          /* `op` with operand 2; see xdc_a32_data. */
    XDC_A32_THREAD,        /* TPIDRURO */
    XDC_A32_TOP,           /* MOVT */
    XDC_A32_MULTIPLY,      /* rd = rn * rm, + ra, or ra - it (`minus`). */
    XDC_A32_MULTIPLY_LONG, /* ra:rd = rn * rm, `sign`; accumulated when `more`. */
    XDC_A32_MULTIPLY_HALF, /* rd = half rn * half rm (+ ra); `op` bit 0 top of rn, bit 1 of rm. */
    XDC_A32_MULTIPLY_HIGH, /* rd = high word of rn * rm (+ ra, - it); `op` rounded. */
    XDC_A32_DIVIDE,        /* rd = rn / rm, `sign` */
    XDC_A32_EXTEND,        /* rd = (rn +) bytes of rm turned right by `amount`. */
    XDC_A32_FIELD,         /* UBFX, SBFX: `amount` low bit, `bits` wide. */
    XDC_A32_INSERT,        /* BFI; rn 15 for BFC. */
    XDC_A32_REVERSE,       /* `op` 0 REV, 1 REV16, 2 RBIT, 3 REVSH */
    XDC_A32_ZEROS,         /* CLZ */
    XDC_A32_SATURATE,      /* SSAT, USAT: signed input rm, bits of signed or unsigned result. */
    XDC_A32_PACK,          /* PKHBT, PKHTB (`op`) */
    XDC_A32_ONE,           /* Load or store of one register. */
    XDC_A32_PAIR,          /* LDRD, STRD: rd and ra. */
    XDC_A32_MANY,          /* LDM, STM, PUSH, POP */
    XDC_A32_JUMP,
    XDC_A32_CALL,
    XDC_A32_JUMP_ZERO,     /* CBZ; `minus` for CBNZ. */
    XDC_A32_JUMP_REGISTER, /* BX rm, or MOV pc. */
    XDC_A32_CALL_REGISTER, /* BLX rm */
    XDC_A32_TABLE,         /* TBB, TBH: [rn, rm], `bytes` each. 0: ADD pc, rn, rm. */
    XDC_A32_TRAP,
    XDC_A32_BARRIER,      /* DMB ISH or SY */
    XDC_A32_EXCLUSIVE,    /* LDREX rd, [rn] or STREX rd, rm, [rn] */
    XDC_A32_VECTOR         /* VFP and Advanced SIMD: `word`, encoded as in A32. */
} xdc_a32_kind;
typedef enum xdc_a32_data {
    XDC_A32_AND,
    XDC_A32_EOR,
    XDC_A32_SUB,
    XDC_A32_RSB,
    XDC_A32_ADD,
    XDC_A32_ADC,
    XDC_A32_SBC,
    XDC_A32_RSC,
    XDC_A32_TST,
    XDC_A32_TEQ,
    XDC_A32_CMP,
    XDC_A32_CMN,
    XDC_A32_ORR,
    XDC_A32_MOV,
    XDC_A32_BIC,
    XDC_A32_MVN,
    XDC_A32_ORN
} xdc_a32_data;
typedef struct xdc_a32_op {
    uint32_t address, word;
    uint8_t kind, op, size;
    uint8_t condition;   /* 14: always. */
    uint8_t it, next_it; /* The IT state here, and behind the instruction. */
    bool flags;          /* Sets the condition flags. */
    bool immediate;      /* Operand 2 or the offset is `imm`. */
    bool sign, load, minus, more;
    bool before, back;   /* Indexed before the access; the base is written back. */
    uint8_t rd, rn, rm, ra, rs;
    uint8_t shift;       /* 0 LSL, 1 LSR, 2 ASR, 3 ROR, 4 RRX */
    uint8_t amount;      /* 0..32; 0 leaves the value. */
    bool by_register;    /* Shifted by rs. */
    uint8_t carry;       /* An immediate's shifter carry: 0 unchanged, 1 clear, 2 set. */
    uint8_t bytes, bits;
    uint16_t list;
    int32_t imm;
    uint32_t target;
} xdc_a32_op;

typedef struct xdc_arm32_code {
    xdc_arm64_code image; /* As for AArch64. */
    bool thumb;
    bool windows;
    /* Runtime helpers the image names, as xdc_a32_helper values. */
    struct xdc_a32_named_helper {
        uint32_t address;
        unsigned helper;
    } helpers[12];
    size_t helper_count;
    const struct xxdecompiler_arm_tls *tls;
    size_t tls_count;
} xdc_arm32_code;

/* False when the bytes are not there. An instruction not known is UNKNOWN. */
bool xdc_a32_decode(const xdc_arm32_code *, uint32_t address, unsigned it, xdc_a32_op *);
bool xdc_a32_changes(const xdc_arm32_code *, const xdc_a32_op *, unsigned reg);
/* A constant of `bytes` bytes at an address nothing writes. */
bool xdc_a32_constant(const xdc_arm32_code *, uint32_t address, unsigned bytes, uint64_t *value);
/* The same, the bytes of the image itself included: a literal pool. */
bool xdc_a32_literal(const xdc_arm32_code *, uint32_t address, unsigned bytes, uint64_t *value);
/* The registers of a VLDR, VSTR, VLDM, VSTM, VLD1 or VST1. */
typedef struct xdc_a32_vectors {
    unsigned first, count; /* D registers, or S when `single`. */
    bool single, load;
    unsigned lane_bytes, lane; /* Single lane of one D register, otherwise zero width. */
    unsigned rn;
    int32_t offset, by;    /* Of the access, and what the base moves by. */
    bool back;
    unsigned rm;           /* 15, or the register the base moves by. */
} xdc_a32_vectors;
bool xdc_a32_vector_memory(uint32_t word, xdc_a32_vectors *);
/* The other VFP and Advanced SIMD instructions compilers use. Registers are
 * numbered as D registers, or as S registers where the value is single. */
typedef enum xdc_a32_vector_kind {
    XDC_A32_V_UNKNOWN,
    XDC_A32_V_ARITHMETIC, /* `op` is an xdc_a32_real; scalar. */
    XDC_A32_V_UNARY,      /* `op`: 0 move, 1 absolute, 2 negated, 3 square root. */
    XDC_A32_V_CONSTANT,   /* `value` holds the bits. */
    XDC_A32_V_COMPARE,    /* d with m, or zero when `zero`; `sign`: any NaN is invalid. */
    XDC_A32_V_RESIZE,     /* Between the formats; `dbl` tells the source. */
    XDC_A32_V_FROM_INTEGER, /* m is an S register. */
    XDC_A32_V_TO_INTEGER,   /* Toward zero; d is an S register. */
    XDC_A32_V_FROM_FIXED,   /* d in place, `amount` fraction bits. */
    XDC_A32_V_FLAGS,        /* The comparison into the condition flags. */
    XDC_A32_V_CORE,         /* One S register and rt; `load`: to rt. */
    XDC_A32_V_CORE_PAIR,    /* d, or S registers d and d + 1, with rt and rt2. */
    XDC_A32_V_CORE_LANE,    /* Element `index` of d, `size` bits. */
    XDC_A32_V_CORE_DUP,
    XDC_A32_V_SAME,         /* Lane by lane; `op` is an xdc_a32_lane. */
    XDC_A32_V_BITS,         /* AND, BIC, ORR, ORN, EOR, BSL, BIT, BIF */
    XDC_A32_V_PATTERN,      /* `op` 0 set, 1 or-ed, 2 cleared: `value` in each D. */
    XDC_A32_V_SHIFT,        /* `op` 0 right, 1 right and added, 2 left. */
    XDC_A32_V_EXTRACT,      /* The bytes of n:m from byte `index`. */
    XDC_A32_V_DUP,          /* Element `index` of m. */
    XDC_A32_V_WIDEN,       /* VMOVL, or VADDW with the wide source n. */
    XDC_A32_V_LANE          /* `op` 0 reversed in groups of `amount` bits, 1 not, 2 negated, 3 absolute. */
} xdc_a32_vector_kind;
typedef enum xdc_a32_real {
    XDC_A32_FMUL,
    XDC_A32_FNMUL,
    XDC_A32_FADD,
    XDC_A32_FSUB,
    XDC_A32_FDIV,
    XDC_A32_FMLA, /* From here on d is read: d + nm, d - nm, nm - d, -d - nm; */
    XDC_A32_FMLS,
    XDC_A32_FNMLS,
    XDC_A32_FNMLA,
    XDC_A32_FFMA, /* the same, rounded once. */
    XDC_A32_FFMS,
    XDC_A32_FFNMS,
    XDC_A32_FFNMA
} xdc_a32_real;
typedef enum xdc_a32_lane {
    XDC_A32_LADD,
    XDC_A32_LSUB,
    XDC_A32_LMUL,
    XDC_A32_LMLA,
    XDC_A32_LMLS,
    XDC_A32_LEQ,
    XDC_A32_LTST,
    XDC_A32_LGT,
    XDC_A32_LGE,
    XDC_A32_LMAX,
    XDC_A32_LMIN,
    XDC_A32_LSHIFT,
    XDC_A32_LPADD, /* Pairs of n:m. */
    XDC_A32_LPMAX,
    XDC_A32_LPMIN
} xdc_a32_lane;
typedef struct xdc_a32_vector {
    uint8_t kind, op, d, n, m;
    uint8_t rt, rt2, size, index, amount;
    uint8_t count; /* D registers of the whole: 1 or 2. */
    bool dbl, sign, zero, load;
    uint64_t value;
} xdc_a32_vector;
void xdc_a32_vector_decode(uint32_t word, xdc_a32_vector *);

/* What a call reaches that is not a C function of its own. */
typedef enum xdc_a32_helper {
    XDC_A32_HELPER_NONE,
    XDC_A32_HELPER_COOKIE_PUSH, /* The Microsoft stack cookie: sp - 4, */
    XDC_A32_HELPER_COOKIE_POP,  /* sp + 4. */
    XDC_A32_HELPER_SDIV,        /* r0 = r0 / r1; r1 = the remainder. */
    XDC_A32_HELPER_UDIV,
    XDC_A32_HELPER_SDIV_SWAPPED, /* r0 = r1 / r0: Microsoft's. */
    XDC_A32_HELPER_UDIV_SWAPPED,
    XDC_A32_HELPER_SDIV64,       /* r1:r0 = r1:r0 / r3:r2; r3:r2 = the remainder. */
    XDC_A32_HELPER_UDIV64,
    XDC_A32_HELPER_SDIV64_SWAPPED,
    XDC_A32_HELPER_UDIV64_SWAPPED,
    XDC_A32_HELPER_ASR64, /* r1:r0 shifted right by r2. */
    XDC_A32_HELPER_LSR64,
    XDC_A32_HELPER_LSL64,
    XDC_A32_HELPER_D2ULZ, /* Base PCS conversion: two input and two output words. */
    XDC_A32_HELPER_READ_TP /* r0 = thread pointer, preserving r1-r3. */
} xdc_a32_helper;
xdc_a32_helper xdc_a32_find_helper(const xdc_arm32_code *, uint32_t address);

/* The jump that ends a straight line of instructions: 1 a switch with its
 * table, 0 a tail call through a pointer, 2 one through a variable at a fixed
 * address, -1 unknown. A table without a fallback has UINT64_MAX there: what
 * its range check refused has left before the jump. */
int xdc_arm32_jump(const xdc_arm32_code *, const xdc_a32_op *line, size_t count, xdc_arm64_table *);
/* gpr_bits[i] is Ri; xmm_bits[i] is Si, 64 where it is read as Di/2. */
bool xdc_arm32_callee_scan(const xdc_arm32_code *, uint32_t entry, xdc_x86_callee_contract *);
bool xdc_arm32_site_scan(const xdc_arm32_code *, uint32_t entry, uint32_t site, xdc_risc_site *);
/* The functions a body calls, or leaves to, and the words each call finds at
 * its stack pointer: stored there, and neither read back nor pointed at by
 * the body. A word too many is harmless: the called function ignores it. */
typedef struct xdc_arm32_call {
    uint32_t address;       /* Of the function, or of the instruction for a call through a pointer. */
    uint8_t target;         /* The register with the pointer; 15 for one loaded into PC. */
    uint8_t words;
    uint32_t site;          /* One of its calls. */
} xdc_arm32_call;
typedef struct xdc_arm32_calls {
    xdc_arm32_call direct[64], indirect[64]; /* Helpers of the runtime are not listed. */
    size_t direct_count, indirect_count;
    bool overflow;
} xdc_arm32_calls;
/* False only on allocation failure. */
bool xdc_arm32_find_calls(const xdc_arm32_code *, uint32_t entry, size_t size, xdc_arm32_calls *);
#endif
