# Exception-table admission

K61 adds a shared, conservative exception-stack proof for Python 3.11 through
3.14. It adds no recovery. The input check is part of `py_proof_code`; the
source check runs at the end of code admission, after source-history, table
order and clone-spelling transformations. A failed check leaves that code
object opaque, including when it is a child or a retried private view.

`xxdecompiler_python_table_proof.c` reads the complete original exception table,
including handler-side entries omitted from protocol graph views. It validates
ordered, non-overlapping intervals, canonical adjacent entries, bounds, raw
branch edges, restoration epilogues and named-handler cleanup. It preserves
original opcode operands when a normalized view erases machinery. Existing
generator and exception-group protocol recognizers remain responsible for their
special suspension and collector edges. The shared input proof additionally
checks the original SEND acquisition, resume, backward and exit intervals,
including instructions erased by those recognizers.

Recovery records source-region identities in `py_source`. The final proof walks
the surviving statements and independent return-expression roots and projects lexical protection onto
the instruction claims. Manager exit copies, handler restoration, inline
comprehension cleanup, literal returns and loop transfers have explicit rules.
An explicit break/continue marker keeps the statement's entry protection;
its final jump uses the loop destination's protection after cleanup.
If an unprotected manager marker instead prints a following continue, the
normal/suppression join must retain that release's raw jump kind and target.
Release-specific empty compiler blocks and terminal branches are checked;
non-raising instructions do not have a general coverage exemption. Source-tail
context is collected after the source-history pass, since moving an else suite
changes the compiler's terminal jump protection.

The scratch owner maps and traversal queues use a temporary arena limited by
the remaining source allocation budget. Region descriptors use the source
arena and a proof serial, so abandoned probes do not become source evidence.
The proof consumes the existing work budget and bounds traversal depth. It
adds no fields to `py_code` and no local code view to `recover_range`.

For Python 3.10 and 3.11, the existing unused-scalar spelling bridge also checks
protected literal returns. A spelling that would turn a literal return into an
evaluated conditional under protection is refused.

The new tests are compile-only. Original fixtures exercise normal and nested
source objects, synchronous and asynchronous managers, ordinary and grouped
handlers, comprehensions, generator delegation and returns. Mutations change
one exception-table field or one checked raw fact. The unchanged strict code
comparator checks every object that remains structured. The native unit test
also exercises work, allocation, truncation and invalid-boundary refusals.

No public API, console option or external compiler dependency is introduced.
The library projects compiler rules from recovered structure; it does not run
an interpreter to validate an input or its printed source.
