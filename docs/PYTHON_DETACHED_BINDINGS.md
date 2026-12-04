# Detached binding provenance

Detached children retain their original scope, but the omitted parent's
statements are still comments and receive no verification credit. Static
binding analysis reads the parent's and module's normalized raw instructions;
it does not require either body to recover.

A module import proof requires one direct `IMPORT_NAME` or `IMPORT_FROM` store
in the unconditional entry prefix, outside protected intervals. Rebinding,
deletion, star imports, enclosing function locals and enclosing global/class
writes reject the proof. A plain `super` call can use the same single-store
proof for an ordinary module assignment. These facts concern compiler symbol
classification; they do not claim that arbitrary Python calls cannot mutate a
module dictionary.

The binding itself is omitted. Where the installed compiler permits it,
`(None or receiver.attribute)(args)` preserves a plain attribute call without
inserting an import. `(None or super()).attribute` preserves an unspecialized
super lookup. The anchor must already be the child's first constant: `None`
uses `or`, and a docstring uses `and` when nonempty or `or` when empty. The
spelling adds no constant or instruction. Every output is checked against the
unchanged strict comparator, including NULL placement, stack size, flags,
constants and exception tables.

On 3.11 and 3.12 an imported call can fuse NULL into `LOAD_GLOBAL`. The folded
spelling emits a separate `PUSH_NULL`. A proven parent import therefore does
not suffice for a faithfully recompilable child under the comment-only rule;
these cases remain explicit fallbacks. Calls with expanded arguments and
legacy keyword calls already retain their plain attribute protocol without
any enclosing binding. Ordinary attribute reads that merely coexist with a
call do not need a binding proof.

Protected children must retain an exact claim for each instruction and each
exception interval in their own recovered protocol. Parent-owned history is
never substituted. A legacy backedge to a leading NOP before SETUP_FINALLY
remains refused because its loop exit is not proven. The eligibility check is separate from exception recovery,
so additional validated protocols can be connected after parallel lanes merge.

The implementation uses the existing work, arena, instruction and traversal
bounds. No public API or raw backend is changed. The new compile-only gates
and snapshots live in `tests/python/bindings`, apart from existing snapshots.
