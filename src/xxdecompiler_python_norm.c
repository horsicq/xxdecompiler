/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_norm.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include <stdio.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Release row 3.12. No default/nearest-release mapping is permitted. The
 * canonical vocabulary retains xxbyte's semantic ids, not numeric opcodes. */
static bool mapped312(uint32_t id)
{
    switch (id)
    {
#define M(n) case OP(n):
        M(POP_TOP) M(LOAD_LOCALS)
        M(PUSH_NULL)
        M(NOP)
        M(UNARY_NEGATIVE)
        M(UNARY_NOT)
        M(UNARY_INVERT)
        M(BINARY_SUBSCR) M(BINARY_SLICE) M(STORE_SLICE) M(GET_LEN) M(MATCH_MAPPING) M(MATCH_SEQUENCE) M(MATCH_KEYS) M(PUSH_EXC_INFO)
            M(CHECK_EXC_MATCH) M(CHECK_EG_MATCH) M(WITH_EXCEPT_START) M(GET_AITER) M(GET_ANEXT) M(BEFORE_ASYNC_WITH) M(BEFORE_WITH)
                M(END_ASYNC_FOR) M(END_FOR) M(END_SEND) M(CLEANUP_THROW) M(STORE_SUBSCR) M(DELETE_SUBSCR) M(GET_ITER) M(GET_YIELD_FROM_ITER)
                    M(LOAD_BUILD_CLASS) M(LOAD_ASSERTION_ERROR) M(RETURN_GENERATOR) M(RETURN_VALUE) M(SETUP_ANNOTATIONS) M(YIELD_VALUE)
                        M(ASYNC_GEN_WRAP) M(POP_EXCEPT) M(STORE_NAME) M(DELETE_NAME) M(UNPACK_SEQUENCE) M(FOR_ITER) M(UNPACK_EX)
                            M(STORE_ATTR) M(DELETE_ATTR) M(STORE_GLOBAL) M(DELETE_GLOBAL) M(SWAP) M(LOAD_CONST) M(LOAD_NAME) M(BUILD_TUPLE)
                                M(BUILD_LIST) M(BUILD_SET) M(BUILD_MAP) M(LOAD_ATTR) M(COMPARE_OP) M(IMPORT_NAME) M(IMPORT_FROM)
                                    M(JUMP_FORWARD) M(POP_JUMP_IF_FALSE) M(POP_JUMP_IF_TRUE) M(LOAD_GLOBAL) M(IS_OP) M(CONTAINS_OP)
                                        M(RERAISE) M(COPY) M(RETURN_CONST) M(BINARY_OP) M(SEND) M(LOAD_FAST) M(STORE_FAST) M(DELETE_FAST)
                                            M(LOAD_FAST_CHECK) M(POP_JUMP_IF_NOT_NONE) M(POP_JUMP_IF_NONE) M(LOAD_SUPER_ATTR)
                                                M(LOAD_FAST_AND_CLEAR) M(MAKE_FUNCTION) M(BUILD_SLICE) M(JUMP_BACKWARD_NO_INTERRUPT)
                                                    M(MAKE_CELL) M(LOAD_CLOSURE) M(LOAD_DEREF) M(STORE_DEREF) M(DELETE_DEREF)
                                                        M(JUMP_BACKWARD) M(CALL_FUNCTION_EX) M(LIST_APPEND) M(SET_ADD) M(MAP_ADD)
                                                            M(COPY_FREE_VARS) M(RESUME) M(MATCH_CLASS) M(FORMAT_VALUE)
                                                                M(BUILD_CONST_KEY_MAP) M(BUILD_STRING) M(LIST_EXTEND) M(SET_UPDATE)
                                                                    M(DICT_MERGE) M(DICT_UPDATE) M(CALL) M(KW_NAMES) M(RAISE_VARARGS)
                                                                        M(CALL_INTRINSIC_1) M(CALL_INTRINSIC_2) M(LOAD_FROM_DICT_OR_GLOBALS)
                                                                            M(LOAD_FROM_DICT_OR_DEREF) M(GET_AWAITABLE) return true;
#undef M
    default:
        return false;
    }
}
static bool mapped310(uint32_t id)
{
    switch (id)
    {
#define M(n) case OP(n):
        M(UNARY_POSITIVE) M(BINARY_ADD) M(BINARY_AND) M(BINARY_FLOOR_DIVIDE) M(BINARY_LSHIFT)
        M(BINARY_MATRIX_MULTIPLY) M(BINARY_MULTIPLY) M(BINARY_MODULO) M(BINARY_OR) M(BINARY_POWER)
        M(BINARY_RSHIFT) M(BINARY_SUBTRACT) M(BINARY_TRUE_DIVIDE) M(BINARY_XOR)
        M(INPLACE_ADD) M(INPLACE_AND) M(INPLACE_FLOOR_DIVIDE) M(INPLACE_LSHIFT) M(INPLACE_MATRIX_MULTIPLY)
        M(INPLACE_MULTIPLY) M(INPLACE_MODULO) M(INPLACE_OR) M(INPLACE_POWER) M(INPLACE_RSHIFT)
        M(INPLACE_SUBTRACT) M(INPLACE_TRUE_DIVIDE) M(INPLACE_XOR) M(LOAD_METHOD) M(CALL_METHOD)
        M(CALL_FUNCTION) M(CALL_FUNCTION_KW) M(DUP_TOP) M(DUP_TOP_TWO) M(ROT_TWO) M(ROT_THREE)
        M(ROT_FOUR) M(ROT_N) M(JUMP_ABSOLUTE) M(JUMP_IF_FALSE_OR_POP) M(JUMP_IF_TRUE_OR_POP)
        M(SETUP_FINALLY) M(SETUP_WITH) M(SETUP_ASYNC_WITH) M(POP_BLOCK) M(IMPORT_STAR) M(LIST_TO_TUPLE)
        M(LOAD_CLASSDEREF) M(JUMP_IF_NOT_EXC_MATCH) M(GEN_START) M(YIELD_FROM) M(COPY_DICT_WITHOUT_KEYS) return true;
#undef M
    default: return mapped312(id);
    }
}
static bool mapped311(uint32_t id)
{
    switch (id)
    {
    case OP(PRECALL): case OP(LOAD_METHOD): case OP(JUMP_IF_FALSE_OR_POP): case OP(JUMP_IF_TRUE_OR_POP):
    case OP(POP_JUMP_FORWARD_IF_FALSE): case OP(POP_JUMP_FORWARD_IF_TRUE): case OP(POP_JUMP_BACKWARD_IF_FALSE):
    case OP(POP_JUMP_BACKWARD_IF_TRUE): case OP(POP_JUMP_FORWARD_IF_NONE): case OP(POP_JUMP_BACKWARD_IF_NONE):
    case OP(POP_JUMP_FORWARD_IF_NOT_NONE): case OP(POP_JUMP_BACKWARD_IF_NOT_NONE): case OP(UNARY_POSITIVE):
    case OP(IMPORT_STAR): case OP(LIST_TO_TUPLE): case OP(LOAD_CLASSDEREF): case OP(PREP_RERAISE_STAR): return true;
    default: return mapped312(id);
    }
}
static bool mapped313(uint32_t id)
{
    switch (id)
    {
    case OP(CALL_KW): case OP(CONVERT_VALUE): case OP(FORMAT_SIMPLE): case OP(FORMAT_WITH_SPEC): case OP(TO_BOOL):
    case OP(SET_FUNCTION_ATTRIBUTE): case OP(LOAD_FAST_LOAD_FAST): case OP(STORE_FAST_LOAD_FAST): case OP(STORE_FAST_STORE_FAST):
        return true;
    default: return mapped312(id);
    }
}
static void canonicalize(py_op *p, const xxbyte_python_code_view *v)
{
    static const uint32_t binary[] = {OP(BINARY_ADD), OP(BINARY_AND), OP(BINARY_FLOOR_DIVIDE), OP(BINARY_LSHIFT),
        OP(BINARY_MATRIX_MULTIPLY), OP(BINARY_MULTIPLY), OP(BINARY_MODULO), OP(BINARY_OR), OP(BINARY_POWER),
        OP(BINARY_RSHIFT), OP(BINARY_SUBTRACT), OP(BINARY_TRUE_DIVIDE), OP(BINARY_XOR)};
    static const uint32_t inplace[] = {OP(INPLACE_ADD), OP(INPLACE_AND), OP(INPLACE_FLOOR_DIVIDE), OP(INPLACE_LSHIFT),
        OP(INPLACE_MATRIX_MULTIPLY), OP(INPLACE_MULTIPLY), OP(INPLACE_MODULO), OP(INPLACE_OR), OP(INPLACE_POWER),
        OP(INPLACE_RSHIFT), OP(INPLACE_SUBTRACT), OP(INPLACE_TRUE_DIVIDE), OP(INPLACE_XOR)};
    for (uint32_t i = 0; i < 13; i++)
        if (p->id == binary[i] || p->id == inplace[i])
        {
            if (p->id == inplace[i]) p->flags |= PY_INPLACE;
            p->id = OP(BINARY_OP), p->arg = i;
            break;
        }
    if (p->id == OP(LOAD_METHOD)) p->id = OP(LOAD_ATTR), p->flags |= PY_METHOD;
    if (p->id == OP(DUP_TOP)) p->id = OP(COPY), p->arg = 1;
    if (p->id == OP(ROT_TWO)) p->id = OP(SWAP), p->arg = 2;
    if (p->id == OP(POP_JUMP_FORWARD_IF_FALSE) || p->id == OP(POP_JUMP_BACKWARD_IF_FALSE)) p->id = OP(POP_JUMP_IF_FALSE);
    if (p->id == OP(POP_JUMP_FORWARD_IF_TRUE) || p->id == OP(POP_JUMP_BACKWARD_IF_TRUE)) p->id = OP(POP_JUMP_IF_TRUE);
    if (p->id == OP(POP_JUMP_FORWARD_IF_NONE) || p->id == OP(POP_JUMP_BACKWARD_IF_NONE)) p->id = OP(POP_JUMP_IF_NONE);
    if (p->id == OP(POP_JUMP_FORWARD_IF_NOT_NONE) || p->id == OP(POP_JUMP_BACKWARD_IF_NOT_NONE)) p->id = OP(POP_JUMP_IF_NOT_NONE);
    if (v->mode <= XXBYTE_PYTHON_MODE(3, 10)
        && (p->id == OP(LOAD_DEREF) || p->id == OP(STORE_DEREF) || p->id == OP(DELETE_DEREF) || p->id == OP(LOAD_CLOSURE)
            || p->id == OP(LOAD_CLASSDEREF)))
        p->arg += v->metadata.local_count;
}
void py_reason(xxdecompiler_unit_code_result *r, const py_op *op, const char *why)
{
    if (r->reason[0])
        return;
    snprintf(r->reason, sizeof(r->reason), "%s", why);
    if (op)
    {
        r->offset = op->offset;
        snprintf(r->opcode, sizeof(r->opcode), "%s", op->raw.mnemonic);
    }
}
bool py_normalize(const xxbyte_python_code_view *v, xdc_arena *a, size_t *work, py_norm *n, xxdecompiler_unit_code_result *r)
{
    uint32_t off = 0;
    const uint32_t stride = v->mode < XXBYTE_PYTHON_MODE(3, 6) ? 1 : 2;
    const uint32_t arg_size = stride == 1 ? 3 : 2;
    size_t cap = (size_t)v->metadata.code_size / stride + 1;
    memset(n, 0, sizeof(*n));
    if (v->mode < XXBYTE_PYTHON_MODE(3, 0) || v->mode > XXBYTE_PYTHON_MODE(3, 14))
    {
        py_reason(r, NULL, "normalizer table missing for this release");
        return false;
    }
    if (cap > PY_MAX_OPS || cap > *work)
    {
        py_reason(r, NULL, "normalizer instruction/work limit");
        return false;
    }
    *work -= cap;
    n->ops = (py_op *)xdc_arena_alloc(a, cap * 2 * sizeof(*n->ops));
    n->offsets = (uint32_t *)xdc_arena_alloc(a, ((cap + 1) & ~(size_t)1) * sizeof(*n->offsets) + sizeof(py_legacy_cleanup_facts));
    if (!n->ops || !n->offsets)
    {
        py_reason(r, NULL, "normalizer allocation limit");
        return false;
    }
    n->units = cap;
    n->legacy_state = true;
    memset(py_legacy_cleanup_facts_at(n), 0, sizeof(py_legacy_cleanup_facts));
    for (size_t i = 0; i < cap; i++)
        n->offsets[i] = PY_NO_INDEX;
    while (off < v->metadata.code_size)
    {
        py_op *p = n->ops + n->count;
        xxbyte_instruction ins;
        uint32_t rawoff = off;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, v->mode, v->code + off, v->metadata.code_size - off, off, &ins) != XXBYTE_STATUS_OK
            || !ins.size)
        {
            py_reason(r, NULL, "normalizer decode failure");
            return false;
        }
        memset(p, 0, sizeof(*p));
        p->raw = ins;
        p->id = ins.id;
        p->offset = off;
        p->target = PY_NO_INDEX;
        p->restore_target = PY_NO_INDEX;
        while (!strcmp(xxbyte_python_opname(v->mode, v->code[rawoff]), "EXTENDED_ARG") && rawoff + arg_size < off + ins.size)
            rawoff += arg_size;
        p->raw_opcode = v->code[rawoff];
        p->arg = ins.operand_count ? (uint32_t)ins.operands[0].value : 0;
        /* Before 3.6 a no-argument opcode has no padding byte. The
         * decoder keeps the original unshifted argument in extra. */
        if (stride == 1) p->raw_arg = ins.operand_count ? (uint32_t)ins.operands[0].extra : 0;
        else for (uint32_t j = off; j <= rawoff; j += 2)
            p->raw_arg = (p->raw_arg << 8) | v->code[j + 1];
        bool adapter = v->mode < XXBYTE_PYTHON_MODE(3, 10) || v->mode == XXBYTE_PYTHON_MODE(3, 14);
        int release = adapter ? py_release_map(v, p, r) : 0;
        if (release < 0) return false;
        if (!release && !(v->mode == XXBYTE_PYTHON_MODE(3, 10) ? mapped310(p->id)
                : v->mode == XXBYTE_PYTHON_MODE(3, 11) ? mapped311(p->id)
                : v->mode >= XXBYTE_PYTHON_MODE(3, 13) ? mapped313(p->id) : mapped312(p->id)))
        {
            py_reason(r, p, p->id == OP(GEN_START) ? "generator start protocol requires P9" : "unmapped opcode in explicit release row");
            return false;
        }
        n->offsets[off / stride] = (uint32_t)n->count;
        if (v->mode == XXBYTE_PYTHON_MODE(3, 14)
            && (p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)
                || p->id == OP(POP_JUMP_IF_NONE) || p->id == OP(POP_JUMP_IF_NOT_NONE))
            && (ins.size >= v->metadata.code_size - off
                || strcmp(xxbyte_python_opname(v->mode, v->code[off + ins.size]), "NOT_TAKEN")))
        {
            py_reason(r, p, "3.14 conditional branch lacks its NOT_TAKEN compiler marker");
            return false;
        }
        /* 3.14 branch tracing marker has no stack or source effect. Its
         * offset aliases the next semantic operation in the origin map. */
        if (v->mode == XXBYTE_PYTHON_MODE(3, 14) && p->id == OP(NOT_TAKEN))
        {
            if (p->raw_arg || ins.size != 2 || !n->count || n->ops[n->count - 1].offset + n->ops[n->count - 1].raw.size != off
                || (n->ops[n->count - 1].id != OP(POP_JUMP_IF_FALSE)
                    && n->ops[n->count - 1].id != OP(POP_JUMP_IF_TRUE)
                    && n->ops[n->count - 1].id != OP(POP_JUMP_IF_NONE)
                    && n->ops[n->count - 1].id != OP(POP_JUMP_IF_NOT_NONE)
                    && n->ops[n->count - 1].id != OP(END_SEND)))
            {
                py_reason(r, p, "3.14 NOT_TAKEN has no adjacent conditional-branch provenance");
                return false;
            }
            off += ins.size;
            continue;
        }
        if (p->id == OP(LOAD_GLOBAL) && v->mode >= XXBYTE_PYTHON_MODE(3, 11) && (p->raw_arg & 1))
            p->flags |= PY_NULL;
        if (p->id == OP(LOAD_ATTR) && v->mode >= XXBYTE_PYTHON_MODE(3, 12) && (p->raw_arg & 1))
            p->flags |= PY_METHOD;
        if (p->id == OP(BINARY_OP) && v->mode >= XXBYTE_PYTHON_MODE(3, 11) && p->raw_arg >= 13 && p->raw_arg < 26)
        {
            p->flags |= PY_INPLACE;
            p->arg = p->raw_arg - 13;
        }
        if (p->id == OP(COMPARE_OP))
        {
            p->arg = v->mode >= XXBYTE_PYTHON_MODE(3, 12) ? p->raw_arg >> (v->mode >= XXBYTE_PYTHON_MODE(3, 13) ? 5 : 4) : p->raw_arg;
            if (v->mode >= XXBYTE_PYTHON_MODE(3, 13) && (p->raw_arg & 16)) p->flags |= PY_BOOL;
            /* 3.12 and 3.13 keep a specialization mask in the low four bits.
             * The compiler derives it from the comparison; a different mask
             * changes the specialized result and has no source spelling. */
            if (v->mode >= XXBYTE_PYTHON_MODE(3, 12) && v->mode <= XXBYTE_PYTHON_MODE(3, 14))
            {
                static const uint8_t masks[6] = { 2, 10, 8, 7, 4, 12 };
                if (p->arg > 5 || (p->raw_arg & 15) != masks[p->arg])
                {
                    py_reason(r, p, "comparison operand does not carry the compiler specialization mask");
                    return false;
                }
            }
        }
        canonicalize(p, v);
        if (ins.operand_count && ins.operands[0].type == XXBYTE_OPERAND_BRANCH)
        {
            p->flags |= PY_JUMP;
            p->target = (uint32_t)ins.operands[0].value;
            if (p->id != OP(JUMP_FORWARD) && p->id != OP(JUMP_BACKWARD) && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT)
                && p->id != OP(JUMP_ABSOLUTE))
                p->flags |= PY_COND;
            if (p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE) || p->id == OP(POP_JUMP_IF_NONE)
                || p->id == OP(POP_JUMP_IF_NOT_NONE))
                p->flags |= PY_POP;
            if (p->id == OP(SETUP_FINALLY) || p->id == OP(SETUP_WITH) || p->id == OP(SETUP_ASYNC_WITH))
                p->flags = (p->flags & ~(PY_JUMP | PY_COND)) | PY_SETUP;
        }
        if (p->raw.id == OP(NOP) || (p->raw.id == OP(POP_TOP) && n->count && n->ops[n->count - 1].raw.id == OP(LOAD_CONST)))
            py_legacy_cleanup_note_erased(n);
        ++n->count;
        if (p->id == OP(BREAK_LOOP))
        {
            n->ops[n->count++] = *p;
        }
        if (p->id == OP(LOAD_FAST_LOAD_FAST) || p->id == OP(STORE_FAST_LOAD_FAST) || p->id == OP(STORE_FAST_STORE_FAST))
        {
            uint32_t id = p->id;
            p->id = id == OP(LOAD_FAST_LOAD_FAST) ? OP(LOAD_FAST) : OP(STORE_FAST);
            p->arg = p->raw_arg >> 4;
            p->flags |= PY_RELEASE_SPLIT;
            n->ops[n->count] = *p;
            n->ops[n->count].id = id == OP(STORE_FAST_STORE_FAST) ? OP(STORE_FAST) : OP(LOAD_FAST);
            n->ops[n->count++].arg = p->raw_arg & 15;
        }
        else if (p->flags & PY_RELEASE_SPLIT)
        {
            n->ops[n->count] = *p;
            n->ops[n->count].id = p->raw.id == OP(STORE_FAST_STORE_FAST) ? OP(STORE_FAST) : OP(LOAD_FAST);
            n->ops[n->count++].arg = p->raw_arg & 15;
        }
        if (p->id == OP(RETURN_CONST))
        {
            p->id = OP(LOAD_CONST);
            n->ops[n->count] = *p;
            n->ops[n->count].id = OP(RETURN_VALUE);
            n->ops[n->count++].flags |= PY_STOP;
        }
        else if (p->id == OP(RETURN_VALUE) || p->id == OP(RAISE_VARARGS) || p->id == OP(RERAISE))
            p->flags |= PY_STOP;
        off += ins.size;
    }
    if (!py314_fold_with(v, n, a, r)) return false;
    n->offsets[v->metadata.code_size / stride] = (uint32_t)n->count;
    for (size_t i = 0; i < n->count; i++)
        if (n->ops[i].flags & (PY_JUMP | PY_SETUP))
        {
            uint32_t target = n->ops[i].target;
            if (target >= v->metadata.code_size || target % stride || n->offsets[target / stride] == PY_NO_INDEX)
            {
                py_reason(r, n->ops + i, "normalizer jump target is not a boundary");
                return false;
            }
            if (v->mode == XXBYTE_PYTHON_MODE(3, 14)
                && !strcmp(xxbyte_python_opname(v->mode, v->code[target]), "NOT_TAKEN"))
            {
                py_reason(r, n->ops + i, "3.14 jump enters a NOT_TAKEN marker instead of a source branch target");
                return false;
            }
            n->ops[i].target = n->offsets[target / stride];
        }
    return v->mode > XXBYTE_PYTHON_MODE(3, 7) || py_legacy_loops(n, a, work, r);
}
