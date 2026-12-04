/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_RAWPRINT_H
#define XXDECOMPILER_PSEUDOC_RAWPRINT_H
#include "xxdecompiler_pseudoc_graph.h"
#include <xxdecompiler/xxdecompiler.h>

/* Raw data-flow dump in Ghidra's `print raw` notation: a second output
 * representation beside pseudo-C. Varnodes are printed as (space, offset,
 * size) with the address and sequence of their defining operation, (i) for a
 * value this function receives, or (free) for one no operation here defines —
 * a register a call destroys, for instance, which this flow models as an
 * undefined value; operations use Ghidra's spellings.
 *
 * What this prints is THIS library's analyzed SSA data flow, not a replay of
 * the machine's own p-code: the lift has already normalized sub-register
 * accesses into whole-register INSERT/EXTRACT, folded immutable loads,
 * resolved computed branches against a proven target set, and modelled calls
 * by their ABI contract rather than by a return-address push. Memory is
 * named by location: an access whose address is a proven constant or a proven
 * incoming-stack-relative offset becomes a varnode in the ram or stack space,
 * with SUBPIECE/PIECE where accesses of different widths overlap one
 * location, INDIRECT where a call may change it, and a guarding COPY at a
 * return. Anything this representation cannot state faithfully fails the
 * request instead of printing an approximation.
 *
 * Those SUBPIECE, PIECE, INDIRECT, COPY and MULTIEQUAL operations are
 * inserted by this dump, not decoded: each sits at the address of the
 * instruction that forced it (the entry, for a value the function receives)
 * and takes a sequence above every operation of that instruction, one
 * sequence per inserted operation, since a varnode has a single definition
 * and a repeated label would name two values the same. The same holds for an
 * operation this dump lowers rather than decodes — a merge, or the shift,
 * mask and concatenation a sub-register access becomes — and an INDIRECT
 * still names its call by the call's own address and sequence
 * (`[] i0xADDR:SEQ`). An operand list is the operation's own, however long:
 * a merge has one operand per predecessor.
 *
 * A location reaching a block with different definitions becomes a
 * MULTIEQUAL; one merged around a back edge has no form here, so a function
 * whose memory locations merge in a loop is refused rather than dumped. The
 * guard at a return covers what the caller can observe: the ram locations and
 * the stack locations at or above the incoming stack pointer, which are the
 * caller's own storage, never this frame.
 *
 * Run on a finalized and analyzed graph, BEFORE private-memory lowering,
 * which rewrites loads in place and discards the location they came from. */

/* The register a lifter wrote a value to: variable indexes the graph's
 * register variables, bits is the written width and shift the bit offset
 * inside that register (8 for the x86 AH..BH slice). */
typedef struct xdc_raw_storage {
    unsigned char variable, shift, valid;
    unsigned short bits;
} xdc_raw_storage;

/* Register naming: names[variable * XDC_RAW_NAME_CLASSES + class], with the
 * classes below; a NULL entry leaves that slice unnamed. */
enum {
    XDC_RAW_NAME_64,
    XDC_RAW_NAME_32,
    XDC_RAW_NAME_16,
    XDC_RAW_NAME_8,
    XDC_RAW_NAME_8HIGH,
    XDC_RAW_NAME_CLASSES
};

typedef struct xdc_raw_print_options {
    uint64_t address;      /* Function entry. */
    unsigned address_bits; /* 32 or 64. */
    unsigned sp_variable, memory_variable;
    size_t output_limit; /* Zero selects 16 MiB. */
    const char *const *register_names;
    size_t register_variables;
    const xdc_raw_storage *storage; /* Indexed by node id; may be NULL. */
    size_t storage_count;
} xdc_raw_print_options;

xxdecompiler_status xdc_raw_print(const xdc_ir_graph *, const xdc_raw_print_options *, xxdecompiler_result *);
#endif
