/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_PLACEMENT_H
#define XDC_PYTHON_LEGACY_PLACEMENT_H
#include "xxdecompiler_python_legacy_history.h"
/* Set on the first operation of a 3.6-3.9 code object whose inaccessible
 * compiler jumps or implicit exit coexist with more than one test. Such a body
 * is published only after py_legacy_placement proves the source suite that
 * owns every one of them. */
#define PY_LEGACY_MULTI UINT32_C(0x80000)
/* Source-suite placement proof for the inaccessible jumps the 3.6-3.9 compiler
 * leaves behind (K40).
 *
 * The code generator ends an if body that has an else suite with a forward
 * jump, a loop body with its latch and a function body with an implicit
 * `return None`. The peephole pass deletes that instruction only when it
 * directly follows RETURN_VALUE in the same basic block, where a block starts
 * at every jump target of the unoptimized code. The instruction therefore
 *   - is absent after a suite whose last statement is a plain `return`,
 *   - survives unreachable after a suite that ends with raise, break or
 *     continue, or with a compound statement that cannot fall through.
 * The pass walks the recovered statement tree and compares that prediction
 * with the instructions marked PY_LEGACY_DEAD. A plain final `return` that is
 * followed by a surviving instruction proves that the return belongs to the
 * else suite of the nearest preceding terminal `if`; the tail is moved there,
 * which never changes the meaning because that `if` body cannot fall through.
 * A `continue` that would need an additional forward jump is the threaded
 * else jump itself and is removed only at the tail of its loop body. Every
 * marked jump must be owned by exactly one suite boundary; anything else
 * keeps the named placement fallback. Returns false with a reason. */
bool py_legacy_placement(py_source *, py_code *);
#endif
