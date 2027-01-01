/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_SOURCE_H
#define XXDECOMPILER_SOURCE_H
#include <xxdecompiler/xxdecompiler.h>
#include <xxdecompiler/xxdecompiler_types.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Explicit source types. I1 is a signed 8-bit char; BOOL is a logical Boolean
 * whose ABI byte is canonical 0 or 1. For a pointer, kind must be VOID and
 * pointee_kind supplies the scalar target (VOID permits void *). For a scalar,
 * is_pointer is false and pointee_kind must be VOID. Pointer size follows mode.
 * A nonzero type_ref uses function.types instead: all three legacy fields must
 * be zero. Graph types support scalar aliases, enums and nested pointers, and
 * AAPCS64 integer/pointer structure results larger than sixteen bytes through
 * hidden X8 storage, plus x64 binary32/binary64 scalar results in XMM0 and
 * explicitly placed scalar parameters in XMM0..15. Other aggregate ABI
 * classes, ARM floating parameters and vector types remain unsupported except
 * the explicitly selected X64_SYSV register aggregate class documented below.
 * Inferred x64 DISPLAY signatures can additionally report M128I for complete
 * packed integer leaf expressions. Explicit M128I placement is not supported. */
typedef struct xxdecompiler_source_type {
    xxdecompiler_type_kind kind;
    bool is_pointer;
    xxdecompiler_type_kind pointee_kind;
    xxdecompiler_type_ref type_ref; /* Nonzero refers to function.types. */
} xxdecompiler_source_type;
/* Inference describes the selected machine ABI and proven demanded storage;
 * it is not an original source declaration. No type graph references or source
 * names are invented. The fixed array is in canonical ABI argument order. */
typedef enum xxdecompiler_source_inference_model {
    XXDECOMPILER_SOURCE_INFERENCE_NONE = 0,
    XXDECOMPILER_SOURCE_INFERENCE_SYSV_AMD64_V1 = 1,
    XXDECOMPILER_SOURCE_INFERENCE_AAPCS32_V1 = 2,
    XXDECOMPILER_SOURCE_INFERENCE_AAPCS64_V1 = 3,
    XXDECOMPILER_SOURCE_INFERENCE_WIN64_V1 = 4,
    XXDECOMPILER_SOURCE_INFERENCE_X86_CDECL_V1 = 5 /* x86-32: STACK0+k slots, EAX result. */
} xxdecompiler_source_inference_model;
typedef struct xxdecompiler_source_inferred_parameter {
    unsigned register_index;
    xxdecompiler_source_type type;
} xxdecompiler_source_inferred_parameter;
typedef struct xxdecompiler_source_inferred_signature {
    xxdecompiler_source_inference_model model;
    xxdecompiler_source_type return_type;
    size_t parameter_count; /* At most sixteen entries; unused entries are zero. */
    xxdecompiler_source_inferred_parameter parameters[16];
} xxdecompiler_source_inferred_signature;
enum {
    XXDECOMPILER_SOURCE_X64_XMM0 = 32,
    XXDECOMPILER_SOURCE_X64_XMM15 = 47
};
/* SysV x64 DISPLAY own parameters only: stack argument slot k (the eight
 * bytes at incoming SP + 8 + 8k) for an integer or pointer formal of at most
 * eight bytes. Slots follow all six integer argument registers, in order.
 * Linux ARM64 DISPLAY: integer slots at SP + 8k after X0..X7. */
enum {
    XXDECOMPILER_SOURCE_X64_STACK0 = 64,
    XXDECOMPILER_SOURCE_X64_STACK15 = 79,
    XXDECOMPILER_SOURCE_X86_STACK31 = 95 /* x86-32: sixteen doubles use thirty-two words. */
};
/* A callee prototype recovered from this caller's own SysV register setup
 * and result use. descriptor_index names the opted-in input descriptor, or is
 * SIZE_MAX for a target synthesized by infer_unknown_callees (then named
 * func_0x%08x like an unloaded external address). used reports emitted calls. */
typedef struct xxdecompiler_source_inferred_callee {
    uint64_t address;
    size_t descriptor_index;
    char name[128];
    bool used;
    xxdecompiler_source_inferred_signature signature;
} xxdecompiler_source_inferred_callee;
typedef struct xxdecompiler_source_parameter {
    unsigned register_index; /* ARM: R0..R12/R14 or X0..X30. x64: RAX..R15
                              * in xxdecompiler_pseudoc_register order, excluding RSP.
                              * X64 FLOAT32/64 only: XMM0..15 use 32..47.
                              * X64 SysV DISPLAY own stack slots: 64..79. x86-32: 64..95. */
    xxdecompiler_source_type type;
    const char *name;
    bool unread; /* x86 callees: the body never looks at it, so a call that leaves the register undefined passes any value. */
    bool variadic_only; /* Windows on x64 callees: only a variadic body looks at it, past what it names. A register
                         * that a call destroyed before is no argument there: it is passed as 0. */
    uint16_t structure16_bytes; /* Real-mode callees only. A stack parameter may stand for
                                   this many bytes passed by value by SPUSH@. Later stack indices
                                   count the copy as one parameter. Zero for ordinary words. */
    char pointer_kind; /* DISPLAY: 'a' const char *, 'w' const UTF-16 wchar_t *, 'h' HWND. Zero for ordinary pointers. */
} xxdecompiler_source_parameter;
enum {
    XXDECOMPILER_SOURCE_MEMORY_READ = 1u,
    XXDECOMPILER_SOURCE_MEMORY_WRITE = 2u,
    XXDECOMPILER_SOURCE_MEMORY_UNKNOWN = 4u,
    XXDECOMPILER_SOURCE_MEMORY_VOLATILE = 8u
};
typedef struct xxdecompiler_source_callee {
    uint64_t address;
    const char *name; /* Distinct targets require distinct source names. */
    const xxdecompiler_source_parameter *parameters;
    size_t parameter_count;
    xxdecompiler_source_type return_type; /* Explicit VOID means no result. */
    uint64_t clobbered_registers;         /* Bit n denotes physical GPR n. X64 calls also
                                           * conservatively invalidate tracked XMM lanes
                                           * and the floating-point environment state. */
    unsigned memory_effects;              /* Zero explicitly promises no memory effects. */
    bool does_not_return;
    const uint8_t *code;          /* Optional body in the enclosing function's instruction mode. */
    const uint8_t *code_valid;    /* Optional code_size validity bytes. */
    size_t code_size;             /* Body starts at address; absent bodies retain declared effects.
                                   * Supplied indirect-result bodies require a checked summary;
                                   * unsupported bodies and contradictory contracts reject. */
    bool infer_prototype;         /* X64 only, no parameters, VOID placeholder and no body.
                                   * The caller's own SysV argument-register writes and
                                   * result reads select an unsigned integer/IEEE scalar
                                   * presentation prototype. It is not callee evidence:
                                   * clobbers and memory_effects must stay conservative.
                                   * result.source_inferred_callees reports it. */
    bool variadic;                /* X64 only: the declared parameters are the fixed ones; each
                                   * call site passes the further canonical GPR arguments its
                                   * own block writes (SSE variadic arguments unsupported). */
    uint32_t return_stack_offset; /* X64 DISPLAY only (Ghidra `map return sOFF TYPE`): nonzero
                                   * places the integer return_type (at most 8 bytes) in memory at
                                   * the callee's incoming SP + offset (8 + 8k... any byte offset
                                   * at least 8), not in a register. An inferred prototype then
                                   * infers only the parameters. */
    bool inline_body;             /* X64 DISPLAY only, requires code (Ghidra `option inline`):
                                   * calls are replaced by the body. A straight-line body ending
                                   * in one RET is cloned at every site; any other body is
                                   * spliced at its first site only. The output carries
                                   * "WARNING: Inlined function: NAME" header comments and a
                                   * "WARNING: Could not inline here" comment at each site left
                                   * as a call (later sites, or the analyzed function itself). */
    uint32_t dispatch_register;   /* X64/x86 DISPLAY: nonzero makes this callee a call
                                   * fixup (Ghidra guard_dispatch_icall): a call to it
                                   * transfers to the address in GPR dispatch_register - 1,
                                   * a proven constant callee, else the call site's
                                   * indirect prototype (an unknown target prints as in_REG). */
    uint32_t stack_pop;           /* x86-32: bytes of stack arguments the callee removes (RET n). */
    bool xmm_result;              /* x86-32 __vectorcall: a floating result comes back in XMM0. */
    bool upper_zero;              /* x64, ARM64: a 32-bit result leaves the upper half of RAX (X0) zero. */
    uint32_t runtime_helper;        /* x86-32: the runtime helper shifting EDX:EAX by CL: 1 left,
                                   * 2 logical right, 3 arithmetic right; 4 the /RTC1
                                   * stack check, which changes nothing. 15 is __dtol3,
                                   * XMM0 converted to signed EDX:EAX.
                                   * Windows x64: 1 __umodti3, two unsigned 128-bit arguments
                                   * by reference, result in XMM0. 2 setjmp with an implicit frame,
                                   * 5 __security_check_cookie, which leaves only the flags.
                                   * 32-bit ARM: 1 __aeabi_idiv(mod), 2 __aeabi_uidiv(mod),
                                   * 3 __aeabi_ldivmod, 4 __aeabi_uldivmod, 5 __aeabi_lasr,
                                   * 6 __aeabi_llsr, 7 __aeabi_llsl, 8 __aeabi_d2ulz, 9 __aeabi_read_tp. */
    uint32_t preserved_xmm;       /* X64/x86: bit n promises that the callee leaves XMMn untouched. */
    uint32_t format;              /* With variadic, a xxdecompiler_format_kind: the parameter format_parameter
                                   * (counted from 1) is a text that says which arguments follow. A call
                                   * of it is accepted where that text is a constant, or where the
                                   * function's call_arguments state them. */
    uint32_t format_parameter;
    bool format_wide;
    bool imported; /* A linkage stub can be in the image even when the callee is external. */
    bool require_prepared_arguments; /* During inference, an unmodified register proves no argument. */
} xxdecompiler_source_callee;
typedef enum xxdecompiler_source_flow_kind {
    XXDECOMPILER_SOURCE_CALL_RETURN = 1
} xxdecompiler_source_flow_kind;
typedef struct xxdecompiler_source_flow_override {
    uint64_t address;
    xxdecompiler_source_flow_kind kind;
    bool optional; /* x86: without effect, and no error, where no path leads to it. */
} xxdecompiler_source_flow_override;
typedef enum xxdecompiler_source_dialect {
    XXDECOMPILER_SOURCE_EXECUTABLE = 0,
    XXDECOMPILER_SOURCE_DISPLAY = 1
} xxdecompiler_source_dialect;
/* An explicitly declared local object at a stack offset relative to the
 * incoming SP (x64: 0 is the return slot; negative offsets are this frame).
 * It must lie inside proven allocated frame storage. Accesses render through
 * its name and members; passing exactly its address to a call exposes only
 * these bytes, which the call may then define. */
typedef struct xxdecompiler_source_local {
    int64_t stack_offset;
    /* Zero (DISPLAY only): rename the recovered implicit scalar slot that
     * starts at stack_offset, keeping its recovered type. */
    xxdecompiler_type_ref type_ref;
    const char *name;
} xxdecompiler_source_local;
typedef struct xxdecompiler_source_global {
    uint64_t address;
    xxdecompiler_type_ref type_ref;
    const char *name;
    /* DISPLAY: a symbol of this function's own scope at a static address
     * (Ghidra maps an address while a function is selected): declared in
     * the function body instead of at file scope. */
    bool function_scope;
} xxdecompiler_source_global;
/* A function-local name/type lock on a data-flow value, not a storage address.
 * The code address and complete Ghidra dynamic hash identify its early value
 * neighborhood. Inputs are borrowed and immutable during the call. Initial
 * support is x64 DISPLAY, attached method0 PIECE output from a completely proven
 * private-memory read, with a padding-free 8-byte INTEGER record/alias type.
 * Unsupported stages, incomplete candidate coverage, ambiguous or dead roots,
 * conflicting locks and any required name change fail without source. */
typedef struct xxdecompiler_source_value_binding {
    uint64_t address, hash;
    xxdecompiler_type_ref type_ref;
    const char *name;
} xxdecompiler_source_value_binding;
/* Ghidra `override dest rADDR KIND rTARGET`: the destination of the call, or
 * of the other operation (SYSCALL), at address becomes target. x64/x86
 * DISPLAY. CALL_CALL replaces a call's destination (direct or indirect);
 * CALLOTHER_CALL makes the operation a call; CALLOTHER_BRANCH makes it a
 * branch to target inside the analyzed function. A call destination needs a
 * callee descriptor (declared or inferred) at target. */
typedef enum xxdecompiler_source_dest_kind {
    XXDECOMPILER_SOURCE_DEST_CALL_CALL = 1,
    XXDECOMPILER_SOURCE_DEST_CALLOTHER_CALL = 2,
    XXDECOMPILER_SOURCE_DEST_CALLOTHER_BRANCH = 3
} xxdecompiler_source_dest_kind;
typedef struct xxdecompiler_source_dest_override {
    uint64_t address, target;
    xxdecompiler_source_dest_kind kind;
} xxdecompiler_source_dest_override;
/* The prototype of an indirect CALL site (Ghidra `override proto`, or a
 * function-pointer type): x64/x86 DISPLAY. Parameters use the callee
 * placement rules; the ABI's caller-saved registers are clobbered and memory
 * effects are unknown. The call prints as (*target)(arguments). */
typedef struct xxdecompiler_source_indirect_call {
    uint64_t address; /* The CALL instruction. */
    const xxdecompiler_source_parameter *parameters;
    size_t parameter_count;
    xxdecompiler_source_type return_type;
    uint32_t stack_pop; /* x86-32: bytes of stack arguments the callee removes. */
    bool stack_unproven; /* It may pass more on the stack: refused, unless the call turns out to be a direct one. */
} xxdecompiler_source_indirect_call;
/* A function in a C++ table of virtual functions. Tables whose functions at the
 * same place override one another are of one family. */
typedef struct xxdecompiler_source_virtual_function {
    uint64_t address;
    uint32_t slot; /* Its place in the table, from 0. */
    uint32_t family;
} xxdecompiler_source_virtual_function;
/* A Ghidra varnode symbol (`type varnode %REG(pc) TYPE NAME`): the value the
 * instruction at address writes to register_index (x64/x86 GPR order) is a
 * variable of an integer type and name. x64/x86 DISPLAY: the value, or the
 * PHI it alone feeds (Ghidra merges it into that variable), must be printed
 * as a variable; otherwise the request fails without source. */
typedef struct xxdecompiler_source_register_lock {
    uint64_t address;
    uint32_t register_index;
    xxdecompiler_type_ref type_ref;
    const char *name;
} xxdecompiler_source_register_lock;
/* A Ghidra union facet: the access written by the instruction at address
 * resolves its union type to field (a field index). The hash is the complete
 * dynamic hash of the written value; x64 DISPLAY consumes only an operation
 * output (write) facet whose instruction stores into a global of exactly
 * that union type. A facet not applied fails without source. */
typedef struct xxdecompiler_source_union_facet {
    uint64_t address, hash;
    xxdecompiler_type_ref type_ref;
    uint32_t field;
} xxdecompiler_source_union_facet;
/* Resolution records are owned by result and freed by result_free. They are
 * emitted only after the exact root is materialized with its locked name/type.
 * binding_index indexes the original input array; opcode uses Ghidra's p-code
 * number and input_slot=-1 identifies an operation output. */
typedef struct xxdecompiler_source_value_resolution {
    size_t binding_index;
    uint64_t address, hash;
    uint32_t width_bits, opcode;
    int32_t input_slot;
} xxdecompiler_source_value_resolution;
typedef enum xxdecompiler_source_abi {
    XXDECOMPILER_SOURCE_ABI_EXPLICIT = 0, /* Existing explicit placement contracts. */
    XXDECOMPILER_SOURCE_ABI_X64_SYSV = 1, /* System V AMD64 C aggregate placement. */
    /* Microsoft x64 scalar calling convention (DISPLAY): argument k uses RCX,
     * RDX, R8, R9 or XMM0..3 by position and type, later arguments the stack
     * slots after the 32-byte home area (STACK0+k at incoming SP + 8 + 8k);
     * RBX, RBP, RSI, RDI and R12..R15 are callee-saved; there is no red zone. */
    XXDECOMPILER_SOURCE_ABI_X64_WINDOWS = 2,
    /* x86-32 cdecl (DISPLAY, mode XXDECOMPILER_X86_32): every argument is in
     * the caller's argument area, STACK0+k at incoming SP + 4 + 4k (a value
     * wider than four bytes takes consecutive slots); the caller pops. EBX,
     * EBP, ESI and EDI are callee-saved. Integer and pointer results are in
     * EAX, 64-bit integers in EDX:EAX. */
    XXDECOMPILER_SOURCE_ABI_X86_CDECL = 3,
    /* As X86_CDECL, and an 8-byte record result is returned in EDX:EAX
     * (Microsoft C, padding-free INTEGER records). */
    XXDECOMPILER_SOURCE_ABI_X86_MSVC = 4,
    /* The other MSVC C conventions. The callee releases its stack arguments
     * (RET n). FASTCALL and VECTORCALL pass the first two arguments that fit
     * one register in ECX and EDX; VECTORCALL also passes float and double in
     * XMM0..5 and returns them in XMM0. DISPLAY only. */
    XXDECOMPILER_SOURCE_ABI_X86_STDCALL = 5,
    XXDECOMPILER_SOURCE_ABI_X86_FASTCALL = 6,
    XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL = 7,
    /* Register conventions of other Windows compilers, printed __fastcall and
     * __watcall: EAX, EDX, ECX (Borland -pr, GCC -mregparm=3) and EAX, EDX,
     * EBX, ECX (Watcom, whose callee preserves what it takes no argument in). */
    XXDECOMPILER_SOURCE_ABI_X86_BORLAND = 8,
    XXDECOMPILER_SOURCE_ABI_X86_WATCOM = 9,
    /* Motorola 68000, DISPLAY only: 4-byte arguments on the stack, the first
     * lowest, and the result in D0. STACK is the usual convention (arguments
     * at 4(A7); D0, D1, A0 and A1 free). CC68K is LADsoft's: the caller copies
     * A7 to A0 before the call and the callee reads its arguments from there;
     * D0-D2, A0 and A1 are free. */
    XXDECOMPILER_SOURCE_ABI_M68K_STACK = 40,
    XXDECOMPILER_SOURCE_ABI_M68K_CC68K = 41,
    XXDECOMPILER_SOURCE_ABI_I8080_AZTEC = 42,
    /* 8-bit processors, DISPLAY only. AVR_GCC: arguments in the register
     * pairs from r25:r24 down to r9:r8, the result in r24 upward. */
    XXDECOMPILER_SOURCE_ABI_AVR_GCC = 60,
    /* Z80_SDCC uses __sdcccall(1) from SDCC 4.2 onward. The first argument
     * is in A, HL or HL:DE for 8, 16 or 32 bits. The corresponding result
     * registers are A, DE and HL:DE. */
    XXDECOMPILER_SOURCE_ABI_Z80_SDCC = 61,
    /* MOS6502_CC65 uses cc65 2.19 fastcall. The last argument is in A,
     * A/X or A/X with sreg for 8, 16 or 32 bits. The callee removes earlier
     * arguments from the C stack. */
    XXDECOMPILER_SOURCE_ABI_MOS6502_CC65 = 62,
    /* MCS51_SDCC supports non-reentrant 8051 functions in the small and
     * large memory models of SDCC 4.x. The first argument and result use
     * DPL, DPH, B and A in order, with R4..R7 for the upper half of a
     * 64-bit value. Later arguments in fixed memory appear as memory accesses. */
    XXDECOMPILER_SOURCE_ABI_MCS51_SDCC = 63
} xxdecompiler_source_abi;
/* A DISPLAY instruction comment: rendered once as a block comment line
 * before the statement or construct produced by the block that contains the
 * instruction. Text is printable, without line breaks or comment
 * delimiters. Comments for code that renders nothing are not reported used. */
typedef struct xxdecompiler_source_comment {
    uint64_t address;
    const char *text;
} xxdecompiler_source_comment;
/* A DISPLAY code label: names the goto target starting at this address
 * (otherwise Ghidra's LAB_ name is used). Identifier text only. */
typedef struct xxdecompiler_source_label {
    uint64_t address;
    const char *name;
} xxdecompiler_source_label;
/* A body in the image that only stands for a function of variable arguments
 * (an import) begins with this instruction, which does nothing: a function
 * that jumps there may hand on more arguments than its own code reads.
 * RISC-V: ADDI x0, x0, 0x56. */
#define XXDECOMPILER_SOURCE_VARIADIC_X86 {0x0f, 0x1f, 0x80, 0x56, 0x41, 0x52, 0x49} /* NOP dword [rax + 0x49524156] */
#define XXDECOMPILER_SOURCE_VARIADIC_A64 0xd5032fdfu                                /* HINT #126 */
/* Every argument a direct call of a variadic callee passes, the fixed ones
 * first and placed as the callee's descriptor places them. */
typedef struct xxdecompiler_source_call_arguments {
    uint64_t address, target; /* The CALL instruction, and what it calls. */
    const xxdecompiler_source_parameter *parameters;
    size_t parameter_count;
} xxdecompiler_source_call_arguments;
/* A pointer the loader sets to a function before any code runs, and the
 * address that stands for the function. */
typedef struct xxdecompiler_source_import_slot {
    uint64_t slot, target;
} xxdecompiler_source_import_slot;
/* The system the code runs on, where that decides what a type or a variable
 * argument is. */
typedef enum xxdecompiler_source_system {
    XXDECOMPILER_SOURCE_SYSTEM_UNKNOWN = 0,
    XXDECOMPILER_SOURCE_SYSTEM_WINDOWS = 1,
    XXDECOMPILER_SOURCE_SYSTEM_LINUX = 2,
    XXDECOMPILER_SOURCE_SYSTEM_DARWIN = 3
} xxdecompiler_source_system;
/* An object-file relocation or literal pool entry. object identifies the
 * TLS object in the loader's layout, never a runtime TP value. */
typedef struct xxdecompiler_arm_tls {
    uint32_t literal, object;
    const char *name;
    unsigned bytes; /* Scalar size in bytes. Zero retains the ARM32 word default. */
} xxdecompiler_arm_tls;
typedef xxdecompiler_arm_tls xxdecompiler_tls_literal;
typedef struct xxdecompiler_source_function {
    xxdecompiler_family family; /* ARM or X86. No family inference. */
    uint32_t mode;              /* Explicit ARM_32/ARM_THUMB/ARM_64 or X86_64; little endian. */
    const uint8_t *code;
    const uint8_t *code_valid; /* Optional code_size bytes; zero means absent. x64: 3 states the last byte of a function. */
    size_t code_size;
    uint64_t address;
    const char *name;
    const xxdecompiler_source_parameter *parameters; /* Declaration order. */
    size_t parameter_count;
    xxdecompiler_source_type return_type;
    const xxdecompiler_source_callee *callees;
    size_t callee_count;
    const xxdecompiler_source_flow_override *flow_overrides;
    size_t flow_override_count; /* callreturn only: A64 external direct B; x64 direct CALL/JMP. */
    xxdecompiler_source_dialect dialect;
    const xxdecompiler_pseudoc_readonly *readonly_regions;
    size_t readonly_count;                     /* Immutable bytes; same contract as the scalar API. */
    bool infer_signature;                      /* Opt in with no parameters and a VOID return type. */
    const xxdecompiler_type_graph *types;      /* Borrowed finalized graph, optional. */
    const xxdecompiler_source_global *globals; /* Existing initialized external objects, not immutable bytes. */
    size_t global_count;                       /* At most 64 nonoverlapping target extents. Pointees may alias. */
    uint32_t redzone_bytes;                    /* Explicit x64 ABI storage below current SP, at most 128.
                                                * Zero grants none. This is exclusive writable callee
                                                * storage, initially undefined, and cannot cross a call.
                                                * The current proof accepts use only in leaf functions. */
    bool infer_return_type;                    /* X64 only, VOID placeholder, mutually exclusive with infer_signature.
                                                * Infer FLOAT32/64 XMM0 representation and complete SysV GPR demand
                                                * list from an unbound probe. Supplied parameters must cover that
                                                * exact list in order with matching integer32/64 carriers; names
                                                * and signedness remain locked to the supplied bindings. */
    xxdecompiler_source_abi abi;               /* Nonzero selections must match family/mode.
                                                * X64_SYSV additionally permits explicit function
                                                * and callee results that are natural padding-free
                                                * 8-byte integer structs, in RAX. Callee arguments
                                                * in this class consume one GPR in declaration
                                                * order, independently of scalar SSE arguments;
                                                * the full signature must fit the six GPR/eight
                                                * SSE registers. Own parameters additionally admit natural,
                                                * padding-free 8-byte structs whose INTEGER class is
                                                * proved with full-size nested integer/IEEE unions.
                                                * The raw carrier defines all 64 object bits; pure
                                                * SSE, pointer, padding, packed and stack classes
                                                * remain unsupported. */
    const xxdecompiler_source_value_binding *value_bindings;
    size_t value_binding_count; /* At most 64 distinct, fully consumed value locks. */
    const xxdecompiler_source_register_lock *register_locks;
    size_t register_lock_count; /* At most 16; each must name its variable. */
    const xxdecompiler_source_union_facet *union_facets;
    size_t union_facet_count; /* At most 64; each must be applied (source_facet_used_mask). */
    const xxdecompiler_pseudoc_readonly *table_regions;
    size_t table_count;               /* X64 only, at most 64 nonoverlapping immutable image regions.
                                       * Supplies only jump-table recovery, never ordinary LOAD
                                       * constant propagation. Any overlapping readonly_regions
                                       * bytes must agree. Existing readonly-only recovery remains
                                       * supported. A success mask bit means this descriptor
                                       * contributed verified table bytes, not all its bytes. */
    bool infer_unknown_callees;       /* X64 and AArch64: every direct call target without a descriptor
                                       * receives an inferred presentation prototype, a func_0x
                                       * name, the ABI caller-saved clobbers (SysV or AAPCS64) and
                                       * unknown memory effects. Calls inside supplied code remain
                                       * calls; callreturn override sites are call sites. */
    const uint64_t *excluded_callees; /* Targets infer_unknown_callees must leave unresolved,
                                       * for example declared but unrepresentable prototypes. */
    size_t excluded_callee_count;     /* At most 64. */
    /* Explicit indirect-site prototypes (at most 64). x64/x86 DISPLAY with a
     * type graph also derives the prototype of an indirect call whose target
     * is a loaded pointer-to-function member of a typed pointer. */
    const xxdecompiler_source_indirect_call *indirect_calls;
    size_t indirect_call_count;
    const xxdecompiler_source_dest_override *dest_overrides;
    size_t dest_override_count; /* Distinct decoded addresses. At most 64 on ARM64. */
    /* x64/x86 DISPLAY: print the analyzed data flow in Ghidra's `print raw`
     * notation instead of source. Varnodes are named by storage and defining
     * operation; memory is named by location, with SUBPIECE/PIECE across
     * overlapping widths, INDIRECT at a call and a guarding COPY at a return.
     * This dump describes this library's analyzed flow, not a replay of the
     * machine's own p-code: the lift normalizes sub-registers, folds
     * immutable loads, resolves computed branches and models calls by their
     * ABI contract. Whatever it cannot state faithfully fails the request. */
    bool raw_pcode;
    bool c_object_model;                     /* Every backend. Explicit C abstract-machine contract: incoming
                                              * pointers, loaded pointers and constants designate objects
                                              * that existed before entry, so stores through them cannot
                                              * reach this frame or the return continuation. Addresses
                                              * derived from the stack root keep every existing proof. */
    const xxdecompiler_source_local *locals; /* Requires types; at most 64, nonoverlapping. */
    size_t local_count;
    const xxdecompiler_source_comment *comments; /* DISPLAY only, at most 64 distinct addresses. */
    size_t comment_count;
    const xxdecompiler_source_label *labels; /* DISPLAY only, at most 64 distinct addresses. */
    size_t label_count;
    /* DISPLAY only. The code is compiled C: a division or an indirect call it
     * performs is stated as the C operation, whose conditions (a nonzero
     * divisor, no quotient overflow) were the source program's own. Off, such
     * a site must be proved not to fault. */
    bool msvc_c;
    /* Optional, with infer_unknown_callees: every mapped byte of the image the
     * code belongs to. A callee inside it is read for the arguments it takes,
     * which a call site alone cannot show when the caller passes on a register
     * it never wrote. */
    const uint8_t *image_code, *image_valid;
    size_t image_size;
    uint64_t image_address;
    /* code_size is the function's extent as its image states it, not merely
     * the bytes that follow its start. Only the assembly fallback reads it. */
    bool code_size_stated;
    /* Motorola 68000 (family XXDECOMPILER_FAMILY_M68K, mode
     * XXDECOMPILER_M68K_68000 or XXDECOMPILER_M68K_68020, an M68K abi, DISPLAY).
     * Memory is big-endian: the source reads and writes it through BE16 and
     * BE32, which reverse the bytes of a value of the host. The function's own
     * frame cells are private to it and are plain locals. Parameters and
     * callee parameters are stack slots (register_index 64..79) of 4 bytes.
     * With infer_unknown_callees a callee inside image_code is read for the
     * argument cells it takes and for whether it leaves a result; one outside
     * it needs an explicit prototype.
     * m68k_a5_known: A5 holds m68k_a5 at every entry (the base register of
     * the program's data), so d(A5) is that static address. */
    bool m68k_a5_known;
    uint32_t m68k_a5;
    const void *machine; /* The library's own; leave NULL. */
    bool regparm;        /* The library's own; leave false. */
    /* XXDECOMPILER_X86_16 only. Code addresses are linear from the program's
     * load segment (segment * 16 + offset); this is the linear address of the
     * code segment the function runs in, so address - segment_base is its IP.
     * Data addresses are offsets in the data segment (near data): SS = DS. */
    uint64_t segment_base;
    /* RISC-V and MIPS: the value gp holds throughout the program. X86_16: the
     * linear address of the data segment, where the startup code fixes it. */
    bool has_global_pointer;
    uint64_t global_pointer;
    /* 6502 (XXDECOMPILER_SOURCE_ABI_MOS6502_CC65): where the program's C
     * functions start. A call of one is a call; any other routine is the
     * runtime's and is followed through its instructions. global_pointer is
     * where the runtime's zero page starts (the C stack pointer).
     * On Windows x86-32 a following function bounds the destinations
     * of an unguarded switch in C display mode. On System V x64 the
     * sorted starts identify the functions of a callback table. */
    const uint64_t *function_starts;
    size_t function_start_count;
    /* Optional, for speed only: results are the same without it. Keeps what
     * was worked out about the code from one call to the next. */
    struct xxdecompiler_code_cache *code_cache;
    /* With msvc_c: calls of variadic callees whose arguments are stated (at
     * most 64). Those of the others come from their constant formats. */
    const xxdecompiler_source_call_arguments *call_arguments;
    size_t call_argument_count;
    xxdecompiler_source_system system;
    /* With msvc_c: import slots, by address. A call through a pointer loaded
     * from one is a call of the callee described at its target, if one is. */
    const xxdecompiler_source_import_slot *import_slots;
    size_t import_slot_count;
    /* x86: calls pass 0 for each argument the callee's body never looks at. For
     * a function that puts nothing defined there. */
    bool zero_unread;
    /* indirect_calls states only some of the sites: the others are read from
     * the code as if it stated none. */
    bool indirect_calls_partial;
    /* With msvc_c: the function itself takes "..." after its parameters, and
     * its variable arguments start this far from the incoming stack pointer.
     * Signature inference sets both; -1 where the code shows it takes none. */
    bool variadic;
    int32_t variadic_area;
    /* What the C text of this function would silently leave out in any mode,
     * known from the file and not from the code (a handler of exceptions).
     * Not NULL: the function is refused with this text. */
    const char *left_out;
    /* With msvc_c: the source is C++. What a register of "this" holds at a call
     * through a pointer is then passed, a constructor's own result is stated,
     * and so are the places a class result is written to. */
    bool cplusplus;
    /* With cplusplus: the functions of the program's tables of virtual
     * functions, by slot and then by family. */
    const xxdecompiler_source_virtual_function *virtual_functions;
    size_t virtual_function_count;
    bool cplusplus_itanium; /* The tables of virtual functions are laid out by the Itanium C++ ABI, not Microsoft's. */
    /* AArch64: functions that hand back their first argument, by what their
     * names say (constructors and destructors on Apple's systems); ascending. */
    const uint64_t *this_functions;
    size_t this_function_count;
    /* With cplusplus: what an exception does in the function (completed, see
     * xxdecompiler_eh.h), or NULL where the file has nothing about it. One that
     * catches is refused; of one that only cleans up the normal path is written,
     * under a comment that says so (result.source_is_partial). */
    const struct xxdecompiler_eh_function *eh;
    uint64_t dynamic_cast_function; /* With cplusplus_itanium: __dynamic_cast, where the file names it; the ABI says what it takes. */
    bool cplusplus_this_is_argument; /* `this` is passed like any first argument (Borland: on the stack, Watcom: in EAX). */
    bool msvc_syntax; /* Use Visual C compiler keywords for C text, including __declspec(noreturn). */
    bool x87_extended; /* x86 compiler with 80-bit long double. */
    bool x64_vectorcall; /* X64_WINDOWS: scalar FP positions five and six use XMM4 and XMM5. */
    /* DISPLAY: a full-width read of this slot yields the address of the
     * named data object. Return a borrowed name or NULL for other reads.
     * Set *pointer if the object itself is known to store a pointer. */
    const char *(*data_slot)(const void *context, uint64_t address, unsigned bits, bool *pointer);
    const void *data_context;
    /* Optional names and inferred signatures from other definitions of
     * the same image. Only for synthesized direct callees. A signature
     * with model NONE supplies only the name. At most 64 entries. */
    const xxdecompiler_source_inferred_callee *local_declarations;
    size_t local_declaration_count;
    /* Optional TLS object bindings, at most 64. Keep the ARM32 field names
     * for clients using local-exec literal pools. */
    union {
        const xxdecompiler_tls_literal *tls_literals;
        const xxdecompiler_arm_tls *arm_tls;
    };
    union {
        size_t tls_literal_count;
        size_t arm_tls_count;
    };
    /* Linker-resolved words in a static ELF global offset table. Used
     * only to bind format references into separate immutable regions. */
    uint32_t static_got_address, static_got_size;
    /* Object files need not distinguish imported data from code. Only
     * request a name for a slot whose loaded address is dereferenced. */
    bool data_slot_needs_access;
    /* X86_16 only, for a DOS runtime using INT 34h..3Dh for x87 operations. */
    bool dos_fp_emulator;
    /* A complete x64 function, unlike a display snippet, must honor the
     * ABI even when no path reloads a particular callee-saved register. */
    bool require_preserved_registers;
    /* Flattened Win64 catch returning through an epilogue alone. The RAX
     * used for the continuation is not an integer result of the function. */
    bool x64_catch_epilogue;
    /* A flattened Microsoft x86 function keeps its original frame layout
     * but no handler table. See xxdecompiler_eh_function. */
    uint32_t x86_registration_depth;
    /* Optional parsed form of options->prototypes for a translation unit.
     * The image can assign local C names after parsing. Borrowed, in the
     * original declaration order, ignored when prototypes are disabled. */
    const struct xxdecompiler_prototype *unit_prototypes;
    size_t unit_prototype_count;
    /* AArch64: optional code_size bytes at address before resolving BR/BLR
     * to direct imports. The target register limits argument inference. */
    const uint8_t *a64_original_code;
    /* Optional immutable, aligned 64-bit function pointers supplied by
     * the loader. With data_context, return true and the target address
     * for an exact slot, false elsewhere. Must agree with readonly_regions. */
    bool (*function_slot)(const void *context, uint64_t address, uint64_t *target);
} xxdecompiler_source_function;

/* The cache belongs to the caller, who may use it for any images, but in one
 * thread at a time: a thread that decompiles has its own. Creation returns
 * NULL when there is no memory (which code_cache takes); NULL may be freed. */
typedef struct xxdecompiler_code_cache xxdecompiler_code_cache;
xxdecompiler_code_cache *xxdecompiler_code_cache_create(void);
void xxdecompiler_code_cache_free(xxdecompiler_code_cache *cache);
/* The addresses, ascending, one past the last byte of every function whose
 * extent the image states (an exception table, symbol sizes). A function that
 * ends in a call, or in a call and one NOP, never gets control back from it.
 * The list is not copied and must outlive the cache's use. */
void xxdecompiler_code_cache_ends(xxdecompiler_code_cache *cache, const uint64_t *ends, size_t count);

/* All inputs are borrowed for this call. Initialize result to zero and free it
 * with xxdecompiler_result_free before reuse. The three resource limits in
 * options apply; legacy pseudoc option flags do not apply to this interface.
 * Unknown callees, undefined observable bits, unsupported contracts, and
 * unconsumed flow overrides fail without source. Scalar parameters define only
 * their declared low bits (BOOL defines its canonical low byte). A BOOL return
 * requires a proven canonical ABI byte. Boolean callee arguments currently
 * require an unsupported additional canonical-byte proof and are rejected.
 * Executable output uses fixed-width guest bit patterns and explicit memory
 * helpers. Under X64_SYSV, supported register aggregate function/callee results
 * and aggregate arguments/parameters use uint64_t raw bits in executable output; the low byte is the first
 * target object byte. A caller or callback must use that declared raw-integer
 * ABI or a bridge, rather than assuming the host's aggregate calling convention.
 * Display output declares target structures and fields; it is not host C
 * portability evidence. ARM32 multi-register 64-bit scalars are not yet supported.
 * The x64 backend represents binary32/binary64 results in XMM0 and explicit
 * parameters in their selected XMM register. FLOAT32 defines only low32 bits;
 * its upper bits remain undefined. ARM floating-point placement is unsupported.
 * Executable x64 floating-point operations use raw-bit runtime helpers:
 * xdc_x86_cvtsi32_f32(uint32_t), xdc_x86_cvtsi64_f32(uint64_t),
 * xdc_x86_cvtsi32_f64(uint32_t), xdc_x86_cvtsi64_f64(uint64_t),
 * xdc_x86_mul_f32(uint32_t,uint32_t), xdc_x86_mul_f64(uint64_t,uint64_t),
 * xdc_x86_add_f32(uint32_t,uint32_t), xdc_x86_add_f64(uint64_t,uint64_t),
 * xdc_x86_sub_f32(uint32_t,uint32_t), xdc_x86_sub_f64(uint64_t,uint64_t),
 * xdc_x86_div_f32(uint32_t,uint32_t), xdc_x86_div_f64(uint64_t,uint64_t),
 * xdc_x86_cvtui64_f32(uint64_t), xdc_x86_cvtui64_f64(uint64_t),
 * xdc_x86_convert_f32_f64(uint32_t), xdc_x86_convert_f64_f32(uint64_t),
 * xdc_x86_compare_f32(uint32_t,uint32_t,unsigned),
 * xdc_x86_compare_f64(uint64_t,uint64_t,unsigned),
 * xdc_x86_cvtt_f32_i32(uint32_t), xdc_x86_cvtt_f32_i64(uint32_t),
 * xdc_x86_cvtt_f64_i32(uint64_t), xdc_x86_cvtt_f64_i64(uint64_t).
 * Truncating conversions return uint32_t/uint64_t raw signed-integer bits;
 * masked invalid conversion returns the x86 integer-indefinite encoding.
 * They consume full IEEE input bits and preserve MXCSR status/trap order.
 * They truncate independently of rounding control; DAZ and exception masks
 * still apply. Display casts denote those target semantics, not host-C behavior
 * for NaNs, infinities or unrepresentable integer results.
 * Numeric results use uint32_t for f32 and uint64_t for f64. Comparison returns
 * uint8_t packed CF/PF/ZF in bits 0/1/2, other bits zero; its third argument is
 * zero for COMI (any NaN signals invalid), one for UCOMI (only sNaN does).
 * Each helper consumes
 * and updates the same thread-local guest MXCSR, honoring rounding, DAZ/FTZ,
 * exception masks, sticky status and target trap delivery before returning.
 * Unsigned conversion helpers implement the checked sign-split algorithm:
 * values below 2^63 use signed conversion; higher values convert
 * (value >> 1) | (value & 1), then double by scalar SSE addition. A generic
 * graph proof may replace that complete region with this single operation.
 * A trap must prevent subsequent generated operations. Host floating-point
 * state is not a substitute for this guest contract. Every dynamic operation
 * executes once even when its numeric result is unused.
 * Display floating-point literals are typed by their analyzed target format;
 * an unsuffixed decimal in a float4 expression denotes binary32, not C double.
 * Display unary minus and ABS on floating values change only the sign bit;
 * they preserve signaling encodings. FLOAT4_COMPARE/FLOAT8_COMPARE expose
 * packed comparison flags when the result cannot be written as a predicate.
 * Their mode and effects follow the corresponding executable helper contract.
 * Display omits the explicit environment-token plumbing and is not evidence
 * of host-C floating-point, NaN-payload or exception equivalence. Executable
 * output preserves raw literal bits and the ordered helper operations.
 * FLOAT4_BITS/FLOAT8_BITS in display output reinterpret an integer encoding
 * without arithmetic, rounding, or NaN quieting; FLOAT4_RAW_BITS/FLOAT8_RAW_BITS
 * perform the inverse reinterpretation. These are target pseudocode intrinsics.
 * Recovered private aggregate storage in executable output additionally uses
 * xdc_private_stack_allocate(uint64_t bytes, unsigned alignment) and
 * xdc_private_stack_release(uint64_t guest_base, uint64_t bytes). Allocation
 * must provide exclusive writable guest memory of the requested extent and
 * alignment, without address wrap; release ends that allocation's lifetime.
 * Allocation must succeed or terminate execution. It does not initialize bytes.
 * Memory helpers and emitted callees must use the same guest address space.
 * Display output uses target local objects after the same initializedness and
 * nonescaping lifetime proofs. No host layout or pointer ABI is implied.
 * The function envelope treats ordinary decoded calls/returns according to
 * the supplied ABI; input snippets may omit frame prologues. Explicit writes
 * redirecting LR/X30 are not ordinary returns. Restored links require exact
 * saved-value proof; unknown memory effects are not assumed to preserve them.
 * Signature inference is optional and bounded to scalar AAPCS argument
 * registers R0-R3, X0-X7, or SysV x64 RDI/RSI/RDX/RCX/R8/R9. It derives demands from observable operations and
 * supplied callee signatures, then repeats lifting with explicit bindings.
 * Unknown callees, non-argument live-ins, destroyed bits, and inconsistent
 * result representations fail. An untouched return register means void;
 * a written result is inferred only when all returning paths agree. This
 * recovers an ABI interpretation, not an original source declaration. */
xxdecompiler_status xxdecompiler_decompile_source_function(const xxdecompiler_source_function *function, const xxdecompiler_options *options,
                                                           xxdecompiler_result *result);

/* Position-independent x86-32 code reads its own address by a call: of a
 * helper that loads the return address into a register, or of the next
 * instruction, which pops it. Each such sequence in the mapped image is
 * replaced, at the same size, by the MOV of that constant. valid may be NULL.
 * Returns how many were replaced. */
size_t xxdecompiler_x86_resolve_pic(uint8_t *code, const uint8_t *valid, size_t size, uint64_t address);

#ifdef __cplusplus
}
#endif
#endif
