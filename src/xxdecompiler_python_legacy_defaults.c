/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_defaults.h"
#include <string.h>
#include "xxdecompiler_python_history55.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_legacy_default_peaks(py_source *s, py_code *c)
{
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6)) return py_history55_defaults(s, c);
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 7) || c->view.mode > XXBYTE_PYTHON_MODE(3, 9) || c->norm.count < 4) return true;
    const py_op *ops = c->norm.ops;
    for (size_t pc = 3; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        /* Positional defaults only; with keyword defaults or annotations in
         * between the tuple is not located and keeps the stack-size fallback. */
        if (ops[pc].raw.id != OP(MAKE_FUNCTION) || (ops[pc].raw_arg & 7u) != 1u) continue;
        if (ops[pc - 1].raw.id != OP(LOAD_CONST) || ops[pc - 2].raw.id != OP(LOAD_CONST)) continue;
        size_t at = pc - 2; /* the code object, then the qualified name */
        if (ops[pc].raw_arg & 8u)
        {
            if (ops[at - 1].raw.id != OP(BUILD_TUPLE) || ops[at - 1].raw_arg + 1u >= at) continue;
            bool cells = true;
            for (uint32_t i = 0; i < ops[at - 1].raw_arg; i++)
                cells &= ops[at - 2 - i].raw.id == OP(LOAD_CLOSURE);
            if (!cells) continue;
            at -= ops[at - 1].raw_arg + 1u;
        }
        if (!at || ops[at - 1].id != OP(LOAD_CONST) || (ops[at - 1].flags & PY_GEN_SKIP)) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at - 1].arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count < 2 || d.count >= PY_MAX_STACK) continue;
        if (!c->norm.legacy_literal_peaks)
        {
            uint32_t *peaks = (uint32_t *)xdc_arena_alloc(&s->arena, c->norm.count * sizeof(*peaks));
            if (!peaks) return false;
            memset(peaks, 0, c->norm.count * sizeof(*peaks));
            c->norm.legacy_literal_peaks = peaks;
        }
        c->norm.legacy_literal_peaks[at - 1] = d.count;
    }
    return py_history55_defaults(s, c);
}
