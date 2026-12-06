# Python verification tools

The CPython 3.14 round-three gate is `test_314_round3.py --driver DRIVER --work WORK`.
It compiles eleven original fixtures in `py314c/fixtures`, requires complete strict
comparison and new snapshots, and checks 36 hand-built refusal witnesses. The
witnesses cover annotation guards and markers, integer-fold operands, display
member order, borrowed loads, manager latch kinds, terminal guards and conditional
value truth conversion, annotation lookup cells and qualified names, stacksize
history and module prologue placement. `--refresh` regenerates only the new `py314c/expected`
snapshots; it does not change the comparator or corpus baselines.

`test_source.py --driver DRIVER --work BUILD/source-RELEASE` runs on CPython
3.10 through 3.13. It checks all source snapshots, requires the P3/P5 cases to verify with the
independent comparator, compiles fallback text for syntax, checks malformed
inputs and resource limits, and verifies explicit optimization levels 0/1/2.
`--update-snapshots` is an intentional presentation update, never an oracle
update. CTest registers source and partial-module gates for each configured release. The C pipeline gate
checks raw origins, flags, return expansion, graph boundaries and flow.

P2 sweeps request whole-module SOURCE and JSON unit reports. Every incomplete
module is compiled for syntax by the matching interpreter, with no execution;
fallbacks are counted separately from structured, failed and unknown objects.
An incomplete module is never passed off as bytecode-equivalent source.
`test_unit_framework.py` adds synthetic legacy-reference, marshal-type and
limit-boundary probes. `--before DRIVER` optionally compares its full binary
records against a preserved pre-change legacy driver. `--console` also checks
module fallback syntax and per-object validation failures.

Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT.

These are independent, compile-only test tools for CPython 3.10 through 3.13.
They never execute, import or evaluate a fixture or decompiled output. There
are no third-party dependencies. Run Python with `-I -B`; the tools explicitly
load only their own adjacent helper modules.

```text
python -I -B compare_code.py --original module.pyc --source module.py --json
python -I -B compare_code.py --original module.pyc --source module.py --optimize 2
python -I -B test_compare_code.py --work-dir BUILD/mutations
python -I -B test_machinery.py --work-dir BUILD/machinery
python -I -B make_fixtures.py
python -I -B make_fixtures.py --check
python -I -B make_manifest.py
python -I -B make_manifest.py --check
```

Use the same interpreter release and compiler settings as the original.
`--optimize` defaults to 0, `--flags` defaults to 0, `--mode` defaults to `exec`,
and `dont_inherit` is always true. Optimization and external future flags
cannot in general be inferred unambiguously from a `.pyc`. Supply them when
known; do not guess. Source future imports take their normal compiler effect.
The result includes the settings and interpreter fingerprint. Results
are `verified`, `incomplete`, `mismatch`, `does_not_compile`, and `invalid_input`; the process
exits 0 for `verified` or a successfully checked `incomplete` result. Filename, first line and line/position tables are
ignored and listed. Constant slots are never reordered. Parent instructions
and constants check creation sites (defaults, annotations, decorators, bases,
keywords and closures); children are compared through their slots, never by
name. Frozensets are compared as unordered, bit/type-strict constants.

`--unit-report UNIT.json` enables partial-module verification. Native marshal
order is mapped to exact constant-slot paths; ambiguous shared/container code
trees are refused. Only declared fallback bodies are opaque. Their argument
kinds, names, flags and closure interfaces remain checked. Parent instructions,
creation-site constants and all structured descendants remain strict. Any
comparison failure revokes verification credit throughout that module. Hidden
structured descendants are rejected. `test_partial.py` mutates signatures,
decorators, defaults, annotations, closures, class creation and sibling bodies;
it also checks malformed reports and the native fallback printer on all releases.
An incomplete module is never counted as a verified whole module.

3.13 super-instructions are split into their defined constituent operations
before target indexing. The generated class first-line constant is normalized
only at an exact proven class prologue, equal to `co_firstlineno`, with an
exclusively used slot. User integer aliases stay strict. These rules have
operand and metadata mutation tests. Control flow and constant order are not
relaxed by graph equivalence.

The comparator accepts at most 64 MiB per input, one million comparison nodes
and canonical instructions, and depth 100. Its caller should impose a process
timeout, as the sweep does. Python's marshal decoder is used only in a matching
interpreter subprocess in sweeps. This is test tooling, not the runtime
decompiler or its hostile-file parser.

Set CMake cache `XXDECOMPILER_PYTHON_INTERPRETERS` to a semicolon-separated list
of interpreter executable paths. The library adds mutation, fixture-current
and machinery tests for each configured entry. The same cache value continues
to drive the private upstream corpus test. The fixture integrity CTest uses
CMake hashes and needs no interpreter. No interpreter is required for console
list tests against committed fixtures. Interpreter tests are opt-in; configure
all four releases for M0. A missing configured interpreter is a configure error.

The two manifests inventory every regular fixture/upstream file, with relative
paths, SHA-256, dialect, raw four-byte magic in hex, release family, source
pairing and known compiler settings. Null means unknown or inapplicable. Source
pairing is conservative: ambiguous same-stem candidates are listed. Exact
content duplicates reference their first occurrence (including uncompyle6 /
decompile3 overlap). Python 1.1-1.2 cannot be distinguished by magic alone.
Magic tables identify families, including development magics, without claiming
decompiler support. Directory names never override the file header.

Upstream GPL data stays under `private_tests`. Manifests hash files and inspect
headers, without using implementation or harness code as design material.
Only `uncompyle6/simple_source`, `decompile3/simple_source`, `pycdc/input` and
`pylingual/test` Python sources are admitted for compilation. Other `.py`
files are inventoried but are not used as executable tools or sweep sources.

```text
python -I -B sweep.py --console PATH/cxdecompiler.exe --python PATH/python.exe --corpus fixtures --output BUILD/sweep
python -I -B sweep.py --console PATH/cxdecompiler.exe --python PATH/python310.exe --python PATH/python311.exe --python PATH/python312.exe --python PATH/python313.exe --corpus fixtures --corpus stdlib --corpus upstream --jobs 8 --timeout 30 --output BUILD/sweep
python -I -B sweep.py --console PATH/cxdecompiler.exe --python PATH/python.exe --corpus fixtures --output BUILD/next --compare BUILD/sweep/summary.json
```

The default corpora are all three. Standard-library inventory includes every
`.py` below the interpreter's `sysconfig` stdlib path except site-packages and
cache directories. Each source is compiled in a matching isolated subprocess;
upstream bytecode produced locally stays under the chosen build output. The
console invocation is `cxdecompiler FILE --syntax source --output OUT.py`.
Until structured syntax exists, rejected requests are counted as
`no_structured_output` with reason `no structured output`; they cannot be
verified. Exit 2 plus source is counted as incomplete. Other releases and
unsupported dialects are explicitly not checked. Unknown code-object counts
are published separately rather than estimated for unreadable old releases.

Every release/corpus gets JSON, text and a manifest copy, plus combined
`summary.json` and `summary.txt`. Reports include interpreter fingerprints,
manifest hashes, per-module outcomes, per-code-object outcomes, reasons and
elapsed times.
Native structured/fallback/failed counts are separate from verified object
counts. The default `--verify-code-objects` checks structured parts of incomplete
modules; `--no-verify-code-objects` opts out without granting verification.
The named upstream challenge lists `bug36`, `bug37`, `bug38`, `looping` and
`branching` have separate module counters for each release.
Reports also publish SHA-256-deduplicated module and code-object counts, so
identical uncompyle6/decompile3 inputs contribute only once to unique coverage.
`--compare` lists gains/losses at both levels and exits 1 on any loss,
including missing prior entries. Status quality is ranked explicitly;
only verified is evidence of equivalence. Failures, crashes, timeouts,
mismatches and uncompilable output also exit 1. Upstream source syntax errors
are input failures, not decompiler mismatches. `--limit N` is explicitly a
smoke-test scope and is recorded in the report; omit it for full sweeps.
Timeouts apply separately to compilation, decompilation and comparison for
each module. Jobs are capped at 12. Diagnostics go to files with a 16 MiB
post-process size check; generated source has a 64 MiB check. These disk checks
are not operating-system memory or disk quotas.
The early Python 1.0 magic is distinct; Python 1.1-1.2 share a magic. These
early headers do not use the later CR/LF suffix.

`test_generators.py --driver DRIVER --work BUILD` verifies the original `p9`
fixtures with the matching 3.10-3.13 interpreter and checks their snapshots.
It also serializes malformed protocol probes exclusively to the native reader,
verifies async cleanup integration, checks named refusals for unproven compiler histories, and checks a work
limit. `--update-snapshots` changes only the new `p9` snapshots. Inputs and
generated source are never executed. The four generator CTests join the existing
source, partial-module, comparator, integrity and freshness gates.

`test_protocol_integration.py --driver DRIVER --work BUILD` verifies the
`integration` fixtures on each installed release. These combine protected yield,
delegation and await with handler alias cleanup, list/set/dict comprehensions,
and nested or repeated generator expressions. Malformed cleanup, restoration,
suspension-depth and exception-table probes go only to the native reader.
The positive handler and genexpr cases formerly excluded by the separate jobs
are required by the combined source and integration gates.

`test_cleanup.py --driver DRIVER --work BUILD` verifies every `p8` and `p9b`
input recursively with the matching compiler, checks snapshots, corrupts
cleanup/async machinery only for the native reader, checks differing finally
copies, and exercises a work limit. Its four CTests join the earlier gates.
The 35 inputs include the unchanged benign article loader, cleanup returns,
break/continue and nesting, multiple managers, async iteration, list/set/dict
comprehensions, generators and empty suites. Compiler-history regressions cover
non-docstring string statements, f-string dictionary expressions and trailing
pass statements. Nested typed handlers retain both enclosing finally suites.
The source gate now requires 211 P3-P9 modules per release.
Branching finally suites remain explicit fallbacks. The partial-module test
uses these unproven suites to retain its five opaque bodies, five verified
bodies, interface checks and all creation-site mutation assertions.

J9 adds `test_archives.py` for synthetic CArchive/PYZ/ZIP, copied input and
result lifetime, budgets, bare marshal, directory trees, literal omission,
line comments and output path isolation. CTest runs its API gate in the library
and its CLI gate in CXDecompiler for each configured interpreter.
`fuzz_inputs.py` runs fixed-seed identities, bit flips, truncations and inflated
counts against native tools under a total deadline. `measure_resources.py`
selects the largest compiled standard-library module per release and records
Windows process peaks plus a generated 3 MiB constant module and limit probes.
The [Python guide](../../docs/python.md) gives complete commands, release scope,
ownership and the outstanding read-only xxfclib PYZ indexing limitation.
Parallel campaign lanes use at most four workers, overriding the older generic
8/12-worker examples above. Nothing generated by these Python tools is run.

J10 adds test_final_integration.py, registered four times by CXDecompiler.
It verifies cleanup with match/type/generator/comprehension constructs,
exception-group aliases, explicit global reads across enclosing bindings,
and a locally shadowed super. It verifies the same inputs in ZIP, PYZ,
CArchive and directory mode. Independent regressions cover shared with
continuations, handler breaks, dead free names and ambiguous match histories.
Malformed suppression is passed only to the native reader. Two synthetic
3.9 cleanup presentations remain not checked against a matching interpreter.
No comparator or raw regression baseline is relaxed by these tests.

K1 adds test_detached.py on each installed release. It verifies detached
functions, classes, lambdas and nested children, refuses missing class/closure
cells, and covers imported calls, ambiguous names, super binding context and
budget rollback. Mutations of detached bodies revoke all module verification
credit. Changes to an opaque parent earn no credit. The console variant checks
--list and index/name selection; the native API driver checks argument and
syntax validation, limits, result lifetime and complete outcome accounting.
# Printer properties

`test_printer.py` drives `xxdecompiler_python_printer_tests` directly with bounded
expression trees, independently of recovery. Its C table checks expected text,
malformed trees and resource limits. A fixed seed generates expression trees;
the matching interpreter compiles their source and printed forms and compares
`ast.dump` values, including statement contexts and suspension expressions.
Separate return-history probes use the strict bytecode comparator. No generated
expression, fixture or decompiled output is executed. CTest runs this gate on
each configured CPython 3.10 through 3.13 interpreter.

`test_releases.py --update-snapshots` regenerates the existing synthetic release
presentation snapshots with the native driver. Releases without an installed
matching interpreter remain not checked.

`test_elif_selection.py` compiles the original MIT sources in `elif/src` and
checks their snapshots with the strict comparator. It covers chains in module,
function, loop, try/handler and match-case bodies, fallback comments, creation
defaults, annotations, decorator stacks, bases, repeated names, lambdas, closure
and class context, imported calls, opaque parents and selection limits. Direct
C tests cover already-recovered class trees, exact suite ownership, extra
statements, unknown flags, cyclic trees and depth/work/output limits. Class
statements require their exact prologue, scope and table-order proofs. Console tests compare
index and name selection with the library API. All inputs and outputs are only
compiled; none are imported or executed.

`test_pending.py` compiles the original MIT sources in `pending/src` with the
matching CPython 3.10-3.13 interpreter. It checks every structured body with the
unchanged strict comparator and keeps presentation snapshots in the separate
`pending/expected` tree. It also checks deliberate shape refusals, corrupted
cleanup machinery, work limits and optimization levels 1 and 2. Inputs and
outputs are never executed. `--update-snapshots` writes only this new tree.

`test_merged_lanes.py` checks the integration of plain branches, assertion
protocols, detached protected loops, cloned handler continuations and cleanup
coverage with each installed interpreter. It compiles original probes and the
generated source, then uses the unchanged strict unit comparator. Unsupported
return/coverage histories retain explicit fallbacks. The integrated branch
gate also requires the recovered 3.10/3.11 compound continue case; the pending
gate now requires the branching-finally case recovered by K4.


`test_shapes.py` checks bounded expression, class-creation, assignment,
comprehension-restoration and allocation shapes using original fixtures in
`shapes/src`. It checks strict bytecode equality, malformed prologues, work
limits, anonymous sibling ordinals and publication rollback. Its snapshots
live in a separate `shapes/expected` tree; see `shapes/README.md` for the
intentional partial cases.
`test_binding_tail.py` checks the original MIT `binding_tail/src` fixtures on
3.10-3.13 without execution. New snapshots and compiled fixtures live only in
`binding_tail`. The gate covers conditional, repeated and deleted import
bindings, star imports, class namespace collisions, class call constants,
expanded and rebound super calls, and reference-free nonlocal declarations.
It also detects effect, import-flag and closure mutations, refuses orphan
freevars and checks four work limits. Detached class plumbing on 3.10 remains
an inherited fallback. `test_bindings.py` now requires the recovered import
binding cases and keeps its strict comparator and malformed-input checks.

`test_integrated_recovery.py` checks publication of already recovered child
comprehensions after their parent declines, including effect mutations and a
bounded refusal. `test_integrated_guards.py` checks nested continue/else
boundaries without executing the fixtures, and seven own probes of histories
first exposed by the table-order proof (comparison chains with an else suite, a
module handler break inlined as a return): each must verify strictly or stay a
named fallback. `test_proof_gaps.py` builds the proof-gap counterexamples of
four independent reviews (hand-assembled or mutated bytecode that CPython
cannot emit, and two compiler-produced binding cases) on the four installed
modern releases: each must be refused with a reason or verify strictly, and the
unmutated control next to it must keep its recovery. `test_tail_k33.py` does the
same for the K33 tail recoveries (comprehension filter layouts, None and negated
loop tests, the trimmed `while True` literal, def header layouts) and pins the
`tail_k33/src` fixtures with snapshots under `tail_k33/expected/<release>`;
`--update-snapshots` rewrites them for the running interpreter. `regenerate_snapshots.py` regenerates
native expectations and compatibility aliases with strict per-case proofs;
inline cases continue to use their existing writers. See
`../../docs/PYTHON_INTEGRATION.md` for proof priority and regeneration commands.



The `exception_tail` family has 35 original MIT sources and separate snapshots for CPython 3.10, 3.11, 3.12 and 3.13. `test_exception_tail.py` recompiles every structured body with the strict comparator, checks the expected recovery floor per release, and exercises optimization levels 1 and 2, mismatched cleanup effects and decisions, stack metadata, malformed exception tables, instruction budgets and the continuation shape/size limits. The plain-branch fixture protects the no-exception entry to the new dispatch hook. Fixtures and generated output are never executed.

Bare-handler loop recovery is limited to optimized function scopes with proven for headers and no nested handler dispatch. Module/class loops and while-prologue scheduling retain fallbacks.

Legacy protected-tail factoring currently admits one conditional, and handler-tail factoring admits one effectful copy. Nested terminal alternatives stay closed until their handler/body joins are proved.

The strict comparator accepts matching CPython 3.6 through 3.13. It reads the
12-byte timestamp header on 3.6 and validates the 16-byte PEP 552 header on
3.7 and later. Its exact metadata, instruction and constant comparisons are
unchanged. The legacy regression harness `test_legacy_strict.py` compiles the
original MIT sources in `legacy_strict/fixtures`, compares native unit reports,
checks matching-interpreter CLI admission, mutations, malformed headers,
invalid partial reports and orphan call-unpack rejection, and checks only new
snapshots under `legacy_strict/expected`. No specimen or emitted source runs.

Private builds can set `XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS` to a semicolon
list of matching 3.6-3.9 interpreters. This registers four fixture gates. Setting
`XXDECOMPILER_PYTHON_LEGACY_INPUT_ROOT` to a directory containing prepared
`py36`, `py37`, `py38`, `py39` folders also registers strict full-corpus sweeps.
`private_tests/test_legacy_sweep.py` also sweeps the matching interpreter's
stdlib when `--input` is omitted, and `--baseline` checks every earlier verified
ordinal and complete module, source hashes and object identities. Workers are
capped at four. Mismatches and compilation failures fail the gate; bounded
native input-limit refusals are reported separately from crashes and timeouts.
The 3.6/3.7 sweeps intentionally continue to fail if the separately owned
pre-3.8 walrus-printer repair has not yet been integrated.

The three corrected legacy expanded-positional-call presentation entries live
in `legacy_strict/release_overrides.json`. `test_releases.py` selects these
entries without rewriting the original shared `release_snapshots.json`. The
matching-interpreter fixtures prove the corrected call opcode independently.
The I4 review gates (`test_i4_review.py`, four modern releases and 3.14) retain
the protected/conditional truth-conversion mutations, uninterruptible child
comprehension latches, filter line layouts, positive comparison stubs, manager
loop exits and split with-table probes. All published objects must strictly
verify. The direct C gate also checks statement markers and probe isolation.
The 2.7 flow gate includes a long expression to keep source grouping within the
old compiler's parser stack. These tests never execute input or output.

# Legacy compiler history

`test_legacy_history.py` compiles original MIT probes for CPython 3.6-3.9 and
checks emitted bodies with the strict comparator. It covers compiler-only dead
returns and jumps, tuple folding and type distinctions, nested iterator prefixes,
Boolean branches and loop else boundaries. Excess and missing stack declarations
must fall back or fail. Dead stores and irrecoverable arithmetic history remain
explicit fallbacks. Inputs and outputs are never
executed. New snapshots live under `legacy_history/expected`.

`test_k40_legacy.py` (K40) covers the 3.6-3.9 proofs outside protected code: source-suite
placement of inaccessible jumps and implicit exits, the 3.6 scalar constant-folding history,
tests threaded to a loop header or behind an else suite, and constant-test loops. Original
fixtures live under `k40/sources`, their presentations under `k40/expected/py36` to `py39`.
Every fixture except `refusals.py` must be recovered completely and verify strictly. The
test then mutates compiled code objects into shapes CPython cannot emit (a dead jump no
suite boundary owns, a folded slot that is not the value of its operands, a tail test with
another target, a constant-test loop with another exit) and requires a named fallback, or
source that still verifies strictly. Nothing is executed.

Set `XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS` to a semicolon-separated list of
matching CPython 3.6-3.9 executables to register these additional CTests. The
normal four-release test configuration is unchanged.


The optional `xxdecompiler_python_release_guards_27/36/37/38/39/314` tests use
`test_release_guards.py` for integration proof guards and their controls. They
compile original probes and mutated bytecode only; no input or output is run.
A validation refusal must publish no structured body, and every published
structured object must pass the matching strict comparator. Legacy loop,
assertion, literal-return, manager-latch and dense-fallback controls cover the
I3 merge boundaries. See `docs/PYTHON_INTEGRATION.md` for the proof contracts.

`test_review_gaps.py` adds the eight I3 reviews' native counterexamples and
compiler controls. Seven `xxdecompiler_python_review_gaps_*` CTests cover 2.7,
3.6-3.9, 3.11 and 3.14. Every structured object is checked independently by the
matching strict comparator. The witnesses include valid compiler output,
hand-built pools/scopes, relocated markers and split exception tables; nothing
is executed. `--observe` records the old driver's actual behavior without
asserting success and is used only for before/after evidence. The 2.7 code-size
witness also requires the named code-size refusal, and positive controls must
remain fully verified.
Damaged inputs (K27): `damaged_seed_builder.py` compiles our own fixtures into seed pycs with
each interpreter (compile only); `damaged_pyc.py` derives deterministic, seeded damaged variants
(truncation at every marshal boundary, changed bytes, header, type codes, lengths and counts,
references, nesting, bytecode, code fields, line/exception tables, constants of every marshal type,
names); `damaged_run.py` runs our executables on them in a job object with time and memory
limits and checks every structured claim with `damaged_oracle.py` (compile-only comparator of the
matching release). `test_damaged_inputs.py` replays the smallest triggering files of every fixed
defect, stored as hex in `damaged_regressions.json`.

`test_protected_flow.py` (K29) covers protected compound decisions and internal finally/with table-fragment edges on 3.10 to 3.13. Its original sources and new snapshots are in `protected_flow/`; all structured objects pass the strict comparator at optimization levels 0, 1 and 2. Exception-table mutations and uninterruptible cleanup/loop edges are refusal counterexamples. `xxdecompiler_python_protected_flow_unit` checks the private transfer proof's fields, cycles, release bounds and work limits directly. All tests are compile only.

K30 adds `test_values.py` and the `values/` fixtures and snapshots. The four `xxdecompiler_python_values_<tag>` tests compile conditional values in nested call arguments, loaded continuations, subscripts, formatting, compound predicates, Boolean constants, stores and terminal-statement continuations. Hand-mutated return kinds, predicate entries, Boolean copies and conversions, and statement entries must remain refused. A raw None return mutation is verified through its faithful spelling. Instruction-limit probes never execute input or output. The strict comparator and existing I2fix counterexamples are unchanged. See `docs/PYTHON_VALUES.md` for proof boundaries.

K31 branch and loop skeletons are covered by `test_skeleton.py` on 3.10-3.13.
The original inputs and separate snapshots live in `skeleton/`; all fixtures
and mutated bytecode are compiled and compared only, never executed.

K32's `test_k32_shapes.py` compiles the original MIT fixtures in `k32/src`, checks
separate per-release snapshots, and verifies every structured object with the strict
comparator. Hand-built counterexamples cover constant allocation, raw None returns,
filter targets and latch kinds, exception coverage and assertion causes. Inputs and
emitted source are never executed.

Python 2.7 protected blocks: `test_py27_protected.py` and the separate
`py27_protected` fixture root cover handlers, finally, managers and protected
loop exits with strict compile-only controls and bytecode counterexamples.

`test_protected_loops.py` adds matching-interpreter compile-only fixtures, new snapshots and hand-mutated bytecode for terminal protected for suites, iterator discards below pending returns and infinite-loop continuations. The direct `protected_loops_unit` gate checks proof boundaries and exhausted work. See `../../docs/PYTHON_PROTECTED_LOOPS.md` for the contracts and snapshot command.

`test_open_spans.py` (K47) compiles the original MIT fixtures in `open_spans/src` at optimization levels 0 to 2 on CPython 3.10 to 3.13, pins the structured functions per release, checks new snapshots in `open_spans/expected/py310..py313` and requires hand-mutated exception tables and handler exits to stay fallbacks. The direct `open_spans_unit` gate checks the run proof and the final guards on hand-built normalized code. See `../../docs/PYTHON_OPEN_SPANS.md`.

K42's `test_k42.py` compiles the original MIT fixtures in `k42/src` (implicit exit
copies, positive suites ending in break, threaded joins, nested-loop returns, rotated
None loops, late empty tuples, negated/asserted comparison chains, compound rotated
while loops and raise tails), checks per-release snapshots in `k42/expected/py310..py313`
and verifies every structured object with the strict comparator. Hand-mutated bytecode
(other constants or attributes in a copy, wrong jump targets, a missing iterator pop, a
non-final empty tuple) must be refused. See `docs/PYTHON_K42.md`. Nothing is executed.

K48's `test_k48.py` compiles the original MIT fixtures in `k48/src` (copied value tails, negated
decision operands, chained-comparison raise stubs, generator filters, future annotations, threaded
arms), requires each module complete, strictly verified and equal to its snapshot in
`k48/expected/py310..py313`, checks the I4 -> I5 rotated-while regression and applies hand-mutated
bytecode (other store object, crafted annotation texts, retargeted tests, a negated identity leaf,
another raise-stub constant, a nested edge into the else suite, a negated identity genexpr clause,
another loop-latch stub) that must be refused or verify strictly. See `docs/PYTHON_K48.md`.

K53's `test_k53.py` compiles the original MIT fixtures in `k53/src` (compound while bodies joining at the
cloned latch test, conditional values after loop-exit ifs, negated last decision terms, terminal chained
comparisons, copied expression-statement value tails, and the with/handler/try-else table-order models),
requires each one complete, strictly verified and equal to its snapshot in `k53/expected/py310..py313`
(`try_else` is a named refusal on 3.11), and applies hand-mutated bytecode (latch-middle join, a second entry
into a value arm, an identity leaf as the negated last term, a different copied continuation, an escaping true
suite, another copied return, permuted constant/name tables, a handler that falls through) that must be refused
or verify strictly. See `docs/PYTHON_K53.md`.
K52's `test_k52.py` compiles the original MIT fixtures in `k52/src` (try suites ending in a test or loop, with
suites ending in a try or always returning a value, finally suites around nested tries) at optimization levels 0 to 2
on CPython 3.10 to 3.13, pins the structured functions and the named refusals per release, checks new snapshots in
`k52/expected/py310..py313` and requires seven hand mutations of bytecode and exception tables to be refused.
`tests/test_python_k52.c` checks the five proofs directly on hand-built normalized code. See `docs/PYTHON_K52.md`.
R4's `test_r4.py` adds operand, raw-opcode, metadata, table and exception-boundary mutations,
then repeats the contracts through child, detached, open-span, protected-view and value-probe contexts.
Every structured object must verify strictly. See `docs/PYTHON_R4.md`.
Nothing is executed.

`test_i5_review.py` runs compile-only CR7 regressions under 2.7 and 3.14:
comparison negation replay, original fast-path exception owners and incoming edges,
augmented class annotations, and the protected-return/scalar-fold None allocation
interaction. The 32 controls and hand-built cases use the unchanged strict
comparator. See [the integration contracts](../../docs/PYTHON_I5.md).

The compile-only `test_314_round4.py` gate covers 3.14 top-tested loops,
positive for suites, detached imports, closures, sibling order and opaque
code-child positions. Fixtures and new snapshots live in `py314d/`. Regenerate
only those snapshots with the matching 3.14 interpreter and `--refresh`; every
structured claim is checked by the unchanged strict comparator.
`test_k59.py` adds compile-only loop-chain, terminal table order and late integer allocation fixtures, strict snapshots and one-fact refusal cases for 3.12-3.14.

`test_k71.py` checks terminal protected continuations, iterator returns and latch markers with the strict comparator CLI, new versioned snapshots, one-fact refusals and 511/512/513-instruction boundaries. See [the proof contracts](../../docs/PYTHON_K71.md).
