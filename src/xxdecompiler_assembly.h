/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_ASSEMBLY_H
#define XXDECOMPILER_ASSEMBLY_H
#include <xxdecompiler/xxdecompiler_source.h>
/* The decompiler itself; the public function adds the assembly fallback. */
xxdecompiler_status xdc_decompile_source_function(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result);
#endif
