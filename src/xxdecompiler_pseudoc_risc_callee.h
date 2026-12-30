/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_RISC_CALLEE_H
#define XXDECOMPILER_PSEUDOC_RISC_CALLEE_H
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <xxdecompiler/xxdecompiler.h>

/* What a function's own instructions take from its caller and leave behind,
 * for processors whose arguments travel in registers (the counterpart of
 * xdc_x86_callee_scan). A processor supplies the effects of one instruction;
 * the walk over the paths is shared.
 *
 * Registers are numbered 0..31 for the general ones and 32..63 for the
 * floating ones. The contract's gpr_bits hold the first sixteen general
 * registers and its xmm_bits the first sixteen floating ones. */
typedef enum xdc_risc_kind {
    XDC_RISC_PLAIN,
    XDC_RISC_JUMP,     /* To `target`. */
    XDC_RISC_BRANCH,   /* To `target`, or on. */
    XDC_RISC_CALL,     /* `target`, then on. */
    XDC_RISC_CALL_REG, /* An unknown function, then on. */
    XDC_RISC_RETURN,
    XDC_RISC_JUMP_REG, /* To what the first register read holds. */
    XDC_RISC_STOP,     /* Ends the path: a trap. */
    XDC_RISC_LOST      /* Not described, or a jump to a computed address. */
} xdc_risc_kind;
typedef struct xdc_risc_effect {
    xdc_risc_kind kind;
    uint64_t entry; /* Body being scanned, including a nested callee. */
    bool tail;      /* A call returning directly to this function's caller. */
    uint64_t target;
    unsigned size; /* Bytes. */
    struct {
        uint8_t reg, bits;
        bool stored; /* Only written to memory, not computed with. */
    } read[36];
    struct {
        uint8_t reg, bits;
        bool tested; /* Read back by a later operation of this instruction. */
    } write[36]; /* `bits` 0: a leftover, not a value the body computed. */
    unsigned read_count, write_count;
    /* A general register that becomes another plus a constant. */
    bool moves;
    uint8_t to, from;
    int64_t by;
    /* Memory at a register plus a constant. */
    bool memory, load, memory_pair;
    uint8_t base;
    int64_t offset;
    unsigned bytes;
    bool conditional; /* May also do nothing and go on. */
    uint8_t condition; /* 32-bit ARM: that of the instruction or the branch, plus one; its opposite differs in the lowest bit of the code. */
    bool flags;        /* 32-bit ARM: the flags are not what they were. */
    /* 32-bit ARM: registers a PUSH saves (they are not in `read`: a pushed
     * argument register may be mere room), or a POP takes back. */
    uint16_t rest; /* Registers written with `bits` 0 that have a second result: no leftovers. */
    bool carries;  /* 32-bit ARM: adds or subtracts with the carry. */
    bool sign;     /* One result word gets a replicated sign bit. */
    bool sign_low; /* Low word is the high sign word OR 1. */
    uint16_t homes;
    bool restores;
    bool variable; /* The mark of a function of variable arguments (xxdecompiler_source.h). */
    bool adds;  /* The register written is the sum of the two read. */
    bool tests; /* The value written is compared by the instruction itself: a counter's, whose flags are wanted. */
    bool saves; /* SPARC: the frame register takes what the stack register held before (SAVE). */
    bool table_base; /* The second result register supplies an indexed jump's table address. */
    int8_t pair_zero; /* High result register equals zero on the taken (+1) or untaken (-1) edge. */
    bool below; /* Asks whether the first register read is below the second: a carry, after a sum. */
} xdc_risc_effect;
/* Finding a result and its width takes other evidence on each: these say which
 * of the walk's rules hold. */
typedef enum xdc_risc_rules {
    XDC_RISC_RULES_ARM64,
    XDC_RISC_RULES_ARM32,
    XDC_RISC_RULES_SLOTS /* RISC-V and MIPS (xxdecompiler_pseudoc_risc.c). */
} xdc_risc_rules;
typedef struct xdc_risc_machine {
    /* False when the bytes at `address` are not there. */
    bool (*effect)(const void *context, uint64_t address, xdc_risc_effect *);
    /* Where a register jump goes: 1 with the targets of a table, 0 for a tail
     * call through a pointer, -1 when it is neither. */
    int (*targets)(const void *context, uint64_t address, uint64_t *targets, size_t capacity, size_t *count);
    unsigned bits;                   /* Of a general register. */
    unsigned stack, frame;           /* Register numbers. */
    unsigned argument_first, argument_count, result; /* General. */
    unsigned float_first, float_count, float_result; /* 32 and up. */
    uint64_t volatile_registers;     /* What a call may change. */
    unsigned slot;                   /* Bytes of one stack argument. */
    xdc_risc_rules rules;
    unsigned pair;                   /* The register of a result's other half; 0 for none. */
    /* XDC_RISC_RULES_SLOTS only. */
    bool argument_result; /* The first argument arrives where the result goes, and a path may hand it back. */
    unsigned home;        /* Bytes of the argument area that belong to the argument registers. */
    bool second_low;      /* `pair` holds the low half: big endian. */
    unsigned link;        /* Bytes at the entry's stack pointer before the arguments. */
    bool doubles;         /* A floating register holds a single as a double: an argument one instruction reads as a single is one. */
    bool flags;           /* Sums carry in a flag: the low half of a wide result is not read again. */
    unsigned results;     /* SPARC: registers after the result's that a structure result may fill. */
    unsigned window;      /* SPARC: a call takes its arguments from the registers this many after the argument ones, where its result comes too; the callee keeps the argument ones. 0 for none. */
    const struct xdc_arm64_code *named; /* AArch32: the functions whose name says they hand back "this"; or NULL. */
    const struct xdc_arm64_code *endings; /* Known non-returning calls, also inside wrappers. */
} xdc_risc_machine;
/* False only on allocation failure. */
/* What the argument registers hold at a call instruction. */
typedef struct xdc_risc_site {
    bool reached;
    uint32_t lost;       /* Of these, those some path finds destroyed by a call: no argument. */
    uint32_t left;       /* General registers holding only an earlier call's leftovers. */
    uint32_t cycle;      /* Those that every path from the site's own return back to the site leaves as the call left them. */
    uint32_t spoiled;    /* The same on some path only. */
    uint32_t frame;      /* General registers holding an address in the body's frame. */
    uint32_t floats;     /* Floating argument registers holding an unused computed value. */
    uint32_t own_floats; /* Those still holding the caller's own value. */
    uint8_t bits[16];    /* Width of what the body put there; 0 for the caller's own value. */
    uint32_t half;       /* The register after the result's, where it may hold the other half of what a call returned: in none of these. */
    uint32_t open; /* The same register, where a call through a pointer, whose result nobody knows, was the last to change it. */
    uint32_t some; /* Some path leaves here what the body computed and nothing has read. */
} xdc_risc_site;
bool xdc_risc_callee_scan(const xdc_risc_machine *, const void *context, uint64_t entry, xdc_x86_callee_contract *);
/* `site`: a call instruction, or a callee for all the direct calls of it. */
bool xdc_risc_site_scan(const xdc_risc_machine *, const void *context, uint64_t entry, uint64_t site, xdc_risc_site *);

struct xdc_arm64_code;
typedef struct xdc_arm64_code {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address;
    const xxdecompiler_pseudoc_readonly *readonly;
    size_t readonly_count;
    /* Calls through pointers whose prototype is stated. */
    const struct xxdecompiler_source_indirect_call *sites;
    size_t site_count;
    /* Functions whose prototype is stated: those of variable arguments are
     * not walked into. */
    const struct xxdecompiler_source_callee *callees;
    size_t callee_count;
    const uint64_t *this_functions; /* xxdecompiler_source_function.this_functions */
    size_t this_function_count;
    bool cplusplus; /* A function may do no more with a pointer to a base class than return it, and return a class in memory. */
} xdc_arm64_code;
bool xdc_risc_scan_with_calls(const xdc_risc_machine *, const void *, uint64_t, xdc_x86_callee_contract *, const xdc_arm64_code *);
/* A switch: BR through a table of offsets, guarded by an unsigned comparison
 * in the same straight line. */
enum { XDC_ARM64_CASES = 256 };
typedef struct xdc_arm64_table {
    uint64_t compare; /* The CMP whose first operand selects the target. */
    uint64_t fallback;
    unsigned count;
    uint64_t targets[XDC_ARM64_CASES];
} xdc_arm64_table;
/* 1 a table, 0 a tail call through a pointer, 2 one through a variable at a
 * fixed address, -1 unknown. Nothing before `first` is considered. */
int xdc_arm64_jump(const xdc_arm64_code *, uint64_t branch, uint64_t first, xdc_arm64_table *);
/* The Microsoft stack cookie helpers, which move the caller's stack pointer:
 * -16 for the one that stores the cookie, 16 for the one that checks it. */
int xdc_arm64_cookie(const xdc_arm64_code *, uint64_t address);
/* False only on allocation failure. */
bool xdc_arm64_site_scan(const xdc_arm64_code *, uint64_t entry, uint64_t site, xdc_risc_site *);
/* gpr_bits[i] is Xi, xmm_bits[i] is Vi. */
bool xdc_arm64_callee_scan(const xdc_arm64_code *, uint64_t entry, xdc_x86_callee_contract *);
/* Control transfers used by both the call-site and callee scans. */
static inline bool xdc_a64_return_word(uint32_t w)
{
    return (w & 0xfffffc1fu) == 0xd65f0000u || (w & 0xfffffbffu) == 0xd65f0bffu;
}
static inline bool xdc_a64_branch_word(uint32_t w)
{
    return (w & 0xffdffc1fu) == 0xd61f0000u || (w & 0xffdff81fu) == 0xd61f081fu || (w & 0xffdff800u) == 0xd71f0800u;
}
#endif
