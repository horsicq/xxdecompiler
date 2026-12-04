/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_NAMES_H
#define XXDECOMPILER_PSEUDOC_NAMES_H
#include <stdbool.h>
#include <stddef.h>

/* Canonical identities have no leading :: and consist only of independently
 * valid C++ identifiers. Empty scope denotes the root namespace. */
#define XDC_NAME_LIMIT 96
typedef struct xdc_name_environment {
    const char *scope;
    const char *const *symbols;
    size_t symbol_count;
    const char *const *locals;
    size_t local_count;
} xdc_name_environment;
bool xdc_name_valid(const char *, bool allow_empty);
bool xdc_name_environment_valid(const xdc_name_environment *);
bool xdc_name_in_scope(const char *identity, const char *scope);
/* Find a shortest reference whose lexical lookup resolves to this exact
 * symbol identity. Local variables can hide symbols and namespace prefixes. */
bool xdc_name_reference(const xdc_name_environment *, const char *identity, char *output, size_t output_size);
#endif
