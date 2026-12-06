/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_R6_H
#define XDC_PYTHON_R6_H
#include "xxdecompiler_python_compose.h"
/* R6: original-input facts that the wave-8 Python 3.6-3.9 proofs (K63, K64,
 * K65) and the recovery they expose relied on without checking. Each check
 * reads raw input instructions only and refuses a structured claim with a
 * named reason; none of them adds recovery.
 *
 * py_r6_name_spelling: a module or class body (no CO_NEWLOCALS) spells a name
 * *_NAME, or *_GLOBAL at every use when the body declares it global. A body
 * that mixes both spellings of one name has no source form: the printed
 * `global` declaration, or its absence, respells every use.
 *
 * py_r6_bare_reraiser (3.8/3.9, called from the legacy try-region parse): the
 * code generator closes the handler part of a try statement with the unmatched
 * END_FINALLY (3.8) or RERAISE (3.9) in front of the continuation label, and
 * the peephole pass keeps it even behind a bare handler that returns. A bare
 * last handler that ends at the label the normal try exit names without that
 * instruction prints a try statement that compiles with it.
 *
 * py_r6_constant_test: 3.6-3.9 compile `if <constant>:` without a test (only
 * the selected suite remains), so a recovered if statement whose whole test is
 * a constant cannot reproduce its test instruction.
 *
 * py_r6_comp_tables (3.6-3.9 comprehension children, called beside K65's
 * constant-pool proof): the code generator allocates co_varnames (after .0)
 * and co_names slots at the first use of a name and emits the body in source
 * order, so first uses come in slot order and every slot is used; each free
 * variable is used by the body or passed on to a nested scope; cell and free
 * names are sorted; on 3.7-3.9, which fold constants before code generation,
 * co_consts slots also follow first use. A recovered body that breaks one of these compiles to
 * other tables.
 *
 * py_r6_scope_facts: CO_NESTED of every non-root body matches its enclosing
 * scope; in a function body a parameter kept in a cell is never accessed
 * through its fast slot, and no *_GLOBAL access names a local, cell or free
 * variable of the body.
 *
 * py_r6_multi_dead_jumps (after the K40 suite-placement proof of a body with
 * several tests, which checks that a boundary jump survives but not its
 * spelling): an inaccessible forward JUMP_FORWARD is not a jump the peephole
 * pass would have threaded, and an inaccessible forward JUMP_ABSOLUTE has a
 * threading witness (a later unconditional jump to the same target).
 *
 * py_r6_input runs the input checks; it is called from py_recover as the last
 * admission of a structured code object (after K66). Work is charged to
 * s->work. Returns false with a reason on refusal. */
bool py_r6_name_spelling(py_source *, py_code *);
bool py_r6_bare_reraiser(py_source *, py_code *, const py_try_region *, const exception_handler *);
bool py_r6_constant_test(py_source *, py_code *);
bool py_r6_comp_tables(py_source *, py_code *);
bool py_r6_scope_facts(py_source *, py_code *);
bool py_r6_multi_dead_jumps(py_source *, py_code *);
bool py_r6_input(py_source *, py_code *);
#endif
