/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ABI_H
#define XXDECOMPILER_PSEUDOC_ABI_H
#include "xxdecompiler_pseudoc_types.h"
/* Deliberately bounded SysV AMD64 C aggregate result class. A complete,
 * naturally aligned, padding-free eight-byte struct of full-width integer
 * leaves (including aliases, enum bases, nested structs/arrays) occupies RAX.
 * The same class occupies one INTEGER argument register; call admission must
 * independently validate the full GPR/SSE bank assignment and reject spills.
 * No padding bits are promoted to defined data. This is not a general ABI
 * classifier: unions, pointer/Boolean/FP leaves, packed/overaligned records,
 * other extents and incompatible targets are conservatively unsupported. */
bool xdc_x64_sysv_integer8_result(const xdc_type_graph *, xdc_type_id);
bool xdc_x86_msvc_integer8_result(const xdc_type_graph *, xdc_type_id);
/* Own SysV argument class: natural, padding-free eight-byte struct with full
 * integer/IEEE scalar representations. Nested full-size unions merge their
 * member classes; INTEGER dominates SSE in one eightbyte. The entire object
 * must classify INTEGER. Does not broaden result or callee argument classes. */
bool xdc_x64_sysv_integer8_parameter(const xdc_type_graph *, xdc_type_id);
#endif
