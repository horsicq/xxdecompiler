/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Part of xxdecompiler_pseudoc_x64.c, which includes it once: the instructions
 * of a compiler's C that it names by a function of the compiler
 * (xxdecompiler_pseudoc_intrinsic.h). C modes only. */

/* The call itself. effects: XDC_IR_EFFECT_UNKNOWN makes it a barrier. */
static xdc_ir_id intrinsic(x64_lifter *l, unsigned id, unsigned bits, const xdc_ir_id *args, size_t count, unsigned effects)
{
    xdc_ir_id in[8] = {xdc_ir_read(l->graph, XDC_X64_MEMORY)};
    if (count > 7) return XDC_IR_NONE;
    for (size_t i = 0; i < count; i++)
        if ((in[i + 1] = args[i]) == XDC_IR_NONE) return XDC_IR_NONE;
    const xdc_ir_id call = xdc_ir_make(l->graph, XDC_IR_CALL, bits ? integer(bits) : memory_type(), in, count + 1, XDC_INTRINSIC_ADDRESS + id, origin(l, 0));
    if (call == XDC_IR_NONE || !xdc_ir_name(l->graph, call, xdc_intrinsic_name(id))) return XDC_IR_NONE;
    l->graph->nodes[call].intrinsic = (unsigned char)id;
    l->graph->nodes[call].effects = effects;
    if (effects & (XDC_IR_EFFECT_WRITE | XDC_IR_EFFECT_UNKNOWN)) {
        xdc_ir_id deps[] = {in[0], call};
        if (!xdc_ir_write(l->graph, XDC_X64_MEMORY, xdc_ir_make(l->graph, XDC_IR_MEMORY_CLOBBER, memory_type(), deps, 2, 0, origin(l, 0)))) return XDC_IR_NONE;
    }
    return call;
}
static bool undefined_flags(x64_lifter *l, unsigned which)
{
    for (unsigned i = 0; i < 5; i++)
        if ((which >> i & 1) && !xdc_ir_write(l->graph, XDC_X64_CF + i, make(l, XDC_IR_UNDEFINED, 1, NULL, 0, 0, XDC_X64_CF + i))) return false;
    return true;
}
/* The value of a sum of constants as it was built. */
static bool intrinsic_constant(const x64_lifter *l, xdc_ir_id id, uint64_t *value, unsigned depth)
{
    if (id >= l->graph->node_count || depth > 8) return false;
    const xdc_ir_node *n = l->graph->nodes + id;
    uint64_t a, b;
    if (n->op == XDC_IR_CONSTANT) return *value = n->immediate, true;
    if (n->op == XDC_IR_ADD && n->input_count == 2) {
        if (!intrinsic_constant(l, n->inputs[0], &a, depth + 1) || !intrinsic_constant(l, n->inputs[1], &b, depth + 1)) return false;
        return *value = (a + b) & xdc_pc_width_mask(n->type.bits), true;
    }
    return (n->op == XDC_IR_ZEXT || n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC) && intrinsic_constant(l, n->inputs[0], value, depth + 1) && (*value &= xdc_pc_width_mask(n->type.bits), true);
}
/* The offset of a word in the thread's block of Windows (FS of a 32-bit
 * program, GS of a 64-bit one), which the compilers read by __readfsdword and
 * its like; NONE for any other operand. A write to FS:[0] registers an
 * exception handler, which is no store of C's: it stays refused. */
static xdc_ir_id thread_offset(x64_lifter *l, const cdisasm_opcode *p, bool write)
{
    cdisasm_opcode place = *p;
    uint64_t at = 0;
    if (!l->input->c_division || l->machine || !l->input->windows_thread || p->type != CDISASM_OPERAND_MEMORY || p->segment_reg != (l->gpr == 32 ? CDISASM_X86_REG_FS : CDISASM_X86_REG_GS) || l->gpr == 16)
        return XDC_IR_NONE;
    place.segment_reg = 0;
    const xdc_ir_id offset = address(l, &place);
    if (offset == XDC_IR_NONE) return offset;
    const bool known = intrinsic_constant(l, offset, &at, 0);
    if ((write || l->gpr == 64) && (!known || at > 0x7fffffff || (write && !at))) return XDC_IR_NONE;
    return known ? xdc_ir_constant(l->graph, 32, at) : offset;
}
static xdc_ir_id thread_read(x64_lifter *l, xdc_ir_id offset, unsigned bits)
{
    const unsigned width = bits == 8 ? 0 : bits == 16 ? 1 : bits == 32 ? 2 : 3;
    if (bits == 64 && l->gpr != 64) return XDC_IR_NONE;
    return intrinsic(l, (l->gpr == 32 ? XDC_INTRINSIC_READ_FS8 : XDC_INTRINSIC_READ_GS8) + width, bits, &offset, 1, XDC_IR_EFFECT_READ);
}
static bool thread_write(x64_lifter *l, xdc_ir_id offset, xdc_ir_id value, unsigned bits)
{
    const unsigned width = bits == 8 ? 0 : bits == 16 ? 1 : bits == 32 ? 2 : 3;
    const xdc_ir_id args[] = {offset, value};
    if (bits == 64 && l->gpr != 64) return false;
    return intrinsic(l, (l->gpr == 32 ? XDC_INTRINSIC_WRITE_FS8 : XDC_INTRINSIC_WRITE_GS8) + width, 0, args, 2, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE;
}
/* The operand's address as a pointer to what the instruction updates. */
static xdc_ir_id atomic_address(x64_lifter *l, const cdisasm_opcode *p, unsigned bits)
{
    if (p->type != CDISASM_OPERAND_MEMORY || p->size * 8 != bits || (p->segment_reg && (p->segment_reg == CDISASM_X86_REG_FS || p->segment_reg == CDISASM_X86_REG_GS))) return XDC_IR_NONE;
    const xdc_ir_id at = address(l, p);
    return at == XDC_IR_NONE ? at : xdc_ir_make(l->graph, XDC_IR_COPY, (xdc_ir_type){l->gpr, XDC_IR_POINTER, false, bits, false}, &at, 1, 0, origin(l, 1));
}
/* A register's earlier value nothing states (never written, or left by a call). */
static bool states_nothing(const x64_lifter *l, xdc_ir_id id)
{
    for (unsigned i = 0; id < l->graph->node_count && i < 4; i++) {
        const xdc_ir_node *n = l->graph->nodes + id;
        if (n->op == XDC_IR_UNDEFINED) return true;
        if (n->op != XDC_IR_TRUNC) return false;
        id = n->inputs[0];
    }
    return false;
}
static x64_scan_site *scan_at(x64_lifter *l, uint64_t address)
{
    for (size_t i = 0; i < l->scan_count; i++)
        if (l->scans[i].address == address) return l->scans + i;
    return NULL;
}
/* BSR and BSF leave the destination as it was where no bit is set; TZCNT and
 * LZCNT count the operand's width there. */
static bool bit_scan(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const unsigned bits = p->size * 8;
    const bool reverse = d->name_id == CDISASM_X86_NAME_BSR || d->name_id == CDISASM_X86_NAME_LZCNT, count = d->name_id == CDISASM_X86_NAME_TZCNT || d->name_id == CDISASM_X86_NAME_LZCNT;
    if (d->operand_count != 2 || p->type != CDISASM_OPERAND_REGISTER || (bits != 16 && bits != 32 && bits != 64) || (bits == 64 && l->gpr != 64)) return false;
    const xdc_ir_id source = read_operand(l, p + 1, bits), old = read_operand(l, p, bits);
    if (source == XDC_IR_NONE || old == XDC_IR_NONE) return false;
    const xdc_ir_id zero = binary(l, XDC_IR_EQ, 1, source, xdc_ir_constant(l->graph, bits, 0)), wide = resize(l, source, bits, bits == 64 ? 64 : 32, false);
    const xdc_ir_id found = intrinsic(l, (reverse ? XDC_INTRINSIC_HIGHEST_BIT32 : XDC_INTRINSIC_LOWEST_BIT32) + (bits == 64), 32, &wide, 1, 0);
    if (found == XDC_IR_NONE) return false;
    xdc_ir_id value = resize(l, found, 32, bits, false);
    if (count) {
        if (reverse) value = binary(l, XDC_IR_SUB, bits, xdc_ir_constant(l->graph, bits, bits - 1), value);
        xdc_ir_id args[] = {zero, xdc_ir_constant(l->graph, bits, bits), value};
        value = make(l, XDC_IR_SELECT, bits, args, 3, 0, 0);
        if (value == XDC_IR_NONE || !undefined_flags(l, X64_FLAG_ALL) || !xdc_ir_write(l->graph, XDC_X64_CF, zero) ||
            !xdc_ir_write(l->graph, XDC_X64_ZF, binary(l, XDC_IR_EQ, 1, value, xdc_ir_constant(l->graph, bits, 0))))
            return false;
        return write_register(l, p->reg, value);
    }
    x64_scan_site *site = scan_at(l, d->address);
    if (!site && l->scan_count < sizeof(l->scans) / sizeof(l->scans[0])) {
        site = l->scans + l->scan_count++;
        *site = (x64_scan_site){d->address, XDC_IR_NONE, XDC_IR_NONE, false, false};
    }
    if (site) site->source = source, site->old = old;
    if (!states_nothing(l, old) && !(site && (site->nonzero || site->stale))) {
        xdc_ir_id args[] = {zero, old, value};
        value = make(l, XDC_IR_SELECT, bits, args, 3, 0, 0);
    }
    return value != XDC_IR_NONE && undefined_flags(l, X64_FLAG_ALL) && xdc_ir_write(l->graph, XDC_X64_ZF, zero) && write_register(l, p->reg, value);
}
static bool same_value(const xdc_ir_graph *, xdc_ir_id, xdc_ir_id, unsigned);
static bool is_zero(const xdc_ir_graph *g, xdc_ir_id id)
{
    id = xdc_ir_resolve(g, id);
    return id < g->node_count && g->nodes[id].op == XDC_IR_CONSTANT && !g->nodes[id].immediate;
}
/* The value whose low bits are not 0 exactly where those of this one are not. */
static xdc_ir_id scanned(const xdc_ir_graph *g, xdc_ir_id id, unsigned *bits)
{
    for (unsigned depth = 0; depth < 32; depth++) {
        id = xdc_ir_resolve(g, id);
        if (id >= g->node_count) return id;
        const xdc_ir_node *n = g->nodes + id;
        if (!n->input_count) return id;
        const unsigned from = g->nodes[xdc_ir_resolve(g, n->inputs[0])].type.bits;
        if (n->op == XDC_IR_COPY || n->op == XDC_IR_TRUNC) {
        } else if (n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) {
            if (*bits > from) *bits = from;
        } else if ((n->op == XDC_IR_AND || n->op == XDC_IR_OR) && xdc_ir_resolve(g, n->inputs[0]) == xdc_ir_resolve(g, n->inputs[1])) {
        } else if ((n->op == XDC_IR_SUB || n->op == XDC_IR_OR || n->op == XDC_IR_ADD) && is_zero(g, n->inputs[1])) {
        } else return id;
        id = n->inputs[0];
    }
    return id;
}
/* Taking the edge from `block` to its successor `arm` says that the value is not 0. */
static bool edge_nonzero(const xdc_ir_graph *g, uint32_t block, uint32_t to, xdc_ir_id value, unsigned bits)
{
    const xdc_ir_block *b = g->blocks + block;
    if (b->terminator != XDC_IR_BRANCH || b->successors[0] == b->successors[1]) return false;
    bool holds = b->successors[0] == to;
    xdc_ir_id c = xdc_ir_resolve(g, b->condition);
    for (unsigned depth = 0; depth < 8 && c < g->node_count; depth++) {
        const xdc_ir_node *n = g->nodes + c;
        if (n->input_count != 2) return false;
        const xdc_ir_node *one = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
        if (n->op == XDC_IR_XOR && n->type.bits == 1 && one->op == XDC_IR_CONSTANT && (one->immediate & 1)) holds = !holds;
        else if ((n->op == XDC_IR_EQ || n->op == XDC_IR_NE) && is_zero(g, n->inputs[1])) {
            if (n->op == XDC_IR_EQ) holds = !holds;
            unsigned width = g->nodes[xdc_ir_resolve(g, n->inputs[0])].type.bits;
            if (width > 1) {
                const xdc_ir_id tested = scanned(g, n->inputs[0], &width);
                return holds && width == bits && same_value(g, tested, value, 12);
            }
        } else return false;
        c = xdc_ir_resolve(g, n->inputs[0]);
    }
    return false;
}
static bool nonzero_at(const xdc_ir_graph *g, xdc_ir_id value, unsigned bits, uint32_t block, unsigned depth)
{
    value = scanned(g, value, &bits);
    if (value >= g->node_count || block >= g->block_count) return false;
    const xdc_ir_node *n = g->nodes + value;
    const uint64_t mask = xdc_pc_width_mask(bits);
    if (n->facts_reached && (n->facts.known & n->facts.value & mask)) return true;
    if (n->op == XDC_IR_OR)
        for (unsigned k = 0; k < 2; k++) {
            const xdc_ir_node *part = g->nodes + xdc_ir_resolve(g, n->inputs[k]);
            if (part->op == XDC_IR_CONSTANT && (part->immediate & mask)) return true;
        }
    /* The nearest places every path passes first. */
    uint32_t at = block;
    for (size_t limit = 0; limit < g->block_count && at < g->block_count; limit++) {
        const xdc_ir_block *b = g->blocks + at;
        if (b->predecessor_count == 1 && edge_nonzero(g, b->predecessors[0], at, value, bits)) return true;
        if (n->op == XDC_IR_PHI && n->block == at) {
            /* A loop's variable: each way in says it of what it brings. */
            if (depth >= 3 || !at || n->input_count != b->predecessor_count) return false;
            for (size_t p = 0; p < b->predecessor_count; p++) {
                unsigned width = bits;
                const xdc_ir_id in = scanned(g, n->inputs[p], &width);
                if (!g->blocks[b->predecessors[p]].reachable || edge_nonzero(g, b->predecessors[p], at, in, width)) continue;
                if (!nonzero_at(g, in, width, b->predecessors[p], depth + 1)) return false;
            }
            return true;
        }
        if (n->block == at || !at || b->immediate_dominator == at) return false;
        at = b->immediate_dominator;
    }
    return false;
}
bool xdc_x86_nonzero_at(const xdc_ir_graph *g, xdc_ir_id value, uint32_t block)
{
    return nonzero_at(g, value, g->nodes[value].type.bits, block, 0);
}
static void prove_scans(x64_lifter *l)
{
    const xdc_ir_graph *g = l->graph;
    for (size_t i = 0; i < l->scan_count; i++) {
        const uint64_t at = l->scans[i].address;
        const size_t offset = (size_t)(at - l->input->address);
        if (l->scans[i].source < g->node_count && offset < l->input->code_size)
            l->scans[i].nonzero = nonzero_at(g, l->scans[i].source, g->nodes[l->scans[i].source].type.bits, l->blocks[offset], 0);
        xdc_ir_id old = xdc_ir_resolve(g, l->scans[i].old);
        while (old < g->node_count && g->nodes[old].op == XDC_IR_TRUNC) old = xdc_ir_resolve(g, g->nodes[old].inputs[0]);
        l->scans[i].stale = l->input->c_division && (l->gpr == 64 || (l->gpr == 32 && (l->input->undefined_registers & 1))) && old < g->node_count && old == xdc_ir_resolve(g, g->initial[0]);
    }
}
/* A frame register, or the stack pointer itself: what it leads to no other
 * thread sees, unless the function hands it out. */
static bool frame_operand(const x64_lifter *l, const cdisasm_opcode *p)
{
    if (p->base_reg == CDISASM_X86_REG_ESP || p->base_reg == CDISASM_X86_REG_RSP) return true;
    if (p->base_reg != CDISASM_X86_REG_EBP && p->base_reg != CDISASM_X86_REG_RBP) return false;
    for (size_t i = 0; i < l->instruction_count; i++) {
        const cdisasm_instruction *d = l->instructions + i;
        if (d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || d->opcode[0].reg != p->base_reg) continue;
        const unsigned from = d->name_id == CDISASM_X86_NAME_MOV && d->opcode[1].type == CDISASM_OPERAND_REGISTER ? d->opcode[1].reg : d->name_id == CDISASM_X86_NAME_LEA ? d->opcode[1].base_reg : 0;
        if (from == CDISASM_X86_REG_ESP || from == CDISASM_X86_REG_RSP) return true;
    }
    return false;
}
/* The accumulator after CMPXCHG: a 32-bit one leaves the upper half of RAX to
 * whether it stored. */
static bool write_accumulator(x64_lifter *l, xdc_ir_id value, unsigned bits)
{
    if (bits == 32 && l->gpr == 64) {
        xdc_ir_id in[] = {make(l, XDC_IR_UNDEFINED, 64, NULL, 0, 0, 0), value};
        return xdc_ir_write(l->graph, 0, make(l, XDC_IR_INSERT, 64, in, 2, 0, 0));
    }
    return write_register(l, bits == 8 ? CDISASM_X86_REG_AL : bits == 16 ? CDISASM_X86_REG_AX : bits == 32 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX, value);
}
/* An update with LOCK, or XCHG, which has it built in. 1 done, 0 none of
 * these, -1 refused. */
static int atomic_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    const cdisasm_opcode *p = d->opcode;
    const unsigned bits = p->size * 8, name = d->name_id, barrier = XDC_IR_EFFECT_UNKNOWN;
    const bool locked = (d->opcode_flags & CDISASM_PREFIX_EFFECTIVE_LOCK) != 0;
    if (d->opcode_flags & (CDISASM_PREFIX_EFFECTIVE_REP | CDISASM_PREFIX_EFFECTIVE_REPNE | CDISASM_PREFIX_HLE_MASK | CDISASM_PREFIX_APX_NDD | CDISASM_PREFIX_APX_NF | CDISASM_PREFIX_APX_ZU | CDISASM_X86_INSTRUCTION_FLAG_OPERANDS_OPAQUE |
                           CDISASM_PREFIX_ADDRESS_SIZE))
        return 0;
    if (!d->operand_count) return 0;
    if (name == CDISASM_X86_NAME_XCHG && d->operand_count == 2) {
        const cdisasm_opcode *m = p->type == CDISASM_OPERAND_MEMORY ? p : p + 1, *r = p->type == CDISASM_OPERAND_MEMORY ? p + 1 : p;
        if (m->type != CDISASM_OPERAND_MEMORY || r->type != CDISASM_OPERAND_REGISTER || (!locked && frame_operand(l, m))) return 0;
        if (bits != 8 && bits != 16 && bits != 32 && bits != 64) return -1;
        const xdc_ir_id args[] = {atomic_address(l, m, bits), read_operand(l, r, bits)};
        return write_register(l, r->reg, intrinsic(l, XDC_INTRINSIC_SWAP8 + (bits == 8 ? 0 : bits == 16 ? 1 : bits == 32 ? 2 : 3), bits, args, 2, barrier)) ? 1 : -1;
    }
    if (!locked) return 0;
    if (name == CDISASM_X86_NAME_CMPXCHG8B) {
        if (l->gpr != 32) return -1;
        xdc_ir_id pair[2], halves[] = {read_register(l, CDISASM_X86_REG_EBX), read_register(l, CDISASM_X86_REG_ECX), read_register(l, CDISASM_X86_REG_EAX), read_register(l, CDISASM_X86_REG_EDX)};
        for (unsigned i = 0; i < 2; i++) {
            xdc_ir_id in[] = {resize(l, halves[2 * i], 32, 64, false), halves[2 * i + 1]};
            pair[i] = make(l, XDC_IR_INSERT, 64, in, 2, 32, 0);
        }
        const xdc_ir_id args[] = {atomic_address(l, p, 64), pair[0], pair[1]}, old = intrinsic(l, XDC_INTRINSIC_COMPARE_SWAP64, 64, args, 3, barrier);
        if (old == XDC_IR_NONE) return -1;
        return xdc_ir_write(l->graph, XDC_X64_ZF, binary(l, XDC_IR_EQ, 1, old, pair[1])) && write_register(l, CDISASM_X86_REG_EAX, resize(l, old, 64, 32, false)) &&
                       write_register(l, CDISASM_X86_REG_EDX, make(l, XDC_IR_EXTRACT, 32, &old, 1, 32, 0))
                   ? 1
                   : -1;
    }
    if ((bits != 8 && bits != 16 && bits != 32 && bits != 64) || p->type != CDISASM_OPERAND_MEMORY) return -1;
    const unsigned width = bits == 8 ? 0 : bits == 16 ? 1 : bits == 32 ? 2 : 3;
    const bool sp = p->base_reg == CDISASM_X86_REG_ESP || p->base_reg == CDISASM_X86_REG_RSP;
    if (sp && !p->index_reg && d->operand_count == 2 && p[1].type == CDISASM_OPERAND_IMMEDIATE && !p[1].imm &&
        (name == CDISASM_X86_NAME_OR || name == CDISASM_X86_NAME_ADD || name == CDISASM_X86_NAME_SUB || name == CDISASM_X86_NAME_XOR))
        /* Nothing is added to a word of this function's stack: a fence. */
        return intrinsic(l, XDC_INTRINSIC_FENCE, 0, NULL, 0, barrier) != XDC_IR_NONE && undefined_flags(l, X64_FLAG_ALL) ? 1 : -1;
    const xdc_ir_id at = atomic_address(l, p, bits);
    if (at == XDC_IR_NONE) return -1;
    if (d->operand_count == 1) {
        const bool up = name == CDISASM_X86_NAME_INC;
        if (!up && name != CDISASM_X86_NAME_DEC) return -1;
        const xdc_ir_id one = xdc_ir_constant(l->graph, bits, 1);
        xdc_ir_id args[] = {at, xdc_ir_constant(l->graph, bits, up ? 1 : xdc_pc_width_mask(bits))}, old, now;
        if (bits >= 32) {
            now = intrinsic(l, (up ? XDC_INTRINSIC_INCREMENT32 : XDC_INTRINSIC_DECREMENT32) + (bits == 64), bits, args, 1, barrier);
            if (now == XDC_IR_NONE) return -1;
            old = binary(l, up ? XDC_IR_SUB : XDC_IR_ADD, bits, now, one);
        } else {
            old = intrinsic(l, XDC_INTRINSIC_ADD8 + width, bits, args, 2, barrier);
            if (old == XDC_IR_NONE) return -1;
            now = binary(l, up ? XDC_IR_ADD : XDC_IR_SUB, bits, old, one);
        }
        return flags_defined(l, old, one, now, bits, up ? 1 : -1, X64_FLAG_ALL & ~X64_FLAG_CF) ? 1 : -1;
    }
    if (d->operand_count != 2) return -1;
    if (name == CDISASM_X86_NAME_BTS || name == CDISASM_X86_NAME_BTR) {
        if (bits != 32 && bits != 64) return -1;
        /* A bit number in a register reaches past the word, for the function as for the instruction. */
        const xdc_ir_id args[] = {at, p[1].type == CDISASM_OPERAND_IMMEDIATE ? xdc_ir_constant(l->graph, bits, p[1].imm & (bits - 1)) : read_operand(l, p + 1, bits)};
        const xdc_ir_id was = intrinsic(l, (name == CDISASM_X86_NAME_BTS ? XDC_INTRINSIC_BIT_SET32 : XDC_INTRINSIC_BIT_RESET32) + (bits == 64), 8, args, 2, barrier);
        if (was == XDC_IR_NONE) return -1;
        return undefined_flags(l, X64_FLAG_ALL & ~(1u << (XDC_X64_ZF - XDC_X64_CF))) && xdc_ir_write(l->graph, XDC_X64_CF, binary(l, XDC_IR_NE, 1, was, xdc_ir_constant(l->graph, 8, 0))) ? 1 : -1;
    }
    const xdc_ir_id value = read_operand(l, p + 1, bits);
    if (value == XDC_IR_NONE) return -1;
    if (name == CDISASM_X86_NAME_CMPXCHG) {
        const xdc_ir_id expected = read_register(l, bits == 8 ? CDISASM_X86_REG_AL : bits == 16 ? CDISASM_X86_REG_AX : bits == 32 ? CDISASM_X86_REG_EAX : CDISASM_X86_REG_RAX);
        const xdc_ir_id args[] = {at, value, expected}, old = intrinsic(l, XDC_INTRINSIC_COMPARE_SWAP8 + width, bits, args, 3, barrier);
        if (old == XDC_IR_NONE) return -1;
        return flags(l, expected, old, binary(l, XDC_IR_SUB, bits, expected, old), bits, -1) && write_accumulator(l, old, bits) ? 1 : -1;
    }
    unsigned base;
    xdc_ir_op op;
    switch (name) {
        case CDISASM_X86_NAME_XADD:
        case CDISASM_X86_NAME_ADD: base = XDC_INTRINSIC_ADD8, op = XDC_IR_ADD; break;
        case CDISASM_X86_NAME_SUB: base = XDC_INTRINSIC_ADD8, op = XDC_IR_SUB; break;
        case CDISASM_X86_NAME_OR: base = XDC_INTRINSIC_OR8, op = XDC_IR_OR; break;
        case CDISASM_X86_NAME_AND: base = XDC_INTRINSIC_AND8, op = XDC_IR_AND; break;
        case CDISASM_X86_NAME_XOR: base = XDC_INTRINSIC_XOR8, op = XDC_IR_XOR; break;
        default: return -1;
    }
    const xdc_ir_id args[] = {at, op == XDC_IR_SUB ? binary(l, XDC_IR_SUB, bits, xdc_ir_constant(l->graph, bits, 0), value) : value};
    const xdc_ir_id old = intrinsic(l, base + width, bits, args, 2, barrier);
    if (old == XDC_IR_NONE || !flags(l, old, value, binary(l, op, bits, old, value), bits, op == XDC_IR_ADD ? 1 : op == XDC_IR_SUB ? -1 : 0)) return -1;
    return name != CDISASM_X86_NAME_XADD || write_register(l, p[1].reg, old) ? 1 : -1;
}
/* INT 29h ends the program (__fastfail), and UD2 is where a compiler ends a
 * path that is never taken. */
static bool stops_program(const x64_lifter *l, const cdisasm_instruction *d)
{
    return l->input->c_division && !l->machine && l->gpr != 16 &&
           (d->name_id == CDISASM_X86_NAME_UD2 ||
            (d->name_id == CDISASM_X86_NAME_INT && l->input->windows_thread && d->operand_count == 1 && d->opcode[0].type == CDISASM_OPERAND_IMMEDIATE && d->opcode[0].imm == 0x29));
}
/* A call behind which the function's code ends never returns. */
static bool last_call(const x64_lifter *l, const cdisasm_instruction *d)
{
    const uint64_t next = d->address + d->opcode_size, off = next - l->input->address;
    if (d->name_id != CDISASM_X86_NAME_CALL || !l->input->c_division || l->machine || l->gpr == 16 || off > l->input->code_size) return false;
    size_t known = 0;
    while (known < 2 && off + known < l->input->code_size && (!l->input->code_valid || l->input->code_valid[off + known])) known++;
    return xdc_x86_nothing_follows(l->original->cache, next, l->input->code + off, known);
}
static bool ends_program(const x64_lifter *l, const cdisasm_instruction *d)
{
    return stops_program(l, d) || last_call(l, d);
}
/* Neither port I/O nor changes of IF affect the arithmetic flags.
 * Keep even an unused IN and order each operation against memory. */
static int real_intrinsic(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    if (d->name_id == CDISASM_X86_NAME_CLI || d->name_id == CDISASM_X86_NAME_STI) {
        const unsigned id = d->name_id == CDISASM_X86_NAME_CLI ? XDC_INTRINSIC_CLI : XDC_INTRINSIC_STI;
        return intrinsic(l, id, 0, NULL, 0, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE ? 1 : -1;
    }
    const bool input = d->name_id == CDISASM_X86_NAME_IN;
    if (!input && d->name_id != CDISASM_X86_NAME_OUT) return 0;
    const cdisasm_opcode *port = d->opcode + (input ? 1 : 0), *value = d->opcode + (input ? 0 : 1);
    if (d->operand_count != 2 || (value->size != 1 && value->size != 2)) return -1;
    const unsigned bits = value->size * 8;
    xdc_ir_id args[2] = {read_operand(l, port, 16)};
    if (input) {
        const unsigned id = bits == 8 ? XDC_INTRINSIC_IN8 : XDC_INTRINSIC_IN16;
        xdc_ir_id result = intrinsic(l, id, bits, args, 1, XDC_IR_EFFECT_UNKNOWN);
        return result != XDC_IR_NONE && write_operand(l, value, result) ? 1 : -1;
    }
    args[1] = read_operand(l, value, bits);
    const unsigned id = bits == 8 ? XDC_INTRINSIC_OUT8 : XDC_INTRINSIC_OUT16;
    return intrinsic(l, id, 0, args, 2, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE ? 1 : -1;
}
/* 1 done, 0 none of these, -1 refused. */
static int intrinsic_instruction(x64_lifter *l)
{
    const cdisasm_instruction *d = l->instruction;
    if (!l->input->c_division || l->machine) return 0;
    if (l->gpr == 16) return real_intrinsic(l);
    if (stops_program(l, d)) {
        if (d->name_id == CDISASM_X86_NAME_UD2) return xdc_ir_trap(l->graph) ? 1 : -1;
        const xdc_ir_id code = read_register(l, CDISASM_X86_REG_ECX), call = intrinsic(l, XDC_INTRINSIC_FASTFAIL, 0, &code, 1, XDC_IR_EFFECT_UNKNOWN);
        if (call == XDC_IR_NONE) return -1;
        l->graph->nodes[call].does_not_return = true;
        return xdc_ir_noreturn(l->graph) ? 1 : -1;
    }
    switch (d->name_id) {
        case CDISASM_X86_NAME_PAUSE: return intrinsic(l, XDC_INTRINSIC_PAUSE, 0, NULL, 0, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE ? 1 : -1;
        case CDISASM_X86_NAME_MFENCE: return intrinsic(l, XDC_INTRINSIC_FENCE, 0, NULL, 0, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE ? 1 : -1;
        case CDISASM_X86_NAME_LFENCE: return intrinsic(l, XDC_INTRINSIC_LOAD_FENCE, 0, NULL, 0, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE ? 1 : -1;
        case CDISASM_X86_NAME_SFENCE: return intrinsic(l, XDC_INTRINSIC_STORE_FENCE, 0, NULL, 0, XDC_IR_EFFECT_UNKNOWN) != XDC_IR_NONE ? 1 : -1;
        case CDISASM_X86_NAME_RDTSC:
        case CDISASM_X86_NAME_XGETBV: {
            const bool time = d->name_id == CDISASM_X86_NAME_RDTSC;
            const xdc_ir_id which = time ? XDC_IR_NONE : read_register(l, CDISASM_X86_REG_ECX);
            const xdc_ir_id value = intrinsic(l, time ? XDC_INTRINSIC_TIME_STAMP : XDC_INTRINSIC_XGETBV, 64, &which, time ? 0 : 1, XDC_IR_EFFECT_UNKNOWN);
            if (value == XDC_IR_NONE) return -1;
            return write_register(l, CDISASM_X86_REG_EAX, resize(l, value, 64, 32, false)) && write_register(l, CDISASM_X86_REG_EDX, make(l, XDC_IR_EXTRACT, 32, &value, 1, 32, 0)) ? 1 : -1;
        }
        case CDISASM_X86_NAME_CPUID: {
            const xdc_ir_id leaf = read_register(l, CDISASM_X86_REG_EAX), sub = read_register(l, CDISASM_X86_REG_ECX);
            static const unsigned to[] = {CDISASM_X86_REG_EAX, CDISASM_X86_REG_EBX, CDISASM_X86_REG_ECX, CDISASM_X86_REG_EDX};
            for (unsigned i = 0; i < 4; i++) {
                const xdc_ir_id args[] = {leaf, sub, xdc_ir_constant(l->graph, 32, i)};
                if (!write_register(l, to[i], intrinsic(l, XDC_INTRINSIC_CPUID, 32, args, 3, 0))) return -1;
            }
            return 1;
        }
        case CDISASM_X86_NAME_POPCNT: {
            const cdisasm_opcode *p = d->opcode;
            const unsigned bits = p->size * 8;
            if (d->operand_count != 2 || p->type != CDISASM_OPERAND_REGISTER || (bits != 16 && bits != 32 && !(bits == 64 && l->gpr == 64))) return -1;
            const xdc_ir_id source = read_operand(l, p + 1, bits);
            if (source == XDC_IR_NONE) return -1;
            const xdc_ir_id count = make(l, XDC_IR_POPCOUNT, bits, &source, 1, 0, 0);
            const xdc_ir_id clear = xdc_ir_constant(l->graph, 1, 0);
            const xdc_ir_id zero = binary(l, XDC_IR_EQ, 1, source, xdc_ir_constant(l->graph, bits, 0));
            return count != XDC_IR_NONE && write_register(l, p->reg, count) && xdc_ir_write(l->graph, XDC_X64_ZF, zero) &&
                   xdc_ir_write(l->graph, XDC_X64_CF, clear) && xdc_ir_write(l->graph, XDC_X64_PF, clear) &&
                   xdc_ir_write(l->graph, XDC_X64_SF, clear) && xdc_ir_write(l->graph, XDC_X64_OF, clear) ? 1 : -1;
        }
        case CDISASM_X86_NAME_BSR:
        case CDISASM_X86_NAME_BSF:
        case CDISASM_X86_NAME_TZCNT:
        case CDISASM_X86_NAME_LZCNT: return bit_scan(l) ? 1 : -1;
        default: return atomic_instruction(l);
    }
}
