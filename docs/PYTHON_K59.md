# K59: ordinary control flow and table allocation

K59 adds private, bounded adapters. No public API or ABI changes.

`xxdecompiler_python_k59_control.c` recovers the 3.12-3.14 for-loop chain whose
last true comparison jumps over two separate false latches. It requires the
original admitted instruction view, no exception entries, no cleanup or generator,
exact forward/backward jump opcodes and destinations, comparison Boolean flags,
one entry to every operand and the true suite, and the original validated stack
flow. Fast loads must be parameters or monotonic bindings with a dominating store;
checked loads, deletions and closure-object fast slots decline. Fast-load slots
64 and above also decline: those slots use conservative compiler tracking per
block, even for parameters. The slot-63 control and erased checks at slots 64/65
are permanent boundaries. At most 64 chain
operands are recovered. The true suite is acyclic and has its own existing recovery.

`xxdecompiler_python_k59.c` extends terminal source-allocation alternatives to
3.14. A terminal if followed by another terminal suite may attach that suite as
its else. This preserves every execution path. Only terminal None returns the
existing printer will omit are deferred until the end of code generation. Both
raw return instructions and the constant operand are checked. The retry checks
original admission, the full original instruction view, ordinary function flags,
absence of protection/generator/loop machinery, unique constant slots, and use of
every slot after zero. The complete existing source-table visitor still decides
admission. At most 64 statement changes are retained in an arena transaction;
all changes are restored after any refusal or budget failure.

`xxdecompiler_python_k59_folds.c` reconstructs a late positive integer allocation
as `~(-N)`, with N exactly one above the result. Arithmetic is exact, N fits uint32,
and neither N nor -N occurs in the retained table. The result must exceed 255,
so folding retains LOAD_CONST rather than LOAD_SMALL_INT. The source visitor
checks that the new operand can be removed and claims the folded result in the
optimizer suffix. Slot zero is still checked by the established generated-literal
rule. Only a table-order failure naming that slot can trigger the retry. Original
admission, the original instruction view, no protection/generator/class/pattern
scope, unique constants, and use of every slot after zero remain prerequisites.
There are at most 32 attempts, 64 changed expressions, 256 constant slots and
64 traversal levels. Every attempt spends the existing allocation-retry work
budget; failure restores all expressions and the previous late-constant array.

The shared damaged-code and whole-code admission, strict comparator, existing
baseline files and recursive recover_range implementation are unchanged. The
adapters have no names or paths specific to a corpus function.

`tests/python/test_k59.py` compiles original MIT fixtures, compares every structured
object with the unchanged comparator and checks new snapshots only. It also checks
one-fact raw-opcode, operand, flags, target, table-slot and bounds counterexamples.
No fixture or generated source is imported or executed.
