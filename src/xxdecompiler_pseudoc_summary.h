/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_SUMMARY_H
#define XXDECOMPILER_PSEUDOC_SUMMARY_H
#include "xxdecompiler_pseudoc_stack.h"

/* A bounded body proof, not a prototype-derived initialization promise.
 * Every formal is an entry PARAMETER. Exactly result_parameter is a pointer;
 * other parameters are scalar integers. The hidden-result object is a valid
 * writable result_bytes object disjoint from the callee's allocated frame.
 * This is the hidden-result ABI precondition, checked again against caller
 * actual storage by the integrating source layer. */
typedef struct xdc_summary_contract {
    const xdc_ir_id *parameters;
    size_t parameter_count, result_parameter;
    uint64_t result_bytes;
    const xdc_stack_proof *stack;
    size_t work_limit;
} xdc_summary_contract;
typedef struct xdc_summary_value {
    xdc_ir_op op;
    xdc_ir_type type;
    uint32_t inputs[3];
    unsigned input_count;
    uint64_t immediate; /* PARAMETER: formal index; otherwise operation data. */
} xdc_summary_value;
typedef struct xdc_summary_write {
    uint64_t offset;
    uint32_t value;
    unsigned bits;
} xdc_summary_write;
typedef struct xdc_summary {
    xdc_ir_type *parameter_types;
    size_t parameter_count, result_parameter;
    unsigned address_bits;
    uint64_t result_bytes;
    xdc_summary_value *values;
    size_t value_count;
    xdc_summary_write *writes;
    size_t write_count;
    bool fully_initializes_result;
    const char *error;
} xdc_summary;
typedef struct xdc_summary_instance {
    const xdc_ir_graph *graph;
    xdc_ir_id *actuals;
    size_t actual_count;
    xdc_ir_call_write *writes;
    size_t write_count;
    const char *error;
} xdc_summary_instance;

/* Requires an immutable finalized/analyzed body. Only one acyclic returning
 * path, void ABI carrier, no calls/volatile accesses/external reads, bounded
 * result writes, and exact private forwarding are accepted. Private saved ABI
 * values may remain undefined, but no observable result bit may do so.
 * Output owns its scalar expression DAG and survives destruction of the body. */
bool xdc_summary_build(const xdc_ir_graph *, const xdc_summary_contract *, xdc_summary *);
void xdc_summary_free(xdc_summary *);
/* Import pure expressions BEFORE creating the call in an open caller block.
 * Actuals are in formal order and must exactly match formal widths/classes.
 * Failure may leave unused nodes; discard the whole caller graph on failure. */
bool xdc_summary_instantiate(xdc_ir_graph *, const xdc_summary *, const xdc_ir_id *actuals, size_t count, xdc_ir_origin, xdc_summary_instance *);
/* Attaches a copy of the checked writes to an existing newly created call.
 * The call's scalar input list must exactly match the supplied formal order. */
bool xdc_summary_attach(xdc_ir_graph *, xdc_ir_id call, const xdc_summary_instance *);
void xdc_summary_instance_free(xdc_summary_instance *);
#endif
