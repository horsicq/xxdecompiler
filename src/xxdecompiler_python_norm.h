/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_NORM_H
#define XDC_PYTHON_NORM_H
#include "xxdecompiler_python_input.h"
#include "xxdecompiler_support.h"
#define PY_MAX_OPS 262144u
#define PY_MAX_STACK 4096u
#define PY_NO_INDEX UINT32_MAX
enum
{
    PY_INPLACE = 1,
    PY_NULL = 2,
    PY_METHOD = 4,
    PY_BOOL = 8,
    PY_POP = 16,
    PY_JUMP = 32,
    PY_COND = 64,
    PY_STOP = 128,
    PY_GEN_SKIP = 256,
    PY_GEN_EXPR = 512,
    PY_SETUP = 1024,
    PY_ASYNC_FOR = 8192
};
typedef struct py_op
{
    uint32_t id, arg, flags, offset, target, raw_arg, gen_depth, restore_target;
    uint8_t raw_opcode;
    bool gen_gap;
    bool cleanup_gap;
    bool cleanup_copy_gap;
    bool comp_filter_jump; /* Comprehension filter jump retained in the protected range. */
    bool input_restore; /* R4: STORE_FAST consumes a possibly-unbound saved local. */
    xxbyte_instruction raw;
} py_op;
typedef struct py_norm
{
    py_op *ops;
    uint32_t *offsets;
    size_t count, units;
    bool generator, legacy_state, legacy_handler_literal_replay;
    uint32_t *legacy_literal_peaks;
} py_norm;
bool py_normalize(const xxbyte_python_code_view *, xdc_arena *, size_t *, py_norm *, xxdecompiler_unit_code_result *);
void py_reason(xxdecompiler_unit_code_result *, const py_op *, const char *);
typedef struct py_block
{
    uint32_t first, end;
} py_block;
typedef struct py_exception
{
    uint32_t first, end, target, depth, lasti, handler_items;
} py_exception;
/* Decode the ordered raw table before any protocol erases instructions.
 * Entries use canonical indexes and retain depth/lasti ownership. */
bool py_exception_entries(const xxbyte_python_code_view *, const py_norm *, xdc_arena *,
    py_exception **, size_t *, xxdecompiler_unit_code_result *);
typedef struct py_cfg
{
    xdc_graph normal;
    py_block *blocks;
    uint32_t *block_at;
    py_exception *exceptions;
    size_t exception_count;
    uint8_t *flow_reachable;
    int32_t *input_depths; /* R4: validated original block-entry stack depths. */
} py_cfg;
bool py_graphs(const xxbyte_python_code_view *, const py_norm *, xdc_arena *, py_cfg *, xxdecompiler_unit_code_result *);
bool py_legacy_exceptions(const xxbyte_python_code_view *, const py_norm *, xdc_arena *, py_cfg *, xxdecompiler_unit_code_result *);
bool py_handler_graphs(const py_norm *, py_cfg *, xxdecompiler_unit_code_result *);
/* Identity zero is never a value. A phi is tied to its block and stack slot,
 * not to the spelling or equality of the incoming expressions. */
typedef enum py_type
{
    PY_VALUE,
    PY_NULL_VALUE,
    PY_METHOD_VALUE,
    PY_ITERATOR,
    PY_EXCEPTION,
    PY_LASTI,
    PY_PHI,
    PY_CELL,
    PY_EXCEPTION_SAVED,
    PY_COMP_SAVE,
    PY_WITH_EXIT
} py_type;
typedef struct py_value
{
    uint64_t identity;
    uint32_t effect;
    py_type type;
} py_value;
bool py_dataflow(const xxbyte_python_code_view *, const py_norm *, const py_cfg *, xdc_arena *, xxdecompiler_unit_code_result *);
#endif
