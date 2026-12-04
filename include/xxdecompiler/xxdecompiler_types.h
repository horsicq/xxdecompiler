/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_TYPES_H
#define XXDECOMPILER_TYPES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct xxdecompiler_type_graph xxdecompiler_type_graph;
typedef uint32_t xxdecompiler_type_ref;
/* Zero is invalid, and may select a legacy scalar descriptor in source APIs.
 * Every nonzero reference belongs to exactly one graph; references are stable
 * throughout that graph's lifetime. Names/definitions are owned by the graph. */
#define XXDECOMPILER_TYPE_REF_NONE ((xxdecompiler_type_ref)0)
#define XXDECOMPILER_TYPE_OFFSET_AUTO UINT64_MAX
typedef enum xxdecompiler_type_node_kind {
    XXDECOMPILER_TYPE_NODE_VOID,
    XXDECOMPILER_TYPE_NODE_BOOL,
    XXDECOMPILER_TYPE_NODE_INTEGER,
    XXDECOMPILER_TYPE_NODE_FLOAT,
    XXDECOMPILER_TYPE_NODE_POINTER,
    XXDECOMPILER_TYPE_NODE_ARRAY,
    XXDECOMPILER_TYPE_NODE_STRUCT,
    XXDECOMPILER_TYPE_NODE_UNION,
    XXDECOMPILER_TYPE_NODE_ENUM,
    XXDECOMPILER_TYPE_NODE_FUNCTION,
    XXDECOMPILER_TYPE_NODE_ALIAS
} xxdecompiler_type_node_kind;
typedef enum xxdecompiler_float_format {
    XXDECOMPILER_FLOAT_NONE,
    XXDECOMPILER_FLOAT_BINARY16,
    XXDECOMPILER_FLOAT_BINARY32,
    XXDECOMPILER_FLOAT_BINARY64,
    XXDECOMPILER_FLOAT_X87_80,
    XXDECOMPILER_FLOAT_BINARY128
} xxdecompiler_float_format;
typedef struct xxdecompiler_type_target {
    unsigned pointer_bytes, pointer_alignment;
    bool little_endian;
    uint64_t max_object_size;
    unsigned max_alignment;
} xxdecompiler_type_target;
typedef struct xxdecompiler_type_scalar {
    xxdecompiler_type_node_kind kind; /* BOOL, INTEGER or FLOAT. */
    unsigned value_bits;
    bool is_signed; /* Integer only. Bool/float must use false. */
    uint64_t bytes;
    unsigned alignment;
    xxdecompiler_float_format float_format;
} xxdecompiler_type_scalar;
typedef struct xxdecompiler_type_field {
    const char *name; /* NULL only for anonymous struct/union members. */
    xxdecompiler_type_ref type;
    uint64_t offset;    /* AUTO, or explicit target byte offset. */
    unsigned alignment; /* Input: 0/minimum after pack. Query: effective alignment. */
    /* Nonzero: a bitfield of this many bits (integer, bool or enum type,
     * AUTO offset). Query: offset is the byte offset of its aligned storage
     * unit and bit_offset the little-endian bit position inside that unit. */
    unsigned bit_width;
    unsigned bit_offset; /* Query only. */
} xxdecompiler_type_field;
typedef struct xxdecompiler_type_record_layout {
    unsigned pack;      /* 0: natural; power-of-two cap otherwise. */
    unsigned alignment; /* 0: inferred; minimum record alignment otherwise. */
    uint64_t size;      /* 0: inferred; explicit aligned target tail size otherwise. */
} xxdecompiler_type_record_layout;
typedef struct xxdecompiler_type_enumerator {
    const char *name;
    uint64_t value; /* Canonical underlying-width bit pattern. */
} xxdecompiler_type_enumerator;
typedef struct xxdecompiler_type_info {
    xxdecompiler_type_node_kind kind;
    const char *name;
    bool defined, sized, is_signed;
    unsigned value_bits;
    xxdecompiler_float_format float_format;
    uint64_t bytes;
    unsigned alignment;
    xxdecompiler_type_ref element; /* Pointee, element, enum base, alias or result. */
    uint64_t count;                /* Array length. */
    size_t field_count, enumerator_count, parameter_count;
    bool variadic;
    xxdecompiler_type_record_layout record_layout; /* Original record contract. */
} xxdecompiler_type_info;

/* No target property is inferred from the host. Limits of zero select bounded
 * defaults (4096 types/65536 members). Invalid contracts produce a handle with
 * a sticky error; NULL denotes failure to allocate the handle itself.
 * Identity strings are copied verbatim (1..256 bytes), without flattening or
 * identifier escaping. Renderers must separately validate spelling. */
xxdecompiler_type_graph *xxdecompiler_types_create(const xxdecompiler_type_target *, size_t type_limit, size_t member_limit);
void xxdecompiler_types_free(xxdecompiler_type_graph *);
const char *xxdecompiler_types_error(const xxdecompiler_type_graph *);
bool xxdecompiler_types_is_finalized(const xxdecompiler_type_graph *);
size_t xxdecompiler_types_count(const xxdecompiler_type_graph *);
bool xxdecompiler_types_get_target(const xxdecompiler_type_graph *, xxdecompiler_type_target *);
xxdecompiler_type_ref xxdecompiler_types_find(const xxdecompiler_type_graph *, const char *full_identity);
xxdecompiler_type_ref xxdecompiler_types_add_void(xxdecompiler_type_graph *, const char *name);
xxdecompiler_type_ref xxdecompiler_types_add_scalar(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_scalar);
xxdecompiler_type_ref xxdecompiler_types_add_pointer(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_ref pointee);
/* A named relative pointer (Ghidra "pointer setting NAME PARENT offset N"):
 * its value addresses offset bytes inside the parent record. The parent must
 * be a struct or union whose finalized size exceeds offset. */
xxdecompiler_type_ref xxdecompiler_types_add_relative_pointer(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_ref parent, uint64_t offset);
xxdecompiler_type_ref xxdecompiler_types_add_array(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_ref element, uint64_t count);
xxdecompiler_type_ref xxdecompiler_types_add_alias(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_ref);
xxdecompiler_type_ref xxdecompiler_types_declare_record(xxdecompiler_type_graph *, xxdecompiler_type_node_kind, const char *name);
bool xxdecompiler_types_define_record(xxdecompiler_type_graph *, xxdecompiler_type_ref, const xxdecompiler_type_field *, size_t, xxdecompiler_type_record_layout);
xxdecompiler_type_ref xxdecompiler_types_add_enum(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_ref underlying, const xxdecompiler_type_enumerator *,
                                                  size_t);
xxdecompiler_type_ref xxdecompiler_types_add_function(xxdecompiler_type_graph *, const char *name, xxdecompiler_type_ref result, const xxdecompiler_type_ref *parameters,
                                                      size_t, bool variadic);
/* Finalization checks target layouts and by-value cycles. Pointers to incomplete
 * records are permitted; incomplete objects have no size. Bitfields use the
 * SysV/GCC allocation (a field moves to the next storage unit of its declared
 * type only when it would straddle one); flexible arrays and qualifiers
 * require future explicit representations, not defaults. */
bool xxdecompiler_types_finalize(xxdecompiler_type_graph *, size_t work_limit);
/* Layout queries require a successfully finalized graph. All returned strings
 * are borrowed until free; queries clear their output on failure. Offsets and
 * alignments are target bytes, including explicit packing/padding. */
bool xxdecompiler_types_get_info(const xxdecompiler_type_graph *, xxdecompiler_type_ref, xxdecompiler_type_info *);
bool xxdecompiler_types_get_field(const xxdecompiler_type_graph *, xxdecompiler_type_ref, size_t, xxdecompiler_type_field *);
bool xxdecompiler_types_get_enumerator(const xxdecompiler_type_graph *, xxdecompiler_type_ref, size_t, xxdecompiler_type_enumerator *);
bool xxdecompiler_types_get_parameter(const xxdecompiler_type_graph *, xxdecompiler_type_ref, size_t, xxdecompiler_type_ref *);
#ifdef __cplusplus
}
#endif
#endif
