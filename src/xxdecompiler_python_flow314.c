/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_flow314.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_binding.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

bool py314_unprotected_input(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || c->exception_count || c->view.exception_table_size
        || c->norm.generator || !c->norm.count || c->norm.count > 32768 || !c->block_at || !c->block_first
        || !c->loops || !c->dominators || !c->postdominators || !c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS
        || !py_input_proof(s, c)) return false;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + j;
        if (p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
            || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
        {
            if (!py314_test_input(c, j)) return false;
            if ((p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
                && j && c->norm.ops[j - 1].id == OP(TO_BOOL)) return false;
        }
        if (p->id == OP(JUMP_BACKWARD_NO_INTERRUPT) || (p->flags & PY_SETUP)) return false;
    }
    return true;
}
bool py314_positive_pair(py_source *s, py_code *c, uint32_t pc, const py_expr *value)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !pc || pc >= c->norm.count
        || c->norm.ops[pc].id != OP(POP_JUMP_IF_TRUE) || !value || value->kind != PE_COMPARE || !value->text
        || (strcmp(value->text, "is") && strcmp(value->text, "is not") && strcmp(value->text, "in")
            && strcmp(value->text, "not in"))) return false;
    const py_op *producer = c->norm.ops + pc - 1;
    return (producer->id == OP(IS_OP) || producer->id == OP(CONTAINS_OP)) && producer->arg <= 1
        && py314_unprotected_input(s, c);
}
bool py314_value_join_record(py_source *s, py_code *c, const py_expr *value, uint32_t first, uint32_t copy, uint32_t length)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return true;
    if (!c->release314 || !value || value->kind != PE_CONDITIONAL || !length || length > 4 || first >= copy
        || length > copy - first || copy > c->norm.count || length > c->norm.count - copy
        || c->release314->value_join_count == 64) return false;
    for (uint32_t j = 0; j < length; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *a = c->norm.ops + first + j, *b = c->norm.ops + copy + j;
        if ((a->flags & (PY_JUMP | PY_SETUP)) || a->id != b->id || a->arg != b->arg || a->flags != b->flags
            || a->raw_opcode != b->raw_opcode || a->raw_arg != b->raw_arg) return false;
    }
    py314_value_join *join = (py314_value_join *)xdc_arena_alloc(&s->arena, sizeof(*join));
    if (!join) return false;
    *join = (py314_value_join){c->release314->value_joins, value->identity, first, copy};
    c->release314->value_joins = join;
    ++c->release314->value_join_count;
    return true;
}
bool py314_live_import(py_source *s, py_code *c, const py_expr *receiver)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || s->root >= s->count || !receiver
        || receiver->first_op >= c->norm.count || c->norm.ops[receiver->first_op].id != OP(LOAD_GLOBAL)
        || (c->norm.ops[receiver->first_op].flags & PY_NULL)) return false;
    py_code *module = s->codes + s->root;
    return module->view.mode == c->view.mode && !(module->view.metadata.flags & 1u) && module->state == 2
        && (s->root_printing || module->published == 2) && py_input_proof(s, c) && py_input_proof(s, module)
        && py_binding_preserved_import(s, c, receiver);
}
