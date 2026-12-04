/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
/* Conditional arms live across recursive recovery calls. Keep these large
 * private views in the bounded arena rather than the native call stack. */
py_code *py_part_code(py_source *s, const py_code *owner)
{
    if (!s->work) return NULL;
    --s->work;
    py_code *part = (py_code *)xdc_arena_alloc(&s->arena, sizeof(*part));
    if (!part) return NULL;
    *part = *owner;
    part->first = part->last = NULL;
    part->seen_return = false;
    part->return_value = NULL;
    return part;
}
