/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_TYPES_INTERNAL_H
#define XXDECOMPILER_TYPES_INTERNAL_H
#include "xxdecompiler/xxdecompiler_types.h"
#include "xxdecompiler_pseudoc_types.h"
/* Borrow a finalized immutable graph for native analysis. No layout succeeds
 * through these accessors when the public handle is incomplete or failed. */
const xdc_type_graph *xdc_type_graph_from_public(const xxdecompiler_type_graph *);
xdc_type_id xdc_type_id_from_public(const xxdecompiler_type_graph *, xxdecompiler_type_ref);
#endif
