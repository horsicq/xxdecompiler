/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Release-local source spelling proofs. Included by the 2.7 adapter so that
 * identity, pool, stack and compiler-layout admission remain shared. */
static p27_value *p27_leftover_load(p27_source *s, p27_code *c, uint32_t id, uint32_t slot)
{
    /* Before the peephole pass, None is a reserved name load in Python 2.
     * Only the compiler's ordinary scope access is printable. A function
     * using exec/import-star resolves it with LOAD_NAME; an optimized local
     * scope resolves it with LOAD_GLOBAL. Module and class scopes use NAME.
     * body() must also reproduce the skipped peephole pass through layout. */
    if (!c->unoptimized || (id != OP(LOAD_NAME) && id != OP(LOAD_GLOBAL))) return NULL;
    bool global = c != s->codes && !c->class_body && (c->view.metadata.flags & 1u);
    if (id != (uint32_t)(global ? OP(LOAD_GLOBAL) : OP(LOAD_NAME))) return NULL;
    const char *spelling = text(s, member(s, c, F(NAMES), slot));
    if (!spelling || strcmp(spelling, "None")) return NULL;
    p27_value *v = value(s, V_NAME);
    if (v) v->text = spelling;
    return v;
}

static bool p27_leftover_unoptimized_pool(p27_source *s, p27_code *c)
{
    /* Without peephole folding, an explicit None token cannot become a
     * LOAD_CONST. Only compiler-supplied return/import/exec/slice operands
     * have a constant representation. Their existing optional/ignored
     * flags make the printer omit the token. All other constants and name
     * first-use order still pass pool_history and ordered_pool. */
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        if (!s->work) return false;
        --s->work;
        if (none(s, v) && !(v->flags & (N_IGNORE | N_OPTIONAL))) return false;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, v->object, &d) != XXBYTE_STATUS_OK) return false;
        /* A tuple display or real-plus-imaginary spelling needs a fold.
         * Import from-lists are compiler-supplied tuples; class bases are
         * displays and must not borrow that exemption. */
        if ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && (!(v->flags & N_DIRECT) || (v->flags & N_BASES)))
            || ((d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX || d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT) && d.real != 0)) return false;
    }
    return true;
}
