# Building xxdecompiler

Requires CMake 3.20+, a C11 compiler and sibling `xxbyte`, `xxfclib` and
`cdisasm` source trees.

Run from the `xxdecompiler` source directory:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Standalone builds enable all backends and the `xxdecompile` console tool.
Use `XXDECOMPILER_ENABLE_*` options to select backends.

```sh
ctest --test-dir build -C Release --output-on-failure
```

Optional round-trip tests use installed language runtimes or compilers.

See [README](../README.md) for the API and usage.


## Python units, containers and offline gates

Enable `XXDECOMPILER_ENABLE_PYTHON=ON`. The bytecode dependency profile already
provides ZIP and Deflate. xxdecompiler adds the existing read-only xxfclib
CArchive, PYZ, zlib wrapper and Adler-32 implementation sources to its own
source list. Full xxfclib builds already contain that reader closure. No
network downloads or Python packages are required.

For interpreter gates, pass a quoted semicolon-separated list through
`XXDECOMPILER_PYTHON_INTERPRETERS`; use installed CPython 3.10, 3.11, 3.12 and
3.13. Each interpreter runs in isolation with `-I -B`. The standalone library
build adds `xxdecompiler_python_archive_driver` and one synthetic-archive gate
per interpreter. CXDecompiler adds one batch/presentation gate per interpreter.
All fixtures are compiled only and emitted Python is never executed.

```text
cmake -S LIBRARY -B BUILD -DXXDECOMPILER_ENABLE_PYTHON=ON "-DXXDECOMPILER_PYTHON_INTERPRETERS=PY310;PY311;PY312;PY313"
cmake --build BUILD --parallel 4
ctest --test-dir BUILD --output-on-failure
```

Configure a separate CXDecompiler private tree with
`XXDECOMPILER_BUILD_PRIVATE_TESTS=ON` and the same interpreter list. On MSVC
build only target `xxdecompiler_python_upstream_driver` there, then run
`ctest --test-dir PRIVATE_BUILD -R python_upstream --output-on-failure`.
Unrelated private native tests have a pre-existing compiler-specific limitation.

For a campaign that forbids executing test inputs or derived output, run
`ctest --test-dir BUILD --output-on-failure -E _roundtrip`. The inherited
roundtrip gates execute generated Python/C/Java/VB/C# and must be reported as
not run under that policy, not green. Their tests are unchanged. The separate
`xxdecompiler_python_legacy_compile_only_*` gates cover raw syntax and input
refusals on the four interpreters without execution or a semantic-equivalence
claim. General builds outside that policy may run the full behavior suite.

Run the explicit full sweeps, mutation/fuzz deadline and Windows peak-memory
measurements as documented in [python.md](python.md). Use at most four build
jobs and four sweep workers in a parallel campaign lane. Keep a frozen base
console and baseline sweep, then compare the final sweep with that baseline;
never refresh the pinned private corpus baseline to hide a loss.

MinGW syntax checks use `gcc -std=c11 -Wall -Wextra -fsyntax-only` with include
paths for xxdecompiler `include` and `src`, xxbyte `include`, and xxfclib
`include`. Native-enabled files also need cdisasm `include`. A full MinGW
console build and its CTests provide a stronger optional portability check.
