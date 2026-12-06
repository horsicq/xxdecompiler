# K71: terminal protected continuations and iterator returns

K71 keeps the existing original-input admission, source history, scope order,
clone spelling, exception-table proof and legacy block-stack proof. It does not
rewrite instructions or add state to `py_code` or `py_source`. The new private
implementation is in `xxdecompiler_python_k71.c`, `xxdecompiler_python_k71_tail.c`
and `xxdecompiler_python_k71.h`.

## Separate physical spans

A normal `else` may return one expression while a falling unnamed handler
restores its exception state and then evaluates a different terminal
continuation. The continuation has a physical instruction span in the handler
area. Its length is not a length to subtract from the normal else.

`py_exception_region` now retains two counts: the logical common continuation
and the suffix actually copied in the normal span. The new separate-span case
sets the latter to zero. Other layouts keep the existing recovery path.

The separate-span proof requires an optimized ordinary function on 3.11-3.14,
zero expression/protected base, no generator, manager, exception group or named
handler, and an exact `POP_EXCEPT` immediately before the handler continuation.
The handler tail is straight and ends in a raw compiler return. The normal
span is a bounded forward DAG whose every path returns or raises. Forward
decisions and jumps must retain their exact raw spelling, flags, original
target offset and normalized boundary. Evaluations and exits are recovered by
the existing statement and expression machinery.

Neither span may be covered by an exception entry or entered by an outside
ordinary or exceptional edge. Internal normal-span edges are retained. The
complete final exception-table projection still decides source coverage. A
literal or effectful handler return that is not proven to be a continuation
keeps its existing interpretation.

Limits are 512 normalized instructions per span, 1,024 exception entries and
32,768 instructions per candidate code object. Every scan consumes the shared
work budget. The normal DAG uses a fixed 512-byte local bitmap and no recursive
walk or new allocation.

## Iterator return and terminal marker

On 3.11-3.13, an optimized function can return a computed value after leaving a
try inside a synchronous for loop. The existing loop/handler model must already
prove the loop. The new return proof checks the raw
`SWAP 2; POP_TOP; RETURN_VALUE`, its operands and flags, and the original stack
depth of two: one iterator and one value. The original loop header dominates
the return, a prepared depth-one try belongs to that loop, and no table entry
or outside jump can enter or cover the cleanup triple. Nested iterator bases,
managers, generators and exception groups decline.

A false decision entering a shared backward latch can need a source `pass`
after its returning if suite to preserve the compiler's branch orientation.
The marker proof uses the existing for-body marker mechanism. It requires the
exact terminal cleanup at that latch and repeats the iterator-return proof.
An inexact candidate is a refusal, not permission to print an unproven marker.
The recursive recovery frame gains only a scalar dispatch result.

## Shared raw operand admission

The existing per-instruction pass in `py_proof_code` calls `py_k71_input_op`.
On 3.11-3.13, raw `POP_EXCEPT`, `POP_TOP` and `RETURN_VALUE` must have zero in
their compiler-unused operand byte. This check also covers retries and private
views through shared admission. It prevents another recovery path from
accepting a changed raw spelling after a K71 local proof declines it. Raw
output and the strict comparator are unchanged.

## Compile-only tests

`test_k71.py` compiles the original MIT sources in `k71/src`, tests optimization
0/1/2 and lexical nesting, and checks each structured object with the unchanged
`compare_code.py --unit-report` CLI. New snapshots are confined to
`k71/expected/py310` through `py314`.

The one-fact cases change stack metadata, function flags, unused slots, checked
parameter loads, cleanup operands, unwind copies and reraises, return spelling,
jump kind, incoming edges and every applicable table entry's start, end,
target, depth and lasti.
Malformed input may fail validation with a reason; it receives no structured
credit. The normal-span limit is checked at exactly 511, 512 and 513 normalized
instructions. Existing controls whose recovery predates K71 remain controls;
the new-path refusal banks follow the retained before/after fixture attribution.

A broader handler-latch model was withdrawn after an original 3.11 compiler
control failed the strict comparator. That model is not registered or shipped.
K71 does not claim general protected-loop, finally-copy or pending-exit recovery.
