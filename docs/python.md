# Python modules and containers

xxdecompiler reads Python bytecode without running it. The library never starts
Python. Installed CPython interpreters are used by the tests to compile and
compare data. The legacy method API and its `raw` output remain compatible.

## Architecture

xxfclib supplies file and memory devices, ZIP/ZIP64, PyInstaller CArchive and
PYZ readers, and compression. xxbyte supplies release-specific decoding,
typed marshal objects, immutable code views, stack effects, positions and
structural validation. xxdecompiler owns semantic validation, normalization,
control-flow graphs, dataflow, recovery, source printing and unit results.

A Python unit is one module. The structured pipeline retains instruction
origins and operand flags, builds normal and exceptional graphs, tracks typed
stack values and effect order, joins definitions to their creation sites,
checks literal representability, and accounts for instructions. Accounting
checks coverage; it does not prove equivalence. The independent test comparator
provides that evidence for complete outputs on matching installed releases.

The backend combines explicit release adapters with bounded branch/loop,
exception/comprehension, suspension, match and type-scope recovery. Container
handling dispatches to the same unit API. Unsupported shapes retain a reason.

## Release coverage

| Release | Structured shapes | Verification and remaining boundaries |
|---|---|---|
| 3.6, 3.7 | Legacy expressions, calls, definitions, branches and bounded SETUP_LOOP/POP_BLOCK loops | Matching-interpreter compile-only release-syntax fixtures and syntax sweeps; protected blocks, closure cells and suspension remain refused. |
| 3.8, 3.9 | Legacy expressions, calls, definitions, branches, loops and the shared SETUP_FINALLY synchronous exception shapes | Matching-interpreter compile-only release-syntax fixtures and syntax sweeps; 3.8 exception matching uses COMPARE_OP plus a conditional branch. Finally subroutines, pending exits, unsupported alias cleanup, closure cells and suspension remain refused. |
| 3.10 | Expressions, definitions, regions, synchronous exceptions, child comprehensions, generators/delegation, await and supported match patterns | Matching-interpreter compile-only fixture and corpus verification. General cleanup, with and async iteration remain refused. Except-star syntax does not exist on this release. |
| 3.11 | The preceding shapes and bounded exception-group splitting, collection and reraising | Matching-interpreter verification. Unsupported cleanup and group compositions retain explicit fallbacks. |
| 3.12, 3.13 | The preceding shapes, inlined comprehensions and PEP 695 aliases/generic functions/classes | Matching-interpreter verification. Supported match/type and exception-group layouts are checked separately. Unproven optimizer histories, continuation copies and cleanup shapes remain explicit fallbacks. |
| 3.14 | Small integers, borrowed locals and local pairs, adapted calls, simple formatting and exact-spelling template strings | Not checked; class metadata, POP_ITER, LOAD_SPECIAL, deferred annotations, expanded calls and later protocols remain refused. |
| Python 1.x, 2.x, 3.0-3.5, PyPy | Excluded | Explicit unsupported dialect/release diagnostics; no neighboring release table. |

Normalization retains raw origins and arguments. Release split/loop flags are
disjoint from generator and exceptional-flow flags. Legacy handler transfers
use the same bounded exceptional-edge model as 3.10, never ordinary branches
from SETUP_FINALLY to a handler. Only the proven exceptional END_FINALLY path
is admitted on 3.8; normal finally subroutines remain outside this adapter.
Synthetic legacy presentations receive no matching-interpreter credit.
See [release syntax](PYTHON_RELEASE_SYNTAX.md) for printer boundaries, assignment
chains and the optional 3.6-3.13 syntax-oracle interpreter list.

See [match and type scopes](PYTHON_MATCH_TYPES.md),
[exceptions](PYTHON_EXCEPTIONS.md), [source recovery](PYTHON_SOURCE.md) and
the compile-only `test_merged_protocols.py` gate for the integration contracts.
See [exception groups](PYTHON_EXCEPTION_GROUPS.md) and
[additional compiler shapes](PYTHON_LONG_TAIL.md) for the J7b boundaries.
`xxbyte_python_dialect_from_header` reports header facts without validating an
input. `xxdecompiler_python_input_diagnostic` returns a static policy diagnostic
or NULL; NULL does not accept an input. Both additive APIs retain their original
contracts, including the Python-disabled diagnostic behavior.

## Outcomes and ownership

- **Structured:** source accepted by the backend, with every code object
  accounted for. Only a matching-interpreter comparator result is called
  **verified**. The runtime library never asserts verification.
- **Fallback:** explicit incomplete Python containing `...`, comments and
  annotated disassembly. Children remain within the enclosing fallback scope;
  unknown creation sites are marked. It parses but does not preserve semantics.
- **Failed:** malformed input, unsupported container decoding, an allocation
  failure or a resource limit. A whole-unit failure has no source. Per-object
  validation failures can appear in an incomplete unit with their diagnostics.

`xxdecompiler_unit_result` owns source and per-object names, including partial
results, and outlives the opened input. Free it with
`xxdecompiler_unit_result_free`. Info/name views borrow the input until close.
Existing version 1 public structures have not changed.
SOURCE requires a module root with module identity and scope metadata. Detached
function/class code is refused; legacy method output and unit RAW/DIS remain available.
This prevents a detached function body from being mislabeled as a complete module.

The additive [Python API](../include/xxdecompiler/xxdecompiler_python.h) provides:

- `xxdecompiler_open_python_marshal`: copied bare marshal data plus an explicit
  low-16-bit CPython magic number. It constructs only the appropriate inert pyc
  header and uses the ordinary bounded reader. It never guesses a release.
- `xxdecompiler_decompile_python_unit`: versioned presentation options alongside
  the unchanged unit options. A literal payload exceeding `max_literal_bytes`
  causes an explicit whole-module fallback and marked omitted annotations.
  The limit applies to string/bytes payload bytes and integer digit payloads,
  including nested constant tuples. Code/name/position tables are excluded;
  protocol strings stored in the constant graph are conservatively included. Zero keeps literals.
  `lines` adds code-object indexes, original first lines and byte-range-to-line maps as comments.
  Generated line positions are not asserted to match original positions.
- Archive file/memory open, count, member, decompile and close APIs. Archives
  retain copied compressed bytes and an index. A member is decoded, opened as
  one module, decompiled and released during each call. Results remain owned.
- `xxdecompiler_python_walk_directory`: sorted inventory followed by callbacks
  for regular `.pyc` files. It skips links/reparse points and never executes
  inputs. A traversal failure invokes no callbacks.

Independent archive decompile calls use independent devices and results and
can run concurrently. Closing requires exclusive ownership. Archive limits
apply to the retained inventory/decoded sizes and to an immutable wall-clock
deadline shared by all calls from open until close, including idle time.
Reopen an archive to start a new explicitly budgeted operation.

## Containers

ZIP, egg and wheel files admit `.pyc` members only. Stored and Deflate ZIP
members are decoded to a bounded device through xxfclib, with CRC and size
validation. Data members are skipped. ZIPs do not infer bare-marshal magic.

CArchive admits script/module/package entries and nested PYZ/ZIP indexes. PYZ
modules use the magic from its header. CArchive scripts use the nested PYZ
magic after it agrees with the cookie's Python release. Conflicting PYZ
magics are refused. The cookie contains a release number, not an exact magic;
without a PYZ header an explicit magic override is required. No final-release
magic is guessed from the cookie. The API limit structure supplies that
optional override; the console accepts `--family python --magic N`.

Only the format readers enumerate container records. CArchive's public record
exposes a validated TOC header span but omits the entry type, so the adapter
reads its one type byte from that checked span. Bare marshalled members stay
bare until the module reader is called. No archive-derived output path is
passed to an xxfclib unpack-to-filesystem operation.

**Current dependency limitation:** xxfclib's PYZ iterator measures decoded
sizes while building visible records, using its own 256 MiB decoder cap and
without propagating the caller's progress object into that size probe. Thus
code objects are lazy, but PYZ payload decompression during indexing is not
fully lazy and its internal allocation/time budget is not our per-member
budget. CArchive/PYZ also lack decode-to-device APIs. The adapter uses their
validated spans and xxfclib's bounded zlib codec, validating the trailer and
CArchive's declared size. The requested reader additions are documented in
`xxfclib_requests/J9-readers.md` at the workspace root. Dependency sources
are read-only. Strict lazy PYZ indexing awaits that addition.

## Console

```text
cxdecompiler module.pyc
cxdecompiler module.pyc --syntax source|raw|dis --output module.py --report
cxdecompiler DIR --output OUTDIR
cxdecompiler ARCHIVE --output OUTDIR
cxdecompiler ARCHIVE --list
cxdecompiler member.bin --family python --magic 3531 --output member.py
cxdecompiler module.pyc --max-literal 4096 --lines --output module.py
```

Directory mode preserves the relative input tree. Archive mode preserves
safe member components, converts PYZ's `.pyc.marshal` suffix to `.py`, and
places nested PYZ units below its archive name. Unsafe traversal/absolute
paths and output collisions are reported as failures, with no overwrite of
another member. Unusual filename bytes are percent-encoded. Windows device
names are escaped. Links/reparse points below output roots are refused;
xxfclib's extraction policy protects source writes through existing hard links.

`report.json` and `report.txt` contain unit outcomes, completeness, object
counts and refusal details. JSON includes each code object's reason, opcode
and offset. A failure in one member permits other admitted members to finish.
If the report budget is exhausted processing stops with a named failed row.
Exit codes: **0** all complete, **2** incomplete source, **1** failure. An empty
ZIP with no bytecode units succeeds with an empty report. Single-module
`--report` writes JSON to stdout; batch mode writes both report files.
`--decompile SELECTOR` retains the method interface.

## Limits and hardening

All sizes below are absolute caps, in addition to input-relative validation.
They are refusals, not promises that a file at the maximum will recover source.

| Resource | Default or cap |
|---|---|
| File/copied archive input | 256 MiB |
| Marshal nodes / child slots | 400000 / 16 Mi slots |
| Code objects / references / container items | 65536 / 200000 / 200000 |
| Marshal recursion | 65 |
| Unit text and byte-string input | 16 MiB each; legacy text remains 65535 bytes |
| Long digits | 200000 base-32768 digits at load; source printer accepts at most 65536 |
| Unit source | 16 MiB default; requested maximum 256 MiB |
| Recovery and print work | 8 Mi steps default; requested maximum 64 Mi steps; output bytes separately capped |
| Module arena / per-code graph-flow arena | 128 MiB / 64 MiB |
| Normalized operation slots / stack slots | 262144 / 4096 per code object |
| Graph blocks / graph work | 512 / 256 Mi steps |
| Expression, literal and scope recursion | bounded, generally 64; expression printer has a separate 100-depth guard |
| Archive records, including skipped data | 4096 |
| Archive member decoded size | 16 MiB default; requested maximum 64 MiB, subject to the PYZ indexing limitation above |
| Archive total decoded/index bytes | 256 MiB maximum |
| Retained archive blobs | 16, with only one CArchive-to-PYZ/ZIP nesting level admitted |
| Archive cooperative wall time | 30 s for the archive lifetime by default; requested maximum 120 s |
| Directory inventory | 4096 files, 100000 entries examined, depth 64, 16 MiB stored paths |
| CLI batch source / report budget | 256 MiB / 64 MiB conservatively charged report content |

Per-call budgets do not constitute OS process quotas. Decoder and backend
limits are checked cooperatively. System allocator failures are reported but
are not fault-injected by the mutation campaign. The test runner additionally
kills any individual mutation that exceeds its subprocess deadline.

The deterministic mutation tool covers identities, bit flips, truncations and
inflated counts over own fixtures and synthetic containers. It only passes
mutations to native tools. It never imports, executes or compiles mutated data.
Resource measurements compile installed standard-library files to select the
largest pyc per release, then measure one console process plus a generated
3 MiB literal module, shared constant DAG, recursion and work/output probes.
Windows peak working set and pagefile measurements are observations under
concurrent load, not memory upper bounds.

## Release support statement (J10, 2026-11-30)

CPython 3.10.20, 3.11.15, 3.12.13 and 3.13.3 have measured, verified feature subsets. Cleanup, exception groups, match/type scopes, generators, comprehensions and container/directory inputs share one pipeline. Unproven shapes remain named fallbacks. No minimum coverage percentage or full-language guarantee is made.

| Feature | 3.10 | 3.11 | 3.12 | 3.13 |
|---|---|---|---|---|
| Expressions, definitions, branches, loops | bounded, verified | bounded, verified | bounded, verified | bounded, verified |
| Except/else, finally, with | bounded, verified | bounded, verified | bounded, verified | bounded, verified |
| Comprehensions | child, verified | child, verified | inline, verified | inline, verified |
| Generators, await, async for/with/comprehensions | bounded, verified | bounded, verified | bounded, verified | bounded, verified |
| Match | bounded, verified | bounded, verified | bounded, verified | bounded, verified |
| Except-star | syntax unavailable | bounded, verified | bounded, verified | bounded, verified |
| PEP 695 | syntax unavailable | syntax unavailable | bounded, verified | bounded, verified |
| Containers and directory mode | verified fixtures | verified fixtures | verified fixtures | verified fixtures |

All 211 required main fixtures verify per installed release. Of 875 main snapshot runs, 871 are completely verified (216/217/219/219); four intentional branching-finally refusals remain incomplete. The article loader verifies on all four releases, including batch containers. Separate protocol, mutation, partial-publication and cross-feature gates retain their positive and negative cases.

| Release / corpus | Verified modules | Incomplete | Input syntax failures | Not checked | Structured / fallback objects | Verified objects |
|---|---:|---:|---:|---:|---:|---:|
| 3.10 / fixtures | 216 | 1 | 0 | 0 | 492 / 1 | 492 |
| 3.10 / stdlib | 298 | 422 | 0 | 0 | 9814 / 10984 | 9814 |
| 3.10 / upstream | 339 | 334 | 66 | 1547 | 1534 / 859 | 1525 |
| 3.11 / fixtures | 217 | 1 | 0 | 0 | 497 / 1 | 497 |
| 3.11 / stdlib | 310 | 428 | 0 | 0 | 9975 / 11184 | 9975 |
| 3.11 / upstream | 346 | 327 | 66 | 1547 | 1540 / 854 | 1530 |
| 3.12 / fixtures | 219 | 1 | 0 | 0 | 472 / 1 | 472 |
| 3.12 / stdlib | 290 | 400 | 0 | 0 | 8670 / 11196 | 8670 |
| 3.12 / upstream | 324 | 349 | 66 | 1547 | 1509 / 748 | 1503 |
| 3.13 / fixtures | 219 | 1 | 0 | 0 | 472 / 1 | 472 |
| 3.13 / stdlib | 696 | 1047 | 5 | 0 | 39157 / 42116 | 39157 |
| 3.13 / upstream | 308 | 364 | 66 | 1548 | 1374 / 871 | 1374 |

The full inventory contains 13,915 module rows and 154,322 readable code objects: 3,782 verified modules, 3,675 incomplete, 269 input syntax failures and 6,189 not checked. There are 75,506 structured objects, 78,816 fallbacks and zero native failed objects. 75,481 objects verify independently; 25 structured objects in 17 complete upstream units have unknown original settings. Those units and objects receive no equivalence credit. Counts include duplicate inputs; deduplicated accounting is retained separately.

There are zero mismatches, emitted-source compilation failures, crashes or timeouts. Native module/object comparison has zero losses against J6b, J7b and J78m, with identical input hashes. The final binary reprocessed all 7,474 admitted units: 7,456 source/report pairs were identical to the cold sweep; 12 changed outputs received fresh strict comparison and six received syntax checks without equivalence credit. Input bytes, full native reports, output bytes, compiler settings/fingerprints and the unchanged strict comparator pin retained proofs.

| Standard library, excluding test directories | Verified / admitted modules | Structured / readable objects |
|---|---:|---:|
| 3.10 | 298 / 720 | 9814 / 20798 |
| 3.11 | 310 / 738 | 9975 / 21159 |
| 3.12 | 290 / 690 | 8670 / 19866 |
| 3.13 | 252 / 630 | 7804 / 19355 |

Full standard-library denominators include interpreter test sources; the smaller table excludes directories named test or tests, and directories ending in _test. The five invalid 3.13 standard-library inputs and 66 upstream input syntax failures per release are separate input failures.

| Unavailable matching release | Implemented presentation scope | Oracle status |
|---|---|---|
| 3.6, 3.7 | existing bounded expressions, definitions and loop adapters | not checked |
| 3.8 | shared legacy handlers; finally subroutines and old with cleanup remain refused | not checked |
| 3.9 | shared legacy handlers and proven with/finally cleanup templates | not checked |
| 3.14 | existing bounded straight-line and template adapters | not checked |

No matching interpreter was installed or downloaded for these releases. Synthetic presentations and adjacent-release syntax checks are not verification. Python 1.x, Python 2, CPython 3.0-3.5 and PyPy remain outside the source-support statement.

Remaining limits include branching finally, unproven cleanup/exception-group nesting, some protected exits and compiler histories, 3.13 guarded or-alias/capture schedules and unmerged irrefutable alternatives, unused free-variable metadata without a source proof, PEP 696 defaults and remaining 3.14 protocols. These have explicit refusals. Strict lazy PYZ indexing still requires the read-only xxfclib additions described above. The available integration gates pass; exhaustive P3-P11 coverage and that dependency limitation remain open.

Interpreter fingerprints:

| CPython | Magic | Build |
|---|---|---|
| 3.10.20 | `6f0d0d0a` | 3.10.20 (main, Jun  2 2026, 22:31:55) [MSC v.1944 64 bit (AMD64)] |
| 3.11.15 | `a70d0d0a` | 3.11.15 (main, Jun  2 2026, 22:29:49) [MSC v.1944 64 bit (AMD64)] |
| 3.12.13 | `cb0d0d0a` | 3.12.13 (main, Jun  2 2026, 22:47:20) [MSC v.1944 64 bit (AMD64)] |
| 3.13.3 | `f30d0d0a` | 3.13.3 (tags/v3.13.3:6280bb5, Apr  8 2025, 14:47:33) [MSC v.1943 64 bit (AMD64)] |

The final [J10 checkpoint](../../../private_docs/evidence/python/J10/README.md) records gates, paired losses/gains, duplicate accounting, file hashes and resource observations.

## Verification commands

Configure `XXDECOMPILER_PYTHON_INTERPRETERS` as a semicolon-separated list of
installed CPython 3.10-3.13 executables. Use `-I -B` for all Python test tools.
From this library directory, with executable paths substituted:

```text
ctest --test-dir BUILD --output-on-failure -E _roundtrip
PY312 -I -B tests/python/test_source.py --driver BUILD/xxdecompiler_python_source_driver --work BUILD/source
PY -I -B tests/python/test_archives.py --driver BUILD/xxdecompiler_python_archive_driver --console CXD --work BUILD/archives
PY313 -I -B tests/python/sweep.py --console CXD --python PY310 --python PY311 --python PY312 --python PY313 --jobs 4 --timeout 30 --output BUILD/sweep --compare PREVIOUS/summary.json
PY312 -I -B tests/python/compare_code.py --original module.pyc --source module.py --optimize 0 --flags 0 --mode exec --json
PY313 -I -B tests/python/fuzz_inputs.py --console CXD --archive-driver BUILD/xxdecompiler_python_archive_driver --work BUILD/fuzz --seconds 60
PY313 -I -B tests/python/measure_resources.py --console CXD --python PY310 --python PY311 --python PY312 --python PY313 --work BUILD/resources
```

The comparator preserves argument metadata, flags, locals, names, typed
constants (including float/complex bits), creation sites, canonical
instructions and indexed exception tables. It explicitly ignores filenames,
first lines and line/position tables. Compiler settings must be known; unknown
optimization/settings are **not checked**, never guessed. These compile-only tools execute neither structured
nor fallback outputs. Fallback output is compiled for syntax only.

Sweeps cover all own compiled fixtures, all installed standard-library sources
outside site-packages/caches, admitted upstream sources and checked-in upstream
pyc data. Manifests and interpreter fingerprints are retained, and previous
module/object outcomes are compared for losses. Input syntax failures remain
separate from decompiler output failures.

The inherited `*_roundtrip` behavior tests execute fixtures or generated code.
They must be excluded under this campaign's no-execution rule. Do not call
excluded tests passed. `test_legacy_compile_only.py` instead reads our MIT
harness's SOURCE literal as AST data, compiles emitted raw text, checks its
required definitions and malformed-input refusals, and explicitly leaves
semantics not checked. The original behavior tests remain unchanged.

The private `python_upstream` gate retains its pinned raw-output baseline.
Refresh it only for reviewed improvements and never to hide a loss. GPL-3.0
upstream corpora stay black-box test data, outside shipped/installable code.
Their implementations, harnesses and expected output are not implementation
references and are not copied into the MIT library. See
[private test policy](../private_tests/README.md) and
[build instructions](BUILD.md).
