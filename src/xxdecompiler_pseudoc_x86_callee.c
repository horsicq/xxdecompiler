/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_x86_decode.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <cdisasm/cdisasm_x86.h>
#include <stdlib.h>
#include <string.h>

#define CALLEE_DEPTH_LIMIT 5u
#define CALLEE_STEP_LIMIT 20000u
#define CALLEE_SPAN 65536u
#define DEPTH_UNKNOWN INT32_MIN

typedef struct scan_state {
    unsigned char gpr[16], xmm[16]; /* Written low bits / 4 (so 64 fits as 16, 128 as 32). */
    int32_t depth;                  /* Bytes pushed since entry; the return address is at depth 0. */
    int32_t frame;                  /* Depth EBP/RBP designates, or DEPTH_UNKNOWN. */
    int32_t base;                   /* Real mode: the depth BX designates after MOV BX, SP, or DEPTH_UNKNOWN. */
    int32_t x87;
    unsigned char left[3];  /* RAX, RDX, XMM0: what a return here would leave. */
    unsigned char width[3]; /* Its bits / 4. */
    unsigned char high;     /* AH..BH written since the entry. */
    uint32_t dead_gpr, dead_xmm; /* Left by a call on every path, not written since. */
    bool branched; /* Some path here has left the entry's straight line. */
    bool seen;
} scan_state;
/* Ordered for the join: a value left on one path outranks the others. */
enum { LEFT_ENTRY, LEFT_JUNK, LEFT_USED, LEFT_VALUE };
typedef struct scan {
    const xdc_x86_image *image;
    uint64_t base;   /* First address of the window. */
    size_t span;
    scan_state *states;
    uint32_t *queue;
    unsigned char *queued;
    size_t head, tail;
    xdc_x86_callee_contract *out;
    bool other_use[16];
    bool missing[3], value[3]; /* Per return register, over all returns. */
    bool argument_kept;        /* x86-32: some return leaves the entry value of EAX. */
    bool far_body;             /* Real mode: the body returns with RETF. */
    unsigned widest[3];
    uint64_t site;
    scan_state *at_site;
    uint64_t active[CALLEE_DEPTH_LIMIT + 1];
    unsigned depth;
    unsigned *budget;
    bool failed;
} scan;

static int gpr_index(unsigned r, unsigned *bits)
{
    if (r >= CDISASM_X86_REG_RAX && r <= CDISASM_X86_REG_R15) return *bits = 64, (int)(r - CDISASM_X86_REG_RAX);
    if (r >= CDISASM_X86_REG_EAX && r <= CDISASM_X86_REG_R15D) return *bits = 32, (int)(r - CDISASM_X86_REG_EAX);
    if (r >= CDISASM_X86_REG_AX && r <= CDISASM_X86_REG_R15W) return *bits = 16, (int)(r - CDISASM_X86_REG_AX);
    if (r >= CDISASM_X86_REG_AL && r <= CDISASM_X86_REG_BL) return *bits = 8, (int)(r - CDISASM_X86_REG_AL);
    if (r >= CDISASM_X86_REG_AH && r <= CDISASM_X86_REG_BH) return *bits = 16, (int)(r - CDISASM_X86_REG_AH);
    if (r >= CDISASM_X86_REG_SPL && r <= CDISASM_X86_REG_R15B) return *bits = 8, (int)(r - CDISASM_X86_REG_SPL + 4);
    return -1;
}
static bool high_byte(unsigned r)
{
    return r >= CDISASM_X86_REG_AH && r <= CDISASM_X86_REG_BH;
}
/* MOVSD and CMPSD name both a string and a scalar instruction. */
static bool string_form(const cdisasm_instruction *d)
{
    return (d->name_id == CDISASM_X86_NAME_MOVSD || d->name_id == CDISASM_X86_NAME_CMPSD) &&
           (d->operand_count < 2 || (d->opcode[0].type == CDISASM_OPERAND_MEMORY && d->opcode[1].type == CDISASM_OPERAND_MEMORY));
}
/* Instructions whose register effects the operands do not state, beyond those
 * the scan describes itself. */
static bool undescribed(const cdisasm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_RDTSC:
        case CDISASM_X86_NAME_RDTSCP:
        case CDISASM_X86_NAME_XGETBV:
        case CDISASM_X86_NAME_RDPMC:
        case CDISASM_X86_NAME_CMPXCHG:
        case CDISASM_X86_NAME_CMPXCHG8B:
        case CDISASM_X86_NAME_CMPXCHG16B:
        case CDISASM_X86_NAME_LODSB:
        case CDISASM_X86_NAME_LODSW:
        case CDISASM_X86_NAME_LODSD:
        case CDISASM_X86_NAME_LODSQ:
        case CDISASM_X86_NAME_SCASW:
        case CDISASM_X86_NAME_SCASD:
        case CDISASM_X86_NAME_SCASQ:
        case CDISASM_X86_NAME_XLATB:
        case CDISASM_X86_NAME_LAHF:
        case CDISASM_X86_NAME_SAHF:
        case CDISASM_X86_NAME_LOOP:
        case CDISASM_X86_NAME_LOOPE:
        case CDISASM_X86_NAME_LOOPNE:
        case CDISASM_X86_NAME_JCXZ:
        case CDISASM_X86_NAME_JECXZ:
        case CDISASM_X86_NAME_JRCXZ:
        case CDISASM_X86_NAME_SYSCALL:
        case CDISASM_X86_NAME_SYSENTER:
        case CDISASM_X86_NAME_PUSHA:
        case CDISASM_X86_NAME_PUSHAD:
        case CDISASM_X86_NAME_POPA:
        case CDISASM_X86_NAME_POPAD:
        case CDISASM_X86_NAME_MULX:
        case CDISASM_X86_NAME_XBEGIN:
        case CDISASM_X86_NAME_MONITOR:
        case CDISASM_X86_NAME_MWAIT:
        case CDISASM_X86_NAME_CBW:
        case CDISASM_X86_NAME_CWD: return true;
        default: return false;
    }
}
static int xmm_index(unsigned r, bool *wide)
{
    *wide = r >= CDISASM_X86_REG_YMM0 && r < CDISASM_X86_REG_YMM0 + 16;
    if (*wide) return (int)(r - CDISASM_X86_REG_YMM0);
    return r >= CDISASM_X86_REG_XMM0 && r < CDISASM_X86_REG_XMM0 + 16 ? (int)(r - CDISASM_X86_REG_XMM0) : -1;
}
static bool callee_saved(const scan *s, int r)
{
    if (s->image->mode == 16) return r >= 5 && r <= 7;
    return r == 3 || r == 5 || ((r == 6 || r == 7) && !s->image->sysv) || (s->image->mode == 64 && r >= 12);
}
static void read_gpr(scan *s, const scan_state *state, int r, unsigned bits, bool home)
{
    if (r < 0 || r == 4 || !s->out || state->gpr[r] * 4u >= bits) return;
    if (bits > s->out->gpr_bits[r]) s->out->gpr_bits[r] = bits;
    if (home) s->out->home_only[r] = true;
    else s->other_use[r] = true;
}
static void read_xmm(scan *s, const scan_state *state, int r, unsigned bits)
{
    if (r < 0 || !s->out || state->xmm[r] * 4u >= bits) return;
    if (bits > s->out->xmm_bits[r]) s->out->xmm_bits[r] = bits;
}
static void write_gpr(scan *s, scan_state *state, int r, unsigned bits)
{
    if (r < 0) return;
    if (bits == 32 && s->image->mode == 64) bits = 64;
    if (s->out) s->out->gpr_written |= UINT32_C(1) << r;
    state->dead_gpr &= ~(UINT32_C(1) << r);
    if (state->gpr[r] * 4u < bits) state->gpr[r] = (unsigned char)(bits / 4);
    if (r == 5) state->frame = DEPTH_UNKNOWN;
    if (r == 3) state->base = DEPTH_UNKNOWN;
}
static void enqueue(scan *s, uint64_t address, const scan_state *from)
{
    if (address < s->base || address - s->base >= s->span) {
        if (s->out) s->out->complete = false, s->out->path_lost = true;
        return;
    }
    size_t at = (size_t)(address - s->base);
    scan_state *to = s->states + at;
    bool changed = false;
    if (!to->seen) {
        *to = *from;
        to->seen = true;
        changed = true;
    } else {
        for (unsigned i = 0; i < 16; i++) {
            if (from->gpr[i] < to->gpr[i]) to->gpr[i] = from->gpr[i], changed = true;
            if (from->xmm[i] < to->xmm[i]) to->xmm[i] = from->xmm[i], changed = true;
        }
        if (to->high & ~from->high) to->high &= from->high, changed = true;
        if (to->dead_gpr & ~from->dead_gpr) to->dead_gpr &= from->dead_gpr, changed = true;
        if (to->dead_xmm & ~from->dead_xmm) to->dead_xmm &= from->dead_xmm, changed = true;
        if (from->branched && !to->branched) to->branched = changed = true;
        for (unsigned i = 0; i < 3; i++) {
            /* The high half counts only where every path leaves one. */
            if (i == 1 ? from->left[i] < to->left[i] : from->left[i] > to->left[i]) to->left[i] = from->left[i], changed = true;
            if (from->width[i] > to->width[i]) to->width[i] = from->width[i], changed = true;
        }
        if (to->depth != from->depth && to->depth != DEPTH_UNKNOWN) to->depth = DEPTH_UNKNOWN, changed = true;
        if (to->frame != from->frame && to->frame != DEPTH_UNKNOWN) to->frame = DEPTH_UNKNOWN, changed = true;
        if (to->base != from->base && to->base != DEPTH_UNKNOWN) to->base = DEPTH_UNKNOWN, changed = true;
        if (to->x87 != from->x87 && to->x87 != DEPTH_UNKNOWN) to->x87 = DEPTH_UNKNOWN, changed = true;
    }
    if (changed && !s->queued[at]) {
        s->queued[at] = 1;
        s->queue[s->tail] = (uint32_t)at;
        s->tail = (s->tail + 1) % (s->span + 1);
    }
}
static void leave(scan_state *state, unsigned which, unsigned kind, unsigned bits)
{
    state->left[which] = (unsigned char)kind;
    state->width[which] = (unsigned char)(bits / 4);
}
static void used(scan_state *state, int r)
{
    if (r == 0 && state->left[0] == LEFT_VALUE) state->left[0] = LEFT_USED;
    if (r == 2 && state->left[1] == LEFT_VALUE) state->left[1] = LEFT_USED;
}
static void returned(scan *s, const scan_state *state)
{
    for (unsigned i = 0; i < 3; i++) {
        if (!i && s->image->mode != 64 && state->left[i] == LEFT_ENTRY) s->argument_kept = true;
        else if (state->left[i] <= LEFT_JUNK) s->missing[i] = true;
        if (state->left[i] == LEFT_VALUE) {
            s->value[i] = true;
            if (state->width[i] * 4u > s->widest[i]) s->widest[i] = state->width[i] * 4u;
        }
    }
}
/* Binary32 or binary64, from the operation that produced the low lane. */
static unsigned scalar_format(const scan *s, const cdisasm_instruction *d, const scan_state *state)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_MAXSS:
        case CDISASM_X86_NAME_MINSS:
        case CDISASM_X86_NAME_CVTSI2SS:
        case CDISASM_X86_NAME_CVTSD2SS:
        case CDISASM_X86_NAME_CVTPD2PS:
        case CDISASM_X86_NAME_CVTDQ2PS: return 32;
        case CDISASM_X86_NAME_XORPS:
        case CDISASM_X86_NAME_ANDPS: {
            /* The sign mask states the format it applies to. */
            const cdisasm_opcode *o = d->opcode + 1;
            if (o->type != CDISASM_OPERAND_MEMORY) return state->width[2] ? state->width[2] * 4u : 64;
            uint64_t at = o->imm + (o->base_reg == CDISASM_X86_REG_RIP ? d->address + d->opcode_size : 0);
            uint32_t low = 0;
            if (at < s->image->address || at - s->image->address > s->image->size - 4) return 64;
            for (unsigned i = 0; i < 4; i++) low |= (uint32_t)s->image->code[at - s->image->address + i] << (8 * i);
            return low == UINT32_C(0x80000000) || low == INT32_MAX ? 32 : 64;
        }
        case CDISASM_X86_NAME_MOVAPS:
        case CDISASM_X86_NAME_SHUFPS:
        case CDISASM_X86_NAME_UNPCKLPS: return state->width[2] ? state->width[2] * 4u : 64;
        default: return 64;
    }
}
static bool integer_vector(const cdisasm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_PUNPCKLDQ:
        case CDISASM_X86_NAME_PINSRD:
        case CDISASM_X86_NAME_PINSRQ:
        case CDISASM_X86_NAME_PINSRW:
        case CDISASM_X86_NAME_PUNPCKLBW:
        case CDISASM_X86_NAME_PUNPCKLWD: return true;
        default: return false;
    }
}
/* The memory operand is one of the splatted masks that negate a scalar or
 * clear its sign. */
static bool sign_mask(const scan *s, const cdisasm_instruction *d)
{
    const cdisasm_opcode *o = d->opcode + 1;
    if (o->index_reg || (o->base_reg && o->base_reg != CDISASM_X86_REG_RIP)) return false;
    uint64_t at = o->imm + (o->base_reg == CDISASM_X86_REG_RIP ? d->address + d->opcode_size : 0);
    if (at < s->image->address || s->image->size < 16 || at - s->image->address > s->image->size - 16) return false;
    uint32_t word[4] = {0};
    for (unsigned i = 0; i < 16; i++) word[i / 4] |= (uint32_t)s->image->code[at - s->image->address + i] << (8 * (i % 4));
    if (word[0] != word[2] || word[1] != word[3]) return false;
    return word[0] == word[1] ? word[0] == UINT32_C(0x80000000) || word[0] == INT32_MAX
                              : (word[0] == 0 && word[1] == UINT32_C(0x80000000)) || (word[0] == UINT32_MAX && word[1] == INT32_MAX);
}
static bool direct_target(const cdisasm_instruction *d, uint64_t *target)
{
    if (d->operand_count != 1 || d->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || !(d->opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) return false;
    *target = d->opcode[0].imm;
    return true;
}
static bool scan_body(const xdc_x86_image *, uint64_t target, xdc_x86_callee_contract *, uint64_t site, scan_state *at_site, const uint64_t *active, unsigned depth,
                      unsigned *budget);
/* The inputs of a direct target that this path has not written are inputs
 * here as well. */
/* Real mode: the code segment of a body that is entered by far calls, from
 * the calls themselves (9A offset segment, the segment a relocated word where
 * the image says which words are): the linear address the segment starts at.
 * False when no call names the body or two name it through different
 * segments. A body's near jumps and calls wrap in its own segment, which is
 * not the one of the code that calls it. */
static bool real_far_segment(const xdc_x86_image *image, uint64_t target, uint64_t *segment)
{
    bool found = false;
    if (target < image->address) return false;
    const uint64_t linear = target - image->address;
    for (size_t i = 0; i + 5 <= image->size; i++) {
        if (image->code[i] != 0x9a) continue;
        if (image->valid && (image->valid[i] != 1 || image->valid[i + 1] != 1 || image->valid[i + 2] != 1 || image->valid[i + 3] != 2 || image->valid[i + 4] != 2)) continue;
        const uint64_t offset = image->code[i + 1] | (uint64_t)image->code[i + 2] << 8, base = (image->code[i + 3] | (uint64_t)image->code[i + 4] << 8) * 16;
        if (base + offset != linear) continue;
        if (found && *segment != image->address + base) return false;
        *segment = image->address + base;
        found = true;
    }
    return found;
}
static bool nested(scan *s, scan_state *state, uint64_t target, bool tail, bool near_call)
{
    const unsigned slot = s->image->mode / 8;
    const unsigned helper = s->image->mode == 16 ? xdc_x86_runtime_helper(s->image, target) : 0;
    if (helper && !tail) {
        /* A long-arithmetic routine: its operands, and DX:AX. */
        const unsigned kind = helper & 0xff, lost = helper >> 8 & 0xff;
        const bool stack = kind == XDC_X86_HELPER16_SDIV || kind == XDC_X86_HELPER16_UDIV || kind == XDC_X86_HELPER16_SREM || kind == XDC_X86_HELPER16_UREM ||
                           kind == XDC_X86_HELPER16_MUL_STACK;
        const bool shift = kind == XDC_X86_HELPER16_SHL || kind == XDC_X86_HELPER16_LSHR || kind == XDC_X86_HELPER16_ASHR;
        if (!stack) {
            read_gpr(s, state, 0, 16, false), read_gpr(s, state, 2, 16, false);
            read_gpr(s, state, 1, shift && !(helper & XDC_X86_HELPER16_COUNT_CX) ? 8 : 16, false);
            if (!shift) read_gpr(s, state, 3, 16, false);
        }
        for (int r = 0; r < 8; r++)
            if (r == 0 || r == 2 || (lost >> r & 1) || ((kind == XDC_X86_HELPER16_SDIV_REG || kind == XDC_X86_HELPER16_UDIV_REG) && (r == 1 || r == 3))) write_gpr(s, state, r, 16);
        leave(state, 0, LEFT_VALUE, 16), leave(state, 1, LEFT_VALUE, 16);
        if (stack && state->depth != DEPTH_UNKNOWN) state->depth -= 8;
        return true;
    }
    bool recursive = false;
    for (unsigned i = 0; i <= s->depth; i++) recursive |= s->active[i] == target;
    xdc_x86_callee_contract inner = {0};
    if (!recursive && s->depth + 1 < CALLEE_DEPTH_LIMIT) {
        xdc_x86_image body = *s->image;
        bool known = true;
        if (body.mode == 16 && !near_call && !tail && target >= body.address && target - body.address < body.size) known = real_far_segment(&body, target, &body.segment);
        if (!known) inner.returns = true; /* Its segment is not known: nothing of it is. */
        else if (!scan_body(&body, target, &inner, 0, NULL, s->active, s->depth + 1, s->budget)) return false;
    } else inner.returns = recursive; /* A recursive call's own inputs are found on the outer walk. */
    if (s->out) {
        for (int i = 0; i < 16; i++) {
            if (inner.gpr_bits[i]) read_gpr(s, state, i, inner.gpr_bits[i], inner.home_only[i]);
            if (inner.xmm_bits[i]) read_xmm(s, state, i, inner.xmm_bits[i]);
        }
        if (!recursive && !inner.complete) s->out->complete = false;
        s->out->gpr_written |= inner.gpr_written;
        s->out->xmm_written |= inner.xmm_written;
        if (tail) {
            if (state->depth != 0) s->out->complete = false;
            if (inner.stack_slots > s->out->stack_slots) s->out->stack_slots = inner.stack_slots;
            for (unsigned i = 0; i < 16; i++)
                if (inner.stack_bits[i] > s->out->stack_bits[i]) s->out->stack_bits[i] = inner.stack_bits[i];
            if (!recursive && inner.returns) {
                if (s->out->returns && (s->out->stack_pop != inner.stack_pop || !inner.stack_pop_known)) s->out->stack_pop_known = false;
                else if (!s->out->returns) {
                    s->out->stack_pop = inner.stack_pop;
                    s->out->stack_pop_known = inner.stack_pop_known;
                    s->out->x87_result = inner.x87_result;
                    if (inner.x87_unknown || state->x87 != 0) s->out->x87_unknown = true, s->out->x87_result = 0;
                } else if (inner.x87_result != s->out->x87_result || inner.x87_unknown || state->x87 != 0) s->out->x87_unknown = true, s->out->x87_result = 0;
                s->out->returns = true;
            }
        }
    }
    if (recursive) leave(state, 0, LEFT_VALUE, 32), leave(state, 1, LEFT_JUNK, 32);
    else {
        leave(state, 0, inner.result_bits ? LEFT_VALUE : LEFT_JUNK, inner.result_bits);
        leave(state, 1, s->image->mode != 64 && inner.result_bits == 2 * s->image->mode ? LEFT_VALUE : LEFT_JUNK, 32);
        leave(state, 2, inner.float_bits ? LEFT_VALUE : LEFT_JUNK, inner.float_bits);
        if (s->image->mode == 32 && inner.result_bits == 64) state->width[0] = 8;
        if (s->image->mode == 16 && inner.result_bits == 32) state->width[0] = 4;
    }
    if (tail) {
        if (recursive || inner.returns) returned(s, state);
        return true;
    }
    static const unsigned char sysv[] = {0, 1, 2, 6, 7, 8, 9, 10, 11};
    unsigned full = slot * 2;
    for (unsigned i = 0; i < sizeof(sysv); i++)
        if (sysv[i] != 6 && sysv[i] != 7) state->gpr[sysv[i]] = (unsigned char)full;
    for (unsigned i = 0; i < 6; i++) state->xmm[i] = 32;
    if (s->image->mode == 16) state->gpr[3] = (unsigned char)full;
    /* What the callee provably leaves alone is still this body's value. */
    state->dead_gpr |= (s->image->mode == 16 ? UINT32_C(0xf) : UINT32_C(0xf07)) & (inner.complete ? inner.gpr_written : UINT32_MAX);
    state->dead_xmm |= UINT32_C(0x3f) & (inner.complete ? inner.xmm_written : UINT32_MAX);
    if (state->depth != DEPTH_UNKNOWN) {
        if (recursive) state->depth = s->image->mode == 64 ? state->depth : DEPTH_UNKNOWN;
        else if (s->image->mode != 64 && !inner.stack_pop_known) state->depth = DEPTH_UNKNOWN;
        else state->depth -= (int32_t)inner.stack_pop + (near_call && inner.far_return ? 2 : 0); /* PUSH CS came first. */
    }
    if (state->x87 != DEPTH_UNKNOWN) state->x87 = recursive || !inner.complete || inner.x87_unknown ? DEPTH_UNKNOWN : state->x87 + (int32_t)inner.x87_result;
    return true;
}
/* The instruction treats its memory operand as a scalar IEEE value. */
static bool floating_access(const cdisasm_instruction *d)
{
    if (string_form(d)) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_COMISS:
        case CDISASM_X86_NAME_UCOMISS:
        case CDISASM_X86_NAME_CVTSS2SD:
        case CDISASM_X86_NAME_CVTTSS2SI:
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_ADDSD:
        case CDISASM_X86_NAME_SUBSD:
        case CDISASM_X86_NAME_MULSD:
        case CDISASM_X86_NAME_DIVSD:
        case CDISASM_X86_NAME_SQRTSD:
        case CDISASM_X86_NAME_COMISD:
        case CDISASM_X86_NAME_UCOMISD:
        case CDISASM_X86_NAME_CVTSD2SS:
        case CDISASM_X86_NAME_CVTTSD2SI:
        case CDISASM_X86_NAME_FLD:
        case CDISASM_X86_NAME_FADD:
        case CDISASM_X86_NAME_FSUB:
        case CDISASM_X86_NAME_FSUBR:
        case CDISASM_X86_NAME_FMUL:
        case CDISASM_X86_NAME_FDIV:
        case CDISASM_X86_NAME_FDIVR: return true;
        default: return false;
    }
}
static void incoming_slot(scan *s, const scan_state *state, const cdisasm_instruction *d, const cdisasm_opcode *o)
{
    unsigned bits;
    if (!s->out || !o->base_reg) return;
    int base = gpr_index(o->base_reg, &bits);
    int32_t depth = base == 4 ? state->depth : base == 5 ? state->frame : base == 3 && s->image->mode == 16 && !o->index_reg ? state->base : DEPTH_UNKNOWN;
    if (depth == DEPTH_UNKNOWN) return;
    int64_t at = (int64_t)(s->image->mode == 64 ? (int64_t)o->imm : s->image->mode == 16 ? (int64_t)(int16_t)o->imm : (int64_t)(int32_t)o->imm) - depth;
    const int64_t slot = s->image->mode / 8, first = s->image->sysv ? 8 : s->image->mode == 64 ? 40 : s->image->mode == 16 ? (s->far_body ? 4 : 2) : 4; /* Past the return address, and on x64 the home area. */
    if (s->image->mode == 16 && o->segment_reg && o->segment_reg != CDISASM_X86_REG_SS && o->segment_reg != CDISASM_X86_REG_DS) return;
    if ((o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) && at >= slot && at < first + 16 * slot) {
        s->out->frame_address = true;
        s->out->complete = false;
        return;
    }
    /* So does indexing it, as GCC does to walk the arguments. */
    if (s->image->mode == 32 && o->index_reg && (base == 4 || o->scale > 1) && at >= slot && at < first + 16 * slot) s->out->frame_address = true;
    if (at < first || at >= first + 64 * slot) return;
    unsigned size = o->size ? o->size : 1u;
    if ((at - first) / slot < 16) {
        unsigned index = (unsigned)((at - first) / slot), width = (unsigned)((at - first) % slot + size) * 8;
        if (size == 8 && slot == 4) s->out->wide_slots |= 1u << index;
        if (o->access & CDISASM_OPERAND_ACCESS_WRITE) {
            s->out->stack_written |= 1u << index;
            if ((unsigned)((at - first) % slot) + size > (unsigned)slot && index + 1 < 16) s->out->stack_written |= 1u << (index + 1);
        }
        if (o->access & CDISASM_OPERAND_ACCESS_READ) *(floating_access(d) ? &s->out->float_slots : &s->out->integer_slots) |= 1u << index;
        if (width > s->image->mode) width = s->image->mode;
        if (width > s->out->stack_bits[index]) s->out->stack_bits[index] = width;
    }
    unsigned last = (unsigned)((at - first + size - 1) / slot) + 1;
    if (last > s->out->stack_slots) s->out->stack_slots = last;
}
enum { X87_UNKNOWN = 99 };
static int x87_effect(const cdisasm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_FLDPI:
        case CDISASM_X86_NAME_FLDL2E:
        case CDISASM_X86_NAME_FLDLN2:
        case CDISASM_X86_NAME_FLDLG2:
        case CDISASM_X86_NAME_FLDL2T: return 1;
        case CDISASM_X86_NAME_FPATAN:
        case CDISASM_X86_NAME_FYL2X:
        case CDISASM_X86_NAME_FYL2XP1: return -1;
        case CDISASM_X86_NAME_FPTAN:
        case CDISASM_X86_NAME_FSINCOS:
        case CDISASM_X86_NAME_FXTRACT:
        case CDISASM_X86_NAME_FBLD:
        case CDISASM_X86_NAME_FBSTP:
        case CDISASM_X86_NAME_FINCSTP:
        case CDISASM_X86_NAME_FDECSTP:
        case CDISASM_X86_NAME_FFREE:
        case CDISASM_X86_NAME_FNINIT:
        case CDISASM_X86_NAME_FINIT:
        case CDISASM_X86_NAME_FNSAVE:
        case CDISASM_X86_NAME_FSAVE:
        case CDISASM_X86_NAME_FRSTOR:
        case CDISASM_X86_NAME_FXRSTOR:
        case CDISASM_X86_NAME_EMMS: return X87_UNKNOWN;
        case CDISASM_X86_NAME_FLD:
        case CDISASM_X86_NAME_FLDZ:
        case CDISASM_X86_NAME_FLD1:
        case CDISASM_X86_NAME_FILD: return 1;
        case CDISASM_X86_NAME_FSTP:
        case CDISASM_X86_NAME_FISTP:
        case CDISASM_X86_NAME_FISTTP:
        case CDISASM_X86_NAME_FADDP:
        case CDISASM_X86_NAME_FSUBP:
        case CDISASM_X86_NAME_FSUBRP:
        case CDISASM_X86_NAME_FMULP:
        case CDISASM_X86_NAME_FDIVP:
        case CDISASM_X86_NAME_FDIVRP:
        case CDISASM_X86_NAME_FCOMP:
        case CDISASM_X86_NAME_FUCOMP:
        case CDISASM_X86_NAME_FCOMIP:
        case CDISASM_X86_NAME_FUCOMIP: return -1;
        case CDISASM_X86_NAME_FCOMPP:
        case CDISASM_X86_NAME_FUCOMPP: return -2;
        default: return 0;
    }
}
static unsigned sse_read_bits(const cdisasm_instruction *d, const cdisasm_opcode *o)
{
    unsigned width = 0;
    for (unsigned i = 0; i < d->operand_count; i++)
        if (d->opcode[i].type == CDISASM_OPERAND_MEMORY && (d->opcode[i].size == 4 || d->opcode[i].size == 8)) width = d->opcode[i].size * 8u;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_MAXSS:
        case CDISASM_X86_NAME_MINSS:
        case CDISASM_X86_NAME_COMISS:
        case CDISASM_X86_NAME_UCOMISS:
        case CDISASM_X86_NAME_CVTSS2SD:
        case CDISASM_X86_NAME_CVTTSS2SI:
        case CDISASM_X86_NAME_CVTSS2SI:
        case CDISASM_X86_NAME_UNPCKLPS:
        case CDISASM_X86_NAME_CVTPS2PD:
        case CDISASM_X86_NAME_MOVD: return 32;
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_ADDSD:
        case CDISASM_X86_NAME_SUBSD:
        case CDISASM_X86_NAME_MULSD:
        case CDISASM_X86_NAME_DIVSD:
        case CDISASM_X86_NAME_SQRTSD:
        case CDISASM_X86_NAME_MAXSD:
        case CDISASM_X86_NAME_MINSD:
        case CDISASM_X86_NAME_COMISD:
        case CDISASM_X86_NAME_UCOMISD:
        case CDISASM_X86_NAME_CVTSD2SS:
        case CDISASM_X86_NAME_CVTTSD2SI:
        case CDISASM_X86_NAME_CVTSD2SI:
        case CDISASM_X86_NAME_MOVQ: return 64;
        default: return width ? width : o->size ? o->size * 8u : 128u;
    }
}
/* Bytes of arguments a body removes itself: the operand of the first RET met
 * walking it straight ahead. */
static unsigned callee_removes(const xdc_x86_image *image, uint64_t at)
{
    for (unsigned steps = 0; steps < 4096; steps++) {
        cdisasm_instruction d;
        uint64_t target;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) break;
        if (d.name_id == CDISASM_X86_NAME_RET) return d.operand_count && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE ? (unsigned)(d.opcode[0].imm & 0xffff) : 0;
        at = d.name_id == CDISASM_X86_NAME_JMP && steps == 0 && direct_target(&d, &target) ? target : at + length;
    }
    return 0;
}
/* Real mode: the first return the straight path meets is a far one. */
static bool returns_far(const xdc_x86_image *image, uint64_t at)
{
    unsigned follows = 0;
    for (unsigned steps = 0; steps < 4096; steps++) {
        cdisasm_instruction d;
        uint64_t target;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) break;
        if (d.name_id == CDISASM_X86_NAME_RET) return xdc_x86_far(&d);
        at += length;
        if (d.name_id == CDISASM_X86_NAME_JMP) {
            if (!direct_target(&d, &target) || ++follows > 64) break;
            if (target > at) at = target;
        }
    }
    return false;
}
/* x86-32: whether the slot pushed just before `at` is an argument of a call,
 * and not storage a later instruction fills. */
static bool pushed_argument(const xdc_x86_image *image, uint64_t at)
{
    unsigned above = 0; /* Slots pushed on top of it. */
    bool jumped = false;
    for (unsigned steps = 0; steps < 64; steps++) {
        cdisasm_instruction d;
        uint64_t target;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_JMP || (jumped && d.name_id == CDISASM_X86_NAME_CALL)) return false;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) jumped = true;
        /* Read before anything wrote it: the pushed value is meant. */
        for (unsigned i = 0; i < d.operand_count; i++)
            if (d.opcode[i].type == CDISASM_OPERAND_MEMORY && d.opcode[i].base_reg == CDISASM_X86_REG_ESP && !d.opcode[i].index_reg && (int64_t)d.opcode[i].imm == (int64_t)above * 4 &&
                (d.opcode[i].access & CDISASM_OPERAND_ACCESS_READ) && !(d.opcode[i].flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY))
                return true;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_PUSH) above++;
        else if (d.name_id == CDISASM_X86_NAME_POP) {
            if (!above) return false;
            above--;
        } else if (d.name_id == CDISASM_X86_NAME_CALL) {
            cdisasm_instruction after;
            unsigned removed = direct_target(&d, &target) ? callee_removes(image, target) / 4 : 0;
            if (above < removed) return true;
            above -= removed;
            if (!removed && xdc_x86_decode_at(image, at, &after)) {
                if (after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                    after.opcode[0].reg == CDISASM_X86_REG_ESP && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)
                    return above < after.opcode[1].imm / 4;
                if (after.name_id == CDISASM_X86_NAME_POP && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == CDISASM_X86_REG_ECX && !above)
                    return true;
            }
        } else if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_ESP) return false;
        else if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_ESP && !d.opcode[0].index_reg &&
                 (d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_MOVSS || d.name_id == CDISASM_X86_NAME_MOVD || d.name_id == CDISASM_X86_NAME_FSTP) &&
                 (int64_t)d.opcode[0].imm == (int64_t)above * 4)
            return false;
    }
    return false;
}
/* The register pushed untouched at the start comes back before the first
 * return the straight path meets: the body saves it. */
/* Real mode (Watcom shares one epilogue among functions, reached by a
 * conditional jump): every path from here ends in a return that follows the
 * pop of the register, and at least one does. */
static bool restored_real(const xdc_x86_image *image, uint64_t at, int r)
{
    uint64_t seen[192], work[64];
    unsigned seen_count = 0, work_count = 0, bits, returns = 0;
    work[work_count++] = at;
    while (work_count) {
        bool popped = false;
        at = work[--work_count];
        for (;;) {
            cdisasm_instruction d;
            uint64_t target;
            bool known = false;
            for (unsigned i = 0; i < seen_count; i++) known = known || seen[i] == at;
            if (known) break;
            if (seen_count == 192) return false;
            seen[seen_count++] = at;
            uint32_t length = xdc_x86_decode_at(image, at, &d);
            if (!length) return false;
            if (d.name_id == CDISASM_X86_NAME_RET) {
                if (!popped) return false;
                returns++;
                break;
            }
            if (d.name_id == CDISASM_X86_NAME_POP && d.opcode[0].type == CDISASM_OPERAND_REGISTER) popped = popped || gpr_index(d.opcode[0].reg, &bits) == r;
            else if (d.name_id != CDISASM_X86_NAME_LEAVE && d.name_id != CDISASM_X86_NAME_JMP &&
                     !(d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_SP) &&
                     /* The far frame of Windows counts BP back down after its pop. */
                     !(r != 5 && d.name_id == CDISASM_X86_NAME_DEC && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_BP))
                popped = false;
            at += length;
            if (d.name_id == CDISASM_X86_NAME_JMP) {
                if (!direct_target(&d, &target)) return false;
                at = target;
            } else if (d.name_id != CDISASM_X86_NAME_CALL && direct_target(&d, &target)) {
                /* A conditional jump: the pops seen so far lead nowhere yet. */
                if (work_count == 64) return false;
                work[work_count++] = target;
            }
        }
    }
    return returns != 0;
}
/* Real mode, the library's string functions: SI or DI is kept in DX or BX
 * (mov dx, di) and moved back before every return, with nothing in between
 * that could change the holder, and nothing after but other restores. */
static bool kept_real(const xdc_x86_image *image, uint64_t at, int saved, int holder)
{
    uint64_t seen[192], work[32];
    unsigned char back[32];
    unsigned seen_count = 0, work_count = 0, bits, returns = 0;
    work[work_count] = at;
    back[work_count++] = 0;
    while (work_count) {
        at = work[--work_count];
        bool restored = back[work_count] != 0;
        for (;;) {
            cdisasm_instruction d;
            uint64_t target;
            bool known = false;
            for (unsigned i = 0; i < seen_count; i++) known = known || seen[i] == at;
            if (known) break;
            if (seen_count == 192) return false;
            seen[seen_count++] = at;
            uint32_t length = xdc_x86_decode_at(image, at, &d);
            if (!length) return false;
            const int first = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[0].reg, &bits) : -1;
            const int second = d.operand_count > 1 && d.opcode[1].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[1].reg, &bits) : -1;
            const bool moves = d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                               d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg >= CDISASM_X86_REG_AX && d.opcode[0].reg <= CDISASM_X86_REG_DI &&
                               d.opcode[1].reg >= CDISASM_X86_REG_AX && d.opcode[1].reg <= CDISASM_X86_REG_DI;
            if (d.name_id == CDISASM_X86_NAME_RET) {
                if (!restored) return false;
                returns++;
                break;
            }
            if (moves && first == saved && second == holder) restored = true;
            else if (restored) {
                /* Only other restores may follow. */
                const bool swaps = d.name_id == CDISASM_X86_NAME_XCHG && first >= 0 && second >= 0 && first != saved && second != saved;
                if (!(moves && first != saved) && !swaps && !(d.name_id == CDISASM_X86_NAME_POP && first >= 0 && first != saved) && d.name_id != CDISASM_X86_NAME_JMP) return false;
            } else if (first == holder || (d.name_id == CDISASM_X86_NAME_XCHG && second == holder) || d.name_id == CDISASM_X86_NAME_CALL ||
                       d.name_id == CDISASM_X86_NAME_INT || d.name_id == CDISASM_X86_NAME_MUL || d.name_id == CDISASM_X86_NAME_IMUL ||
                       d.name_id == CDISASM_X86_NAME_DIV || d.name_id == CDISASM_X86_NAME_IDIV || d.name_id == CDISASM_X86_NAME_CWD ||
                       d.name_id == CDISASM_X86_NAME_POPA || d.name_id == CDISASM_X86_NAME_XLATB)
                return false;
            at += length;
            if (d.name_id == CDISASM_X86_NAME_JMP) {
                if (!direct_target(&d, &target)) return false;
                at = target;
            } else if (direct_target(&d, &target)) {
                if (work_count == 32) return false;
                work[work_count] = target;
                back[work_count++] = restored;
            }
        }
    }
    return returns != 0;
}
static bool restored(const xdc_x86_image *image, uint64_t at, int r)
{
    unsigned follows = 0, bits;
    bool popped = false;
    if (image->mode == 16) return restored_real(image, at, r);
    for (unsigned steps = 0; steps < 2048; steps++) {
        cdisasm_instruction d;
        uint64_t target;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) return false;
        if (d.name_id == CDISASM_X86_NAME_RET) return popped;
        if (d.name_id == CDISASM_X86_NAME_POP && d.opcode[0].type == CDISASM_OPERAND_REGISTER) popped = popped || gpr_index(d.opcode[0].reg, &bits) == r;
        else if (d.name_id != CDISASM_X86_NAME_LEAVE && d.name_id != CDISASM_X86_NAME_JMP) popped = false;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_JMP) {
            if (!direct_target(&d, &target)) return false;
            if (target > at || popped) at = target;
            if (++follows > 64) return false;
        }
    }
    return false;
}
/* The check of the DOS extenders' library, which knows the stack's limit and
 * selector from two variables: of 2.0, and of 10.0 to 11.0. */
static bool stack_check_dos(const xdc_x86_image *image, uint64_t callee)
{
    enum { ANY = 0x100, COMPARE = 0x200, SUBTRACT = 0x300 }; /* EAX with ESP, in either encoding. */
    static const uint16_t whole[] = {0x50, 0x8b, 0x44, 0x24, 0x08, COMPARE, ANY, 0x73, 0x1c, SUBTRACT, ANY, 0xf7, 0xd8, 0x3b, 0x05, ANY, ANY, ANY, ANY, 0x77, 0x0a, 0x66, 0x8c, 0xd0, 0x66, 0x3b, 0x05, ANY, ANY, ANY, ANY, 0x74, 0x04, 0x58, 0xc2, 0x04, 0x00};
    static const uint16_t apart[] = {0x87, 0x44, 0x24, 0x04, 0xe8, 0x0a, 0x00, 0x00, 0x00, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00, 0xc2, 0x04, 0x00, COMPARE, ANY, 0x73, 0x0d, SUBTRACT, ANY, 0xf7, 0xd8, 0x3b, 0x05, ANY, ANY, ANY, ANY,
                                     0x76, 0x01, 0xc3, 0x66, 0x8c, 0xd0, 0x66, 0x3b, 0x05, ANY, ANY, ANY, ANY, 0x74, 0x01, 0xc3};
    const uint8_t *const p = image->code + callee;
    const uint16_t *const sign = p[0] == 0x50 ? whole : apart;
    const size_t length = sign == whole ? sizeof(whole) / sizeof(whole[0]) : sizeof(apart) / sizeof(apart[0]);
    if (image->size - callee < length) return false;
    for (size_t i = 0; i < length; i++) {
        if (image->valid && !image->valid[callee + i]) return false;
        if (sign[i] == COMPARE ? !(p[i] == 0x3b && p[i + 1] == 0xc4) && !(p[i] == 0x39 && p[i + 1] == 0xe0)
            : sign[i] == SUBTRACT ? !(p[i] == 0x2b && p[i + 1] == 0xc4) && !(p[i] == 0x29 && p[i + 1] == 0xe0)
                                  : sign[i] != ANY && p[i] != sign[i]) return false;
    }
    return true;
}
unsigned xdc_x86_stack_check(const xdc_x86_image *image, uint64_t entry)
{
    static const uint8_t check[] = {0x50, 0x8b, 0x44, 0x24, 0x08, 0x50, 0x3b, 0xc4, 0x73};
    /* That of a DLL built with 10.0, which checks nothing. */
    static const uint8_t none[] = {0x87, 0x44, 0x24, 0x04, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00};
    /* 10.6 and 1.9: the same with the check itself in a function that follows
     * (its CMP EAX, ESP in either of the two encodings). */
    static const uint8_t apart[] = {0x87, 0x44, 0x24, 0x04, 0xe8, 0x07, 0x00, 0x00, 0x00, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00, 0x50, 0x39, 0xe0, 0x73};
    static const uint8_t apart_other[] = {0x87, 0x44, 0x24, 0x04, 0xe8, 0x07, 0x00, 0x00, 0x00, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00, 0x50, 0x3b, 0xc4, 0x73};
    const uint64_t at = entry - image->address;
    if (image->mode != 32 || entry < image->address || at >= image->size || image->size - at < 16) return 0;
    const uint8_t *p = image->code + at;
    if (p[0] != 0x68 || p[5] != 0xe8) return 0;
    const uint32_t away = p[6] | (uint32_t)p[7] << 8 | (uint32_t)p[8] << 16 | (uint32_t)p[9] << 24;
    const uint64_t callee = (uint32_t)((uint32_t)entry + 10 + away) - image->address;
    for (size_t i = 0; i < 10; i++)
        if (image->valid && !image->valid[at + i]) return 0;
    if (callee >= image->size || image->size - callee < sizeof(apart)) return 0;
    if (stack_check_dos(image, callee)) return 10;
    const uint8_t *const sign = image->code[callee] != none[0] ? check : image->code[callee + 4] != apart[4] ? none : image->code[callee + 17] == apart[17] ? apart : apart_other;
    for (size_t i = 0; i < (sign == none ? sizeof(none) : sign == apart || sign == apart_other ? sizeof(apart) : sizeof(check)); i++)
        if ((image->valid && !image->valid[callee + i]) || image->code[callee + i] != sign[i]) return 0;
    return 10;
}
/* A preserved register's slot read into another register holds a value the
 * body uses, such as where its caller wants a structure, and is no save. */
static bool slot_loaded_elsewhere(const xdc_x86_image *image, uint64_t at, uint64_t slot, unsigned reg)
{
    for (unsigned steps = 0; steps < 2048; steps++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length || d.name_id == CDISASM_X86_NAME_RET) return false;
        if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_MEMORY &&
            d.opcode[1].base_reg == CDISASM_X86_REG_EBP && !d.opcode[1].index_reg && d.opcode[1].imm == slot)
            return d.opcode[0].reg != reg;
        at += length;
    }
    return false;
}
static bool cookie_check_at(const xdc_x86_image *image, uint64_t at, uint64_t *variable);
static bool step(scan *s, size_t at)
{
    scan_state state = s->states[at];
    uint64_t target;
    uint64_t address = s->base + at;
    size_t offset = (size_t)(address - s->image->address), left = s->image->size - offset;
    if (left > 15) left = 15;
    for (size_t i = 0; s->image->valid && i < left; i++)
        if (!s->image->valid[offset + i]) left = i;
    cdisasm_x86_decode_flags flags;
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, s->image->mode, &flags) != CDISASM_STATUS_OK) return false;
    cdisasm_instruction d;
    uint32_t length = !left ? 0
                      : s->image->mode == 16 ? xdc_x86_decode_real(s->image->code + offset, left, address, s->image->segment, &flags, &d)
                                             : xdc_x86_decode(s->image->mode, s->image->code + offset, left, address, &flags, &d);
    if (s->image->mode == 16) {
        cdisasm_instruction probed;
        const uint32_t probe = xdc_x86_real_probe(s->image, address, &probed);
        if (probe) length = probe, d = probed;
    }
    if (!length || d.last_error_id) {
        if (s->out) s->out->complete = false;
        return true;
    }
    if (s->at_site && ((direct_target(&d, &target) && target == s->site) || (d.address == s->site && d.name_id == CDISASM_X86_NAME_CALL))) {
        if (!s->at_site->seen) *s->at_site = state, s->at_site->seen = true;
        else
            for (unsigned i = 0; i < 16; i++) {
                if (state.gpr[i] < s->at_site->gpr[i]) s->at_site->gpr[i] = state.gpr[i];
                if (state.xmm[i] < s->at_site->xmm[i]) s->at_site->xmm[i] = state.xmm[i];
            }
    }
    const unsigned word = s->image->mode, slot = word / 8;
    const uint64_t next = address + length;
    unsigned bits;
    bool wide;
    if (d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2 || (d.name_id == CDISASM_X86_NAME_INT && d.operand_count && d.opcode[0].imm == 0x29)) return true;
    /* The far frame of Windows: INC BP before PUSH BP / MOV BP, SP marks the
     * saved word for the stack walker and takes no value from the caller. */
    if (word == 16 && length == 1 && s->image->size - offset >= 4 && s->image->code[offset] == 0x45 && s->image->code[offset + 1] == 0x55 &&
        ((s->image->code[offset + 2] == 0x8b && s->image->code[offset + 3] == 0xec) || (s->image->code[offset + 2] == 0x89 && s->image->code[offset + 3] == 0xe5))) {
        enqueue(s, next, &state);
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_NOP) { /* Its operand is padding. */
        enqueue(s, next, &state);
        return true;
    }
    /* Padding (lea esi, [esi + 0]; mov esi, esi) reads no argument. */
    if (word == 32 && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].size == 4 && !(d.opcode_flags & CDISASM_PREFIX_ADDRESS_SIZE) &&
        ((d.name_id == CDISASM_X86_NAME_LEA && d.opcode[1].base_reg == d.opcode[0].reg && !d.opcode[1].index_reg && !(uint32_t)d.opcode[1].imm) ||
         (d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == d.opcode[0].reg))) {
        enqueue(s, next, &state);
        return true;
    }
    /* Addresses are read whatever the instruction does. */
    for (unsigned i = 0; i < d.operand_count; i++)
        if (d.opcode[i].type == CDISASM_OPERAND_MEMORY) {
            int b = gpr_index(d.opcode[i].base_reg, &bits);
            if (b >= 0) read_gpr(s, &state, b, bits, false);
            used(&state, b);
            b = gpr_index(d.opcode[i].index_reg, &bits);
            if (b >= 0) read_gpr(s, &state, b, bits, false);
            used(&state, b);
            incoming_slot(s, &state, &d, d.opcode + i);
        }
    if (word == 16 && d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
        (d.opcode[0].reg == CDISASM_X86_REG_DX || d.opcode[0].reg == CDISASM_X86_REG_BX) && (d.opcode[1].reg == CDISASM_X86_REG_SI || d.opcode[1].reg == CDISASM_X86_REG_DI)) {
        /* A callee-saved register kept in a free one and moved back before
         * every return is no input of the body. */
        const int from = gpr_index(d.opcode[1].reg, &bits), to = gpr_index(d.opcode[0].reg, &bits);
        if (!state.gpr[from] && !state.branched && kept_real(s->image, next, from, to)) {
            write_gpr(s, &state, to, 16);
            enqueue(s, next, &state);
            return true;
        }
    }
    if (d.name_id == CDISASM_X86_NAME_PUSH) {
        const cdisasm_opcode *o = d.opcode;
        int r = o->type == CDISASM_OPERAND_REGISTER ? gpr_index(o->reg, &bits) : -1;
        /* A push of an untouched register saves it, or (ECX on x86-32) only
         * makes room; its stored value is no argument of this body. */
        const bool passed = word == 32 && r == 1 && !state.gpr[1] && pushed_argument(s->image, next);
        /* Real mode: the helpers of Microsoft C keep BX, CX and more so. */
        const bool saved = (s->image->saves || word == 16) && !passed && !state.branched && r >= 0 && r <= 3 && !state.gpr[r] && restored(s->image, next, r);
        const bool empty = !r && s->image->eax_free && !state.gpr[0] && !(word == 32 && pushed_argument(s->image, next));
        if (r >= 0 && !saved && !empty && !callee_saved(s, r) && (passed || !(word == 32 && r == 1 && !state.gpr[1]))) read_gpr(s, &state, r, bits, false);
        used(&state, r);
        if ((word == 32 || empty) && !passed && !saved && s->out && !state.branched && r >= 0 && r < 3 && !state.gpr[r] && s->out->room_count < 8) {
            bool known = false;
            for (unsigned i = 0; i < s->out->room_count; i++) known = known || s->out->room[i] == address;
            if (!known) {
                if (empty) s->out->room_eax |= 1u << s->out->room_count;
                s->out->room[s->out->room_count++] = address;
            }
        }
        if (state.depth != DEPTH_UNKNOWN) state.depth += (int32_t)slot;
        enqueue(s, next, &state);
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_POP) {
        if (d.opcode[0].type == CDISASM_OPERAND_REGISTER) write_gpr(s, &state, gpr_index(d.opcode[0].reg, &bits), word);
        /* The room a pushed (R)AX made, given back into it: no result. */
        if (s->out && (s->out->room_eax & 1) && s->out->room[0] == s->base && state.depth == (int32_t)slot && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            !gpr_index(d.opcode[0].reg, &bits))
            leave(&state, 0, LEFT_JUNK, word);
        /* A popped EDX is the caller's own or discarded room, no high half. */
        if (word == 32 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[0].reg, &bits) == 2) leave(&state, 1, LEFT_JUNK, 32);
        if (state.depth != DEPTH_UNKNOWN) state.depth -= (int32_t)slot;
        enqueue(s, next, &state);
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_ENTER && d.operand_count == 2 && !(d.opcode[1].imm & 31)) {
        if (state.depth != DEPTH_UNKNOWN) state.depth += (int32_t)slot;
        write_gpr(s, &state, 5, word);
        state.frame = state.depth;
        if (state.depth != DEPTH_UNKNOWN) state.depth += (int32_t)(d.opcode[0].imm & 0xffff);
        enqueue(s, next, &state);
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_LEAVE) {
        state.depth = state.frame == DEPTH_UNKNOWN ? DEPTH_UNKNOWN : state.frame - (int32_t)slot;
        write_gpr(s, &state, 5, word);
        enqueue(s, next, &state);
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_RET) {
        returned(s, &state);
        if (s->out) {
            unsigned pop = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE ? (unsigned)(d.opcode[0].imm & 0xffff) : 0;
            unsigned st0 = state.x87 == 1;
            if (word == 16) {
                /* Far and near returns of one body, or one unlike its first, state no convention. */
                if (xdc_x86_far(&d) != s->far_body) s->out->complete = false, s->out->far_mixed = true;
                s->out->far_return = s->far_body;
            }
            if (state.x87 != 0 && state.x87 != 1) s->out->x87_unknown = true;
            if (!s->out->returns) {
                s->out->stack_pop = pop;
                s->out->stack_pop_known = true;
                s->out->x87_result = st0;
            } else {
                if (s->out->stack_pop != pop) s->out->stack_pop_known = false;
                if (st0 != s->out->x87_result) s->out->x87_unknown = true, s->out->x87_result = 0;
            }
            s->out->returns = true;
        }
        return true;
    }
    if ((d.opcode_groups & CDISASM_GROUP_JUMP) || d.name_id == CDISASM_X86_NAME_CALL) state.branched = true;
    if (d.name_id == CDISASM_X86_NAME_CALL) {
        if (direct_target(&d, &target)) {
            uint64_t cookie;
            /* The check of a stack cookie leaves the result alone. */
            if (word != 16 && (xdc_x86_runtime_helper(s->image, target) == 4 || cookie_check_at(s->image, target, &cookie))) {
                enqueue(s, next, &state);
                return true;
            }
            if (!nested(s, &state, target, false, word == 16 && !xdc_x86_far(&d))) return false;
        } else {
            if (d.opcode[0].type == CDISASM_OPERAND_REGISTER) read_gpr(s, &state, gpr_index(d.opcode[0].reg, &bits), word, false);
            if (s->out) s->out->complete = false;
            static const unsigned char clobbered[] = {0, 1, 2, 8, 9, 10, 11};
            for (unsigned i = 0; i < sizeof(clobbered); i++) state.gpr[clobbered[i]] = (unsigned char)(word / 4);
            for (unsigned i = 0; i < (s->image->sysv ? 16u : 6u); i++) state.xmm[i] = 32;
            state.dead_gpr |= 0xf07, state.dead_xmm |= s->image->sysv ? 0xffff : 0x3f;
            if (s->image->sysv) state.gpr[6] = state.gpr[7] = (unsigned char)(word / 4), state.dead_gpr |= 0xc0;
            if (word == 16) state.gpr[3] = 4, state.dead_gpr |= 8;
            if (word != 64) state.depth = DEPTH_UNKNOWN;
            state.x87 = DEPTH_UNKNOWN;
            for (unsigned i = 0; i < 3; i++) leave(&state, i, LEFT_JUNK, 0);
            /* What it returned, if anything, is still there at a return. */
            leave(&state, 0, LEFT_VALUE, word);
        }
        enqueue(s, next, &state);
        return true;
    }
    if (d.opcode_groups & CDISASM_GROUP_JUMP) {
        if (!direct_target(&d, &target)) {
            if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER) read_gpr(s, &state, gpr_index(d.opcode[0].reg, &bits), word, false);
            if (s->out) s->out->complete = false, s->out->path_lost = true;
            return true;
        }
        if (d.name_id == CDISASM_X86_NAME_JMP) {
            /* A jump with nothing left on the stack to a lower address or far
             * ahead leaves this body: a tail call. Inside it, the same rules
             * apply to either reading, so following it is always correct. */
            if (target < s->base || target - s->base >= s->span) return nested(s, &state, target, true, false);
            enqueue(s, target, &state);
            return true;
        }
        if (word == 16 && (d.name_id == CDISASM_X86_NAME_LOOP || d.name_id == CDISASM_X86_NAME_LOOPE || d.name_id == CDISASM_X86_NAME_LOOPNE || d.name_id == CDISASM_X86_NAME_JCXZ)) {
            read_gpr(s, &state, 1, 16, false);
            if (d.name_id != CDISASM_X86_NAME_JCXZ) write_gpr(s, &state, 1, 16);
        }
        if (target < s->base || target - s->base >= s->span) {
            if (!nested(s, &state, target, true, false)) return false;
        } else enqueue(s, target, &state);
        enqueue(s, next, &state);
        return true;
    }
    /* Frame arithmetic. */
    bool same = d.operand_count >= 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == d.opcode[1].reg;
    int first = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[0].reg, &bits) : -1;
    if (first == 4) {
        int64_t amount = d.operand_count > 1 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE ? (int64_t)(int32_t)d.opcode[1].imm : INT64_MIN;
        if (word == 16 && amount != INT64_MIN) amount = (int16_t)amount;
        if (word == 16 && d.operand_count == 1 && (d.name_id == CDISASM_X86_NAME_INC || d.name_id == CDISASM_X86_NAME_DEC)) {
            /* Turbo C makes and releases two bytes of room this way. */
            if (state.depth != DEPTH_UNKNOWN) state.depth += d.name_id == CDISASM_X86_NAME_DEC ? 1 : -1;
        } else if (d.name_id == CDISASM_X86_NAME_SUB && amount != INT64_MIN && state.depth != DEPTH_UNKNOWN) state.depth += (int32_t)amount;
        else if (d.name_id == CDISASM_X86_NAME_ADD && amount != INT64_MIN && state.depth != DEPTH_UNKNOWN) state.depth -= (int32_t)amount;
        else if (d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[1].reg, &bits) == 5) state.depth = state.frame;
        else if (d.name_id == CDISASM_X86_NAME_LEA && word == 64 && gpr_index(d.opcode[1].base_reg, &bits) == 5 && !d.opcode[1].index_reg && state.frame != DEPTH_UNKNOWN &&
                 (int64_t)d.opcode[1].imm >= -0x100000 && (int64_t)d.opcode[1].imm <= state.frame)
            state.depth = state.frame - (int32_t)d.opcode[1].imm;
        else if (d.name_id == CDISASM_X86_NAME_AND && s->image->eax_free) {
            /* Alignment: nothing is addressed across it but through a frame
             * register, and an aligned caller's stack makes it no change. */
        } else if (d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) state.depth = DEPTH_UNKNOWN;
        enqueue(s, next, &state);
        return true;
    }
    if (first == 5 && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[1].reg, &bits) == 4) {
        write_gpr(s, &state, 5, word);
        state.frame = state.depth;
        enqueue(s, next, &state);
        return true;
    }
    /* A frame register set above the locals: LEA RBP, [RSP + n]. */
    if (first == 5 && word == 64 && bits == 64 && d.name_id == CDISASM_X86_NAME_LEA && gpr_index(d.opcode[1].base_reg, &bits) == 4 && !d.opcode[1].index_reg &&
        state.depth != DEPTH_UNKNOWN && (int64_t)d.opcode[1].imm >= 0 && (int64_t)d.opcode[1].imm <= state.depth) {
        write_gpr(s, &state, 5, word);
        state.frame = state.depth - (int32_t)d.opcode[1].imm;
        enqueue(s, next, &state);
        return true;
    }
    /* Real mode: a library routine without a frame reads its arguments
     * through BX (MOV BX, SP; MOV r, SS:[BX + 2], Zortech C). The stack
     * pointer copied anywhere else is the address of the incoming area for
     * all this pass knows. */
    if (word == 16 && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[1].reg, &bits) == 4 && first != 4 && first != 5) {
        if (d.name_id == CDISASM_X86_NAME_MOV && first == 3) {
            write_gpr(s, &state, 3, word);
            state.base = state.depth;
            enqueue(s, next, &state);
            return true;
        }
        if (s->out) s->out->frame_address = true, s->out->complete = false;
    }
    /* An all-ones or all-zeros idiom reads nothing. */
    bool idiom = (same && (d.name_id == CDISASM_X86_NAME_XOR || d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_SBB || d.name_id == CDISASM_X86_NAME_XORPS ||
                           d.name_id == CDISASM_X86_NAME_XORPD || d.name_id == CDISASM_X86_NAME_PXOR)) ||
                 (d.operand_count == 2 && first >= 0 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE &&
                  ((d.name_id == CDISASM_X86_NAME_ADD && !d.opcode[1].imm) || /* Padding. */
                   (d.name_id == CDISASM_X86_NAME_OR && (uint32_t)d.opcode[1].imm == UINT32_MAX) || (d.name_id == CDISASM_X86_NAME_AND && !d.opcode[1].imm)));
    if (d.operand_count == 3 && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[2].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == d.opcode[2].reg &&
        (d.name_id == CDISASM_X86_NAME_VXORPS || d.name_id == CDISASM_X86_NAME_VXORPD || d.name_id == CDISASM_X86_NAME_VPXOR))
        idiom = true;
    bool three;
    if (xdc_x86_legacy_sse(d.name_id, &three) && xdc_x86_vex_xmm(&d)) d.name_id = xdc_x86_legacy_sse(d.name_id, &three);
    /* A store to the register's own home slot, or a save of a preserved one. */
    bool stores = d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[1].type == CDISASM_OPERAND_REGISTER;
    bool home = false, save = false;
    /* A preserved register parked in another one while the body uses it. */
    if (d.name_id == CDISASM_X86_NAME_MOV && word == 32 && d.operand_count == 2 && first >= 0 && first < 3 && d.opcode[1].type == CDISASM_OPERAND_REGISTER) {
        int r = gpr_index(d.opcode[1].reg, &bits);
        cdisasm_instruction after;
        if (r >= 0 && bits == word && callee_saved(s, r) && !state.gpr[r] && xdc_x86_decode_at(s->image, next, &after) && after.operand_count == 2 &&
            after.name_id == CDISASM_X86_NAME_MOV && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == d.opcode[1].reg)
            save = true;
    }
    if (stores) {
        int r = gpr_index(d.opcode[1].reg, &bits), base = gpr_index(d.opcode[0].base_reg, &bits);
        /* Watcom saves by PUSH alone: a stored ESI is where a structure goes. */
        save = r >= 0 && callee_saved(s, r) && !state.gpr[r] && (base == 4 || base == 5) && !s->image->saves && !(word == 32 && base == 5 && slot_loaded_elsewhere(s->image, next, d.opcode[0].imm, d.opcode[1].reg));
        int position = r == 1 ? 0 : r == 2 ? 1 : r == 8 ? 2 : r == 9 ? 3 : -1;
        home = word == 64 && position >= 0 && base == 4 && state.depth != DEPTH_UNKNOWN && !d.opcode[0].index_reg &&
               (int64_t)d.opcode[0].imm - state.depth == 8 + 8 * position;
    }
    const bool real_described = word == 16 && (d.name_id == CDISASM_X86_NAME_CBW || d.name_id == CDISASM_X86_NAME_CWD ||
                                               ((d.name_id == CDISASM_X86_NAME_LODSB || d.name_id == CDISASM_X86_NAME_LODSW) &&
                                                !(d.opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE))));
    if (s->out && undescribed(&d) && !real_described) s->out->complete = false;
    /* A software interrupt runs a service the image does not hold. In real
     * mode it may take and change any register (DOS and BIOS services do);
     * elsewhere a system call returns in (R)AX and, by SYSCALL, loses RCX and
     * R11. INT 29h (__fastfail) and INT3 never come back and are not this. */
    if ((d.name_id == CDISASM_X86_NAME_INT && !(d.operand_count && d.opcode[0].imm == 0x29)) || d.name_id == CDISASM_X86_NAME_INTO || d.name_id == CDISASM_X86_NAME_SYSCALL ||
        d.name_id == CDISASM_X86_NAME_SYSENTER) {
        if (s->out) s->out->complete = false;
        if (word == 16) {
            for (int r = 0; r < 8; r++)
                if (r != 4) read_gpr(s, &state, r, 16, false);
            for (int r = 0; r < 8; r++)
                if (r != 4) write_gpr(s, &state, r, 16);
        } else {
            write_gpr(s, &state, 0, word);
            if (d.name_id == CDISASM_X86_NAME_SYSCALL) write_gpr(s, &state, 1, word), write_gpr(s, &state, 11, word);
        }
    }
    if (word == 16 && (d.name_id == CDISASM_X86_NAME_LODSB || d.name_id == CDISASM_X86_NAME_LODSW || d.name_id == CDISASM_X86_NAME_MOVSB || d.name_id == CDISASM_X86_NAME_MOVSW ||
                       d.name_id == CDISASM_X86_NAME_CMPSB || d.name_id == CDISASM_X86_NAME_CMPSW))
        read_gpr(s, &state, 6, 16, false);
    if (word == 16 && (d.name_id == CDISASM_X86_NAME_STOSB || d.name_id == CDISASM_X86_NAME_STOSW || d.name_id == CDISASM_X86_NAME_MOVSB || d.name_id == CDISASM_X86_NAME_MOVSW ||
                       d.name_id == CDISASM_X86_NAME_CMPSB || d.name_id == CDISASM_X86_NAME_CMPSW || d.name_id == CDISASM_X86_NAME_SCASB || d.name_id == CDISASM_X86_NAME_SCASW))
        read_gpr(s, &state, 7, 16, false);
    if (word == 16 && (d.name_id == CDISASM_X86_NAME_STOSB || d.name_id == CDISASM_X86_NAME_STOSW || d.name_id == CDISASM_X86_NAME_SCASB || d.name_id == CDISASM_X86_NAME_SCASW))
        read_gpr(s, &state, 0, d.name_id == CDISASM_X86_NAME_STOSW || d.name_id == CDISASM_X86_NAME_SCASW ? 16 : 8, false);
    switch (d.name_id) {
        case CDISASM_X86_NAME_CBW: read_gpr(s, &state, 0, 8, false); break;
        case CDISASM_X86_NAME_CWDE:
        case CDISASM_X86_NAME_CWD: read_gpr(s, &state, 0, 16, false); break;
        case CDISASM_X86_NAME_CDQE:
        case CDISASM_X86_NAME_CDQ: read_gpr(s, &state, 0, 32, false); break;
        case CDISASM_X86_NAME_CQO: read_gpr(s, &state, 0, 64, false); break;
        case CDISASM_X86_NAME_DIV:
        case CDISASM_X86_NAME_IDIV: read_gpr(s, &state, 2, d.opcode[d.operand_count ? d.operand_count - 1 : 0].size * 8u, false); /* fallthrough */
        case CDISASM_X86_NAME_MUL: read_gpr(s, &state, 0, d.opcode[d.operand_count ? d.operand_count - 1 : 0].size * 8u, false); break;
        case CDISASM_X86_NAME_IMUL:
            if (d.operand_count == 1) read_gpr(s, &state, 0, d.opcode[0].size * 8u, false);
            break;
        case CDISASM_X86_NAME_MOVSB:
        case CDISASM_X86_NAME_MOVSW:
        case CDISASM_X86_NAME_MOVSQ:
        case CDISASM_X86_NAME_CMPSB:
        case CDISASM_X86_NAME_CMPSW:
        case CDISASM_X86_NAME_CMPSD:
        case CDISASM_X86_NAME_CMPSQ:
        case CDISASM_X86_NAME_STOSB:
        case CDISASM_X86_NAME_STOSW:
        case CDISASM_X86_NAME_STOSD:
        case CDISASM_X86_NAME_STOSQ:
        case CDISASM_X86_NAME_SCASB:
        case CDISASM_X86_NAME_LODSB:
        case CDISASM_X86_NAME_LODSD:
            if (d.opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE)) read_gpr(s, &state, 1, word, false);
            break;
        case CDISASM_X86_NAME_MOVSD:
            if (string_form(&d) && (d.opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE))) read_gpr(s, &state, 1, word, false);
            break;
        case CDISASM_X86_NAME_CPUID:
            read_gpr(s, &state, 0, 32, false);
            for (int r = 0; r < 4; r++) write_gpr(s, &state, r, 32);
            break;
        default: break;
    }
    for (unsigned i = 0; !idiom && i < d.operand_count; i++) {
        const cdisasm_opcode *o = d.opcode + i;
        if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_READ)) continue;
        int r = gpr_index(o->reg, &bits);
        if (r >= 0) {
            if (!save && !(high_byte(o->reg) && (state.high >> r & 1))) read_gpr(s, &state, r, bits, home);
            /* A stored value may also be the result; a stored part of one is
             * not, and neither is a high half moved elsewhere. */
            if (d.name_id != CDISASM_X86_NAME_MOV || (stores ? bits < 32 : r == 2)) used(&state, r);
            continue;
        }
        r = xmm_index(o->reg, &wide);
        /* A conversion only keeps the upper lanes of its destination. */
        if (r >= 0 && !i && (d.name_id == CDISASM_X86_NAME_CVTSI2SD || d.name_id == CDISASM_X86_NAME_CVTSI2SS || d.name_id == CDISASM_X86_NAME_CVTSS2SD || d.name_id == CDISASM_X86_NAME_CVTSD2SS)) continue;
        if (r >= 0) {
            /* A sign mask in memory states the scalar format it is applied to. */
            bool mask = (d.name_id == CDISASM_X86_NAME_XORPS || d.name_id == CDISASM_X86_NAME_ANDPS || d.name_id == CDISASM_X86_NAME_XORPD || d.name_id == CDISASM_X86_NAME_ANDPD) &&
                        d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_MEMORY && sign_mask(s, &d);
            read_xmm(s, &state, r, wide ? 128 : mask ? scalar_format(s, &d, &state) : sse_read_bits(&d, o));
        }
    }
    for (unsigned i = 0; i < d.operand_count; i++) {
        const cdisasm_opcode *o = d.opcode + i;
        if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
        int r = gpr_index(o->reg, &bits);
        if (r >= 0) {
            /* A high byte completes a written low byte and is no evidence of
             * one that is not. */
            if (high_byte(o->reg) && state.gpr[r] < 2) {
                state.high |= (unsigned char)(1u << r);
                if (s->out) s->out->gpr_written |= UINT32_C(1) << r;
                state.dead_gpr &= ~(UINT32_C(1) << r);
                continue;
            }
            write_gpr(s, &state, r, bits == 8 && r < 4 && (state.high >> r & 1) ? 16 : bits);
            if (r == 0 || r == 2) leave(&state, r ? 1u : 0u, LEFT_VALUE, bits == 64 ? 64 : 32);
            continue;
        }
        r = xmm_index(o->reg, &wide);
        /* Integers put together in a vector are on their way to memory: they
         * do not outweigh a result in RAX, and are no floating one. */
        if (r == 0) leave(&state, 2, integer_vector(&d) ? LEFT_USED : LEFT_VALUE, scalar_format(s, &d, &state));
        if (r >= 0) state.xmm[r] = 32, state.dead_xmm &= ~(UINT32_C(1) << r);
        if (r >= 0 && s->out) s->out->xmm_written |= UINT32_C(1) << r;
    }
    switch (d.name_id) {
        case CDISASM_X86_NAME_CWD:
        case CDISASM_X86_NAME_CBW:
        case CDISASM_X86_NAME_LODSB:
        case CDISASM_X86_NAME_LODSW:
            if (word != 16) break;
            if (d.name_id == CDISASM_X86_NAME_CWD) write_gpr(s, &state, 2, 16), leave(&state, 1, LEFT_VALUE, 16);
            else write_gpr(s, &state, 0, d.name_id == CDISASM_X86_NAME_LODSB ? 8 : 16), leave(&state, 0, LEFT_VALUE, 16);
            if (d.name_id == CDISASM_X86_NAME_LODSB || d.name_id == CDISASM_X86_NAME_LODSW) write_gpr(s, &state, 6, 16);
            break;
        case CDISASM_X86_NAME_CDQ:
        case CDISASM_X86_NAME_CQO:
            write_gpr(s, &state, 2, word);
            leave(&state, 1, LEFT_VALUE, word);
            break;
        case CDISASM_X86_NAME_CDQE:
        case CDISASM_X86_NAME_CWDE:
            write_gpr(s, &state, 0, word);
            leave(&state, 0, LEFT_VALUE, d.name_id == CDISASM_X86_NAME_CDQE ? 64 : 32);
            break;
        case CDISASM_X86_NAME_MUL:
        case CDISASM_X86_NAME_DIV:
        case CDISASM_X86_NAME_IDIV:
        case CDISASM_X86_NAME_IMUL:
            if (d.operand_count == 1 || d.name_id != CDISASM_X86_NAME_IMUL) {
                /* A quotient is a result; the remainder left beside it only
                 * where the body goes on to use it. A widening product is
                 * wanted for both halves. */
                bool divide = d.name_id == CDISASM_X86_NAME_DIV || d.name_id == CDISASM_X86_NAME_IDIV;
                unsigned size = d.opcode[d.operand_count - 1].size * 8u;
                write_gpr(s, &state, 0, word), write_gpr(s, &state, 2, word);
                leave(&state, 0, LEFT_VALUE, size == 64 ? 64 : 32);
                leave(&state, 1, divide ? LEFT_JUNK : LEFT_VALUE, size == 64 ? 64 : 32);
            }
            break;
        default: break;
    }
    if (state.x87 != DEPTH_UNKNOWN) {
        const int effect = x87_effect(&d);
        state.x87 = effect == X87_UNKNOWN || state.x87 + effect < 0 ? DEPTH_UNKNOWN : state.x87 + effect;
    }
    enqueue(s, next, &state);
    return true;
}
static bool scan_body(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out, uint64_t site, scan_state *at_site, const uint64_t *active, unsigned depth,
                      unsigned *budget)
{
    if (out) *out = (xdc_x86_callee_contract){0};
    if (target < image->address || target - image->address >= image->size) return true;
    scan s = {0};
    s.image = image;
    s.out = out;
    s.site = site;
    s.at_site = at_site;
    s.depth = depth;
    s.budget = budget;
    for (unsigned i = 0; i < depth; i++) s.active[i] = active[i];
    s.active[depth] = target;
    /* The body may continue before its entry (a rotated loop); the window
     * reaches a little back and mostly ahead. */
    size_t offset = (size_t)(target - image->address), back = offset < 4096 ? offset : 4096;
    s.far_body = image->mode == 16 && returns_far(image, target);
    s.base = target - back;
    s.span = image->size - offset < CALLEE_SPAN ? image->size - offset + back : CALLEE_SPAN + back;
    s.states = calloc(s.span, sizeof(*s.states));
    s.queue = malloc((s.span + 1) * sizeof(*s.queue));
    s.queued = calloc(s.span, 1);
    bool ok = s.states && s.queue && s.queued;
    if (ok) {
        if (out) out->complete = true;
        scan_state entry = {0};
        entry.frame = entry.base = DEPTH_UNKNOWN;
        enqueue(&s, target + xdc_x86_stack_check(image, target), &entry);
        while (ok && s.head != s.tail) {
            if (!*budget) {
                if (out) out->complete = false, out->path_lost = true;
                break;
            }
            --*budget;
            uint32_t at = s.queue[s.head];
            s.head = (s.head + 1) % (s.span + 1);
            s.queued[at] = 0;
            ok = step(&s, at);
        }
        for (unsigned i = 0; out && i < 16; i++)
            if (s.other_use[i]) out->home_only[i] = false;
        if (out && out->returns) {
            /* An argument in EAX may be the result as it stands; without such
             * an argument, a path that leaves EAX alone returns nothing. */
            if (s.argument_kept && !out->gpr_bits[0]) s.missing[0] = true;
            if (s.value[0] && !s.missing[0]) out->result_bits = s.widest[0];
            if (image->mode == 32 && out->result_bits && s.value[1] && !s.missing[1]) out->result_bits = 64;
            if (image->mode == 64 && !out->result_bits && s.value[2] && !s.missing[2]) out->float_bits = s.widest[2];
            if (image->mode == 16 && out->result_bits) out->result_bits = s.value[1] && !s.missing[1] ? 32 : 16;
        }
    }
    free(s.states);
    free(s.queue);
    free(s.queued);
    return ok;
}
bool xdc_x86_callee_scan(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out)
{
    unsigned budget = CALLEE_STEP_LIMIT;
    /* Real mode: a far body runs in the segment its callers name, which is
     * the image's only for the function being read itself (no far call names
     * a function nothing calls). */
    if (image->mode == 16 && target >= image->address && target - image->address < image->size && returns_far(image, target)) {
        xdc_x86_image body = *image;
        uint64_t segment = 0;
        if (real_far_segment(image, target, &segment)) body.segment = segment;
        else if (target < image->segment || target - image->segment >= 0x10000) {
            if (out) *out = (xdc_x86_callee_contract){0};
            return true;
        }
        return scan_body(&body, target, out, 0, NULL, NULL, 0, &budget);
    }
    return scan_body(image, target, out, 0, NULL, NULL, 0, &budget);
}
bool xdc_x86_written_before(const xdc_x86_image *image, uint64_t entry, uint64_t callee, unsigned gpr_bits[16], unsigned xmm_bits[16])
{
    unsigned budget = CALLEE_STEP_LIMIT;
    scan_state at = {0};
    /* The nested scans are only wanted for what a call clobbers. */
    bool ok = scan_body(image, entry, NULL, callee, &at, NULL, 0, &budget);
    for (unsigned i = 0; i < 16; i++) {
        gpr_bits[i] = at.gpr[i] * 4u;
        xmm_bits[i] = at.xmm[i] * 4u;
    }
    return ok;
}
bool xdc_x86_leftovers_at(const xdc_x86_image *image, uint64_t entry, uint64_t site, xdc_x86_leftovers *out)
{
    unsigned budget = CALLEE_STEP_LIMIT;
    scan_state at = {0};
    xdc_x86_callee_contract contract;
    bool ok = scan_body(image, entry, &contract, site, &at, NULL, 0, &budget);
    *out = (xdc_x86_leftovers){0};
    /* Paths, not effects, matter here: only a walk that ended early or met an
     * unknown jump may have missed a way to the site. */
    if (ok && at.seen && !contract.path_lost) *out = (xdc_x86_leftovers){true, at.dead_gpr, at.dead_xmm};
    return ok;
}
unsigned xdc_x86_real_helper(const xdc_x86_image *image, uint64_t address);
unsigned xdc_x86_runtime_helper(const xdc_x86_image *image, uint64_t address)
{
    static const uint8_t left[] = {0x80, 0xf9, 0x40, 0x73, 0x15, 0x80, 0xf9, 0x20, 0x73, 0x06, 0x0f, 0xa5, 0xc2, 0xd3, 0xe0, 0xc3,
                                   0x8b, 0xd0, 0x33, 0xc0, 0x80, 0xe1, 0x1f, 0xd3, 0xe2, 0xc3, 0x33, 0xc0, 0x33, 0xd2, 0xc3};
    static const uint8_t logical[] = {0x80, 0xf9, 0x40, 0x73, 0x15, 0x80, 0xf9, 0x20, 0x73, 0x06, 0x0f, 0xad, 0xd0, 0xd3, 0xea, 0xc3,
                                      0x8b, 0xc2, 0x33, 0xd2, 0x80, 0xe1, 0x1f, 0xd3, 0xe8, 0xc3, 0x33, 0xc0, 0x33, 0xd2, 0xc3};
    static const uint8_t arithmetic[] = {0x80, 0xf9, 0x40, 0x73, 0x16, 0x80, 0xf9, 0x20, 0x73, 0x06, 0x0f, 0xad, 0xd0, 0xd3, 0xfa, 0xc3, 0x8b,
                                         0xc2, 0xc1, 0xfa, 0x1f, 0x80, 0xe1, 0x1f, 0xd3, 0xf8, 0xc3, 0xc1, 0xfa, 0x1f, 0x8b, 0xc2, 0xc3};
    static const struct {
        const uint8_t *bytes;
        size_t size;
    } helpers[] = {{left, sizeof(left)}, {logical, sizeof(logical)}, {arithmetic, sizeof(arithmetic)}};
    if (image->mode == 16) return xdc_x86_real_helper(image, address);
    if (image->mode != 32 || !image->code || address < image->address || address - image->address >= image->size) return 0;
    size_t offset = (size_t)(address - image->address), room = image->size - offset;
    /* jne +1; ret; push ebp; mov ebp, esp; sub esp, 0: the report follows. */
    static const uint8_t check[] = {0x75, 0x01, 0xc3, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x00};
    bool readable = room >= sizeof(check);
    for (size_t i = 0; readable && image->valid && i < sizeof(check); i++) readable = image->valid[offset + i] != 0;
    if (readable && !memcmp(image->code + offset, check, sizeof(check))) return 4;
    for (unsigned k = 0; k < 3; k++) {
        size_t i = 0;
        while (i < helpers[k].size && i < room && (!image->valid || image->valid[offset + i]) && image->code[offset + i] == helpers[k].bytes[i]) i++;
        if (i == helpers[k].size) return k + 1;
    }
    return 0;
}
uint32_t xdc_x86_decode_at(const xdc_x86_image *image, uint64_t address, cdisasm_instruction *d)
{
    if (address < image->address || address - image->address >= image->size) return 0;
    size_t offset = (size_t)(address - image->address), left = image->size - offset;
    if (left > 15) left = 15;
    for (size_t i = 0; image->valid && i < left; i++)
        if (!image->valid[offset + i]) left = i;
    cdisasm_x86_decode_flags flags;
    if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, image->mode, &flags) != CDISASM_STATUS_OK) return 0;
    if (image->mode == 16) {
        const uint32_t probe = xdc_x86_real_probe(image, address, d);
        if (probe) return probe;
    }
    uint32_t length = !left ? 0
                      : image->mode == 16 ? xdc_x86_decode_real(image->code + offset, left, address, image->segment, &flags, d)
                                          : xdc_x86_decode(image->mode, image->code + offset, left, address, &flags, d);
    return length && !d->last_error_id ? length : 0;
}
static bool absolute(const cdisasm_instruction *d, const cdisasm_opcode *o, uint64_t *at)
{
    if (o->type != CDISASM_OPERAND_MEMORY || o->index_reg || o->segment_reg || (o->base_reg && o->base_reg != CDISASM_X86_REG_RIP)) return false;
    *at = o->imm + (o->base_reg ? d->address + d->opcode_size : 0);
    return true;
}
/* The check compares (R)CX with the cookie and returns when equal. */
static bool cookie_check_at(const xdc_x86_image *image, uint64_t at, uint64_t *variable)
{
    cdisasm_instruction d;
    unsigned bits;
    uint64_t target;
    uint32_t length = xdc_x86_decode_at(image, at, &d);
    if (!length || d.name_id != CDISASM_X86_NAME_CMP || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER ||
        gpr_index(d.opcode[0].reg, &bits) != 1 || bits != image->mode || !absolute(&d, d.opcode + 1, variable))
        return false;
    at += length;
    length = xdc_x86_decode_at(image, at, &d);
    if (!length || d.name_id != CDISASM_X86_NAME_JNE || !direct_target(&d, &target)) return false;
    {
        /* A mismatch is reported and never comes back: it only jumps away. */
        cdisasm_instruction report;
        uint32_t size = xdc_x86_decode_at(image, target, &report);
        if (size && report.name_id == CDISASM_X86_NAME_ROR) size = xdc_x86_decode_at(image, target + size, &report);
        if (!size || report.name_id != CDISASM_X86_NAME_JMP) return false;
    }
    at += length;
    length = xdc_x86_decode_at(image, at, &d);
    if (length && d.name_id == CDISASM_X86_NAME_ROL) {
        /* x64 also checks that the top sixteen bits are clear. */
        for (unsigned i = 0; i < 2 && length; i++) at += length, length = xdc_x86_decode_at(image, at, &d);
        if (!length || d.name_id != CDISASM_X86_NAME_JNE) return false;
        at += length;
        length = xdc_x86_decode_at(image, at, &d);
    }
    return length && d.name_id == CDISASM_X86_NAME_RET && !d.operand_count;
}
bool xdc_x86_cookie(const xdc_x86_image *image, uint64_t entry, uint64_t *variable, uint64_t *check)
{
    *variable = *check = 0;
    uint64_t loaded[16], at = entry;
    size_t count = 0;
    bool framed = false; /* XORed with the frame, as only the cookie is. */
    cdisasm_instruction d;
    /* The load is in the prologue and the call before a return, both in the
     * body's own linear extent. */
    for (unsigned steps = 0; steps < 4096; steps++) {
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        uint64_t target, read;
        if (!length) {
            at++;
            continue;
        }
        if (steps < 24 && count < 16 && image->mode == 32 && length == 5 && image->code[(size_t)(at - image->address)] == 0xa1) {
            /* MOV EAX,[address] has a form of its own. */
            const uint8_t *c = image->code + (size_t)(at - image->address) + 1;
            loaded[count++] = (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24;
        } else if (steps < 24 && count < 16 && d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && absolute(&d, d.opcode + 1, &read)) loaded[count++] = read;
        if (steps < 24 && d.name_id == CDISASM_X86_NAME_XOR && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
            (d.opcode[1].reg == CDISASM_X86_REG_RSP || d.opcode[1].reg == CDISASM_X86_REG_ESP || d.opcode[1].reg == CDISASM_X86_REG_EBP || d.opcode[1].reg == CDISASM_X86_REG_RBP))
            framed = true;
        if (steps >= 24 && (!count || !framed)) return true;
        if (count && framed && d.name_id == CDISASM_X86_NAME_CALL && direct_target(&d, &target) && cookie_check_at(image, target, &read))
            for (size_t i = 0; i < count; i++)
                if (loaded[i] == read) {
                    *variable = read;
                    *check = target;
                    return true;
                }
        if (d.name_id == CDISASM_X86_NAME_INT3) return true;
        at += length;
    }
    return true;
}
