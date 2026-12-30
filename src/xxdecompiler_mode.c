/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler/xxdecompiler_source.h"
#include "xxdecompiler/xxdecompiler_mode.h"
#include "xxdecompiler_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct xdm_mode_entry {
    const char *name;
    xxdecompiler_family family;
    xxdecompiler_language language;
    uint32_t decode_mode;
    xxdecompiler_mode_input input;
} xdm_mode_entry;

/* Keep every catalog name and ID even when its decoder is omitted.
 * Family headers reject disabled decoders, so only unavailable decode
 * values use zero. mode_enabled still decides whether a mode can run. */
#if XXBYTE_USE_JAVA
#define XDM_JAVA_MODE(value) (value)
#else
#define XDM_JAVA_MODE(value) 0u
#endif

#if XXBYTE_USE_DOTNET
#define XDM_DOTNET_MODE(value) (value)
#else
#define XDM_DOTNET_MODE(value) 0u
#endif

#if XXBYTE_USE_DEX
#define XDM_DEX_MODE(value) (value)
#else
#define XDM_DEX_MODE(value) 0u
#endif

#if XXBYTE_USE_VB
#define XDM_VB_MODE(value) (value)
#else
#define XDM_VB_MODE(value) 0u
#endif

#if XXBYTE_USE_LUAJIT
#define XDM_LUAJIT_MODE(value) (value)
#else
#define XDM_LUAJIT_MODE(value) 0u
#endif

#if XXBYTE_USE_NSIS
#define XDM_NSIS_MODE(value) (value)
#else
#define XDM_NSIS_MODE(value) 0u
#endif

#if XXBYTE_USE_IFPS
#define XDM_IFPS_MODE(value) (value)
#else
#define XDM_IFPS_MODE(value) 0u
#endif

#if XXBYTE_USE_AVM2
#define XDM_AVM2_MODE(value) (value)
#else
#define XDM_AVM2_MODE(value) 0u
#endif

#if XXBYTE_USE_WASM
#define XDM_WASM_MODE(value) (value)
#else
#define XDM_WASM_MODE(value) 0u
#endif

#if XXBYTE_USE_EBPF
#define XDM_EBPF_MODE(value) (value)
#else
#define XDM_EBPF_MODE(value) 0u
#endif

#if XXBYTE_USE_EVM
#define XDM_EVM_MODE(value) (value)
#else
#define XDM_EVM_MODE(value) 0u
#endif

#if XXBYTE_USE_EBC
#define XDM_EBC_MODE(value) (value)
#else
#define XDM_EBC_MODE(value) 0u
#endif

#if XXBYTE_USE_PYTHON
#define XDM_PYTHON_MODE(value) (value)
#else
#define XDM_PYTHON_MODE(value) 0u
#endif

#if XXBYTE_USE_LUA
#define XDM_LUA_MODE(value) (value)
#else
#define XDM_LUA_MODE(value) 0u
#endif

#if XXBYTE_USE_YARV
#define XDM_YARV_MODE(value) (value)
#else
#define XDM_YARV_MODE(value) 0u
#endif

#define XDM_PY(major, minor) \
    { "python_" #major #minor, XXDECOMPILER_FAMILY_PYTHON, XXDECOMPILER_PYTHON, XDM_PYTHON_MODE(XXBYTE_PYTHON_MODE(major, minor)), XXDECOMPILER_MODE_INPUT_PYC }
#define XDM_LUA(minor) \
    { "lua_5" #minor, XXDECOMPILER_FAMILY_LUA, XXDECOMPILER_LUA, XDM_LUA_MODE(XXBYTE_LUA_MODE(5, minor)), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION }
#define XDM_YARV(major, minor) \
    { "yarv_" #major #minor, XXDECOMPILER_FAMILY_YARV, XXDECOMPILER_RUBY, XDM_YARV_MODE(XXBYTE_YARV_MODE(major, minor)), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION }
#define XDM_EVM(name, value) \
    { "evm_" #name, XXDECOMPILER_FAMILY_EVM, XXDECOMPILER_SOLIDITY, value, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION }

static const xdm_mode_entry xdm_modes[XXDECOMPILER_MODE_COUNT] = {
    [XXDECOMPILER_MODE_INVALID] = {NULL, XXDECOMPILER_FAMILY_AUTO, XXDECOMPILER_LANGUAGE_DEFAULT, 0, XXDECOMPILER_MODE_INPUT_NONE},

    [XXDECOMPILER_MODE_PYTHON_27] = XDM_PY(2, 7),
    [XXDECOMPILER_MODE_PYTHON_36] = XDM_PY(3, 6),
    [XXDECOMPILER_MODE_PYTHON_37] = XDM_PY(3, 7),
    [XXDECOMPILER_MODE_PYTHON_38] = XDM_PY(3, 8),
    [XXDECOMPILER_MODE_PYTHON_39] = XDM_PY(3, 9),
    [XXDECOMPILER_MODE_PYTHON_310] = XDM_PY(3, 10),
    [XXDECOMPILER_MODE_PYTHON_311] = XDM_PY(3, 11),
    [XXDECOMPILER_MODE_PYTHON_312] = XDM_PY(3, 12),
    [XXDECOMPILER_MODE_PYTHON_313] = XDM_PY(3, 13),
    [XXDECOMPILER_MODE_PYTHON_314] = XDM_PY(3, 14),

    [XXDECOMPILER_MODE_JAVA] = {"java", XXDECOMPILER_FAMILY_JAVA, XXDECOMPILER_JAVA, XDM_JAVA_MODE(XXBYTE_JAVA_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_CLASS},
    [XXDECOMPILER_MODE_DOTNET] = {"dotnet", XXDECOMPILER_FAMILY_DOTNET, XXDECOMPILER_CSHARP, XDM_DOTNET_MODE(XXBYTE_DOTNET_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_MANAGED_PE},
    [XXDECOMPILER_MODE_DEX] = {"dex", XXDECOMPILER_FAMILY_DEX, XXDECOMPILER_JAVA, XDM_DEX_MODE(XXBYTE_DEX_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_DEX_OR_APK},

    [XXDECOMPILER_MODE_VB5] = {"vb5", XXDECOMPILER_FAMILY_VB, XXDECOMPILER_VISUAL_BASIC, XDM_VB_MODE(XXBYTE_VB_MODE_VB5), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_VB6] = {"vb6", XXDECOMPILER_FAMILY_VB, XXDECOMPILER_VISUAL_BASIC, XDM_VB_MODE(XXBYTE_VB_MODE_VB6), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_LUA_50] = XDM_LUA(0),
    [XXDECOMPILER_MODE_LUA_51] = XDM_LUA(1),
    [XXDECOMPILER_MODE_LUA_52] = XDM_LUA(2),
    [XXDECOMPILER_MODE_LUA_53] = XDM_LUA(3),
    [XXDECOMPILER_MODE_LUA_54] = XDM_LUA(4),
    [XXDECOMPILER_MODE_LUA_55] = XDM_LUA(5),
    [XXDECOMPILER_MODE_LUAJIT_20] = {"luajit_20", XXDECOMPILER_FAMILY_LUAJIT, XXDECOMPILER_LUA, XDM_LUAJIT_MODE(XXBYTE_LUAJIT_MODE_2_0), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_LUAJIT_21] = {"luajit_21", XXDECOMPILER_FAMILY_LUAJIT, XXDECOMPILER_LUA, XDM_LUAJIT_MODE(XXBYTE_LUAJIT_MODE_2_1), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_LUAJIT_21_NOBITOP] = {"luajit_21_nobitop", XXDECOMPILER_FAMILY_LUAJIT, XXDECOMPILER_LUA, XDM_LUAJIT_MODE(XXBYTE_LUAJIT_MODE_2_1_NOBITOP),
                                             XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_NSIS] = {"nsis", XXDECOMPILER_FAMILY_NSIS, XXDECOMPILER_NSIS, XDM_NSIS_MODE(XXBYTE_NSIS_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_IFPS_32] = {"ifps_32", XXDECOMPILER_FAMILY_IFPS, XXDECOMPILER_PASCAL, XDM_IFPS_MODE(XXBYTE_IFPS_MODE_32BIT), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_IFPS_64] = {"ifps_64", XXDECOMPILER_FAMILY_IFPS, XXDECOMPILER_PASCAL, XDM_IFPS_MODE(XXBYTE_IFPS_MODE_64BIT), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_YARV_26] = XDM_YARV(2, 6),
    [XXDECOMPILER_MODE_YARV_27] = XDM_YARV(2, 7),
    [XXDECOMPILER_MODE_YARV_30] = XDM_YARV(3, 0),
    [XXDECOMPILER_MODE_YARV_31] = XDM_YARV(3, 1),
    [XXDECOMPILER_MODE_YARV_32] = XDM_YARV(3, 2),
    [XXDECOMPILER_MODE_YARV_33] = XDM_YARV(3, 3),
    [XXDECOMPILER_MODE_YARV_34] = XDM_YARV(3, 4),
    [XXDECOMPILER_MODE_YARV_40] = XDM_YARV(4, 0),
    [XXDECOMPILER_MODE_AVM2] = {"avm2", XXDECOMPILER_FAMILY_AVM2, XXDECOMPILER_ACTIONSCRIPT, XDM_AVM2_MODE(XXBYTE_AVM2_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},

    [XXDECOMPILER_MODE_WASM_10] = {"wasm_10", XXDECOMPILER_FAMILY_WASM, XXDECOMPILER_C, XDM_WASM_MODE(XXBYTE_WASM_MODE_1_0), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_WASM_20] = {"wasm_20", XXDECOMPILER_FAMILY_WASM, XXDECOMPILER_C, XDM_WASM_MODE(XXBYTE_WASM_MODE_2_0), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_WASM_30] = {"wasm_30", XXDECOMPILER_FAMILY_WASM, XXDECOMPILER_C, XDM_WASM_MODE(XXBYTE_WASM_MODE_3_0), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_EBPF] = {"ebpf", XXDECOMPILER_FAMILY_EBPF, XXDECOMPILER_C, XDM_EBPF_MODE(XXBYTE_EBPF_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_SBPF_V0] = {"sbpf_v0", XXDECOMPILER_FAMILY_EBPF, XXDECOMPILER_C, XDM_EBPF_MODE(XXBYTE_EBPF_MODE_SBPF_V0), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_SBPF_V1] = {"sbpf_v1", XXDECOMPILER_FAMILY_EBPF, XXDECOMPILER_C, XDM_EBPF_MODE(XXBYTE_EBPF_MODE_SBPF_V1), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_SBPF_V2] = {"sbpf_v2", XXDECOMPILER_FAMILY_EBPF, XXDECOMPILER_C, XDM_EBPF_MODE(XXBYTE_EBPF_MODE_SBPF_V2), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_SBPF_V3] = {"sbpf_v3", XXDECOMPILER_FAMILY_EBPF, XXDECOMPILER_C, XDM_EBPF_MODE(XXBYTE_EBPF_MODE_SBPF_V3), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_SBPF_V4] = {"sbpf_v4", XXDECOMPILER_FAMILY_EBPF, XXDECOMPILER_C, XDM_EBPF_MODE(XXBYTE_EBPF_MODE_SBPF_V4), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_EVM_FRONTIER] = XDM_EVM(frontier, XDM_EVM_MODE(XXBYTE_EVM_MODE_FRONTIER)),
    [XXDECOMPILER_MODE_EVM_HOMESTEAD] = XDM_EVM(homestead, XDM_EVM_MODE(XXBYTE_EVM_MODE_HOMESTEAD)),
    [XXDECOMPILER_MODE_EVM_TANGERINE_WHISTLE] = XDM_EVM(tangerine_whistle, XDM_EVM_MODE(XXBYTE_EVM_MODE_TANGERINE_WHISTLE)),
    [XXDECOMPILER_MODE_EVM_SPURIOUS_DRAGON] = XDM_EVM(spurious_dragon, XDM_EVM_MODE(XXBYTE_EVM_MODE_SPURIOUS_DRAGON)),
    [XXDECOMPILER_MODE_EVM_BYZANTIUM] = XDM_EVM(byzantium, XDM_EVM_MODE(XXBYTE_EVM_MODE_BYZANTIUM)),
    [XXDECOMPILER_MODE_EVM_CONSTANTINOPLE] = XDM_EVM(constantinople, XDM_EVM_MODE(XXBYTE_EVM_MODE_CONSTANTINOPLE)),
    [XXDECOMPILER_MODE_EVM_ISTANBUL] = XDM_EVM(istanbul, XDM_EVM_MODE(XXBYTE_EVM_MODE_ISTANBUL)),
    [XXDECOMPILER_MODE_EVM_BERLIN] = XDM_EVM(berlin, XDM_EVM_MODE(XXBYTE_EVM_MODE_BERLIN)),
    [XXDECOMPILER_MODE_EVM_LONDON] = XDM_EVM(london, XDM_EVM_MODE(XXBYTE_EVM_MODE_LONDON)),
    [XXDECOMPILER_MODE_EVM_PARIS] = XDM_EVM(paris, XDM_EVM_MODE(XXBYTE_EVM_MODE_PARIS)),
    [XXDECOMPILER_MODE_EVM_SHANGHAI] = XDM_EVM(shanghai, XDM_EVM_MODE(XXBYTE_EVM_MODE_SHANGHAI)),
    [XXDECOMPILER_MODE_EVM_CANCUN] = XDM_EVM(cancun, XDM_EVM_MODE(XXBYTE_EVM_MODE_CANCUN)),
    [XXDECOMPILER_MODE_EVM_PRAGUE] = XDM_EVM(prague, XDM_EVM_MODE(XXBYTE_EVM_MODE_PRAGUE)),
    [XXDECOMPILER_MODE_EVM_OSAKA] = XDM_EVM(osaka, XDM_EVM_MODE(XXBYTE_EVM_MODE_OSAKA)),
    [XXDECOMPILER_MODE_EVM_AMSTERDAM] = XDM_EVM(amsterdam, XDM_EVM_MODE(XXBYTE_EVM_MODE_AMSTERDAM)),
    [XXDECOMPILER_MODE_EBC] = {"ebc", XXDECOMPILER_FAMILY_EBC, XXDECOMPILER_C, XDM_EBC_MODE(XXBYTE_EBC_MODE_DEFAULT), XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},

    [XXDECOMPILER_MODE_X86_16] = {"x86_16", XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_16, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_X86_32] = {"x86_32", XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_32, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_X86_64] = {"x86_64", XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_64, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_ARM_THUMB] = {"arm_thumb", XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_C, XXDECOMPILER_ARM_THUMB, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_ARM_32] = {"arm_32", XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_C, XXDECOMPILER_ARM_32, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},
    [XXDECOMPILER_MODE_ARM_64] = {"arm_64", XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_C, XXDECOMPILER_ARM_64, XXDECOMPILER_MODE_INPUT_RAW_FUNCTION},

#define XDM_MSVC_FAMILY_X86 XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_32
#define XDM_MSVC_FAMILY_X64 XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_64
#define XDM_MSVC_FAMILY_ARM32 XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_C, XXDECOMPILER_ARM_THUMB
#define XDM_MSVC_FAMILY_A32 XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_C, XXDECOMPILER_ARM_32
#define XDM_MSVC_FAMILY_ARM64 XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_C, XXDECOMPILER_ARM_64
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_msvc.def"
#include "xxdecompiler/xxdecompiler_mode_msvc_old.def"
#undef XDM_MSVC
#define XDM_TCC(id, name, arch, extra, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_tcc.def"
#undef XDM_TCC
#define XDM_CC(id, name, arch, compiler, optimization, convention, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_cc.def"
#undef XDM_CC
#define XDM_LINUX(id, name, arch, compiler, optimization, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_linux.def"
#include "xxdecompiler/xxdecompiler_mode_linux_arm32.def"
#undef XDM_LINUX
#define XDM_RETRO_M68000 XXDECOMPILER_FAMILY_M68K, XXDECOMPILER_C, XXDECOMPILER_M68K_68000
#define XDM_RETRO_M68020 XXDECOMPILER_FAMILY_M68K, XXDECOMPILER_C, XXDECOMPILER_M68K_68020
#define XDM_RETRO_Z80 XXDECOMPILER_FAMILY_Z80, XXDECOMPILER_C, XXDECOMPILER_Z80_Z80
#define XDM_RETRO_I8080 XXDECOMPILER_FAMILY_Z80, XXDECOMPILER_C, XXDECOMPILER_Z80_I8080
#define XDM_RETRO(id, name, cpu, compiler, extra, version) [XXDECOMPILER_MODE_##id] = {name, XDM_RETRO_##cpu, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_retro.def"
#undef XDM_RETRO
#define XDM_DOS16(id, name, compiler, optimization, convention, model, version) \
    [XXDECOMPILER_MODE_##id] = {name, XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_16, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_dos16.def"
#undef XDM_DOS16
#define XDM_MSVC_FAMILY_RISCV32 XXDECOMPILER_FAMILY_RISCV, XXDECOMPILER_C, XXDECOMPILER_RISCV_32
#define XDM_MSVC_FAMILY_RISCV64 XXDECOMPILER_FAMILY_RISCV, XXDECOMPILER_C, XXDECOMPILER_RISCV_64
#define XDM_MSVC_FAMILY_MIPS32EL XXDECOMPILER_FAMILY_MIPS, XXDECOMPILER_C, XXDECOMPILER_MIPS_32
#define XDM_MSVC_FAMILY_MIPS32 XXDECOMPILER_FAMILY_MIPS, XXDECOMPILER_C, XXDECOMPILER_MIPS_32_BIG
#define XDM_LINUX(id, name, arch, compiler, optimization, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_risc.def"
#undef XDM_LINUX
#define XDM_WIN16(id, name, compiler, optimization, convention, model, version, system) \
    [XXDECOMPILER_MODE_##id] = {name, XXDECOMPILER_FAMILY_X86, XXDECOMPILER_C, XXDECOMPILER_X86_16, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_win16.def"
#undef XDM_WIN16
#define XDM_SMALL8_AVR XXDECOMPILER_FAMILY_AVR, XXDECOMPILER_C, XXDECOMPILER_AVR_AVR5
#define XDM_SMALL8_Z80 XXDECOMPILER_FAMILY_Z80, XXDECOMPILER_C, XXDECOMPILER_Z80_Z80
#define XDM_SMALL8_MOS65XX XXDECOMPILER_FAMILY_MOS65XX, XXDECOMPILER_C, XXDECOMPILER_MOS65XX_6502
#define XDM_SMALL8_MCS51 XXDECOMPILER_FAMILY_MCS51, XXDECOMPILER_C, XXDECOMPILER_MCS51_8051
#define XDM_SMALL8(id, name, cpu, compiler, optimization, version) [XXDECOMPILER_MODE_##id] = {name, XDM_SMALL8_##cpu, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_small8.def"
#undef XDM_SMALL8
#define XDM_MACOS(id, name, arch, compiler, optimization, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_macos.def"
#undef XDM_MACOS
#define XDM_FLAT32(id, name, system, compiler, optimization, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_X86, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_flat32.def"
#undef XDM_FLAT32
#define XDM_MSVC_FAMILY_PPC32 XXDECOMPILER_FAMILY_PPC, XXDECOMPILER_C, XXDECOMPILER_PPC_32_BIG
#define XDM_MSVC_FAMILY_PPC64LE XXDECOMPILER_FAMILY_PPC, XXDECOMPILER_C, XXDECOMPILER_PPC_64
#define XDM_MSVC_FAMILY_PPC64 XXDECOMPILER_FAMILY_PPC, XXDECOMPILER_C, XXDECOMPILER_PPC_64_BIG
#define XDM_MSVC_FAMILY_SPARC32 XXDECOMPILER_FAMILY_SPARC, XXDECOMPILER_C, XXDECOMPILER_SPARC_32
#define XDM_MSVC_FAMILY_SPARC64 XXDECOMPILER_FAMILY_SPARC, XXDECOMPILER_C, XXDECOMPILER_SPARC_64
#define XDM_LINUX(id, name, arch, compiler, optimization, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_ppcsparc.def"
#undef XDM_LINUX
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_msvc_cpp.def"
#undef XDM_MSVC
#define XDM_CPP(id, name, arch, compiler, optimization, version, system) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_cc_cpp.def"
#undef XDM_CPP
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_msvc_cpp2.def"
#undef XDM_MSVC
#define XDM_CPP(id, name, arch, compiler, optimization, version, system) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_cc_cpp2.def"
#undef XDM_CPP
#define XDM_CC(id, name, arch, compiler, optimization, convention, version) [XXDECOMPILER_MODE_##id] = {name, XDM_MSVC_FAMILY_##arch, XXDECOMPILER_MODE_INPUT_NATIVE},
#include "xxdecompiler/xxdecompiler_mode_old_cpp.def"
#undef XDM_CC
};

#define XDM_MSVC_X86 XXDECOMPILER_FAMILY_X86, XXDECOMPILER_X86_32
#define XDM_MSVC_X64 XXDECOMPILER_FAMILY_X86, XXDECOMPILER_X86_64
#define XDM_MSVC_ARM32 XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_ARM_THUMB
#define XDM_MSVC_A32 XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_ARM_32
#define XDM_MSVC_ARM64 XXDECOMPILER_FAMILY_ARM, XXDECOMPILER_ARM_64
#define XDM_MSVC_RISCV32 XXDECOMPILER_FAMILY_RISCV, XXDECOMPILER_RISCV_32
#define XDM_MSVC_RISCV64 XXDECOMPILER_FAMILY_RISCV, XXDECOMPILER_RISCV_64
#define XDM_MSVC_MIPS32EL XXDECOMPILER_FAMILY_MIPS, XXDECOMPILER_MIPS_32
#define XDM_MSVC_MIPS32 XXDECOMPILER_FAMILY_MIPS, XXDECOMPILER_MIPS_32_BIG
#define XDM_MSVC_PPC32 XXDECOMPILER_FAMILY_PPC, XXDECOMPILER_PPC_32_BIG
#define XDM_MSVC_PPC64LE XXDECOMPILER_FAMILY_PPC, XXDECOMPILER_PPC_64
#define XDM_MSVC_PPC64 XXDECOMPILER_FAMILY_PPC, XXDECOMPILER_PPC_64_BIG
#define XDM_MSVC_SPARC32 XXDECOMPILER_FAMILY_SPARC, XXDECOMPILER_SPARC_32
#define XDM_MSVC_SPARC64 XXDECOMPILER_FAMILY_SPARC, XXDECOMPILER_SPARC_64

static const xxdecompiler_msvc_profile xdm_msvc_profiles[] = {
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    {XDM_MSVC_##arch, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_MSVC_##extra, XXDECOMPILER_SYSTEM_WINDOWS},
#include "xxdecompiler/xxdecompiler_mode_msvc.def"
#undef XDM_MSVC
}, xdm_msvc_old_profiles[] = {
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    {XDM_MSVC_##arch, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_MSVC_##extra, XXDECOMPILER_SYSTEM_WINDOWS},
#include "xxdecompiler/xxdecompiler_mode_msvc_old.def"
#undef XDM_MSVC
}, xdm_msvc_cpp_profiles[] = {
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    {XDM_MSVC_##arch, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_MSVC_##extra, XXDECOMPILER_SYSTEM_WINDOWS, .cplusplus = true},
#include "xxdecompiler/xxdecompiler_mode_msvc_cpp.def"
#undef XDM_MSVC
}, xdm_msvc_cpp2_profiles[] = {
#define XDM_MSVC(id, name, arch, optimization, convention, extra, version) \
    {XDM_MSVC_##arch, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_MSVC_##extra, XXDECOMPILER_SYSTEM_WINDOWS, .cplusplus = true},
#include "xxdecompiler/xxdecompiler_mode_msvc_cpp2.def"
#undef XDM_MSVC
};
enum { XDM_MSVC_CPP2_COUNT = sizeof(xdm_msvc_cpp2_profiles) / sizeof(xdm_msvc_cpp2_profiles[0]), XDM_MSVC_CPP2_FIRST = XXDECOMPILER_MODE_X64_MSVC_CPP_OD_1429 };
enum { XDM_MSVC_CPP_COUNT = sizeof(xdm_msvc_cpp_profiles) / sizeof(xdm_msvc_cpp_profiles[0]), XDM_MSVC_CPP_FIRST = XXDECOMPILER_MODE_X64_MSVC_CPP_O2_1444 };
enum { XDM_MSVC_COUNT = sizeof(xdm_msvc_profiles) / sizeof(xdm_msvc_profiles[0]), XDM_MSVC_FIRST = XXDECOMPILER_MODE_X86_MSVC_C_OD_GD_1444 };
enum { XDM_MSVC_OLD_COUNT = sizeof(xdm_msvc_old_profiles) / sizeof(xdm_msvc_old_profiles[0]), XDM_MSVC_OLD_FIRST = XXDECOMPILER_MODE_X86_MSVC_C_OD_GD_0600 };

bool xxdecompiler_mode_msvc_profile(xxdecompiler_mode mode, xxdecompiler_msvc_profile *profile)
{
    if (profile && (unsigned)mode >= (unsigned)XDM_MSVC_OLD_FIRST && (unsigned)mode - (unsigned)XDM_MSVC_OLD_FIRST < (unsigned)XDM_MSVC_OLD_COUNT) {
        *profile = xdm_msvc_old_profiles[(unsigned)mode - (unsigned)XDM_MSVC_OLD_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_MSVC_CPP_FIRST && (unsigned)mode - (unsigned)XDM_MSVC_CPP_FIRST < (unsigned)XDM_MSVC_CPP_COUNT) {
        *profile = xdm_msvc_cpp_profiles[(unsigned)mode - (unsigned)XDM_MSVC_CPP_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_MSVC_CPP2_FIRST && (unsigned)mode - (unsigned)XDM_MSVC_CPP2_FIRST < (unsigned)XDM_MSVC_CPP2_COUNT) {
        *profile = xdm_msvc_cpp2_profiles[(unsigned)mode - (unsigned)XDM_MSVC_CPP2_FIRST];
        return true;
    }
    if ((unsigned)mode < (unsigned)XDM_MSVC_FIRST || (unsigned)mode - (unsigned)XDM_MSVC_FIRST >= (unsigned)XDM_MSVC_COUNT || !profile)
        return false;
    *profile = xdm_msvc_profiles[(unsigned)mode - (unsigned)XDM_MSVC_FIRST];
    return true;
}

static const xxdecompiler_tcc_profile xdm_tcc_profiles[] = {
#define XDM_TCC(id, name, arch, extra, version) {XDM_MSVC_##arch, version, XXDECOMPILER_TCC_##extra},
#include "xxdecompiler/xxdecompiler_mode_tcc.def"
#undef XDM_TCC
};
enum { XDM_TCC_COUNT = sizeof(xdm_tcc_profiles) / sizeof(xdm_tcc_profiles[0]), XDM_TCC_FIRST = XXDECOMPILER_MODE_X86_TCC_C_0927 };

bool xxdecompiler_mode_tcc_profile(xxdecompiler_mode mode, xxdecompiler_tcc_profile *profile)
{
    if ((unsigned)mode < (unsigned)XDM_TCC_FIRST || (unsigned)mode - (unsigned)XDM_TCC_FIRST >= (unsigned)XDM_TCC_COUNT || !profile)
        return false;
    *profile = xdm_tcc_profiles[(unsigned)mode - (unsigned)XDM_TCC_FIRST];
    return true;
}

static const xxdecompiler_cc_profile xdm_cc_profiles[] = {
#define XDM_CC(id, name, arch, compiler, optimization, convention, version) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_SYSTEM_WINDOWS},
#include "xxdecompiler/xxdecompiler_mode_cc.def"
#undef XDM_CC
}, xdm_linux_profiles[] = {
#define XDM_LINUX(id, name, arch, compiler, optimization, version) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_LINUX},
#include "xxdecompiler/xxdecompiler_mode_linux.def"
#include "xxdecompiler/xxdecompiler_mode_linux_arm32.def"
#undef XDM_LINUX
}, xdm_dos16_profiles[] = {
#define XDM_DOS16(id, name, compiler, optimization, convention, model, version) \
    {XXDECOMPILER_FAMILY_X86, XXDECOMPILER_X86_16, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_SYSTEM_DOS, XXDECOMPILER_MODEL_##model},
#include "xxdecompiler/xxdecompiler_mode_dos16.def"
#undef XDM_DOS16
}, xdm_risc_profiles[] = {
#define XDM_LINUX(id, name, arch, compiler, optimization, version) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_LINUX},
#include "xxdecompiler/xxdecompiler_mode_risc.def"
#undef XDM_LINUX
}, xdm_win16_profiles[] = {
#define XDM_WIN16(id, name, compiler, optimization, convention, model, version, system) \
    {XXDECOMPILER_FAMILY_X86, XXDECOMPILER_X86_16, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_SYSTEM_##system, XXDECOMPILER_MODEL_##model},
#include "xxdecompiler/xxdecompiler_mode_win16.def"
#undef XDM_WIN16
}, xdm_macos_profiles[] = {
#define XDM_MACOS(id, name, arch, compiler, optimization, version) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_MACOS},
#include "xxdecompiler/xxdecompiler_mode_macos.def"
#undef XDM_MACOS
}, xdm_flat32_profiles[] = {
#define XDM_FLAT32(id, name, system, compiler, optimization, version) \
    {XDM_MSVC_X86, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_##system},
#include "xxdecompiler/xxdecompiler_mode_flat32.def"
#undef XDM_FLAT32
}, xdm_ppcsparc_profiles[] = {
#define XDM_LINUX(id, name, arch, compiler, optimization, version) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_LINUX},
#include "xxdecompiler/xxdecompiler_mode_ppcsparc.def"
#undef XDM_LINUX
}, xdm_cc_cpp_profiles[] = {
#define XDM_CPP(id, name, arch, compiler, optimization, version, system) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_##system, .cplusplus = true},
#include "xxdecompiler/xxdecompiler_mode_cc_cpp.def"
#undef XDM_CPP
}, xdm_cc_cpp2_profiles[] = {
#define XDM_CPP(id, name, arch, compiler, optimization, version, system) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_GD, XXDECOMPILER_SYSTEM_##system, .cplusplus = true},
#include "xxdecompiler/xxdecompiler_mode_cc_cpp2.def"
#undef XDM_CPP
}, xdm_old_cpp_profiles[] = {
#define XDM_CC(id, name, arch, compiler, optimization, convention, version) \
    {XDM_MSVC_##arch, XXDECOMPILER_CC_##compiler, version, XXDECOMPILER_MSVC_##optimization, XXDECOMPILER_MSVC_##convention, XXDECOMPILER_SYSTEM_WINDOWS, .cplusplus = true},
#include "xxdecompiler/xxdecompiler_mode_old_cpp.def"
#undef XDM_CC
};
enum { XDM_OLD_CPP_COUNT = sizeof(xdm_old_cpp_profiles) / sizeof(xdm_old_cpp_profiles[0]), XDM_OLD_CPP_FIRST = XXDECOMPILER_MODE_X86_BORLAND_CPP_OD_0520 };
enum { XDM_CC_CPP2_COUNT = sizeof(xdm_cc_cpp2_profiles) / sizeof(xdm_cc_cpp2_profiles[0]), XDM_CC_CPP2_FIRST = XXDECOMPILER_MODE_X64_GCC_CPP_O0_1310 };
enum { XDM_CC_CPP_COUNT = sizeof(xdm_cc_cpp_profiles) / sizeof(xdm_cc_cpp_profiles[0]), XDM_CC_CPP_FIRST = XXDECOMPILER_MODE_X64_GCC_CPP_O2_1310 };
enum { XDM_WIN16_COUNT = sizeof(xdm_win16_profiles) / sizeof(xdm_win16_profiles[0]), XDM_WIN16_FIRST = XXDECOMPILER_MODE_X86_16_WATCOM_C_OD_WIN_S_0200 };
enum { XDM_MACOS_COUNT = sizeof(xdm_macos_profiles) / sizeof(xdm_macos_profiles[0]), XDM_MACOS_FIRST = XXDECOMPILER_MODE_X64_MACOS_CLANG_C_O0_2210 };
enum { XDM_FLAT32_COUNT = sizeof(xdm_flat32_profiles) / sizeof(xdm_flat32_profiles[0]), XDM_FLAT32_FIRST = XXDECOMPILER_MODE_X86_DJGPP_C_O0_1220 };
enum { XDM_PPCSPARC_COUNT = sizeof(xdm_ppcsparc_profiles) / sizeof(xdm_ppcsparc_profiles[0]), XDM_PPCSPARC_FIRST = XXDECOMPILER_MODE_PPC32_LINUX_CLANG_C_O0_2110 };
enum { XDM_DOS16_COUNT = sizeof(xdm_dos16_profiles) / sizeof(xdm_dos16_profiles[0]), XDM_DOS16_FIRST = XXDECOMPILER_MODE_X86_16_TURBOC_C_OD_S_0200 };
enum { XDM_RISC_COUNT = sizeof(xdm_risc_profiles) / sizeof(xdm_risc_profiles[0]), XDM_RISC_FIRST = XXDECOMPILER_MODE_RISCV64_GCC_C_O0_1520 };
enum { XDM_CC_COUNT = sizeof(xdm_cc_profiles) / sizeof(xdm_cc_profiles[0]), XDM_CC_FIRST = XXDECOMPILER_MODE_X64_GCC_C_O0_1310 };
enum { XDM_LINUX_COUNT = sizeof(xdm_linux_profiles) / sizeof(xdm_linux_profiles[0]), XDM_LINUX_FIRST = XXDECOMPILER_MODE_X64_LINUX_GCC_C_O0_1320 };

bool xxdecompiler_mode_cc_profile(xxdecompiler_mode mode, xxdecompiler_cc_profile *profile)
{
    if (profile && (unsigned)mode >= (unsigned)XDM_DOS16_FIRST && (unsigned)mode - (unsigned)XDM_DOS16_FIRST < (unsigned)XDM_DOS16_COUNT) {
        *profile = xdm_dos16_profiles[(unsigned)mode - (unsigned)XDM_DOS16_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_WIN16_FIRST && (unsigned)mode - (unsigned)XDM_WIN16_FIRST < (unsigned)XDM_WIN16_COUNT) {
        *profile = xdm_win16_profiles[(unsigned)mode - (unsigned)XDM_WIN16_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_MACOS_FIRST && (unsigned)mode - (unsigned)XDM_MACOS_FIRST < (unsigned)XDM_MACOS_COUNT) {
        *profile = xdm_macos_profiles[(unsigned)mode - (unsigned)XDM_MACOS_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_FLAT32_FIRST && (unsigned)mode - (unsigned)XDM_FLAT32_FIRST < (unsigned)XDM_FLAT32_COUNT) {
        *profile = xdm_flat32_profiles[(unsigned)mode - (unsigned)XDM_FLAT32_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_PPCSPARC_FIRST && (unsigned)mode - (unsigned)XDM_PPCSPARC_FIRST < (unsigned)XDM_PPCSPARC_COUNT) {
        *profile = xdm_ppcsparc_profiles[(unsigned)mode - (unsigned)XDM_PPCSPARC_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_CC_CPP_FIRST && (unsigned)mode - (unsigned)XDM_CC_CPP_FIRST < (unsigned)XDM_CC_CPP_COUNT) {
        *profile = xdm_cc_cpp_profiles[(unsigned)mode - (unsigned)XDM_CC_CPP_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_CC_CPP2_FIRST && (unsigned)mode - (unsigned)XDM_CC_CPP2_FIRST < (unsigned)XDM_CC_CPP2_COUNT) {
        *profile = xdm_cc_cpp2_profiles[(unsigned)mode - (unsigned)XDM_CC_CPP2_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_OLD_CPP_FIRST && (unsigned)mode - (unsigned)XDM_OLD_CPP_FIRST < (unsigned)XDM_OLD_CPP_COUNT) {
        *profile = xdm_old_cpp_profiles[(unsigned)mode - (unsigned)XDM_OLD_CPP_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_RISC_FIRST && (unsigned)mode - (unsigned)XDM_RISC_FIRST < (unsigned)XDM_RISC_COUNT) {
        *profile = xdm_risc_profiles[(unsigned)mode - (unsigned)XDM_RISC_FIRST];
        return true;
    }
    if (profile && (unsigned)mode >= (unsigned)XDM_LINUX_FIRST && (unsigned)mode - (unsigned)XDM_LINUX_FIRST < (unsigned)XDM_LINUX_COUNT) {
        *profile = xdm_linux_profiles[(unsigned)mode - (unsigned)XDM_LINUX_FIRST];
        return true;
    }
    if ((unsigned)mode < (unsigned)XDM_CC_FIRST || (unsigned)mode - (unsigned)XDM_CC_FIRST >= (unsigned)XDM_CC_COUNT || !profile)
        return false;
    *profile = xdm_cc_profiles[(unsigned)mode - (unsigned)XDM_CC_FIRST];
    return true;
}

#define XDM_RETRO_PROFILE_M68000 XXDECOMPILER_FAMILY_M68K, XXDECOMPILER_M68K_68000
#define XDM_RETRO_PROFILE_M68020 XXDECOMPILER_FAMILY_M68K, XXDECOMPILER_M68K_68020
#define XDM_RETRO_PROFILE_Z80 XXDECOMPILER_FAMILY_Z80, XXDECOMPILER_Z80_Z80
#define XDM_RETRO_PROFILE_I8080 XXDECOMPILER_FAMILY_Z80, XXDECOMPILER_Z80_I8080
static const xxdecompiler_retro_profile xdm_retro_profiles[] = {
#define XDM_RETRO(id, name, cpu, compiler, extra, version) {XDM_RETRO_PROFILE_##cpu, XXDECOMPILER_RETRO_##compiler, XXDECOMPILER_RETRO_##extra, version},
#include "xxdecompiler/xxdecompiler_mode_retro.def"
#undef XDM_RETRO
};
enum { XDM_RETRO_COUNT = sizeof(xdm_retro_profiles) / sizeof(xdm_retro_profiles[0]), XDM_RETRO_FIRST = XXDECOMPILER_MODE_M68K_CC68K_C_120 };

bool xxdecompiler_mode_retro_profile(xxdecompiler_mode mode, xxdecompiler_retro_profile *profile)
{
    if ((unsigned)mode < (unsigned)XDM_RETRO_FIRST || (unsigned)mode - (unsigned)XDM_RETRO_FIRST >= (unsigned)XDM_RETRO_COUNT || !profile) return false;
    *profile = xdm_retro_profiles[(unsigned)mode - (unsigned)XDM_RETRO_FIRST];
    return true;
}

#define XDM_SMALL8_PROFILE_AVR XXDECOMPILER_FAMILY_AVR, XXDECOMPILER_AVR_AVR5
#define XDM_SMALL8_PROFILE_Z80 XXDECOMPILER_FAMILY_Z80, XXDECOMPILER_Z80_Z80
#define XDM_SMALL8_PROFILE_MOS65XX XXDECOMPILER_FAMILY_MOS65XX, XXDECOMPILER_MOS65XX_6502
#define XDM_SMALL8_PROFILE_MCS51 XXDECOMPILER_FAMILY_MCS51, XXDECOMPILER_MCS51_8051
static const xxdecompiler_small8_profile xdm_small8_profiles[] = {
#define XDM_SMALL8(id, name, cpu, compiler, optimization, version) {XDM_SMALL8_PROFILE_##cpu, XXDECOMPILER_SMALL8_##compiler, XXDECOMPILER_SMALL8_##optimization, version},
#include "xxdecompiler/xxdecompiler_mode_small8.def"
#undef XDM_SMALL8
};
enum { XDM_SMALL8_COUNT = sizeof(xdm_small8_profiles) / sizeof(xdm_small8_profiles[0]), XDM_SMALL8_FIRST = XXDECOMPILER_MODE_AVR_GCC_C_O0_1610 };

bool xxdecompiler_mode_small8_profile(xxdecompiler_mode mode, xxdecompiler_small8_profile *profile)
{
    if ((unsigned)mode < (unsigned)XDM_SMALL8_FIRST || (unsigned)mode - (unsigned)XDM_SMALL8_FIRST >= (unsigned)XDM_SMALL8_COUNT || !profile) return false;
    *profile = xdm_small8_profiles[(unsigned)mode - (unsigned)XDM_SMALL8_FIRST];
    return true;
}

bool xxdecompiler_mode_c_profile(xxdecompiler_mode mode, xxdecompiler_msvc_profile *profile)
{
    xxdecompiler_small8_profile small8;
    xxdecompiler_tcc_profile tcc;
    xxdecompiler_cc_profile cc;
    xxdecompiler_retro_profile retro;
    if (xxdecompiler_mode_msvc_profile(mode, profile)) return true;
    if (!profile) return false;
    if (xxdecompiler_mode_small8_profile(mode, &small8)) {
        /* No system: the image is the program a microcontroller is flashed with. */
        memset(profile, 0, sizeof(*profile));
        profile->family = small8.family;
        profile->decode_mode = small8.decode_mode;
        profile->optimization = small8.optimization == XXDECOMPILER_SMALL8_O0 ? XXDECOMPILER_MSVC_OD : small8.optimization == XXDECOMPILER_SMALL8_O2 ? XXDECOMPILER_MSVC_O2 : XXDECOMPILER_MSVC_O1;
        profile->convention = XXDECOMPILER_MSVC_GD;
        return true;
    }
    if (xxdecompiler_mode_retro_profile(mode, &retro)) {
        /* Neither system: the image is an Amiga hunk file or a CP/M program. */
        memset(profile, 0, sizeof(*profile));
        profile->family = retro.family;
        profile->decode_mode = retro.decode_mode;
        profile->optimization = XXDECOMPILER_MSVC_OD;
        profile->convention = XXDECOMPILER_MSVC_GD;
        return true;
    }
    if (xxdecompiler_mode_cc_profile(mode, &cc)) {
        memset(profile, 0, sizeof(*profile));
        profile->family = cc.family;
        profile->decode_mode = cc.decode_mode;
        profile->optimization = cc.optimization;
        profile->convention = cc.convention;
        profile->system = cc.system;
        profile->model = cc.model;
        profile->cplusplus = cc.cplusplus;
        profile->this_is_argument = cc.cplusplus && (cc.compiler == XXDECOMPILER_CC_BORLAND || cc.compiler == XXDECOMPILER_CC_WATCOM);
        profile->x87_extended = cc.family == XXDECOMPILER_FAMILY_X86 && cc.decode_mode == XXDECOMPILER_X86_32 && cc.compiler == XXDECOMPILER_CC_GCC;
        profile->gnu_windows = cc.cplusplus && cc.compiler == XXDECOMPILER_CC_GCC && cc.system == XXDECOMPILER_SYSTEM_WINDOWS;
        profile->own_classes = profile->this_is_argument || (cc.cplusplus && cc.compiler == XXDECOMPILER_CC_DMC);
        return true;
    }
    if (!xxdecompiler_mode_tcc_profile(mode, &tcc)) return false;
    memset(profile, 0, sizeof(*profile));
    profile->family = tcc.family;
    profile->decode_mode = tcc.decode_mode;
    profile->system = XXDECOMPILER_SYSTEM_WINDOWS_TCC;
    profile->optimization = XXDECOMPILER_MSVC_OD;
    profile->convention = XXDECOMPILER_MSVC_GD;
    return true;
}

static const xdm_mode_entry *xdm_entry(xxdecompiler_mode mode)
{
    if ((unsigned)mode == 0u || (unsigned)mode >= (unsigned)XXDECOMPILER_MODE_COUNT)
        return NULL;
    if (!xdm_modes[mode].name)
        return NULL;
    return &xdm_modes[mode];
}

size_t xxdecompiler_mode_count(void)
{
    return (size_t)XXDECOMPILER_MODE_COUNT - 1u;
}

xxdecompiler_mode xxdecompiler_mode_at(size_t index)
{
    if (index >= xxdecompiler_mode_count())
        return XXDECOMPILER_MODE_INVALID;
    return (xxdecompiler_mode)(index + 1u);
}

const char *xxdecompiler_mode_name(xxdecompiler_mode mode)
{
    const xdm_mode_entry *entry = xdm_entry(mode);
    return entry ? entry->name : NULL;
}

static int xdm_ascii_lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

xxdecompiler_mode xxdecompiler_mode_from_name(const char *name)
{
    char alias[64];
    size_t i;
    if (!name)
        return XXDECOMPILER_MODE_INVALID;
    /* MinGW is GCC for Windows: x64_mingw_c_o2_1310 is x64_gcc_c_o2_1310. */
    if ((name[0] == 'x' || name[0] == 'X') && strlen(name) > 9 && strlen(name) < sizeof(alias) && name[3] == '_' && name[9] == '_') {
        static const char mingw[] = "mingw";
        for (i = 0; i < 5 && mingw[i] == xdm_ascii_lower((unsigned char)name[4 + i]); ++i) {}
        if (i == 5) {
            memcpy(alias, name, 4);
            memcpy(alias + 4, "gcc", 3);
            memcpy(alias + 7, name + 9, strlen(name + 9) + 1);
            name = alias;
        }
    }
    for (i = 0; i < XXDECOMPILER_MODE_COUNT; ++i) {
        const char *a = xdm_modes[i].name, *b = name;
        if (!a)
            continue;
        while (*a && *b && *a == xdm_ascii_lower((unsigned char)*b)) {
            ++a;
            ++b;
        }
        if (!*a && !*b)
            return (xxdecompiler_mode)i;
    }
    return XXDECOMPILER_MODE_INVALID;
}

bool xxdecompiler_mode_describe(xxdecompiler_mode mode, xxdecompiler_mode_descriptor *descriptor)
{
    const xdm_mode_entry *entry = xdm_entry(mode);
    if (!entry || !descriptor)
        return false;
    descriptor->mode = mode;
    descriptor->name = entry->name;
    descriptor->family = entry->family;
    descriptor->language = entry->language;
    descriptor->decode_mode = entry->decode_mode;
    descriptor->input = entry->input;
    return true;
}

bool xxdecompiler_mode_enabled(xxdecompiler_mode mode)
{
    const xdm_mode_entry *entry = xdm_entry(mode);
    if (!entry)
        return false;
    if (!xxdecompiler_family_enabled(entry->family))
        return false;
    if (entry->family == XXDECOMPILER_FAMILY_X86 || entry->family == XXDECOMPILER_FAMILY_ARM)
        return entry->decode_mode == 16u || entry->decode_mode == 32u || entry->decode_mode == 64u;
    if (entry->family == XXDECOMPILER_FAMILY_RISCV || entry->family == XXDECOMPILER_FAMILY_MIPS) return true;
    if (entry->family == XXDECOMPILER_FAMILY_PPC || entry->family == XXDECOMPILER_FAMILY_SPARC) return true;
    if (entry->family == XXDECOMPILER_FAMILY_M68K) return entry->decode_mode == XXDECOMPILER_M68K_68000 || entry->decode_mode == XXDECOMPILER_M68K_68020;
    if (entry->family == XXDECOMPILER_FAMILY_Z80) return entry->decode_mode == XXDECOMPILER_Z80_Z80 || entry->decode_mode == XXDECOMPILER_Z80_I8080;
    if (entry->family == XXDECOMPILER_FAMILY_AVR) return entry->decode_mode == XXDECOMPILER_AVR_AVR5;
    if (entry->family == XXDECOMPILER_FAMILY_MOS65XX) return entry->decode_mode == XXDECOMPILER_MOS65XX_6502;
    if (entry->family == XXDECOMPILER_FAMILY_MCS51) return entry->decode_mode == XXDECOMPILER_MCS51_8051;
    return xxbyte_check_mode((xxbyte_family)entry->family, entry->decode_mode) == XXBYTE_STATUS_OK;
}

/* ---- Intermediate language storage ---- */

struct xxdecompiler_il {
    xxdecompiler_mode mode;
    xxdecompiler_family family;
    xxdecompiler_language language;
    uint32_t decode_mode;
    bool complete;
    bool source_is_assembly;
    xxdecompiler_il_function *functions;
    size_t function_count, function_capacity;
    bool *repeated_property;
};

static char *xdm_strdup(const char *text)
{
    size_t size;
    char *copy;
    if (!text)
        return NULL;
    size = strlen(text) + 1u;
    copy = (char *)malloc(size);
    if (copy)
        memcpy(copy, text, size);
    return copy;
}

static xxdecompiler_il *xdm_il_create(const xdm_mode_entry *entry, xxdecompiler_mode mode, bool complete)
{
    xxdecompiler_il *il = (xxdecompiler_il *)calloc(1, sizeof(*il));
    if (!il)
        return NULL;
    il->mode = mode;
    il->family = entry->family;
    il->language = entry->language;
    il->decode_mode = entry->decode_mode;
    il->complete = complete;
    return il;
}

void xxdecompiler_il_free(xxdecompiler_il *il)
{
    size_t i, j;
    if (!il)
        return;
    for (i = 0; i < il->function_count; ++i) {
        xxdecompiler_il_function *fn = il->functions + i;
        free((void *)fn->name);
        free((void *)fn->selector);
        free((void *)fn->owner);
        for (j = 0; j < fn->node_count; ++j)
            free((void *)fn->nodes[j].text);
        free((void *)fn->nodes);
    }
    free(il->repeated_property);
    free(il->functions);
    free(il);
}

xxdecompiler_mode xxdecompiler_il_mode(const xxdecompiler_il *il)
{
    return il ? il->mode : XXDECOMPILER_MODE_INVALID;
}

bool xxdecompiler_il_complete(const xxdecompiler_il *il)
{
    return il ? il->complete : false;
}

size_t xxdecompiler_il_function_count(const xxdecompiler_il *il)
{
    return il ? il->function_count : 0;
}

const xxdecompiler_il_function *xxdecompiler_il_function_at(const xxdecompiler_il *il, size_t index)
{
    return il && index < il->function_count ? il->functions + index : NULL;
}

static xxdecompiler_il_function *xdm_il_add_function(xxdecompiler_il *il, const char *name, const char *selector, const char *owner,
                                                     xxdecompiler_family family, xxdecompiler_language language, uint32_t decode_mode)
{
    xxdecompiler_il_function *fn;
    if (il->function_count == il->function_capacity) {
        size_t next = il->function_capacity ? il->function_capacity * 2u : 4u;
        xxdecompiler_il_function *grown = (xxdecompiler_il_function *)realloc(il->functions, next * sizeof(*grown));
        if (!grown)
            return NULL;
        il->functions = grown;
        il->function_capacity = next;
    }
    fn = il->functions + il->function_count;
    memset(fn, 0, sizeof(*fn));
    fn->name = xdm_strdup(name ? name : "");
    fn->selector = selector ? xdm_strdup(selector) : NULL;
    fn->owner = owner ? xdm_strdup(owner) : NULL;
    if (!fn->name || (selector && !fn->selector) || (owner && !fn->owner)) {
        free((void *)fn->name);
        free((void *)fn->selector);
        free((void *)fn->owner);
        memset(fn, 0, sizeof(*fn));
        return NULL;
    }
    fn->family = family;
    fn->language = language;
    fn->decode_mode = decode_mode;
    fn->status = XXDECOMPILER_OK;
    fn->complete = false;
    ++il->function_count;
    return fn;
}

static int xdm_is_ident_char(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$' || c == '.' || c == '@';
}

static int xdm_starts_with(const char *text, size_t size, const char *prefix)
{
    size_t n = strlen(prefix);
    return size >= n && !memcmp(text, prefix, n);
}

static xxdecompiler_il_node_kind xdm_classify(xxdecompiler_language language, const char *line, size_t size, size_t indent)
{
    const char *text = line + indent;
    size_t n = size - indent;
    size_t i;
    int c_like = language == XXDECOMPILER_C || language == XXDECOMPILER_JAVA || language == XXDECOMPILER_CSHARP || language == XXDECOMPILER_SOLIDITY ||
                 language == XXDECOMPILER_ACTIONSCRIPT;

    while (n && (text[n - 1u] == ' ' || text[n - 1u] == '\t' || text[n - 1u] == '\r'))
        --n;
    if (!n)
        return XXDECOMPILER_IL_NODE_BLANK;
    /* Comments. */
    if ((n >= 2u && text[0] == '/' && text[1] == '/') || (n >= 2u && text[0] == '/' && text[1] == '*') ||
        (n >= 2u && text[0] == '*' && (text[1] == ' ' || text[1] == '\t' || text[1] == '/')))
        return XXDECOMPILER_IL_NODE_COMMENT;
    if ((language == XXDECOMPILER_PYTHON || language == XXDECOMPILER_RUBY) && text[0] == '#')
        return XXDECOMPILER_IL_NODE_COMMENT;
    if (language == XXDECOMPILER_LUA && n >= 2u && text[0] == '-' && text[1] == '-')
        return XXDECOMPILER_IL_NODE_COMMENT;
    if (language == XXDECOMPILER_NSIS && (text[0] == ';' || text[0] == '#' || (n >= 2u && text[0] == '/' && text[1] == '/')))
        return XXDECOMPILER_IL_NODE_COMMENT;
    if (language == XXDECOMPILER_VISUAL_BASIC &&
        (text[0] == '\'' || (n >= 4u && (text[0] == 'R' || text[0] == 'r') && (text[1] == 'E' || text[1] == 'e') && (text[2] == 'M' || text[2] == 'm') && text[3] == ' ')))
        return XXDECOMPILER_IL_NODE_COMMENT;
    if (language == XXDECOMPILER_PASCAL && (text[0] == '{' || (n >= 2u && text[0] == '/' && text[1] == '/')))
        return XXDECOMPILER_IL_NODE_COMMENT;
    if (c_like && text[0] == '#') {
        static const char *const directives[] = {"#include", "#define", "#undef", "#pragma", "#if", "#ifdef", "#ifndef", "#else", "#elif", "#endif",
                                                 "#region", "#endregion", "#error", "#warning", "#line", "#nullable"};
        for (i = 0; i < sizeof(directives) / sizeof(directives[0]); ++i)
            if (xdm_starts_with(text, n, directives[i])) {
                size_t len = strlen(directives[i]);
                if (len == n || text[len] == ' ' || text[len] == '\t')
                    return XXDECOMPILER_IL_NODE_DIRECTIVE;
            }
    }
    /* Closing brace lines. */
    if (n == 1u && (text[0] == '}' || text[0] == ')'))
        return XXDECOMPILER_IL_NODE_BLOCK_CLOSE;
    if (n == 2u && text[0] == '}' && text[1] == ';')
        return XXDECOMPILER_IL_NODE_BLOCK_CLOSE;
    /* Opening brace lines. */
    if (text[n - 1u] == '{')
        return XXDECOMPILER_IL_NODE_BLOCK_OPEN;
    if ((language == XXDECOMPILER_PYTHON || language == XXDECOMPILER_RUBY) && text[n - 1u] == ':')
        return XXDECOMPILER_IL_NODE_BLOCK_OPEN;
    /* Statement labels in brace languages. */
    if (text[n - 1u] == ':' && language != XXDECOMPILER_PYTHON && language != XXDECOMPILER_RUBY && language != XXDECOMPILER_LUA) {
        int ident = n > 1u;
        for (i = 0; i + 1u < n; ++i)
            if (!xdm_is_ident_char((unsigned char)text[i])) {
                ident = 0;
                break;
            }
        if (ident && language != XXDECOMPILER_VISUAL_BASIC && language != XXDECOMPILER_PASCAL && language != XXDECOMPILER_NSIS)
            return XXDECOMPILER_IL_NODE_LABEL;
    }
    return XXDECOMPILER_IL_NODE_STATEMENT;
}

static size_t xdm_indent_width(const char *line, size_t size)
{
    size_t i = 0, width = 0;
    while (i < size) {
        if (line[i] == ' ')
            width += 1u;
        else if (line[i] == '\t')
            width += 4u;
        else
            break;
        ++i;
    }
    return width;
}

static bool xdm_il_add_lines(xxdecompiler_il_function *fn, const char *source, size_t size, xxdecompiler_language language, bool fallback)
{
    size_t count = 0, pos = 0, index = 0;
    xxdecompiler_il_node *nodes;
    if (!source || !size) {
        fn->nodes = NULL;
        fn->node_count = 0;
        return true;
    }
    while (pos < size) {
        const char *nl = (const char *)memchr(source + pos, '\n', size - pos);
        size_t length = nl ? (size_t)(nl - (source + pos)) : size - pos;
        ++count;
        if (!nl)
            break;
        pos += length + 1u;
    }
    if (!count)
        return true;
    nodes = (xxdecompiler_il_node *)calloc(count, sizeof(*nodes));
    if (!nodes)
        return false;
    pos = 0;
    while (pos < size && index < count) {
        const char *nl = (const char *)memchr(source + pos, '\n', size - pos);
        size_t length = nl ? (size_t)(nl - (source + pos)) : size - pos;
        size_t copy = length;
        char *text;
        if (copy && source[pos + copy - 1u] == '\r')
            --copy;
        text = (char *)malloc(copy + 1u);
        if (!text) {
            size_t j;
            for (j = 0; j < index; ++j)
                free((void *)nodes[j].text);
            free(nodes);
            return false;
        }
        memcpy(text, source + pos, copy);
        text[copy] = 0;
        nodes[index].text = text;
        nodes[index].text_size = copy;
        nodes[index].indent = (uint32_t)xdm_indent_width(text, copy);
        nodes[index].kind = xdm_classify(language, text, copy, nodes[index].indent);
        if (fallback)
            nodes[index].flags |= XXDECOMPILER_IL_NODE_FLAG_FALLBACK;
        if (!nl)
            nodes[index].flags |= XXDECOMPILER_IL_NODE_FLAG_NO_NEWLINE;
        ++index;
        if (!nl)
            break;
        pos += length + 1u;
    }
    fn->nodes = nodes;
    fn->node_count = index;
    return true;
}

/* ---- Stage 1: raw input -> IL ---- */

#if XXDECOMPILER_ENABLE_PYTHON
static xxdecompiler_status xdm_python_to_il(const xdm_mode_entry *entry, xxdecompiler_mode mode, const uint8_t *data, size_t size,
                                            const xxdecompiler_options *options, xxdecompiler_il **il_out, xxdecompiler_result *result)
{
    xxdecompiler_open_options open_options;
    xxdecompiler_unit_options unit_options;
    xxdecompiler_unit_info info;
    xxdecompiler_unit_result unit_result;
    xxdecompiler_program *program;
    xxdecompiler_status status;
    xxdecompiler_il *il;
    xxdecompiler_il_function *fn;

    if (options && options->syntax != XXDECOMPILER_SYNTAX_DEFAULT)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "Python modes support DEFAULT syntax only");
    if (size < 4u || data[2] != '\r' || data[3] != '\n')
        return xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, 0, "mode %s requires a .pyc input", entry->name);
    if (options && options->max_output_bytes > 256u * 1024u * 1024u)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
    if (options && options->max_instructions > 64u * 1024u * 1024u)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
    memset(&open_options, 0, sizeof(open_options));
    open_options.struct_size = sizeof(open_options);
    open_options.version = XXDECOMPILER_UNIT_VERSION;
    open_options.python_unit_input = true;
    program = xxdecompiler_open_memory(data, size, &open_options, &status);
    if (!program)
        return xdc_fail(result, status, 0, "cannot open Python input: %s", xxdecompiler_status_string(status));
    memset(&info, 0, sizeof(info));
    status = xxdecompiler_get_unit(program, 0, &info);
    if (status != XXDECOMPILER_OK) {
        xxdecompiler_close(program);
        return xdc_fail(result, status, 0, "cannot read Python unit metadata");
    }
    if (info.release != entry->decode_mode) {
        unsigned input_major = XXBYTE_PYTHON_MODE_MAJOR(info.release), input_minor = XXBYTE_PYTHON_MODE_MINOR(info.release);
        unsigned mode_major = XXBYTE_PYTHON_MODE_MAJOR(entry->decode_mode), mode_minor = XXBYTE_PYTHON_MODE_MINOR(entry->decode_mode);
        xxdecompiler_close(program);
        return xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, 0, "mode %s requires CPython %u.%u, input is CPython %u.%u", entry->name, mode_major, mode_minor,
                        input_major, input_minor);
    }
    memset(&unit_options, 0, sizeof(unit_options));
    unit_options.struct_size = sizeof(unit_options);
    unit_options.version = XXDECOMPILER_UNIT_VERSION;
    unit_options.syntax = XXDECOMPILER_UNIT_SOURCE;
    unit_options.max_output_bytes = options ? options->max_output_bytes : 0;
    unit_options.max_instructions = options ? options->max_instructions : 0;
    memset(&unit_result, 0, sizeof(unit_result));
    status = xxdecompiler_decompile_unit(program, 0, &unit_options, &unit_result);
    if (status != XXDECOMPILER_OK || !unit_result.source) {
        char diagnostic[256];
        snprintf(diagnostic, sizeof(diagnostic), "%s", unit_result.diagnostic[0] ? unit_result.diagnostic : xxdecompiler_status_string(status));
        xxdecompiler_unit_result_free(&unit_result);
        xxdecompiler_close(program);
        return xdc_fail(result, status != XXDECOMPILER_OK ? status : XXDECOMPILER_INVALID_IMAGE, 0, "%s", diagnostic);
    }
    il = xdm_il_create(entry, mode, unit_result.complete);
    if (!il) {
        xxdecompiler_unit_result_free(&unit_result);
        xxdecompiler_close(program);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    fn = xdm_il_add_function(il, info.qualified_name ? info.qualified_name : "<module>", NULL, NULL, entry->family, entry->language, entry->decode_mode);
    if (!fn || !xdm_il_add_lines(fn, unit_result.source, unit_result.source_size, entry->language, !unit_result.complete)) {
        xxdecompiler_il_free(il);
        xxdecompiler_unit_result_free(&unit_result);
        xxdecompiler_close(program);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    fn->status = XXDECOMPILER_OK;
    fn->complete = unit_result.complete;
    xxdecompiler_unit_result_free(&unit_result);
    xxdecompiler_close(program);
    *il_out = il;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}
#endif

static bool xdm_container_magic_ok(xxdecompiler_mode_input input, const uint8_t *data, size_t size)
{
    switch (input) {
        case XXDECOMPILER_MODE_INPUT_CLASS: return size >= 4u && !memcmp(data, "\xca\xfe\xba\xbe", 4u);
        case XXDECOMPILER_MODE_INPUT_DEX_OR_APK:
            return size >= 4u && (!memcmp(data, "dex\n", 4u) || !memcmp(data, "PK\x03\x04", 4u));
        case XXDECOMPILER_MODE_INPUT_MANAGED_PE: return size >= 2u && data[0] == 'M' && data[1] == 'Z';
        default: return false;
    }
}

static xxdecompiler_status xdm_container_to_il(const xdm_mode_entry *entry, xxdecompiler_mode mode, const uint8_t *data, size_t size,
                                               const xxdecompiler_options *options, xxdecompiler_il **il_out, xxdecompiler_result *result)
{
    xxdecompiler_status status, first_status = XXDECOMPILER_OK;
    char first_diagnostic[256] = "";
    xxdecompiler_program *program;
    xxdecompiler_il *il;
    size_t count, i, attempted = 0, succeeded = 0;

    if (options && options->syntax > XXDECOMPILER_SYNTAX_ILSPY)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown output syntax");
    if (entry->family != XXDECOMPILER_FAMILY_DOTNET && options && options->syntax != XXDECOMPILER_SYNTAX_DEFAULT)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "this output syntax requires native or .NET code");
    if (!xdm_container_magic_ok(entry->input, data, size))
        return xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, 0, "mode %s does not accept this input format", entry->name);
    program = xxdecompiler_open_memory(data, size, NULL, &status);
    if (!program)
        return xdc_fail(result, status, 0, "cannot open %s input: %s", entry->name, xxdecompiler_status_string(status));
    il = xdm_il_create(entry, mode, true);
    if (!il) {
        xxdecompiler_close(program);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    count = xxdecompiler_method_count(program);
    if (count && entry->family == XXDECOMPILER_FAMILY_DOTNET) {
        il->repeated_property = (bool *)calloc(count, sizeof(*il->repeated_property));
        if (!il->repeated_property) {
            xxdecompiler_il_free(il);
            xxdecompiler_close(program);
            return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
        }
    }
    for (i = 0; i < count; ++i) {
        const xxdecompiler_method *method = xxdecompiler_method_at(program, i);
        xxdecompiler_result method_result;
        xxdecompiler_il_function *fn;
        xxdecompiler_status method_status;
        if (!method || !method->code || !method->code_size)
            continue;
        ++attempted;
        memset(&method_result, 0, sizeof(method_result));
        method_status = xxdecompiler_decompile(program, i, options, &method_result);
        fn = xdm_il_add_function(il, method->name ? method->name : (method->selector ? method->selector : ""), method->selector, method->owner, entry->family,
                                 entry->language, method->mode ? method->mode : entry->decode_mode);
        if (!fn) {
            xxdecompiler_result_free(&method_result);
            xxdecompiler_il_free(il);
            xxdecompiler_close(program);
            return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
        }
        if (method_status == XXDECOMPILER_OK && method_result.source) {
            if (il->repeated_property) il->repeated_property[il->function_count - 1] = xdc_input_repeated_property(program, i, options);
            fn->status = XXDECOMPILER_OK;
            fn->complete = true;
            if (!xdm_il_add_lines(fn, method_result.source, method_result.source_size, entry->language, false)) {
                xxdecompiler_result_free(&method_result);
                xxdecompiler_il_free(il);
                xxdecompiler_close(program);
                return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
            }
            ++succeeded;
        } else {
            fn->status = method_status == XXDECOMPILER_OK ? XXDECOMPILER_INVALID_IMAGE : method_status;
            snprintf(fn->diagnostic, sizeof(fn->diagnostic), "%s", method_result.diagnostic[0] ? method_result.diagnostic : xxdecompiler_status_string(fn->status));
            if (first_status == XXDECOMPILER_OK) {
                first_status = fn->status;
                snprintf(first_diagnostic, sizeof(first_diagnostic), "%s", fn->diagnostic);
            }
            il->complete = false;
        }
        xxdecompiler_result_free(&method_result);
    }
    xxdecompiler_close(program);
    if (attempted && !succeeded) {
        xxdecompiler_il_free(il);
        return xdc_fail(result, first_status != XXDECOMPILER_OK ? first_status : XXDECOMPILER_UNSUPPORTED, 0, "%s",
                        first_diagnostic[0] ? first_diagnostic : "no method could be decompiled");
    }
    *il_out = il;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}

/* A native fallback is still renderable. Keep it separate from incomplete
 * managed or Python output, which does not represent assembly. */
static void xdm_single_result(xxdecompiler_il *il, xxdecompiler_il_function *fn, const xxdecompiler_result *source, xxdecompiler_result *result)
{
    fn->status = XXDECOMPILER_OK;
    fn->complete = il->complete = !source->source_is_assembly;
    il->source_is_assembly = result->source_is_assembly = source->source_is_assembly;
    if (source->source_is_assembly) {
        snprintf(fn->diagnostic, sizeof(fn->diagnostic), "%s", source->diagnostic);
        snprintf(result->diagnostic, sizeof(result->diagnostic), "%s", source->diagnostic);
    }
}

static xxdecompiler_status xdm_raw_to_il(const xdm_mode_entry *entry, xxdecompiler_mode mode, const uint8_t *data, size_t size,
                                         const xxdecompiler_options *options, xxdecompiler_il **il_out, xxdecompiler_result *result)
{
    xxdecompiler_method method;
    xxdecompiler_result method_result;
    xxdecompiler_status status;
    xxdecompiler_il *il;
    xxdecompiler_il_function *fn;
#if XXDECOMPILER_ENABLE_SCRIPTS && XXBYTE_USE_IFPS
    static const xxbyte_ifps_type ifps_type = {.base_type = XXBYTE_IFPS_BT_S32};
    static const xxbyte_ifps_context ifps_context = {.types = &ifps_type, .type_count = 1};
#endif

    if (options && options->syntax > XXDECOMPILER_SYNTAX_ILSPY)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown output syntax");
    if (entry->family != XXDECOMPILER_FAMILY_X86 && entry->family != XXDECOMPILER_FAMILY_ARM && entry->family != XXDECOMPILER_FAMILY_DOTNET && options &&
        options->syntax != XXDECOMPILER_SYNTAX_DEFAULT)
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "this output syntax requires native code");
    memset(&method, 0, sizeof(method));
    method.family = entry->family;
    method.language = entry->language;
    method.mode = entry->decode_mode;
    method.name = "decompiled";
    method.owner = "Decompiled";
    /* NSIS functions have no return value; the other raw backends use a
     * 32-bit integer result by default. */
    method.return_type.kind = entry->family == XXDECOMPILER_FAMILY_NSIS ? XXDECOMPILER_TYPE_VOID : XXDECOMPILER_TYPE_I4;
    method.code = data;
    method.code_size = size;
    method.flags = XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_INIT_LOCALS;
    method.max_stack = 1024;
#if XXDECOMPILER_ENABLE_SCRIPTS && XXBYTE_USE_IFPS
    if (entry->family == XXDECOMPILER_FAMILY_IFPS)
        method.decode_context = &ifps_context;
#endif
    memset(&method_result, 0, sizeof(method_result));
    status = xxdecompiler_decompile_method(&method, options, &method_result);
    if (status != XXDECOMPILER_OK || !method_result.source) {
        char diagnostic[256];
        uint32_t offset = method_result.byte_offset;
        snprintf(diagnostic, sizeof(diagnostic), "%s", method_result.diagnostic[0] ? method_result.diagnostic : xxdecompiler_status_string(status));
        xxdecompiler_result_free(&method_result);
        return xdc_fail(result, status != XXDECOMPILER_OK ? status : XXDECOMPILER_INVALID_IMAGE, offset, "%s", diagnostic);
    }
    il = xdm_il_create(entry, mode, true);
    if (!il) {
        xxdecompiler_result_free(&method_result);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    fn = xdm_il_add_function(il, method.name, NULL, method.owner, entry->family, entry->language, entry->decode_mode);
    if (!fn || !xdm_il_add_lines(fn, method_result.source, method_result.source_size, entry->language, method_result.source_is_assembly)) {
        xxdecompiler_il_free(il);
        xxdecompiler_result_free(&method_result);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    xdm_single_result(il, fn, &method_result, result);
    xxdecompiler_result_free(&method_result);
    *il_out = il;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}

/* One function of an MSVC or TCC C mode, at address 0 and without the image around it:
 * what needs other functions or data of the program is refused. */
static xxdecompiler_status xdm_native_to_il(const xdm_mode_entry *entry, xxdecompiler_mode mode, const uint8_t *data, size_t size, const xxdecompiler_options *options,
                                            xxdecompiler_il **il_out, xxdecompiler_result *result)
{
    static const xxdecompiler_source_abi abis[] = {XXDECOMPILER_SOURCE_ABI_X86_MSVC, XXDECOMPILER_SOURCE_ABI_X86_STDCALL, XXDECOMPILER_SOURCE_ABI_X86_FASTCALL,
                                                   XXDECOMPILER_SOURCE_ABI_X86_VECTORCALL, XXDECOMPILER_SOURCE_ABI_X86_BORLAND, XXDECOMPILER_SOURCE_ABI_X86_WATCOM};
    xxdecompiler_msvc_profile profile;
    xxdecompiler_source_function function;
    xxdecompiler_options own = {0};
    xxdecompiler_result source;
    xxdecompiler_status status;
    xxdecompiler_il *il;
    xxdecompiler_il_function *fn;
    if (!xxdecompiler_mode_c_profile(mode, &profile)) return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown native C mode");
    memset(&function, 0, sizeof(function));
    memset(&source, 0, sizeof(source));
    if (options) own = *options;
    if (own.syntax == XXDECOMPILER_SYNTAX_DEFAULT) own.syntax = XXDECOMPILER_SYNTAX_PSEUDO_C;
    function.family = profile.family;
    function.mode = profile.decode_mode;
    function.name = "decompiled";
    function.code = data;
    function.code_size = size;
    function.dialect = XXDECOMPILER_SOURCE_DISPLAY;
    function.infer_signature = true;
    function.infer_unknown_callees = true;
    function.c_object_model = true;
    function.msvc_c = true;
    function.msvc_syntax = profile.toolset != 0 && !profile.cplusplus;
    if (profile.family == XXDECOMPILER_FAMILY_X86) {
        function.abi = (profile.decode_mode == XXDECOMPILER_X86_16 || profile.decode_mode == XXDECOMPILER_X86_32) ? abis[profile.convention]
                       : profile.system == XXDECOMPILER_SYSTEM_LINUX || profile.system == XXDECOMPILER_SYSTEM_MACOS ? XXDECOMPILER_SOURCE_ABI_X64_SYSV
                                                                          : XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
        if (function.abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV) function.redzone_bytes = 128;
    }
    if (profile.family == XXDECOMPILER_FAMILY_M68K) function.abi = XXDECOMPILER_SOURCE_ABI_M68K_CC68K;
    if (profile.family == XXDECOMPILER_FAMILY_Z80) {
        /* Both use the same 64 KiB window. CP/M loads a .COM at 0100h. */
        const bool cpm = profile.decode_mode == XXDECOMPILER_Z80_I8080;
        function.abi = cpm ? XXDECOMPILER_SOURCE_ABI_I8080_AZTEC : XXDECOMPILER_SOURCE_ABI_Z80_SDCC;
        function.address = 0x21000000 + (cpm ? 0x100 : 0);
    }
    if (profile.family == XXDECOMPILER_FAMILY_MOS65XX) function.abi = XXDECOMPILER_SOURCE_ABI_MOS6502_CC65, function.address = 0x21000000; /* The 64 KB, as the 6502 source addresses them. */
    if (profile.family == XXDECOMPILER_FAMILY_MCS51) function.abi = XXDECOMPILER_SOURCE_ABI_MCS51_SDCC, function.address = 0x21000000; /* The program, as the 8051 source addresses it. */
    if (profile.family == XXDECOMPILER_FAMILY_AVR) function.abi = XXDECOMPILER_SOURCE_ABI_AVR_GCC, function.address = 0x21010000; /* Program memory, as the AVR source addresses it. */
    function.image_code = data;
    function.image_address = function.address;
    function.image_size = size;
    status = xxdecompiler_decompile_source_function(&function, &own, &source);
    if (status != XXDECOMPILER_OK || !source.source) {
        char diagnostic[256];
        uint32_t offset = source.byte_offset;
        snprintf(diagnostic, sizeof(diagnostic), "%s", source.diagnostic[0] ? source.diagnostic : xxdecompiler_status_string(status));
        xxdecompiler_result_free(&source);
        return xdc_fail(result, status != XXDECOMPILER_OK ? status : XXDECOMPILER_INVALID_IMAGE, offset, "%s", diagnostic);
    }
    il = xdm_il_create(entry, mode, true);
    fn = il ? xdm_il_add_function(il, function.name, NULL, "Decompiled", entry->family, entry->language, entry->decode_mode) : NULL;
    if (!fn || !xdm_il_add_lines(fn, source.source, source.source_size, entry->language, source.source_is_assembly)) {
        xxdecompiler_il_free(il);
        xxdecompiler_result_free(&source);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    xdm_single_result(il, fn, &source, result);
    xxdecompiler_result_free(&source);
    *il_out = il;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}
xxdecompiler_status xxdecompiler_decompile_to_il(const uint8_t *data, size_t size, xxdecompiler_mode mode, const xxdecompiler_options *options,
                                                 xxdecompiler_il **il_out, xxdecompiler_result *result)
{
    const xdm_mode_entry *entry;
    xxdecompiler_status status;
    if (il_out)
        *il_out = NULL;
    if (!result)
        return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!il_out || !data || !size)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid decompiler input");
    entry = xdm_entry(mode);
    if (!entry)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown decompiler mode");
    if (!xxdecompiler_mode_enabled(mode))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "decompiler mode is disabled in this build");
    if (options && options->syntax > XXDECOMPILER_SYNTAX_ILSPY)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown output syntax");

    switch (entry->input) {
#if XXDECOMPILER_ENABLE_PYTHON
        case XXDECOMPILER_MODE_INPUT_PYC:
            status = xdm_python_to_il(entry, mode, data, size, options, il_out, result);
            break;
#endif
        case XXDECOMPILER_MODE_INPUT_CLASS:
        case XXDECOMPILER_MODE_INPUT_DEX_OR_APK:
        case XXDECOMPILER_MODE_INPUT_MANAGED_PE:
            status = xdm_container_to_il(entry, mode, data, size, options, il_out, result);
            break;
        case XXDECOMPILER_MODE_INPUT_RAW_FUNCTION:
            status = xdm_raw_to_il(entry, mode, data, size, options, il_out, result);
            break;
        case XXDECOMPILER_MODE_INPUT_NATIVE:
            status = xdm_native_to_il(entry, mode, data, size, options, il_out, result);
            break;
        default:
            status = xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "unsupported mode input kind");
            break;
    }
    if (status != XXDECOMPILER_OK)
        *il_out = NULL;
    return status;
}

/* ---- Stage 2: IL -> source ---- */

xxdecompiler_status xxdecompiler_il_to_source(const xxdecompiler_il *il, xxdecompiler_mode mode, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    xdc_buffer buffer;
    size_t i, j, limit;
    if (!result)
        return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!il)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "invalid intermediate language");
    if (mode != il->mode)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "mode does not match the intermediate language");
    if (!xxdecompiler_mode_enabled(mode))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "decompiler mode is disabled in this build");
    if (options && options->syntax > XXDECOMPILER_SYNTAX_ILSPY)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "unknown output syntax");
    if (options && options->max_output_bytes > 256u * 1024u * 1024u)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
    limit = options && options->max_output_bytes ? options->max_output_bytes : 16u * 1024u * 1024u;
    xdc_buffer_init(&buffer, limit);
    for (i = 0; i < il->function_count && buffer.status == XXDECOMPILER_OK; ++i) {
        const xxdecompiler_il_function *fn = il->functions + i;
        if (fn->status != XXDECOMPILER_OK || (il->repeated_property && il->repeated_property[i]))
            continue;
        for (j = 0; j < fn->node_count; ++j) {
            const xxdecompiler_il_node *node = fn->nodes + j;
            xdc_append_n(&buffer, node->text, node->text_size);
            if (buffer.status != XXDECOMPILER_OK)
                break;
            if (!(node->flags & XXDECOMPILER_IL_NODE_FLAG_NO_NEWLINE))
                xdc_append_n(&buffer, "\n", 1u);
            if (buffer.status != XXDECOMPILER_OK)
                break;
        }
    }
    if (buffer.status != XXDECOMPILER_OK) {
        xxdecompiler_status status = buffer.status;
        xdc_buffer_free(&buffer);
        return xdc_fail(result, status, 0, status == XXDECOMPILER_LIMIT_REACHED ? "source output limit exceeded" : "out of memory");
    }
    if (!buffer.data) {
        /* Empty IL still returns an owned empty NUL-terminated string. */
        buffer.data = (char *)calloc(1, 1u);
        if (!buffer.data)
            return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "out of memory");
    }
    if (il->source_is_assembly && il->function_count == 1) {
        result->source_is_assembly = true;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "%s", il->functions[0].diagnostic);
    }
    result->source = buffer.data;
    result->source_size = buffer.size;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}
