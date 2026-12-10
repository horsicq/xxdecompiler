/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K86_H
#define XDC_PYTHON_K86_H
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_compose.h"
/* K86: edited line tables, constant swaps and exception-table edits that were
 * printed as structured source compiling to other code (docs/PYTHON_K86.md).
 *
 * py_k86_marker_pass: 3.11-3.14 try/finally. `pc` is the NOP directly behind
 * the protected body [begin, pc) and in front of the normal finally copy;
 * `last` is the last statement printed for the body. The compiler turns the
 * body's closing POP_BLOCK into a NOP that survives only with a line of its
 * own: it inherits a line only when its block has a single predecessor, and
 * it keeps it only across a block boundary. So, independent of any line:
 *   - two or more entries (jumps aiming at `pc` plus the fall-through) leave
 *     the POP_BLOCK without a line and remove it: a NOP there is a statement
 *     (`pass`, or a `continue` that the finally copy unwinds);
 *   - a single fall-through entry behind a simple statement (no label can
 *     separate its last instruction from the POP_BLOCK) gives the POP_BLOCK
 *     that statement's line in the same block, and it is removed: the NOP is
 *     a statement again.
 * Returns 1 when the NOP must be printed as a statement, 0 when the code is
 * the same with and without it or the structure cannot tell (the caller keeps
 * its line rules), -1 on the work limit. */
int py_k86_marker_pass(py_source *s, const py_code *c, uint32_t begin, uint32_t pc, const py_stmt *last);
/* py_k86_unwind_marker: 3.11-3.14 try/finally `r` (copies recorded). The
 * NOP that survives directly in front of a finally copy (normal exit, or the
 * unwinding of a return, break or continue) is the body's POP_BLOCK: a
 * statement marker in front of it is removed into it, and the compiler gives
 * it the handler outside the try. A NOP there that the try's own handler
 * protects is not compiler output; printed, it moves out of the range or into
 * another statement. Refused with a reason (false); true otherwise. */
struct py_cleanup_region;
bool py_k86_unwind_marker(py_source *s, py_code *c, const struct py_cleanup_region *r);
/* py_k86_copy_return: 3.11 try/finally `r`. The 3.11 compiler copies an exit
 * block into the code that falls into it only when the block has no line:
 * the function's implicit `return None`. A return statement behind the try
 * statement stays behind a JUMP_FORWARD. A LOAD_CONST/RETURN_VALUE of any
 * other constant that the normal finally copy falls into (and that no
 * statement of the body owns: not r->return_constant) is not compiler output.
 * Refused with a reason (false); true otherwise. */
bool py_k86_copy_return(py_source *s, py_code *c, const struct py_cleanup_region *r);
/* py_k86_input_op: input proof of one instruction (py_proof_code). The 3.14
 * code generator turns every LOAD_CONST of an int in [0, 256) into
 * LOAD_SMALL_INT (no such LOAD_CONST in the 3.14 standard library); a
 * constant swap that loads one with LOAD_CONST is printed as a literal that
 * recompiles to LOAD_SMALL_INT. Refused with a reason (false); true otherwise. */
bool py_k86_input_op(py_source *s, const py_code *c, uint32_t pc);
/* py_k86_not_taken: 3.14 exception table (py_exception_entries). A NOT_TAKEN
 * marker cannot raise and normalization aliases it away, so a handler of its
 * own vanishes from the graph. Behind a branch without a handler the 3.14
 * assembler gives the marker no handler, or the handler of an enclosing try
 * statement (a PUSH_EXC_INFO target, in finally copies; the only forms in the
 * 3.14 standard library). Any other handler there (an inlined comprehension's
 * cleanup, for instance) is not compiler output: false with a reason. */
bool py_k86_not_taken(const xxbyte_python_code_view *v, const py_norm *n, xxdecompiler_unit_code_result *r);
/* py_k86_cloned_exit: a for body's iterator discard at `pc` followed by the
 * exit code [pc + 1, finish] that the region takes for a copy of the code
 * behind the loop (a `break`). The 3.11 compiler copies an exit block only
 * when it has no line: the function's implicit `return None`. Any other copy
 * (a literal return of another constant, a raise) on 3.11 is an in-body
 * statement or not compiler output: false with a reason. Other releases: true. */
bool py_k86_cloned_exit(py_source *s, py_code *c, uint32_t pc, uint32_t finish);
/* py_k86_finally_join310: 3.10 try/finally whose body [begin, body_end) ends
 * at the POP_BLOCK join and carries no line at all (F1's py_f1_finally_pass
 * returned 0). When two or more unconditional entries (jumps plus the
 * fall-through) share that join and the code behind it runs into a return,
 * the join had a line: the compiler copies a line-less join that runs into a
 * return once per entry. 1: the body ends with a `pass` (printing it
 * reproduces the code), 0: nothing to tell, -1: work limit. */
int py_k86_finally_join310(py_source *s, const py_code *c, uint32_t begin, uint32_t body_end);
/* py_k86_pool_elements: constant pool of a code object (3.6-3.14; called at
 * the end of py_shape_pool). The pool proof counts every element of a loaded
 * tuple or frozenset as used, but a printed source keeps no constant that no
 * instruction loads. A slot that only such elements name (no load of its own)
 * is compiler history only where the compiler leaves it: 3.7-3.11 fold a
 * container after code generation added its elements, so the element slot
 * precedes a loaded container that holds it; 3.12-3.14 remove unused
 * constants but slot zero, which the first constant a code object adds
 * takes even as the first element of a tuple folded later (a default
 * `def f(a=1)`; work/K86/probe/slot0.py). Probed on each release's
 * standard library (work/K86/probe/elemorder.py: 0 exceptions on 3.7-3.14). On 3.6-3.9 the fold that leaves element slots appends a fresh
 * slot per fold, so only a container slot loaded by exactly one instruction
 * owns them. On 3.6 the peephole pass also folds unary and binary
 * operations, whose operands stay behind: only a string or bytes slot
 * (outside slot zero) with no such owner is judged there. Otherwise false
 * with a reason. */
bool py_k86_pool_elements(py_source *s, py_code *c);
/* py_k86_else_zone: 3.11 exception table (py_exception_entries). 3.11 lays a
 * try statement out as body, else suite, handlers, and code after the
 * statement behind the handlers, so the code between the end of a handler's
 * protected range and the handler (PUSH_EXC_INFO) is entered only through the
 * body. A jump from outside [first protected instruction, handler) into that
 * zone is not compiler output (0 of 3,336 try statements in the 3.11 standard
 * library; work/K86/probe/elsezone.py): false with a reason. The loop visits
 * every instruction once per handler, bounded by the admitted input sizes. */
bool py_k86_else_zone(const xxbyte_python_code_view *v, const py_norm *n, const py_exception *entries, size_t count,
    xxdecompiler_unit_code_result *r);
/* py_k86_latch311: 3.11 for latch at `pc` (a JUMP_BACKWARD to the header).
 * The compiler gives its implicit latch no line; a latch that the body falls
 * into, that a conditional jump also enters and that has a line of its own
 * (not the line of the instruction before it) is a statement: 23 `continue`
 * and one `pass` (compiled alike) among such latches of the 3.11 standard
 * library outside comprehensions, the other 529 have no line
 * (work/K86/probe/latch311.py). 1: print `continue`, 0: nothing to tell,
 * -1: work limit. Comprehensions and generator expressions are left out. */
int py_k86_latch311(py_source *s, const py_code *c, uint32_t pc);
/* py_k86_entry_resume: 3.11-3.14 raw exception table. The compiler emits the
 * code object's first RESUME (behind the closure/generator prologue) before
 * any protected instruction, so no entry starts at or before it: false with
 * a reason otherwise. Exception: from 3.12 a generator, coroutine or async
 * generator body, RESUME included, sits in one depth-0 lasti entry (the
 * StopIteration conversion handler; 705/735/790 such code objects in the
 * 3.12/3.13/3.14 standard library, 0 in 3.11, work/K86/probe/resume.py). */
bool py_k86_entry_resume(const xxbyte_python_code_view *v, xxdecompiler_unit_code_result *r);
/* py_k86_exit_copy310: 3.10 extends a block ending in an unconditional jump
 * with a copy of the jump's target when that target is an exit block of at
 * most four instructions. An unconditional jump to a straight run of at most
 * four instructions ending in RETURN_VALUE (no other entry inside) is
 * therefore not compiler output, except a run returning None (the implicit
 * return in its own block: 5 jumps in the 3.10 standard library; 0 for any
 * other value, work/K86/probe/exitcopy.py). 3.12 does the same: no jump
 * reaches a run of at most four instructions ending in RETURN_CONST of a
 * value other than None (0 in its standard library; probe/exitcopy2.py).
 * 3.13 is left out: F1 verifies edits of tests/python/binding_tail whose
 * printed source compiles to such a jump. On 3.7-3.9 (when the
 * peephole pass runs: lnotab without a 255 byte, code <= 32700 bytes) a
 * LOAD_CONST of a true constant directly followed by POP_JUMP_IF_FALSE in
 * the same basic block is deleted, so it is not compiler output either. On
 * 3.6 a negative number is a peephole fold given a fresh slot per use: a
 * negative slot loaded twice is refused (0 of 1298, work/K86/probe/p36.py).
 * Also on 3.6 a call's keyword names, constant map keys or a fromlist tuple
 * is added at its load, so a True/False slot below it is already used then.
 * False with a reason. */
bool py_k86_exit_copy310(py_source *s, py_code *c);
/* py_k86_ordered_tuple: 3.7-3.9. The AST optimizer folds a constant tuple
 * display whole and code generation adds it at its first use; the peephole
 * pass appends one fresh slot per fold of a compiler-built tuple (defaults,
 * a starred display's constant run) and never shares it. A plain LOAD_CONST
 * (not keyword names, map keys or a fromlist) of a tuple slot that another
 * LOAD_CONST also names is therefore in first-use order: 1 to apply the
 * pool's first-use check to it (0 violations in 559 such loads of the
 * 3.7/3.8/3.9 standard library, work/K86/probe/multituple.py), 0 not, -1
 * work limit. */
int py_k86_ordered_tuple(py_source *s, const py_code *c, uint32_t pc);
#endif
