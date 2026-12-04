/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* CPython 2.7 compiler stack accounting for a flat stream of with suites.
 * SETUP_WITH reserves four slots beyond its input manager; cleanup consumes
 * four, retaining one compiler-history slot per suite. The normal cleanup
 * entry dominates the exceptional entry by one slot in this acyclic shape.
 * Branches, loops, other protected blocks and early exits need another proof.
 * Input admission and the recovered cleanup-owner proof have already run. */
static unsigned p27_manager_shape(p27_source *s, size_t index)
{
    p27_code *c = s->codes + index;
    if (c->manager_shape) return c->manager_shape;
    size_t managers = 0; bool flat = true;
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) { assign_fail(s, index, pc, "manager stack-history work limit"); return c->manager_shape = 4; }
        --s->work;
        const xxbyte_instruction *op = c->ops + pc;
        if (op->id == OP(SETUP_WITH)) ++managers;
        else if ((op->operand_count && op->operands[0].type == XXBYTE_OPERAND_BRANCH)
            || op->id == OP(BREAK_LOOP) || op->id == OP(RAISE_VARARGS)
            || (op->id == OP(RETURN_VALUE) && pc + 1 != c->count)) flat = false;
    }
    return c->manager_shape = !managers ? 1 : flat ? 2 : 3;
}
static bool p27_manager_stack(p27_source *s, size_t index, size_t *deepest)
{
    p27_code *c = s->codes + index;
    if (!c->flow || !c->flow->managers) return true;
    unsigned shape = p27_manager_shape(s, index);
    if (shape == 4) return false;
    if (shape == 3) return true; /* new complex targets are refused at entry */
    if (shape != 2 || c->view.mode != XXBYTE_PYTHON_MODE(2, 7))
        return assign_fail(s, index, 0, "manager count/release differs from its protocol");
    if (c->count > s->work) return assign_fail(s, index, 0, "manager literal-history work limit");
    s->work -= c->count;
    uint32_t *peaks = xdc_arena_alloc(&s->arena, c->count * sizeof(*peaks));
    if (!peaks) return assign_fail(s, index, 0, "manager literal-history allocation limit");
    memset(peaks, 0, c->count * sizeof(*peaks));
    for (p27_value *v = c->literals; v; v = v->literal_next) {
        if (!s->work) return assign_fail(s, index, 0, "manager literal-history work limit");
        --s->work;
        if (v->extra >= c->count) return assign_fail(s, index, 0, "manager literal origin is outside code");
        size_t need = (v->flags & (N_DIRECT | N_IGNORE)) ? 1 : p27_fold_depth(s, v);
        if (need == SIZE_MAX || need > 65535) return assign_fail(s, index, v->extra, "manager literal peak is not proven");
        if (need > peaks[v->extra]) peaks[v->extra] = (uint32_t)need;
    }
    size_t ends[FLOW_MAX_FRAMES], nested = 0, managers = 0, maximum = 0;
    int64_t depth = 0;
    for (size_t pc = 0; pc < c->count; pc++) {
        if (!s->work) return assign_fail(s, index, pc, "manager stack replay work limit");
        --s->work;
        const xxbyte_instruction *op = c->ops + pc;
        uint32_t id = op->id; xxbyte_python_stack_info effect;
        if (id == OP(SETUP_WITH)) {
            size_t target = flow_target(c, pc);
            if (op->operand_count != 1 || target == SIZE_MAX || target <= pc + 2 || target >= c->count - 1
                || c->ops[target].id != OP(WITH_CLEANUP) || c->ops[target].operand_count
                || c->ops[target + 1].id != OP(END_FINALLY) || c->ops[target + 1].operand_count
                || c->ops[target - 2].id != OP(POP_BLOCK) || c->ops[target - 2].operand_count
                || c->ops[target - 1].id != OP(LOAD_CONST) || nested >= FLOW_MAX_FRAMES)
                return assign_fail(s, index, pc, "manager stack replay has an unowned cleanup");
            const xxbyte_instruction *nil = c->ops + target - 1;
            if (nil->operand_count != 1 || nil->operands[0].extra >= c->view.metadata.const_count)
                return assign_fail(s, index, pc, "manager sentinel operand is not proven");
            xxbyte_python_object_desc object;
            if (xxbyte_python_object_info(s->file, member(s, c, F(CONSTS), (uint32_t)nil->operands[0].extra), &object) != XXBYTE_STATUS_OK
                || object.kind != XXBYTE_PYTHON_OBJECT_NONE)
                return assign_fail(s, index, pc, "manager sentinel is not None");
            ends[nested++] = target; ++managers;
            memset(&effect, 0, sizeof(effect)); effect.net = 4; effect.minimum_depth = 1;
        } else if (id == OP(WITH_CLEANUP)) {
            if (!nested || ends[nested - 1] != pc || pc + 1 >= c->count || c->ops[pc + 1].id != OP(END_FINALLY))
                return assign_fail(s, index, pc, "manager cleanup has no stack owner");
            memset(&effect, 0, sizeof(effect)); effect.net = -1; effect.minimum_depth = 4;
        } else if (id == OP(END_FINALLY)) {
            if (!nested || ends[nested - 1] + 1 != pc)
                return assign_fail(s, index, pc, "manager end has no stack owner");
            --nested; memset(&effect, 0, sizeof(effect)); effect.net = -3; effect.minimum_depth = 3;
        } else {
            if (id == OP(POP_BLOCK) && (!nested || ends[nested - 1] < 2 || ends[nested - 1] - 2 != pc))
                return assign_fail(s, index, pc, "manager block pop has no stack owner");
            if (xxbyte_python_stack_effect(c->view.mode, op, 0, &effect) != XXBYTE_STATUS_OK)
                return assign_fail(s, index, pc, "manager opcode stack effect is not proven");
        }
        if (effect.minimum_depth > (uint64_t)depth || effect.net < -65535 || effect.net > 65535)
            return assign_fail(s, index, pc, "manager compiler stack operand/depth is invalid");
        if (id == OP(LOAD_CONST)) {
            size_t need = peaks[pc] ? peaks[pc] : 1;
            if (need > 65535u - (size_t)depth) return assign_fail(s, index, pc, "manager compiler literal stack limit");
            if ((size_t)depth + need > maximum) maximum = (size_t)depth + need;
        }
        depth += effect.net;
        if (depth < 0 || depth > 65535) return assign_fail(s, index, pc, "manager compiler stack limit");
        if ((size_t)depth > maximum) maximum = (size_t)depth;
    }
    if (nested || managers != c->flow->managers || depth != (int64_t)managers)
        return assign_fail(s, index, 0, "manager compiler cleanup depth does not close");
    if (maximum != (size_t)c->view.metadata.stacksize)
        return assign_fail(s, index, 0, "manager compiler stack history differs from declared stack size");
    if (*deepest != maximum) c->defs->new_forms = true;
    *deepest = maximum;
    return true;
}
