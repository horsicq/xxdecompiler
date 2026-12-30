/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_INPUT_INTERNAL_H
#define XXDECOMPILER_INPUT_INTERNAL_H
#include "xxdecompiler/xxdecompiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#include <xxfclib/io/xx_io.h>
#include <xxfclib/memory/xx_memory.h>
#if XXDECOMPILER_ENABLE_DEX
#include <xxfclib/formats/executable/dex/xx_dex.h>
#include <xxfclib/formats/installer/apk/xx_apk.h>
typedef struct xdi_dex_file_info {
    const char *name;
    uint32_t version;
    size_t file_size;
    uint32_t class_count, string_count, type_count, method_count;
} xdi_dex_file_info;
typedef struct xdi_dex_method_info {
    size_t dex_index;
    uint32_t method_id, access_flags;
    const char *class_descriptor, *name, *prototype, *selector;
    uint16_t registers_size, ins_size, outs_size;
    uint32_t code_units;
    int is_defined, has_exception_handlers;
} xdi_dex_method_info;
typedef struct xdi_dex_file {
    xdi_dex_file_info info;
    uint8_t *data;
    size_t size;
    char *name;
    uint32_t version;
    xx_dex_header header;
    char **strings, **types, **prototypes;
    size_t *method_map;
    uint32_t *field_flags;
} xdi_dex_file;
typedef struct xdi_dex_method {
    xdi_dex_method_info info;
    uint32_t code_offset;
    const uint8_t *code;
} xdi_dex_method;
typedef struct xdi_dex_program {
    xdi_dex_file *dex_files;
    size_t dex_count;
    xdi_dex_method *methods;
    size_t method_count, metadata_bytes;
    int is_apk;
    char *manifest, *package_name, *launcher_activity;
} xdi_dex_program;
static uint16_t xdi_dex_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t xdi_dex_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
#endif
#if XXDECOMPILER_ENABLE_DOTNET
#include <xxfclib/formats/executable/dotnet/xx_dotnet_inspect.h>
#include <xxfclib/formats/executable/dotnet/xx_dotnet_reader.h>
typedef struct xdi_net_type {
    uint8_t element_type, array_element_type, unmodified_element_type;
    uint32_t token, required_modifier;
    char *name;
    int supported;
} xdi_net_type;
typedef struct xdi_net_signature {
    xdi_net_type return_type, *parameters;
    size_t parameter_count;
    int has_this, explicit_this, generic, vararg, supported;
    uint32_t generic_count;
} xdi_net_signature;
typedef struct xdi_net_method_info {
    uint32_t token, flags, impl_flags, rva, code_size;
    uint16_t max_stack;
    int is_defined, has_this, init_locals, has_exception_handlers, is_executable;
    const char *type_name, *name, *signature, *selector;
} xdi_net_method_info;
typedef struct xdi_net_generics {
    char **names;
    size_t count;
} xdi_net_generics;
typedef struct xdi_net_method {
    xdi_net_generics generics;
    xdi_net_method_info info;
    const uint8_t *code;
    xdi_net_signature signature;
    xdi_net_type *locals;
    size_t local_count;
    xxdecompiler_exception_handler *exception_handlers;
    size_t exception_handler_count;
    char **parameter_names;
    uint16_t *parameter_attributes;
    char **parameter_defaults;
    uint32_t parameter_begin;
    uint32_t owner_token;
    uint32_t property_token;
    uint16_t property_semantics;
    int local_reference;
} xdi_net_method;
typedef struct xdi_net_property {
    uint32_t token, owner_token, flags;
    char *name;
    xdi_net_signature signature;
    size_t getter, setter;
} xdi_net_property;
typedef struct xdi_net_class {
    xdi_net_generics generics;
    uint32_t generic_definition;
    uint32_t token, flags, extends_token, resolution_scope;
    int has_method_impl, is_framework_reference;
    int has_xml_reader_contract, is_collections_reference;
    char *name;
    uint32_t field_begin, field_end, method_begin, method_end;
    char *default_member;
} xdi_net_class;
typedef struct xdi_net_field {
    uint32_t token, owner_token, flags;
    char *name;
    xdi_net_type type;
} xdi_net_field;
typedef struct xdi_net_string {
    uint32_t offset;
    char *text;
    size_t size;
} xdi_net_string;
typedef struct xdi_net_program {
    uint8_t *data;
    size_t size;
    unsigned pointer_size;
    char *assembly_name;
    uint32_t entry_point_token;
    xdi_net_method *methods;
    size_t method_count, method_def_count;
    size_t *memberref_map;
    size_t memberref_count;
    xdi_net_class *types;
    size_t type_count, type_def_count, type_ref_count, type_spec_count;
    xdi_net_field *fields, *member_fields;
    size_t field_count;
    xdi_net_property *properties;
    size_t property_count;
    xdi_net_string *user_strings;
    size_t user_string_count;
    char **generic_names;
    size_t generic_count;
} xdi_net_program;
static uint16_t xdi_net_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t xdi_net_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void xdi_net_destroy(xdi_net_program *program);
static const char *xdi_net_type_name(const xdi_net_program *, uint32_t);
static size_t xdi_net_find_method(const xdi_net_program *, const char *);
static size_t xdi_net_resolve_token(const xdi_net_program *, uint32_t);
#endif
#endif
