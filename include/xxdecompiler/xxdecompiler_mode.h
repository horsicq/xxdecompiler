/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_MODE_H
#define XXDECOMPILER_MODE_H
#include "xxdecompiler.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Mode-based decompilation front end.
 *
 * A mode pins one input dialect and one target source language, for example
 * XXDECOMPILER_MODE_PYTHON_314 always reads CPython 3.14 bytecode and emits
 * Python source. The universal pipeline has two stages:
 *
 *   data + size + mode + options -> xxdecompiler_il (list of common IL nodes)
 *   xxdecompiler_il + mode + options -> source text
 *
 * The intermediate language is the mode-independent statement/line list that
 * every backend produces before final source rendering. Each IL function
 * carries its decompiled lines as classified nodes (blank, comment, directive,
 * label, statement, block open/close). Rendering the IL with the same mode
 * reproduces the backend source text. Inputs are borrowed for the call; the IL
 * owns copies of every string and node. */
typedef enum xxdecompiler_mode {
    XXDECOMPILER_MODE_INVALID = 0,
    /* CPython .pyc module input; output language Python. */
    XXDECOMPILER_MODE_PYTHON_27 = 1,
    XXDECOMPILER_MODE_PYTHON_36,
    XXDECOMPILER_MODE_PYTHON_37,
    XXDECOMPILER_MODE_PYTHON_38,
    XXDECOMPILER_MODE_PYTHON_39,
    XXDECOMPILER_MODE_PYTHON_310,
    XXDECOMPILER_MODE_PYTHON_311,
    XXDECOMPILER_MODE_PYTHON_312,
    XXDECOMPILER_MODE_PYTHON_313,
    XXDECOMPILER_MODE_PYTHON_314,
    /* Container input; one IL function per decompiled method. */
    XXDECOMPILER_MODE_JAVA,   /* JVM .class input, Java output. */
    XXDECOMPILER_MODE_DOTNET, /* managed PE input, C# output. */
    XXDECOMPILER_MODE_DEX,    /* .dex or APK input, Java output. */
    /* Raw script function bytecode input; output is the family language. */
    XXDECOMPILER_MODE_VB5,
    XXDECOMPILER_MODE_VB6,
    XXDECOMPILER_MODE_LUA_50,
    XXDECOMPILER_MODE_LUA_51,
    XXDECOMPILER_MODE_LUA_52,
    XXDECOMPILER_MODE_LUA_53,
    XXDECOMPILER_MODE_LUA_54,
    XXDECOMPILER_MODE_LUA_55,
    XXDECOMPILER_MODE_LUAJIT_20,
    XXDECOMPILER_MODE_LUAJIT_21,
    XXDECOMPILER_MODE_LUAJIT_21_NOBITOP,
    XXDECOMPILER_MODE_NSIS,
    XXDECOMPILER_MODE_IFPS_32,
    XXDECOMPILER_MODE_IFPS_64,
    XXDECOMPILER_MODE_YARV_26,
    XXDECOMPILER_MODE_YARV_27,
    XXDECOMPILER_MODE_YARV_30,
    XXDECOMPILER_MODE_YARV_31,
    XXDECOMPILER_MODE_YARV_32,
    XXDECOMPILER_MODE_YARV_33,
    XXDECOMPILER_MODE_YARV_34,
    XXDECOMPILER_MODE_YARV_40,
    XXDECOMPILER_MODE_AVM2,
    /* Raw machine bytecode input; output language C (Solidity for EVM). */
    XXDECOMPILER_MODE_WASM_10,
    XXDECOMPILER_MODE_WASM_20,
    XXDECOMPILER_MODE_WASM_30,
    XXDECOMPILER_MODE_EBPF,
    XXDECOMPILER_MODE_SBPF_V0,
    XXDECOMPILER_MODE_SBPF_V1,
    XXDECOMPILER_MODE_SBPF_V2,
    XXDECOMPILER_MODE_SBPF_V3,
    XXDECOMPILER_MODE_SBPF_V4,
    XXDECOMPILER_MODE_EVM_FRONTIER,
    XXDECOMPILER_MODE_EVM_HOMESTEAD,
    XXDECOMPILER_MODE_EVM_TANGERINE_WHISTLE,
    XXDECOMPILER_MODE_EVM_SPURIOUS_DRAGON,
    XXDECOMPILER_MODE_EVM_BYZANTIUM,
    XXDECOMPILER_MODE_EVM_CONSTANTINOPLE,
    XXDECOMPILER_MODE_EVM_ISTANBUL,
    XXDECOMPILER_MODE_EVM_BERLIN,
    XXDECOMPILER_MODE_EVM_LONDON,
    XXDECOMPILER_MODE_EVM_PARIS,
    XXDECOMPILER_MODE_EVM_SHANGHAI,
    XXDECOMPILER_MODE_EVM_CANCUN,
    XXDECOMPILER_MODE_EVM_PRAGUE,
    XXDECOMPILER_MODE_EVM_OSAKA,
    XXDECOMPILER_MODE_EVM_AMSTERDAM,
    XXDECOMPILER_MODE_EBC,
    /* Raw machine code of one function; output language C. */
    XXDECOMPILER_MODE_X86_16,
    XXDECOMPILER_MODE_X86_32,
    XXDECOMPILER_MODE_X86_64,
    XXDECOMPILER_MODE_ARM_THUMB,
    XXDECOMPILER_MODE_ARM_32,
    XXDECOMPILER_MODE_ARM_64,
    /* C code compiled by one MSVC version with one set of options, e.g.
     * XXDECOMPILER_MODE_X86_MSVC_C_O2_GZ_1444; output language C. */
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_msvc.def"
#undef XDM_MSVC
    /* C compiled by the Tiny C Compiler for Windows, one mode per option that
     * changes its code: XXDECOMPILER_MODE_X86_TCC_C_0927; output language C. */
#define XDM_TCC(id, name, arch, extra, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_tcc.def"
#undef XDM_TCC
    /* C compiled by GCC for Windows (MinGW), Borland C++ and Open Watcom:
     * XXDECOMPILER_MODE_X64_GCC_C_O2_1310; output language C. */
#define XDM_CC(id, name, arch, compiler, optimization, convention, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_cc.def"
#undef XDM_CC
    /* C compiled by older MSVC versions: XXDECOMPILER_MODE_X86_MSVC_C_O2_GD_0600. */
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_msvc_old.def"
#undef XDM_MSVC
    /* C compiled for Linux: XXDECOMPILER_MODE_X64_LINUX_GCC_C_O2_1320. */
#define XDM_LINUX(id, name, arch, compiler, optimization, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_linux.def"
#include "xxdecompiler_mode_linux_arm32.def"
#undef XDM_LINUX
    /* C compiled for the 68000 and for CP/M: XXDECOMPILER_MODE_M68K_CC68K_C_120. */
#define XDM_RETRO(id, name, cpu, compiler, extra, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_retro.def"
#undef XDM_RETRO
    /* C compiled for MS-DOS by a 16-bit compiler: XXDECOMPILER_MODE_X86_16_TURBOC_C_OD_S_0200. */
#define XDM_DOS16(id, name, compiler, optimization, convention, model, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_dos16.def"
#undef XDM_DOS16
    /* C compiled for RISC-V and MIPS: XXDECOMPILER_MODE_RISCV64_GCC_C_O2_1520. */
#define XDM_LINUX(id, name, arch, compiler, optimization, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_risc.def"
#undef XDM_LINUX
    /* C compiled for Windows 3.x and OS/2 1.x by a 16-bit compiler: XXDECOMPILER_MODE_X86_16_WATCOM_C_OD_WIN_S_0200. */
#define XDM_WIN16(id, name, compiler, optimization, convention, model, version, system) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_win16.def"
#undef XDM_WIN16
    /* C compiled for 8-bit processors: XXDECOMPILER_MODE_AVR_GCC_C_O2_1610. */
#define XDM_SMALL8(id, name, cpu, compiler, optimization, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_small8.def"
#undef XDM_SMALL8
    /* C compiled for macOS: XXDECOMPILER_MODE_ARM64_MACOS_CLANG_C_O2_2210. */
#define XDM_MACOS(id, name, arch, compiler, optimization, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_macos.def"
#undef XDM_MACOS
    /* C compiled by DJGPP for DOS: XXDECOMPILER_MODE_X86_DJGPP_C_O2_1220. */
#define XDM_FLAT32(id, name, system, compiler, optimization, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_flat32.def"
#undef XDM_FLAT32
    /* C compiled for PowerPC and SPARC: XXDECOMPILER_MODE_PPC32_LINUX_CLANG_C_O2_2110. */
#define XDM_LINUX(id, name, arch, compiler, optimization, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_ppcsparc.def"
#undef XDM_LINUX
    /* C++ compiled by these compilers, shown as C with "this" written out:
     * XXDECOMPILER_MODE_X64_MSVC_CPP_O2_1444; output language C. */
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_msvc_cpp.def"
#undef XDM_MSVC
#define XDM_CPP(id, name, arch, compiler, optimization, version, system) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_cc_cpp.def"
#undef XDM_CPP
    /* More of both: XXDECOMPILER_MODE_X86_MSVC_CPP_O2_0600. */
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_msvc_cpp2.def"
#undef XDM_MSVC
#define XDM_CPP(id, name, arch, compiler, optimization, version, system) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_cc_cpp2.def"
#undef XDM_CPP
    /* Borland's, Watcom's and Digital Mars C++: XXDECOMPILER_MODE_X86_BORLAND_CPP_O2_0520. */
#define XDM_CC(id, name, arch, compiler, optimization, convention, version) XXDECOMPILER_MODE_##id,
#include "xxdecompiler_mode_old_cpp.def"
#undef XDM_CC
    XXDECOMPILER_MODE_COUNT
} xxdecompiler_mode;

typedef enum xxdecompiler_mode_input {
    XXDECOMPILER_MODE_INPUT_NONE = 0,
    XXDECOMPILER_MODE_INPUT_PYC = 1,            /* Complete .pyc (header + marshal). */
    XXDECOMPILER_MODE_INPUT_CLASS = 2,          /* JVM class file. */
    XXDECOMPILER_MODE_INPUT_DEX_OR_APK = 3,     /* Dalvik DEX or APK containing DEX files. */
    XXDECOMPILER_MODE_INPUT_MANAGED_PE = 4,     /* Managed PE with CLI metadata. */
    XXDECOMPILER_MODE_INPUT_RAW_FUNCTION = 5,   /* One raw function/method body or machine-code block. */
    XXDECOMPILER_MODE_INPUT_NATIVE = 6          /* One function's machine code, compiled as the mode's profile states. */
} xxdecompiler_mode_input;

typedef struct xxdecompiler_mode_descriptor {
    xxdecompiler_mode mode;
    const char *name;               /* Stable lower-case mode name, e.g. "python_314". */
    xxdecompiler_family family;
    xxdecompiler_language language; /* Target source language. */
    uint32_t decode_mode;           /* Underlying xxbyte/native decode mode. */
    xxdecompiler_mode_input input;
} xxdecompiler_mode_descriptor;

/* What an MSVC C mode states about the code it is given. The profile selects
 * conventions the machine code alone does not state. It is an expectation, not
 * evidence: code that contradicts it is refused, never reinterpreted. */
typedef enum xxdecompiler_msvc_convention {
    XXDECOMPILER_MSVC_GD = 0, /* /Gd __cdecl */
    XXDECOMPILER_MSVC_GZ,     /* /Gz __stdcall */
    XXDECOMPILER_MSVC_GR,     /* /Gr __fastcall */
    XXDECOMPILER_MSVC_GV,     /* /Gv __vectorcall */
    /* Not of MSVC: the register conventions of the other compilers' modes. */
    XXDECOMPILER_MSVC_BORLAND, /* EAX, EDX, ECX: Borland -pr, GCC -mregparm=3 */
    XXDECOMPILER_MSVC_WATCOM   /* EAX, EDX, EBX, ECX: Watcom's own */
} xxdecompiler_msvc_convention;

typedef enum xxdecompiler_msvc_optimization {
    XXDECOMPILER_MSVC_OD = 0,
    XXDECOMPILER_MSVC_O1,
    XXDECOMPILER_MSVC_O2
} xxdecompiler_msvc_optimization;

typedef enum xxdecompiler_msvc_extra {
    XXDECOMPILER_MSVC_NONE = 0,
    XXDECOMPILER_MSVC_OB0,    /* /Ob0 */
    XXDECOMPILER_MSVC_GSOFF,  /* /GS- */
    XXDECOMPILER_MSVC_GL,     /* /GL with /LTCG */
    XXDECOMPILER_MSVC_CF,     /* /guard:cf */
    XXDECOMPILER_MSVC_FPFAST, /* /fp:fast */
    XXDECOMPILER_MSVC_AVX2,   /* /arch:AVX2 */
    XXDECOMPILER_MSVC_OYOFF,  /* /Oy- */
    XXDECOMPILER_MSVC_IA32,   /* /arch:IA32 */
    XXDECOMPILER_MSVC_RTC1,   /* /RTC1 */
    XXDECOMPILER_MSVC_SSE2,   /* /arch:SSE2, before it was the default */
    XXDECOMPILER_MSVC_GROFF   /* /GR-: C++ without type information */
} xxdecompiler_msvc_extra;

/* The system whose conventions and image format the code has. */
typedef enum xxdecompiler_mode_system {
    XXDECOMPILER_SYSTEM_WINDOWS = 0, /* PE and COFF; its x86 code also in LE and LX */
    XXDECOMPILER_SYSTEM_LINUX,       /* ELF, System V conventions */
    XXDECOMPILER_SYSTEM_DOS,         /* MZ and COM, real mode */
    XXDECOMPILER_SYSTEM_WIN16,       /* NE of Windows 3.x, 16-bit protected mode */
    XXDECOMPILER_SYSTEM_OS2_16,      /* NE of OS/2 1.x */
    XXDECOMPILER_SYSTEM_MACOS,       /* Mach-O; System V conventions on x64, Apple's own on ARM64 */
    XXDECOMPILER_SYSTEM_GO32,        /* DJGPP's COFF, 32-bit protected mode */
    XXDECOMPILER_SYSTEM_OS2,         /* LX, the conventions of GCC (EMX) */
    XXDECOMPILER_SYSTEM_WINDOWS_TCC  /* Tiny C's PE images and relocatable ELF objects for Windows */
} xxdecompiler_mode_system;

/* How 16-bit code reaches code and data. NONE for every flat mode. */
typedef enum xxdecompiler_memory_model {
    XXDECOMPILER_MODEL_NONE = 0,
    XXDECOMPILER_MODEL_SMALL,   /* near code, near data: SS = DS = DGROUP */
    XXDECOMPILER_MODEL_MEDIUM,  /* far code, near data */
    XXDECOMPILER_MODEL_COMPACT, /* near code, far data */
    XXDECOMPILER_MODEL_LARGE    /* far code, far data */
} xxdecompiler_memory_model;

typedef struct xxdecompiler_msvc_profile {
    xxdecompiler_family family;
    uint32_t decode_mode;
    uint32_t toolset; /* 1444 for MSVC 14.44, 600 for Visual C++ 6.0. */
    xxdecompiler_msvc_optimization optimization;
    xxdecompiler_msvc_convention convention;
    xxdecompiler_msvc_extra extra;
    xxdecompiler_mode_system system;
    xxdecompiler_memory_model model; /* 16-bit modes only. */
    bool cplusplus; /* The source is C++: member functions, virtual calls. */
    bool this_is_argument; /* With cplusplus: `this` is passed like any first argument (Borland, Watcom). */
    bool gnu_windows; /* With cplusplus: GCC for Windows, whose C++ ABI is not Microsoft's. */
    bool own_classes; /* With cplusplus: neither ABI (Borland, Watcom, Digital Mars). */
    bool x87_extended; /* x86 compiler with 80-bit long double. */
} xxdecompiler_msvc_profile;

/* False, leaving *profile unchanged, for a mode that is not an MSVC C mode. */
bool xxdecompiler_mode_msvc_profile(xxdecompiler_mode mode, xxdecompiler_msvc_profile *profile);

/* What a TCC C mode states about the code it is given. */
typedef enum xxdecompiler_tcc_extra {
    XXDECOMPILER_TCC_NONE = 0,
    XXDECOMPILER_TCC_UCHAR, /* -funsigned-char */
    XXDECOMPILER_TCC_BCHECK /* -b */
} xxdecompiler_tcc_extra;
typedef struct xxdecompiler_tcc_profile {
    xxdecompiler_family family;
    uint32_t decode_mode;
    uint32_t version; /* 927 for TCC 0.9.27. */
    xxdecompiler_tcc_extra extra;
} xxdecompiler_tcc_profile;
/* False, leaving *profile unchanged, for a mode that is not a TCC C mode. */
bool xxdecompiler_mode_tcc_profile(xxdecompiler_mode mode, xxdecompiler_tcc_profile *profile);

typedef enum xxdecompiler_cc_compiler {
    XXDECOMPILER_CC_GCC = 0,
    XXDECOMPILER_CC_BORLAND,
    XXDECOMPILER_CC_WATCOM,
    XXDECOMPILER_CC_CLANG, /* clang-cl: the MSVC conventions and runtime. */
    XXDECOMPILER_CC_INTEL, /* icx-cl, as clang-cl. */
    XXDECOMPILER_CC_DMC,   /* Digital Mars C */
    XXDECOMPILER_CC_PELLES,
    XXDECOMPILER_CC_LCC,
    /* The 16-bit compilers for MS-DOS. */
    XXDECOMPILER_CC_TURBOC,   /* Borland Turbo C */
    XXDECOMPILER_CC_MSC,      /* Microsoft C before Visual C++ */
    XXDECOMPILER_CC_WATCOM16, /* Open Watcom wcc */
    XXDECOMPILER_CC_LATTICE,  /* Lattice C, and Microsoft C 2, which is Lattice C */
    XXDECOMPILER_CC_ZORTECH,
    XXDECOMPILER_CC_AZTEC,    /* Manx Aztec C86 */
    XXDECOMPILER_CC_DESMET,   /* DeSmet C88 */
    XXDECOMPILER_CC_MWC,      /* Mark Williams C (Let's C) */
    XXDECOMPILER_CC_DRC,      /* Digital Research C */
    XXDECOMPILER_CC_POWERC    /* Mix Power C */
} xxdecompiler_cc_compiler;
typedef struct xxdecompiler_cc_profile {
    xxdecompiler_family family;
    uint32_t decode_mode;
    xxdecompiler_cc_compiler compiler;
    uint32_t version; /* 1310: GCC 13.1; 520: Borland C++ 5.2; 200: Open Watcom 2.0; 2210: Clang 22.1; 2026: Intel oneAPI; 857: Digital Mars 8.57; 1450: Pelles C 14.50; 420: LCC 4.2. */
    xxdecompiler_msvc_optimization optimization;
    xxdecompiler_msvc_convention convention;
    xxdecompiler_mode_system system;
    xxdecompiler_memory_model model; /* 16-bit modes only. */
    bool cplusplus;
} xxdecompiler_cc_profile;
/* False, leaving *profile unchanged, for a mode of none of these compilers. */
bool xxdecompiler_mode_cc_profile(xxdecompiler_mode mode, xxdecompiler_cc_profile *profile);

/* What a 68000 or CP/M C mode states about the code it is given. */
typedef enum xxdecompiler_retro_compiler {
    XXDECOMPILER_RETRO_CC68K = 0, /* LADsoft CC68K */
    XXDECOMPILER_RETRO_BDSC,      /* BDS C for CP/M-80 */
    XXDECOMPILER_RETRO_AZTEC      /* Manx Aztec C for CP/M-80 */
} xxdecompiler_retro_compiler;
typedef enum xxdecompiler_retro_extra {
    XXDECOMPILER_RETRO_NONE = 0,
    XXDECOMPILER_RETRO_NOREG /* CC68K /O-Rafd */
} xxdecompiler_retro_extra;
typedef struct xxdecompiler_retro_profile {
    xxdecompiler_family family;
    uint32_t decode_mode; /* XXDECOMPILER_M68K_68000, ..._Z80_I8080. */
    xxdecompiler_retro_compiler compiler;
    xxdecompiler_retro_extra extra;
    uint32_t version; /* 120: CC68K 1.20. */
} xxdecompiler_retro_profile;
/* False, leaving *profile unchanged, for a mode of none of these compilers. */
bool xxdecompiler_mode_retro_profile(xxdecompiler_mode mode, xxdecompiler_retro_profile *profile);

/* What a C mode of an 8-bit processor states about the code it is given. */
typedef enum xxdecompiler_small8_compiler {
    XXDECOMPILER_SMALL8_GCC = 0, /* avr-gcc */
    XXDECOMPILER_SMALL8_SDCC,    /* Small Device C Compiler */
    XXDECOMPILER_SMALL8_CC65     /* cc65 */
} xxdecompiler_small8_compiler;
typedef enum xxdecompiler_small8_optimization {
    XXDECOMPILER_SMALL8_O0 = 0,
    XXDECOMPILER_SMALL8_O1,
    XXDECOMPILER_SMALL8_O2,
    XXDECOMPILER_SMALL8_OS
} xxdecompiler_small8_optimization;
typedef struct xxdecompiler_small8_profile {
    xxdecompiler_family family;
    uint32_t decode_mode; /* XXDECOMPILER_AVR_AVR5, ... */
    xxdecompiler_small8_compiler compiler;
    xxdecompiler_small8_optimization optimization;
    uint32_t version; /* 1610: GCC 16.1.0. */
} xxdecompiler_small8_profile;
/* False, leaving *profile unchanged, for a mode of none of these compilers. */
bool xxdecompiler_mode_small8_profile(xxdecompiler_mode mode, xxdecompiler_small8_profile *profile);

/* The C conventions of an MSVC, TCC, GCC, Borland or Watcom mode, as
 * an MSVC profile: TCC follows /Gd and never optimizes. toolset is 0 for all
 * but MSVC. */
bool xxdecompiler_mode_c_profile(xxdecompiler_mode mode, xxdecompiler_msvc_profile *profile);

/* Mode catalog. Names are matched case-insensitively. */
size_t xxdecompiler_mode_count(void);
xxdecompiler_mode xxdecompiler_mode_at(size_t index);
const char *xxdecompiler_mode_name(xxdecompiler_mode mode);
xxdecompiler_mode xxdecompiler_mode_from_name(const char *name);
bool xxdecompiler_mode_describe(xxdecompiler_mode mode, xxdecompiler_mode_descriptor *descriptor);
bool xxdecompiler_mode_enabled(xxdecompiler_mode mode);

typedef enum xxdecompiler_il_node_kind {
    XXDECOMPILER_IL_NODE_BLANK = 0,
    XXDECOMPILER_IL_NODE_COMMENT,
    XXDECOMPILER_IL_NODE_DIRECTIVE,
    XXDECOMPILER_IL_NODE_LABEL,
    XXDECOMPILER_IL_NODE_STATEMENT,
    XXDECOMPILER_IL_NODE_BLOCK_OPEN,
    XXDECOMPILER_IL_NODE_BLOCK_CLOSE
} xxdecompiler_il_node_kind;

enum {
    /* Node belongs to an explicit fallback/incomplete presentation. */
    XXDECOMPILER_IL_NODE_FLAG_FALLBACK = 1u << 0,
    /* The source text had no line break after this (last) node. */
    XXDECOMPILER_IL_NODE_FLAG_NO_NEWLINE = 1u << 1
};

typedef struct xxdecompiler_il_node {
    xxdecompiler_il_node_kind kind;
    uint32_t flags;
    uint32_t indent;     /* Leading whitespace width in columns (tabs count four). */
    const char *text;    /* Borrowed from the IL; NUL-terminated, no line break. */
    size_t text_size;    /* Line length excluding the terminator/newline. */
} xxdecompiler_il_node;

/* One decompiled function, method, or Python module. Failed methods from a
 * container stay in the list with status != OK and no nodes; rendering skips
 * them. Nodes are owned by the enclosing IL until xxdecompiler_il_free. */
typedef struct xxdecompiler_il_function {
    const char *name;
    const char *selector; /* May be NULL. */
    const char *owner;    /* May be NULL. */
    xxdecompiler_family family;
    xxdecompiler_language language;
    uint32_t decode_mode;
    xxdecompiler_status status;
    char diagnostic[256];
    bool complete;
    const xxdecompiler_il_node *nodes;
    size_t node_count;
} xxdecompiler_il_function;

typedef struct xxdecompiler_il xxdecompiler_il;

/* Stage 1: raw input + mode -> common intermediate language list.
 *
 * Python modes require a whole .pyc whose header release matches the mode.
 * JAVA/DOTNET/DEX accept the container format named by the descriptor and
 * decompile every method with a body; when some methods fail the call still
 * succeeds and records each failure on its IL function. Raw modes decode one
 * function with default metadata (name "decompiled", static, no parameters,
 * 32-bit integer return); a failure returns its status directly with no IL.
 *
 * Native 16-bit x86 C profiles select stack or Watcom register arguments.
 * The raw bytes start at CS:0. Near and far returns are decoded from the
 * function. For segment bases or external data use the source-function API.
 *
 * On success *il receives an owned list and result holds status OK and no
 * source. Call xxdecompiler_il_free. On failure *il is NULL and result holds
 * the status and diagnostic. data and options are borrowed for the call. */
xxdecompiler_status xxdecompiler_decompile_to_il(const uint8_t *data, size_t size, xxdecompiler_mode mode,
                                                 const xxdecompiler_options *options, xxdecompiler_il **il,
                                                 xxdecompiler_result *result);

/* Stage 2: IL list + mode + options -> source code.
 *
 * mode must equal the IL's mode. The result owns the rendered source and is
 * freed with xxdecompiler_result_free. options->max_output_bytes bounds the
 * rendered text; other option fields are carried by the IL already. */
xxdecompiler_status xxdecompiler_il_to_source(const xxdecompiler_il *il, xxdecompiler_mode mode,
                                              const xxdecompiler_options *options, xxdecompiler_result *result);

void xxdecompiler_il_free(xxdecompiler_il *il);
xxdecompiler_mode xxdecompiler_il_mode(const xxdecompiler_il *il);
bool xxdecompiler_il_complete(const xxdecompiler_il *il);
size_t xxdecompiler_il_function_count(const xxdecompiler_il *il);
const xxdecompiler_il_function *xxdecompiler_il_function_at(const xxdecompiler_il *il, size_t index);

#ifdef __cplusplus
}
#endif
#endif
