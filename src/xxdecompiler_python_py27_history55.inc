/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* RAISE does not terminate a compiler basic block in 2.7. Its following
 * source statements survive peephole optimization. Keep them as source;
 * never grant this spelling to the discarded suffix of a RETURN_VALUE. */
static bool p27_history55_raise(const p27_code *c, size_t pc, size_t top, bool printing, bool chained)
{
    return pc && pc < c->count && !top && !printing && !chained
        && c->ops[pc - 1].id == OP(RAISE_VARARGS) && c->ops[pc - 1].operand_count
        && c->ops[pc - 1].operands[0].extra <= 3;
}
