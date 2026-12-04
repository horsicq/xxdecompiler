/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_RETURNS_H
#define XXDECOMPILER_PSEUDOC_RETURNS_H
#include "xxdecompiler_pseudoc_memory.h"

/* Verify the abstract ABI return-link envelope after graph analysis. An ordinary
 * CALL may clobber the physical link while retaining a provenance dependency on
 * the prior link. Its UNDEFINED node must have one input, the physical register
 * in origin.operand, and the same block/address as the preceding CALL.
 * Copies/phis and exact stack restorations are accepted. No frame allocation or
 * preservation across unknown memory effects is inferred. */
bool xdc_return_links_validate(const xdc_ir_graph *, unsigned link_register, xdc_ir_id *failed_value, uint32_t *failed_block, const char **error);
/* Optional independently established allocation/object contracts. */
bool xdc_return_links_validate_with_frames(const xdc_ir_graph *, unsigned link_register, const xdc_memory_frame *, size_t, const xdc_memory_binding *, size_t,
                                           xdc_ir_id *failed_value, uint32_t *failed_block, const char **error);
/* Prove exact full physical-register preservation at every ordinary return.
 * Bit n in mask selects storage n (at most 64 scalar physical registers).
 * Entry identity may be PARAMETER, UNDEFINED, or a partial-carrier expression;
 * all bits, including unspecified high carrier bits, must remain identical.
 * Unlike the link-envelope validator, CALL provenance is never preservation. */
bool xdc_registers_preserved_validate_with_frames(const xdc_ir_graph *, uint64_t mask, const xdc_memory_frame *, size_t, const xdc_memory_binding *, size_t,
                                                  xdc_ir_id *failed_value, uint32_t *failed_block, const char **error);
#endif
