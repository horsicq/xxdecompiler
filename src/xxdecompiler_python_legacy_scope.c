/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_history62.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

/* Read the actual adjacent code/qualname operands at MAKE_FUNCTION, even if
 * the enclosing body failed normalization. Do not invent a lexical path from
 * co_name: global declarations and class creation use different spellings. */
static const char *site_qualname(py_source *s, py_code *c, unsigned depth)
{
    const char *qual = NULL;
    if (depth > 64 || c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) || c->parent >= s->count) return NULL;
    if (c->legacy_qualname) return c->legacy_qualname;
    py_code *parent = s->codes + c->parent;
    xxbyte_python_object prior = 0, last = 0;
    for (uint32_t off = 0; off < parent->view.metadata.code_size;)
    {
        xxbyte_instruction op;
        if (!s->work) return NULL;
        --s->work;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, parent->view.mode, parent->view.code + off,
                parent->view.metadata.code_size - off, off, &op) != XXBYTE_STATUS_OK
            || !op.size || op.size > parent->view.metadata.code_size - off) return NULL;
        if (op.id == OP(MAKE_FUNCTION) && prior == c->view.object && last)
        {
            const char *value = py_text(s, last, false);
            if (!value || (qual && strcmp(qual, value))) return NULL;
            qual = value;
        }
        if (op.id == OP(LOAD_CONST) && op.operand_count)
        {
            xxbyte_python_object value;
            if ((uint64_t)op.operands[0].value > UINT32_MAX
                || xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS],
                    (uint32_t)op.operands[0].value, &value) != XXBYTE_STATUS_OK) return NULL;
            prior = last;
            last = value;
        }
        else prior = last = 0;
        off += op.size;
    }
    if (!qual) return NULL;
    if (!(c->view.metadata.flags & 1))
    {
        /* Class MAKE_FUNCTION carries co_name; its exact prologue contains
         * the full qualified name used by nested definitions. */
        const py_op *p = c->norm.ops;
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        xxbyte_python_object value;
        if (!name || strcmp(qual, name) || c->norm.count < 4 || p[0].id != OP(LOAD_NAME)
            || p[1].id != OP(STORE_NAME) || p[2].id != OP(LOAD_CONST) || p[3].id != OP(STORE_NAME)) return NULL;
        const char *expected[] = {"__name__", "__module__", "__qualname__"};
        uint32_t slots[] = {p[0].arg, p[1].arg, p[3].arg};
        for (unsigned i = 0; i < 3; i++)
        {
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slots[i], &value) != XXBYTE_STATUS_OK) return NULL;
            const char *text = py_text(s, value, false);
            if (!text || strcmp(text, expected[i])) return NULL;
        }
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p[2].arg, &value) != XXBYTE_STATUS_OK) return NULL;
        qual = py_text(s, value, false);
        if (!qual) return NULL;
    }
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name) return NULL;
    if (parent->view.object == s->codes[s->root].view.object)
    {
        if (strcmp(qual, name)) return NULL;
    }
    else
    {
        const char *prefix = site_qualname(s, parent, depth + 1);
        const char *sep = py_legacy_comp65_separator(s, parent);
        size_t length = strlen(qual), n = prefix ? strlen(prefix) : 0, m = strlen(sep);
        if (!prefix || length < n || length - n < m || length - n - m != strlen(name)
            || strncmp(qual, prefix, n) || strncmp(qual + n, sep, m) || strcmp(qual + n + m, name)) return NULL;
    }
    c->legacy_qualname = qual;
    c->qualname = qual;
    return qual;
}

const char *py_legacy_site_qualname(py_source *s, py_code *c)
{
    return site_qualname(s, c, 0);
}

/* CPython 3.6 computes co_stacksize before the peephole pass with its own
 * compile-time effects: SETUP_EXCEPT/SETUP_FINALLY/SETUP_ASYNC_WITH +6,
 * SETUP_WITH +7, POP_EXCEPT 0, END_FINALLY -1, JUMP_IF_*_OR_POP 0 (the
 * fallthrough then drops one item). A handler target starts three slots above
 * the setup. The walk is a path search: a block is skipped when it is already
 * on the path or was entered at least as deep; jump targets are walked before
 * the rest of the block; JUMP_ABSOLUTE/JUMP_FORWARD end the block, every other
 * block continues into the next one (RETURN_VALUE and RAISE_VARARGS included).
 * Every other effect equals xxbyte's non-jump effect (checked against the 3.6
 * interpreter for every opcode). When this replay of the final bytecode equals
 * co_stacksize, the stack size carries no hidden optimizer history; any
 * difference, unknown operation or budget overrun refuses. */
typedef struct legacy_frame
{
    uint32_t block, next;
    int64_t depth;
    bool out;
} legacy_frame;

static bool effect36(uint32_t mode, const py_op *p, int64_t *net)
{
    xxbyte_python_stack_info info;
    switch (p->raw.id)
    {
    case OP(SETUP_EXCEPT): case OP(SETUP_FINALLY): case OP(SETUP_ASYNC_WITH): *net = 6; return true;
    case OP(SETUP_WITH): *net = 7; return true;
    case OP(POP_EXCEPT): case OP(JUMP_IF_FALSE_OR_POP): case OP(JUMP_IF_TRUE_OR_POP): *net = 0; return true;
    case OP(END_FINALLY): *net = -1; return true;
    default:
        if (xxbyte_python_stack_effect(mode, &p->raw, 0, &info) != XXBYTE_STATUS_OK) return false;
        *net = info.net;
        return true;
    }
}

bool py_history55_stacksize(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a, size_t *remaining)
{
    if (v->mode != XXBYTE_PYTHON_MODE(3, 6) || !n->count || n->count > PY_MAX_OPS) return false;
    if (remaining)
    {
        size_t charge = n->count * 32u;
        if (*remaining < charge) return false;
        *remaining -= charge;
    }
    /* Raw operations only: the normalizer duplicates BREAK_LOOP entries. */
    uint32_t *op = (uint32_t *)xdc_arena_alloc(a, n->count * sizeof(uint32_t));
    uint32_t *block_of = (uint32_t *)xdc_arena_alloc(a, n->count * sizeof(uint32_t));
    uint32_t *jump = (uint32_t *)xdc_arena_alloc(a, n->count * sizeof(uint32_t));
    uint8_t *leader = (uint8_t *)xdc_arena_alloc(a, n->count + 1);
    if (!op || !block_of || !jump || !leader) return false;
    uint32_t count = 0;
    for (uint32_t i = 0; i < n->count; i++)
        if (n->ops[i].offset % 2 == 0 && n->ops[i].offset / 2 < n->units && n->offsets[n->ops[i].offset / 2] == i)
            op[count++] = i;
    memset(leader, 0, n->count + 1);
    leader[0] = 1;
    for (uint32_t k = 0; k < count; k++)
    {
        const py_op *p = n->ops + op[k];
        jump[k] = UINT32_MAX;
        if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) continue;
        uint64_t target = p->raw.operands[0].value;
        if (target >= v->metadata.code_size || target % 2 || n->offsets[target / 2] == PY_NO_INDEX) return false;
        uint32_t index = n->offsets[target / 2], found = UINT32_MAX;
        for (uint32_t lo = 0, hi = count; lo < hi;)
        {
            uint32_t mid = lo + (hi - lo) / 2;
            if (op[mid] < index) lo = mid + 1;
            else { hi = mid; if (op[mid] == index) found = mid; }
        }
        if (found == UINT32_MAX) return false;
        jump[k] = found;
        leader[found] = 1;
        leader[k + 1] = 1;
    }
    uint32_t blocks = 0;
    for (uint32_t k = 0; k < count; k++)
    {
        if (leader[k]) ++blocks;
        block_of[k] = blocks - 1;
    }
    uint32_t *start = (uint32_t *)xdc_arena_alloc(a, ((size_t)blocks + 1) * sizeof(uint32_t));
    int64_t *entered = (int64_t *)xdc_arena_alloc(a, (size_t)blocks * sizeof(int64_t));
    uint8_t *on_path = (uint8_t *)xdc_arena_alloc(a, blocks);
    legacy_frame *stack = (legacy_frame *)xdc_arena_alloc(a, ((size_t)blocks + 1) * sizeof(legacy_frame));
    if (!start || !entered || !on_path || !stack) return false;
    for (uint32_t k = 0, b = 0; k < count; k++)
        if (leader[k]) start[b++] = k;
    start[blocks] = count;
    for (uint32_t b = 0; b < blocks; b++) entered[b] = INT64_MIN, on_path[b] = 0;
    /* The search is exponential in hostile graphs; cap its work. */
    size_t budget = (size_t)1 << 22, top = 0;
    int64_t maximum = 0;
    on_path[0] = 1;
    entered[0] = 0;
    stack[top++] = (legacy_frame) { 0, start[0], 0, false };
    while (top)
    {
        legacy_frame *f = stack + top - 1;
        uint32_t enter = UINT32_MAX;
        int64_t enter_depth = 0;
        if (!budget--) return false;
        if (remaining) { if (!*remaining) return false; --*remaining; }
        if (f->next < start[f->block + 1] && !f->out)
        {
            const py_op *p = n->ops + op[f->next];
            int64_t net;
            if (!effect36(v->mode, p, &net)) return false;
            if (n->legacy_handler_literal_replay && n->legacy_literal_peaks && n->legacy_literal_peaks[op[f->next]])
            {
                int64_t peak = f->depth + n->legacy_literal_peaks[op[f->next]];
                if (peak > maximum) maximum = peak;
            }
            f->depth += net;
            if (f->depth < 0 || f->depth > (int64_t)PY_MAX_STACK) return false;
            if (f->depth > maximum) maximum = f->depth;
            if (jump[f->next] != UINT32_MAX)
            {
                enter = block_of[jump[f->next]];
                enter_depth = f->depth;
                if (p->raw.id == OP(FOR_ITER)) enter_depth = f->depth - 2;
                else if (p->raw.id == OP(SETUP_EXCEPT) || p->raw.id == OP(SETUP_FINALLY))
                {
                    enter_depth = f->depth + 3;
                    if (enter_depth > maximum) maximum = enter_depth;
                }
                else if (p->raw.id == OP(JUMP_IF_FALSE_OR_POP) || p->raw.id == OP(JUMP_IF_TRUE_OR_POP)) f->depth -= 1;
                if (p->raw.id == OP(JUMP_ABSOLUTE) || p->raw.id == OP(JUMP_FORWARD)) f->out = true;
            }
            ++f->next;
        }
        else if (!f->out && f->block + 1 < blocks && f->next != UINT32_MAX)
        {
            enter = f->block + 1;
            enter_depth = f->depth;
            f->next = UINT32_MAX;
        }
        else
        {
            on_path[f->block] = 0;
            --top;
            continue;
        }
        if (enter == UINT32_MAX || on_path[enter] || entered[enter] >= enter_depth) continue;
        if (top > blocks || enter_depth < 0) return false;
        on_path[enter] = 1;
        entered[enter] = enter_depth;
        stack[top++] = (legacy_frame) { enter, start[enter], enter_depth, false };
    }
    return maximum == (int64_t)v->metadata.stacksize;
}

bool py_legacy_handler_stacksize(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a)
{
    return py_history55_stacksize(v, n, a, NULL);
}

/* Old handler peaks do not prove a folded container's source evaluation
 * peak. Import fromlists are compiler-created tuples, not tuple displays. */
bool py_legacy_handler_literals(py_source *s, py_code *c)
{
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        xxbyte_python_object value;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (op->id != OP(LOAD_CONST)) continue;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &value) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK) return false;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && !(i + 1 < c->norm.count && c->norm.ops[i + 1].id == OP(IMPORT_NAME)))
            || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET)
        {
            if (py_legacy_handler_literal_protocol(s, c, (uint32_t)i, value)
                || py_legacy_handler_tuple_stack(s, c, (uint32_t)i, value)
                || py_legacy_protected_tuple(s, c, (uint32_t)i, value)
                || py_history55_tuple(s, c, (uint32_t)i, value)
                || py_history55_frozen(s, c, (uint32_t)i, value)
                || py_history62_frozen(s, c, (uint32_t)i, value)) continue;
            py_reason(c->result, op, "legacy handler folded-container literal has no compiler-stack proof");
            return false;
        }
    }
    return true;
}
