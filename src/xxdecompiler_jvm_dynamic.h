/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_JVM_DYNAMIC_H
#define XXDECOMPILER_JVM_DYNAMIC_H
#include "xxdecompiler_internal.h"

/* Borrowed from one class-file adapter. Read the bootstrap data only;
 * never execute a user-supplied bootstrap method. */
typedef struct xdc_jvm_site {
    const xxdecompiler_symbol *call, *bootstrap;
    unsigned bootstrap_kind;
    const uint16_t *arguments;
    size_t count;
    const xxdecompiler_symbol *sam, *implementation, *instantiated;
    unsigned implementation_kind;
    const xxdecompiler_method *synthetic;
} xdc_jvm_site;
bool xdc_jvm_dynamic_site(const xxdecompiler_method *method, uint32_t index, xdc_jvm_site *site);
#endif
