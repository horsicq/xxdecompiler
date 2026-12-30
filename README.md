# xxdecompiler

A C11 library and `xxdecompile` CLI for converting supported bytecode to source
and native instructions to pseudo-C. It produces functions and methods
without executing the input. Released under the [MIT license](LICENSE).

## Check compiler warnings

From this directory, check both the default and Release builds. GCC can
report different warnings depending on the optimization level.

```sh
cmake -S . -B build/strict-default -G Ninja -DXXDECOMPILER_WARNINGS_AS_ERRORS=ON
cmake --build build/strict-default --target xxdecompiler

cmake -S . -B build/strict -G Ninja -DCMAKE_BUILD_TYPE=Release -DXXDECOMPILER_WARNINGS_AS_ERRORS=ON
cmake --build build/strict
ctest --test-dir build/strict --output-on-failure
```

The option applies to the library target only. GCC and Clang accept omitted
trailing fields in static tables, which C initializes to zero.

## Use in your program

Build with CMake 3.20 or newer and a C11 compiler. In a source checkout, keep
`xxdecompiler`, `xxfclib` and `xxbyte` in the same parent directory. Native
backends also need the adjacent `cdisasm` directory. You can override these
paths with `XXDECOMPILER_XXFCLIB_SOURCE_DIR`, `XXDECOMPILER_XXBYTE_SOURCE_DIR`
and `XXDECOMPILER_CDISASM_SOURCE_DIR`.

With your application beside those directories, put the [example](examples/decompile.c)
in `main.c` and use this CMakeLists.txt.

```cmake
cmake_minimum_required(VERSION 3.20)
project(example LANGUAGES C)
add_subdirectory(../xxdecompiler dec)
add_executable(example main.c)
target_link_libraries(example PRIVATE xxdecompiler::xxdecompiler)
```

For an installed package, replace the `add_subdirectory` line with
`find_package(xxdecompiler CONFIG REQUIRED)`. Set `CMAKE_PREFIX_PATH` to
the installation prefix containing the library and dependencies. The target
is static even when `BUILD_SHARED_LIBS` is on.

| CMake option | Standalone | As a subdirectory | Enables |
| --- | --- | --- | --- |
| `XXDECOMPILER_ENABLE_DEX` | On | On | DEX and APK to Java |
| `XXDECOMPILER_ENABLE_DOTNET` | On | On | CIL to C# |
| `XXDECOMPILER_ENABLE_JAVA` | On | Off | JVM class files |
| `XXDECOMPILER_ENABLE_PYTHON` | On | Off | CPython |
| `XXDECOMPILER_ENABLE_SCRIPTS` | On | Off | VB, Lua, LuaJIT, NSIS, PascalScript, Ruby, AVM2 |
| `XXDECOMPILER_ENABLE_MACHINES` | On | Off | WASM, eBPF, EVM, EBC |
| `XXDECOMPILER_ENABLE_X86` | On | Off | x86, 68000, Z80, 8080, AVR, 6502, 8051 |
| `XXDECOMPILER_ENABLE_ARM` | On | Off | ARM, RISC-V, MIPS, PowerPC, SPARC |
| `XXDECOMPILER_BUILD_CLI` | On | Off | xxdecompile |
| `XXDECOMPILER_BUILD_TESTS` | On if tests are present | Off | CTest regressions |
| `XXDECOMPILER_INSTALL` | On | Off | Static library, headers and CMake package |

Enable both native backends together. Set options before `add_subdirectory`,
or pass them to CMake as `-DNAME=ON`. At least one backend must be enabled.

The following program uses DEX, enabled in both configurations. CTest builds
the same example as `xxdecompiler_example` and checks the returned source.

```c
/* SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>

int main(void)
{
    /* DEX static int seven() with const/4 v0,7 and return v0. */
    static const uint8_t bytes[] = {0x12, 0x70, 0x0f, 0x00};
    xxdecompiler_method method = {0};
    xxdecompiler_result result = {0};
    method.family = XXDECOMPILER_FAMILY_DEX;
    method.name = "seven";
    method.flags = XXDECOMPILER_METHOD_STATIC;
    method.return_type.kind = XXDECOMPILER_TYPE_I4;
    method.registers_size = 1;
    method.code = bytes;
    method.code_size = sizeof(bytes);

    xxdecompiler_status status = xxdecompiler_decompile_method(&method, NULL, &result);
    if (status == XXDECOMPILER_OK)
        fputs(result.source, stdout);
    else
        fprintf(stderr, "%s\n", result.diagnostic);
    xxdecompiler_result_free(&result);
    return status == XXDECOMPILER_OK ? 0 : 1;
}
```

- Keep the method, bytes, optional metadata and options alive until the call
  returns. Use a fresh zero-initialized result and call
  `xxdecompiler_result_free` after success or failure, before reuse.
- For file input, `xxdecompiler_open_file` returns a program. Methods and
  metadata borrowed from it expire at `xxdecompiler_close`. Results own
  their source independently. Free unit results with `xxdecompiler_unit_result_free`.
- Concurrent readers can share an immutable program. Give each call its
  own result and wait for every reader before closing the program. For
  native source recovery, use a 64 MiB worker stack as CXDecompiler does.
  Actual stack use varies by input, target and compiler.
- For native C and C++ recovery, choose a mode matching the input architecture,
  compiler, calling convention and optimization. Enumerate with
  `xxdecompiler_mode_count`, `xxdecompiler_mode_at` and
  `xxdecompiler_mode_describe`, then check `xxdecompiler_mode_enabled`.
  Pass the same mode to `xxdecompiler_decompile_to_il` and
  `xxdecompiler_il_to_source`. Free the IL with `xxdecompiler_il_free`.
  Use `xxdecompiler_decompile_source_function` for explicit function and
  image metadata. The [public headers](include/xxdecompiler/) describe
  each entry point.

## Supported inputs

The integer WebAssembly backend handles single-result blocks, loops,
conditionals, branches, bit counts, sign extension and wasm32 memory access.
When a function uses linear memory, the generated C signature appends
`uint8_t *memory, size_t memory_size` in bytes. Integer globals add
`uint64_t *globals, size_t global_count` after any memory parameters.
Supply i32 globals as zero-extended 32-bit words. Both arrays belong to
the caller. Out-of-bounds accesses trap via `abort()`. Direct calls use
the host function name and integer signature returned by the method
resolver for the function index. Missing call signatures produce a diagnostic.

CPython 3.14 recovery includes module deferred-annotation markers, retained
integer-fold operands, folded display member order, local-read line boundaries,
and distinct context-manager loop latches with an implicit edge or an explicit
`continue`. A single top-tested manager loop retains its condition entry.
These paths use the shared damaged-input and whole-code admission proofs.
Conditional class annotations and more complex layouts remain explicit fallbacks.

Python module units add copied memory input, versioned SOURCE/RAW/DIS results,
CPython 3.10-3.13 structured source, bounded exception and comprehension
recovery, explicit fallback modules and per-code-object outcomes.
The legacy method API remains compatible.
`xxdecompiler_decompile_python_code` selects one Python code object as source
or a marked fallback. Detached children can retain structured bodies inside an
opaque parent, with unknown creation-site facts stated in comments.

Python container and presentation APIs are declared in
[`xxdecompiler_python.h`](include/xxdecompiler/xxdecompiler_python.h).
They add copied bare marshal input, archive members as module units,
versioned literal/line presentation and bounded directory inventory.
The additional 3.0-3.9 and 3.14 adapters have explicit protocol boundaries and
a **not checked** verification status.

CPython 2.7 recovery covers:

- straight-line source, branches, short-circuits, loops and inline list comprehensions;
- exception, finally and manager protocols;
- functions, classes, closures, tuple parameters, generators and scoped comprehensions.

Unsupported bodies remain explicit fallbacks.

CPython 3.0 to 3.5 release inputs use variable-width instructions. Supported
shapes include assignments, arithmetic, loops, positional and keyword calls,
defaults, annotations and closures. Unsupported shapes such as protected
regions, star calls and older class prologues remain explicit fallbacks.

CPython 3.6 to 3.9 recovery covers compiler history outside protected code
(inaccessible jumps, 3.6 scalar constant folding, threaded tests, constant-test loops).

CPython 3.10-3.13 recovery covers:

- implicit exit copies, chain/while/raise-tail shapes and nested-loop returns;
- copied-tail table-order retries, negated decision operands, assertion chains, future-annotation text and loop/arm proofs;
- compound-while joins, loop-exit conditional values, negated last decision terms, terminal chained comparisons, copied expression tails and the 3.10-3.14 with/handler/try-else table-order models;
- protected-suite exits behind the exception-table range, with suites ending in a try or always returning, and finally suites around nested tries.

CPython 3.14 recovery adds proven ordinary top-tested loops and detached
compiler binding contexts, with uncredited placeholders that preserve
code-child positions in opaque scopes. It also covers annotation signatures,
ordinary decision and loop proofs, borrowed-load line plans and detached call
contexts.
