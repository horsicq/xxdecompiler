/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include "xxdecompiler/xxdecompiler_source.h"
#include <xxfclib/strings/xx_string.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *xxdecompiler_version(void)
{
    return "0.3.0";
}
static const struct {
    xxdecompiler_family family;
    const char *name;
    const char *source_only; /* Processor name when a C source mode is required. */
} native_families[] = {
    {XXDECOMPILER_FAMILY_X86, "x86", NULL}, {XXDECOMPILER_FAMILY_ARM, "arm", NULL},
    {XXDECOMPILER_FAMILY_RISCV, "riscv", "RISC-V"}, {XXDECOMPILER_FAMILY_MIPS, "mips", "MIPS"},
    {XXDECOMPILER_FAMILY_M68K, "m68k", "Motorola 68000"}, {XXDECOMPILER_FAMILY_Z80, "z80", "Z80"},
    {XXDECOMPILER_FAMILY_AVR, "avr", "AVR"}, {XXDECOMPILER_FAMILY_MOS65XX, "mos65xx", "MOS 6502"},
    {XXDECOMPILER_FAMILY_MCS51, "mcs51", "Intel 8051"}, {XXDECOMPILER_FAMILY_PPC, "ppc", "PowerPC"},
    {XXDECOMPILER_FAMILY_SPARC, "sparc", "SPARC"}
};

const char *xdc_source_only_processor(xxdecompiler_family family)
{
    for (size_t i = 0; i < sizeof(native_families) / sizeof(*native_families); ++i)
        if (native_families[i].family == family) return native_families[i].source_only;
    return NULL;
}
const char *xxdecompiler_family_name(xxdecompiler_family family)
{
    for (size_t i = 0; i < sizeof(native_families) / sizeof(*native_families); ++i)
        if (native_families[i].family == family) return native_families[i].name;
    return xxbyte_family_name((xxbyte_family)family);
}
xxdecompiler_family xxdecompiler_family_from_name(const char *name)
{
    if (!name) return XXDECOMPILER_FAMILY_AUTO;
    for (size_t i = 0; i < sizeof(native_families) / sizeof(*native_families); ++i)
        if (!xx_str_icmp(name, native_families[i].name)) return native_families[i].family;
    /* Only the bytecode range through AVM2 shares numeric identifiers.
     * Higher values in this API name processors, not extra xxbyte formats. */
    const xxbyte_family bytecode = xxbyte_family_from_name(name);
    return bytecode <= XXBYTE_FAMILY_AVM2 ? (xxdecompiler_family)bytecode : XXDECOMPILER_FAMILY_AUTO;
}
xxdecompiler_language xxdecompiler_family_language(xxdecompiler_family family)
{
    if (family == XXDECOMPILER_FAMILY_X86 || family == XXDECOMPILER_FAMILY_ARM || family == XXDECOMPILER_FAMILY_M68K || family == XXDECOMPILER_FAMILY_Z80) return XXDECOMPILER_C;
    if (family == XXDECOMPILER_FAMILY_RISCV || family == XXDECOMPILER_FAMILY_MIPS || family == XXDECOMPILER_FAMILY_PPC || family == XXDECOMPILER_FAMILY_SPARC) return XXDECOMPILER_C;
    if (family == XXDECOMPILER_FAMILY_AVR || family == XXDECOMPILER_FAMILY_MOS65XX || family == XXDECOMPILER_FAMILY_MCS51) return XXDECOMPILER_C;
    static const xxdecompiler_language languages[] = {XXDECOMPILER_LANGUAGE_DEFAULT,
                                                      XXDECOMPILER_CSHARP,
                                                      XXDECOMPILER_JAVA,
                                                      XXDECOMPILER_JAVA,
                                                      XXDECOMPILER_PYTHON,
                                                      XXDECOMPILER_VISUAL_BASIC,
                                                      XXDECOMPILER_C,
                                                      XXDECOMPILER_C,
                                                      XXDECOMPILER_LUA,
                                                      XXDECOMPILER_LUA,
                                                      XXDECOMPILER_NSIS,
                                                      XXDECOMPILER_PASCAL,
                                                      XXDECOMPILER_SOLIDITY,
                                                      XXDECOMPILER_C,
                                                      XXDECOMPILER_RUBY,
                                                      XXDECOMPILER_ACTIONSCRIPT};
    return (unsigned)family < sizeof(languages) / sizeof(languages[0]) ? languages[family] : XXDECOMPILER_LANGUAGE_DEFAULT;
}
bool xxdecompiler_family_enabled(xxdecompiler_family family)
{
    switch (family) {
#if XXDECOMPILER_ENABLE_X86
        case XXDECOMPILER_FAMILY_X86: return true;
        /* Lifted into the x86-32 source pipeline. */
        case XXDECOMPILER_FAMILY_M68K:
        case XXDECOMPILER_FAMILY_Z80: return true;
        case XXDECOMPILER_FAMILY_AVR:
        case XXDECOMPILER_FAMILY_MOS65XX:
        case XXDECOMPILER_FAMILY_MCS51: return true;
#endif
#if XXDECOMPILER_ENABLE_ARM
        case XXDECOMPILER_FAMILY_ARM: return true;
        case XXDECOMPILER_FAMILY_RISCV:
        case XXDECOMPILER_FAMILY_MIPS:
        case XXDECOMPILER_FAMILY_PPC:
        case XXDECOMPILER_FAMILY_SPARC: return true;
#endif
#if XXDECOMPILER_ENABLE_DEX
        case XXDECOMPILER_FAMILY_DEX: return xxbyte_family_enabled((xxbyte_family)family) != 0;
#endif
#if XXDECOMPILER_ENABLE_DOTNET
        case XXDECOMPILER_FAMILY_DOTNET: return xxbyte_family_enabled((xxbyte_family)family) != 0;
#endif
#if XXDECOMPILER_ENABLE_JAVA
        case XXDECOMPILER_FAMILY_JAVA: return xxbyte_family_enabled((xxbyte_family)family) != 0;
#endif
#if XXDECOMPILER_ENABLE_PYTHON
        case XXDECOMPILER_FAMILY_PYTHON: return xxbyte_family_enabled((xxbyte_family)family) != 0;
#endif
#if XXDECOMPILER_ENABLE_SCRIPTS
        case XXDECOMPILER_FAMILY_VB:
        case XXDECOMPILER_FAMILY_LUA:
        case XXDECOMPILER_FAMILY_LUAJIT:
        case XXDECOMPILER_FAMILY_NSIS:
        case XXDECOMPILER_FAMILY_IFPS:
        case XXDECOMPILER_FAMILY_YARV:
        case XXDECOMPILER_FAMILY_AVM2: return xxbyte_family_enabled((xxbyte_family)family) != 0;
#endif
#if XXDECOMPILER_ENABLE_MACHINES
        case XXDECOMPILER_FAMILY_WASM:
        case XXDECOMPILER_FAMILY_EBPF:
        case XXDECOMPILER_FAMILY_EVM:
        case XXDECOMPILER_FAMILY_EBC: return xxbyte_family_enabled((xxbyte_family)family) != 0;
#endif
        default: return false;
    }
}
const char *xxdecompiler_status_string(xxdecompiler_status status)
{
    switch (status) {
        case XXDECOMPILER_OK: return "success";
        case XXDECOMPILER_INVALID_ARGUMENT: return "invalid argument";
        case XXDECOMPILER_INVALID_IMAGE: return "invalid bytecode or metadata";
        case XXDECOMPILER_UNSUPPORTED: return "unsupported construct";
        case XXDECOMPILER_LIMIT_REACHED: return "resource limit reached";
        case XXDECOMPILER_OUT_OF_MEMORY: return "out of memory";
        case XXDECOMPILER_IO_ERROR: return "I/O error";
        default: return "unknown status";
    }
}
xxdecompiler_status xdc_fail(xxdecompiler_result *result, xxdecompiler_status status, uint32_t offset, const char *format, ...)
{
    if (result) {
        va_list args;
        result->status = status;
        result->byte_offset = offset;
        va_start(args, format);
        (void)vsnprintf(result->diagnostic, sizeof(result->diagnostic), format, args);
        va_end(args);
    }
    return status;
}
xxdecompiler_options xdc_options(const xxdecompiler_options *options)
{
    xxdecompiler_options result = {.max_instructions = 100000, .max_blocks = 4096, .max_output_bytes = 16u * 1024u * 1024u};
    if (options) {
        if (options->max_instructions) result.max_instructions = options->max_instructions;
        if (options->max_blocks) result.max_blocks = options->max_blocks;
        if (options->max_output_bytes) result.max_output_bytes = options->max_output_bytes;
        result.syntax = options->syntax;
        result.native_abi = options->native_abi;
        result.assembly_fallback = options->assembly_fallback;
        result.prototypes = options->prototypes;
    }
    return result;
}
void xxdecompiler_result_free(xxdecompiler_result *result)
{
    if (!result) return;
    free(result->source);
    free(result->value_resolutions);
    free(result->source_value_resolutions);
    free(result->source_inferred_signature);
    free(result->source_inferred_callees);
    memset(result, 0, sizeof(*result));
}
#if XXDECOMPILER_ENABLE_X86 || XXDECOMPILER_ENABLE_ARM
/* A native method in a source syntax: the shared backend with inferred
 * signature and callees, the C object model, and the selected ABI. */
static xxdecompiler_status xdc_decompile_native_source(const xxdecompiler_method *m, const xxdecompiler_options *limits, xxdecompiler_result *result)
{
    xxdecompiler_source_function f;
    bool x86 = m->family == XXDECOMPILER_FAMILY_X86, microsoft = limits->native_abi == XXDECOMPILER_NATIVE_ABI_MICROSOFT;
    memset(&f, 0, sizeof(f));
    if (limits->native_abi > XXDECOMPILER_NATIVE_ABI_MICROSOFT) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown native ABI");
    if (x86 && m->mode == 16) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "source syntaxes require 32-bit or 64-bit x86 code");
    if (!x86 && microsoft) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "the Microsoft ABI applies to x86 code");
    f.family = m->family;
    f.mode = x86 ? (m->mode == 32 ? XXDECOMPILER_X86_32 : XXDECOMPILER_X86_64)
                 : (m->mode == 16   ? XXDECOMPILER_ARM_THUMB
                    : m->mode == 64 ? XXDECOMPILER_ARM_64
                                    : XXDECOMPILER_ARM_32);
    f.code = m->code;
    f.code_size = m->code_size;
    f.address = m->address;
    f.name = m->name && *m->name ? m->name : "decompiled";
    f.infer_unknown_callees = true;
    f.c_object_model = true;
    /* A raw dump needs no recovered signature: every register is an input. */
    f.raw_pcode = limits->syntax == XXDECOMPILER_SYNTAX_RAW_PCODE;
    f.infer_signature = !f.raw_pcode;
    f.dialect = limits->syntax == XXDECOMPILER_SYNTAX_C ? XXDECOMPILER_SOURCE_EXECUTABLE : XXDECOMPILER_SOURCE_DISPLAY;
    xxdecompiler_type_graph *types = NULL;
    if (x86 && m->mode == 32) {
        /* Inferred x86-32 stack formals are typed objects: supply the target's
         * integer types (Ghidra's names; the syntax chooses the spelling). */
        static const char *const names[8] = {"uint1", "uint2", "uint4", "uint8", "int1", "int2", "int4", "int8"};
        xxdecompiler_type_target target = {4, 4, true, 16u * 1024u * 1024u, 16};
        types = xxdecompiler_types_create(&target, 64, 64);
        for (unsigned i = 0; types && i < 8; i++) {
            unsigned bytes = 1u << (i & 3);
            xxdecompiler_type_scalar scalar = {XXDECOMPILER_TYPE_NODE_INTEGER, bytes * 8, i >= 4, bytes, bytes > 4 ? 4 : bytes, XXDECOMPILER_FLOAT_NONE};
            if (!xxdecompiler_types_add_scalar(types, names[i], scalar)) {
                xxdecompiler_types_free(types);
                types = NULL;
            }
        }
        if (!types || !xxdecompiler_types_finalize(types, 100000)) {
            xxdecompiler_types_free(types);
            return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "native type graph");
        }
        f.types = types;
        f.abi = microsoft ? XXDECOMPILER_SOURCE_ABI_X86_MSVC : XXDECOMPILER_SOURCE_ABI_X86_CDECL;
    } else if (x86) {
        f.abi = microsoft ? XXDECOMPILER_SOURCE_ABI_X64_WINDOWS : XXDECOMPILER_SOURCE_ABI_X64_SYSV;
        f.redzone_bytes = microsoft ? 0 : 128;
    }
    xxdecompiler_status status = xxdecompiler_decompile_source_function(&f, limits, result);
    xxdecompiler_types_free(types);
    return status;
}
#endif
xxdecompiler_status xxdecompiler_decompile_method(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    xxdecompiler_options limits = xdc_options(options);
    xxdecompiler_status status;
    xxdecompiler_method normalized;
    size_t i;
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!method || !method->name || !method->code || !method->code_size || (method->parameter_count && !method->parameters) || method->parameter_count > 1024 ||
        method->local_count > 65536 || method->code_size > UINT32_MAX)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid method view");
    normalized = *method;
    const char *processor = xdc_source_only_processor(normalized.family);
    if (processor)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "%s code needs a C mode. Use xxdecompiler_decompile_source_function.", processor);
    if (normalized.family == XXDECOMPILER_FAMILY_AUTO) {
        if (normalized.language == XXDECOMPILER_JAVA) normalized.family = XXDECOMPILER_FAMILY_DEX;
        else if (normalized.language == XXDECOMPILER_CSHARP) normalized.family = XXDECOMPILER_FAMILY_DOTNET;
        else return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "specify the bytecode family");
    }
    if (limits.syntax > XXDECOMPILER_SYNTAX_ILSPY) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown output syntax");
    if (limits.syntax == XXDECOMPILER_SYNTAX_ILSPY && normalized.family != XXDECOMPILER_FAMILY_DOTNET)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "ILSpy syntax requires .NET bytecode");
    if (!xxdecompiler_family_enabled(normalized.family)) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "this bytecode backend is disabled or unknown");
    if (normalized.language == XXDECOMPILER_LANGUAGE_DEFAULT) normalized.language = xxdecompiler_family_language(normalized.family);
    if (normalized.language != xxdecompiler_family_language(normalized.family))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "output language does not match bytecode family");
    if (!normalized.owner) normalized.owner = "Decompiled";
    if (normalized.family == XXDECOMPILER_FAMILY_X86 || normalized.family == XXDECOMPILER_FAMILY_ARM) {
        if (!normalized.mode) normalized.mode = normalized.family == XXDECOMPILER_FAMILY_X86 ? 64 : 32;
        if (normalized.mode != 16 && normalized.mode != 32 && normalized.mode != 64)
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported native decode mode");
        if (normalized.parameter_count || normalized.local_count || normalized.decode_context)
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "native pseudo-C uses CPU state, without typed parameters, locals or decode context");
    } else {
        if (!normalized.mode) normalized.mode = xxbyte_default_mode((xxbyte_family)normalized.family);
        if (xxbyte_check_mode((xxbyte_family)normalized.family, normalized.mode) != XXBYTE_STATUS_OK)
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported bytecode decode mode");
    }
    if (normalized.family != XXDECOMPILER_FAMILY_X86 && normalized.family != XXDECOMPILER_FAMILY_ARM && limits.syntax != XXDECOMPILER_SYNTAX_DEFAULT &&
        limits.syntax != XXDECOMPILER_SYNTAX_ILSPY)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "this output syntax requires native code");
    if (normalized.family == XXDECOMPILER_FAMILY_DOTNET && limits.syntax == XXDECOMPILER_SYNTAX_DEFAULT) {
        /* Keep legacy C# output stable; metadata-aware presentation is opt in. */
        normalized.flags &= ~(XXDECOMPILER_METHOD_NAMED_PARAMETERS | XXDECOMPILER_METHOD_ACCESS_MASK);
        normalized.parameter_metadata = NULL;
    }
    method = &normalized;
    if (method->local_count && !method->locals && (method->family == XXDECOMPILER_FAMILY_DEX || method->family == XXDECOMPILER_FAMILY_DOTNET))
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "missing local variable types");
    if (limits.max_instructions > XDC_METHOD_MAX_INSTRUCTIONS || limits.max_blocks > 65536 || limits.max_output_bytes > 256u * 1024u * 1024u)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
    if ((method->flags & (XXDECOMPILER_METHOD_CONSTRUCTOR | XXDECOMPILER_METHOD_UNSUPPORTED)) &&
        (!strcmp(method->name, "<clinit>") || !strcmp(method->name, ".cctor")))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "static initializer semantics are unsupported");
    if (method->flags & XXDECOMPILER_METHOD_CONSTRUCTOR)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "constructor semantics are unsupported");
    if ((method->flags & XXDECOMPILER_METHOD_EXCEPTION_HANDLERS) && limits.syntax != XXDECOMPILER_SYNTAX_ILSPY) {
        if (method->family == XXDECOMPILER_FAMILY_DOTNET && method->exception_handler_count && method->exception_handlers &&
            !(method->flags & XXDECOMPILER_METHOD_UNSUPPORTED))
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "CIL exception handlers require --syntax ilspy");
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "exception handlers are unsupported in this syntax");
    }
    if ((method->flags & XXDECOMPILER_METHOD_EXCEPTION_HANDLERS) &&
        (method->family != XXDECOMPILER_FAMILY_DOTNET || !method->exception_handler_count || !method->exception_handlers))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "exception handlers require complete CIL clause metadata");
    if (method->exception_handler_count &&
        (method->family != XXDECOMPILER_FAMILY_DOTNET || !method->exception_handlers || !(method->flags & XXDECOMPILER_METHOD_EXCEPTION_HANDLERS)))
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid CIL exception clause metadata");
    if ((unsigned)method->return_type.kind >= XXDECOMPILER_TYPE_UNSUPPORTED)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported return type %s", method->return_type.name ? method->return_type.name : "(unnamed)");
    for (i = 0; i < method->parameter_count; ++i)
        if (method->parameters[i].type.kind == XXDECOMPILER_TYPE_VOID || (unsigned)method->parameters[i].type.kind >= XXDECOMPILER_TYPE_UNSUPPORTED)
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported parameter type %s at index %zu",
                            method->parameters[i].type.name ? method->parameters[i].type.name : "(unnamed)", i);
    for (i = 0; method->locals && i < method->local_count; ++i)
        if (method->locals[i].kind == XXDECOMPILER_TYPE_VOID || (unsigned)method->locals[i].kind >= XXDECOMPILER_TYPE_UNSUPPORTED)
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported local type %s at index %zu",
                            method->locals[i].name ? method->locals[i].name : "(unnamed)", i);
    if (method->flags & XXDECOMPILER_METHOD_UNSUPPORTED)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "method has unsupported metadata");
#if XXDECOMPILER_ENABLE_X86 || XXDECOMPILER_ENABLE_ARM
    if ((method->family == XXDECOMPILER_FAMILY_X86 || method->family == XXDECOMPILER_FAMILY_ARM) && limits.syntax != XXDECOMPILER_SYNTAX_DEFAULT &&
        limits.syntax != XXDECOMPILER_SYNTAX_CPU_STATE)
        return xdc_decompile_native_source(method, &limits, result);
#endif
    switch (method->family) {
#if XXDECOMPILER_ENABLE_X86
        case XXDECOMPILER_FAMILY_X86: status = xdc_decompile_x86(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_ARM
        case XXDECOMPILER_FAMILY_ARM: status = xdc_decompile_arm(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_DEX
        case XXDECOMPILER_FAMILY_DEX: status = xdc_decompile_dex(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_DOTNET
        case XXDECOMPILER_FAMILY_DOTNET: status = xdc_decompile_cil(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_JAVA
        case XXDECOMPILER_FAMILY_JAVA: status = xdc_decompile_jvm(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_PYTHON
        case XXDECOMPILER_FAMILY_PYTHON: status = xdc_decompile_python(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_SCRIPTS
        case XXDECOMPILER_FAMILY_VB:
        case XXDECOMPILER_FAMILY_LUA:
        case XXDECOMPILER_FAMILY_LUAJIT:
        case XXDECOMPILER_FAMILY_NSIS:
        case XXDECOMPILER_FAMILY_IFPS:
        case XXDECOMPILER_FAMILY_YARV:
        case XXDECOMPILER_FAMILY_AVM2: status = xdc_decompile_scripts(method, &limits, result); break;
#endif
#if XXDECOMPILER_ENABLE_MACHINES
        case XXDECOMPILER_FAMILY_WASM:
        case XXDECOMPILER_FAMILY_EBPF:
        case XXDECOMPILER_FAMILY_EVM:
        case XXDECOMPILER_FAMILY_EBC: status = xdc_decompile_machines(method, &limits, result); break;
#endif
        default: status = xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "this bytecode backend is disabled"); break;
    }
    result->status = status;
    if (status != XXDECOMPILER_OK) {
        free(result->source);
        result->source = NULL;
        result->source_size = 0;
    } else if (!result->source) return xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, 0, "backend returned no source");
    return status;
}
xxdecompiler_status xxdecompiler_decompile(const xxdecompiler_program *program, size_t index, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    const xxdecompiler_method *method = xxdecompiler_method_at(program, index);
    if (!method) {
        if (result) memset(result, 0, sizeof(*result));
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "method index is out of range");
    }
    {
        bool handled = false;
        xxdecompiler_status status = xdc_input_decompile_property(program, index, options, result, &handled);
        if (handled) return status;
    }
    if (!method->code || !method->code_size) {
        if (result) memset(result, 0, sizeof(*result));
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "method has no bytecode body");
    }
    return xxdecompiler_decompile_method(method, options, result);
}

void xdc_buffer_init(xdc_buffer *buffer, size_t limit)
{
    memset(buffer, 0, sizeof(*buffer));
    buffer->limit = limit;
}
void xdc_buffer_free(xdc_buffer *buffer)
{
    free(buffer->data);
    memset(buffer, 0, sizeof(*buffer));
}
bool xdc_append_n(xdc_buffer *buffer, const char *text, size_t size)
{
    size_t capacity, need;
    char *data;
    if (buffer->status != XXDECOMPILER_OK) return false;
    if ((!text && size) || buffer->size > buffer->limit || size > buffer->limit - buffer->size || size > SIZE_MAX - buffer->size - 1) {
        buffer->status = XXDECOMPILER_LIMIT_REACHED;
        return false;
    }
    need = buffer->size + size + 1;
    if (need > buffer->capacity) {
        capacity = buffer->capacity ? buffer->capacity : 256;
        while (capacity < need) {
            if (capacity > SIZE_MAX / 2) {
                capacity = need;
                break;
            }
            capacity *= 2;
        }
        if (buffer->limit < SIZE_MAX && capacity > buffer->limit + 1) capacity = buffer->limit + 1;
        data = (char *)realloc(buffer->data, capacity);
        if (!data) {
            buffer->status = XXDECOMPILER_OUT_OF_MEMORY;
            return false;
        }
        buffer->data = data;
        buffer->capacity = capacity;
    }
    if (size) memcpy(buffer->data + buffer->size, text, size);
    buffer->size += size;
    buffer->data[buffer->size] = 0;
    return true;
}
bool xdc_append(xdc_buffer *buffer, const char *text)
{
    return text && xdc_append_n(buffer, text, strlen(text));
}
bool xdc_printf(xdc_buffer *buffer, const char *format, ...)
{
    va_list args, copy;
    int count;
    char local[256], *text = local;
    bool okay;
    if (buffer->status != XXDECOMPILER_OK) return false;
    va_start(args, format);
    va_copy(copy, args);
    count = vsnprintf(local, sizeof(local), format, args);
    va_end(args);
    if (count < 0) {
        va_end(copy);
        buffer->status = XXDECOMPILER_INVALID_IMAGE;
        return false;
    }
    if ((size_t)count >= sizeof(local)) {
        if ((size_t)count > buffer->limit - buffer->size) {
            va_end(copy);
            buffer->status = XXDECOMPILER_LIMIT_REACHED;
            return false;
        }
        text = (char *)malloc((size_t)count + 1);
        if (!text) {
            va_end(copy);
            buffer->status = XXDECOMPILER_OUT_OF_MEMORY;
            return false;
        }
        (void)vsnprintf(text, (size_t)count + 1, format, copy);
    }
    va_end(copy);
    okay = xdc_append_n(buffer, text, (size_t)count);
    if (text != local) free(text);
    return okay;
}
static bool xdc_keyword(const char *name, xxdecompiler_language language)
{
    const char *words, *p;
    size_t length = strlen(name);
    bool folded = false;
    /* Contextual words such as Java 'value' and C# 'get' remain identifiers. */
    switch (language) {
        case XXDECOMPILER_JAVA:
            words =
                "abstract assert boolean break byte case catch char class const continue default do double else enum extends final finally float for goto if implements "
                "import instanceof int interface long native new package private protected public return short static strictfp super switch synchronized this throw "
                "throws transient try void volatile while true false null _";
            break;
        case XXDECOMPILER_CSHARP:
            words =
                "abstract as base bool break byte case catch char checked class const continue decimal default delegate do double else enum event explicit extern false "
                "finally fixed float for foreach goto if implicit in int interface internal is lock long namespace new null object operator out override params private "
                "protected public readonly ref return sbyte sealed short sizeof stackalloc static string struct switch this throw true try typeof uint ulong unchecked "
                "unsafe ushort using virtual void volatile while";
            break;
        case XXDECOMPILER_PYTHON:
            words =
                "False None True and as assert async await break class continue def del elif else except finally for from global if import in is lambda nonlocal not or "
                "pass raise return try while with yield";
            break;
        case XXDECOMPILER_C:
            words =
                "auto break case char const continue default do double else enum extern float for goto if inline int long register restrict return short signed sizeof "
                "static struct switch typedef union unsigned void volatile while _Alignas _Alignof _Atomic _Bool _Complex _Generic _Imaginary _Noreturn _Static_assert "
                "_Thread_local";
            break;
        case XXDECOMPILER_LUA: words = "and break do else elseif end false for function goto if in local nil not or repeat return then true until while"; break;
        case XXDECOMPILER_RUBY:
            words =
                "BEGIN END alias and begin break case class def defined do else elsif end ensure false for if in module next nil not or redo rescue retry return self "
                "super then true undef unless until when while yield";
            break;
        case XXDECOMPILER_VISUAL_BASIC:
            words =
                "addhandler addressof alias and andalso as boolean byref byte byval call case catch cbool cbyte cchar cdate cdbl cdec char cint class clng cobj const "
                "continue csbyte cshort csng cstr ctype cuint culng cushort date decimal declare default delegate dim directcast do double each else elseif end endif "
                "enum erase error event exit false finally for friend function get gettype global gosub goto handles if implements imports in inherits integer interface "
                "is isnot let lib like long loop me mod module mustinherit mustoverride mybase myclass namespace narrowing new next not nothing notinheritable "
                "notoverridable object of on operator option optional or orelse overloads overridable overrides paramarray partial private property protected public "
                "raiseevent readonly redim rem removehandler resume return sbyte select set shadows shared short single static step stop string structure sub synclock "
                "then throw to true try trycast typeof uinteger ulong ushort using variant wend when while widening with withevents writeonly xor";
            folded = true;
            break;
        case XXDECOMPILER_PASCAL:
            words =
                "and array as asm begin case class const constructor destructor div do downto else end except exports file finalization finally for function goto if "
                "implementation in inherited initialization interface is label library mod nil not object of on operator or packed procedure program property raise "
                "record repeat set shl shr string then threadvar to try type unit until uses var while with xor";
            folded = true;
            break;
        case XXDECOMPILER_SOLIDITY:
            words =
                "abstract address anonymous as assembly bool break bytes calldata case catch constant constructor continue contract default delete do else emit enum "
                "event external fallback false final for function if immutable import in indexed interface internal is library mapping memory modifier new override "
                "payable pragma private public pure receive return returns revert storage string struct super switch this throw true try type uint unchecked using var "
                "view virtual while";
            break;
        default:
            words =
                "break case catch class const continue default delete do else enum extends false final finally for function if implements import in instanceof interface "
                "internal is namespace native new null package private protected public return static super switch this throw true try typeof use var void while with";
            break;
    }
    for (p = words; *p;) {
        const char *end = p;
        size_t i;
        while (*end && *end != ' ') ++end;
        if ((size_t)(end - p) == length) {
            for (i = 0; i < length; ++i) {
                unsigned char a = (unsigned char)name[i], b = (unsigned char)p[i];
                if (folded && a >= 'A' && a <= 'Z') a = (unsigned char)(a + 32);
                if (a != b) break;
            }
            if (i == length) return true;
        }
        p = *end ? end + 1 : end;
    }
    return false;
}
static bool xdc_letter(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
char *xdc_identifier(const char *name, xxdecompiler_language language)
{
    size_t i, size;
    bool valid;
    xdc_buffer buffer;
    if (!name) name = "";
    size = strlen(name);
    if (size > 65536) return NULL;
    valid = size && (xdc_letter((unsigned char)name[0]) || (language == XXDECOMPILER_JAVA && name[0] == '$'));
    for (i = 1; valid && i < size; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!xdc_letter(c) && !(c >= '0' && c <= '9') && !(language == XXDECOMPILER_JAVA && c == '$')) valid = false;
    }
    if (xdc_keyword(name, language) || !strncmp(name, "__xdc_", 6)) valid = false;
    xdc_buffer_init(&buffer, 2 * 65536 + 32);
    if (valid) xdc_append_n(&buffer, name, size);
    else {
        xdc_append(&buffer, "__xdc_");
        if (!size) xdc_append(&buffer, "empty");
        for (i = 0; i < size; ++i) xdc_printf(&buffer, "%02x", (unsigned char)name[i]);
    }
    if (buffer.status) {
        xdc_buffer_free(&buffer);
        return NULL;
    }
    return buffer.data;
}
char *xdc_type_name(xxdecompiler_type type, xxdecompiler_language language)
{
    static const char *const java[] = {"void", "boolean", "byte",  "byte",   "short",  "char",   "int",     "int",
                                       "long", "long",    "float", "double", "String", "Object", "Object[]"};
    static const char *const cs[] = {"void", "bool",  "sbyte", "byte",   "short",  "ushort", "int",     "uint",
                                     "long", "ulong", "float", "double", "string", "object", "object[]"};
    const char *name, *start, *end;
    xdc_buffer buffer;
    if ((unsigned)type.kind >= XXDECOMPILER_TYPE_UNSUPPORTED) return NULL;
    name = language == XXDECOMPILER_JAVA ? java[type.kind] : cs[type.kind];
    if (language == XXDECOMPILER_CSHARP && type.kind == XXDECOMPILER_TYPE_U2 && type.name && !strcmp(type.name, "char")) name = "char";
    if ((type.kind != XXDECOMPILER_TYPE_OBJECT && type.kind != XXDECOMPILER_TYPE_ARRAY) || !type.name || !*type.name) {
        size_t size = strlen(name) + 1;
        char *copy = (char *)malloc(size);
        if (copy) memcpy(copy, name, size);
        return copy;
    }
    name = type.name;
    xdc_buffer_init(&buffer, 256u * 1024u);
    start = name;
    while (*start) {
        char *part, *escaped;
        size_t length;
        if (*start == '[') {
            if (start[1] != ']') {
                xdc_buffer_free(&buffer);
                return NULL;
            }
            xdc_append(&buffer, "[]");
            start += 2;
            continue;
        }
        end = start;
        while (*end && *end != '.' && *end != '+' && *end != '[') ++end;
        length = (size_t)(end - start);
        if (!length || length > 65536) {
            xdc_buffer_free(&buffer);
            return NULL;
        }
        part = (char *)malloc(length + 1);
        if (!part) {
            xdc_buffer_free(&buffer);
            return NULL;
        }
        memcpy(part, start, length);
        part[length] = 0;
        /* Metadata uses C# aliases for both primitive call owners and
         * signatures. Qualified user types still escape each component. */
        if (start == name && (*end == '[' || !*end) &&
            (type.kind == XXDECOMPILER_TYPE_ARRAY || (language == XXDECOMPILER_CSHARP && !*end)) &&
            (!strcmp(part, "int") || !strcmp(part, "long") || !strcmp(part, "float") || !strcmp(part, "double") || !strcmp(part, "boolean") || !strcmp(part, "bool") ||
             !strcmp(part, "byte") || !strcmp(part, "sbyte") || !strcmp(part, "short") || !strcmp(part, "char") || !strcmp(part, "ushort") || !strcmp(part, "uint") ||
             !strcmp(part, "ulong") || !strcmp(part, "string") || !strcmp(part, "object")))
            escaped = part;
        else {
            escaped = xdc_identifier(part, language);
            free(part);
        }
        if (!escaped) {
            xdc_buffer_free(&buffer);
            return NULL;
        }
        xdc_append(&buffer, escaped);
        free(escaped);
        if (*end == '.' || *end == '+') {
            xdc_append(&buffer, ".");
            start = end + 1;
        } else start = end;
    }
    if (buffer.status) {
        xdc_buffer_free(&buffer);
        return NULL;
    }
    return buffer.data;
}
char *xdc_string_literal(const char *text, size_t size, xxdecompiler_language language)
{
    xdc_buffer buffer;
    size_t i = 0;
    if ((!text && size) || size > 16u * 1024u * 1024u) return NULL;
    xdc_buffer_init(&buffer, 8u * (size + 1) + 16);
    xdc_append(&buffer, "\"");
    while (i < size) {
        unsigned char c = (unsigned char)text[i++];
        uint32_t code = c;
        unsigned extra = 0, j;
        if (c == '"' || c == '\\') {
            xdc_printf(&buffer, "\\%c", c);
            continue;
        }
        if (c == '\n') {
            xdc_append(&buffer, "\\n");
            continue;
        }
        if (c == '\r') {
            xdc_append(&buffer, "\\r");
            continue;
        }
        if (c == '\t') {
            xdc_append(&buffer, "\\t");
            continue;
        }
        if (c == '\b') {
            xdc_append(&buffer, "\\b");
            continue;
        }
        if (c == '\f') {
            xdc_append(&buffer, "\\f");
            continue;
        }
        if (c < 32 || c == 127) {
            if (language == XXDECOMPILER_JAVA) xdc_printf(&buffer, "\\%03o", c);
            else xdc_printf(&buffer, "\\u%04x", c);
            continue;
        }
        if (c >= 0x80) {
            if ((c & 0xe0) == 0xc0) {
                extra = 1;
                code = c & 31;
            } else if ((c & 0xf0) == 0xe0) {
                extra = 2;
                code = c & 15;
            } else if ((c & 0xf8) == 0xf0) {
                extra = 3;
                code = c & 7;
            } else {
                xdc_buffer_free(&buffer);
                return NULL;
            }
            if (extra > size - i) {
                xdc_buffer_free(&buffer);
                return NULL;
            }
            for (j = 0; j < extra; ++j) {
                unsigned char next = (unsigned char)text[i++];
                if ((next & 0xc0) != 0x80) {
                    xdc_buffer_free(&buffer);
                    return NULL;
                }
                code = (code << 6) | (next & 63);
            }
            if (code > 0x10ffff || (extra == 1 && code < 0x80 && code != 0) || (extra == 2 && code < 0x800) || (extra == 3 && code < 0x10000)) {
                xdc_buffer_free(&buffer);
                return NULL;
            }
            if (!code && language == XXDECOMPILER_JAVA) xdc_append(&buffer, "\\000");
            else if (code <= 0xffff) xdc_printf(&buffer, "\\u%04x", code);
            else {
                code -= 0x10000;
                xdc_printf(&buffer, "\\u%04x\\u%04x", 0xd800u + (code >> 10), 0xdc00u + (code & 1023));
            }
        } else xdc_printf(&buffer, "%c", c);
    }
    xdc_append(&buffer, "\"");
    if (buffer.status) {
        xdc_buffer_free(&buffer);
        return NULL;
    }
    return buffer.data;
}
char *xdc_parameter_name(const xxdecompiler_method *method, size_t index)
{
    char fallback[32];
    const char *name = NULL;
    if ((method->flags & XXDECOMPILER_METHOD_NAMED_PARAMETERS) && method->parameters) name = method->parameters[index].name;
    if (!name || !*name) {
        (void)snprintf(fallback, sizeof(fallback), "arg%zu", index);
        name = fallback;
    }
    return xdc_identifier(name, method->language);
}
bool xdc_method_declaration(xdc_buffer *buffer, const xxdecompiler_method *method)
{
    char *name = xdc_identifier(method->name, method->language);
    char *type = xdc_type_name(method->return_type, method->language);
    size_t i;
    if (!name || !type) {
        free(name);
        free(type);
        buffer->status = XXDECOMPILER_OUT_OF_MEMORY;
        return false;
    }
    {
        static const char *const access[] = {"public", "private", "private protected", "internal", "protected", "protected internal", "public", "public"};
        unsigned member_access = (method->flags & XXDECOMPILER_METHOD_ACCESS_MASK) >> XXDECOMPILER_METHOD_ACCESS_SHIFT;
        xdc_printf(buffer, "%s %s%s %s(", access[member_access], method->flags & XXDECOMPILER_METHOD_STATIC ? "static " : "", type, name);
    }
    free(name);
    free(type);
    for (i = 0; i < method->parameter_count; ++i) {
        type = xdc_type_name(method->parameters[i].type, method->language);
        if (!type) {
            buffer->status = XXDECOMPILER_OUT_OF_MEMORY;
            return false;
        }
        name = xdc_parameter_name(method, i);
        if (!name) {
            free(type);
            buffer->status = XXDECOMPILER_OUT_OF_MEMORY;
            return false;
        }
        if (i) xdc_append(buffer, ", ");
        if (method->language == XXDECOMPILER_CSHARP && method->parameter_metadata) {
            const xxdecompiler_parameter_metadata *metadata = method->parameter_metadata + i;
            if (metadata->attributes & 0x10) xdc_append(buffer, "[System.Runtime.InteropServices.Optional] ");
            if (metadata->attributes & 0x1000) {
                if (!metadata->default_literal) {
                    free(type);
                    free(name);
                    buffer->status = XXDECOMPILER_UNSUPPORTED;
                    return false;
                }
                xdc_printf(buffer, "[System.Runtime.InteropServices.DefaultParameterValue(%s)] ", metadata->default_literal);
            }
        }
        xdc_printf(buffer, "%s %s", type, name);
        free(name);
        free(type);
    }
    if (!xdc_append(buffer, ")")) return false;
    if (method->language == XXDECOMPILER_JAVA && method->declared_exception_count) {
        if (!method->declared_exceptions || method->declared_exception_count > UINT16_MAX) {
            buffer->status = XXDECOMPILER_INVALID_ARGUMENT;
            return false;
        }
        for (i = 0; i < method->declared_exception_count; ++i) {
            xxdecompiler_type exception = {XXDECOMPILER_TYPE_OBJECT, method->declared_exceptions[i]};
            bool ok;
            if (!exception.name || !*exception.name || strchr(exception.name, '[') ||
                !(type = xdc_type_name(exception, XXDECOMPILER_JAVA))) {
                buffer->status = XXDECOMPILER_UNSUPPORTED;
                return false;
            }
            ok = xdc_append(buffer, i ? ", " : " throws ") && xdc_append(buffer, type);
            free(type);
            if (!ok) return false;
        }
    }
    return true;
}

xxdecompiler_status xxdecompiler_decompile_native_function(xxdecompiler_family family, uint32_t mode, const char *name,
                                                           const xxdecompiler_native_instruction *instructions, size_t instruction_count,
                                                           const xxdecompiler_options *options, xxdecompiler_result *result)
{
    xxdecompiler_options limits = xdc_options(options);
    xxdecompiler_method method;
    size_t i;
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!name || !instructions || !instruction_count) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid native instruction listing");
    if (limits.syntax > XXDECOMPILER_SYNTAX_ILSPY) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown output syntax");
    if (limits.syntax == XXDECOMPILER_SYNTAX_ILSPY) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "ILSpy syntax requires .NET bytecode");
    if (instruction_count > limits.max_instructions || instruction_count > UINT32_MAX)
        return xdc_fail(result, XXDECOMPILER_LIMIT_REACHED, 0, "native instruction limit exceeded");
    for (i = 0; i < instruction_count; ++i) {
        const xxdecompiler_native_instruction *v = instructions + i;
        if (!v->code || !v->code_size || v->code_size > 15 || v->address > UINT64_MAX - v->code_size ||
            (i && instructions[i - 1].address + instructions[i - 1].code_size > v->address))
            return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, (uint32_t)i, "native listing must contain ordered, non-overlapping complete instructions");
    }
    memset(&method, 0, sizeof(method));
    method.family = family;
    method.mode = mode;
    method.name = name;
    method.language = XXDECOMPILER_C;
    switch (family) {
#if XXDECOMPILER_ENABLE_X86
        case XXDECOMPILER_FAMILY_X86: return xdc_decompile_x86_listing(&method, instructions, instruction_count, &limits, result);
#endif
#if XXDECOMPILER_ENABLE_ARM
        case XXDECOMPILER_FAMILY_ARM: return xdc_decompile_arm_listing(&method, instructions, instruction_count, &limits, result);
#endif
        default: return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "native family is unavailable");
    }
}
