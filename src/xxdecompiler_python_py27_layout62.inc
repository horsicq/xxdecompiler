/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A source line inside a container changes no evaluation or block boundary.
 * Its byte position must nevertheless be known: the 2.7 optimizer is disabled
 * by any 255 byte in lnotab. Keep the existing unfolded-byte model, adding
 * markers only at original constant-load sites. Unsupported items keep the
 * ordinary whole-statement bound and therefore still refuse when too wide. */
typedef struct p27_layout62 {
    struct p27_layout62 *parent;
    const xdc_writer *writer;
    p27_code *code;
    int64_t previous_line, previous_pc;
    size_t entries;
    bool has255;
} p27_layout62;

static p27_layout62 *p27_layout62_open(p27_source *s, xdc_writer *w, p27_code *c, size_t header)
{
    p27_layout62 *p = xdc_arena_alloc(&s->arena, sizeof(*p));
    if (!p) return NULL;
    memset(p, 0, sizeof(*p));
    p->parent = s->layout62; p->writer = w; p->code = c;
    p->previous_line = (int64_t)header - 1;
    s->layout62 = p;
    return p;
}

static bool p27_layout62_line(p27_source *s, xdc_writer *w, size_t pc)
{
    p27_layout62 *p = s->layout62;
    if (!p || p->writer != w || pc >= p->code->count || !p->code->shift || !s->print_work) return false;
    --s->print_work;
    int64_t line = (int64_t)line_count(s, w);
    int64_t address = (int64_t)p->code->ops[pc].address + (int64_t)p->code->shift[pc];
    if (p->code != s->codes || p->entries) {
        int64_t dline = line - p->previous_line, dpc = address - p->previous_pc;
        if (dline < 0 || dpc < 0) return false;
        if (dline >= 255 || dpc >= 255) p->has255 = true;
    }
    p->previous_line = line; p->previous_pc = address; ++p->entries;
    return true;
}

static bool p27_layout62_item(p27_source *s, xdc_writer *w, const p27_value *v)
{
    p27_layout62 *p = s->layout62;
    if (!p || p->writer != w || !p->code->compact || p->code->unoptimized
        || !v || v->kind != V_CONST) return true;
    size_t pc = v->extra;
    xxbyte_python_object object;
    if (pc >= p->code->count || p->code->ops[pc].id != OP(LOAD_CONST)
        || p->code->ops[pc].operand_count != 1 || p->code->ops[pc].size != 3
        || p->code->ops[pc].operands[0].extra != v->code
        || xxbyte_python_object_child(s->file, p->code->view.members[F(CONSTS)], (uint32_t)v->code, &object) != XXBYTE_STATUS_OK
        || object != v->object) return false;
    return wr(w, "\n") && p27_layout62_line(s, w, pc);
}
