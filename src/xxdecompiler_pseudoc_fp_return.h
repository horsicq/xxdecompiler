/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_FP_RETURN_H
#define XXDECOMPILER_PSEUDOC_FP_RETURN_H
#include "xxdecompiler_pseudoc_memory.h"

/* Recover a consistent low scalar FP representation from an explicit return
 * storage variable. Float-producing operations/calls anchor the format; raw
 * constants may join that format but cannot establish one by themselves.
 * Private forwarded loads are followed through the supplied memory proof.
 * This is an optional ABI interpretation, not an original prototype proof.
 * Mixed formats, unsupported bit modifications and cyclic provenance fail.
 */
bool xdc_fp_return_type(const xdc_ir_graph *, unsigned, xdc_memory *, xdc_ir_type *, const char **);
#endif
