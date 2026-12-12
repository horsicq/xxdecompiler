/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K98_H
#define XXDECOMPILER_PYTHON_K98_H
#include "xxdecompiler_python_source.h"
/* K98: CPython 3.14 unverified objects of real compiled code. All hooks return
 * at once on every other release. */

/* K98: the 3.14 constant/name table-order policy of py_recover (first-use
 * order, unused constant slots, unused name slots, then the K86 element
 * check), decided by a value index of the constant pool instead of comparing
 * every load with every slot. The decisions and reasons equal the scan's:
 * a slot is "used" by a load when the loaded constant or one of its nested
 * tuple/frozenset/slice parts is that slot's object or has the same value
 * (py314_same_value); candidates are looked up by a value hash that equal
 * values always share and confirmed by py314_same_value. Charges the shared
 * work budget per pool slot, nested part and candidate.
 * Returns 1 when the policy holds, 0 when it refuses (reason set), -1 on
 * exhausted work or allocation (the caller reports the resource limit), 2 when
 * the index does not apply (not 3.14, or an oversized pool: the caller keeps
 * the scan). */
int py_k98_pool314(py_source *, py_code *, size_t index, bool class_body, bool expanded_call);
/* K98: py314_pool_find through the same index: the lowest slot whose value
 * equals object (py314_same_value), UINT32_MAX when absent, UINT32_MAX - 1 on
 * exhausted work, UINT32_MAX - 2 when the index does not apply (the caller
 * keeps its linear scan). */
uint32_t py_k98_pool_find(py_source *, py_code *, xxbyte_python_object object);
/* K98 (borrow model): 3.14 copies an exit block of at most four instructions
 * into a predecessor that reaches it, keeping the copied instructions' source
 * lines. A copy that no printed statement owns therefore takes its line group
 * from the printed original: the identical exit block (same raw operations and
 * arguments) that a jump reaches. Groups are set only where every operation of
 * the copy has none and all such originals agree; otherwise nothing changes
 * (the caller's default grouping and the borrow proof decide). Charges work. */
void py_k98_exit_copy_groups(py_source *, const py_code *, uint32_t *group, size_t n);
/* K98 (borrow model): 3.14 restores a local saved by an inlined
 * comprehension (LOAD_FAST_AND_CLEAR) with "SWAP 2; STORE_FAST_MAYBE_NULL",
 * which becomes STORE_FAST only after the superinstruction pass: it never
 * fuses with the next load or store. True when operation i is such a restore:
 * a plain STORE_FAST of a local the code also loads with LOAD_FAST_AND_CLEAR
 * before it, after SWAP 2, which follows the comprehension's loop exit
 * (END_FOR / POP_ITER / END_ASYNC_FOR), its cleanup's POP_TOP, or another
 * restore. False on any other operation or exhausted work. */
bool py_k98_restore_store(py_source *, const py_code *, size_t i);
/* K98 (3.14 borrow model): the continuation of a try statement is also
 * unvisited by the borrow pass (as after a try whose handlers all exit) when
 * its last handler is bare, or when at least one handler ends in return or
 * raise while another falls through. Measured on 3.14.5 compiled source: the
 * continuation's loads stay LOAD_FAST; with only typed, falling-through
 * handlers (or a finally) they are borrowed. True for such a plain
 * try/except (no else, no finally, not except*) whose handlers do not all
 * exit: the cut applies at the end of the protected suite and the statements
 * after the try stay outside (no else/outside choice: with a falling-through
 * handler the two spellings differ in meaning). */
bool py_k98_try_cut(const py_stmt *);
/* K98: true on 3.14 when the operations from first form an exit block that
 * the compiler copies into every jump reaching it (py_k91_small_exit): a
 * conditional jump of recovered source never targets such a block itself. */
bool py_k98_copied_exit(py_source *, const py_code *, uint32_t first);
/* K98: on 3.14 the K53 negated-last-term decision is not used for a suite that
 * holds an assert (LOAD_ASSERTION_ERROR between test and target): that layout
 * keeps its earlier recovery (found by a K76 edit of k54 flow_positive). */
bool py_k98_last_not_assert(const py_code *, uint32_t test, uint32_t target);
#endif
