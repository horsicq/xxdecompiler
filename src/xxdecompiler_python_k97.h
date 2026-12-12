/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K97_H
#define XXDECOMPILER_PYTHON_K97_H
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_compose.h"
/* K97: a branch arm inside a loop body of protected 3.10-3.13 code whose
 * join is a latch copy: the join instruction is an unconditional jump to
 * the loop header. True when every normal path from first stays inside
 * [first, end) until it reaches the join, an unconditional jump to the loop
 * header (the compiler threads the arm's own fall-off into such a jump, and
 * a source continue is the same jump), or a return/raise. Exception edges
 * are not followed: the arm's try regions were proven by their own
 * recovery. Charges the shared work budget per visited block. */
bool py_k97_latch_join(py_source *, const py_code *, uint32_t first, uint32_t end, uint32_t join, const py_loop *);
/* K97: the covered NOP at pc is the marker of a "while True:" loop that
 * starts a try's protected range (3.11-3.13), not the try's setup marker:
 * pc is the first instruction of a recovered try, the instruction before it
 * is a NOP, and an interruptible backward jump of the protected range
 * targets pc + 1. The caller checks that the NOP before pc is uncovered. */
bool py_k97_forever_marker(py_source *, const py_code *, uint32_t pc);
/* K97: revalidation of K42's exit-copy redirects (py_clone_exits) in
 * 3.10/3.11 code that owns exception handling: graphs and dataflow accept
 * the edited instructions, every block is reachable, and no redirected
 * jump, original copy or chosen copy lies inside an exception entry,
 * every redirected test precedes all protected code, and
 * no implicit copy after a handler's POP_EXCEPT lies inside a loop (there
 * it is a "break" whose loop exit was the function end, not a dropped exit).
 * copies[i] is the original target of sources[i]. */
bool py_k97_clone_revalidate(const xxbyte_python_code_view *, const py_norm *, const uint8_t *implicit,
    const uint32_t *sources, const uint32_t *copies, unsigned count);
/* K97: SWAP 2; POP_TOP at pc pops the innermost for loop's iterator under
 * a returned value inside an enclosing try/with (3.10-3.13). */
bool py_k97_for_return(py_source *, const py_code *, const py_loop *, uint32_t pc, uint32_t end);
/* K97: end of the after-try continuation without trailing await-throw
 * stubs (3.12/3.13 coroutines); dispatch otherwise. */
uint32_t py_k97_tail_limit(const py_code *, uint32_t source, uint32_t dispatch);
/* K97: an entry covering only await-throw stub machinery (3.12/3.13). */
bool py_k97_stub_entry(const py_code *, const py_exception *);
/* K97: the covered range of a try ends at its handler dispatch and its last
 * instruction is an unconditional jump back before r->first (a loop latch)
 * (3.11-3.13). The compiler ends a try's protection (POP_BLOCK) before the
 * jump that leaves its body, so a try statement cannot spell this layout:
 * the region is refused. */
bool py_k97_covered_exit(const py_code *, const struct py_try_region *, uint32_t protected_end);
/* K97: a return None at origin that follows a NOP (3.12/3.13). 3.12 marks
 * a statement after a try with a NOP and the statement starts its own line;
 * the implicit function exit has no marker. 0: no NOP before origin (or
 * another release); 1: the return has a line and the NOP's line differs, so
 * it is an explicit source statement; 2: no proof (the NOP is covered by an
 * exception entry, no line table, the same line, or a work limit): the
 * caller refuses. */
int py_k97_marked_return(py_source *, const py_code *, uint32_t origin);
#endif
