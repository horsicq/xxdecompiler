/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_open_spans.h"
#include "xxdecompiler_python_compose.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "check %u failed at %d: %s\n", checks, __LINE__, #x); return 1; } } while (0)
#define COUNT 24u
/* Hand-built normalized code. Indexes:
 *  0 LOAD_FAST            open statement run: `if a: b`
 *  1 POP_JUMP_IF_FALSE 4
 *  2 LOAD_FAST
 *  3 POP_TOP
 *  4 NOP                  try marker
 *  5 LOAD_FAST            protected suite [5, 11): `if c: d` and `e`
 *  6 POP_JUMP_IF_FALSE 9
 *  7 LOAD_FAST
 *  8 POP_TOP
 *  9 LOAD_FAST
 * 10 POP_TOP
 * 11 LOAD_FAST            open tail: `if f: g` and `return h`
 * 12 POP_JUMP_IF_FALSE 15
 * 13 LOAD_FAST
 * 14 POP_TOP
 * 15 LOAD_FAST
 * 16 RETURN_VALUE
 * 17 PUSH_EXC_INFO        handler, reached only through the table
 * 18 POP_TOP
 * 19 POP_EXCEPT
 * 20 JUMP_BACKWARD 11     handler exit joins the statement behind the try
 * 21 COPY 3               cleanup
 * 22 POP_EXCEPT
 * 23 RERAISE 1 */
static py_op ops[COUNT];
static py_exception entries[4];
static uint32_t owners[COUNT], block_at[COUNT + 1];
static py_edge_annotation edges[COUNT];
static uint8_t layout[COUNT], claimed[4], loops[1], dominators[1];
static xxdecompiler_unit_code_result result;
static py_source s;
static py_code c;
static void op(uint32_t at, uint32_t id, uint32_t flags, uint32_t target)
{
    memset(ops + at, 0, sizeof(ops[at]));
    ops[at].id = id; ops[at].flags = flags; ops[at].target = flags & (PY_JUMP | PY_SETUP) ? target : PY_NO_INDEX;
    ops[at].restore_target = PY_NO_INDEX;
}
static void build(void)
{
    static const uint32_t plain[] = {0, 2, 5, 7, 9, 11, 13, 15};
    static const uint32_t pops[] = {3, 8, 10, 14, 18};
    xdc_arena_free(&s.arena);
    memset(&s, 0, sizeof(s)); memset(&c, 0, sizeof(c)); memset(&result, 0, sizeof(result));
    memset(owners, 0, sizeof(owners)); memset(edges, 0, sizeof(edges)); memset(layout, 0, sizeof(layout));
    s.work = 1000000; s.count = 1; s.codes = &c;
    xdc_arena_init(&s.arena, 4u * 1024u * 1024u);
    for (uint32_t i = 0; i < sizeof(plain) / sizeof(*plain); i++) op(plain[i], OP(LOAD_FAST), 0, 0);
    for (uint32_t i = 0; i < sizeof(pops) / sizeof(*pops); i++) op(pops[i], OP(POP_TOP), 0, 0);
    op(1, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 4);
    op(4, OP(NOP), 0, 0);
    op(6, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 9);
    op(12, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 15);
    op(16, OP(RETURN_VALUE), PY_STOP, 0);
    op(17, OP(PUSH_EXC_INFO), 0, 0);
    op(19, OP(POP_EXCEPT), 0, 0);
    op(20, OP(JUMP_BACKWARD), PY_JUMP, 11);
    op(21, OP(COPY), 0, 0);
    op(22, OP(POP_EXCEPT), 0, 0);
    op(23, OP(RERAISE), PY_STOP, 0);
    entries[0] = (py_exception){5, 11, 17, 0, 0, 1};
    entries[1] = (py_exception){17, 19, 21, 1, 1, 1};
    c.view.mode = XXBYTE_PYTHON_MODE(3, 12);
    c.norm.ops = ops; c.norm.count = COUNT;
    c.exceptions = entries; c.exception_count = 2;
    c.owners = owners; c.edges = edges; c.layout_nops = layout; c.exception_claimed = claimed;
    c.block_at = block_at; c.loops = loops; c.dominators = dominators;
    c.result = &result;
}
static uint32_t span(uint32_t pc, uint32_t end, bool *ok)
{
    return py_open_span_end(&s, &c, 0, pc, end, ok);
}
int main(void)
{
    unsigned checks = 0;
    bool ok = false;
    /* Controls: the run in front of the try, the suite and the run behind it. */
    build(); CHECK(span(0, COUNT, &ok) == 4 && ok);     /* the try marker stays with the try */
    CHECK(span(5, COUNT, &ok) == 11 && ok);             /* one uniformly protected suite */
    CHECK(span(5, 9, &ok) == 9 && ok);                  /* bounded by the caller's range */
    CHECK(span(11, COUNT, &ok) == 17 && ok);            /* ends in front of the handler */
    CHECK(span(2, COUNT, &ok) == 2 && ok);              /* straight-line statements need no proof */
    CHECK(span(4, COUNT, &ok) == 4 && ok);              /* a lone marker is not offered */
    CHECK(span(17, COUNT, &ok) == 17 && ok);            /* handler code is never open */
    CHECK(span(COUNT, COUNT, &ok) == COUNT && ok);
    /* Release and protocol limits. */
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 9); CHECK(span(0, COUNT, &ok) == 0 && ok);
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 14); CHECK(span(0, COUNT, &ok) == 0 && ok);
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 10); CHECK(span(0, COUNT, &ok) == 4 && ok);
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 13); CHECK(span(0, COUNT, &ok) == 4 && ok);
    build(); c.norm.generator = true; CHECK(span(0, COUNT, &ok) == 0 && ok);
    build(); c.view.metadata.flags = 0x80u; CHECK(span(0, COUNT, &ok) == 0 && ok);
    build(); c.exception_count = 0; CHECK(span(0, COUNT, &ok) == 0 && ok);
    /* An entry that reaches into the open statement splits it: the run in
     * front no longer holds a whole statement up to the try. */
    build(); entries[0].first = 3; CHECK(span(0, COUNT, &ok) == 3 && ok);
    build(); entries[0].first = 2; CHECK(span(0, COUNT, &ok) == 2 && ok);
    /* A handler target inside the run closes it there. */
    build(); entries[1].target = 2; CHECK(span(0, COUNT, &ok) == 2 && ok);
    /* Overlapping entries, an inverted range and a target outside the code are refused. */
    build(); entries[1] = (py_exception){9, 12, 21, 1, 1, 1}; CHECK(span(0, COUNT, &ok) == 0 && ok);
    build(); entries[0].end = 5; CHECK(span(0, COUNT, &ok) == 0 && ok);
    build(); entries[0].target = COUNT; CHECK(span(0, COUNT, &ok) == 0 && ok);
    /* One suite has one depth and one lasti flag. */
    build(); c.exception_count = 3; entries[0].end = 8; entries[2] = (py_exception){9, 11, 17, 1, 0, 1};
    CHECK(span(11, COUNT, &ok) == 11 && ok);
    build(); c.exception_count = 3; entries[0].end = 8; entries[2] = (py_exception){9, 11, 17, 0, 1, 1};
    CHECK(span(11, COUNT, &ok) == 11 && ok);
    /* A table gap inside a suite: a marker is a member, an effect is not. */
    build(); c.exception_count = 3; entries[0].end = 8; entries[2] = (py_exception){9, 11, 17, 0, 0, 1};
    CHECK(span(5, COUNT, &ok) == 8 && ok);              /* op 8 (POP_TOP) is an uncovered effect */
    build(); c.exception_count = 3; entries[0].end = 8; entries[2] = (py_exception){9, 11, 17, 0, 0, 1};
    op(8, OP(NOP), 0, 0); CHECK(span(5, COUNT, &ok) == 11 && ok);
    build(); c.exception_count = 3; entries[0].end = 8; entries[2] = (py_exception){9, 11, 17, 0, 0, 1};
    op(8, OP(NOP), 0, 0); c.view.mode = XXBYTE_PYTHON_MODE(3, 10); CHECK(span(5, COUNT, &ok) == 8 && ok);
    /* A jump that only the handler reaches may enter a run at its first
     * instruction only: the control joins at 11, the mutations enter behind it. */
    build(); op(20, OP(JUMP_BACKWARD), PY_JUMP, 13); CHECK(span(11, COUNT, &ok) == 13 && ok);
    build(); op(20, OP(JUMP_BACKWARD), PY_JUMP, 15); CHECK(span(11, COUNT, &ok) == 15 && ok);
    build(); op(20, OP(JUMP_BACKWARD), PY_JUMP, 2); CHECK(span(0, COUNT, &ok) == 2 && ok);
    build(); op(20, OP(JUMP_BACKWARD), PY_JUMP, 7); CHECK(span(5, COUNT, &ok) == 7 && ok);
    /* Exception, cleanup and suspension machinery is never a member. */
    build(); op(3, OP(POP_EXCEPT), 0, 0); CHECK(span(0, COUNT, &ok) == 3 && ok);
    build(); op(2, OP(YIELD_VALUE), 0, 0); CHECK(span(0, COUNT, &ok) == 2 && ok);
    build(); op(14, OP(RERAISE), PY_STOP, 0); CHECK(span(11, COUNT, &ok) == 14 && ok);
    build(); ops[13].cleanup_gap = true; CHECK(span(11, COUNT, &ok) == 13 && ok);
    build(); ops[2].flags |= PY_GEN_SKIP; CHECK(span(0, COUNT, &ok) == 2 && ok);
    /* Unreachable instructions are not source statements of the run. */
    build(); op(12, OP(JUMP_FORWARD), PY_JUMP, 15); CHECK(span(11, COUNT, &ok) == 13 && ok);
    /* 3.13: a forward test onto a backedge marks a clause end. */
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 13); op(15, OP(JUMP_BACKWARD), PY_JUMP, 0);
    CHECK(span(11, COUNT, &ok) == 11 && ok);
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 12); op(15, OP(JUMP_BACKWARD), PY_JUMP, 0);
    CHECK(span(11, COUNT, &ok) == 16 && ok);
    /* A jump outside the code refuses the whole object. */
    build(); op(12, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, COUNT); CHECK(span(0, COUNT, &ok) == 0 && ok);
    /* Work limit: reported, never a partial proof. */
    build(); s.work = 8; CHECK(span(0, COUNT, &ok) == 0 && !ok);
    /* The 3.13 clause-end latch guard. */
    build(); c.view.mode = XXBYTE_PYTHON_MODE(3, 13);
    op(13, OP(JUMP_BACKWARD), PY_JUMP, 11); op(14, OP(JUMP_BACKWARD), PY_JUMP, 11);
    op(12, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 14);
    edges[13].kind = PY_EDGE_CONTINUE; edges[14].kind = PY_EDGE_LATCH;
    CHECK(!py_open_span_guards(&s, &c) && result.reason[0]);
    result.reason[0] = 0; edges[13].kind = PY_EDGE_LATCH; CHECK(py_open_span_guards(&s, &c));
    edges[13].kind = PY_EDGE_CONTINUE; op(12, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 15);
    CHECK(py_open_span_guards(&s, &c));
    op(12, OP(POP_JUMP_IF_FALSE), PY_JUMP | PY_COND | PY_POP, 14); c.view.mode = XXBYTE_PYTHON_MODE(3, 12);
    CHECK(py_open_span_guards(&s, &c));
    c.view.mode = XXBYTE_PYTHON_MODE(3, 13); c.exception_count = 0; CHECK(py_open_span_guards(&s, &c));
    c.exception_count = 2; s.work = 0; CHECK(!py_open_span_guards(&s, &c));
    xdc_arena_free(&s.arena);
    printf("open span checks: %u\n", checks);
    return 0;
}
