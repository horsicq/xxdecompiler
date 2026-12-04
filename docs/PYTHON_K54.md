# CPython 3.14 round five

K54 adds internal proofs for ordinary 3.14 code and annotation helpers. The
public API and strict recursive comparator are unchanged. Every attempt admits
the original code through the shared damaged-input and whole-code proofs before
using a private view. Unsupported shapes keep explicit fallbacks.

## Annotation scopes

`xxdecompiler_python_signature314.c` proves the original adjacent annotation and
function creation sites in an opaque parent. It checks unique code loads,
closure order, attachment attribute 16, the final named store and all branch and
exception entries. The helper must have the exact positional-only format
parameter, borrowed format load, comparison against format 2, conditional marker
and unsupported-format raise. Existing annotation recovery proves dictionary
order and the actual annotation expressions. A successful printed signature
credits its helper only through reciprocal owner links. Class helper credit
likewise requires the published owning class and its exact helper link. The
class helper must begin with the exact one-cell `COPY_FREE_VARS` prologue.

The probe restores expression flags, diagnostics and static-attribute accounting
when it declines. It refuses failed direct siblings, whose omitted placeholders
could shift code-child identity. Parent instructions are capped at 32,768,
siblings at 4,096 and the expression rollback log at 8,192 entries. The closure
interface has at most 64 entries. Future-annotation strings reuse K48's canonical
text validation after the helper has proved ownership of the original string.
Conditional class annotations retain the existing explicit boundary.

## Ordinary control and borrowed loads

`xxdecompiler_python_flow314.c` supplies release admission for existing decision,
copied-tail and negated-chain proofs. It excludes exception tables, generators,
uninterruptible latches and unproved Boolean producers. Positive identity and
membership leaves retain their operand and comparison polarity.

A conditional-value tail can retain up to four identical terminal operations.
The proof records its hidden pre-duplication join in the arena. Borrow analysis
uses the second copy's leader only when that conditional survives in the printed
tree; the first arm retains the compiler's duplicated continuation. At most 64
such records are accepted. `xxdecompiler_python_read_lines314.c` offers a second
line plan for conditional expressions, visiting their leaves in printed order.
It caps instructions at 4,096, constants and reads at 512, breaks at 256 and
visits at 16,384. Declined line plans restore their flags. The existing borrow
checker still verifies every original raw borrowed-load flag.

`xxdecompiler_python_while_or314.c` proves flat positive OR and negative
top-tested ordinary loops. It checks the natural interruptible latch, dominance,
loop membership, branch polarity, body entries and common break continuation.
The condition chain has at most 32 tests and recursion is limited to 60.
Protected loops remain outside this proof.

## Detached call contexts

A detached body may retain an actual module import when that module is printed
as structured source. The proof requires the ordinary published root, its
unshadowed linear import prefix, a non-NULL `LOAD_GLOBAL` receiver and the existing
binding-history checks. It does not infer import identity from runtime values.

`xxdecompiler_python_anchor314.c` permits a reusable folded constant around a
plain callee only at an empty statement stack in a straight-line ordinary
function. It checks raw stack effects, fused instruction boundaries, the actual
plain attribute lookup and NULL push, and a single terminal return. Instructions
are capped at 4,096 and the callee at 256. A live evaluation prefix still refuses
this spelling because its folded block boundaries need a separate borrow model.

## Tests and merge boundaries

`tests/python/test_k54.py` compiles original MIT fixtures and mutated bytecode;
it never executes input or generated output. Every claimed structured object
must pass the unchanged strict comparator. New snapshots live under `k54/`.
Mutations cover format metadata and control, closure order, attachment kind,
future text, class format borrowing, copied-value borrowing, None predicates,
identity polarity, uninterruptible latches, multiline live prefixes, import
stores and folded anchors with live prefixes.

K53 owns table order, including 3.14. K52 owns protected shapes. K54 leaves those
retries unchanged. New state is in `py314_state` and the arena; `py_code` has no
new field. Shared hooks and measured release audits are listed in
`reports/K54.md` at the lane root, with evidence under
`private_docs/evidence/python/K54/`.
