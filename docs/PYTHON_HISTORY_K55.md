# Python compiler history in K55

These private proofs extend the release adapters. They do not change the public API, raw output, comparator, or original-input admission. Python 2.7 and the matching 3.6-3.9 compilers are local, so their outputs can receive strict verification.

## Live legacy loop prefixes

`py_history55_prefix` admits only iterator identities, owned manager exit slots, and complete saved-exception triples at 3.6/3.7 loop setup and block-pop boundaries. Triples must have distinct identities, one origin, and an exact six-item exception entry at the same prefix depth. The existing block-state solver, typed transfers, incoming edges and recovery protocol remain mandatory. Ordinary pending values and partial saved groups refuse. The typed solver's work budget also pays every new prefix/entry comparison.

## Protected tuple and compiler stack history

Nested scalar tuples are admitted in 3.7 because the AST creates their constant before bytecode generation. On 3.6, the proof replays the original compiler graph with the erased tuple evaluation peaks. Literal identity receives a separate bounded proof because the value comparator does not compare marshal reference sharing. Nonempty tuple fold results cannot alias across constant slots or literal sites. In 3.6 each leaf must retain its earlier canonical scalar pool object (or a proven runtime singleton). New 3.7 AST literal paths reject shared non-singleton nodes; equal distinct scalar nodes remain valid. Compiler-created operand tuples are separated by their exact stack producers, and ambiguous default values keep the old fallback. Identity proof caching includes the operation pointer/count, constant-pool handle and release, so a private view must revalidate.

The bytecode optimizer appends a distinct constant slot for every tuple-fold site; repeated loads cannot borrow one folded slot, including a slot also used by a compiler protocol. The graph walk retains its independent 2**22-step limit and also charges actual work and graph preparation against the unit budget. The extension is capped at 4,096 normalized operations, 256 tuple elements per node and 32 container levels. It excludes erased cleanup views. All loaded operands, constant types, pool history and output representability still pass the ordinary proofs.

A dedicated arena fact marks each newly admitted protected literal as requiring the whole-body line proof. This includes AST-folded 3.7 containers: an unrelated long call on one printed line can disable jump optimization for the whole code object. Original disabled-optimizer layouts remain refused by this extension. The fact uses padding in the existing heap facts and adds no `py_code` field.

The old whole-body 120-unit width cap is replaced, within the stated operation/constant limits, by the existing source-statement line proof. That proof now counts unfolded tuple bytes as well as scalar fold bytes. A printed line that could introduce a 255-byte line-table delta still refuses. The whole expanded compiler unit must also stay below the peephole byte limit; many individually short literal lines cannot evade that check. Unreplayed 3.6 frozensets, large constant pools and unsupported fold histories retain their existing refusals.

Positional default tuples behind keyword defaults, annotations and closure payloads are located by a bounded backward stack walk. The walk cannot cross control flow, block operations, suspension machinery, or split a multiple-result operation. Incoming edges into the payload range refuse. Optional definition attributes containing a callable factory refuse: printing them on one definition line can merge otherwise distinct child code constants. The ordinary MAKE_FUNCTION protocol still decides whether the located value is a default tuple. Even a single folded default must retain its prior scalar pool entry; an empty positional-default tuple has no source spelling. This applies to the simple default protocol as well as optional payloads. Its pre-peephole element peak must agree with the exact compiler stack size. A per-operation arena marker also makes the line proof count the erased compiler loads and tuple build, using the maximum operand width as a conservative bound. Wide headers and original disabled-optimizer layouts stay refused. The accumulator is 64-bit; no recursive frame grows.

A separate 3.7 proof admits a nonempty frozenset only as the immediate operand of an exact membership comparison. It is an AST fold, so no erased bytecode evaluation peak is introduced. The proof checks the release, original operand, raw and normalized comparison kind, element kinds and a 256-element cap. Empty frozensets and other operators refuse. The large direct key tuple in locale remains outside this extension.

## Generator line identity and filters

Sibling generator expressions with distinct original first-line identities and exactly one creation per child are printed with an expression-internal line break. This preserves separation of otherwise equal compiler code constants. Shared creation or common original line identities remain refused. The proof caps sibling identities at 64 and charges traversal and comparisons to the work budget. Printing charges its separate work budget; exhaustion fails the print transaction instead of omitting the required line break.

In 3.6, a retained value-level `not` before a filter jump can belong to a compound `and` filter. Printing two separate `if` clauses enables another peephole fold. Adjacent filters are rejoined only with exact popping false jumps to the same rejection target and the retained raw `UNARY_NOT`. Evaluation order and count are preserved. Other jump kinds retain a named refusal. The strict compiler gate includes the reduced retained-not case and a mutated rejection jump.

## Python 2.7

Statements after an admitted `RAISE_VARARGS` survive in the compiler's basic block. The adapter can retain that suffix when its expression stack is empty and no print or assignment protocol is pending. A suffix after `RETURN_VALUE` keeps the unreachable-history refusal.

A terminal top-level try/except whose handlers all return can have a straight normal continuation followed by a surviving implicit None exit. The implicit exit proves a try/else join. The adapter places that continuation in else and adjusts only synthetic compiler jump predictions. It does not redirect an input instruction. The original full peephole replay must reproduce every original instruction and target.

A comprehension filter containing a retained `not` is joined with its next filter only when both reject to the same iterator continuation. The logical first edge is value-preserving and threads through the final popping jump. Expression ranges and incoming entries are checked. The existing exact peephole replay, stack identity, allocation order, compiler tokens and emission checks remain mandatory.

## Remaining integration boundaries

These changes prove compiler history. More handler, manager, loop and terminal-suite shapes exposed after these proofs belong to the separate control-flow lanes. No recovery frame or `py_code` field is added. Repeated/shared generator line identity, unbounded container expansion, arbitrary dead statements after return, unreplayed scalar/frozenset history and unsupported 2.7 source layouts remain conservative fallbacks.

The compile-only gate is `tests/python/test_k55_history.py`. Original MIT fixture roots are `k55_history` and `k55_py27`. Their inputs and generated outputs are never executed.
