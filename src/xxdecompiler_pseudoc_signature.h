/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_SIGNATURE_H
#define XXDECOMPILER_PSEUDOC_SIGNATURE_H
#include "xxdecompiler_pseudoc_memory.h"

typedef struct xdc_signature_contract {
    const unsigned *argument_registers;
    size_t argument_count; /* At most eight scalar register arguments. */
    unsigned return_register;
    uint64_t preserved_registers;
    const xdc_memory_frame *frames;
    size_t frame_count; /* Independently established allocation contracts. */
    const xdc_memory_binding *bindings;
    size_t binding_count; /* Explicit external object contracts. */
    /* DISPLAY: a live-in of a non-argument register is a presentation input
     * (Ghidra's in_REG), not a signature failure. */
    bool display_inputs;
    /* The result register's value stands even when each definition of it has
     * another consumer: the caller has its own evidence of a result. */
    bool plain_arguments; /* An argument dereferenced here and handed on as an integer there is a register-wide integer; off, it is refused. */
    bool keep_result;
    /* What the body returns, when that is known: an integer in the return
     * register (64 bits: with the next one above it), a scalar IEEE value in
     * its low bits, or nothing. Argument types then never conflict: a register
     * demanded as two kinds is a plain integer. NULL to infer it. */
    const xdc_ir_type *settled;
    /* The first argument arrives where the result goes, on a 64-bit target
     * whose narrow results all fill the register. */
    bool argument_result;
    bool neutral_types;       /* A register used as an address and as a number is a plain integer, not a conflict. */
    bool neutral_result;      /* A whole register returned says nothing about a pointer passed in. */
    bool carried_result;      /* A value carried round a loop is no representation of its own, also with no result known beforehand. */
    bool word_pointer; /* A register asked for as a pointer and as an integer of its whole width is that integer. */
    bool neutral_arguments;   /* An argument used as a pointer and as an integer is an integer of the whole register. */
    unsigned return_high;     /* Holds the high half of a result of two registers, or 0. */
    bool mixed_arguments;     /* An argument demanded as two kinds is a plain integer, as with `settled`. */
    bool empty_return;       /* The ABI and body scan permit an untouched entry result to rule out any scalar return. */
    bool transfer_temporaries; /* x86 C inference can distinguish scratch values used to transfer data. */
    bool stored_result;      /* A computed scalar reused by an external store can still be returned. */
    /* C: what a call left in the result register is the call's own result,
     * not a value this function returns (FILL(buf, n) in a void body). */
    bool call_result_temporary;
    uint64_t partial_temporaries; /* GPRs whose entry high bits above a narrow write are not arguments. */
} xdc_signature_contract;
/* Some bit of the value may come from a register that a call destroyed: no C
 * value. What a register held at the entry is not meant. False when the search
 * is given up. */
bool xdc_value_destroyed(const xdc_ir_graph *, xdc_memory *, xdc_ir_id, bool *destroyed);
typedef struct xdc_signature_parameter {
    unsigned reg;
    xdc_ir_type type;
    uint64_t required_bits;
} xdc_signature_parameter;
typedef struct xdc_signature {
    xdc_signature_parameter parameters[8];
    size_t parameter_count;
    xdc_ir_type return_type; /* Zero bits denotes no written ABI result. */
    xdc_ir_id failed_value;
    unsigned failed_register;
    uint64_t required_bits;
    const char *error;
} xdc_signature;

/* Report only register failures provable without any memory facts. */
bool xdc_signature_bad_branch(const xdc_ir_graph *, const xdc_signature_contract *, xdc_signature *);

/* Read-only, bounded scalar ABI recovery from a finalized, analyzed graph with
 * initially undefined physical registers. No unknown callee prototype is
 * inferred. Observable demands, including explicit callee argument types,
 * determine incoming argument bits; destroyed/non-argument live-ins fail.
 * A consistently written return-register value supplies the result type;
 * untouched storage or an explicit void call supplies no result. Mixed and
 * cyclic result representations fail. Narrow inputs without a type contract
 * use at least 32 bits. Preservation stores are exempt only with a supplied
 * private-frame proof, and their data is demanded again if observably loaded. */
bool xdc_signature_infer(const xdc_ir_graph *, const xdc_signature_contract *, xdc_signature *);
/* The caller supplies a separately proved FP return representation and its
 * storage register; all observable scalar input demands are still inferred. */
bool xdc_signature_infer_fp_return(const xdc_ir_graph *, const xdc_signature_contract *, xdc_ir_type, xdc_signature *);
/* The same, for a floating result this library chooses for itself rather than
 * one the caller asked to have inferred: an undemanded result is withdrawn,
 * exactly as it is for a chosen integer one. */
bool xdc_signature_infer_fp_chosen(const xdc_ir_graph *, const xdc_signature_contract *, xdc_ir_type, xdc_signature *);
#endif
