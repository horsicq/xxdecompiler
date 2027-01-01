/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_eh.h"
#include "xxdecompiler_pseudoc_x86_handler.h"
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WALK_LIMIT = 1 << 16, WINDOW = 1 << 20 };

/* ---- one instruction, as far as handlers are concerned ---- */
typedef enum step_flow { FLOW_ON, FLOW_CALL, FLOW_JUMP, FLOW_BRANCH, FLOW_RETURN, FLOW_STOP } step_flow;
typedef struct step {
    unsigned size;
    step_flow flow;
    bool has_target;       /* Else through a pointer. */
    uint64_t target;
    uint64_t slot;         /* A call or jump through a constant address: where the pointer is. */
    int to, from;          /* A copy of a whole register, or -1. */
    int written;           /* The one register it writes, or -1; -2: perhaps others. */
    bool has_value;        /* `written` gets this constant or address. */
    uint64_t value;
    int compared;          /* The register compared with compared_to, or -1. */
    int64_t compared_to;
    int equal;             /* A branch: 1 taken when equal, 0 when not, -1 another condition. */
    bool state_write;      /* x86: the state word in the registration is written. */
    unsigned state_bytes;
    bool state_known;
    int32_t state;
    bool state_other;      /* The state word is used otherwise. */
    bool header_access;    /* One of the two registration words below the state. */
    bool saved_access;     /* The optional saved ESP below the registration. */
} step;
static bool byte_there(const xxdecompiler_eh_code *c, uint64_t address, size_t size)
{
    if (address < c->address || address - c->address >= c->size || c->size - (size_t)(address - c->address) < size) return false;
    for (size_t i = 0; c->valid && i < size; i++)
        if (!c->valid[(size_t)(address - c->address) + i]) return false;
    return true;
}
static uint32_t word_at(const xxdecompiler_eh_code *c, uint64_t address)
{
    const uint8_t *p = c->data + (size_t)(address - c->address);
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static bool read_arm(const xxdecompiler_eh_code *c, uint64_t at, step *s)
{
    if (!byte_there(c, at, 4)) return false;
    const uint32_t w = word_at(c, at);
    s->size = 4;
    if ((w & 0x7c000000) == 0x14000000) {
        s->flow = w >> 31 ? FLOW_CALL : FLOW_JUMP;
        s->has_target = true;
        s->target = at + (uint64_t)((int64_t)((uint64_t)w << 38) >> 36);
        s->written = w >> 31 ? -2 : -1;
    } else if ((w & 0xff000010) == 0x54000000 || (w & 0x7e000000) == 0x34000000) {
        s->flow = FLOW_BRANCH;
        s->has_target = true;
        s->target = at + (uint64_t)((int64_t)((uint64_t)(w >> 5 & 0x7ffff) << 45) >> 43);
        if ((w & 0xff000000) == 0x54000000) s->equal = (w & 15) == 0 ? 1 : (w & 15) == 1 ? 0 : -1;
    } else if ((w & 0x7e000000) == 0x36000000) {
        s->flow = FLOW_BRANCH;
        s->has_target = true;
        s->target = at + (uint64_t)((int64_t)((uint64_t)(w >> 5 & 0x3fff) << 50) >> 48);
    } else if ((w & 0xfffffc1f) == 0xd65f0000 || (w & 0xfffffbff) == 0xd65f0bff) s->flow = FLOW_RETURN;
    else if ((w & 0xfffffc1f) == 0xd61f0000) s->flow = FLOW_JUMP;
    else if ((w & 0xfffffc1f) == 0xd63f0000) s->flow = FLOW_CALL, s->written = -2;
    else if ((w & 0xffe00000) == 0xd4200000 || !(w & 0xffff0000)) s->flow = FLOW_STOP;
    else if ((w & 0x7fe0ffe0) == 0x2a0003e0) s->to = s->written = (int)(w & 31), s->from = (int)(w >> 16 & 31); /* MOV Xd,Xm */
    else if ((w & 0x1f000000) == 0x10000000) {
        const int64_t away = (int64_t)((uint64_t)((w >> 29 & 3) | (w >> 5 & 0x7ffff) << 2) << 43) >> 43;
        s->written = (int)(w & 31);
        s->has_value = true;
        s->value = w >> 31 ? (at & ~UINT64_C(0xfff)) + (uint64_t)(away * 4096) : at + (uint64_t)away;
    } else if ((w & 0x7f80001f) == 0x7100001f) { /* CMP Rn,#imm12 */
        s->compared = (int)(w >> 5 & 31);
        s->compared_to = (int64_t)(w >> 10 & 0xfff) << (w >> 22 & 1 ? 12 : 0);
    } else if ((w & 0x7f80001f) == 0x3100001f) { /* CMN */
        s->compared = (int)(w >> 5 & 31);
        s->compared_to = -((int64_t)(w >> 10 & 0xfff) << (w >> 22 & 1 ? 12 : 0));
    } else s->written = -2;
    return true;
}
#if XXDECOMPILER_ENABLE_X86
/* The register and the whole of its width in this mode, or -1. */
static int register_of(const cdisasm_opcode *o, uint32_t id, unsigned *bits)
{
    static const uint32_t wide[] = {CDISASM_X86_REG_RAX, CDISASM_X86_REG_RCX, CDISASM_X86_REG_RDX, CDISASM_X86_REG_RBX, CDISASM_X86_REG_RSP, CDISASM_X86_REG_RBP, CDISASM_X86_REG_RSI, CDISASM_X86_REG_RDI,
                                    CDISASM_X86_REG_R8, CDISASM_X86_REG_R9, CDISASM_X86_REG_R10, CDISASM_X86_REG_R11, CDISASM_X86_REG_R12, CDISASM_X86_REG_R13, CDISASM_X86_REG_R14, CDISASM_X86_REG_R15};
    static const uint32_t half[] = {CDISASM_X86_REG_EAX, CDISASM_X86_REG_ECX, CDISASM_X86_REG_EDX, CDISASM_X86_REG_EBX, CDISASM_X86_REG_ESP, CDISASM_X86_REG_EBP, CDISASM_X86_REG_ESI, CDISASM_X86_REG_EDI,
                                    CDISASM_X86_REG_R8D, CDISASM_X86_REG_R9D, CDISASM_X86_REG_R10D, CDISASM_X86_REG_R11D, CDISASM_X86_REG_R12D, CDISASM_X86_REG_R13D, CDISASM_X86_REG_R14D, CDISASM_X86_REG_R15D};
    if (o && o->type != CDISASM_OPERAND_REGISTER) return -1;
    if (!id) return -1;
    for (int i = 0; i < 16; i++) {
        if (wide[i] == id) return *bits = 64, i;
        if (half[i] == id) return *bits = 32, i;
    }
    return -1;
}
static bool read_x86(const xxdecompiler_eh_code *c, uint64_t at, step *s, int32_t state_slot)
{
    const xdc_x86_image image = {.code = c->data, .valid = c->valid, .size = c->size, .address = c->address, .mode = c->mode};
    cdisasm_instruction d;
    unsigned bits = 0;
    if (!byte_there(c, at, 1) || !xdc_x86_decode_at(&image, at, &d)) return false;
    const cdisasm_opcode *o = d.opcode;
    s->size = (unsigned)d.opcode_size;
    const uint64_t mask = c->mode == 32 ? UINT32_MAX : UINT64_MAX;
    for (unsigned i = 0; c->x86_stub && i < d.operand_count; ++i) {
        if (o[i].type != CDISASM_OPERAND_MEMORY || o[i].base_reg != CDISASM_X86_REG_EBP) continue;
        const int32_t off = (int32_t)o[i].imm;
        const int64_t end = (int64_t)off + (o[i].size ? o[i].size : 1);
        if (off < state_slot && end > state_slot - 8) s->header_access = true;
        if (off < state_slot - 8 && end > state_slot - 12) s->saved_access = true;
    }
    const bool call = d.name_id == CDISASM_X86_NAME_CALL;
    if (call || (d.opcode_groups & CDISASM_GROUP_JUMP)) {
        s->flow = call ? FLOW_CALL : d.name_id == CDISASM_X86_NAME_JMP ? FLOW_JUMP : FLOW_BRANCH;
        s->written = call ? -2 : -1;
        if (d.operand_count == 1 && o[0].type == CDISASM_OPERAND_IMMEDIATE && (o[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) s->has_target = true, s->target = o[0].imm & mask;
        else if (d.operand_count == 1 && o[0].type == CDISASM_OPERAND_MEMORY && !o[0].index_reg && (!o[0].base_reg || o[0].base_reg == CDISASM_X86_REG_RIP))
            s->slot = ((o[0].flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? o[0].address : o[0].imm) & mask;
        s->equal = d.name_id == CDISASM_X86_NAME_JE ? 1 : d.name_id == CDISASM_X86_NAME_JNE ? 0 : -1;
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_RET) return s->flow = FLOW_RETURN, true;
    if (d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2 || d.name_id == CDISASM_X86_NAME_HLT || d.name_id == CDISASM_X86_NAME_INT) return s->flow = FLOW_STOP, true;
    if (c->mode == 32)
        for (unsigned i = 0; i < d.operand_count; i++) {
            unsigned width;
            if (o[i].type != CDISASM_OPERAND_MEMORY || o[i].index_reg || register_of(NULL, o[i].base_reg, &width) != 5) continue;
            const int32_t off = (int32_t)o[i].imm;
            if (off >= state_slot + 4 || (int64_t)off + o[i].size <= state_slot) continue;
            if (!i && off == state_slot && d.operand_count == 2 && (o[0].size == 4 || o[0].size == 1) && d.name_id == CDISASM_X86_NAME_MOV) {
                s->state_write = true;
                s->state_bytes = o[0].size;
                s->state_known = o[1].type == CDISASM_OPERAND_IMMEDIATE;
                s->state = (int32_t)(uint32_t)o[1].imm;
            } else if (!i && off == state_slot && o[0].size == 4 && d.operand_count == 2 && o[1].type == CDISASM_OPERAND_IMMEDIATE &&
                       ((d.name_id == CDISASM_X86_NAME_OR && (uint32_t)o[1].imm == UINT32_MAX) || (d.name_id == CDISASM_X86_NAME_AND && !(uint32_t)o[1].imm))) {
                s->state_write = s->state_known = true;
                s->state_bytes = 4;
                s->state = d.name_id == CDISASM_X86_NAME_OR ? -1 : 0;
            } else s->state_other = true;
        }
    const int first = d.operand_count ? register_of(o, o[0].reg, &bits) : -1;
    if (d.name_id == CDISASM_X86_NAME_CMP && first >= 0 && d.operand_count == 2 && o[1].type == CDISASM_OPERAND_IMMEDIATE) {
        s->compared = first;
        s->compared_to = bits == 32 ? (int64_t)(int32_t)(uint32_t)o[1].imm : (int64_t)o[1].imm;
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_TEST || d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_NOP || d.name_id == CDISASM_X86_NAME_PUSH) return true;
    if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2) {
        if (o[0].type == CDISASM_OPERAND_MEMORY) return true;
        s->written = first >= 0 ? first : -2;
        if (first < 0) return true;
        s->from = register_of(o + 1, o[1].reg, &bits);
        if (s->from >= 0) s->to = first;
        else if (o[1].type == CDISASM_OPERAND_IMMEDIATE) s->has_value = true, s->value = o[1].imm & mask;
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_LEA && first >= 0) {
        s->written = first;
        if (o[1].base_reg == CDISASM_X86_REG_RIP && !o[1].index_reg && (o[1].flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS)) s->has_value = true, s->value = o[1].address & mask;
        return true;
    }
    s->written = -2;
    return true;
}
#endif
static bool read_state_step(const xxdecompiler_eh_code *c, uint64_t at, step *s, int32_t state_slot)
{
    memset(s, 0, sizeof(*s));
    s->to = s->from = s->written = s->compared = s->equal = -1;
#if XXDECOMPILER_ENABLE_X86
    if (!c->arm) return read_x86(c, at, s, state_slot) && s->size;
#else
    (void)state_slot;
#endif
    return c->arm && read_arm(c, at, s);
}
static bool read_step(const xxdecompiler_eh_code *c, uint64_t at, step *s)
{
    return read_state_step(c, at, s, -4);
}
/* The name of what is called or jumped to, also through a stub that only
 * jumps on: `JMP [slot]`, or ADRP/LDR/(ADD)/BR of ELF and Mach-O. */
static const char *name_of(const xxdecompiler_eh_code *c, const step *s)
{
    step stub;
    if (!c->name_at) return NULL;
    if (!s->has_target) return s->slot ? c->name_at(c->context, s->slot) : NULL;
    const char *name = c->name_at(c->context, s->target);
    if (!name && read_step(c, s->target, &stub) && stub.flow == FLOW_JUMP && stub.slot) name = c->name_at(c->context, stub.slot);
    return name;
}
/* A name of the C++ runtime with any number of underscores. */
static bool is(const char *name, const char *wanted)
{
    if (!name) return false;
    while (*name == '_') name++;
    return !strcmp(name, wanted);
}
static bool x86_throws(const xxdecompiler_eh_code *code, const step *s)
{
    if (!code->x86_stub || s->flow != FLOW_CALL) return false;
    const char *name = name_of(code, s);
    return is(name, "CxxThrowException") || is(name, "CxxThrowException@8");
}

/* ---- a walk over code ---- */
typedef struct walker {
    const xxdecompiler_eh_code *code;
    uint64_t base;       /* Of the window. */
    size_t size;
    uint8_t *mark;       /* One byte per byte of code. */
    uint64_t *work;
    size_t work_count, work_room, steps, switch_count;
} walker;
static bool open_walker(walker *w, const xxdecompiler_eh_code *code, uint64_t address)
{
    memset(w, 0, sizeof(*w));
    w->code = code;
    /* A function, its catches and its detached part are near each other or not looked at. */
    w->base = address - code->address > WINDOW ? address - WINDOW : code->address;
    w->size = code->size - (size_t)(w->base - code->address);
    if (w->size > 2u * WINDOW) w->size = 2u * WINDOW;
    w->mark = (uint8_t *)calloc(w->size + 1, 1);
    return w->mark != NULL;
}
static void close_walker(walker *w)
{
    free(w->mark);
    free(w->work);
}
static bool add_work(walker *w, uint64_t address, uint8_t bit, bool *memory)
{
    if (address < w->base || address - w->base >= w->size || (w->mark[address - w->base] & bit)) return true;
    if (w->work_count == w->work_room) {
        const size_t room = w->work_room ? w->work_room * 2 : 64;
        uint64_t *grown = (uint64_t *)realloc(w->work, room * sizeof(*grown));
        if (!grown) return *memory = false;
        w->work = grown;
        w->work_room = room;
    }
    w->mark[address - w->base] |= bit;
    w->work[w->work_count++] = address;
    return true;
}

#if XXDECOMPILER_ENABLE_X86
/* The selector and load must be reached instructions. In particular a
 * decoding starting in the middle of the comparison is no evidence. */
bool xdc_eh_switch(const xxdecompiler_eh_code *code, uint64_t at, uint64_t low, uint64_t end, xdc_x86_met met, const void *user, xdc_eh_dispatch *out)
{
    cdisasm_instruction jump;
    if (code->arm || at < low || low < code->address || !met(user, at, &jump) || jump.name_id != CDISASM_X86_NAME_JMP) return false;
    const uint64_t image_end = code->address + code->size;
    if (!end || end > image_end) end = image_end;
    /* Bound the backward walk and its search for branches entering it,
     * even if the image states no end for this function. */
    if (at - low > WALK_LIMIT) low = at - WALK_LIMIT;
    if (at >= end) return false;
    if (end - at > WALK_LIMIT) end = at + WALK_LIMIT;
    xdc_x86_cache *cache = xxdecompiler_code_cache_create();
    if (!cache) return false;
    xdc_x86_cache_tables(cache, (xdc_x86_tables){code->data, code->valid, code->size, code->address, NULL, 0, 0});
    xdc_x86_switch *const t = &out->table;
    bool ok = xdc_x86_switch_at(cache, code->mode, &jump, low, end, met, user, t) &&
              t->count <= sizeof(out->targets) / sizeof(*out->targets) && byte_there(code, t->table, t->count * t->width);
    /* A table embedded in the code section must not double as an
     * instruction. The caller repeats this check after discovering cases. */
    if (ok) {
        const uint64_t start = t->table - code->address > 14 ? t->table - 14 : code->address;
        const uint64_t past = t->table + t->count * t->width;
        for (uint64_t scan = start; ok && scan < past; ++scan) {
            cdisasm_instruction d;
            if (met(user, scan, &d) && scan + d.opcode_size > t->table) ok = false;
        }
    }
    for (uint32_t i = 0; ok && i < t->count; ++i) {
        uint64_t to;
        ok = xdc_x86_switch_case(cache, t, i, &to) && byte_there(code, to, 1) &&
             (to <= t->bounded || to > at) && (to < t->table || to - t->table >= t->width * t->count);
        if (!ok) break;
        out->targets[i] = to;
        for (unsigned n = 1; n < 15 && n <= to - low; ++n) {
            cdisasm_instruction d;
            if (met(user, to - n, &d) && d.opcode_size > n) ok = false;
        }
    }
    xxdecompiler_code_cache_free(cache);
    return ok;
}
static bool walked_at(const void *user, uint64_t at, cdisasm_instruction *d)
{
    const walker *w = user;
    const xxdecompiler_eh_code *c = w->code;
    const xdc_x86_image image = {.code = c->data, .valid = c->valid, .size = c->size, .address = c->address, .mode = c->mode};
    return at >= w->base && at - w->base < w->size && w->mark[at - w->base] && xdc_x86_decode_at(&image, at, d);
}
#endif
/* Also used by the x86 editor, so it need not decode table data as code. */
static size_t switch_targets(walker *w, uint64_t at, uint64_t low, uint64_t end, uint64_t *targets)
{
#if XXDECOMPILER_ENABLE_X86
    xdc_eh_dispatch cases;
    if (++w->switch_count <= 256 && xdc_eh_switch(w->code, at, low, end, walked_at, w, &cases)) {
        const size_t count = cases.table.count;
        memcpy(targets, cases.targets, count * sizeof(*targets));
        return count;
    }
#else
    (void)w; (void)at; (void)low; (void)end; (void)targets;
#endif
    return 0;
}

/* ---- classes ---- */
xxdecompiler_eh_class xxdecompiler_eh_classify(const xxdecompiler_eh_function *eh)
{
    bool any = eh->is_noexcept;
    for (size_t i = 0; i < eh->handler_count; i++) {
        any = true;
        if (eh->handlers[i].kind != XXDECOMPILER_EH_CLEANUP && eh->handlers[i].kind != XXDECOMPILER_EH_TERMINATE) return XXDECOMPILER_EH_CATCHES;
    }
    return any ? XXDECOMPILER_EH_PARTIAL : XXDECOMPILER_EH_NOTHING;
}

/* ---- what a clean-up calls ---- */
size_t xxdecompiler_eh_calls(const xxdecompiler_eh_code *code, uint64_t address, bool funclet, uint64_t *targets, size_t room, bool *more)
{
    size_t count = 0;
    walker w;
    bool memory = true;
    *more = false;
    if (address < code->address || address - code->address >= code->size || !open_walker(&w, code, address)) return 0;
    (void)add_work(&w, address, 1, &memory);
    /* In the order of the code: the path that falls through first. */
    for (size_t done = 0; w.work_count && memory && done < 256; done++) {
        uint64_t at = w.work[--w.work_count];
        for (; done < 256; done++) {
            step s;
            if (!read_step(code, at, &s) || s.flow == FLOW_RETURN || s.flow == FLOW_STOP) break;
            if (s.flow == FLOW_CALL || (s.flow == FLOW_JUMP && funclet)) {
                const char *name = name_of(code, &s);
                if (is(name, "Unwind_Resume") || is(name, "cxa_end_cleanup") || is(name, "clang_call_terminate") || is(name, "ZSt9terminatev") || is(name, "cxa_rethrow")) break;
                /* A funclet's jump leads into itself or is a last call. */
                const bool inside = s.flow == FLOW_JUMP && s.has_target && s.target > address && s.target - address < 0x100;
                if (!inside && !is(name, "cxa_begin_catch") && !is(name, "cxa_end_catch")) {
                    const uint64_t target = s.has_target ? s.target : s.slot;
                    bool known = false;
                    if (!target) *more = true;
                    for (size_t i = 0; i < count; i++) known = known || targets[i] == target;
                    if (target && !known) {
                        if (count < room) targets[count++] = target;
                        else *more = true;
                    }
                }
                if (s.flow == FLOW_JUMP && !inside) break;
            }
            if (s.flow == FLOW_BRANCH && s.has_target) (void)add_work(&w, s.target, 1, &memory);
            const uint64_t next = s.flow == FLOW_JUMP ? s.target : at + s.size;
            if (s.flow == FLOW_JUMP && !s.has_target) break;
            if (next < w.base || next - w.base >= w.size || (w.mark[next - w.base] & 1)) break;
            w.mark[next - w.base] |= 1;
            at = next;
        }
    }
    close_walker(&w);
    return count;
}

/* ---- where a catch funclet lets the function go on ---- */
static void add_resume(xxdecompiler_eh_handler *h, uint64_t address, bool *all)
{
    unsigned i = 0;
    while (i < h->resume_count && h->resume[i] < address) i++;
    if (i < h->resume_count && h->resume[i] == address) return;
    if (h->resume_count == sizeof(h->resume) / sizeof(*h->resume)) {
        *all = false;
        return;
    }
    memmove(h->resume + i + 1, h->resume + i, (h->resume_count - i) * sizeof(*h->resume));
    h->resume[i] = address;
    h->resume_count++;
}
/* The funclet returns the address in EAX, RAX or X0. The constant is looked
 * for on the straight line that ends in the return: compilers put it there. */
static bool funclet_resumes(xxdecompiler_eh_handler *h, const xxdecompiler_eh_code *code, const xxdecompiler_eh_function *eh)
{
    walker w;
    bool memory = true, all = true;
    if (h->address < code->address || h->address - code->address >= code->size) return true;
    if (!open_walker(&w, code, h->address)) return false;
    (void)add_work(&w, h->address, 1, &memory);
    /* A nested catch can resume inside this funclet. The normal path
     * skips those blocks, each of which can return a different address. */
    if (!code->arm && code->mode == 64 && h->end > h->address) {
        for (size_t i = 0; i < eh->handler_count; ++i) {
            const xxdecompiler_eh_handler *inner = eh->handlers + i;
            if (!inner->funclet || inner->kind != XXDECOMPILER_EH_CATCH || inner->group == h->group) continue;
            for (unsigned j = 0; j < inner->resume_count; ++j) {
                const uint64_t entry = inner->resume[j];
                if (entry <= h->address || entry >= h->end) continue;
                if (entry < w.base || entry - w.base >= w.size) all = false;
                else (void)add_work(&w, entry, 1, &memory);
            }
        }
    }
    while (memory && w.work_count) {
        uint64_t at = w.work[--w.work_count], value = 0, page = 0;
        bool known = false;
        for (;;) {
            step s;
            if (++w.steps > WALK_LIMIT || !read_step(code, at, &s)) {
                all = false;
                break;
            }
            if (s.flow == FLOW_RETURN) {
                if (known && byte_there(code, value, 1)) add_resume(h, value, &all);
                else all = false;
                break;
            }
            if (s.flow == FLOW_STOP || x86_throws(code, &s)) break;
            if (code->arm && !s.written && s.has_value) page = value = s.value, known = true;
            else if (code->arm && byte_there(code, at, 4) && (word_at(code, at) & 0xffc003ff) == 0x91000000 && known) value = page + (word_at(code, at) >> 10 & 0xfff); /* ADD X0,X0,# */
            else if (!s.written && s.has_value) value = s.value, known = true;
            else if (!s.written || s.written == -2) {
                /* Restoring registers does not touch it; whatever else may. */
                if (s.flow == FLOW_CALL) known = false;
                else if (!s.written) known = false;
            }
            if (s.flow == FLOW_BRANCH && s.has_target) (void)add_work(&w, s.target, 1, &memory);
            if (s.flow == FLOW_JUMP && !s.has_target) {
                uint64_t targets[1024];
                const size_t count = switch_targets(&w, at, h->address, h->end, targets);
                if (!count) all = false;
                for (size_t i = 0; i < count; ++i) (void)add_work(&w, targets[i], 1, &memory);
                break;
            }
            const uint64_t next = s.flow == FLOW_JUMP ? s.target : at + s.size;
            if (next < w.base || next - w.base >= w.size) {
                all = false;
                break;
            }
            if ((w.mark[next - w.base] & 1) && !known) break; /* With a value the common end is read again. */
            w.mark[next - w.base] |= 1;
            at = next;
        }
    }
    close_walker(&w);
    h->resume_complete = all;
    return memory;
}

/* ---- landing pads ---- */
/* Follows the dispatch at a landing pad: which code each selector goes to.
 * `selectors`: the registers that hold the number, as bits. */
static void dispatch(xxdecompiler_eh_function *eh, const xxdecompiler_eh_code *code, uint64_t pad)
{
    uint32_t selectors = code->arm ? 1u << 1 : 1u << 2; /* X1; RDX, EDX. */
    uint64_t at = pad;
    int64_t compared = 0;
    bool pending = false;
    for (unsigned n = 0; n < 512; n++) {
        step s;
        if (!read_step(code, at, &s) || s.flow == FLOW_RETURN || s.flow == FLOW_STOP) return;
        if (s.compared >= 0) {
            pending = (selectors >> s.compared & 1) != 0;
            compared = s.compared_to;
        } else if (s.flow == FLOW_BRANCH) {
            if (pending && s.equal >= 0 && s.has_target) {
                for (size_t i = 0; i < eh->handler_count; i++) {
                    xxdecompiler_eh_handler *h = eh->handlers + i;
                    if (h->kind == XXDECOMPILER_EH_CATCH && h->address == pad && h->selector == compared) h->body = s.equal ? s.target : at + s.size;
                }
                if (!s.equal) {
                    at = s.target;
                    pending = false;
                    continue;
                }
            }
            pending = false;
        } else if (s.flow == FLOW_CALL) {
            const char *name = name_of(code, &s);
            if (is(name, "cxa_begin_catch")) break;
            if (is(name, "Unwind_Resume") || is(name, "cxa_end_cleanup") || is(name, "clang_call_terminate")) return;
            /* Callee-saved registers stay: RBX, RBP, R12-R15 and, for Windows and x86-32, RSI, RDI; X19-X28. */
            selectors &= code->arm ? 0x1ff80000u : 0xf0e8u;
        } else if (s.to >= 0 && s.from >= 0) selectors = selectors >> s.from & 1 ? selectors | 1u << s.to : selectors & ~(1u << s.to);
        else if (s.written >= 0) selectors &= ~(1u << s.written);
        if (s.flow == FLOW_JUMP) {
            if (!s.has_target) return;
            at = s.target;
        } else at += s.size;
    }
    /* What is reached without a comparison is the one that is left. */
    xxdecompiler_eh_handler *left = NULL;
    for (size_t i = 0; i < eh->handler_count; i++) {
        xxdecompiler_eh_handler *h = eh->handlers + i;
        if (h->kind != XXDECOMPILER_EH_CATCH || h->address != pad || h->body) continue;
        if (left) return;
        left = h;
    }
    if (left) left->body = at;
}
/* From a catch's first instruction: where the exception is taken, and where it is given back. */
static bool catch_body(xxdecompiler_eh_handler *h, const xxdecompiler_eh_code *code)
{
    walker w;
    bool memory = true, all = true;
    if (!h->body || h->body < code->address || h->body - code->address >= code->size) return true;
    if (!open_walker(&w, code, h->body)) return false;
    (void)add_work(&w, h->body, 1, &memory);
    while (memory && w.work_count) {
        const uint64_t at = w.work[--w.work_count];
        step s;
        if (++w.steps > WALK_LIMIT || !read_step(code, at, &s)) {
            all = false;
            continue;
        }
        if (s.flow == FLOW_STOP) continue;
        if (s.flow == FLOW_RETURN) {
            all = false; /* Before __cxa_end_catch: not understood. */
            continue;
        }
        if (s.flow == FLOW_CALL) {
            const char *name = name_of(code, &s);
            if (is(name, "cxa_begin_catch") && !h->begin_catch) h->begin_catch = at;
            else if (is(name, "cxa_end_catch")) {
                add_resume(h, at + s.size, &all);
                continue;
            } else if (is(name, "cxa_rethrow") || is(name, "cxa_throw") || is(name, "Unwind_Resume") || is(name, "clang_call_terminate") || is(name, "ZSt9terminatev") || is(name, "abort") || is(name, "exit")) continue;
        }
        if ((s.flow == FLOW_JUMP || s.flow == FLOW_BRANCH) && s.has_target) (void)add_work(&w, s.target, 1, &memory);
        if (s.flow == FLOW_JUMP) {
            if (s.has_target) continue;
            /* A last call of __cxa_end_catch is written as a jump. */
            all = false;
            continue;
        }
        (void)add_work(&w, at + s.size, 1, &memory);
    }
    close_walker(&w);
    h->resume_complete = all && h->begin_catch;
    return memory;
}
/* catch (...) that the compiler wrote for noexcept: it only ends the program. */
static bool only_terminates(const xxdecompiler_eh_code *code, uint64_t pad)
{
    uint64_t at = pad;
    for (unsigned n = 0; n < 16; n++) {
        step s;
        if (!read_step(code, at, &s)) return false;
        if (s.flow == FLOW_CALL) {
            if (is(name_of(code, &s), "clang_call_terminate")) return true;
            /* The same without its name: __cxa_begin_catch, then std::terminate. */
            unsigned calls = 0;
            if (!s.has_target) return false;
            for (at = s.target; calls < 2 && n < 32; n++) {
                step t;
                if (!read_step(code, at, &t) || (t.flow != FLOW_ON && t.flow != FLOW_CALL)) return false;
                if (t.flow == FLOW_CALL && !is(name_of(code, &t), calls++ ? "ZSt9terminatev" : "cxa_begin_catch")) return false;
                at += t.size;
            }
            return calls == 2;
        }
        if (s.flow == FLOW_JUMP && s.has_target) at = s.target;
        else if (s.flow != FLOW_ON) return false;
        else at += s.size;
    }
    return false;
}

/* ---- x86, Visual C++: states from the code ---- */
typedef struct x86_registration {
    uint64_t first, link;
    int32_t state;          /* EBP displacement, or zero without a proven record. */
    int32_t saved_esp;
    unsigned bias;          /* The funclet adds this to the EBP supplied by the runtime. */
    bool stores;            /* clang-cl uses frame stores instead of the three pushes. */
} x86_registration;
#if XXDECOMPILER_ENABLE_X86
static x86_registration registration_of(const xxdecompiler_eh_code *code, uint64_t begin);
#endif
typedef struct seen {
    int32_t state;
    uint8_t is; /* 0 not met, 1 one state, 2 several. */
    uint8_t size;
} seen;
static int by_range(const void *a, const void *b)
{
    const xxdecompiler_eh_range *x = (const xxdecompiler_eh_range *)a, *y = (const xxdecompiler_eh_range *)b;
    return x->begin < y->begin ? -1 : x->begin > y->begin;
}
static bool x86_ranges(xxdecompiler_eh_function *eh, const xxdecompiler_eh_code *code, int32_t state_slot)
{
    walker w;
    bool memory = true, known = true, open = false;
    if (eh->address < code->address || eh->address - code->address >= code->size) return true;
    if (!open_walker(&w, code, eh->address)) return false;
    seen *at_place = (seen *)calloc(w.size + 1, sizeof(*at_place));
    if (!at_place) {
        close_walker(&w);
        return false;
    }
#define ARRIVE(place, value)                                                                                                      \
    do {                                                                                                                          \
        const uint64_t p_ = (place);                                                                                              \
        const seen v_ = (value);                                                                                                  \
        if (p_ >= w.base && p_ - w.base < w.size) {                                                                               \
            seen *t_ = at_place + (p_ - w.base);                                                                                  \
            if (!t_->is || (t_->is == 1 && (v_.is == 2 || t_->state != v_.state))) {                                              \
                *t_ = (seen){v_.state, t_->is ? 2 : v_.is, 0};                                                                    \
                w.mark[p_ - w.base] = 0;                                                                                          \
                (void)add_work(&w, p_, 1, &memory);                                                                               \
            }                                                                                                                     \
        } else known = false;                                                                                                     \
    } while (0)
    ARRIVE(eh->address, ((seen){-1, 1, 0}));
    for (size_t t = 0; t < eh->try_count; t++)
        for (uint32_t k = 0; k < eh->tries[t].handler_count; k++) {
            const xxdecompiler_eh_handler *h = eh->handlers + eh->tries[t].first_handler + k;
            ARRIVE(h->address, ((seen){eh->tries[t].high + 1, 1, 0}));
            for (unsigned r = 0; r < h->resume_count; r++) ARRIVE(h->resume[r], ((seen){eh->tries[t].high + 1, 1, 0}));
        }
    while (memory && w.work_count) {
        const uint64_t at = w.work[--w.work_count];
        const seen now = at_place[at - w.base];
        seen next = now;
        step s;
        w.mark[at - w.base] = 0;
        if (++w.steps > WALK_LIMIT || !read_state_step(code, at, &s, state_slot)) {
            known = false;
            continue;
        }
        if (s.flow == FLOW_CALL && now.is == 2) open = true;
        if (s.state_write) {
            if (!s.state_known) known = false;
            else if (s.state_bytes == 4) next = (seen){s.state, 1, 0};
            else if (now.is == 1) next.state = (int32_t)(((uint32_t)now.state & ~UINT32_C(0xff)) | ((uint32_t)s.state & 0xff));
        }
        at_place[at - w.base].size = (uint8_t)s.size;
        w.mark[at - w.base] = 1; /* A reached instruction for the dispatch proof. */
        if (s.flow == FLOW_RETURN || s.flow == FLOW_STOP || x86_throws(code, &s)) continue;
        if ((s.flow == FLOW_JUMP || s.flow == FLOW_BRANCH) && !s.has_target) {
            uint64_t targets[1024];
            const size_t count = switch_targets(&w, at, eh->address, 0, targets);
            w.mark[at - w.base] = 2;
            if (!count) known = false;
            for (size_t i = 0; i < count; ++i) ARRIVE(targets[i], next);
        }
        if ((s.flow == FLOW_JUMP || s.flow == FLOW_BRANCH) && s.has_target) ARRIVE(s.target, next);
        if (s.flow != FLOW_JUMP) ARRIVE(at + s.size, next);
    }
#undef ARRIVE
    size_t count = 0;
    for (int round = 0; memory && round < 2; round++) {
        size_t n = 0;
        for (size_t i = 0; i < w.size; i++) {
            const seen *p = at_place + i;
            const uint64_t begin = w.base + i;
            uint32_t state = XXDECOMPILER_EH_NONE;
            if (!round && known && w.mark[i] == 2) {
                /* A case discovered later may bypass the guard. */
                uint64_t targets[1024];
                if (!switch_targets(&w, begin, eh->address, 0, targets)) known = false;
            }
            if (p->is != 1 || !p->size) continue;
            for (size_t k = 0; k < eh->state_count && p->state >= 0; k++)
                if (eh->states[k].number == p->state) state = (uint32_t)k;
            if (p->state >= 0 && state == XXDECOMPILER_EH_NONE) known = false;
            if (round) {
                if (n && eh->ranges[n - 1].end == begin && eh->ranges[n - 1].state == state) eh->ranges[n - 1].end = begin + p->size;
                else eh->ranges[n++] = (xxdecompiler_eh_range){begin, begin + p->size, state};
            } else n++;
        }
        if (!round && n && !(eh->ranges = (xxdecompiler_eh_range *)malloc(n * sizeof(*eh->ranges)))) memory = false;
        if (round) count = n;
    }
    if (memory && count) qsort(eh->ranges, count, sizeof(*eh->ranges), by_range);
    eh->range_count = memory ? count : 0;
    eh->ranges_known = memory && known && !open;
    eh->calls_unknown = memory && known && open;
    free(at_place);
    close_walker(&w);
    return memory;
}

/* A compiler may put continuation addresses in the table or compute
 * them in the catch code. In the latter case the enclosing catch might
 * already have been read when a new entry into it becomes known. */
static bool complete_funclets(xxdecompiler_eh_function *eh, const xxdecompiler_eh_code *code)
{
    enum { FROM_TABLE, PENDING, VISITED };
    unsigned char *state = calloc(eh->handler_count, 1);
    if (!state) return false;
    for (size_t i = 0; i < eh->handler_count; ++i) {
        xxdecompiler_eh_handler *h = eh->handlers + i;
        if (!h->funclet || h->kind != XXDECOMPILER_EH_CATCH) continue;
        if (h->resume_count) h->resume_complete = true;
        else state[i] = PENDING;
    }
    bool again;
    do {
        again = false;
        for (size_t i = 0; i < eh->handler_count; ++i) {
            if (state[i] != PENDING) continue;
            xxdecompiler_eh_handler *h = eh->handlers + i;
            const unsigned before = h->resume_count;
            if (!funclet_resumes(h, code, eh)) {
                free(state);
                return false;
            }
            state[i] = VISITED;
            if (h->resume_count == before) continue;
            for (size_t j = 0; j < eh->handler_count; ++j) {
                const xxdecompiler_eh_handler *outer = eh->handlers + j;
                if (state[j] != VISITED || outer->group == h->group) continue;
                for (unsigned k = 0; k < h->resume_count; ++k)
                    if (h->resume[k] > outer->address && h->resume[k] < outer->end) {
                        state[j] = PENDING;
                        again = true;
                        break;
                    }
            }
        }
    } while (again);
    free(state);
    return true;
}

bool xxdecompiler_eh_complete(xxdecompiler_eh_function *eh, const xxdecompiler_eh_code *code)
{
    const bool nested = !eh->itanium && !code->arm && code->mode == 64 && eh->handler_count > 1;
    if (nested && !complete_funclets(eh, code)) return false;
    for (size_t i = 0; i < eh->handler_count; i++) {
        xxdecompiler_eh_handler *h = eh->handlers + i;
        if (h->kind != XXDECOMPILER_EH_CATCH) {
            if (h->kind == XXDECOMPILER_EH_EXCEPT) h->body = h->address;
            continue;
        }
        if (h->funclet) {
            h->body = h->address;
            if (!nested) {
                if (h->resume_count) h->resume_complete = true;
                else if (!funclet_resumes(h, code, eh)) return false;
            }
        } else if (!h->type_known && !h->type_address && only_terminates(code, h->address)) h->kind = XXDECOMPILER_EH_TERMINATE;
        else {
            bool first = true;
            for (size_t k = 0; k < i && first; k++) first = eh->handlers[k].kind != XXDECOMPILER_EH_CATCH || eh->handlers[k].address != h->address;
            if (first) dispatch(eh, code, h->address);
        }
    }
    for (size_t i = 0; eh->itanium && i < eh->handler_count; i++)
        if (eh->handlers[i].kind == XXDECOMPILER_EH_CATCH && !catch_body(eh->handlers + i, code)) return false;
    if (!eh->itanium && !code->arm && code->mode == 32 && !eh->ranges) {
        x86_registration r = {0};
#if XXDECOMPILER_ENABLE_X86
        r = registration_of(code, eh->address);
#endif
        if (r.state) {
            eh->x86_registration_depth = (uint32_t)(4 - (r.saved_esp ? r.saved_esp : r.state - 8));
            /* Catch descriptors count from the runtime's frame. The code
             * after the funclet's adjustment addresses the original EBP. */
            for (size_t i = 0; i < eh->handler_count; ++i) {
                xxdecompiler_eh_handler *h = eh->handlers + i;
                if (r.bias && h->kind == XXDECOMPILER_EH_CATCH && h->has_object) {
                    if (h->object < INT32_MIN + (int32_t)r.bias || h->object > INT32_MAX) eh->funclets_unknown = true;
                    else h->object -= r.bias;
                }
            }
        }
        if (!x86_ranges(eh, code, r.state ? r.state : -4)) return false;
    }
    eh->what = xxdecompiler_eh_classify(eh);
    return true;
}

/* ---- words ---- */
typedef struct text {
    char *data;
    size_t size, room;
    bool failed;
} text;
static void say(text *t, const char *format, ...)
{
    va_list list;
    va_start(list, format);
    const int n = vsnprintf(NULL, 0, format, list);
    va_end(list);
    if (n < 0 || t->failed) return;
    if (t->size + (size_t)n + 1 > t->room) {
        const size_t room = (t->size + (size_t)n + 1) * 2;
        char *grown = (char *)realloc(t->data, room);
        if (!grown) {
            t->failed = true;
            return;
        }
        t->data = grown;
        t->room = room;
    }
    va_start(list, format);
    (void)vsnprintf(t->data + t->size, (size_t)n + 1, format, list);
    va_end(list);
    t->size += (size_t)n;
}
static void say_handler(text *t, const xxdecompiler_eh_handler *h)
{
    switch (h->kind) {
        case XXDECOMPILER_EH_CATCH:
            if (h->type) say(t, "catch of %s at 0x%" PRIx64, h->type, h->address);
            else say(t, "catch (...) at 0x%" PRIx64, h->address);
            break;
        case XXDECOMPILER_EH_SPECIFICATION: say(t, "exception specification at 0x%" PRIx64, h->address); break;
        case XXDECOMPILER_EH_EXCEPT: say(t, "__except at 0x%" PRIx64, h->address); break;
        case XXDECOMPILER_EH_FINALLY: say(t, "__finally at 0x%" PRIx64, h->address); break;
        case XXDECOMPILER_EH_TERMINATE: say(t, "noexcept"); break;
        default: say(t, "clean-up at 0x%" PRIx64, h->address); break;
    }
}
void xdc_eh_reason(const xxdecompiler_eh_function *eh, char *out, size_t size)
{
    text t = {0};
    size_t left = 0, cleanups = 0;
    say(&t, "%s", XDC_X86_HANDLES_EXCEPTIONS);
    for (size_t i = 0; i < eh->handler_count; i++) {
        const xxdecompiler_eh_handler *h = eh->handlers + i;
        if (h->kind == XXDECOMPILER_EH_CLEANUP) {
            cleanups++;
            continue;
        }
        if (h->kind == XXDECOMPILER_EH_TERMINATE) continue;
        const size_t before = t.size;
        say(&t, "%s", before == strlen(XDC_X86_HANDLES_EXCEPTIONS) ? ": " : "; ");
        say_handler(&t, h);
        if (t.size + 32 > size && !t.failed) { /* Whole items, and room for how many more there are. */
            t.size = before;
            t.data[before] = 0;
            left++;
        }
    }
    if (left) say(&t, " and %zu more", left);
    else if (cleanups && t.size + 24 < size) say(&t, "; %zu clean-up%s", cleanups, cleanups == 1 ? "" : "s");
    snprintf(out, size, "%s", t.failed || !t.data ? XDC_X86_HANDLES_EXCEPTIONS : t.data);
    free(t.data);
}
/* Nothing in a name may end the comment. */
static void say_safely(text *t, const char *s)
{
    for (; *s; s++) say(t, "%s%c", *s == '/' && t->size && t->data && t->data[t->size - 1] == '*' ? " " : "", (unsigned char)*s < 32 ? ' ' : *s);
}
char *xdc_eh_note(const xxdecompiler_eh_function *eh)
{
    text t = {0};
    size_t cleanups = 0;
    bool ends = eh->is_noexcept;
    for (size_t i = 0; i < eh->handler_count; i++) {
        cleanups += eh->handlers[i].kind == XXDECOMPILER_EH_CLEANUP;
        ends = ends || eh->handlers[i].kind == XXDECOMPILER_EH_TERMINATE;
    }
    say(&t, "/* " XXDECOMPILER_EH_PARTIAL_MARK "\n");
    if (eh->unlisted)
        say(&t, " * The file does not show its exception tables. What the function does when an\n"
                " * exception passes through it (clean-up, catch) is not known and NOT in the text.\n");
    if (cleanups) {
        say(&t, " * This text is what the function does when no exception passes through it.\n"
                " * When one does, the function also cleans up before the exception goes on\n * to the caller. That is NOT in the text:\n");
        size_t said = 0;
        for (size_t i = 0; i < eh->handler_count; i++) {
            const xxdecompiler_eh_handler *h = eh->handlers + i;
            if (h->kind != XXDECOMPILER_EH_CLEANUP) continue;
            if (said++ == 16) {
                say(&t, " *   and %zu more\n", cleanups - 16);
                break;
            }
            say(&t, " *   ");
            if (h->plain_destructor) say_safely(&t, h->what ? h->what : "a destructor");
            else {
                say(&t, "clean-up at 0x%" PRIx64, h->address);
                if (h->what) say(&t, ": "), say_safely(&t, h->what);
            }
            say(&t, "\n");
        }
    }
    if (ends) say(&t, "%s", eh->is_noexcept || !cleanups ? " * The function is noexcept: an exception that would leave it ends the program\n * (std::terminate). That is NOT in the text.\n"
                                                         : " * An exception from a call that must not throw ends the program (std::terminate).\n");
    say(&t, " */\n");
    if (t.failed) {
        free(t.data);
        return NULL;
    }
    return t.data;
}

/* ---- x86: the code without its registration ---- */
#if XXDECOMPILER_ENABLE_X86
/* 1 to 7 bytes each, as compilers write them. */
static void nops(uint8_t *p, size_t n)
{
    static const uint8_t forms[8][7] = {{0}, {0x90}, {0x66, 0x90}, {0x0f, 0x1f, 0x00}, {0x0f, 0x1f, 0x40, 0x00}, {0x0f, 0x1f, 0x44, 0x00, 0x00}, {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00}, {0x0f, 0x1f, 0x80, 0, 0, 0, 0}};
    while (n) {
        const size_t k = n > 7 ? 7 : n;
        memcpy(p, forms[k], k);
        p += k;
        n -= k;
    }
}
static bool same(const xxdecompiler_eh_code *c, uint64_t at, const char *pattern)
{
    /* Two digits a byte, ".." any. */
    const size_t n = strlen(pattern) / 2;
    if (!byte_there(c, at, n)) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        if (pattern[2 * i] == '.') continue;
        for (unsigned k = 0; k < 2; k++) v = v * 16 + (unsigned)(pattern[2 * i + k] <= '9' ? pattern[2 * i + k] - '0' : pattern[2 * i + k] - 'a' + 10);
        if (c->data[(size_t)(at - c->address) + i] != v) return false;
    }
    return true;
}
/* __EH_prolog3 and __EH_prolog3_GS: the frame of a function compiled for size. */
static bool is_prolog3(const xxdecompiler_eh_code *c, uint64_t at)
{
    static const char *const start = "5064ff35000000008d44240c2b64240c53565789288be8a1........33c550";
    if (!same(c, at, start)) return false;
    at += strlen(start) / 2;
    if (same(c, at, "8945f0") || same(c, at, "8965f0")) at += 3; /* ..._GS, ..._catch */
    return same(c, at, "ff75fcc745fcffffffff8d45f464a300000000c3");
}
static bool is_epilog3(const xxdecompiler_eh_code *c, uint64_t at)
{
    static const char *const end = "8b4df464890d00000000595f5f5e5b8be55d51c3";
    step s;
    if (same(c, at, end)) return true;
    if (!same(c, at, "8b4df033cde8")) return false; /* ..._GS: it looks at the cookie first. */
    return read_step(c, at + 10, &s) && s.flow == FLOW_JUMP && s.has_target && same(c, s.target, end);
}
typedef struct editor {
    const xxdecompiler_eh_code *code;
    xxdecompiler_eh_edit *edits;
    size_t count, room;
} editor;
/* `size` bytes at `address` become `n` given ones and no-operations. */
static void change(editor *e, uint64_t address, size_t size, const uint8_t *bytes, size_t n)
{
    if (e->count >= e->room || size > sizeof(e->edits->bytes) || n > size) {
        e->count = SIZE_MAX;
        return;
    }
    xxdecompiler_eh_edit *to = e->edits + e->count++;
    to->address = address;
    to->size = (uint8_t)size;
    if (n) memcpy(to->bytes, bytes, n);
    nops(to->bytes + n, size - n);
}
/* ---- __EH_prolog3 and __EH_epilog3 ----
 * The epilogue's call leaves 5 bytes for one written out: LEA ESP,[EBP-n]
 * (3 bytes), a POP for each saved register, LEAVE. So only the registers that
 * the function changes are saved, and where 5 bytes are not enough, the POPs
 * alone do it when the stack's depth there is known, or the instructions
 * before, when they only clear the stack; else a place not far behind. */
enum { NO_DEPTH = INT32_MIN };
static unsigned saved_bit(uint32_t id)
{
    unsigned bits;
    const int i = register_of(NULL, id, &bits);
    if (i == 3 || id == CDISASM_X86_REG_BX || id == CDISASM_X86_REG_BL || id == CDISASM_X86_REG_BH) return 1;
    if (i == 6 || id == CDISASM_X86_REG_SI) return 2;
    return i == 7 || id == CDISASM_X86_REG_DI ? 4 : 0;
}
/* The bytes of arguments a function takes off the stack; false when its
 * returns do not agree or none is found. */
static bool pops_of(const xxdecompiler_eh_code *code, uint64_t target, unsigned *pops)
{
    enum { STARTS = 64, STEPS = 4000 };
    uint64_t starts[STARTS], seen[STARTS];
    size_t count = 1, met = 1;
    bool found = false;
    starts[0] = seen[0] = target;
    for (unsigned n = 0; count;) {
        uint64_t at = starts[--count];
        for (;; n++) {
            step s;
            if (n >= STEPS || !read_step(code, at, &s) || (s.flow == FLOW_JUMP && !s.has_target)) return false;
            if (s.flow == FLOW_STOP) break;
            if (s.flow == FLOW_RETURN) {
                const uint8_t *const p = code->data + (size_t)(at - code->address);
                const unsigned value = s.size == 3 ? p[1] | (unsigned)p[2] << 8 : 0;
                if ((s.size != 1 && s.size != 3) || (found && value != *pops)) return false;
                *pops = value;
                found = true;
                break;
            }
            if (s.flow == FLOW_BRANCH || s.flow == FLOW_JUMP) {
                bool known = false;
                for (size_t i = 0; i < met; i++) known = known || seen[i] == s.target;
                if (!known) {
                    if (met == STARTS) return false;
                    seen[met++] = starts[count++] = s.target;
                }
                if (s.flow == FLOW_JUMP) break;
            }
            at += s.size;
        }
    }
    return found;
}
/* The depth of the stack behind an instruction, in bytes. */
static int32_t depth_after(const xxdecompiler_eh_code *code, uint64_t at, const step *s, int32_t depth)
{
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = 32};
    cdisasm_instruction d;
    unsigned bits, pops;
    if (depth == NO_DEPTH || !xdc_x86_decode_at(&image, at, &d)) return NO_DEPTH;
    const cdisasm_opcode *o = d.opcode;
    if (s->flow == FLOW_CALL) return s->has_target && pops_of(code, s->target, &pops) ? depth - (int32_t)pops : NO_DEPTH;
    if (s->flow != FLOW_ON) return depth;
    if (d.name_id == CDISASM_X86_NAME_PUSH && d.operand_count == 1 && !(d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) return depth + 4;
    const bool to_esp = d.operand_count && register_of(o, o[0].reg, &bits) == 4;
    if (d.name_id == CDISASM_X86_NAME_POP && d.operand_count == 1 && !(d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE)) return to_esp ? NO_DEPTH : depth - 4;
    if (to_esp && d.operand_count == 2 && o[1].type == CDISASM_OPERAND_IMMEDIATE && (d.name_id == CDISASM_X86_NAME_ADD || d.name_id == CDISASM_X86_NAME_SUB)) {
        const int32_t by = (int32_t)(uint32_t)o[1].imm;
        if (by < -0x100000 || by > 0x100000) return NO_DEPTH;
        return d.name_id == CDISASM_X86_NAME_ADD ? depth - by : depth + by;
    }
    if (d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_TEST) return depth;
    if (to_esp || d.name_id == CDISASM_X86_NAME_LEAVE || d.name_id == CDISASM_X86_NAME_PUSHFD || d.name_id == CDISASM_X86_NAME_POPFD || d.name_id == CDISASM_X86_NAME_PUSHAD || d.name_id == CDISASM_X86_NAME_POPAD || d.name_id == CDISASM_X86_NAME_PUSH ||
        d.name_id == CDISASM_X86_NAME_POP || d.name_id == CDISASM_X86_NAME_XCHG)
        return NO_DEPTH;
    return depth;
}
static size_t put_pops(uint8_t *body, unsigned saved)
{
    size_t n = 0;
    if (saved & 4) body[n++] = 0x5f;
    if (saved & 2) body[n++] = 0x5e;
    if (saved & 1) body[n++] = 0x5b;
    return n;
}
/* PUSH size; MOV EAX,handler; CALL __EH_prolog3 becomes PUSH EBP; MOV EBP,ESP;
 * SUB ESP,..; PUSH the registers. The locals stay where they are. */
static bool prolog3_locals(const xxdecompiler_eh_code *c, uint64_t begin, uint64_t call, uint32_t *locals)
{
    if (call - begin == 7 && same(c, begin, "6a..b8")) *locals = (uint32_t)(int32_t)(int8_t)c->data[(size_t)(begin + 1 - c->address)];
    else if (call - begin == 10 && same(c, begin, "68........b8")) *locals = word_at(c, begin + 1);
    else return false;
    return !(*locals & 3) && *locals <= 0x100000;
}
static void write_prolog3(editor *e, uint64_t begin, uint64_t call, uint32_t locals, unsigned saved)
{
    uint8_t body[15] = {0x55, 0x8b, 0xec, 0x81, 0xec};
    size_t n = 5;
    const uint32_t below = locals + 12;
    if (below < 128) body[3] = 0x83, body[n++] = (uint8_t)below;
    else
        for (unsigned k = 0; k < 4; k++) body[n++] = (uint8_t)(below >> (8 * k));
    if (saved & 1) body[n++] = 0x53;
    if (saved & 2) body[n++] = 0x56;
    if (saved & 4) body[n++] = 0x57;
    change(e, begin, (size_t)(call + 5 - begin), body, n); /* At most 12 of 12 or 15 bytes. */
}
/* `clear`: that many bytes right before the call only take arguments off the stack. */
static bool write_epilog3(editor *e, uint64_t at, uint64_t begin, uint32_t locals, unsigned saved, int32_t depth, unsigned clear, unsigned pops, xxdecompiler_eh_spare *spares, size_t spare_count)
{
    uint8_t body[16];
    const unsigned count = (saved & 1) + (saved >> 1 & 1) + (saved >> 2 & 1);
    size_t n = 0;
    if (!count) {
        body[n++] = 0xc9;
        change(e, at, 5, body, n);
        return true;
    }
    if (depth != NO_DEPTH && depth >= 0 && !(depth & 3) && (unsigned)depth / 4 + count + 1 <= 5) {
        for (int32_t k = 0; k < depth; k += 4) body[n++] = 0x59; /* POP ECX */
        n += put_pops(body + n, saved);
        body[n++] = 0xc9;
        change(e, at, 5, body, n);
        return true;
    }
    const uint32_t below = 0u - (locals + 12 + 4 * count);
    const bool small = locals + 12 + 4 * count <= 128;
    body[n++] = 0x8d, body[n++] = small ? 0x65 : 0xa5;
    for (unsigned k = 0; k < (small ? 1u : 4u); k++) body[n++] = (uint8_t)(below >> (8 * k));
    n += put_pops(body + n, saved);
    body[n++] = 0xc9;
    if (n <= 5 + clear) {
        change(e, at - clear, 5 + clear, body, n);
        return true;
    }
    body[n++] = pops ? 0xc2 : 0xc3;
    if (pops) body[n++] = (uint8_t)pops, body[n++] = (uint8_t)(pops >> 8);
    for (size_t i = 0; i < spare_count; i++) {
        /* Behind the function and near it: what is further away the library takes for another one. */
        if (spares[i].used || spares[i].size < n || spares[i].address <= at || spares[i].address - begin >= 0xff00) continue;
        const uint32_t away = (uint32_t)(spares[i].address - (at + 5));
        spares[i].used = true;
        change(e, spares[i].address, n, body, n);
        change(e, at, 5, (const uint8_t[]){0xe9, (uint8_t)away, (uint8_t)(away >> 8), (uint8_t)(away >> 16), (uint8_t)(away >> 24)}, 5);
        return true;
    }
    return false;
}
/* EBX, ESI and EDI, as far as the instruction may change them. */
static unsigned changes(const xxdecompiler_eh_code *code, uint64_t at)
{
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = 32};
    cdisasm_instruction d;
    unsigned found = 0;
    if (!xdc_x86_decode_at(&image, at, &d)) return 7;
    if (d.name_id == CDISASM_X86_NAME_PUSH || d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_TEST) return 0;
    for (unsigned i = 0; i < d.operand_count; i++)
        if (d.opcode[i].type == CDISASM_OPERAND_REGISTER && (!i || d.name_id == CDISASM_X86_NAME_XCHG || d.name_id == CDISASM_X86_NAME_XADD)) found |= saved_bit(d.opcode[i].reg);
    /* String instructions step ESI and EDI. */
    const uint8_t *p = code->data + (size_t)(at - code->address);
    for (unsigned i = 0; i < d.opcode_size && (*p == 0xf2 || *p == 0xf3 || *p == 0x66); i++) p++;
    if ((*p >= 0xa4 && *p <= 0xa7) || (*p >= 0xaa && *p <= 0xaf) || (*p >= 0x6c && *p <= 0x6f)) found |= 6;
    if (d.name_id == CDISASM_X86_NAME_POPAD || d.name_id == CDISASM_X86_NAME_CPUID || d.name_id == CDISASM_X86_NAME_CMPXCHG8B) found = 7;
    return found;
}
/* How deep the stack is below EBP where the prologue pushes the cookie, or NO_DEPTH. */
static int32_t cookie_depth(const xxdecompiler_eh_code *code, uint64_t begin, uint64_t cookie)
{
    uint64_t at = begin + (same(code, begin, "8bff") ? 2 : 0);
    int32_t depth = 0;
    if (!same(code, at, "558bec") && !same(code, at, "5589e5")) return NO_DEPTH;
    for (at += 3; at < cookie;) {
        step s;
        if (!read_step(code, at, &s) || s.flow != FLOW_ON) return NO_DEPTH;
        depth = depth_after(code, at, &s, depth);
        at += s.size;
    }
    return at == cookie ? depth : NO_DEPTH;
}
/* Register of MOV reg,FS:[0] or MOV FS:[0],reg. */
static int chain_reg(const xxdecompiler_eh_code *c, uint64_t at, bool store)
{
    if (same(c, at, store ? "64a300000000" : "64a100000000")) return 0;
    if (same(c, at, store ? "6489..00000000" : "648b..00000000") && (word_at(c, at) >> 16 & 0xc7) == 5)
        return (int)(word_at(c, at) >> 19 & 7);
    return -1;
}
/* Both forms have the same three words: previous link, handler, state.
 * Insist on the very stub whose tables were read, the matching stack
 * address installed at FS:[0], and an allocated frame containing it. */
static x86_registration registration_of(const xxdecompiler_eh_code *c, uint64_t begin)
{
    const x86_registration none = {0};
    if (!c->x86_stub || begin < c->address || begin - c->address >= c->size) return none;
    uint64_t at = begin + (same(c, begin, "8bff") ? 2 : 0);
    if (!same(c, at, "558bec") && !same(c, at, "5589e5")) return none;
    at += 3;
    x86_registration r = {0};
    if (same(c, at, "6aff68........") && word_at(c, at + 3) == c->x86_stub &&
        (same(c, at + 7, "64ff3500000000") || same(c, at + 7, "64a10000000050"))) {
        r.first = at;
        r.state = -4;
        at += 14;
    }
    /* Stop at the first transfer. A later triple of constants is data. */
    for (; at - begin < 96;) {
        step s;
        if (!read_step(c, at, &s) || s.flow != FLOW_ON) return none;
        if (r.state) {
            if (same(c, at, "8965f0")) r.saved_esp = -16;
            if (same(c, at, "8d..f4..") && (word_at(c, at) >> 8 & 0xc7) == 0x45 &&
                chain_reg(c, at + 3, true) == (int)(word_at(c, at) >> 11 & 7)) {
                r.link = at + 3;
                if (same(c, r.link + (same(c, r.link, "64a3") ? 6 : 7), "8965f0")) r.saved_esp = -16;
                if (cookie_depth(c, begin, r.link) >= (r.saved_esp ? 16 : 12)) return r;
                return none;
            }
        } else if (same(c, at, "8965..c745..ffffffff8d....c745..........")) {
            /* clang-cl saves registers before allocating the record. It
             * stores ESP one slot below it, then materializes &record. */
            const uint8_t *p = c->data + (size_t)(at - c->address);
            const int32_t state = (int8_t)p[5];
            const int link = (p[11] >> 3) & 7, old = chain_reg(c, at + 20, false);
            if (state > -4 || state < -116 || state % 4 || (int8_t)p[2] != state - 12 ||
                (p[11] & 0xc7) != 0x45 || (int8_t)p[12] != state - 8 || (int8_t)p[15] != state - 4 ||
                word_at(c, at + 16) != c->x86_stub || old < 0 || old == link || old > 2 || link > 2) return none;
            const uint64_t save = at + (p[21] == 0xa1 ? 26 : 27);
            if (!same(c, save, "89......") || (word_at(c, save) >> 8 & 0xff) != (unsigned)(0x45 | old << 3) ||
                (int8_t)(word_at(c, save) >> 16) != state - 8 || chain_reg(c, save + 3, true) != link ||
                cookie_depth(c, begin, at) < 12 - state) return none;
            return (x86_registration){at, save + 3, state, state - 12, (unsigned)(-4 - state), true};
        }
        at += s.size;
    }
    return none;
}
/* An ordinary program read of the handler or link would observe the
 * initializers. Only the matching setup and restore may touch them. */
static bool uses_chain(const xxdecompiler_eh_code *c, const x86_registration *r, uint64_t at)
{
    if (at == r->link - 3 || (r->stores && (at == r->first + 10 || at == r->first + 13))) return true;
    if (at <= r->link || !same(c, at, "8b......")) return false;
    const uint32_t m = word_at(c, at);
    return (m >> 8 & 0xc7) == 0x45 && (int8_t)(m >> 16) == r->state - 8 &&
           chain_reg(c, at + 3, true) == (int)(m >> 11 & 7);
}
/* The epilogue's MOV FS:[0],ECX; POP ECX: the word it takes off is the cookie's.
 * Left alone, the POP would look like the caller taking an argument off after a
 * call. What it does to ESP is said another way; false where that cannot be. */
static bool write_restore(editor *e, uint64_t at, bool framed, int32_t depth)
{
    const xxdecompiler_eh_code *c = e->code;
    if (!same(c, at + 7, "59")) return false;
    if (same(c, at + 8, "8be5") || same(c, at + 8, "c9")) change(e, at, 8, NULL, 0); /* MOV ESP,EBP or LEAVE sets it. */
    else if (!framed) change(e, at, 8, (const uint8_t[]){0x8d, 0x64, 0x24, 0x04}, 4); /* LEA ESP,[ESP+4] */
    else if (depth == NO_DEPTH || depth < 0) return false;
    else {
        const uint32_t below = 0u - (uint32_t)depth;
        change(e, at, 8, (const uint8_t[]){0x8d, 0xa5, (uint8_t)below, (uint8_t)(below >> 8), (uint8_t)(below >> 16), (uint8_t)(below >> 24)}, 6); /* LEA ESP,[EBP-depth] */
    }
    return true;
}
/* The flattened caller already has its original EBP. clang-cl adjusts
 * the runtime's biased value both in a funclet and at a catch resumption.
 * Match only the entries the table and return addresses establish. */
static bool fix_entries(editor *e, const x86_registration *r, const uint64_t *more, size_t count)
{
    const xxdecompiler_eh_code *c = e->code;
    unsigned steps = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint64_t at = more[i];
        const bool pushes = same(c, at, "5550");
        const uint64_t add = at + (pushes ? 2 : 0);
        if (!same(c, add, "83c5..") || c->data[add + 2 - c->address] != r->bias) return false;
        if (pushes) {
            change(e, at, 5, (const uint8_t[]){0x8d, 0x64, 0x24, 0xf8}, 4);
            if (same(c, add + 3, "8965..") && (int8_t)c->data[add + 5 - c->address] == r->saved_esp)
                change(e, add + 3, 3, NULL, 0);
            /* Pair the save with this funclet's own ADD ESP,4; POP EBP.
             * Other exits still go through the ordinary EBP checks. */
            for (uint64_t pc = add + 3;;) {
                step s;
                if (++steps > WALK_LIMIT || !read_step(c, pc, &s)) return false;
                if (same(c, pc, "83c4045dc3")) {
                    change(e, pc, 4, (const uint8_t[]){0x8d, 0x64, 0x24, 8}, 4);
                    break;
                }
                if (s.flow != FLOW_ON && s.flow != FLOW_CALL) break;
                pc += s.size;
            }
        } else change(e, at, 3, NULL, 0);
    }
    return true;
}
size_t xxdecompiler_eh_plain_x86(const xxdecompiler_eh_code *code, uint64_t begin, uint64_t end, xxdecompiler_eh_spare *spares, size_t spare_count, xxdecompiler_eh_edit *edits, size_t room, const uint64_t *more, size_t more_count, uint32_t *depth)
{
    editor e = {code, edits, 0, room};
    walker w;
    bool ok = true, linked = false, state_other = false, helped = false, memory = true;
    bool cookie = false, framed = false; /* The prologue pushes a cookie; in a frame of EBP. */
    int32_t cookie_at = NO_DEPTH;
    uint32_t locals = 0;
    unsigned saved = 0;
    int32_t *depths = NULL; /* For __EH_epilog3: of the stack before each instruction. */
    uint8_t *targets = NULL; /* And where jumps lead. */
    int32_t below = NO_DEPTH; /* ESP under EBP, for `depth`. */
    if (code->mode != 32 || code->arm || begin < code->address || end <= begin || end - code->address > code->size) return 0;
    if (end - begin > WINDOW) end = begin + WINDOW;
    const x86_registration record = registration_of(code, begin);
    if (record.state && record.link >= end) return 0;
    if (depth && record.state) below = cookie_depth(code, begin, record.link);
    if (depth && record.bias && !fix_entries(&e, &record, more, more_count)) return 0;
    if (!open_walker(&w, code, begin)) return SIZE_MAX;
    for (int round = 0; ok && memory && round < 2; round++) {
        memset(w.mark, 0, w.size);
        w.steps = 0;
        (void)add_work(&w, begin, 1, &memory);
        for (size_t i = 0; round && i < more_count; i++)
            if (more[i] >= begin && more[i] < end) (void)add_work(&w, more[i], 1, &memory);
        bool rest = !round && more_count; /* The others once the prologue is known. */
        while (ok && memory && (w.work_count || rest) && e.count != SIZE_MAX) {
            if (!w.work_count) {
                rest = false;
                for (size_t i = 0; i < more_count; i++) {
                    if (more[i] < begin || more[i] >= end) continue;
                    if (depths && depths[more[i] - begin] == NO_DEPTH + 1) depths[more[i] - begin] = 0;
                    (void)add_work(&w, more[i], 1, &memory);
                }
                continue;
            }
            const uint64_t at = w.work[--w.work_count];
            step s;
            if (at < begin || at >= end) continue; /* A jump to another function. */
            if (++w.steps > WALK_LIMIT || !read_state_step(code, at, &s, record.state ? record.state : -4) || s.size > end - at) {
                ok = false;
                break;
            }
            if (!round) {
                if ((record.state && s.header_access && !uses_chain(code, &record, at)) ||
                    (record.saved_esp && s.saved_access && !same(code, at, "8965.."))) {
                    ok = false;
                    break;
                }
                state_other = state_other || s.state_other || (s.state_write && !s.state_known);
                saved |= changes(code, at);
                if (same(code, at, "508d45f464a300000000")) cookie = framed = true, cookie_at = cookie_depth(code, begin, at);
                else if (depth && below == NO_DEPTH && same(code, at, "64a300000000")) below = cookie_depth(code, begin, at);
                else if (same(code, at, "508d4424..64a300000000") || same(code, at, "508d8424........64a300000000")) cookie = true;
            }
            else if (record.state && !state_other && !record.stores && at == record.first) {
                /* Reserve the same three words without publishing the
                 * registration as three initializers of the object below. */
                change(&e, at, 14, (const uint8_t[]){0x8d, 0x64, 0x24, 0xf4}, 4);
            } else if (record.state && !state_other && !record.stores && at > record.first && at < record.first + 14) {
                /* Covered by the preceding edit. */
            } else if (record.stores && !state_other && (at == record.first || at == record.first + 13 || at == record.link - 3))
                change(&e, at, s.size, NULL, 0);
            else if (depth && !record.stores && (!record.state || record.saved_esp) && same(code, at, "8965f0")) change(&e, at, 3, NULL, 0); /* For the runtime, which goes on with it. */
            else if (same(code, at, "64a100000000")) change(&e, at, 6, (const uint8_t[]){0xb8, 0, 0, 0, 0}, 5);
            else if (same(code, at, "64ff3500000000")) change(&e, at, 7, (const uint8_t[]){0x6a, 0}, 2);
            else if (depth && same(code, at, "508d45f464a300000000")) change(&e, at, 4, (const uint8_t[]){0x8d, 0x64, 0x24, 0xfc}, 4); /* LEA ESP,[ESP-4]: no push, so that nobody takes it for an argument. */
            else if (same(code, at, "508d45f464a300000000")) change(&e, at, 4, (const uint8_t[]){0x6a, 0}, 2); /* The cookie, for the handler alone, and the record's address. */
            else if (same(code, at, "64a300000000")) change(&e, at, 6, NULL, 0), linked = true;
            else if ((same(code, at, "6489..00000000") || same(code, at, "648b..00000000")) && (word_at(code, at) >> 16 & 0xc7) == 5) {
                const uint8_t load[] = {(uint8_t)(0xb8 | (word_at(code, at) >> 19 & 7)), 0, 0, 0, 0};
                const bool store = (word_at(code, at) >> 8 & 0xff) == 0x89;
                linked = linked || store;
                if (store && cookie && (word_at(code, at) >> 19 & 7) == 1) ok = write_restore(&e, at, framed, cookie_at);
                else change(&e, at, 7, load, store ? 0 : sizeof(load));
            } else if (s.state_write && !state_other) change(&e, at, s.size, NULL, 0);
            if (s.flow == FLOW_CALL && s.has_target && is_prolog3(code, s.target)) {
                helped = linked = true;
                ok = prolog3_locals(code, begin, at, &locals);
                if (ok && round) {
                    write_prolog3(&e, begin, at, locals, saved);
                    below = (int32_t)(locals + 12 + 4 * ((saved & 1) + (saved >> 1 & 1) + (saved >> 2 & 1)));
                }
                if (ok && !depths) {
                    depths = (int32_t *)malloc((size_t)(end - begin) * sizeof(*depths));
                    targets = (uint8_t *)calloc((size_t)(end - begin), 1);
                    memory = depths && targets;
                    for (size_t i = 0; depths && i < (size_t)(end - begin); i++) depths[i] = NO_DEPTH + 1; /* Not met. */
                }
                if (ok && memory && at + 5 < end) depths[at + 5 - begin] = 0;
            } else if (s.flow == FLOW_CALL && s.has_target && is_epilog3(code, s.target)) {
                step r = {0};
                ok = helped && depths && read_step(code, at + 5, &r) && r.flow == FLOW_RETURN && at + 5 + r.size <= end && (r.size == 1 || r.size == 3);
                if (ok && round) {
                    const uint8_t *const back = code->data + (size_t)(at + 5 - code->address);
                    const int32_t height = depths[at - begin] == NO_DEPTH + 1 ? NO_DEPTH : depths[at - begin];
                    unsigned clear = 0;
                    /* POP ECX, before a place no jump leads to. */
                    while (clear < 8 && at - clear > begin + 12 && !targets[at - clear - begin] && code->data[(size_t)(at - clear - 1 - code->address)] == 0x59 && depths[at - clear - 1 - begin] != NO_DEPTH + 1) clear++;
                    /* Behind a call through a pointer they are all that says how many arguments it has. */
                    if (clear && !same(code, at - clear - 5, "e8")) clear = 0;
                    ok = write_epilog3(&e, at, begin, locals, saved, height, clear, r.size == 3 ? back[1] | (unsigned)back[2] << 8 : 0, spares, spare_count);
                }
                continue;
            }
            uint64_t next[2 + 1024];
            if (x86_throws(code, &s)) continue;
            next[0] = s.flow == FLOW_JUMP || s.flow == FLOW_RETURN || s.flow == FLOW_STOP ? 0 : at + s.size;
            next[1] = (s.flow == FLOW_JUMP || s.flow == FLOW_BRANCH) && s.has_target ? s.target : 0;
            const size_t case_count = s.flow == FLOW_JUMP && !s.has_target ? switch_targets(&w, at, begin, end, next + 2) : 0;
            if (!round && depths && !(s.flow == FLOW_CALL && s.has_target && is_prolog3(code, s.target))) {
                const int32_t after = depth_after(code, at, &s, depths[at - begin] == NO_DEPTH + 1 ? NO_DEPTH : depths[at - begin]);
                for (size_t i = 0; i < 2 + case_count; i++) {
                    if (next[i] < begin || next[i] >= end) continue;
                    int32_t *const there = depths + (next[i] - begin);
                    if (i) targets[next[i] - begin] = 1;
                    if (*there == NO_DEPTH + 1) *there = after;
                    else if (*there != after && *there != NO_DEPTH) { /* Look again from there: nothing is known now. */
                        *there = NO_DEPTH;
                        w.mark[next[i] - w.base] = 0;
                        (void)add_work(&w, next[i], 1, &memory);
                    }
                }
            }
            if (s.flow == FLOW_RETURN || s.flow == FLOW_STOP) continue;
            for (size_t i = 1; i < 2 + case_count; ++i)
                if (next[i]) (void)add_work(&w, next[i], 1, &memory);
            if (s.flow == FLOW_JUMP && !s.has_target && !case_count) {
                /* No complete successor proof. Refuse editing a handler
                 * function instead of walking through its embedded data. */
                if (depth) {
                    ok = false;
                    break;
                }
                for (uint64_t scan = begin; scan < end;) {
                    step t;
                    if (!read_step(code, scan, &t)) break;
                    (void)add_work(&w, scan, 1, &memory);
                    scan += t.size;
                }
            }
            if (s.flow != FLOW_JUMP) (void)add_work(&w, at + s.size, 1, &memory);
        }
        w.work_count = 0;
    }
    close_walker(&w);
    free(depths);
    free(targets);
    if (depth) *depth = below == NO_DEPTH ? 0 : (uint32_t)below, ok = ok && below != NO_DEPTH && below >= 0;
    if (memory && ok && linked && e.count != SIZE_MAX) {
        for (size_t i = 0; i < spare_count; i++) spares[i].kept = spares[i].used;
        return e.count;
    }
    for (size_t i = 0; i < spare_count; i++) spares[i].used = spares[i].kept;
    return !memory || e.count == SIZE_MAX ? SIZE_MAX : 0;
}
#else
size_t xxdecompiler_eh_plain_x86(const xxdecompiler_eh_code *code, uint64_t begin, uint64_t end, xxdecompiler_eh_spare *spares, size_t spare_count, xxdecompiler_eh_edit *edits, size_t room, const uint64_t *more, size_t more_count, uint32_t *depth)
{
    (void)code, (void)begin, (void)end, (void)spares, (void)spare_count, (void)edits, (void)room, (void)more, (void)more_count, (void)depth;
    return 0;
}
#endif
