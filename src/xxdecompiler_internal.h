/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_INTERNAL_H
#define XXDECOMPILER_INTERNAL_H
#include "xxdecompiler/xxdecompiler.h"
#include "xxdecompiler/xxdecompiler_python.h"
#include <xxbyte/xxbyte.h>
#include <stdarg.h>

#define XDC_METHOD_MAX_INSTRUCTIONS 1000000u

typedef struct xdc_buffer {
    char *data;
    size_t size, capacity, limit;
    xxdecompiler_status status;
} xdc_buffer;
void xdc_buffer_init(xdc_buffer *buffer, size_t limit);
void xdc_buffer_free(xdc_buffer *buffer);
bool xdc_append(xdc_buffer *buffer, const char *text);
bool xdc_append_n(xdc_buffer *buffer, const char *text, size_t size);
bool xdc_printf(xdc_buffer *buffer, const char *format, ...);
/* Allocated helpers use malloc; caller frees. All source identifiers are
 * deterministic and escaped, including keywords and obfuscated metadata. */
char *xdc_identifier(const char *name, xxdecompiler_language language);
char *xdc_type_name(xxdecompiler_type type, xxdecompiler_language language);
char *xdc_string_literal(const char *text, size_t size, xxdecompiler_language language);
char *xdc_parameter_name(const xxdecompiler_method *method, size_t index);
bool xdc_variable_annotation(xdc_buffer *out, const xxdecompiler_options *o, uint64_t entry, uint64_t pc,
                             const char *base, int64_t offset, uint64_t address);
bool xdc_call_annotation(xdc_buffer *out, const xxdecompiler_options *options, uint64_t address, bool slot);
bool xdc_method_declaration(xdc_buffer *buffer, const xxdecompiler_method *method);
xxdecompiler_status xdc_fail(xxdecompiler_result *result, xxdecompiler_status status, uint32_t offset, const char *format, ...);
const char *xdc_source_only_processor(xxdecompiler_family family);
xxdecompiler_options xdc_options(const xxdecompiler_options *options);
xxdecompiler_status xdc_decompile_dex(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_cil(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_jvm(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_python(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_scripts(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
/* Private method and symbol flags on file-backed WASM methods. */
#define XDC_WASM_MEMORY (1u << 25)
#define XDC_WASM_GLOBALS (1u << 26)
bool xdc_ebpf_input_count(const xxdecompiler_method *, size_t *);
xxdecompiler_status xdc_decompile_machines(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_x86(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_arm(const xxdecompiler_method *, const xxdecompiler_options *, xxdecompiler_result *);
xxdecompiler_status xdc_decompile_x86_listing(const xxdecompiler_method *, const xxdecompiler_native_instruction *, size_t, const xxdecompiler_options *,
                                              xxdecompiler_result *);
xxdecompiler_status xdc_decompile_arm_listing(const xxdecompiler_method *, const xxdecompiler_native_instruction *, size_t, const xxdecompiler_options *,
                                              xxdecompiler_result *);
typedef struct xdc_input_adapter {
    void *context;
    void (*destroy)(void *);
    size_t (*method_count)(const void *);
    const xxdecompiler_method *(*method_at)(const void *, size_t);
    size_t (*find_method)(const void *, const char *);
    size_t (*unit_count)(const void *);
    xxdecompiler_status (*get_unit)(const void *, size_t, xxdecompiler_unit_info *);
    xxdecompiler_status (*decompile_unit)(const void *, size_t, const xxdecompiler_unit_options *, xxdecompiler_unit_result *);
    xxdecompiler_status (*present_unit)(const void *, size_t, const xxdecompiler_unit_options *, const xxdecompiler_python_presentation *, xxdecompiler_unit_result *);
    xxdecompiler_status (*decompile_code)(const void *, size_t, const xxdecompiler_unit_options *, xxdecompiler_unit_result *);
} xdc_input_adapter;
xxdecompiler_status xdc_open_jvm(const uint8_t *, size_t, xdc_input_adapter *);
xxdecompiler_status xdc_open_python(const uint8_t *, size_t, xdc_input_adapter *);
xxdecompiler_status xdc_open_python_units(const uint8_t *, size_t, xdc_input_adapter *);
/* File metadata may identify a selected CIL method as a property accessor.
 * The bytecode-only API deliberately keeps ordinary method semantics. */
bool xdc_input_repeated_property(const xxdecompiler_program *, size_t, const xxdecompiler_options *);
xxdecompiler_status xdc_input_decompile_property(const xxdecompiler_program *, size_t, const xxdecompiler_options *, xxdecompiler_result *, bool *handled);
#endif
