# CPython structured source

SOURCE is a library backend beside the unchanged legacy raw backend. It uses
no interpreter at runtime. Version 1 public API layouts are unchanged.

Explicit release rows cover CPython 3.10, 3.11, 3.12 and 3.13. They share named
semantic operations, retain raw origins and meaningful operand flags, expand
RETURN_CONST and split 3.13 local super-instructions. Calls are folded with
stack identities, including 3.10 CALL_FUNCTION/KW/METHOD, 3.11 PRECALL/KW_NAMES
and 3.13 CALL_KW and SET_FUNCTION_ATTRIBUTE. Legacy local/cell/free tables have
an internal virtual locals-plus view. Public xxbyte metadata is not modified.

Normal-flow dominators, post-dominators, natural loops and reducibility
constrain recovery. Modern exception entries remain separate. Legacy protected
block stacks, synchronous try/except and comprehension restoration are recovered
through bounded [exception protocols](PYTHON_EXCEPTIONS.md). Finally, with and
suspension protocols remain named fallbacks. The graph limit is
512 blocks; arena, stack, depth, instruction, output and work caps remain explicit.

Region and expression recovery cooperate on supported if/else, for and while
shapes, loop else, break, continue, boolean and conditional values, walrus
assignments and chained comparisons. The middle operand of a chained comparison
prints once. A source while continue must reevaluate its condition. Edge
annotations retain proven latches, continues, breaks, threaded joins and
identical cloned exits. Unknown shapes fall back.

Generator protocols have a separate bounded recognizer on 3.10-3.13. It checks
GEN_START or RETURN_GENERATOR creation, yield/resume pairs, YIELD_FROM or SEND
delegation, and await conversion. On 3.12-3.13 it removes only the exact
StopIteration-error wrapper and suspension CLEANUP_THROW handlers. The original
instruction origins survive; removed machinery still receives instruction
claims. A private graph view omits these proven exception entries, while the
stack pass checks suspension prefixes, handler depths and the original maximum
stack size. General entries retain their original order and pass through the
same exceptional graph, handler dataflow and exact entry claims as ordinary
functions. This supports try/except in generators and coroutines, including
the inline CLEANUP_THROW/END_SEND shape inside handlers. CPython 3.12 suspension
depths must agree with the recovered protected suites; returns must restore
the complete handler and value stack.

Yield statements and values, yield from, await and async definitions share the
ordinary expression/statement recovery. A single proven erased yield block can
preserve generator flags and dead references needed by closure bindings.
Child-code generator expressions retain creation sites,
outer iterable evaluation, closures, nested for clauses, filters and unpacking.
Identical code constants at separate generator-expression creation sites have
separate source identities while preserving shared values inside each expression.
Comprehensions work inside generator and coroutine bodies. Generator expressions
and comprehensions can nest in either direction, retaining child scopes, saved
locals and separate expression identities at repeated creation sites.
Async iteration, async context managers, child and inlined asynchronous
comprehensions, and asynchronous generator expressions have bounded recovery
on 3.10-3.13. Their iterator prefixes, suspension wrappers and exact cleanup
entries are checked before compiler machinery is removed.
Line-dependent shared filter latches and wrapper gaps around ordinary loop
jumps remain named refusals when the printer cannot preserve their shape.

Names, attributes, slices, calls, displays, f-strings, assignments, unpacking,
augmented targets, deletion, returns, raises, assertions, imports, declarations
and creation-site definitions retain the P3 contracts. Constants have typed
representability checks. Folded tuples and frozenset membership are contextual.
Source traversal must preserve global/local table order and the proven constant
order in regions. Metadata-only locals can be reproduced at one unambiguous
dead block. Other optimizer history is refused.

Bounded match protocols and PEP 695 annotation scopes are described in
[Match statements and PEP 695 scopes](PYTHON_MATCH_TYPES.md), with their checked
releases, protocol limits and remaining fallbacks.

Definitions preserve defaults, keyword-only defaults, annotations, decorators,
bases, keywords, parameter kinds and proven closure names. 3.13 class plumbing
is removed only after shape checks. Static-attribute metadata is retained when
a method falls back. Private attribute spelling is restored in its class scope.
Class first-line integers shared with user constants are conservatively refused;
printing avoids creating new such aliases.

Publication is per body. Recoverable parents retain source around unrecoverable
children. Actual def/class/lambda creation sites include marked, parseable
fallback bodies and annotated disassembly. Stub dead loads preserve proven
closure interfaces; generator and async flags are retained. Body printing is
transactional. The reverse direction also holds: when a body falls back, a child
that is structured on its own is printed detached inside the fallback (a real
def/class with its own parameters and body), with the creation-site facts only
the parent owns (defaults, annotations, decorators, bases) marked unknown rather
than invented. A detached child is printed only when its closure interface is
reproduced by the enclosing fallback (every free variable is also a free
variable of the parent), when it is not a PEP 695 annotation scope, and when its
bytecode does not depend on a module-global import binding; otherwise it stays
opaque. Children still hidden by an opaque body receive no structured credit.

Complete means every code object was published as structured. Incomplete SOURCE
is not an equivalent module; the library never calls it verified. The independent
compile-only comparator can verify structured parts with an explicit unit report.
Fallback code constants are opaque at their exact slots, their interfaces remain
checked, and parent creation instructions and other constants stay strict. A
detached structured child of an opaque body is matched by qualified name and
compared strictly as its own definition; anything the parent owns stays out of
scope. Incomplete modules stay incomplete. See the verification tools README.

Opaque intermediate functions and classes can retain independently structured
children recursively. Detached definitions use code-owned names and parameters;
comments mark defaults, annotations, decorators and bases as unknown. A lambda
can be printed as a lambda expression. Comprehensions that need an unknown
iteration/creation protocol stay opaque. No detached body is verified at runtime.
The strict comparator compiles the entire printed scope and compares each
credited child, including its constants, closure layout and exception table.
Missing children and mismatches revoke credit. Opaque wrappers earn none.

Detachment conservatively refuses ambiguous sibling names, missing parent cell
bindings, annotation/type scopes, import-dependent attribute calls, super lookups
whose binding context was omitted, and protected-body exit/marker histories.
Those restrictions also apply to children printed inside a detached definition.
Ordinary creation sites in recovered parents keep their existing checks.
The xxdecompiler_decompile_python_code API first proves which enclosing bodies
actually print. A structured parent supplies the selected object's real
creation site, including defaults, annotations, decorators and class bases.
Enclosing definitions or the unit source are retained when needed for qualified
names, closure cells, private mangling or compiler binding context. Context
bodies receive no selection credit. Only an opaque parent requires detached
rules and unknown creation facts. Printing and the parent proof share bounded
work and output budgets; an unrepresentable site remains a named fallback.

Cleanup recovery retains pending normal, return, exception and loop exits.
Straight finally suites, nested finally and proven try/except/finally forms
merge exact copies through a retained source/copy map. Context managers check
entry acquisition, normal exit calls, exception suppression and saved-state
restoration; nested managers retain acquisition and cleanup order. The original
graphs still validate raw cleanup stacks, including typed with-exit slots.
Out-of-line cleanup entries do not extend an enclosing source try suite over
unprotected normal continuations.

Coverage is bounded template coverage, not every spelling of P3 through P9.
Branching finally suites, some context-manager break/continue exits, mixed
protected continuations and line-dependent exception-table gaps remain named
fallbacks. The loader-shaped input in p8 verifies with every installed release.
Unproven joins, folded leading blocks without loop provenance, unreachable
compiler blocks, some cloned exits, complex future annotations, Unicode
identifier normalization, ambiguous constant history and later protocols remain
named refusals. Instruction accounting checks completeness; independent
recompilation supplies equivalence evidence.

Release adapters also cover CPython 3.6-3.9 and 3.14, including immediate
integers and bounded template-string presentation. These releases are **not
checked** against matching interpreters. See [release coverage](python.md).

The integrated dispatcher retains match/type, group, cleanup and suspension
claims together. Private async and release-split flags are disjoint. Statement
allocation initializes finalbody before any protocol uses it. Scope checks
retain explicit global reads across enclosing bindings, implicit class cells
for super (including a local super), and 3.13 closure loads through LOAD_FAST.
Unproven metadata-only free names remain fallbacks. The final cross-feature
gate compiles the loader and combined protocols through ZIP, PYZ, CArchive and
directory mode. Measured outcomes and remaining refusals are in python.md.
# Python expression presentation

Structured expressions use the Python grammar precedence table, preserving
operand grouping, comparison chains and the asymmetric binding of power and
unary operators. Calls, attributes and subscriptions omit redundant grouping.
Integer attribute bases remain enclosed, and tuples remain enclosed inside
expressions. Nonempty tuples can be bare in assignments and returns. A sole
generator argument uses the call's parentheses. Named expressions and yields
retain grouping where needed; comprehensions use their more restrictive grammar.

Terminal `return None` can be omitted for ordinary functions on CPython
3.10 through 3.13 when the recovered terminal tree preserves the compiler's
return layout. Shared returns, threaded tests, assertions, protected protocols,
loops, generators and coroutines retain explicit spelling. Older nested branches
also keep explicit returns. These conservative rules are checked by the unchanged
strict comparator; they do not claim runtime equivalence as bytecode equality.

A recovered `if` whose else suite is exactly one further `if` prints as a flat
`elif` chain. The shared suite printer applies this in every enclosing context.
Extra statements, markers and unknown statement flags keep an explicit else
suite. No comment is emitted before an if header; fallback and detached
definition comments inside its body stay inside that body after flattening.
Logical depth and work limits still apply to the original chain. Line and
position tables can differ; the unchanged comparator excludes those fields
while checking instructions, exception tables, constants and scope metadata.

Cleanup copies retain their pending exits and instruction ownership. Straight
finally suites compare semantic operations in order, while suspension machinery
is skipped only after the generator recognizer has validated it. Protected
fragments can reconnect across that machinery. A suite whose protected paths
all raise can use its exceptional copy without inventing a normal copy.

Context recovery also checks empty branch exits, saved values passing through
enclosing managers, and normal/suppressed exits to the same natural loop.
At most four jump stubs are followed, with cycles refused. Multiple context
items retain a shared header when the suppression-join marker proves that
layout. Branching cleanup, unresolved handler continuations, deeper acquisition
chains and ambiguous protected markers remain explicit per-body fallbacks.

The integrated recovery keeps assertion tests in their assertion protocol,
claims identical normal and handler continuation copies, and distinguishes
handler backedges from normal-flow loop exits. A for-body continue cannot
replace a compiler latch across a proven exception-table gap. Branches with
unprotected variable-return copies remain fallbacks until their continuation
placement is proven. Real creation-site selections retain their enclosing
bindings when detached-only call spelling would otherwise be needed.



### Compiler table allocation history

The installed-release source proof distinguishes source traversal from
physical instruction order. A later constant reference can pass preflight
only when complete recovered-source table order is subsequently checked.
Omitted slice bounds, delegation None operands and BUILD_CONST_KEY_MAP key
tuples have explicit allocation visitors. An explicit None slice step is
retained so that BUILD_SLICE keeps its original operand count.

On 3.10/3.11, retained scalar constants can be represented by folded constant
conditional expressions with the same live value. This proof accepts None,
booleans and signed 64-bit integer conditions, with at most 32 retained
conditions per insertion and the existing node, work, recursion and output
budgets. The unused arm reuses its condition's literal, introducing no new
pool entry. Every admitted retained slot must be visited by the final proof.
Metadata-only local padding and other constant kinds remain separate proofs.
On 3.12/3.13, late-folded literal returns retain RETURN_VALUE through a folded
conditional spelling instead of becoming RETURN_CONST.

The established table visitor remains the preservation path. More detailed
allocation is attempted for prior refusals and newly admitted histories.
Table order alone does not establish protected continuation or cleanup
placement. Unproven protected None exits, loop continuation NOPs and inlined
comprehension continuations retain named fallbacks. Public API and raw output
are unchanged; correctness credit still comes from matching-interpreter
compilation and the unchanged strict comparator.


Retained-history preflight and allocation alternatives each use at most
262144 steps and one quarter of the remaining unit work budget. Publication
shape checks use at most 65536 steps under the same reservation rule. Actual
consumed work is charged to the unit. A declined optional parent does not
spend the remaining budget needed by independently recoverable children.
Reference and backedge facts are cached per code object; the established
terminal-handler proof retains its original eligibility.


Simple module/class annotation stores allocate their target-name key after
the annotation value. Future annotation values are retained strings rather
than runtime name reads. The table proof records both slots, rejects an
ambiguous duplicate key slot, and keeps normal identifier validation.
New folded returns from ordinary functions and lambdas also require a
representable reserved docstring slot; internal compiler scopes retain
their separate protocols.

Discarded scalar LOAD_CONST/POP_TOP statements use a folded conditional
whose condition and arms reuse the same literal. Bare literal statements
would be elided by the compiler. This spelling is proven for the installed
3.10/3.11 compilers and false scalar conditions on 3.12/3.13; other discarded
constant shapes keep a named fallback. No new constant slot is introduced.

Expression item arrays grow geometrically within the existing node, allocation
and work limits. A bounded sorted object-handle index preserves the original
first-use and unused-slot proofs without repeated full constant-pool scans.
Large displays retain the global operation bound. Exhaustion still refuses
recovery; these changes do not raise public limits or relax table-order checks.

Class prologues retain exact lexical qualified names, including the 3.10
creation operand and optimized-function scopes. Negated/None assertions retain
the assertion protocol. Parallel assignments preserve identities and store
permutations. Multi-target inlined comprehensions restore normal-path saves in
the proven stack order. Slice arity and dictionary key-tuple allocation
participate in constant-order validation. Empty continue tails on 3.12-3.13
retain their compiler test orientation.

Detached root-level anonymous siblings retain opaque placeholders when needed
to preserve child ordinals. On 3.11-3.12 a failed module can retain a bounded,
unprotected prefix of proven simple absolute imports when a recovered function
requires that binding for a fused call. The module remains explicitly opaque.
Unproven import symbols, unfactored shared exit suffixes, protected parallel
unpacking and newly exposed protected dictionary/cleanup histories
retain precise fallbacks. Public API and strict comparator are unchanged.

Failed print attempts restore the value-identity ledger and child publication
state to their entry checkpoint. The bounded geometric undo log preserves
marks consumed before that checkpoint; it does not duplicate evaluation or
copy the complete bitmap for each nested definition. A recovered child can
therefore survive a later literal/signature failure in its parent.
Detached 3.11/3.12 fused NULL attribute calls can retain the compiler's module
import symbol flag through an explicitly dead import in the opaque parent.
Only a direct import store in the validated raw module establishes this flag.
Star imports, rebinding, deletion and protected imports do not erase it. The
dead statement asserts no runtime module value and gives the parent no credit.
Other plain attribute calls, including unspecialized super calls, reuse an
already visited None, docstring or class qualification constant for folding.
Reference-free closure metadata in a named lexical function is reproduced by
a nonlocal directive after validating its enclosing cell or free binding.
Unproven protected None-return copies retain a named fallback.

The integrated proof order, unified opaque prelude, implicit-child retry and
loop-tail ownership contracts are documented in [PYTHON_INTEGRATION.md](PYTHON_INTEGRATION.md).



### Exception and cleanup tail provenance (CPython 3.10 to 3.13)

Cleanup eligibility uses the validated body, exceptional dispatch and recorded copy spans. An out-of-line handler in the physical gap between another cleanup's normal body and dispatch does not inherit that cleanup's pending state. Bare handlers still need exact restore ownership and proven natural-loop exits. A newly eligible bare handler refuses unprotected effectful gaps and ambiguous nested-finally else markers.

Equal unprotected expression-return copies can be factored after a try only when their stack effects, instructions, operands, protection and single entries match. The proof admits at most 64 copies of at most 256 operations. CPython 3.10 alternatives retain their else join when a factored terminal formerly separated the arms. Covered or multiply entered NOP prologues remain closed; uncovered single-entry markers can be printed as pass statements before the try header.

Forward conditional finally graphs are printed from their exceptional effect graph, preserving terminal alternatives. Normal and exceptional copies are matched before removing return/re-raise machinery. A pending return must supply exactly one value below the cleanup. Nested handler graphs, backward cleanup flow, cleanup overrides and unproved continuations retain fallbacks. These are private source-recovery changes; the public API, raw output and comparator are unchanged.

Bare-handler loop recovery currently requires an optimized function scope and proven for headers, with no nested handler dispatch. Module/class loops and while-prologue scheduling retain their prior fallbacks.

The current terminal-copy templates further require one protected conditional in 3.10 or one effectful handler copy. Nested alternatives require a separate logical-join proof and remain refused.

Legacy source recovery preserves the pre-3.8 MAP_ADD value/key evaluation order
and the distinct BUILD_TUPLE_UNPACK_WITH_CALL argument-list protocol. Call-only
tuple unpacking outside a positional expanded-call slot is refused. Empty
BUILD_TUPLE positional arguments on 3.6-3.9 are omitted in keyword-only expanded
calls; an explicitly loaded empty constant tuple keeps its starred spelling.

Single-test legacy assertions retain their special global AssertionError load,
including at module scope. Expanded and keyword exception constructor calls are not
assertion messages. Mixed-polarity shared condition targets, compound legacy
assertions, unproven loop else boundaries, forward latch/continue histories,
protected loop exits and uncertain continuation layouts retain shape-specific
fallbacks. No-break legacy loop else suites preserve their block boundaries.
Literal handler returns retain distinct RETURN_VALUE instructions. A final
try/else return becomes the continuation only when every handler terminates.
Folded tuple calls and displays are expanded only when the earlier constant
pool has a proven first-use order; AST-folded literals retain their spelling.
Unproven tuple histories are refused.

Large set displays on 3.6-3.8 use separate source lines when the original line
table has no extended address delta. A newly introduced address delta 255 can
disable the old compiler's peephole optimization for the whole scope and change
unrelated folded defaults. Inputs that already contain such an address delta
retain the compact spelling. Matching-interpreter recompilation checks both
layouts. These release adapters do not change the public C API or raw output.

Protected compound decisions and silent internal cleanup edges use the bounded transfer proofs described in [PYTHON_PROTECTED_FLOW.md](PYTHON_PROTECTED_FLOW.md). The existing I2fix exception coverage and instruction accounting checks remain active. No public API or ABI changes are introduced.

The 3.6 to 3.9 proofs for inaccessible jumps, 3.6 scalar constant folding, threaded tests and constant-test loops outside protected code are described in [PYTHON_LEGACY_HISTORY.md](PYTHON_LEGACY_HISTORY.md).

Protected terminal for loops and unprotected infinite-loop continuations on CPython 3.11 to 3.13 use the bounded proofs documented in [PYTHON_PROTECTED_LOOPS.md](PYTHON_PROTECTED_LOOPS.md). Existing shared input admission and cleanup guards remain required.

Whole statement runs that no exceptional transfer can observe (outside every protected suite, or uniformly inside one) are offered to the unprotected region proofs on CPython 3.10 to 3.13 as described in [PYTHON_OPEN_SPANS.md](PYTHON_OPEN_SPANS.md). The established protected recovery keeps priority and every declined probe is restored.
Non-raising exits that the exception table leaves behind a try, with or finally suite (the constant return of an arm, a loop latch, the suite-end marker, the exit call behind a try that ends a with suite, the cleanup copy behind a nested try) are assigned to that suite on CPython 3.10 to 3.14 as described in [PYTHON_K52.md](PYTHON_K52.md).
