/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_X64_RUNNER_H
#define XXDECOMPILER_X64_RUNNER_H
#include <xxdecompiler/xxdecompiler_source.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {
    XXDECOMPILER_X64_MACHINE_CONTEXT_V1 = 1
};
typedef struct xxdecompiler_x64_runner {
    const uint8_t *code, *code_valid;
    size_t code_size;
    uint64_t address;
    const char *name;
    const xxdecompiler_type_graph *types;
    const xxdecompiler_source_global *globals;
    size_t global_count;
    const xxdecompiler_pseudoc_readonly *readonly_regions;
    size_t readonly_count;
    xxdecompiler_source_dialect dialect;
} xxdecompiler_x64_runner;

/* Separate explicit x86-64 little-endian machine-context execution model.
 * This does not infer an ordinary function prototype or promise preservation
 * of ABI registers, stack storage or a return continuation. All entry GPR,
 * RFLAGS, XMM and MXCSR values come from the supplied runtime context. Named
 * globals annotate target addresses; they do not establish alias separation
 * from the stack or any other guest memory. No private-frame rewrite is used.
 *
 * Initial scope is one linear path ending in an unprefixed near RET, with MOV,
 * scalar SSE moves/division, same-register PXOR, PUSH/POP and NOP. Unsupported
 * instruction semantics, prefixes and control flow fail without source.
 * Executable source uses xxdecompiler_x64_runtime.h and returns a transfer or
 * fault event. Its checked memory/FP helpers, instruction commits and explicit
 * RET operation are mandatory; replaying the original function is not a helper.
 * Display is target pseudocode with the same explicit machine-context envelope
 * and ordered effects; it does not declare an ordinary host-C ABI function.
 * DISPLAY uses target float4/float8 types and FLOAT4_BITS/FLOAT8_BITS raw
 * reinterpretation intrinsics. Canonical INFINITY and signed NAN denote exact
 * target IEEE encodings. X64_GLOBAL(machine,address,bytes) is a checked target
 * write-lvalue resolver: it checks the entire write before mutation and faults
 * nonlocally to the machine dispatcher on failure. It uses the same guest
 * memory as runtime.load/store. This is not a portable host-C pointer cast:
 * a host harness must independently establish alignment, representation and
 * alias legality or interpret the target lvalue. Only exact FLOAT32/64 whole
 * stores currently consume global bindings; other accesses retain raw helpers.
 * The runtime must validate immutable instruction/readonly bytes and the
 * supported execution environment before any instruction effect occurs.
 *
 * Only the three resource limits in options apply; legacy pseudoc flags are
 * ignored. Inputs are borrowed. Zero-initialize result and free before reuse. On success
 * source_machine_model is XXDECOMPILER_X64_MACHINE_CONTEXT_V1 and
 * source_machine_code_size is the decoded prefix through RET, which may be
 * shorter than code_size. source_global_used_mask records only actual resolved
 * memory operations. Failure publishes neither source nor metadata proof. */
xxdecompiler_status xxdecompiler_decompile_x64_runner(const xxdecompiler_x64_runner *, const xxdecompiler_options *, xxdecompiler_result *);
#ifdef __cplusplus
}
#endif
#endif
