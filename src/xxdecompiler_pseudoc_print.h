/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_PRINT_H
#define XXDECOMPILER_PSEUDOC_PRINT_H
#include "xxdecompiler_pseudoc_ast.h"
#include "xxdecompiler_pseudoc_types.h"
#include <xxdecompiler/xxdecompiler.h>
#include <xxdecompiler/xxdecompiler_source.h>

typedef enum xdc_source_dialect {
    XDC_SOURCE_EXECUTABLE, /* Fixed-width values; explicit guest memory helpers. */
    XDC_SOURCE_DISPLAY     /* Recovered target types and conventional pseudo-C. */
} xdc_source_dialect;
typedef struct xdc_source_type_binding {
    xdc_ir_id value;
    xdc_type_id type;
    bool indirect; /* Hidden ABI pointer to this type without a graph pointer node. */
} xdc_source_type_binding;
typedef struct xdc_source_global_binding {
    uint64_t address;
    xdc_type_id type;
    const char *name;
    bool function_scope; /* DISPLAY: declared in the function body. */
    bool tls;
} xdc_source_global_binding;
/* A store at address writes field of union type (DISPLAY member selection). */
typedef struct xdc_source_union_facet {
    uint64_t address;
    xdc_type_id type;
    unsigned field;
} xdc_source_union_facet;
typedef struct xdc_source_local_object {
    xdc_ir_id base;        /* Proven incoming stack address. */
    uint64_t offset, size; /* Modular target byte offset and extent. */
    xdc_type_id type;      /* NONE for an implicit frame slot. */
    char name[64];
    /* Implicit DISPLAY frame slot: a scalar whose every access is exactly
     * this offset and width; it may be read before any write on some path. */
    xdc_ir_type scalar;
    /* Nonzero: a synthesized array of count `type` elements (Ghidra-style
     * character buffer typed from a callee prototype); size = count*element. */
    uint64_t count;
    bool ended; /* An array: the address right behind it is its end where it is handed out. */
    unsigned alignment; /* Stronger base alignment for wide fields of a synthesized array. */
    bool initial_zero; /* Unset bits in a partial initialization are proven unobservable. */
} xdc_source_local_object;
typedef struct xdc_source_callee_binding {
    uint64_t address;
    xdc_type_id result_type;
    const xdc_type_id *parameter_types;
    size_t parameter_count;
    bool indirect_result;
    bool variadic; /* Further arguments after parameter_count keep their IR types. */
    const char *convention;
    const char *leading_registers; /* Private x86 argument locations in declaration order. */
    unsigned narrow_format; /* A local printf wrapper's format argument, counted from one. */
    uint16_t structure16_bytes[8]; /* Size of each SPUSH@ parameter, or zero for an ordinary word. */
    char pointer_kinds[31]; /* Borrow no parameter storage from the lifter. */
} xdc_source_callee_binding;
/* Validated named SSA definitions, materialized at their original node. */
typedef struct xdc_source_value_binding {
    xdc_ir_id value;
    xdc_type_id type;
    const char *name;
} xdc_source_value_binding;
struct xdc_private_phi_slot;
typedef struct xdc_source_print_options {
    const char *name;
    xdc_ir_type return_type;     /* bits=0: explicitly void. */
    const xdc_ir_id *parameters; /* Ordered, actual PARAMETER node identities. */
    size_t parameter_count;
    xdc_source_dialect dialect;
    size_t output_limit;
    const xdc_type_graph *types;
    const xdc_source_type_binding *type_bindings;
    size_t type_binding_count;
    const unsigned char *private_stores; /* Proven unobservable STORE nodes. */
    xdc_type_id result_type;             /* NONE unless a direct typed result is declared. */
    const xdc_source_global_binding *globals;
    size_t global_count;
    const xdc_source_local_object *local_objects;
    size_t local_count;
    uint64_t frame_bytes; /* Exclusive uninitialized guest storage for executable lowering. */
    const xdc_source_callee_binding *callees;
    size_t callee_count;
    const xdc_source_value_binding *value_bindings;
    size_t value_binding_count;
    /* Borrowed, independently proven scalar stack-slot identities. These
     * preserve automatic DISPLAY storage names after memory SSA promotion. */
    const struct xdc_private_phi_slot *stack_values;
    size_t stack_value_count;
    /* DISPLAY image bytes. Strings can use either set. Only the second
     * set is validated immutable storage for extended floating literals. */
    const xxdecompiler_pseudoc_readonly *image_regions[2];
    size_t image_counts[2];
    /* Optional DISPLAY operand-order key per parameter (Ghidra storage
     * order: two incoming values in a commutative operation sort by it). */
    const uint64_t *parameter_keys;
    /* DISPLAY instruction comments (validated by the source adapter). */
    const xxdecompiler_source_comment *comments;
    size_t comment_count;
    /* DISPLAY function header comments (before the signature), in order. */
    const char *const *header_comments;
    size_t header_comment_count;
    const xdc_source_union_facet *union_facets;
    size_t union_facet_count; /* At most 64. */
    /* DISPLAY spelled with <stdint.h>/C types (int32_t, float, long double)
     * instead of Ghidra's (int4, float4, float10). */
    bool standard_types;
    /* DISPLAY: names of the architectural registers 0..register_name_count-1.
     * A register value that is undefined at entry (in_REG) or after a call
     * that clobbers it (extraout_REG) is then a named input, as Ghidra shows it. */
    const char *const *register_names;
    size_t register_name_count;
    /* A whole 16- or 32-bit value with its bytes reversed is printed as
     * BE16(v) or BE32(v): the memory of a big-endian program. */
    bool byte_swap_macros;
    uint32_t argument_registers; /* Registers the convention passes arguments in: never an unset in_REG variable. */
    const xxdecompiler_source_label *labels; /* Names for goto targets of irreducible flow. */
    size_t label_count;
    /* DISPLAY: local objects (indices) in the incoming argument area that are
     * stack parameters after the register ones, in order; they are declared
     * in the signature, not the body. */
    const size_t *stack_parameters;
    size_t stack_parameter_count;
    /* A Microsoft C calling convention keyword before the name, or NULL. */
    const char *convention;
    uint64_t register_sites[64]; /* Indirect calls of functions of this convention. */
    const char *register_site_convention;
    size_t register_site_count;
    uint64_t thiscall_sites; /* Entries with this in ECX and all other arguments on the stack. */
    uint64_t removing_sites[64]; /* x86-32: indirect calls whose callee removes its stack arguments. */
    size_t removing_site_count;
    bool esi_first; /* The first argument of this function is in ESI. */
    bool terminate_labels; /* A label that ends a block gets the statement C requires. */
    bool exact_negation; /* !(a < b) stays so: b <= a differs for a NaN. */
    /* "..." ends the parameters. variadic_offset is what lies between where
     * va_start points and SEGMENT_BASE 2 (xxdecompiler_variadic_body.h). */
    bool variadic;
    int64_t variadic_offset;
    const char *variadic_member; /* The va_list member that points there, or NULL: va_list is that pointer. */
    bool arguments_at_stack; /* No return address lies between SP and the stack arguments. */
    bool cplusplus;
    bool msvc_syntax;
    const char *(*data_slot)(const void *context, uint64_t address, unsigned bits, bool *pointer);
    const void *data_context;
    bool data_slot_needs_access;
    size_t returned_tls; /* Proven address of a thread-local global, index plus one. */
    const uint16_t *structure16_bytes; /* Sizes of the incoming real-mode stack parameters. */
    char pointer_kinds[48]; /* Register formals followed by stack formals. */
    const xxdecompiler_options *variable_options;
    uint64_t function_address;
    uint64_t explicit_locals;
    uint64_t first_access[64];
} xdc_source_print_options;

/* Shared source lowering, after finalize/analyze. On failure no source escapes.
 * Executable memory helpers operate on guest addresses and little-endian bytes;
 * they do not convert a 32-bit guest address into an invented host pointer.
 * Unknown calls, observable undefined bits and unsupported effects remain errors.
 * Caller owns result text and releases it with xxdecompiler_result_free. */
xxdecompiler_status xdc_source_print(const xdc_ir_graph *, const xdc_source_print_options *, xxdecompiler_result *);
#endif
