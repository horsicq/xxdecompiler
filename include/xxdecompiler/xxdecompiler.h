/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_H
#define XXDECOMPILER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum xxdecompiler_status {
    XXDECOMPILER_OK = 0,
    XXDECOMPILER_INVALID_ARGUMENT,
    XXDECOMPILER_INVALID_IMAGE,
    XXDECOMPILER_UNSUPPORTED,
    XXDECOMPILER_LIMIT_REACHED,
    XXDECOMPILER_OUT_OF_MEMORY,
    XXDECOMPILER_IO_ERROR
} xxdecompiler_status;
typedef enum xxdecompiler_language {
    XXDECOMPILER_LANGUAGE_DEFAULT = 0,
    XXDECOMPILER_JAVA = 1,
    XXDECOMPILER_CSHARP = 2,
    XXDECOMPILER_PYTHON = 3,
    XXDECOMPILER_VISUAL_BASIC = 4,
    XXDECOMPILER_C = 5,
    XXDECOMPILER_LUA = 6,
    XXDECOMPILER_NSIS = 7,
    XXDECOMPILER_PASCAL = 8,
    XXDECOMPILER_SOLIDITY = 9,
    XXDECOMPILER_RUBY = 10,
    XXDECOMPILER_ACTIONSCRIPT = 11,
    XXDECOMPILER_CPP = 12
} xxdecompiler_language;
/* Bytecode values 1..15 match xxbyte_family; native families follow them. */
typedef enum xxdecompiler_family {
    XXDECOMPILER_FAMILY_AUTO = 0,
    XXDECOMPILER_FAMILY_DOTNET = 1,
    XXDECOMPILER_FAMILY_DEX = 2,
    XXDECOMPILER_FAMILY_JAVA = 3,
    XXDECOMPILER_FAMILY_PYTHON = 4,
    XXDECOMPILER_FAMILY_VB = 5,
    XXDECOMPILER_FAMILY_WASM = 6,
    XXDECOMPILER_FAMILY_EBPF = 7,
    XXDECOMPILER_FAMILY_LUA = 8,
    XXDECOMPILER_FAMILY_LUAJIT = 9,
    XXDECOMPILER_FAMILY_NSIS = 10,
    XXDECOMPILER_FAMILY_IFPS = 11,
    XXDECOMPILER_FAMILY_EVM = 12,
    XXDECOMPILER_FAMILY_EBC = 13,
    XXDECOMPILER_FAMILY_YARV = 14,
    XXDECOMPILER_FAMILY_AVM2 = 15,
    XXDECOMPILER_FAMILY_X86 = 16,
    XXDECOMPILER_FAMILY_ARM = 17,
    XXDECOMPILER_FAMILY_RISCV = 18, /* C modes only. */
    XXDECOMPILER_FAMILY_MIPS = 19,  /* C modes only. */
    /* Machine code of processors with big-endian or 16-bit memory, through
     * the source API only (xxdecompiler_decompile_source_function). */
    XXDECOMPILER_FAMILY_M68K = 20, /* Motorola 68000 */
    XXDECOMPILER_FAMILY_Z80 = 21,  /* Zilog Z80 and its Intel 8080 subset */
    XXDECOMPILER_FAMILY_PPC = 22,  /* PowerPC. C modes only. */
    XXDECOMPILER_FAMILY_SPARC = 23, /* SPARC V8 and V9. C modes only. */
    /* 8-bit processors, through the source API only as well. */
    XXDECOMPILER_FAMILY_AVR = 26,     /* Atmel AVR */
    XXDECOMPILER_FAMILY_MOS65XX = 27, /* MOS 6502 */
    XXDECOMPILER_FAMILY_MCS51 = 28    /* Intel 8051 */
} xxdecompiler_family;
/* Native modes describe instruction sets, all with little-endian encoding
 * except the _BIG ones.
 * Zero selects X86_64 for X86 or ARM_32 for ARM. */
enum {
    XXDECOMPILER_X86_16 = 16,
    XXDECOMPILER_X86_32 = 32,
    XXDECOMPILER_X86_64 = 64,
    XXDECOMPILER_ARM_THUMB = 16,
    XXDECOMPILER_ARM_32 = 32,
    XXDECOMPILER_ARM_64 = 64,
    /* M68K and Z80 have no default: the mode names the processor. */
    XXDECOMPILER_M68K_68000 = 68000,
    XXDECOMPILER_M68K_68020 = 68020,
    XXDECOMPILER_Z80_Z80 = 80,
    XXDECOMPILER_Z80_I8080 = 8080,
    XXDECOMPILER_AVR_AVR5 = 5, /* 16-bit program counter, MUL, JMP and CALL: the ATmega328P. */
    XXDECOMPILER_MOS65XX_6502 = 6502,
    XXDECOMPILER_MCS51_8051 = 8051,
    XXDECOMPILER_RISCV_32 = 32,
    XXDECOMPILER_RISCV_64 = 64,
    XXDECOMPILER_MIPS_32 = 32,
    XXDECOMPILER_MIPS_32_BIG = 33,
    XXDECOMPILER_MIPS_64 = 64,
    XXDECOMPILER_MIPS_64_BIG = 65,
    XXDECOMPILER_PPC_32_BIG = 33,
    XXDECOMPILER_PPC_64 = 64,
    XXDECOMPILER_PPC_64_BIG = 65,
    XXDECOMPILER_SPARC_32 = 33, /* SPARC is big-endian. */
    XXDECOMPILER_SPARC_64 = 65
};
typedef enum xxdecompiler_type_kind {
    XXDECOMPILER_TYPE_VOID,
    XXDECOMPILER_TYPE_BOOL,
    XXDECOMPILER_TYPE_I1,
    XXDECOMPILER_TYPE_U1,
    XXDECOMPILER_TYPE_I2,
    XXDECOMPILER_TYPE_U2,
    XXDECOMPILER_TYPE_I4,
    XXDECOMPILER_TYPE_U4,
    XXDECOMPILER_TYPE_I8,
    XXDECOMPILER_TYPE_U8,
    XXDECOMPILER_TYPE_F4,
    XXDECOMPILER_TYPE_F8,
    XXDECOMPILER_TYPE_STRING,
    XXDECOMPILER_TYPE_OBJECT,
    XXDECOMPILER_TYPE_ARRAY,
    XXDECOMPILER_TYPE_UNSUPPORTED,
    XXDECOMPILER_TYPE_F10, /* Native source x87 extended result. */
    XXDECOMPILER_TYPE_ENUM_I4, /* CLI enum, evaluation stack width 32 or 64. */
    XXDECOMPILER_TYPE_ENUM_I8,
    XXDECOMPILER_TYPE_M128I /* Native x64 inferred packed-integer vector. */
} xxdecompiler_type_kind;
typedef struct xxdecompiler_type {
    xxdecompiler_type_kind kind;
    /* Source-language spelling for object/array types; borrowed. */
    const char *name;
} xxdecompiler_type;
typedef struct xxdecompiler_parameter {
    xxdecompiler_type type;
    const char *name;
} xxdecompiler_parameter;
/* Source metadata bit above the 16-bit Param flags, for CLI ELEMENT_TYPE_BYREF. */
#define XXDECOMPILER_PARAMETER_BYREF 0x10000u
typedef struct xxdecompiler_parameter_metadata {
    unsigned attributes;         /* CLI Param flags: Optional=0x10, HasDefault=0x1000. */
    const char *default_literal; /* Validated C# constant expression, borrowed. */
} xxdecompiler_parameter_metadata;
/* CLI exception clauses retain byte offsets relative to code[0]. Flags are
 * 0=typed catch, 1=filter, 2=finally and 4=fault. The CIL backend validates
 * instruction boundaries, lexical nesting and every protected control edge.
 * For JVM and DEX the ordered entries have byte offsets, zero flags and
 * handler_length zero (only the entry address is encoded). The class token
 * is a SYMBOL_TYPE index or UINT32_MAX for a catch-all. */
typedef struct xxdecompiler_exception_handler {
    uint32_t flags, try_offset, try_length, handler_offset, handler_length;
    uint32_t class_token_or_filter_offset;
} xxdecompiler_exception_handler;
enum {
    XXDECOMPILER_METHOD_STATIC = 1u,
    XXDECOMPILER_METHOD_INIT_LOCALS = 2u,
    XXDECOMPILER_METHOD_EXCEPTION_HANDLERS = 4u,
    XXDECOMPILER_METHOD_CONSTRUCTOR = 8u,
    XXDECOMPILER_METHOD_UNSUPPORTED = 16u,
    /* Additional resolver flags; METHOD_STATIC/CONSTRUCTOR/UNSUPPORTED also apply. */
    XXDECOMPILER_SYMBOL_VIRTUAL = 32u,
    XXDECOMPILER_SYMBOL_FINAL = 64u,
    XXDECOMPILER_SYMBOL_DISPATCH_KNOWN = 128u,
    /* Validated parameter names; .NET requires ILSPY, otherwise stable argN. */
    XXDECOMPILER_METHOD_NAMED_PARAMETERS = 256u,
    /* ILSPY C# syntax backed by a known Property/MethodSemantics association. */
    XXDECOMPILER_SYMBOL_PROPERTY_GET = 512u,
    XXDECOMPILER_SYMBOL_PROPERTY_SET = 1024u,
    XXDECOMPILER_SYMBOL_INDEXER = 2048u,
    /* CLI MemberAccess for ILSpy and virtual declarations (1..6). Zero defaults to public. */
    XXDECOMPILER_METHOD_ACCESS_SHIFT = 12u,
    XXDECOMPILER_METHOD_ACCESS_MASK = 7u << XXDECOMPILER_METHOD_ACCESS_SHIFT,
    /* File inventories retain reference slots for resolution and stable selectors.
       On a DEX field symbol this means staticness comes from the access opcode. */
    XXDECOMPILER_METHOD_REFERENCE = 1u << 15,
    XXDECOMPILER_METHOD_ABSTRACT = 1u << 16,
    XXDECOMPILER_METHOD_NATIVE = 1u << 17,
    /* The resolved CIL member is reachable through this caller's base type. */
    XXDECOMPILER_SYMBOL_BASE_MEMBER = 1u << 18,
    /* CIL MethodDef dispatch for C# declarations. A virtual method without
       NewSlot reuses the inherited slot, including when marked final. */
    XXDECOMPILER_METHOD_VIRTUAL = 1u << 19,
    XXDECOMPILER_METHOD_NEW_SLOT = 1u << 20,
    XXDECOMPILER_METHOD_FINAL = 1u << 21,
    XXDECOMPILER_METHOD_HIDES_BASE = 1u << 22,
    XXDECOMPILER_SYMBOL_FRAMEWORK_PROPERTY = 1u << 23,
    XXDECOMPILER_METHOD_SYNCHRONIZED = 1u << 24
};
typedef enum xxdecompiler_symbol_kind {
    XXDECOMPILER_SYMBOL_TYPE,
    XXDECOMPILER_SYMBOL_STRING,
    XXDECOMPILER_SYMBOL_METHOD,
    XXDECOMPILER_SYMBOL_FIELD,
    XXDECOMPILER_SYMBOL_CONSTANT,
    XXDECOMPILER_SYMBOL_NAME,
    XXDECOMPILER_SYMBOL_FUNCTION,
    XXDECOMPILER_SYMBOL_GLOBAL
} xxdecompiler_symbol_kind;
typedef struct xxdecompiler_symbol {
    const char *owner, *name;
    xxdecompiler_type type; /* Field/type or method return type. */
    const xxdecompiler_type *parameters;
    size_t parameter_count;
    unsigned flags; /* METHOD_STATIC when known; invocation opcode is authoritative for DEX. */
    const char *text;
    size_t text_size;          /* String byte length; may include embedded NUL. */
    uint64_t value_bits;       /* CONSTANT: integer or IEEE-754 bits according to type. */
    const char *property_name; /* METHOD: only with PROPERTY_GET/PROPERTY_SET. */
    const xxdecompiler_parameter_metadata *parameter_metadata; /* CLI ref/out call operands. */
} xxdecompiler_symbol;
typedef bool (*xxdecompiler_resolve_callback)(void *context, xxdecompiler_symbol_kind kind, uint32_t index_or_token, xxdecompiler_symbol *symbol);
typedef struct xxdecompiler_method {
    xxdecompiler_language language;
    const char *owner, *name, *selector;
    xxdecompiler_type return_type;
    const xxdecompiler_parameter *parameters;
    size_t parameter_count;
    const xxdecompiler_type *locals;
    size_t local_count;
    const uint8_t *code;
    size_t code_size; /* Bytes for every family, including DEX and fixed-word VMs. */
    unsigned flags;
    uint16_t registers_size, ins_size; /* DEX register words. */
    uint16_t max_stack;                /* Evaluation-stack bound for stack-based families. */
    xxdecompiler_resolve_callback resolve;
    void *resolve_context;
    xxdecompiler_family family;                                /* AUTO infers DEX from Java, CIL from C#. */
    uint32_t mode;                                             /* xxbyte mode or native mode above; zero selects the default. */
    const void *decode_context;                                /* Optional family-specific xxbyte context, borrowed. */
    uint64_t address;                                          /* Native: load address. Java class, .NET and standalone DEX: file offset of code[0], or zero without a body. */
    const xxdecompiler_parameter_metadata *parameter_metadata; /* ILSPY: optional parameter_count entries. */
    const xxdecompiler_exception_handler *exception_handlers;  /* ILSPY: optional CLI clauses; borrowed. */
    size_t exception_handler_count;
    /* Java Exceptions attribute or dalvik.annotation.Throws, in declaration order. */
    const char *const *declared_exceptions; /* Borrowed class names. */
    size_t declared_exception_count;
    const char *java_superclass; /* Direct superclass for Java constructor chaining, borrowed. */
    const char *const *generic_parameters; /* Borrowed CLI method type parameter names. */
    size_t generic_parameter_count;
} xxdecompiler_method;
/* Output syntax. Native (x86/ARM) code supports the source syntaxes below.
 * .NET accepts DEFAULT (stable C# output) and ILSPY; other bytecode families
 * accept only DEFAULT.
 *   ILSPY      metadata-aware C# presentation for .NET: named parameters,
 *              properties and indexer calls, constructors and exception regions.
 *              Recovers supported natural loops and if/else regions, with
 *              validated CFG output as a fallback for other shapes.
 *              These opt-in extensions do not change DEFAULT output.
 *   CPU_STATE  machine-state pseudo-C: architectural registers and flags as
 *              variables, exact semantics, no recovered signature (the
 *              native default).
 *   C          compilable C11 over <stdint.h> bit patterns with explicit
 *              memory/ABI helpers; recovered signature and variables.
 *   GHIDRA     Ghidra-style pseudo-C: int4/uint4/float8/float10 types,
 *              param_N/uVarN/local_N names, *(int4 *)addr accesses,
 *              CONCAT/_N_M_ pieces, Ghidra statement and cast conventions.
 *   PSEUDO_C   the GHIDRA presentation spelled with standard C types
 *              (int32_t, uint8_t, float, double, long double).
 *   RAW_PCODE  not source: the analyzed data flow in Ghidra's `print raw`
 *              notation, with varnodes named by storage and defining
 *              operation. It describes this library's analyzed flow, which
 *              has normalized sub-registers, folded immutable loads,
 *              resolved computed branches and modelled calls by their ABI
 *              contract; no source signature is assumed.
 * The source syntaxes (C, GHIDRA, PSEUDO_C) run the shared native backend
 * with signature and callee inference; unsupported code fails there. */
typedef enum xxdecompiler_output_syntax {
    XXDECOMPILER_SYNTAX_DEFAULT = 0,
    XXDECOMPILER_SYNTAX_CPU_STATE = 1,
    XXDECOMPILER_SYNTAX_C = 2,
    XXDECOMPILER_SYNTAX_GHIDRA = 3,
    XXDECOMPILER_SYNTAX_PSEUDO_C = 4,
    XXDECOMPILER_SYNTAX_RAW_PCODE = 5,
    XXDECOMPILER_SYNTAX_ILSPY = 6,
    XXDECOMPILER_SYNTAX_CPP = 7 /* C++ of a C++ program: see xxdecompiler_cpp_text.h. */
} xxdecompiler_output_syntax;
/* Native calling convention of the source syntaxes for xxdecompiler_method:
 * DEFAULT is System V on x86-64, cdecl on x86-32 and AAPCS on ARM;
 * MICROSOFT selects the Microsoft x64 or Microsoft x86-32 conventions. */
typedef enum xxdecompiler_native_abi {
    XXDECOMPILER_NATIVE_ABI_DEFAULT = 0,
    XXDECOMPILER_NATIVE_ABI_MICROSOFT = 1
} xxdecompiler_native_abi;
/* Native image clients can supply a name by address. PE imports use the
 * IAT slot VA, never the temporary address used to model the callee.
 * Return a stable, unique source-safe identifier (borrowed through decompilation)
 * or NULL to fall back to the import table. Parallel callers share user. */
typedef const char *(*xxdecompiler_function_name_fn)(void *user, uint64_t address, bool import_prefixes);
/* Variable names are optional, source-safe identifiers. Use *size to
 * return the object size in bytes (0 if unknown). Results are borrowed
 * until the job ends. A null result keeps the original name. */
typedef const char *(*xxdecompiler_global_name_fn)(void *user, uint64_t address, size_t *size);
/* Lowercase target register with a signed byte displacement, or "entry_sp"
 * relative to the incoming stack pointer. For a formal argument the base
 * is "parameter" and offset is the zero-based parameter index.
 * An instruction VA of zero means
 * no specific access is known; only return an unambiguous name then. */
typedef const char *(*xxdecompiler_local_name_fn)(void *user, uint64_t function_address, uint64_t instruction_address,
                                                 const char *base, int64_t offset, size_t *size);
struct xxdecompiler_prototype;
/* Borrowed immutable result, valid for the duration of decompilation.
 * The address is the entry VA or, for imports, the IAT slot VA. Library
 * and symbol are the original import strings when available, else NULL.
 * Returning NULL leaves built-in signature lookup enabled. */
typedef const struct xxdecompiler_prototype *(*xxdecompiler_function_prototype_fn)(
    void *user, uint64_t address, bool is_import, const char *library, const char *symbol);

typedef struct xxdecompiler_options {
    size_t max_instructions;        /* Zero selects 100000. */
    size_t max_blocks;              /* Zero selects 4096. */
    size_t max_output_bytes;        /* Zero selects 16 MiB. */
    /* The pseudoc_* options belong to the x64 pseudo-C API. Selecting
     * XXDECOMPILER_SYNTAX_PSEUDO_C in xxdecompiler_decompile_method uses the
     * shared source backend, which ignores these fields. Signature inference
     * can also pass them to an internal xxdecompiler_decompile_pseudoc probe. */
    /* xxdecompiler_decompile_pseudoc prefers decimal integer literals. Address
     * displacements, masks and explicitly formatted literals can retain their radix. */
    bool pseudoc_decimal_constants;
    /* xxdecompiler_decompile_pseudoc emits FS/GS accesses through the runtime
     * helpers load_le_fs_base and load_le_gs_base. */
    bool pseudoc_segment_bases;
    /* xxdecompiler_decompile_pseudoc assumes nearest-even, DAZ/FTZ off, masked
     * FP exceptions and unobserved MXCSR status. */
    bool pseudoc_fp_nearest;
    /* xxdecompiler_infer_pseudoc_signature may infer void for unwritten returns
     * or results destroyed by explicit final void calls on every path. */
    bool pseudoc_infer_void;
    /* xxdecompiler_decompile_pseudoc requires complete handling of nonzero
     * global.radix contracts when this option is enabled. Currently
     * only exact-width constant MOV stores are supported. Reads, other writes,
     * offcut accesses, unsupported literal spellings and guest-memory accesses
     * that cannot be proven disjoint are rejected. False keeps radix as a
     * best-effort constant-store hint. Private stack accesses remain allowed. */
    bool pseudoc_require_global_radix;
    xxdecompiler_output_syntax syntax; /* Output syntax; DEFAULT preserves each family's stable presentation. */
    xxdecompiler_native_abi native_abi;
    /* x86-32 and x86-64 source output: a function that cannot be decompiled is
     * written as C with inline assembly, not refused. The refusal stays in
     * result.diagnostic and result.source_is_assembly is set. Off by default.
     * Other machines, damaged input and exhausted memory are still refused. */
    bool assembly_fallback;
    /* Native source output: prototypes a person states, C declarations each on
     * a line of its own or ended by ';' (borrowed; NULL: none), after # or //
     * a comment. "int name(int, double)" is the function of that name,
     * "int name(int, double)@0x401000" the one there, and
     * "double (*)(double)@0x401234" what the call through a pointer at that
     * address calls. They are believed: what the code says otherwise is not
     * asked for. Text that is not understood is refused. */
    const char *prototypes;
    /* Native PE presentation only. Zero-initialized options use the import
     * table and omit DLL prefixes. Prototypes retain their original names. */
    bool import_prefixes;
    xxdecompiler_function_name_fn function_name;
    void *function_name_user;
    xxdecompiler_function_prototype_fn function_prototype;
    void *function_prototype_user;
    /* Optional specialization for IAT operands, sharing function_name_user.
     * Without it function_name handles both code and imports as before. */
    xxdecompiler_function_name_fn import_name;
    xxdecompiler_global_name_fn global_name;
    xxdecompiler_local_name_fn local_name;
    void *variable_user;
    /* Optional entry VA for a sparse listing whose lowest VA isn't its entry. */
    uint64_t function_address;
} xxdecompiler_options;
/* Additive, best-effort diagnostics for source pseudo-C and signature recovery.
 * Empty strings/false presence flags mean unavailable, never a guessed cause.
 * The existing status and byte_offset remain authoritative. Register indices
 * use xxdecompiler_pseudoc_register; masks refer to bits in that whole register.
 * has_instruction identifies the failure location, which need not be decodable.
 * opcode contains decoder text when formatting is available; opcode_id is the
 * architecture-scoped cdisasm mnemonic id. No instruction is asserted for
 * validation/backend failures or a missing fallthrough beyond the input. */
typedef struct xxdecompiler_diagnostic_detail {
    char phase[32];
    char category[64];
    bool has_instruction, has_opcode, has_input, has_cfg_edge;
    uint64_t instruction_address;
    uint32_t opcode_id;
    char opcode[160];
    uint32_t input_register;
    uint64_t required_bits, missing_bits;
    char missing_contract[96];
    uint64_t cfg_source, cfg_target;
} xxdecompiler_diagnostic_detail;
/* Exact value identities are distinct from best-effort literal hints. */
typedef enum xxdecompiler_pseudoc_selector_kind {
    XXDECOMPILER_PC_SELECTOR_SEQUENCE = 1,
    XXDECOMPILER_PC_SELECTOR_HASH = 2
} xxdecompiler_pseudoc_selector_kind;
typedef struct xxdecompiler_pseudoc_value_selector {
    xxdecompiler_pseudoc_selector_kind kind;
    uint64_t address;  /* Address of the consuming instruction. */
    uint64_t identity; /* Function-wide p-code creation sequence, or full dynamic hash. */
    uint64_t value;    /* Exact constant-space offset, without width truncation. */
    uint32_t radix;    /* 2, 8, 10, or 16; HASH also permits 0 for ASCII character. */
} xxdecompiler_pseudoc_value_selector;
typedef struct xxdecompiler_pseudoc_value_resolution {
    size_t selector_index;
    uint64_t address;
    uint64_t identity;
    uint64_t value;
    uint32_t width_bits;
    uint32_t input_slot; /* Slot in the analyzed operation, after proven rewrites. */
} xxdecompiler_pseudoc_value_resolution;

struct xxdecompiler_source_value_resolution;
struct xxdecompiler_source_inferred_signature;
struct xxdecompiler_source_inferred_callee;

typedef struct xxdecompiler_result {
    xxdecompiler_status status;
    char *source; /* Owned UTF-8 method source only on success. */
    size_t source_size;
    uint32_t byte_offset;
    char diagnostic[256];
    xxdecompiler_diagnostic_detail detail;                    /* Empty on success; no owned pointers. */
    xxdecompiler_pseudoc_value_resolution *value_resolutions; /* Owned; only on success. */
    size_t value_resolution_count;
    uint64_t source_global_used_mask;                                      /* Source/pseudo-C APIs: resolved globals by input index, success only. */
    uint64_t source_parameter_renamed_mask;                                /* Source API: actual emitted parameter spelling differs, by declaration index. */
    xxdecompiler_type_kind source_inferred_return_type;                    /* Source API: F4/F8 after checked return inference; VOID otherwise. */
    uint64_t source_callee_used_mask;                                      /* Source API: actual emitted calls by input descriptor index, success only. */
    uint64_t source_value_used_mask;                                       /* Source API: exact named value roots, success only. */
    struct xxdecompiler_source_value_resolution *source_value_resolutions; /* Owned; success only. */
    size_t source_value_resolution_count;
    uint32_t source_machine_model;                                            /* Separate runner execution model; success only. */
    size_t source_machine_code_size;                                          /* Exact decoded runner prefix through RET. */
    uint64_t source_table_used_mask;                                          /* Source API: descriptor contributed verified jump-table bytes, success only. */
    struct xxdecompiler_source_inferred_signature *source_inferred_signature; /* Owned, success-only ABI-demand proof. */
    struct xxdecompiler_source_inferred_callee *source_inferred_callees;      /* Owned, success only: each
                                                                               * caller-observed presentation prototype. */
    size_t source_inferred_callee_count;
    uint64_t source_local_used_mask;   /* Source API: rendered explicit locals by input index, success only. */
    uint64_t source_comment_used_mask; /* Source API: rendered comments by input index, success only. */
    uint64_t source_label_used_mask;   /* Source API: rendered goto labels by input index, success only. */
    uint64_t source_facet_used_mask;   /* Source API: applied union facets by input index, success only. */
    bool source_is_assembly;           /* options.assembly_fallback: source is inline assembly; diagnostic says why. */
    bool source_is_partial;            /* Source API, with function.eh: the text leaves out what the function does when an
                                        * exception passes through it; a comment at its top says so and what. */
} xxdecompiler_result;

const char *xxdecompiler_version(void);
const char *xxdecompiler_family_name(xxdecompiler_family family);
/* Native and bytecode family names ignore ASCII case. NULL and unknown names return AUTO. */
xxdecompiler_family xxdecompiler_family_from_name(const char *name);
xxdecompiler_language xxdecompiler_family_language(xxdecompiler_family family);
bool xxdecompiler_family_enabled(xxdecompiler_family family);
const char *xxdecompiler_status_string(xxdecompiler_status status);
/* All inputs are borrowed for this call. Zero-initialize a fresh result;
 * call result_free before reusing it. Unsupported/invalid input never returns
 * fabricated source. Control-flow lowering may use explicit source states. */
xxdecompiler_status xxdecompiler_decompile_method(const xxdecompiler_method *method, const xxdecompiler_options *options, xxdecompiler_result *result);
/* An ordered, non-overlapping listing of complete native instructions at their
 * original guest virtual addresses. Code bytes are borrowed for this call. */
typedef struct xxdecompiler_native_instruction {
    uint64_t address;
    const uint8_t *code;
    size_t code_size;
} xxdecompiler_native_instruction;
/* Emit one architectural pseudo-C function from a sparse instruction listing.
 * Missing fallthroughs and external transfers leave the function explicitly.
 * Unsupported semantics use named opaque intrinsics with original bytes, and
 * a nonempty diagnostic on success. This does not recover a source-level ABI.
 * Invalid encodings and branches into instruction interiors are rejected.
 * On failure byte_offset identifies the listing instruction index, not a VA. */
xxdecompiler_status xxdecompiler_decompile_native_function(xxdecompiler_family family, uint32_t mode, const char *name,
                                                           const xxdecompiler_native_instruction *instructions, size_t instruction_count,
                                                           const xxdecompiler_options *options, xxdecompiler_result *result);
/* Native pseudo-C, signature inference and source recovery walk expression
 * trees recursively on the calling thread. On Windows reserve 64 MiB of
 * stack for that thread, as the xxdecompile CLI does. A small thread stack
 * (e.g. 1 MiB) can be exhausted before a library work limit is reached. */
/* Source-oriented native pseudo-C. Initial implementation: x86-64 scalar
 * functions, bounded stack frames, forward joins/guards and conditional
 * back-edge/pretested loops and shared terminal epilogues. Register parameters explicitly describe the caller's ABI;
 * no calling convention or source types are guessed. Memory helpers are
 * unaligned little-endian semantic intrinsics. Flags are not observable.
 * Unsupported control flow/instructions return no source. */
typedef enum xxdecompiler_pseudoc_register {
    XXDECOMPILER_PC_RAX,
    XXDECOMPILER_PC_RCX,
    XXDECOMPILER_PC_RDX,
    XXDECOMPILER_PC_RBX,
    XXDECOMPILER_PC_RSP,
    XXDECOMPILER_PC_RBP,
    XXDECOMPILER_PC_RSI,
    XXDECOMPILER_PC_RDI,
    XXDECOMPILER_PC_R8,
    XXDECOMPILER_PC_R9,
    XXDECOMPILER_PC_R10,
    XXDECOMPILER_PC_R11,
    XXDECOMPILER_PC_R12,
    XXDECOMPILER_PC_R13,
    XXDECOMPILER_PC_R14,
    XXDECOMPILER_PC_R15,
    /* Scalar F4/F8 bindings use only the low lane; upper lanes are undefined. */
    XXDECOMPILER_PC_XMM0,
    XXDECOMPILER_PC_XMM1,
    XXDECOMPILER_PC_XMM2,
    XXDECOMPILER_PC_XMM3,
    XXDECOMPILER_PC_XMM4,
    XXDECOMPILER_PC_XMM5,
    XXDECOMPILER_PC_XMM6,
    XXDECOMPILER_PC_XMM7,
    XXDECOMPILER_PC_XMM8,
    XXDECOMPILER_PC_XMM9,
    XXDECOMPILER_PC_XMM10,
    XXDECOMPILER_PC_XMM11,
    XXDECOMPILER_PC_XMM12,
    XXDECOMPILER_PC_XMM13,
    XXDECOMPILER_PC_XMM14,
    XXDECOMPILER_PC_XMM15,
    XXDECOMPILER_PC_STACK /* Function parameters only; explicit entry-RSP offset. */
} xxdecompiler_pseudoc_register;
typedef enum xxdecompiler_pseudoc_buffer_access {
    XXDECOMPILER_PC_BUFFER_NONE = 0,
    XXDECOMPILER_PC_BUFFER_INPUT = 1,
    XXDECOMPILER_PC_BUFFER_OUTPUT = 2,
    XXDECOMPILER_PC_BUFFER_INOUT = 3
} xxdecompiler_pseudoc_buffer_access;
typedef struct xxdecompiler_pseudoc_parameter {
    xxdecompiler_pseudoc_register reg;
    const char *name;            /* Escaped as a C identifier. */
    xxdecompiler_type_kind type; /* VOID: legacy uint64_t GPR binding. F4/F8 use XMM; integers use GPR. Explicit STACK bindings require a scalar type. */
    /* Optional native little-endian, aligned, non-volatile integer or IEEE F4/F8 array pointee. VOID keeps
     * abstract addresses and load/store helpers. Binding must be 64-bit. */
    xxdecompiler_type_kind pointee_type;
    /* Callee parameters only: bounded byte buffer, rendered as uint8_t* (const
     * for INPUT). Requires U8 address type and no pointee_type. INPUT reads only
     * initialized bytes; OUTPUT must not read initial bytes and initializes every
     * byte before returning; INOUT
     * does both. The callee must not retain/return the pointer or access outside
     * this extent. Zero size/access keeps the scalar ABI. Zero-initialize these
     * fields for ordinary function parameters and scalar callee parameters. */
    size_t buffer_size;
    xxdecompiler_pseudoc_buffer_access buffer_access;
    uint32_t stack_offset; /* STACK only: aligned offset >=8 from entry RSP, maximum 4088. */
} xxdecompiler_pseudoc_parameter;
/* Explicit scalar, array, or structure global binding. Generated C declares an extern object; the
 * caller supplies its storage. Native little-endian, non-volatile integer or IEEE F4/F8 types
 * only. Exact-width absolute/RIP-relative accesses use this binding. */
typedef struct xxdecompiler_pseudoc_member {
    const char *name;
    xxdecompiler_type_kind type; /* Scalar integer or F4/F8. */
} xxdecompiler_pseudoc_member;
typedef struct xxdecompiler_pseudoc_global {
    uint64_t address;
    const char *name; /* C identifier; must not collide with locals or function. */
    xxdecompiler_type_kind type;
    uint32_t element_count; /* Without members: zero means scalar; otherwise array length, at most 1048576. */
    const xxdecompiler_pseudoc_member *members;
    size_t member_count; /* 1..32: padding-free, naturally aligned structure; type/element_count must be zero. */
    uint32_t radix;      /* Known integer stores only: 0 keeps default formatting; otherwise 2, 8, 10, or 16.
                          * Applies to a scalar or each array element. Not supported on floats/structures.
                          * Binary uses the compiler's 0b extension; signed 64-bit minimum stays INT64_MIN. */
} xxdecompiler_pseudoc_global;
/* Explicit direct-call ABI. Pointers use the integer address representation
 * unless an explicit bounded byte-buffer contract is supplied. Normally
 * returning or explicitly non-returning, non-variadic callees are supported. */
typedef struct xxdecompiler_pseudoc_callee {
    uint64_t address;
    const char *name;
    const xxdecompiler_pseudoc_parameter *parameters;
    size_t parameter_count;
    xxdecompiler_type_kind return_type; /* VOID: no value. Integer: RAX. F4/F8: low XMM0. */
    uint32_t clobbered_registers;       /* GPR bits 0..15 only; RSP forbidden. XMMs conservatively invalidated. */
    bool does_not_return;               /* Explicit contract: VOID return type, emitted _Noreturn. */
} xxdecompiler_pseudoc_callee;
/* Immutable guest bytes, borrowed for the call. Reads may be folded only when
 * the complete address and width are known. The caller guarantees these bytes
 * cannot change, including through aliases or callees. Known overlapping writes
 * are rejected. Regions must be disjoint and total at most 16 MiB. */
typedef struct xxdecompiler_pseudoc_readonly {
    uint64_t address;
    const uint8_t *data;
    size_t size;
} xxdecompiler_pseudoc_readonly;
/* Formatting hint for a unique known integer argument at a CALL instruction
 * or its immediately preceding full-register immediate MOV.
 * Values are matched at the declared argument width. Ambiguous matches are ignored. */
typedef struct xxdecompiler_pseudoc_literal_hint {
    uint64_t address;
    uint64_t value;
    uint32_t radix; /* 0: ASCII character (8/32-bit); otherwise 2, 8, 10, or 16. Binary uses the compiler's 0b extension. */
} xxdecompiler_pseudoc_literal_hint;
typedef struct xxdecompiler_pseudoc_function {
    xxdecompiler_family family;
    uint32_t mode; /* 0 or 64 for x86. */
    uint64_t address;
    const char *name;
    const uint8_t *code;
    size_t code_size;
    const xxdecompiler_pseudoc_parameter *parameters;
    size_t parameter_count;
    bool returns_value;                 /* Return RAX (or its typed low bits), otherwise void. */
    xxdecompiler_type_kind return_type; /* VOID selects legacy uint64_t; F4/F8 return XMM0 as float/double. */
    const xxdecompiler_pseudoc_global *globals;
    size_t global_count; /* At most 64 disjoint scalar, array, or structure bindings. */
    const xxdecompiler_pseudoc_callee *callees;
    size_t callee_count;       /* At most 64 explicitly described direct-call targets. */
    const uint8_t *code_valid; /* Optional code_size-byte map: zero marks unmapped bytes. */
    const xxdecompiler_pseudoc_readonly *readonly_regions;
    size_t readonly_count; /* At most 128 immutable regions. Zero preserves dynamic loads. */
    const xxdecompiler_pseudoc_literal_hint *literal_hints;
    size_t literal_hint_count; /* At most 128; zero preserves default formatting. */
    /* At most 128 ordered exact selectors. Every selector must resolve and be
     * rendered, otherwise the request fails. Later duplicate identities win.
     * Sequence support is bounded to surviving constant-address scalar stores
     * with a proven straight-line p-code prefix. Attached method-0 hashes
     * resolve proven early COPY or typed CALL constant inputs; COPY formats
     * follow their actual reaching value into supported integer call arguments. */
    const xxdecompiler_pseudoc_value_selector *value_selectors;
    size_t value_selector_count;
    /* Optional scope-aware display dialect. NULL preserves executable C and
     * its existing identifier escaping. Empty string selects root scope.
     * name is the full canonical function identity in this scope; global
     * names are full identities (no leading ::). These bindings describe the
     * complete visible namespace environment (prefixes establish namespaces).
     * Components must be valid non-keyword C++ identifiers, total length <=96.
     * Scalar integer register signatures/global objects are supported initially;
     * boolean, floating, pointer and call contracts are not supported. Output uses
     * target intN/uintN names and namespace qualification; it is display C++,
     * not a promise of portable host-C arithmetic. Address/type bindings are
     * unchanged. Unsupported names/contracts fail instead of flattening them. */
    const char *display_scope;
} xxdecompiler_pseudoc_function;
xxdecompiler_status xxdecompiler_decompile_pseudoc(const xxdecompiler_pseudoc_function *function, const xxdecompiler_options *options, xxdecompiler_result *result);
typedef enum xxdecompiler_pseudoc_abi {
    XXDECOMPILER_PC_ABI_SYSV_X64 = 1,
    XXDECOMPILER_PC_ABI_WINDOWS_X64 = 2
} xxdecompiler_pseudoc_abi;
typedef struct xxdecompiler_pseudoc_signature {
    xxdecompiler_pseudoc_parameter parameters[16];
    size_t parameter_count;
    xxdecompiler_type_kind return_type;
} xxdecompiler_pseudoc_signature;
/* Recover scalar live-in bindings for bounded x64 control-flow graphs.
 * The caller selects the ABI. Input function parameters must be empty; its
 * return declaration is ignored. Parameters initially use U4/U8 bit-pattern
 * types; scalar XMM inputs use F4/F8. Proven straight-line signed division/remainder can refine a parameter
 * and its return to I4/I8. Other source types/pointees are not guessed. Names have static lifetime
 * and reflect ABI positions (unused positions are omitted). A defined 32/64-bit
 * RAX result or an explicitly established scalar XMM0 result is required on
 * every reachable return. Conflicting banks/float widths are rejected. Local direct branches and
 * loops use a must-definition fixed point; ordinary frame saves are recognized.
 * Explicitly bound scalar integer/FP calls and direct external tail calls use declared arguments/results and
 * clobber masks. Scalar SSE moves, arithmetic, conversions and comparisons
 * have explicit effects. Unbound calls, indirect/unbound external branches, void
 * signatures (unless pseudoc_infer_void is enabled) and ambiguous Windows argument slots are unsupported.
 * With that opt-in, a reachable RET and no writes of RAX or low XMM0
 * (clobbers are allowed only by explicitly void callees)
 * infer return_type VOID; callers must then set returns_value=false.
 * Success provides metadata only: decompile_pseudoc must still
 * validate instruction semantics/definedness before producing source. On
 * failure the signature is zeroed. The result contains status/diagnostic, no
 * source. No execution engine or external process is used. */
xxdecompiler_status xxdecompiler_infer_pseudoc_signature(const xxdecompiler_pseudoc_function *function, xxdecompiler_pseudoc_abi abi, const xxdecompiler_options *options,
                                                         xxdecompiler_pseudoc_signature *signature, xxdecompiler_result *result);
void xxdecompiler_result_free(xxdecompiler_result *result);

typedef struct xxdecompiler_program xxdecompiler_program;
/* Version 1 unit contracts. Initialize options with {sizeof(options), 1}.
 * A fresh result must be zero initialized; free it before reuse. All result
 * pointers are owned, including partial source, and outlive the program.
 * Unit info strings borrow the immutable program until close. Programs may
 * be shared for concurrent read/decompile calls; close requires exclusivity.
 * The legacy methods and their resolver contexts are also read-only. */
#define XXDECOMPILER_UNIT_VERSION 1u
typedef struct xxdecompiler_open_options {
    size_t struct_size;
    uint32_t version; /* 1; NULL options uses defaults. */
    bool python_unit_input; /* Permit text literals up to 16 MiB for unit
        * generation. False keeps the legacy 65535-byte text limit. Names
        * remain placeholders in fallback source; output caps still apply. */
} xxdecompiler_open_options;
typedef enum xxdecompiler_unit_kind { XXDECOMPILER_UNIT_MODULE = 1 } xxdecompiler_unit_kind;
typedef enum xxdecompiler_unit_syntax {
    XXDECOMPILER_UNIT_SOURCE = 0,
    XXDECOMPILER_UNIT_RAW = 1,
    XXDECOMPILER_UNIT_DIS = 2
} xxdecompiler_unit_syntax;
typedef enum xxdecompiler_code_outcome {
    XXDECOMPILER_CODE_STRUCTURED = 0,
    XXDECOMPILER_CODE_FALLBACK = 1,
    XXDECOMPILER_CODE_FAILED = 2,
    XXDECOMPILER_CODE_DISASSEMBLED = 3
} xxdecompiler_code_outcome;
typedef struct xxdecompiler_unit_info {
    xxdecompiler_unit_kind kind;
    const char *qualified_name;
    uint32_t release; /* major << 8 | minor */
    const char *dialect; /* "cpython" */
    size_t code_object_count;
} xxdecompiler_unit_info;
typedef struct xxdecompiler_unit_options {
    size_t struct_size;
    uint32_t version;
    xxdecompiler_unit_syntax syntax;
    size_t max_output_bytes; /* 0: 16 MiB, hard maximum 256 MiB */
    size_t max_instructions; /* 0: 8M total across the unit */
} xxdecompiler_unit_options;
typedef struct xxdecompiler_unit_code_result {
    char *qualified_name;
    xxdecompiler_code_outcome outcome;
    char reason[256];
    char opcode[80];
    uint32_t offset;
} xxdecompiler_unit_code_result;
typedef struct xxdecompiler_unit_result {
    size_t struct_size;
    uint32_t version;
    xxdecompiler_status status;
    char *source;
    size_t source_size;
    bool complete; /* complete requested SOURCE or DIS, false for RAW, fallbacks and failures */
    size_t structured_count, fallback_count, failed_count;
    xxdecompiler_unit_code_result *code_objects;
    size_t code_object_count;
    char diagnostic[256];
} xxdecompiler_unit_result;
/* Memory data is copied; the caller may release or change it on return.
 * File/memory opens retain legacy acceptance; unit decompilation applies
 * strict validation. Non-Python programs currently expose zero units. */
xxdecompiler_program *xxdecompiler_open_memory(const uint8_t *data, size_t size,
    const xxdecompiler_open_options *options, xxdecompiler_status *status);
/* Inspect only a pyc header. Returns a static, thread-safe diagnostic for
 * an excluded Python dialect/release/development magic, or NULL when no such
 * policy exclusion is identified. NULL does not validate or accept the input.
 * With the Python backend disabled this always returns NULL. */
const char *xxdecompiler_python_input_diagnostic(const uint8_t *data, size_t size);
size_t xxdecompiler_unit_count(const xxdecompiler_program *program);
xxdecompiler_status xxdecompiler_get_unit(const xxdecompiler_program *program, size_t index, xxdecompiler_unit_info *info);
/* Fall back successfully with incomplete source. A failed object has no
 * definition; other objects can still return partial source with status OK.
 * Whole-unit failures return no source and a diagnostic. */
xxdecompiler_status xxdecompiler_decompile_unit(const xxdecompiler_program *program, size_t index,
    const xxdecompiler_unit_options *options, xxdecompiler_unit_result *result);
/* Decompile one code object of a Python module unit as structured source.
 * A printed structured parent supplies the real creation site, including
 * defaults, annotations, decorators and bases. Enclosing definitions or unit
 * source can be retained when required for lexical/compiler binding context.
 * Only a fallback parent uses detached rules and unknown creation facts.
 * code_index follows the unit code-object order (0 is the module,
 * which yields the whole module source). An object whose body cannot be
 * structured is returned as a marked fallback. The result is a unit result
 * whose source holds the object and any required context; complete is false for a non-module
 * selection. Outcomes retain unit order; objects outside the printed subtree
 * receive no structured credit. Index 0 returns the ordinary whole-unit
 * result. Non-module selections accept SOURCE syntax only. Python only. */
xxdecompiler_status xxdecompiler_decompile_python_code(const xxdecompiler_program *program, size_t code_index,
    const xxdecompiler_unit_options *options, xxdecompiler_unit_result *result);
void xxdecompiler_unit_result_free(xxdecompiler_unit_result *result);
/* File helpers use xxfclib. APK/DEX/managed PE/JVM class/CPython pyc inputs are owned.
 * A program and its method views remain valid until close; no bytecode runs. */
xxdecompiler_program *xxdecompiler_open_file(const char *path, xxdecompiler_status *status);
void xxdecompiler_close(xxdecompiler_program *program);
size_t xxdecompiler_method_count(const xxdecompiler_program *program);
const xxdecompiler_method *xxdecompiler_method_at(const xxdecompiler_program *program, size_t index);
size_t xxdecompiler_find_method(const xxdecompiler_program *program, const char *selector);
xxdecompiler_status xxdecompiler_decompile(const xxdecompiler_program *program, size_t index, const xxdecompiler_options *options, xxdecompiler_result *result);

#ifdef __cplusplus
}
#endif
#include "xxdecompiler_mode.h"
#endif
