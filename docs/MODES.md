# Modes and the universal two-stage pipeline

`xxdecompiler_mode` pins one input dialect and one target source language.
The public API lives in
[`xxdecompiler_mode.h`](../include/xxdecompiler/xxdecompiler_mode.h) and is
also included by `xxdecompiler.h`.

```c
/* raw bytes + mode + options -> common intermediate language */
xxdecompiler_status xxdecompiler_decompile_to_il(
    const uint8_t *data, size_t size, xxdecompiler_mode mode,
    const xxdecompiler_options *options, xxdecompiler_il **il,
    xxdecompiler_result *result);

/* IL + mode + options -> source text */
xxdecompiler_status xxdecompiler_il_to_source(
    const xxdecompiler_il *il, xxdecompiler_mode mode,
    const xxdecompiler_options *options, xxdecompiler_result *result);
```

`xxdecompiler_il` is owned by the caller and released with
`xxdecompiler_il_free`.  It exposes a list of decompiled functions
(`xxdecompiler_il_function`); each function holds a list of classified IL
nodes (`xxdecompiler_il_node`: blank, comment, directive, label, statement,
block open, block close).  Rendering the IL with the same mode recreates the
backend source text; `complete` reports explicit Python fallback output and
`status` records per-method failures from container inputs.

## Mode catalog

Use `xxdecompiler_mode_count()`, `xxdecompiler_mode_at()`,
`xxdecompiler_mode_name()`, `xxdecompiler_mode_from_name()` and
`xxdecompiler_mode_describe()` to enumerate and inspect modes.  Names are
lower-case and matched case-insensitively (for example `"python_314"`).
`xxdecompiler_mode_enabled()` tells whether the backend is compiled in.

| Group | Modes |
|---|---|
| CPython `.pyc` | `PYTHON_27`, `PYTHON_36` ... `PYTHON_314` |
| Containers | `JAVA` (`.class`), `DOTNET` (managed PE), `DEX` (`.dex`/APK) |
| Scripts | `VB5`, `VB6`, `LUA_50` ... `LUA_55`, `LUAJIT_20`, `LUAJIT_21`, `LUAJIT_21_NOBITOP`, `NSIS`, `IFPS_32`, `IFPS_64`, `YARV_26` ... `YARV_40`, `AVM2` |
| Machines | `WASM_10`, `WASM_20`, `WASM_30`, `EBPF`, `SBPF_V0` ... `SBPF_V4`, `EVM_FRONTIER` ... `EVM_AMSTERDAM`, `EBC` |
| Native | `X86_16`, `X86_32`, `X86_64`, `ARM_THUMB`, `ARM_32`, `ARM_64` |

### MSVC C modes

92 modes state how a native function was compiled:
`XXDECOMPILER_MODE_<ARCH>_MSVC_C_<OPT>_<CC>[_<EXTRA>]_<VERSION>`, for example
`XXDECOMPILER_MODE_X86_MSVC_C_O2_GZ_1444` = x86, C, `/O2 /Gz`, MSVC 14.44.

| Part | Values |
|---|---|
| `ARCH` | `X86`, `X64`, `ARM32`, `ARM64` |
| `OPT` | `OD`, `O1`, `O2` |
| `CC` | `GD` cdecl, `GZ` stdcall, `GR` fastcall, `GV` vectorcall |
| `EXTRA` | `OB0`, `GSOFF` (`/GS-`), `GL`, `CF` (`/guard:cf`), `FPFAST`, `AVX2`, `OYOFF` (`/Oy-`), `IA32`, `RTC1` |
| `VERSION` | `1444`, `1429`, `1416` |

`include/xxdecompiler/xxdecompiler_mode_msvc.def` lists every row, and
`xxdecompiler_mode_msvc_profile()` returns a mode's parts. The mode is an
expectation, not evidence. A mode that does not fit the code may make the
decompiler refuse a function; it is not a reason to print C the code
contradicts. Where the code shows its own convention, the code decides.

Tested state (`private_tests/msvc`, 171 functions per mode, each result
recompiled and run against the original):

- x86 and x64, 72 modes: 11008 of 12312 functions verified (89%), none wrong,
  the rest refused or given another signature. No mode is below 80%.
- `ARM32` and `ARM64`, 20 modes: **not tested**. No MSVC ARM compiler was
  available, so these modes only select the general ARM backend.
- On this corpus `X86_..._OB0`, `X64_..._OB0` and the three x64 `GV` modes give
  the same machine code as their base mode (`compare_modes.py`).

Refused by design: functions that take the address of their variable
arguments. Not supported yet: 256-bit vectors, `mul r64`, string instructions
with a variable count, two-level jump tables. Division by a variable prints
`a / b` without a note that zero traps.

### Tiny C modes

13 modes from `xxdecompiler_mode_tcc.def`: `<arch>_tcc_c[_<option>]_<version>`, x86 for TCC 0.9.24 to 0.9.27
(`0924`..`0927`) and x64 for 0.9.27. TCC has no optimizer: `-O`, `-g` and the rest leave a function's code as it
is, so only two options have modes of their own, `uchar` (`-funsigned-char`) and `bcheck` (`-b`, which 0.9.24 and
0.9.25 do not have). `xxdecompiler_mode_tcc_profile` tells what a mode states;
`xxdecompiler_mode_windows_profile` answers for the modes of every C compiler alike.

In the tests `private_tests/msvc/run_modes.py` (`--mode TCC`, compilers in `TCC_ROOT`, default `F:\dev\tinyc`)
a plain mode has no wrong result. With `-b` ten results differ from the original and are kept in the baseline:
eight because the bounds checker's own state changes from call to call (`--self` shows it), two
(x64 `m_setg`, `m_tobuf`) because TCC 0.9.27 leaves the checker's second argument to whatever RDX holds, and the
harness gives the two sides different upper halves of an `int` there; with equal registers they agree.

Not decompiled yet: x87 code that keeps a value across branches, 64-bit integers converted with `fild`, and, with
`-b` on x86, every call of the checker, which takes an argument in EAX. A function whose result is only known
through several branches may be written as `void`.

### GCC (MinGW), Borland C++ and Open Watcom C modes

112 modes from `xxdecompiler_mode_cc.def`, described by `xxdecompiler_mode_cc_profile`:

| Compiler | Name | Modes | Values |
|---|---|---|---|
| GCC 13.1 for Windows, x64 | `x64_gcc_c_<opt>[_<option>]_1310` | 21 | `o0 o1 o2 o3 os og oz` |
| GCC 13.1 for Windows, x86 | `x86_gcc_c_<opt>[_<option>]_1310` | 27 | the same; `rtd` (`-mrtd`), `regparm` (`-mregparm=3`) |
| Borland C++ 5.2, 5.3, x86 | `x86_borland_c_<opt>_<conv>[_<option>]_<0520,0530>` | 34 | `od o1 o2`; `pc ps pp pr` (`-pc` cdecl, `-ps` stdcall, `pp` = `-p` pascal, `-pr` register) |
| Open Watcom 2.0, x86 | `x86_watcom_c_<opt>_<conv>[_<option>]_0200` | 30 | `od os ot ox`; `3r` (registers), `3s` (stack), `ecc ecd ecf` (cdecl, stdcall, fastcall) |

MinGW is GCC for Windows with its own runtime library: the compiler, the options and the code are GCC's, so there
is one family, and `x64_mingw_c_o2_1310` is a second spelling of `x64_gcc_c_o2_1310`. These modes mean the Windows
calling conventions, not Linux.

Register conventions: Borland passes EAX, EDX, ECX; Watcom EAX, EDX, EBX, ECX and preserves every register it
passes nothing in; GCC `regparm` EAX, EDX, ECX. Watcom's `__fastcall` puts every argument on the stack once one
went there. The checks the compilers add (`-fstack-protector`, Watcom's stack check, ENDBR) are left out of the C.

Tests: `private_tests/msvc/run_modes.py --mode "GCC|BORLAND|WATCOM"`; results per function are in `baseline.json`.
Refused among others: variable arguments, structures returned through a hidden register, packed SSE, x87 values
kept across a loop. A mode never described here: GCC versions other than 13.1 usually work with the 13.1 modes, but
were not tested.

### Inline assembly for refused functions

`xxdecompiler_options.assembly_fallback` works with every x86-32 and x86-64 mode through
`xxdecompiler_decompile_source_function`: a function that is refused is written whole as a naked function with
inline assembly, and `result.source_is_assembly` is set. Off by default; other families are not affected.

## Input contracts

- **MSVC C modes** take one raw function placed at address 0. A function that
  needs the rest of its image (callees, constants, jump tables) needs the
  source API, `xxdecompiler_decompile_source_function()`, or CXDecompiler's
  `--msvc-mode`, which reads a PE image or a COFF object.

- **Python modes** require a complete `.pyc` module whose header release
  matches the mode.  A mismatching release returns `XXDECOMPILER_INVALID_IMAGE`.
  The module is decompiled through the unit pipeline (`SOURCE`); fallback
  modules succeed with `complete == false` and are marked in the IL nodes.
- **Java/DEX/.NET modes** accept the named container and decompile every method
  with a body.  Successful methods become IL functions; failed methods remain
  in the list with a non-OK `status` and diagnostic.  If every method fails the
  first failure status is returned and no IL is produced.
- **Raw modes** (scripts, machines, native) treat the input as one function
  body or machine-code block with default metadata: name `decompiled`, static,
  no parameters, 32-bit integer return (void for NSIS), IFPS default S32 type
  context for the 32/64-bit decode modes.
  Native modes honour `options->syntax` (`DEFAULT` CPU state, `C`, `GHIDRA`,
  `PSEUDO_C`, `RAW_PCODE`).  Inputs needing constant pools or symbol resolvers
  must use the method API with explicit metadata.

## Example

```c
xxdecompiler_il *il = NULL;
xxdecompiler_result r = {0};
if (xxdecompiler_decompile_to_il(pyc_bytes, pyc_size,
                                 XXDECOMPILER_MODE_PYTHON_314,
                                 NULL, &il, &r) == XXDECOMPILER_OK) {
    xxdecompiler_result source = {0};
    if (xxdecompiler_il_to_source(il, XXDECOMPILER_MODE_PYTHON_314,
                                  NULL, &source) == XXDECOMPILER_OK) {
        fwrite(source.source, 1, source.source_size, stdout);
        xxdecompiler_result_free(&source);
    }
    xxdecompiler_il_free(il);
}
```
