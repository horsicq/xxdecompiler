# Integrated recovery proofs

The Python backend combines the detached-creation, normal-flow, protected-flow,
allocation-history, binding, comprehension and release-syntax extensions. Public
API and ABI contracts are unchanged.

## Proof priority and publication

An established successful proof keeps priority over an optional extension. The
scope visitor tries its original allocation order and the established key-tuple
order before enhanced history allocation. The indexed pool checker shares its
usage bitmap and delegates exceptional allocation histories to the table proof;
publication still requires a complete source-order check. All alternatives charge
the existing work and arena budgets.

Detached fused calls first retain a proven original import context. The raw
creation-symbol and broader import-symbol proofs remain separate alternatives.
A declined optional binding proof restores its diagnostic before another proof
is tried. These facts reproduce compiler symbols, never runtime parent values.

One opaque prelude emits the required import aliases. It combines the symbol
inventories and deduplicates each alias within that invocation. A module import
stored with `STORE_GLOBAL` (a nested `global` directive changes only the store
opcode) is emitted by the same prelude when the binding-tail proof marked it;
the creation-site credit path still accepts only `STORE_NAME` imports. Reprinting after
a failed attempt can emit the prelude again in the replacement writer; emission
is not cached across a discarded writer. Cell bindings and unreferenced nonlocal
metadata retain their existing scope proofs. Opaque parents receive no source
equivalence credit.

If an enclosing body recovers a child comprehension and then declines, detached
preparation rebuilds that child's independent expression with a marked opaque
outer iterable. It does not publish an expression owned by the discarded parent.
Raw creation sites, closure interfaces and anonymous-child ordinals remain
mandatory. When a recovered module root declines only while printing, detached
preparation runs once more for the root's implicit children before the detached
module is printed (`creation_retry`); children of other bodies that decline
while printing can still conservatively stay opaque.

The terminal identity/membership for-guard proof owns the full loop-body tail.
A nested statement subrange cannot silently absorb its false backedge as the
loop's implicit latch: that would drop a necessary continue before an enclosing
else suite. Unproven nested layouts remain fallbacks. Protected cleanup ownership
and normal-flow eligibility keep their separate checks.

Two histories became reachable once the table-order proof stopped refusing their
code objects, and both now fail closed. The comparison-chain branch proof spells
no else suite, so it declines any terminal true suite in a module or class body
(whose RETURN None has no source spelling). In a 3.13 function it also declines
a terminal true suite behind a cleanup jump stub when that suite or the
continuation is a straight-line scope-leaving block of at most four compiler
instructions: without an else suite that compiler copies such a block over the
jump, so the stub proves the if/else layout. A module or class handler suite that ends
in the implicit RETURN None inside a loop is a break whose loop exit was
inlined; it is refused with `handler leaves an enclosing loop through the
implicit module return` instead of being printed as an empty suite.

Generator filter line layout and minimum-release syntax checks both apply before
printing. Assignment statements retain ordered chains; assignment expressions
require Python 3.8. The library never starts an interpreter.

## Compile-only integration gates

`test_integrated_recovery.py` verifies child list/set/dict comprehensions around
an independently opaque parent on Python 3.10 and 3.11. It also checks changed
child effects, a small-work refusal and a module root that declines only while
printing. `test_integrated_guards.py` verifies the
nested continue/else boundary, its direct-loop counterpart and an unaffected
body on all four installed modern releases. Every emitted source is compiled
and graded with the existing strict comparator, never executed.

## Proof guards

A structured claim must hold without the comparator: the input can be
hand-built or obfuscated bytecode. `xxdecompiler_python_proof.c` collects the
conditions that earlier recovery proofs took for granted because the installed
compilers always satisfy them. Each one refuses with a named reason; none
recovers anything new, and none changes the outcome of a compiler-produced
standard library object.

| Guard | Condition | Reason text |
|---|---|---|
| Reversed parallel stores (`py_shape_fast_parallel`) | the three `STORE_FAST` slots are pairwise distinct | `reversed parallel stores repeat a destination slot` |
| Short-circuit call anchor (`py_proof_anchor`) | constant slot zero is `None` or a string wherever `(slot0 or callee)` is printed; the printer checks it again | `plain local call spelling has no reusable leading compiler-folded constant` |
| Lambda slot zero (`py_proof_code`) | a lambda keeps `None` in constant slot zero (3.10 to 3.13) | `lambda constant slot zero is not the compiler's reserved None` |
| Backward jump kind (`py_proof_code`) | `JUMP_BACKWARD_NO_INTERRUPT` closes a send loop; on 3.13 it may also be a protected exit, never a `FOR_ITER` latch and never in code without exception entries; `JUMP_BACKWARD` never closes a send loop | `uninterruptible backward jump is not a send-loop or protected-exit edge` |
| Comparison mask (normalizer) | 3.12/3.13 `COMPARE_OP` carries the compiler's specialization mask | `comparison operand does not carry the compiler specialization mask` |
| Return provenance (`xxdecompiler_python_plain.c`) | cloned operations have equal raw opcodes and arguments; a raw `LOAD_CONST`, `RETURN_VALUE` pair is neither a clone nor an implicit falloff on 3.12/3.13 | the comparison proof declines; the body keeps its other proofs or a fallback |
| Implicit child globals (`py_proof_implicit_globals`) | a global lookup of a lambda, generator expression or comprehension is not captured by an emitted enclosing binding; the nearest printed `def` declares it (`py_proof_descendant_globals`) | `implicit child global lookup would bind to an enclosing lexical scope` |
| Parameter names (`py_proof_parameters`) | printed signatures, detached wrappers and sibling groups have pairwise distinct parameter names | `parameter names repeat or are unreadable; the signature has no source spelling` |
| Live handler coverage (`py_proof_code`) | between `PUSH_EXC_INFO` and `POP_EXCEPT` every instruction that can call user code has an exception entry | `instruction inside a live exception handler has no unwind entry` |
| Protected body coverage (`py_proof_code`) | an instruction without an entry does not flow forward back under the same handler | `instruction inside a protected body has no unwind entry` |
| Finally copy coverage (`py_proof_cleanup_coverage`) | the exceptional copy keeps target, `lasti` and depth of its unwind entries | the graph proof declines |
| Class closure reads (`py_proof_class_bindings`) | a class that reads a name through its closure does not bind, delete, annotate or declare it | `class closure read conflicts with a class-local binding of the same name` |

The instructions that may stay outside the exception table inside a live
handler are the ones the installed compilers leave out, measured over the full
standard libraries: `NOP` and `POP_EXCEPT` on every release, unconditional
jumps from 3.12, and `SWAP` and popping conditional jumps on 3.13.

Not modelled: on 3.13 an uninterruptible backward jump in code that has
exception entries is accepted wherever an interruptible one is (the compiler's
jump threading through protected exits is not reproduced), except as a
`FOR_ITER` latch. `test_proof_gaps.py` holds the reviewers' counterexamples and
their unmutated controls.

## Damaged input guards

A damaged or hand-edited pyc must end in a clear error or a fallback, never in
structured source. Job K27 found the gaps with a deterministic generator of
damaged files (`tests/python/damaged_pyc.py`, run by `damaged_run.py` and the
private gate `xxdecompiler.private.python_damaged`) and closed them with the
checks below. They only refuse; every rule is a fact of CPython's marshal
loader or of all installed 3.6 to 3.13 compilers (measured over the standard
libraries at optimization levels 0 and 2), so no compiler-produced object
changes outcome.

| Check | Scope | Condition | Reason text |
|---|---|---|---|
| `xdc_python_loadable` | whole unit | text floats parse, long digits are below 2**15 and normalized, `u`/`t` strings are UTF-8 (surrogates allowed), no NULL inside a container, set items and dict keys are hashable, no slice before 3.14, no object contains itself | `input is not loadable by CPython: ...` |
| `xdc_python_compiler_headers` | whole unit | only the flag bits a compiler sets (never `CO_ITERABLE_COROUTINE`, no `CO_NOFREE` from 3.11); no `f`, `x` or `I` marshal objects (Python 3 writes version 2 or later); module and class bodies take no arguments and have neither `CO_OPTIMIZED` nor `CO_NEWLOCALS`; functions have both; a class body keeps its qualified name (ending in its `co_name`) in constant slot zero; comprehensions take the one positional argument `.0`; every code object carries the module's future flags; from 3.11 `co_qualname` follows the lexical nesting (`.<locals>.` below a function or lambda, `.` below a class body or comprehension, generic parameter scopes transparent) | `input is not compiler output: ...` |
| `py_damaged_code` | code object | a lambda keeps `None` in slot zero (all releases); a `def` keeps its docstring or `None` there (not a 3.12+ type parameter evaluator) | `function docstring slot holds neither a string nor the compiler's reserved None` |
| `py_damaged_end` | code object | the last instruction returns, raises, re-raises or jumps unconditionally | `the last instruction falls off the end of the code` |
| `py_damaged_extended_args` | code object | `EXTENDED_ARG` never precedes an opcode without argument; from 3.10 its leading byte is never zero (3.6 to 3.9 leave one on relaxed jumps) | `EXTENDED_ARG prefix the compiler never writes` |
| `py_damaged_resume` | code object | 3.11 to 3.13: one `RESUME 0` ends the prologue (`MAKE_CELL`, `COPY_FREE_VARS`, `RETURN_GENERATOR`, `POP_TOP`); later ones follow a yield or await | `RESUME does not end the prologue or restarts the code` |
| `py_damaged_entry_locals` | code object | 3.12 and 3.13: a plain `LOAD_FAST` in the entry block names a parameter, a cell or free slot (3.13 builds closures with it) or a local stored before it | `entry block loads an unbound local without LOAD_FAST_CHECK` |
| `py_damaged_constants` | code object | no constant repeats in `co_consts` (3.10+; 3.6 allows every folded kind except singletons, 3.7 to 3.9 folded tuples) | `a constant repeats in co_consts; the compiler allocates one slot per constant` |
| `distinct_names` | code object | `co_names`, local, cell and free names are distinct and are text | `co_names, local, cell or free variable names repeat or are not text` |
| `py_damaged_constant_displays` | code object | 3.9 to 3.13: no `BUILD_LIST`/`BUILD_SET` of three or more directly loaded constants (the compiler folds them into a tuple) | `list or set display of constants that the compiler folds into a tuple` |
| `py_damaged_def_name` | printer | a `def`/`class` statement binds the code's own `co_name` (or its mangled private form) | the definition is not printed |
| `py_damaged_code` (3.13) | code object | a 3.13 docstring holds no lone surrogate (the compiler cleans docstrings and cannot encode one) | `3.13 docstring holds a lone surrogate the compiler cannot produce` |
| `__doc__` store (`regions.c`) | statement | a module or class `__doc__` constant is printed as a docstring only when it is a string | statement shape refused |
| `py_legacy_string` | printer | before 3.12 an f-string expression string has no escapes, so a Latin-1 non-ASCII byte or an encoded surrogate has no spelling | expression not printed |
| `py_damaged_qualname` | creation site | 3.10 `MAKE_FUNCTION` qualified name follows the nesting (short name for a class body) | `creation qualified name does not follow the lexical nesting` |
| `py_damaged_signature` | printer | every annotation names a printed parameter or `return`, keyword-only defaults name keyword-only parameters, no key repeats | the definition is not printed |
| `py_damaged_import`, `py_damaged_dotted` | printer, `IMPORT_NAME` | module names are dotted identifiers (empty only for a relative import), the from-list is `None` for `import a.b` and exactly the printed names (or `("*",)`) for a from-import | the statement is not printed |

Not covered (documented gaps, job K27 report): 18 of the 101,250 generated files still yield
unverified structured objects: a former parameter printed in another local order, hand-edited
loop latches (self-jumps, an async comprehension latch skipping its setup), and constant-slot or
stack differences on 3.6, 3.8, 3.11 to 3.13; a NOP replacing an instruction on 3.6 to 3.9 stays
structured (semantically faithful). Duplicates between strings of different marshal encodings and
between frozensets are not detected. CPython's import accepts header flags 2, so does the library.

## Line layout and tail recoveries (K33)

Some bytecode differs only because the source spanned several lines. The
printer reproduces the layout only where one layout is proven; everything else
keeps its fallback. Proofs live in `src/xxdecompiler_python_tail_k33.c` and
`src/xxdecompiler_python_def_layout.c`.

| Shape | Releases | Proof | Printed layout |
|---|---|---|---|
| Comprehension filter whose rejection edge targets the loop's final backward jump | 3.10, 3.11 | one loop; every filter a plain rejection edge; the unthreaded edges are a proper prefix; the first threaded filter tests a comparison directly (`COMPARE_OP`, `IS_OP`, `CONTAINS_OP` or a None jump) | a line break in front of that filter clause |
| Comprehension filter with a None test | 3.11 | raw None jump to the clause's own `FOR_ITER` (or its final backward jump) | `if x is None` / `if x is not None` |
| OR filter with negated or None-testing terms | 3.10 to 3.13 | every term edge targets the one accept label, the last edge rejects | `not term`, `term is None` inside the `or` chain |
| Uncovered branch after `IS_OP`/`CONTAINS_OP` in an inlined comprehension | 3.13 | operand 0 or 1; every other instruction of the comprehension stays covered by the restore entry | unchanged |
| Rotated `while x is [not] None:` and `while not x:` | 3.11 (None), 3.10 and 3.11 (not) | the existing cloned-exit loop proof with the latch as exact complement of the entry test | `while` |
| `while True:` without a pool slot | 3.10, 3.11 | every constant referenced at or after the loop marker is also referenced before it (the literal was the trailing, trimmed constant) | `while True:` |
| NOP run in front of a folded default or annotation tuple of a def | 3.10 to 3.13 (annotation runs: 3.12, 3.13, and constant annotations without the future import on 3.10, 3.11) | the run ends at the load of a folded tuple and is not longer than its elements; a def statement claims it; a header layout with exactly these NOP counts exists | parameters split over lines (`py_def_layout_plan`) |

A recorded NOP that no def statement claims refuses the code object with
`NOP interleaves pending expression effects`. Not modelled: a def without
decorators whose default NOPs were already printed as `pass` statements and
whose annotations need the defaulted parameters on later lines; multi-line OR
filters; nested comprehension loops with unthreaded edges; a `return` whose
value ends on another line inside a `with`. `tests/python/test_tail_k33.py`
holds the mutated counterexamples, their controls and the `tail_k33` fixtures.

## I4 integration admission

Every modern recovery entry, including implicit comprehension children and
both 3.14 annotation protocols, passes `py_input_proof`. This runs the damaged
input and whole-code proofs and retains refusal state across recovery retries.
A damaged ancestor cannot supply trusted detached creation sites. Python 2.7
passes the shared entry checks and its release-local pool, scope and jump
proofs; modern header assumptions are not applied to its class bodies.
Python 3.14 uses its explicit docstring flag rather than a reserved slot zero.

A None test cannot consume an erased `TO_BOOL` or a Boolean-converting
comparison. This producer/consumer check is shared by protected predicates and
conditional values. Protected loop decisions and positive comparison stubs
retain their release gates. With-body gaps require the rotated latch's test
and transfer provenance; arbitrary uncovered forward jumps remain refused.

Conditional-value probes have independent prior statement lists and cloned
pending expression graphs, preserving alias identities. Their finish pass is
disabled during probing. Value and constant-allocation statement markers use
different bits, and allocation retries honor explicit None returns. Private
forward graph contraction is work-charged and cannot introduce a backward or
external entry edge. Its reachability bitmap is arena-backed.

Comprehension shared-latch layout uses the 3.10/3.11 line-placement proof and
the separate 3.12 proof. Python 3.13 has no shared-latch spelling; its ordinary
None filters remain supported. Negating identity/member comparisons declines
when it would change opcode history. A manager exit that already emits the
pending return's protected NOP must not also print that NOP as `pass`.

`test_i4_review.py` checks the review mutations and compiler controls under
3.10-3.14. `test_python_i4_review.c` checks marker ownership, probe finish
isolation, producer/consumer admission and release boundaries directly.
Fixtures and generated output are compiled only. See `reports/I4.md` for the
per-object preservation audits and exact gate results.

## Snapshot regeneration

Run `tests/python/regenerate_snapshots.py` with the matching interpreter, a native
source driver, a work folder and `--update-snapshots`. Repeat for each matching Python 3.6 through 3.14 interpreter, using sibling
work folders named `py36` through `py314`. Python 2.7 uses
`make_py27_fixtures.py` with its matching interpreter and the console.

The tool generates native expectations from compiled fixture data or original
fixture sources, verifies their code-object outcomes, and checks changed
presentations against available finished-lane drivers. It regenerates linked
compatibility presentations together and records per-case input, source and
reference hashes. It refuses to write a case with a mismatch or lost reference
credit. Inline synthetic presentations remain owned by their existing writers;
the summary lists every unmapped case explicitly.

After all selected release summaries pass, use `--refresh-manifests` with their parent work
folder. This regenerates compatibility hashes and the own/upstream inventories
through the project inventory function. The pinned upstream coverage baselines
are separate and are not changed by this command.

Use the existing `test_shapes.py`, `test_release_syntax.py` and `test_releases.py`
snapshot writers for their inline cases. Then run the complete library suite
with execution roundtrips excluded, the console and xxbyte suites, both upstream
gates and the structured-policy gate. Legacy output syntax checks and native
equivalence checks remain distinct: unknown original compiler settings receive
no equivalence credit.


## I3 release integration

The 2.7 adapter owns recovery and optimizer history. Its bounded bridge sends
literals and print, exec and raise statements to the shared 2.7 printers.
UNARY_CONVERT enters the shared printer as PE_UNARY, with the backquote operator.
Rendered bridge operands are private expressions produced by the adapter, never
untrusted input strings. Signatures require distinct parameter names.

Legacy assertions have one protocol owner: the incoming-edge proof in
legacy_protocols and the statement lifting in legacy_assert. The old blanket
shared-edge refusal no longer runs before that proof. A retained 3.6
value-preserving assertion jump remains a named refusal. Boolean checks on an
implicit child use that child's instruction ownership; only its outer iterable
is checked in the enclosing scope. Inverted identity and membership comparisons
retain their compiler spelling.

The unprotected SETUP_LOOP else scanner declines protected code, whose
POP_BLOCK pairs are owned by the legacy block-stack adapter. Physical literal
returns before handler dispatch belong inside the try suite. A handler latch
that may instead be a threaded else exit is refused when its explicit continue
cleanup is absent. On 3.9, a manager whose normal and suppression exits share a
proven natural-loop backedge consumes that implicit latch once.

Legacy source fallback disassembly retains all annotations on one comment line
per code object. This avoids changing a parent's peephole optimization through
long comment-only line gaps; raw and DIS formatting keep their existing form.
The compact path uses the writer's existing escaping for binary annotations.
The line-layout proof accounts for multiline set displays and checks the address
bytes of co_lnotab, rather than signed line deltas.

Proof guards inspect original LOAD_CLASSDEREF instructions even when a release
adapter lowers them to LOAD_DEREF. The 3.14 docstring flag is checked separately
from the pre-3.14 reserved lambda slot. An impossible child docstring interface
also prevents publication of a structured enclosing module. Recovery on 3.14
still runs the borrow-flag and constant-order models before publication.
The adjacent explicit/natural continue-edge proof covers 3.12-3.14 and retains
the conditional opcode's orientation when both edges reach the loop header.

`test_release_guards.py` runs under 2.7, 3.6-3.9 and 3.14. It checks malformed
metadata, the unmutated controls, protected loops, literal returns, threaded
handlers, manager latches, dense fallback annotations and assertion provenance.
All specimens and outputs are compiled only. Under 3.14 its mutation builder
restores argument-kind bits which CodeType.replace does not preserve.
The unified comparator mutation gate also runs under 3.14: empty position
coverage is rejected, while valid changes to source coordinates are ignored.

Snapshot regeneration understands legacy pyc headers, all fixture source folder
names and the I2 plus K18/K20/K22/K23/K24/K25/K26/K28 reference drivers. A changed
snapshot must pass strict comparison and retain every available reference
credit before the tool writes it. Inline writers keep their own synthetic
snapshots. No upstream coverage baseline is refreshed by regeneration.

## I3 review proof guards

Hand-built bytecode must satisfy the source proofs before it can be published
as structured. The strict comparator remains an independent test oracle.

- Local cells require a surviving binding and capture, including cells appended
  after the legacy fast-local table. A direct class-body dereference is refused
  when the source name would introduce class-namespace lookup.
- Legacy starred calls retain their sole positional star. The 3.6 literal-width
  admission scans the complete vector for folded tuples before truncating its
  width estimate. Protected loop-else shapes without a paired source boundary
  fall back. Equal negative constants appended by the 3.6 peephole pass remain
  distinct from unproven duplicate source-constant slots.
- Future flags must agree with the emitted context and child creation sites.
  The pre-3.8 future-flag range is four bits lower; in 3.6 generator_stop is
  0x80000. Detached future preludes use the correct release range.
- Python 2.7 statements cannot cross unrelated pending expressions. Name/global
  access kinds, import levels/fromlists/targets, class prologues and private
  mangling contexts are checked before publication. Power operands retain their
  own parentheses. BUILD_SLICE 2 is allowed inside a multidimensional subscript;
  its standalone spelling would select the different legacy slice protocol.
- The 2.7 constant proof checks source first-use/deduplication order separately
  from per-display peephole appends. Its optimizer-state proof includes the full
  unfolded code-size cutoff and line-table history. Literal pools beyond the
  proven 16-bit index range retain a named fallback.
- A 3.14 dictionary-backed bare name requires an annotation scope whose class
  dictionary comes from its lexical class owner, optionally through proven
  compiler parameter scopes. Annotation recovery validates the private guard
  argument and constant, forbids use of that argument in annotations, and runs
  the scope-order and borrow proofs. Compiler-created unused class-dictionary
  captures are admitted only with that namespace provenance.
  Helper flags must match the target's lexical context and module future flags;
  an impossible helper interface withdraws the unit's structured credit.
- NOT_TAKEN requires its compiler placement immediately after a conditional,
  or after END_SEND in a completely proven async-iteration protocol. Ordinary
  await/yield-from tails cannot carry that marker. Every conditional and proven
  async-iteration edge requires its marker. Duplicate/orphan markers and
  jumps entering markers are refused. Annotation publication follows the final
  publication state of its owner.

`test_review_gaps.py` covers the review witnesses and adjacent controls on 2.7,
3.6-3.9, 3.11 and 3.14 without executing any specimen or generated source.
