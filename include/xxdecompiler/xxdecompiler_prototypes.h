/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PROTOTYPES_H
#define XXDECOMPILER_PROTOTYPES_H
#include <xxdecompiler/xxdecompiler_source.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Prototypes of functions whose code the image does not hold: the C runtime,
 * Windows, POSIX, and those a person states as C text.
 *
 * A prototype is a list of letters, one a parameter, after the result's:
 *   v void       i, u int and unsigned    l, L long and unsigned long
 *   q, Q 64-bit  h, H 16-bit  b, B 8-bit  n, z ssize_t and size_t
 *   w wchar_t    p any pointer            f, d float and double
 * How wide l, n, z, w and p are is the target's to say. */
enum { XXDECOMPILER_PROTOTYPE_PARAMETERS = 16, XXDECOMPILER_PROTOTYPE_ARGUMENTS = 31 };
typedef enum xxdecompiler_prototype_set {
    XXDECOMPILER_PROTOTYPES_POSIX = 0,  /* ELF and Mach-O. */
    XXDECOMPILER_PROTOTYPES_WINDOWS = 1 /* PE. */
} xxdecompiler_prototype_set;
/* What says which variable arguments a call passes. */
typedef enum xxdecompiler_format_kind {
    XXDECOMPILER_FORMAT_NONE = 0,
    XXDECOMPILER_FORMAT_PRINTF = 1,
    XXDECOMPILER_FORMAT_SCANF = 2,
    XXDECOMPILER_FORMAT_WSPRINTF = 3, /* Windows' own: no '*' and no floating conversion. */
    XXDECOMPILER_FORMAT_OPEN = 4,     /* The flags of open(): a mode follows O_CREAT. */
    XXDECOMPILER_FORMAT_SCANF_S = 5   /* sscanf_s: a size, an unsigned int, follows the place of each text. */
} xxdecompiler_format_kind;
typedef struct xxdecompiler_prototype {
    char name[128];
    char result;
    char parameters[XXDECOMPILER_PROTOTYPE_PARAMETERS + 1]; /* The fixed ones. */
    char convention; /* x86-32: 'c' __cdecl, 's' __stdcall, 't' __thiscall; 0: not stated, __cdecl. */
    bool variadic;
    bool does_not_return;
    bool pointer;                 /* Parsed text: `T (*)(...)`, a call through a pointer. */
    xxdecompiler_format_kind format;
    unsigned char format_parameter; /* Counted from 1. */
    bool format_wide;               /* A wchar_t text. */
    bool has_address;               /* Parsed text: `@ADDRESS` followed. */
    char problem[160];              /* Parsed text: room for its message. */
    uint64_t address;
    /* Extra information for pointer parameters ('p'). Zero means opaque,
     * 'a' const char *, 'w' const wchar_t *, 'h' a nullable window handle. */
    char pointer_kinds[XXDECOMPILER_PROTOTYPE_PARAMETERS];
    char result_pointer_kind; /* Same codes for a pointer return type. */
    /* Optional references in a borrowed, target-specific type graph. */
    const struct xxdecompiler_type_graph *types;
    uint32_t result_ref, parameter_refs[XXDECOMPILER_PROTOTYPE_PARAMETERS];
} xxdecompiler_prototype;
/* The machine and the system a prototype is placed for. */
typedef struct xxdecompiler_prototype_target {
    xxdecompiler_family family;
    uint32_t mode;
    xxdecompiler_source_abi abi;
    bool windows, apple;
    bool hard_float; /* ARM_32 and THUMB: floating arguments in VFP registers. */
} xxdecompiler_prototype_target;
/* By its exact name, the file format's decoration removed. */
bool xxdecompiler_prototype_find(xxdecompiler_prototype_set set, const char *name, xxdecompiler_prototype *found);
/* x86 PE _name@N: the suffix states a stack byte count. In the absence
 * of types, use one unsigned word per slot and assume a word result. */
bool xxdecompiler_prototype_stdcall(const char *decorated, xxdecompiler_prototype *found);
/* `double name(int, const char *, ...)`, `int (*)(double)@0x401020`: one C
 * declaration at *text, which is moved past it. The names of parameters are
 * optional. For time_t passed or returned by value, specify the runtime's
 * width with __time32_t or __time64_t. A time_t pointer needs no width.
 * An address after @ is an unsigned 64-bit hexadecimal number
 * with an optional 0x or 0X prefix. @401000 and @0x401000 are equivalent.
 * __attribute__((format(printf, N, M))) says how a function reads its
 * variable arguments. NULL, or why it was not understood. */
const char *xxdecompiler_prototype_parse(const char **text, xxdecompiler_prototype *parsed);
/* Advance *text past the next declaration in xxdecompiler_options.prototypes.
 * Return true on success. Return false at the end with *problem set to NULL,
 * or on error with the same message in *problem and parsed->problem. */
bool xxdecompiler_prototype_next(const char **text, xxdecompiler_prototype *parsed, const char **problem);
/* Resolve a named typedef in the client's target catalog. Return a prototype
 * letter and fill the borrowed graph reference, or zero to use built-ins.
 * Additional pointer/array declarators do not inherit the base type's ID. */
typedef char (*xxdecompiler_typedef_fn)(const void *user, const char *name, char *pointer_kind, uint32_t *ref);
bool xxdecompiler_prototype_next_typed(const char **text, xxdecompiler_prototype *parsed, const char **problem,
                                        xxdecompiler_typedef_fn lookup, const void *user);
/* The same for NE imports. Preserve __pascal ('P'), word handles
 * and fixed 32-bit types on a target with 16-bit int. */
bool xxdecompiler_prototype_next_ne(const char **text, xxdecompiler_prototype *parsed, const char **problem);
/* The machine and the system of a function. */
void xxdecompiler_prototype_target_of(const xxdecompiler_source_function *function, xxdecompiler_prototype_target *target);
xxdecompiler_source_type xxdecompiler_prototype_type(char letter, const xxdecompiler_prototype_target *target);
/* Where the calling convention passes these: the fixed parameters, followed
 * by variable ones (letters after the default promotions; NULL: none). False
 * when it is a place this library cannot name. */
bool xxdecompiler_prototype_place(const xxdecompiler_prototype *prototype, const char *variable, const xxdecompiler_prototype_target *target,
                                  xxdecompiler_source_parameter *parameters, size_t capacity, size_t *count);
/* The descriptor of a call of it. parameters must outlive callee. */
bool xxdecompiler_prototype_describe(const xxdecompiler_prototype *prototype, const xxdecompiler_prototype_target *target, uint64_t address,
                                     xxdecompiler_source_parameter *parameters, size_t capacity, xxdecompiler_source_callee *callee);
/* Attach catalog identities after calculating register and stack placement.
 * The caller supplies the graph of the function receiving the descriptor. */
void xxdecompiler_prototype_attach_types(const xxdecompiler_prototype *prototype, const struct xxdecompiler_type_graph *graph,
                                         xxdecompiler_source_parameter *parameters, xxdecompiler_source_callee *callee);
/* A function of the image that only hands its variable arguments to one of the
 * vprintf family, with a format among its own parameters: its prototype, its
 * name left empty. image gives the image's code, its machine and its system;
 * lookup says which prototype the function at an address has (an import, whose
 * calls the code makes directly). Windows x86-32/x64 and Linux SysV x64. */
typedef bool (*xxdecompiler_prototype_lookup)(void *user, uint64_t address, xxdecompiler_prototype *known);
bool xxdecompiler_prototype_of_wrapper(const xxdecompiler_source_function *image, uint64_t address, xxdecompiler_prototype_lookup lookup, void *user, xxdecompiler_prototype *found);
/* Does a Windows x64 definition of vfprintf forward its stream, format
 * and va_list to __stdio_common_vfprintf? */
bool xxdecompiler_prototype_body_is_vfprintf(const xxdecompiler_source_function *image, uint64_t address, xxdecompiler_prototype_lookup lookup, void *user);
/* Canonical direct call targets for the shared RISC lifter, including
 * instruction pairs and local entries. The collector accepts up to 64. */
bool xxdecompiler_prototype_risc_targets(const xxdecompiler_source_function *function, uint64_t targets[64], size_t *count);
/* Does the body at address read its own variable arguments? image as above; no
 * where it cannot be told. */
bool xxdecompiler_prototype_body_is_variadic(const xxdecompiler_source_function *image, uint64_t address);
/* Refine a Windows x64 prototype's register effects using the local
 * definition. Imports and inconclusive scans retain the ABI defaults. */
void xxdecompiler_prototype_local_effects(const xxdecompiler_source_function *image, xxdecompiler_source_callee *callee);
/* Compare a fixed declaration to a local x86 definition (function at
 * callee->address) or to a call made by another function. If there is a
 * conflict, report the address and reason. Missing evidence is inconclusive. */
bool xxdecompiler_prototype_conflict(const xxdecompiler_source_function *function, const xxdecompiler_source_callee *callee,
                                     uint64_t *site, char *message, size_t size);
/* The variable arguments a constant format asks for: the letters into
 * arguments. False for text that does not settle it (an unknown conversion,
 * numbered arguments, no terminator inside size bytes). unit is the size of a
 * character: 1, 2 or 4. */
bool xxdecompiler_format_arguments(xxdecompiler_format_kind kind, bool windows, const uint8_t *text, size_t size, unsigned unit,
                                   char arguments[XXDECOMPILER_PROTOTYPE_ARGUMENTS + 1]);
#ifdef __cplusplus
}
#endif
#endif
