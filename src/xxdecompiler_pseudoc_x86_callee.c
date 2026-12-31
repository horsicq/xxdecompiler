/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_x86_decode.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include "xxdecompiler_pseudoc_x86_handler.h"
#include <xxdecompiler/xxdecompiler_source.h>
#include <cdisasm/cdisasm_x86.h>
#include <stdlib.h>
#include <string.h>

#define CALLEE_DEPTH_LIMIT 5u
#define CALLEE_SITE_SKIP 2u /* Of these, for a question about one call's site. */
#define CALLEE_STEP_LIMIT 200000u
#define CALLEE_SPAN 65536u
#define COLD_SPAN 4096u
#define DEPTH_UNKNOWN INT32_MIN

typedef struct scan_state {
    unsigned char gpr[16], xmm[16]; /* Written low bits / 4 (so 64 fits as 16, 128 as 32). */
    int32_t depth;                  /* Bytes pushed since entry; the return address is at depth 0. */
    int32_t frame;                  /* Depth EBP/RBP designates, or DEPTH_UNKNOWN. */
    int32_t ecx_slot;               /* x86-32 __fastcall: the depth of the word ECX was pushed to as it came, not written since; or 0. */
    int32_t dx_slot;                /* 16-bit Watcom: the depth of the word a DX to be handed back was saved to; or 0. */
    int32_t base;                   /* Real mode: the depth BX designates after MOV BX, SP, or DEPTH_UNKNOWN. */
    int32_t held_at;                /* x64: the depth a copy of RSP designates (MOV RAX, RSP), */
    unsigned char held;             /* and the register that holds it, plus one; 0 for none. */
    int32_t x87;
    unsigned char left[3];  /* RAX, RDX, XMM0: what a return here would leave. */
    unsigned char width[3]; /* Its bits / 4. */
    unsigned char high;     /* AH..BH written since the entry. */
    uint32_t kept; /* 32-bit Watcom: pushed on this path and popped back before every return. */
    /* x86-32: a register known to be below a bound, for a jump through a table;
     * and the comparison that ends at compared, for the branch there. 0: none. */
    unsigned char bounded, compared_with; /* The register + 1. */
    bool narrow, compared_narrow;           /* Only its low byte is. */
    uint32_t bound, compared_to;
    uint64_t compared;
    uint64_t leaving; /* AH is 4Ch in front of this address: INT 21h there ends the program. */
    uint32_t saved;              /* xdc_x86_callee_contract.gpr_changed: pushed, and popped before every return. */
    unsigned char copy[16]; /* 1 + the incoming XMM register this one is a whole copy of, or 0. */
    uint32_t dead_gpr, dead_xmm; /* Left by a call on every path, not written since. */
    uint32_t spent_gpr, own_gpr; /* The same on some path; written by this body on some path, and by no call since. */
    bool passing;  /* x64: XMM0 holds what an integer shuffle or the load of a whole vector left there. */
    bool branched; /* Some path here has left the entry's straight line. */
    /* RAX, XMM0, EDX (bits 0 to 2): on every path computed or loaded here, and
     * neither read nor stored since: no compiler leaves such a value but to
     * return it. What a call left there is not one. */
    unsigned char fresh;
    bool pushed_constant, edx_constant; /* Immediately preceding constant materialization, on every path. */
    bool weak_high; /* 16-bit: DX can supply a high word, but another path must establish the width. */
    bool high_fresh; /* The same of EDX, on some path. */
    bool product;    /* On every such path the high half a multiplication left there, whose low half EAX still holds. */
    bool open_pair;  /* x86-32: on some path EAX is what a call through a pointer left there: EDX may be its other half. */
    bool known_pair; /* x86-32: on some path EDX:EAX is what a call that returns 64 bits left there. */
    bool second;     /* On some path RDX is what a body left there that computed it and did not use it. */
    bool zeroed;     /* x64: on every path the upper half of RAX is zero: EAX was written last. */
    bool sign_pair;  /* x86-32: on some path EDX is what CDQ left there. */
    bool one_word;   /* x86-32: on every path EDX:EAX is what a call left there whose body, read whole, returns 32 bits. */
    uint64_t unsure; /* What the last call left in RAX and XMM0 is that of this one, too deep to be read; UINT64_MAX: of several; 0: known. */
    bool two;        /* A call's RAX is still there behind another call that left XMM0. */
    /* x86-32: EAX and EDX hold the two words at the same address, or the
     * address of the last one loaded into each, to see that. */
    bool paired;
    unsigned char stack_words; /* Consecutive loads of the low (1) and high (2) locals into EDX:EAX. */
    uint64_t shift_pair; /* Address forming EDX:EAX from the two words of a shift. */
    unsigned char word_base[2]; /* The base register + 1, or 0. */
    int32_t word_at[2];
    bool high_junk; /* x86-32: on every path EDX is what a call left that returns nothing in it. */
    bool high_half; /* 32-bit Watcom: on some path here EDX holds an ADC or SBB, or what came in ECX or EBX, that nothing has read. */
    uint32_t size; /* The constant EAX holds, for a stack probe; or 0. Real mode: the one CX holds, for Borland's SPUSH@. */
    bool argument_copy; /* x64: RAX is a whole argument register's entry value, put there by a MOV. */
    bool helped;        /* x86-32: a helper that links an exception handler in has set the frame up. */
    bool seen;
} scan_state;
/* What one question may cost, and the bodies read for it: many callees call
 * the same few, and a body's contract does not depend on who asks unless it
 * calls back into one still being read (cut) or lies too deep (depth). */
/* What the scan of one body found, and what it takes to say the same again
 * elsewhere: the steps it cost, the bodies it went into, and every target it
 * looked for among the bodies being read. One of those being read now, the
 * scan would end there and find less. */
#define SCAN_CHILDREN 48u
typedef struct scan_record {
    xdc_x86_callee_contract contract;
    uint64_t looked[32]; /* A bit for each target, by its hash. */
    uint64_t child[SCAN_CHILDREN], child_segment[SCAN_CHILDREN];
    unsigned steps, children;
} scan_record;
typedef struct scan_known {
    uint64_t target, segment;
    unsigned depth;
    scan_record *record;
} scan_known;
typedef struct scan_budget {
    unsigned left, count, capacity;
    unsigned skip; /* Levels of calls not to go into, of the limit. */
    scan_known *known;
    uint64_t question; /* What of the image besides its code a contract depends on. */
    scan_record *calls;      /* x86-32, one body alone: the calls it makes, with the registers each finds as the body got them. */
    const scan_record *last; /* What answered the latest scan of a body; NULL where nothing that may be said again. */
} scan_budget;
/* Ordered for the join: a value left on one path outranks the others. */
enum { LEFT_ENTRY, LEFT_JUNK, LEFT_USED, LEFT_VALUE };
typedef struct scan {
    const xdc_x86_image *image;
    uint64_t base;   /* First address of the window. */
    uint64_t entry;  /* The body's. */
    size_t span, capacity;
    uint64_t cold; /* A distant x64 fragment with the same frame. */
    size_t cold_span;
    scan_state *states;
    uint32_t *queue;
    unsigned char *queued;
    size_t head, tail;
    uint32_t *touched; /* The states seen, to clear them. */
    size_t touched_count;
    xdc_x86_callee_contract *out;
    scan_record *record; /* What is found here, to be kept; NULL where it is not. */
    bool other_use[16];
    uint64_t ecx_push;              /* Where scan_state.ecx_slot was pushed. */
    unsigned char xmm_home, home_single, home_other; /* MOVQ spill and scalar uses of each Windows x64 home slot. */
    unsigned char homed, home_address; /* Windows on x64, by position: an argument register stored to its home slot; that slot's address taken. */
    bool value_used;
    bool high_half; /* The above at some return. */
    bool weak_high; /* Some return could supply DX if a caller uses it. */
    unsigned char fresh;       /* scan_state.fresh of every return, an XMM0 that still is the argument aside. */
    bool high_fresh;           /* x86-32: some return leaves EDX fresh. */
    bool open_pair, known_pair; /* scan_state's at some return; known_pair with high_fresh. */
    bool upper_kept;            /* x64: some return without scan_state.zeroed. */
    bool one_word;              /* The same: no result has an upper half. */
    bool unpaired;             /* x86-32: some return without scan_state.paired. */
    int32_t signed_high, popped_high; /* Depths of a sign-extended accumulation and a reloaded upper word. */
    bool missing[3], value[3]; /* Per return register, over all returns. */
    bool moved;                /* 32-bit Watcom: the argument in EAX goes to a register saved for it, to free EAX. */
    bool nothing;              /* Some return surely leaves no result in EAX (RAX), XMM0 or ST0. */
    bool computed;             /* Some return leaves in EAX (RAX) what the body worked out itself and nothing read. */
    bool argument_kept;        /* x86-32: some return leaves the entry value of EAX. */
    bool float_kept;           /* x64: some return leaves the entry value of XMM0. */
    bool straight;             /* Nothing before the instruction at hand has left the straight line. */
    bool copyless;             /* Some return is without scan_state.argument_copy. */
    bool far_body;             /* Real mode: the body returns with RETF. */
    int32_t saved_dx;          /* Real mode: the depth at which the caller's DX was saved, or 0. */
    unsigned widest[3];
    uint64_t site;
    scan_state *at_site;
    uint64_t active[CALLEE_DEPTH_LIMIT + 1];
    unsigned depth;
    scan_budget *budget;
    uint32_t prologue; /* scan_state.saved, before anything can branch. */
    bool weak; /* The read being noted may be of nothing: a push that only makes room. */
    bool partial; /* Not `complete`, but only for the address of an incoming area. */
    bool soft; /* Only a variadic body, storing all argument registers, does the read. */
    bool failed;
    bool control; /* An FNSTCW was met. */
    bool bitwise[16]; /* An incoming XMM register met a bitwise operation or a whole copy. */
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
static void enqueue(scan *s, uint64_t address, const scan_state *from);
/* x86-32: the cases of JMP [table + register * 4], the register below a bound:
 * every word must be readable and lead into the window. */
static bool table_cases(const scan *s, const scan_state *state, const cdisasm_opcode *o, uint32_t *count)
{
    unsigned bits;
    const uint64_t table = (uint32_t)o->imm;
    if (s->image->mode != 32 || o->type != CDISASM_OPERAND_MEMORY || o->base_reg || !o->index_reg || o->scale != 4 || !state->bounded || state->narrow || gpr_index(o->index_reg, &bits) != state->bounded - 1 ||
        !state->bound || state->bound > 1024 || table < s->image->address || table - s->image->address >= s->image->size || (s->image->size - (table - s->image->address)) / 4 < state->bound)
        return false;
    for (uint32_t i = 0; i < state->bound; i++) {
        const size_t at = (size_t)(table - s->image->address) + i * 4u;
        for (unsigned j = 0; s->image->valid && j < 4; j++)
            if (!s->image->valid[at + j]) return false;
        const uint8_t *b = s->image->code + at;
        const uint64_t to = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        if (to < s->base || to - s->base >= s->span || to < s->entry) return false; /* Before the body: a table of functions. */
    }
    *count = state->bound;
    return true;
}
/* The bound of what MOVZX r, BYTE [table + register] loads, 0 for none. */
static uint32_t table_bound(const scan *s, const scan_state *state, const cdisasm_instruction *d)
{
    const cdisasm_opcode *o = d->opcode + 1;
    unsigned bits;
    uint32_t most = 0;
    if (s->image->mode != 32 || d->name_id != CDISASM_X86_NAME_MOVZX || d->operand_count != 2 || o->type != CDISASM_OPERAND_MEMORY || o->size != 1 || !state->bounded || state->narrow || state->bound > 1024 ||
        (o->base_reg && o->index_reg) || (o->index_reg && o->scale > 1) || gpr_index(o->base_reg ? o->base_reg : o->index_reg, &bits) != state->bounded - 1)
        return 0;
    const uint64_t table = (uint32_t)o->imm;
    if (table < s->image->address || table - s->image->address >= s->image->size || s->image->size - (table - s->image->address) < state->bound) return 0;
    for (uint32_t i = 0; i < state->bound; i++) {
        const size_t at = (size_t)(table - s->image->address) + i;
        if (s->image->valid && !s->image->valid[at]) return 0;
        if (s->image->code[at] >= most) most = s->image->code[at] + 1u;
    }
    return most;
}
static bool callee_saved(const scan *s, int r)
{
    if (s->image->mode == 16) return r >= 5 && r <= 7;
    if (r == 3 && s->image->saves) return false; /* Watcom's third argument. */
    return r == 3 || r == 5 || ((r == 6 || r == 7) && !s->image->sysv) || (s->image->mode == 64 && r >= 12);
}
static void read_gpr(scan *s, const scan_state *state, int r, unsigned bits, bool home)
{
    if (r < 0 || r == 4 || !s->out || state->gpr[r] * 4u >= bits) return;
    /* The rest of a saved register the body has written a part of (MOVZX DX,
     * [EAX]; SHL EDX, 8) is no argument: that would have been read first. */
    if (state->kept >> r & 1 && state->gpr[r]) return;
    if (bits > s->out->gpr_bits[r]) s->out->gpr_bits[r] = bits;
    if (!state->gpr[r] && !s->weak) s->out->fresh_gpr |= UINT32_C(1) << r;
    if (!s->soft) s->out->firm_gpr |= UINT32_C(1) << r;
    if (home) s->out->home_only[r] = true;
    else s->other_use[r] = true;
}
static void read_xmm(scan *s, const scan_state *state, int r, unsigned bits)
{
    if (r >= 0 && s->out && state->copy[r] && bits > s->out->xmm_bits[state->copy[r] - 1]) s->out->xmm_bits[state->copy[r] - 1] = bits;
    if (r < 0 || !s->out || state->xmm[r] * 4u >= bits) return;
    if (bits > s->out->xmm_bits[r]) s->out->xmm_bits[r] = bits;
}
/* A call left these registers without a value. */
static void dies(scan_state *state, uint32_t which)
{
    if (which & 1) state->zeroed = false;
    state->dead_gpr |= which;
    state->spent_gpr |= which;
    state->own_gpr &= ~which;
}
static void write_gpr(scan *s, scan_state *state, int r, unsigned bits)
{
    if (r < 0) return;
    if (!r && bits >= 32) state->zeroed = bits == 32 && s->image->mode == 64;
    if (bits == 32 && s->image->mode == 64) bits = 64;
    if (s->out) s->out->gpr_written |= UINT32_C(1) << r & ~state->kept;
    if (s->out && !(state->saved >> r & 1)) s->out->gpr_changed |= UINT32_C(1) << r;
    state->dead_gpr &= ~(UINT32_C(1) << r);
    state->spent_gpr &= ~(UINT32_C(1) << r), state->own_gpr |= UINT32_C(1) << r;
    if (state->gpr[r] * 4u < bits) state->gpr[r] = (unsigned char)(bits / 4);
    if (state->bounded == r + 1) state->bounded = 0;
    if (r == (s->image->mode == 16 ? 1 : 0)) state->size = 0;
    if (r == 5) state->frame = DEPTH_UNKNOWN;
    if (r == 3) state->base = DEPTH_UNKNOWN;
    if (r == 2) state->high_junk = false;
    if (state->held == r + 1) state->held = 0;
}
/* x86-32: memcpy and memmove of Microsoft's library, by their first bytes: the
 * three arguments, the end of the source, and the test for an overlap. Its
 * body goes on through tables and leaves counts in EDX, so what it takes and
 * returns is said here. */
static bool microsoft_copy(const xdc_x86_image *image, uint64_t address)
{
    static const uint8_t framed[] = {0x55, 0x8b, 0xec, 0x57, 0x56, 0x8b, 0x75, 0x0c, 0x8b, 0x4d, 0x10, 0x8b, 0x7d, 0x08},
                         plain[] = {0x57, 0x56, 0x8b, 0x74, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x14, 0x8b, 0x7c, 0x24, 0x0c},
                         rest[] = {0x8b, 0xc1, 0x8b, 0xd1, 0x03, 0xc6, 0x3b, 0xfe, 0x76, 0x08, 0x3b, 0xf8, 0x0f, 0x82};
    if (image->mode != 32 || image->sysv || address < image->address || address - image->address >= image->size) return false;
    const size_t at = (size_t)(address - image->address);
    if (image->size - at < sizeof(framed) + sizeof(rest)) return false;
    for (size_t i = 0; image->valid && i < sizeof(framed) + sizeof(rest); i++)
        if (!image->valid[at + i]) return false;
    return (!memcmp(image->code + at, framed, sizeof(framed)) || !memcmp(image->code + at, plain, sizeof(plain))) && !memcmp(image->code + at + sizeof(framed), rest, sizeof(rest));
}
/* x86-32: a word of the image that leads into the window. */
static bool window_word(const scan *s, uint64_t at, uint64_t *to)
{
    if (at < s->image->address || at - s->image->address >= s->image->size || s->image->size - (at - s->image->address) < 4) return false;
    const size_t offset = (size_t)(at - s->image->address);
    for (unsigned j = 0; s->image->valid && j < 4; j++)
        if (!s->image->valid[offset + j]) return false;
    const uint8_t *b = s->image->code + offset;
    *to = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    return *to >= s->base && *to - s->base < s->span;
}
/* x86-32: MOV r, [table + i * 4]; JMP r, the index without a bound (memcpy's
 * tail): all the words of the table, which ends where one leads elsewhere.
 * The table starts at its address: the word before leads elsewhere too. */
static bool open_table(scan *s, const scan_state *state, uint64_t address, const cdisasm_opcode *jump)
{
    unsigned bits;
    const int r = jump->type == CDISASM_OPERAND_REGISTER ? gpr_index(jump->reg, &bits) : -1;
    if (s->image->mode == 32 && jump->type == CDISASM_OPERAND_MEMORY && jump->index_reg && !jump->base_reg && jump->scale == 4 && !jump->segment_reg) {
        /* JMP [table + i * 4], the index counted up or down from it: every
         * word on both sides, as far as they lead into the window. */
        uint64_t first = (uint32_t)jump->imm, to;
        uint32_t count = 0, before = 0;
        while (before <= 64 && first >= 4 && window_word(s, first - 4, &to)) first -= 4, before++;
        while (count <= 128 && window_word(s, first + count * 4u, &to)) count++;
        if (before > 64 || count < 2 || count > 128) return false;
        /* One away in the data that leads before the body as well is a table of functions. */
        for (uint32_t i = 0; i < count; i++)
            if (window_word(s, first + i * 4u, &to) && to < s->entry && (to > first ? to - first : first - to) > 0x400) return false;
        for (uint32_t i = 0; i < count; i++)
            if (window_word(s, first + i * 4u, &to)) enqueue(s, to, state);
        return true;
    }
    if (s->image->mode != 32 || r < 0 || address < s->image->address + 7) return false;
    const size_t at = (size_t)(address - s->image->address) - 7;
    const uint8_t *b = s->image->code + at;
    for (unsigned j = 0; s->image->valid && j < 7; j++)
        if (!s->image->valid[at + j]) return false;
    if (b[0] != 0x8b || b[1] != (0x04 | r << 3) || (b[2] & 0xc7) != 0x85 || (b[2] & 0x38) == 0x20) return false;
    const uint64_t table = b[3] | (uint32_t)b[4] << 8 | (uint32_t)b[5] << 16 | (uint32_t)b[6] << 24;
    uint64_t to;
    uint32_t count = 0;
    if (table < 4 || window_word(s, table - 4, &to)) return false;
    while (count <= 64 && window_word(s, table + count * 4u, &to)) count++;
    if (count < 2 || count > 64) return false;
    for (uint32_t i = 0; i < count; i++)
        if (window_word(s, table + i * 4u, &to)) enqueue(s, to, state);
    return true;
}
/* From here something reads registers the scan does not see. */
static void open_registers(scan *s, const scan_state *state, uint32_t which)
{
    if (s->out && which == UINT32_MAX) s->out->gpr_changed |= ~state->saved;
    /* What the body saves is no argument of it: Watcom's are free to change. */
    which &= ~state->saved;
    for (int r = 0; s->out && r < 16; r++)
        if ((which >> r & 1) && r != 4 && state->gpr[r] * 4u < s->image->mode) s->out->open_gpr |= UINT32_C(1) << r;
}
/* What a call or a tail call through a pointer is stated to take. */
static void stated_reads(scan *s, const scan_state *state, const xxdecompiler_source_indirect_call *call)
{
    for (size_t i = 0; i < call->parameter_count; i++) {
        const xxdecompiler_source_parameter *const p = call->parameters + i;
        if (p->unread) continue;
        if (p->register_index < 16) read_gpr(s, state, (int)p->register_index, 64, false);
        else if (p->register_index >= XXDECOMPILER_SOURCE_X64_XMM0 && p->register_index < XXDECOMPILER_SOURCE_X64_XMM0 + 8)
            read_xmm(s, state, (int)(p->register_index - XXDECOMPILER_SOURCE_X64_XMM0), p->type.kind == XXDECOMPILER_TYPE_F4 ? 32 : 64);
    }
}
static size_t scan_index(const scan *s, uint64_t address)
{
    if (address >= s->base && address - s->base < s->span) return (size_t)(address - s->base);
    if (address >= s->cold && address - s->cold < s->cold_span) return s->span + (size_t)(address - s->cold);
    return SIZE_MAX;
}
/* GCC can put an unlikely branch far from its entry. With an outstanding
 * stack allocation this is still the same body. Starting a new callee there
 * would mistake spills in its frame for incoming stack arguments. */
static bool branch_in_body(scan *s, uint64_t target, const scan_state *state)
{
    if (scan_index(s, target) != SIZE_MAX) return true;
    if (s->image->mode != 64 || state->depth <= 0 || s->cold_span ||
        target < s->image->address || target - s->image->address >= s->image->size) return false;
    /* The first branch seen can enter in the middle of the fragment. */
    size_t offset = (size_t)(target - s->image->address);
    size_t back = offset < COLD_SPAN / 2 ? offset : COLD_SPAN / 2;
    size_t left = s->image->size - offset + back;
    s->cold = target - back;
    s->cold_span = left < COLD_SPAN ? left : COLD_SPAN;
    return true;
}
static void enqueue(scan *s, uint64_t address, const scan_state *from)
{
    size_t at = scan_index(s, address);
    if (at == SIZE_MAX) {
        if (s->out) s->out->complete = false, s->out->path_lost = s->out->stack_open = true;
        open_registers(s, from, UINT32_MAX);
        return;
    }
    scan_state *to = s->states + at;
    bool changed = false;
    if (!to->seen) {
        *to = *from;
        to->seen = true;
        s->touched[s->touched_count++] = (uint32_t)at;
        changed = true;
    } else {
        for (unsigned i = 0; i < 16; i++) {
            if (from->gpr[i] < to->gpr[i]) to->gpr[i] = from->gpr[i], changed = true;
            if (from->xmm[i] < to->xmm[i]) to->xmm[i] = from->xmm[i], changed = true;
            if (to->copy[i] && from->copy[i] != to->copy[i]) to->copy[i] = 0, changed = true;
        }
        if (to->kept & ~from->kept) to->kept &= from->kept, changed = true;
        if (to->high & ~from->high) to->high &= from->high, changed = true;
        if (to->saved & ~from->saved) to->saved &= from->saved, changed = true;
        if (to->dead_gpr & ~from->dead_gpr) to->dead_gpr &= from->dead_gpr, changed = true;
        if (from->spent_gpr & ~to->spent_gpr) to->spent_gpr |= from->spent_gpr, changed = true;
        if (from->own_gpr & ~to->own_gpr) to->own_gpr |= from->own_gpr, changed = true;
        if (to->dead_xmm & ~from->dead_xmm) to->dead_xmm &= from->dead_xmm, changed = true;
        if (!from->passing && to->passing) to->passing = false, changed = true;
        if (to->pushed_constant && !from->pushed_constant) to->pushed_constant = false, changed = true;
        if (to->edx_constant && !from->edx_constant) to->edx_constant = false, changed = true;
        if (to->weak_high && !from->weak_high) to->weak_high = false, changed = true;
        if (to->fresh & ~from->fresh) to->fresh &= from->fresh, changed = true;
        if (from->high_fresh && to->product && !from->product) to->product = false, changed = true;
        if (from->high_fresh && !to->high_fresh) to->high_fresh = changed = true, to->product = from->product;
        if (from->second && !to->second) to->second = changed = true;
        if (to->zeroed && !from->zeroed) to->zeroed = false, changed = true;
        if (from->two && !to->two) to->two = changed = true;
        if (from->open_pair && !to->open_pair) to->open_pair = changed = true;
        if (from->known_pair && !to->known_pair) to->known_pair = changed = true;
        if (to->one_word && !from->one_word) to->one_word = false, changed = true;
        if (from->sign_pair && !to->sign_pair) to->sign_pair = changed = true;
        if (from->unsure && to->unsure != from->unsure && to->unsure != UINT64_MAX) to->unsure = to->unsure ? UINT64_MAX : from->unsure, changed = true;
        if (to->paired && !from->paired) to->paired = false, changed = true;
        if (to->stack_words && from->stack_words != to->stack_words) to->stack_words = 0, changed = true;
        if (to->shift_pair && to->shift_pair != from->shift_pair) to->shift_pair = 0, changed = true;
        for (unsigned i = 0; i < 2; i++)
            if (to->word_base[i] && (to->word_base[i] != from->word_base[i] || to->word_at[i] != from->word_at[i])) to->word_base[i] = 0, changed = true;
        if (from->branched && !to->branched) to->branched = changed = true;
        if (from->high_half && !to->high_half) to->high_half = changed = true;
        if (!from->high_junk && to->high_junk) to->high_junk = false, changed = true;
        if (to->bounded && (to->bounded != from->bounded || to->bound < from->bound || to->narrow != from->narrow)) {
            /* Upwards only, and seldom: a bound that still moves is none. */
            to->bounded = 0;
            changed = true;
        }
        if (to->compared != from->compared || to->compared_narrow != from->compared_narrow || to->compared_with != from->compared_with || to->compared_to != from->compared_to)
            if (to->compared) to->compared = 0, changed = true;
        if (to->leaving != from->leaving && to->leaving) to->leaving = 0, changed = true;
        if (to->size != from->size && to->size) to->size = 0, changed = true;
        if (to->argument_copy && !from->argument_copy) to->argument_copy = false, changed = true;
        if (to->helped && !from->helped) to->helped = false, changed = true;
        for (unsigned i = 0; i < 3; i++) {
            /* The high half counts only where every path leaves one. */
            if (i == 1 ? from->left[i] < to->left[i] : from->left[i] > to->left[i]) to->left[i] = from->left[i], changed = true;
            if (from->width[i] > to->width[i]) to->width[i] = from->width[i], changed = true;
        }
        if (to->ecx_slot != from->ecx_slot && to->ecx_slot) to->ecx_slot = 0, changed = true;
        if (to->dx_slot != from->dx_slot && to->dx_slot) to->dx_slot = 0, changed = true;
        if (to->depth != from->depth && to->depth != DEPTH_UNKNOWN) to->depth = DEPTH_UNKNOWN, changed = true;
        if (to->frame != from->frame && to->frame != DEPTH_UNKNOWN) to->frame = DEPTH_UNKNOWN, changed = true;
        if (to->base != from->base && to->base != DEPTH_UNKNOWN) to->base = DEPTH_UNKNOWN, changed = true;
        if (to->held && (to->held != from->held || to->held_at != from->held_at)) to->held = 0, changed = true;
        if (to->x87 != from->x87 && to->x87 != DEPTH_UNKNOWN) to->x87 = DEPTH_UNKNOWN, changed = true;
    }
    if (changed && !s->queued[at]) {
        s->queued[at] = 1;
        s->queue[s->tail] = (uint32_t)at;
        s->tail = (s->tail + 1) % (s->capacity + 1);
    }
}
static void leave(scan_state *state, unsigned which, unsigned kind, unsigned bits)
{
    if (which == 1) state->high_half = state->weak_high = false;
    state->fresh &= (unsigned char)~(1u << (which ? 3 - which : 0));
    if (which == 1) state->high_fresh = state->sign_pair = state->second = false;
    if (which != 1) state->two = false;
    if (which < 2) state->open_pair = state->known_pair = state->one_word = false;
    if (!which) state->unsure = 0, state->argument_copy = false;
    if (which < 2) state->paired = false, state->word_base[which] = 0;
    state->left[which] = (unsigned char)kind;
    state->width[which] = (unsigned char)(bits / 4);
}
static void used(scan_state *state, int r)
{
    if (r == 0 && state->left[0] == LEFT_VALUE) state->left[0] = LEFT_USED;
    if (r == 2 && state->left[1] == LEFT_VALUE) state->left[1] = LEFT_USED;
    if (r == 2) state->high_half = state->sign_pair = state->second = false;
}
static void unsure_result(scan *s, uint64_t target)
{
    if (!s->out) return;
    s->out->unsure_call = s->out->result_unsure && s->out->unsure_call != target ? UINT64_MAX : target;
    s->out->result_unsure = true;
}
static void returned(scan *s, const scan_state *state)
{
    s->fresh &= state->fresh;
    if (!state->zeroed) s->upper_kept = true;
    if (state->high_fresh) s->high_fresh = true;
    if (s->out && (state->high_fresh || state->second)) s->out->second_left = true;
    if (state->open_pair || state->second) s->open_pair = true;
    if (state->known_pair || state->high_fresh || state->sign_pair) s->known_pair = true;
    if (state->one_word) s->one_word = true;
    if (state->two && s->out) s->out->two_results = true;
    if (!state->argument_copy) s->copyless = true;
    if (state->unsure && state->left[2] != LEFT_VALUE) unsure_result(s, state->unsure);
    else if (state->left[0] <= LEFT_JUNK && state->left[2] != LEFT_VALUE && state->x87 != 1) s->nothing = true;
    if (state->left[0] == LEFT_VALUE && (state->fresh & 1)) {
        s->computed = true;
        if (s->out && s->image->mode == 32 && state->width[0] * 4u == 32) s->out->computed_eax = true;
    }
    if (!state->paired) s->unpaired = true;
    if (state->high_half) s->high_half = true;
    if (state->weak_high && state->left[1] == LEFT_VALUE) s->weak_high = true;
    for (unsigned i = 0; i < 3; i++) {
        if (!i && s->image->mode != 64 && state->left[i] == LEFT_ENTRY) s->argument_kept = true;
        else if (i == 2 && s->image->mode == 64 && state->left[i] == LEFT_ENTRY) s->float_kept = true;
        else if (state->left[i] <= LEFT_JUNK) s->missing[i] = true;
        else if (!i && s->image->saves && s->image->mode != 64 && state->left[0] == LEFT_USED) s->value_used = true;
        if (state->left[i] == LEFT_VALUE && !(i == 1 && state->weak_high)) {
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
        case CDISASM_X86_NAME_CMPSS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_ROUNDSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_MAXSS:
        case CDISASM_X86_NAME_MINSS:
        case CDISASM_X86_NAME_CVTSI2SS:
        case CDISASM_X86_NAME_CVTSD2SS:
        case CDISASM_X86_NAME_CVTPD2PS:
        case CDISASM_X86_NAME_CVTDQ2PS: return 32;
        case CDISASM_X86_NAME_XORPS:
        case CDISASM_X86_NAME_ANDPS:
        case CDISASM_X86_NAME_XORPD:
        case CDISASM_X86_NAME_ANDPD: {
            /* The sign mask states the format it applies to. */
            const cdisasm_opcode *o = d->opcode + 1;
            if (o->type != CDISASM_OPERAND_MEMORY) return d->name_id == CDISASM_X86_NAME_XORPD || d->name_id == CDISASM_X86_NAME_ANDPD || !state->width[2] ? 64 : state->width[2] * 4u;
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
/* What no compiler makes a scalar floating result with, unless it is one part
 * of a vector: stored to memory, it was a piece of a structure on its way. */
static bool passing_vector(const cdisasm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVD: /* Tiny C copies four bytes to memory via XMM0. */
            return d->operand_count == 2 && d->opcode[1].type == CDISASM_OPERAND_MEMORY;
        case CDISASM_X86_NAME_PSHUFD:
        case CDISASM_X86_NAME_PSHUFLW:
        case CDISASM_X86_NAME_PSHUFHW: return true;
        case CDISASM_X86_NAME_MOVDQA:
        case CDISASM_X86_NAME_MOVDQU:
        case CDISASM_X86_NAME_MOVAPS:
        case CDISASM_X86_NAME_MOVUPS:
        case CDISASM_X86_NAME_MOVAPD:
        case CDISASM_X86_NAME_MOVUPD: return d->operand_count > 1 && d->opcode[1].type == CDISASM_OPERAND_MEMORY;
        default: return false;
    }
}
static bool integer_vector(const cdisasm_instruction *d)
{
    switch (d->name_id) {
        case CDISASM_X86_NAME_PADDB:
        case CDISASM_X86_NAME_PADDW:
        case CDISASM_X86_NAME_PADDD:
        case CDISASM_X86_NAME_PSUBB:
        case CDISASM_X86_NAME_PSUBW:
        case CDISASM_X86_NAME_PSUBD:
        case CDISASM_X86_NAME_PMULLW:
        case CDISASM_X86_NAME_PMULLD:
        case CDISASM_X86_NAME_PMULUDQ:
        case CDISASM_X86_NAME_PMAXSW:
        case CDISASM_X86_NAME_PMINSW:
        case CDISASM_X86_NAME_PMAXUB:
        case CDISASM_X86_NAME_PMINUB:
        case CDISASM_X86_NAME_PMAXSD:
        case CDISASM_X86_NAME_PMINSD:
        case CDISASM_X86_NAME_PMAXUD:
        case CDISASM_X86_NAME_PMINUD:
        case CDISASM_X86_NAME_PUNPCKLDQ:
        case CDISASM_X86_NAME_PINSRD:
        case CDISASM_X86_NAME_PINSRQ:
        case CDISASM_X86_NAME_PINSRW:
        case CDISASM_X86_NAME_PUNPCKLBW:
        case CDISASM_X86_NAME_PUNPCKLWD:
        case CDISASM_X86_NAME_PUNPCKLQDQ: return true;
        default: return false;
    }
}
/* The memory operand is one of the masks that negate a scalar or clear its
 * sign: splatted, or for the lowest lane alone (GCC). */
static bool sign_mask(const scan *s, const cdisasm_instruction *d)
{
    const cdisasm_opcode *o = d->opcode + 1;
    if (o->index_reg || (o->base_reg && o->base_reg != CDISASM_X86_REG_RIP)) return false;
    uint64_t at = o->imm + (o->base_reg == CDISASM_X86_REG_RIP ? d->address + d->opcode_size : 0);
    if (at < s->image->address || s->image->size < 16 || at - s->image->address > s->image->size - 16) return false;
    uint32_t word[4] = {0};
    for (unsigned i = 0; i < 16; i++) word[i / 4] |= (uint32_t)s->image->code[at - s->image->address + i] << (8 * (i % 4));
    if (!word[2] && !word[3] && ((!word[0] && word[1] == UINT32_C(0x80000000)) || (word[0] == UINT32_C(0x80000000) && !word[1]) || (word[0] == UINT32_MAX && word[1] == INT32_MAX) || (word[0] == INT32_MAX && !word[1]))) return true;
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
/* ---- Jump tables, by the code in front of the jump ---- */
typedef struct switch_walk {
    const xdc_x86_cache *cache;
    unsigned mode;
    uint64_t low, high;
    xdc_x86_met met;
    const void *user;
    uint64_t bounded; /* Where the bound was found: nothing may jump in behind it. */
} switch_walk;
static bool table_bytes(const xdc_x86_cache *cache, uint64_t address, unsigned bytes, uint64_t *value)
{
    const xdc_x86_tables *const t = xdc_x86_cached_tables(cache);
    const uint8_t *from = NULL;
    *value = 0;
    if (!t) return false;
    for (size_t i = 0; i < t->count && !from; i++)
        if (address >= t->regions[i].address && address - t->regions[i].address < t->regions[i].size && t->regions[i].size - (size_t)(address - t->regions[i].address) >= bytes)
            from = t->regions[i].data + (size_t)(address - t->regions[i].address);
    if (!from && address >= t->address && address - t->address < t->size && t->size - (size_t)(address - t->address) >= bytes) {
        from = t->code + (size_t)(address - t->address);
        for (unsigned i = 0; t->valid && i < bytes; i++)
            if (!t->valid[(size_t)(address - t->address) + i]) return false;
    }
    for (unsigned i = 0; from && i < bytes; i++) *value |= (uint64_t)from[i] << (8 * i);
    return from != NULL;
}
bool xdc_x86_switch_case(const xdc_x86_cache *cache, const xdc_x86_switch *s, uint32_t i, uint64_t *to)
{
    uint64_t word;
    if (!table_bytes(cache, s->table + (uint64_t)i * s->width, s->width, &word)) return false;
    *to = s->base + (s->width == 4 && s->base ? (uint64_t)(int64_t)(int32_t)(uint32_t)word : word);
    return true;
}
/* The instruction that falls through to this address. */
static bool met_before(const switch_walk *w, uint64_t at, cdisasm_instruction *d)
{
    for (unsigned back = 1; back <= 15 && at >= w->low + back; back++)
        if (w->met(w->user, at - back, d) && d->opcode_size == back) return d->name_id != CDISASM_X86_NAME_JMP && d->name_id != CDISASM_X86_NAME_RET;
    return false;
}
/* Instructions whose operands say all they do to registers and memory. */
static bool plain(const cdisasm_instruction *d)
{
    if (string_form(d)) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVSXD:
        case CDISASM_X86_NAME_MOVSX:
        case CDISASM_X86_NAME_MOVZX:
        case CDISASM_X86_NAME_LEA:
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
        case CDISASM_X86_NAME_INC:
        case CDISASM_X86_NAME_DEC:
        case CDISASM_X86_NAME_AND:
        case CDISASM_X86_NAME_OR:
        case CDISASM_X86_NAME_XOR:
        case CDISASM_X86_NAME_NOT:
        case CDISASM_X86_NAME_NEG:
        case CDISASM_X86_NAME_SHL:
        case CDISASM_X86_NAME_SHR:
        case CDISASM_X86_NAME_SAR:
        case CDISASM_X86_NAME_CMP:
        case CDISASM_X86_NAME_TEST:
        case CDISASM_X86_NAME_NOP:
        case CDISASM_X86_NAME_MOVAPS:
        case CDISASM_X86_NAME_MOVUPS:
        case CDISASM_X86_NAME_MOVDQA:
        case CDISASM_X86_NAME_MOVDQU:
        case CDISASM_X86_NAME_MOVQ:
        case CDISASM_X86_NAME_MOVD:
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_XORPS:
        case CDISASM_X86_NAME_PXOR: return true;
        default: return (d->opcode_groups & CDISASM_GROUP_JUMP) != 0;
    }
}
static int written_register(const cdisasm_instruction *d, unsigned *bits)
{
    *bits = 0;
    return d->operand_count && d->opcode[0].type == CDISASM_OPERAND_REGISTER && (d->opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE) ? gpr_index(d->opcode[0].reg, bits) : -1;
}
/* LEA r, [RIP + n], or the number itself. */
static bool constant_of(const cdisasm_instruction *d, uint64_t *value)
{
    const cdisasm_opcode *const o = d->opcode + 1;
    if (d->operand_count != 2 || o->index_reg || o->segment_reg) return false;
    if (d->name_id == CDISASM_X86_NAME_LEA && o->base_reg == CDISASM_X86_REG_RIP) return *value = d->address + d->opcode_size + o->imm, true;
    return false;
}
/* The constant address a register holds at `at`: set just before, or by the
 * only instruction of the function that writes it (moved out of a loop). */
static bool held_constant(const switch_walk *w, uint64_t at, int r, uint64_t *value)
{
    cdisasm_instruction d;
    unsigned bits;
    bool found = false;
    for (unsigned steps = 0; steps < 24 && met_before(w, at, &d) && plain(&d); steps++) {
        if (written_register(&d, &bits) == r) {
            if (constant_of(&d, value)) return bits == 64;
            if (d.name_id != CDISASM_X86_NAME_MOV || bits != 64 || d.opcode[1].type != CDISASM_OPERAND_REGISTER) return false;
            r = gpr_index(d.opcode[1].reg, &bits);
            if (r < 0 || r == 4) return false;
        }
        at = d.address;
    }
    if (r < 3 || r == 4) return false;
    for (at = w->low; at < w->high; at++) {
        uint64_t other;
        if (!w->met(w->user, at, &d)) continue;
        if ((r == 6 || r == 7) && (string_form(&d) || d.name_id == CDISASM_X86_NAME_MOVSB || d.name_id == CDISASM_X86_NAME_MOVSW || d.name_id == CDISASM_X86_NAME_MOVSQ ||
                                   d.name_id == CDISASM_X86_NAME_STOSB || d.name_id == CDISASM_X86_NAME_STOSW || d.name_id == CDISASM_X86_NAME_STOSD || d.name_id == CDISASM_X86_NAME_STOSQ ||
                                   d.name_id == CDISASM_X86_NAME_SCASB || d.name_id == CDISASM_X86_NAME_CMPSB || undescribed(&d)))
            return false;
        bool writes = written_register(&d, &bits) == r;
        if (d.name_id == CDISASM_X86_NAME_XCHG && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_REGISTER) writes = writes || gpr_index(d.opcode[1].reg, &bits) == r;
        if (!writes || d.name_id == CDISASM_X86_NAME_POP) continue;
        if (!constant_of(&d, &other) || (found && other != *value)) return false;
        *value = other, found = true;
    }
    return found;
}
/* A table's address without its index: a number, plus a register or none. */
static bool table_address(const switch_walk *w, uint64_t at, unsigned base, uint64_t number, uint64_t *table)
{
    unsigned bits;
    uint64_t value = 0;
    if (w->mode == 32) return *table = (uint32_t)number, base == 0;
    if (base && !held_constant(w, at, gpr_index(base, &bits), &value)) return false;
    *table = value + number;
    return true;
}
/* How many values the index has: it is register r (or its low byte) at `at`. */
static uint32_t index_values(switch_walk *w, uint64_t at, unsigned reg, unsigned depth)
{
    cdisasm_instruction d;
    unsigned bits, width;
    int r = gpr_index(reg, &width);
    cdisasm_opcode memory = {0}; /* Loaded from here, once size is set. */
    int above = -1; /* What a branch not taken says of the comparison in front of it. */
    if (r < 0 || r == 4 || high_byte(reg) || width == 16) return 0;
    for (unsigned steps = 0; steps < 32 && met_before(w, at, &d) && plain(&d); steps++) {
        const cdisasm_opcode *const o = d.opcode;
        const int written = written_register(&d, &bits);
        at = d.address;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            above = d.name_id == CDISASM_X86_NAME_JA ? 1 : d.name_id == CDISASM_X86_NAME_JAE ? 0 : -1;
            continue;
        }
        /* At /Od Clang spills the index, uses SUB and JA to test
         * its original register and reloads the spill for the table.
         * Require the exact store immediately before the comparison.
         * Setting bounded there also excludes an entry after the store. */
        if (above >= 0 && w->mode == 64 && (memory.size == 4 || memory.size == 8) &&
            memory.base_reg == CDISASM_X86_REG_RSP && !memory.index_reg &&
            (d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_CMP) &&
            o->type == CDISASM_OPERAND_REGISTER && o->reg != CDISASM_X86_REG_RSP && o->reg != CDISASM_X86_REG_ESP &&
            o->size == memory.size && o[1].type == CDISASM_OPERAND_IMMEDIATE && o[1].imm < 1024) {
            cdisasm_instruction store;
            if (met_before(w, at, &store) && store.name_id == CDISASM_X86_NAME_MOV && store.operand_count == 2 &&
                store.opcode[0].type == CDISASM_OPERAND_MEMORY && store.opcode[0].base_reg == memory.base_reg &&
                !store.opcode[0].index_reg && !store.opcode[0].segment_reg && store.opcode[0].imm == memory.imm &&
                store.opcode[0].size == memory.size && store.opcode[1].type == CDISASM_OPERAND_REGISTER && store.opcode[1].reg == o->reg) {
                w->bounded = store.address;
                return (uint32_t)o[1].imm + (unsigned)above;
            }
        }
        if (d.name_id == CDISASM_X86_NAME_CMP && above >= 0 && o[1].type == CDISASM_OPERAND_IMMEDIATE) {
            const bool same = memory.size ? o->type == CDISASM_OPERAND_MEMORY && o->size == memory.size && o->base_reg == memory.base_reg && o->index_reg == memory.index_reg &&
                                                o->scale == memory.scale && o->imm == memory.imm && !o->segment_reg
                                          : o->type == CDISASM_OPERAND_REGISTER && !high_byte(o->reg) && gpr_index(o->reg, &bits) == r && (width == 8 ? bits == 8 : bits >= 32);
            const uint64_t most = (memory.size ? memory.size == 1 : width == 8) ? (uint8_t)o[1].imm : (uint32_t)o[1].imm;
            if (same) return w->bounded = at, most < 1024 ? (uint32_t)most + (unsigned)above : 0;
        }
        if (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_MOVSXD && d.name_id != CDISASM_X86_NAME_MOVSX && d.name_id != CDISASM_X86_NAME_MOVZX && d.name_id != CDISASM_X86_NAME_LEA &&
            d.name_id != CDISASM_X86_NAME_NOP && d.name_id != CDISASM_X86_NAME_NOT && written >= 0) above = -1;
        if (d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_TEST) above = -1;
        if (memory.size) {
            unsigned ignored;
            if (o->type == CDISASM_OPERAND_MEMORY && (o->access & CDISASM_OPERAND_ACCESS_WRITE)) return 0;
            if (written >= 0 && (written == gpr_index(memory.base_reg, &ignored) || written == gpr_index(memory.index_reg, &ignored))) return 0;
            continue;
        }
        if (written != r) continue;
        if (d.name_id == CDISASM_X86_NAME_AND && bits >= 32 && width >= 32 && o[1].type == CDISASM_OPERAND_IMMEDIATE) return w->bounded = at, o[1].imm < 1024 ? (uint32_t)o[1].imm + 1 : 0;
        if (d.operand_count != 2 || bits < 32 || width == 8) return 0;
        if (o[1].type == CDISASM_OPERAND_REGISTER && (d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_MOVSXD || (d.name_id == CDISASM_X86_NAME_MOVZX && o[1].size == 1))) {
            if (high_byte(o[1].reg)) return 0;
            r = gpr_index(o[1].reg, &width);
            if (r < 0 || r == 4) return 0;
            continue;
        }
        if (o[1].type != CDISASM_OPERAND_MEMORY || o[1].segment_reg) return 0;
        if (d.name_id == CDISASM_X86_NAME_MOVZX && o[1].size == 1 && !depth && o[1].scale <= 1 && (o[1].base_reg || o[1].index_reg)) {
            /* The cases by a byte each, and a table of the different ones. */
            for (unsigned swap = 0; swap < 2; swap++) {
                const unsigned base = swap ? o[1].index_reg : o[1].base_reg, index = swap ? o[1].base_reg : o[1].index_reg;
                uint64_t table, byte, most = 0;
                uint32_t count;
                if (!index || base == CDISASM_X86_REG_RIP || !table_address(w, at, base, o[1].imm, &table) || (count = index_values(w, at, index, 1)) == 0) continue;
                for (uint32_t i = 0; i < count; i++) {
                    if (!table_bytes(w->cache, table + i, 1, &byte)) return 0;
                    if (byte > most) most = byte;
                }
                return (uint32_t)most + 1;
            }
        }
        /* MSVC also reloads a checked dword with MOVSXD. The
         * unsigned upper bound below 1024 makes the extension exact. */
        if (d.name_id == CDISASM_X86_NAME_MOV) {
            if (o[1].size != 4 && !(w->mode == 64 && o[1].size == 8)) return 0;
        } else if (d.name_id == CDISASM_X86_NAME_MOVSXD) {
            if (o[1].size != 4) return 0;
        } else if (d.name_id != CDISASM_X86_NAME_MOVZX || o[1].size != 1) return 0;
        memory = o[1];
    }
    return 0;
}
bool xdc_x86_switch_at(const xdc_x86_cache *cache, unsigned mode, const cdisasm_instruction *jump, uint64_t low, uint64_t high, xdc_x86_met met, const void *user, xdc_x86_switch *out)
{
    switch_walk w = {cache, mode, low, high, met, user, 0};
    const cdisasm_opcode *o = jump->opcode;
    cdisasm_instruction d;
    uint64_t at = jump->address;
    unsigned bits;
    *out = (xdc_x86_switch){0};
    if (!xdc_x86_cached_tables(cache) || jump->name_id != CDISASM_X86_NAME_JMP || jump->operand_count != 1 || (mode != 32 && mode != 64)) return false;
    out->width = mode / 8;
    if (o->type == CDISASM_OPERAND_REGISTER) {
        const int to = gpr_index(o->reg, &bits);
        int other = -1;
        if (mode != 64 || to < 0) return false;
        for (unsigned steps = 0;; steps++) {
            if (steps == 24 || !met_before(&w, at, &d) || !plain(&d) || (d.opcode_groups & CDISASM_GROUP_JUMP)) return false;
            at = d.address;
            const int written = written_register(&d, &bits);
            uint64_t ignored;
            if (written < 0 || (written != to && written != other)) continue;
            if (other < 0 && d.name_id == CDISASM_X86_NAME_ADD && bits == 64 && d.opcode[1].type == CDISASM_OPERAND_REGISTER) {
                other = gpr_index(d.opcode[1].reg, &bits);
                if (other < 0 || other == to || other == 4) return false;
                out->width = 4;
                if (!held_constant(&w, at, other, &out->base) && !held_constant(&w, at, to, &out->base)) return false;
                if (!out->base) return false;
                continue;
            }
            if (other >= 0 && constant_of(&d, &ignored)) continue; /* The base, set after the load. */
            break;
        }
        o = d.opcode + 1;
        if (d.operand_count != 2 || o->type != CDISASM_OPERAND_MEMORY || o->size != out->width ||
            !(d.name_id == CDISASM_X86_NAME_MOV || (d.name_id == CDISASM_X86_NAME_MOVSXD && out->width == 4)))
            return false;
    }
    if (o->type != CDISASM_OPERAND_MEMORY || o->segment_reg || !o->index_reg || o->scale != out->width || o->base_reg == CDISASM_X86_REG_RIP || !table_address(&w, at, o->base_reg, o->imm, &out->table))
        return false;
    out->count = index_values(&w, at, o->index_reg, 0);
    if (!out->count) return false;
    out->load = at;
    out->bounded = w.bounded;
    for (uint32_t i = 0; i < out->count; i++) {
        uint64_t to;
        if (!xdc_x86_switch_case(cache, out, i, &to) || to < low || to >= high) return false;
    }
    for (at = low; at < high; at++) {
        uint64_t to;
        if (met(user, at, &d) && (d.opcode_groups & CDISASM_GROUP_JUMP) && direct_target(&d, &to) && to > w.bounded && to <= jump->address) return false;
    }
    return true;
}
static unsigned looked_bit(uint64_t target)
{
    return (unsigned)(target * UINT64_C(0x9e3779b97f4a7c15) >> 53);
}
static bool looked_for(const scan_record *record, uint64_t target)
{
    const unsigned bit = looked_bit(target);
    return record->looked[bit / 64] >> bit % 64 & 1;
}
/* The scan asks whether this body is being read: no answer where it is a
 * caller's, which the record then says nothing about. */
static void record_target(scan *s, uint64_t target)
{
    const unsigned bit = looked_bit(target);
    for (unsigned i = 0; i < s->depth; i++)
        if (s->active[i] == target) s->record = NULL;
    if (s->record && target != s->active[s->depth]) s->record->looked[bit / 64] |= UINT64_C(1) << bit % 64;
}
/* It went into this body. */
static void record_child(scan *s, uint64_t target, uint64_t segment)
{
    const scan_record *const inner = s->budget->last;
    scan_record *const own = s->record;
    if (!own || target < s->image->address || target - s->image->address >= s->image->size) return;
    for (unsigned i = 0; i < own->children; i++)
        if (own->child[i] == target && own->child_segment[i] == segment && inner) return;
    if (!inner || own->children == SCAN_CHILDREN) {
        s->record = NULL;
        return;
    }
    own->child[own->children] = target, own->child_segment[own->children++] = segment;
    for (unsigned i = 0; i < 32; i++) own->looked[i] |= inner->looked[i];
}
/* The call hands on what these registers held at the body's entry. */
static void record_call(scan *s, const scan_state *state, uint64_t target)
{
    scan_record *const r = s->budget->calls;
    uint64_t mask = 0;
    unsigned i = 0;
    for (unsigned g = 0; g < 3; g++)
        if (state->gpr[g] * 4u < 32 && !(state->saved >> g & 1)) mask |= UINT64_C(1) << g;
    while (i < r->children && r->child[i] != target) i++;
    if (i == SCAN_CHILDREN) {
        open_registers(s, state, 7);
        return;
    }
    if (i == r->children) r->child[r->children] = target, r->child_segment[r->children++] = 0;
    r->child_segment[i] |= mask;
}
static bool scan_body(const xdc_x86_image *, uint64_t target, xdc_x86_callee_contract *, uint64_t site, scan_state *at_site, const uint64_t *active, unsigned depth,
                      scan_budget *budget);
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
/* Return the length of a direct call to target. Near calls wrap in the
 * current code segment. A far call in a relocatable image needs a segment
 * fixup, unlike a fixed image with no relocation information. */
static uint32_t real_call_to(const xdc_x86_image *image, size_t i, uint64_t target, bool relocated, cdisasm_instruction *d)
{
    const uint64_t at = image->address + i;
    if (image->code[i] == 0xe8) {
        if (at - image->segment >= 0x10000 || target - image->segment >= 0x10000) return 0;
        const uint16_t delta = image->code[i + 1] | (uint16_t)image->code[i + 2] << 8;
        if ((uint16_t)(target - at - 3) != delta) return 0;
    } else if (image->code[i] != 0x9a || i + 5 > image->size || (relocated && image->valid[i + 3] != 2)) return 0;
    uint64_t to;
    const uint32_t length = xdc_x86_decode_at(image, at, d);
    return length && d->name_id == CDISASM_X86_NAME_CALL && direct_target(d, &to) && to == target ? length : 0;
}
/* A structure passed by value can have fields the body never reads. Borland
 * leaves its size in CX for SPUSH@. The call after SPUSH@ consumes that copy
 * first, followed by any words the caller had pushed before copying it. */
static bool real_structure_words(const xdc_x86_image *image, size_t end, size_t resume, bool reset, unsigned *words)
{
    /* MOV SP,BP discards the arguments without spelling their total size.
     * In this case count pushes from an empty frame. With explicit cleanup,
     * a frameless caller can also prove its trailing words from their pushes. */
    for (size_t start = end > 48 ? end - 48 : 0; start + 3 <= end; start++) {
        const uint8_t *p = image->code + start;
        const bool frame = p[0] == 0x55 && p[1] == 0x8b && p[2] == 0xec;
        const bool push = (p[0] >= 0x50 && p[0] <= 0x53) || p[0] == 0xff || p[0] == 0x68;
        if (!frame && (reset || !*words || !push)) continue;
        size_t at = frame ? start + 3 : start;
        unsigned pushed = 0;
        while (at < end) {
            cdisasm_instruction d;
            const uint32_t length = xdc_x86_decode_at(image, image->address + at, &d);
            if (!length || length > end - at) break;
            const cdisasm_opcode *a = d.opcode;
            if (frame && !pushed && (d.name_id == CDISASM_X86_NAME_CMP || d.name_id == CDISASM_X86_NAME_TEST)) {
                /* A short conditional jump past the entire call and cleanup
                 * leaves only its fallthrough path reaching the pushes. */
                const size_t branch = at + length;
                if (end - branch < 2) break;
                const uint8_t *jump = image->code + branch;
                if (jump[0] < 0x70 || jump[0] > 0x7f || jump[1] >= 128) break;
                const size_t next = branch + 2;
                if (jump[1] < resume - next || jump[1] >= image->size - next) break;
                at = next;
                continue;
            }
            if (d.name_id == CDISASM_X86_NAME_PUSH && d.operand_count == 1) {
                if (a->size != 2 || (a->type == CDISASM_OPERAND_REGISTER && (a->reg < CDISASM_X86_REG_AX || a->reg > CDISASM_X86_REG_BX))) break;
                if (++pushed > 7) break;
            } else if (frame && !pushed && (d.name_id == CDISASM_X86_NAME_INC || d.name_id == CDISASM_X86_NAME_DEC) && d.operand_count == 1) {
                /* A scalar update can precede the pushes or compute the next word.
                 * Accept only a word register outside the frame or a direct data object. */
                if (a->size != 2 || !((a->type == CDISASM_OPERAND_REGISTER && a->reg >= CDISASM_X86_REG_AX && a->reg <= CDISASM_X86_REG_BX) ||
                                      (a->type == CDISASM_OPERAND_MEMORY && !a->base_reg && !a->index_reg && !a->segment_reg))) break;
            } else if ((d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_LEA) || d.operand_count != 2 ||
                       a->type != CDISASM_OPERAND_REGISTER || a->reg < CDISASM_X86_REG_AX || a->reg > CDISASM_X86_REG_BX) break;
            at += length;
        }
        if (at != end) continue;
        for (size_t j = start; image->valid && j < end; j++)
            if (image->valid[j] != 1) return false;
        if (!reset && *words != pushed) return false;
        *words = pushed;
        return true;
    }
    return !reset && !*words;
}
static bool real_structure_call(const xdc_x86_image *image, size_t at, const cdisasm_instruction *call, bool relocated, unsigned *size, unsigned *trailing)
{
    /* Two POP CX instructions discard a four-byte argument, including
     * the alignment byte when SPUSH@ copies a three-byte record. */
    const size_t after = at + call->opcode_size;
    const bool pops = image->size - after >= 2 && image->code[after] == 0x59 && image->code[after + 1] == 0x59 &&
                      (image->size - after == 2 || image->code[after + 2] != 0x59);
    uint16_t offset;
    if (pops && !xdc_x86_far(call) && xdc_x86_word_pair16(image->code, at, &offset)) {
        for (size_t j = at - 8; image->valid && j < after + 2; j++)
            if (image->valid[j] != 1) return false;
        *size = 4;
        *trailing = 0;
        return true;
    }
    /* MOV CX, N; CALL SPUSH@; CALL body. Either far call within a segment
     * can use PUSH CS followed by a near call. Only a direct far call has
     * a segment word in the instruction for the loader to relocate. */
    for (size_t back = 6; back <= 9 && back <= at; back++) {
        const size_t start = at - back;
        const uint8_t *p = image->code + start;
        if (p[0] != 0xb9) continue;
        const bool far_helper = p[3] == 0x9a;
        const bool push_cs = p[3] == 0x0e && p[4] == 0xe8;
        if (!far_helper && !push_cs && p[3] != 0xe8) continue;
        const size_t opcode = push_cs ? 4 : 3;
        const size_t setup = opcode + (far_helper ? 5 : 3);
        if (back != setup && (back != setup + 1 || p[setup] != 0x0e || xdc_x86_far(call))) continue;
        cdisasm_instruction d;
        uint64_t helper;
        if (xdc_x86_decode_at(image, image->address + start + opcode, &d) != setup - opcode || d.name_id != CDISASM_X86_NAME_CALL || !direct_target(&d, &helper)) continue;
        const unsigned kind = xdc_x86_runtime_helper(image, helper);
        if ((kind & 0xff) != XDC_X86_HELPER16_PUSH || (far_helper || push_cs) == ((kind & XDC_X86_HELPER16_NEAR) != 0)) continue;
        const unsigned bytes = p[1] | (unsigned)p[2] << 8;
        if (!bytes || bytes > INT16_MAX || (bytes & 1)) return false;
        /* Both bytes of a far segment are relocated in a relocatable MZ.
         * Neither the size nor a near displacement may be relocated. */
        const uint32_t length = pops ? 2 : xdc_x86_decode_at(image, image->address + after, &d);
        if (!pops && (!length || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER || d.opcode[0].reg != CDISASM_X86_REG_SP)) return false;
        for (size_t j = start; image->valid && j < after + length; j++) {
            const bool segment = (far_helper && j >= start + 6 && j < start + 8) || (xdc_x86_far(call) && j >= at + 3 && j < after);
            if (image->valid[j] != (relocated && segment ? 2 : 1)) return false;
        }
        unsigned words = 0;
        const bool reset = !pops && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_BP;
        if (pops) {
            if (bytes != 4) return false;
        } else if (d.name_id == CDISASM_X86_NAME_ADD && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
            const uint64_t cleanup = d.opcode[1].imm;
            if (cleanup < bytes || cleanup > bytes + 14 || (cleanup & 1)) return false;
            words = (unsigned)(cleanup - bytes) / 2;
        } else if (!reset) return false;
        if (!real_structure_words(image, start, after + length, reset, &words) || bytes + 2 * words > INT16_MAX) return false;
        *size = bytes;
        *trailing = words;
        return true;
    }
    return false;
}
/* A second SPUSH@ or a scalar PUSH between SPUSH@ and the consumer
 * invalidates the single-copy interpretation. Accept only straight-line
 * register setup and verified pushes: no store may change a copy's source.
 * Return -1 for a recognized group with inconsistent cleanup. */
static int real_structure_group(const xdc_x86_image *image, size_t at, const cdisasm_instruction *call, bool relocated, xdc_x86_arguments16 *args)
{
    for (size_t start = at > 192 ? at - 192 : 0; start + 6 < at; start++) {
        if (image->code[start] != 0xb9) continue;
        size_t pos = start;
        unsigned total = 0, count = 0;
        uint16_t sizes[8];
        while (pos < at) {
            const uint8_t *p = image->code + pos;
            cdisasm_instruction d;
            unsigned bytes = 0;
            size_t length;
            if (at - pos >= 6 && p[0] == 0xb9 && (p[3] == 0xe8 || p[3] == 0x9a)) {
                const bool far_helper = p[3] == 0x9a;
                uint64_t helper;
                length = far_helper ? 8 : 6;
                if (length > at - pos || xdc_x86_decode_at(image, image->address + pos + 3, &d) != length - 3 ||
                    d.name_id != CDISASM_X86_NAME_CALL || !direct_target(&d, &helper)) break;
                const unsigned kind = xdc_x86_runtime_helper(image, helper);
                if ((kind & 0xff) != XDC_X86_HELPER16_PUSH || far_helper == ((kind & XDC_X86_HELPER16_NEAR) != 0)) break;
                bytes = p[1] | (unsigned)p[2] << 8;
                if (!bytes || bytes > INT16_MAX || (bytes & 1)) break;
            } else {
                if (!count) break;
                length = xdc_x86_decode_at(image, image->address + pos, &d);
                if (!length || length > at - pos) break;
                const cdisasm_opcode *a = d.opcode;
                if (d.name_id == CDISASM_X86_NAME_PUSH && d.operand_count == 1) {
                    if (p[0] == 0x0e && pos + 1 == at && !xdc_x86_far(call)) { pos++; break; }
                    if (a->size != 2 || (a->type == CDISASM_OPERAND_REGISTER && (a->reg < CDISASM_X86_REG_AX || a->reg > CDISASM_X86_REG_BX))) break;
                } else if ((d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_LEA) || d.operand_count != 2 ||
                           a->type != CDISASM_OPERAND_REGISTER || a->reg < CDISASM_X86_REG_AX || a->reg > CDISASM_X86_REG_BX) break;
            }
            for (size_t j = 0; image->valid && j < length; j++)
                if (image->valid[pos + j] != (relocated && bytes && j >= 6 ? 2 : 1)) return -1;
            pos += length;
            if (!bytes && d.name_id != CDISASM_X86_NAME_PUSH) continue;
            if (count == 8) return -1;
            sizes[count++] = (uint16_t)bytes;
            total += bytes ? bytes : 2;
        }
        if (pos != at || count < 2) continue;
        const size_t after = at + call->opcode_size;
        cdisasm_instruction cleanup;
        const uint32_t length = xdc_x86_decode_at(image, image->address + after, &cleanup);
        if (!length || cleanup.operand_count != 2 || cleanup.opcode[0].type != CDISASM_OPERAND_REGISTER || cleanup.opcode[0].reg != CDISASM_X86_REG_SP) return -1;
        for (size_t j = at; image->valid && j < after + length; j++)
            if (image->valid[j] != (relocated && xdc_x86_far(call) && j >= at + 3 && j < after ? 2 : 1)) return -1;
        const bool reset = cleanup.name_id == CDISASM_X86_NAME_MOV && cleanup.opcode[1].type == CDISASM_OPERAND_REGISTER && cleanup.opcode[1].reg == CDISASM_X86_REG_BP;
        unsigned trailing = 0;
        if (!reset) {
            if (cleanup.name_id != CDISASM_X86_NAME_ADD || cleanup.opcode[1].type != CDISASM_OPERAND_IMMEDIATE ||
                cleanup.opcode[1].imm < total || cleanup.opcode[1].imm > INT16_MAX || (cleanup.opcode[1].imm & 1)) return -1;
            trailing = (unsigned)(cleanup.opcode[1].imm - total) / 2;
        }
        if (!real_structure_words(image, start, after + length, reset, &trailing) || count + trailing > 8 || total + 2 * trailing > INT16_MAX) return -1;
        args->count = count + trailing;
        for (unsigned j = 0; j < count; j++) args->bytes[j] = sizes[count - j - 1];
        return 1;
    }
    return 0;
}

bool xdc_x86_arguments16_infer(const xdc_x86_image *image, uint64_t target, xdc_x86_arguments16 *args)
{
    if (image->mode != 16 || !image->code || target - image->address >= image->size) return false;
    const bool relocated = image->valid && memchr(image->valid, 2, image->size);
    xdc_x86_arguments16 agreed = {0};
    for (size_t i = 0; i + 3 <= image->size; i++) {
        cdisasm_instruction call;
        if (!real_call_to(image, i, target, relocated, &call)) continue;
        xdc_x86_arguments16 site = {0};
        const int group = real_structure_group(image, i, &call, relocated, &site);
        if (group < 0) return false;
        if (!group) {
            unsigned n, rest;
            if (!real_structure_call(image, i, &call, relocated, &n, &rest)) return false;
            site.count = 1 + rest;
            site.bytes[0] = (uint16_t)n;
        }
        if (agreed.count && (agreed.count != site.count || memcmp(agreed.bytes, site.bytes, sizeof(site.bytes)))) return false;
        agreed = site;
    }
    *args = agreed;
    return agreed.count != 0;
}
/* Copying both words immediately after a direct call distinguishes
 * a widening product from a word product. For an AL-only body, require
 * every direct caller we find to discard AH before reading AX. */
static bool real_result_used(const xdc_x86_image *image, uint64_t target, unsigned result_bits)
{
    bool cleared = false;
    for (size_t i = 0; i + 3 <= image->size; ++i) {
        cdisasm_instruction d;
        const uint32_t length = real_call_to(image, i, target, image->valid != NULL, &d);
        if (!length) continue;
        uint64_t next = image->address + i + length;
        if (result_bits == 8) {
            if (!xdc_x86_decode_at(image, next, &d) || d.operand_count != 2) return false;
            const cdisasm_opcode *a = d.opcode, *b = d.opcode + 1;
            if (a->type != CDISASM_OPERAND_REGISTER || a->reg != CDISASM_X86_REG_AH) return false;
            if (!(d.name_id == CDISASM_X86_NAME_XOR && b->type == CDISASM_OPERAND_REGISTER && b->reg == a->reg) &&
                !(d.name_id == CDISASM_X86_NAME_MOV && b->type == CDISASM_OPERAND_IMMEDIATE && !b->imm)) return false;
            cleared = true;
            continue;
        }
        unsigned copied = 0;
        for (unsigned j = 0; j < 4; ++j) {
            const uint32_t n = xdc_x86_decode_at(image, next, &d);
            if (!n) break;
            next += n;
            const cdisasm_opcode *p = d.opcode;
            if (d.name_id == CDISASM_X86_NAME_ADD && p[0].reg == CDISASM_X86_REG_SP && p[1].type == CDISASM_OPERAND_IMMEDIATE) continue;
            if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2) {
                unsigned bits;
                const int dest = p->type == CDISASM_OPERAND_REGISTER ? gpr_index(p->reg, &bits) : -1;
                if (dest == 0 || dest == 2) break;
                ++p;
            } else if (d.name_id != CDISASM_X86_NAME_PUSH) break;
            if (p->type == CDISASM_OPERAND_REGISTER) {
                if (p->reg == CDISASM_X86_REG_AX) copied |= 1;
                if (p->reg == CDISASM_X86_REG_DX) copied |= 2;
                if (copied == 3) return true;
            }
        }
    }
    return cleared;
}
/* A 64-bit routine: its operands, EDX:EAX, and what it leaves. */
static void wide_call(scan *s, scan_state *state, unsigned helper)
{
    const unsigned kind = helper & 0xff, lost = helper >> 8 & 0xff;
    const bool shift = kind == XDC_X86_HELPER32_SHL || kind == XDC_X86_HELPER32_LSHR || kind == XDC_X86_HELPER32_ASHR;
    const bool pair = (helper & XDC_X86_HELPER32_STACK_PAIR) != 0;
    if (!pair) read_gpr(s, state, 0, 32, false), read_gpr(s, state, 2, 32, false);
    if (shift) read_gpr(s, state, helper & XDC_X86_HELPER32_COUNT_BL ? 3 : 1, 8, false);
    else if (!(helper & XDC_X86_HELPER32_STACK)) read_gpr(s, state, 1, 32, false), read_gpr(s, state, 3, 32, false);
    for (int r = 0; r < 4; r++)
        if (r == 0 || r == 2 || (lost >> r & 1) || (helper & XDC_X86_HELPER32_REMAINDER)) write_gpr(s, state, r, 32);
    dies(state, lost), state->high_junk = false;
    leave(state, 0, LEFT_VALUE, 32), leave(state, 1, LEFT_VALUE, 32);
    if ((helper & XDC_X86_HELPER32_STACK) && state->depth != DEPTH_UNKNOWN) state->depth -= pair ? 16 : 8;
}
/* A statically linked Win64 setjmp has no import name. Require the complete
 * _JUMP_BUFFER layout and a zero return. A function spilling just a few
 * preserved registers is not a context save. */
bool xdc_x64_keeps_context(const xdc_x86_image *image, uint64_t at)
{
    if (image->mode != 64 || image->sysv) return false;
    enum { CALLER_SP = 16, RETURN_PC, ZERO };
    static const int saved[] = {2, 3, CALLER_SP, 5, 6, 7, 12, 13, 14, 15, RETURN_PC};
    unsigned fields = 0, vectors = 0;
    bool mxcsr = false, control = false;
    /* Register identities 0..15 plus the caller's SP, return PC and zero. */
    int value[16];
    for (int i = 0; i < 16; ++i) value[i] = i;
    for (unsigned step = 0; step < 48; ++step) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length || (d.opcode_flags & (CDISASM_PREFIX_LOCK | CDISASM_PREFIX_ADDRESS_SIZE | CDISASM_PREFIX_SEGMENT | CDISASM_PREFIX_EVEX))) return false;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_RET)
            return !d.operand_count && fields == 0x7ff && vectors == 0x3ff && mxcsr && control && value[0] == ZERO;
        if (d.name_id == CDISASM_X86_NAME_NOP || d.name_id == CDISASM_X86_NAME_ENDBR64) continue;
        const cdisasm_opcode *p = d.opcode;
        if (!d.operand_count) return false;
        if (p[0].type == CDISASM_OPERAND_REGISTER) {
            unsigned bits;
            const int r = gpr_index(p[0].reg, &bits);
            /* Only volatile scratch registers other than the two arguments. */
            if (r < 0 || !(0xf01u >> r & 1) || d.operand_count != 2) return false;
            if (d.name_id == CDISASM_X86_NAME_XOR && (bits == 32 || bits == 64) &&
                p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == p[1].reg) value[r] = ZERO;
            else if (bits == 64 && p[1].type == CDISASM_OPERAND_MEMORY && !p[1].index_reg && p[1].base_reg == CDISASM_X86_REG_RSP) {
                if (d.name_id == CDISASM_X86_NAME_LEA && p[1].imm == 8) value[r] = CALLER_SP;
                else if (d.name_id == CDISASM_X86_NAME_MOV && !p[1].imm && p[1].size == 8) value[r] = RETURN_PC;
                else return false;
            } else return false;
            continue;
        }
        if (p->type != CDISASM_OPERAND_MEMORY || p->index_reg || p->base_reg != CDISASM_X86_REG_RCX) return false;
        if (d.name_id == CDISASM_X86_NAME_STMXCSR && p->imm == 88 && p->size == 4) mxcsr = true;
        else if ((d.name_id == CDISASM_X86_NAME_FNSTCW || d.name_id == CDISASM_X86_NAME_FSTCW) && p->imm == 92 && p->size == 2) control = true;
        else if (d.operand_count != 2 || p[1].type != CDISASM_OPERAND_REGISTER) return false;
        else if (d.name_id == CDISASM_X86_NAME_MOV && p->size == 8 && p->imm <= 80 && !(p->imm & 7)) {
            unsigned bits;
            const int r = gpr_index(p[1].reg, &bits);
            if (r < 0 || bits != 64 || value[r] != saved[p->imm / 8]) return false;
            fields |= 1u << (p->imm / 8);
        } else if ((d.name_id == CDISASM_X86_NAME_MOVDQA || d.name_id == CDISASM_X86_NAME_MOVDQU ||
                    d.name_id == CDISASM_X86_NAME_MOVAPS || d.name_id == CDISASM_X86_NAME_MOVUPS) &&
                   p[1].reg >= CDISASM_X86_REG_XMM6 && p[1].reg <= CDISASM_X86_REG_XMM15 &&
                   p->size == 16 && p->imm == (p[1].reg - CDISASM_X86_REG_XMM0) * 16u)
            vectors |= 1u << (p[1].reg - CDISASM_X86_REG_XMM6);
        else return false;
    }
    return false;
}

/* setjmp: what it stores through its one argument is every register its caller
 * may not have saved, and where to come back to. It reads EBX, ESI and EDI to
 * keep them, so they are no arguments of it or of what calls it. */
bool xdc_x86_keeps_context(const xdc_x86_image *image, uint64_t at)
{
    int buffer = -1, back = -1;
    unsigned bits, kept = 0, changed = 0;
    int32_t frame = 0; /* EBP above the return address, once set; */
    int32_t depth = 0; /* ESP below it. */
    bool framed = false, returns = false;
    for (unsigned steps = 0; image->mode == 32 && steps < 48; steps++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        const cdisasm_opcode *o = d.opcode;
        if (!length || (d.opcode_groups & CDISASM_GROUP_JUMP) || d.name_id == CDISASM_X86_NAME_CALL) return false;
        if (d.name_id == CDISASM_X86_NAME_RET) return returns && buffer >= 0 && (kept & 0x48) == 0x48;
        at += length;
        const int to = d.operand_count && o[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(o[0].reg, &bits) : -1;
        if (d.name_id == CDISASM_X86_NAME_PUSH || d.name_id == CDISASM_X86_NAME_PUSHFD) {
            depth += 4;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2) {
            const int from = o[1].type == CDISASM_OPERAND_REGISTER ? gpr_index(o[1].reg, &bits) : -1;
            const bool memory = o[1].type == CDISASM_OPERAND_MEMORY && !o[1].index_reg && !o[1].segment_reg;
            const int base = memory ? gpr_index(o[1].base_reg, &bits) : -1;
            if (to == 5 && from == 4) framed = true, frame = depth;
            /* Above the incoming ESP: 0 the return address, 4 the buffer. */
            const int64_t above = base == 4 ? (int64_t)(int32_t)o[1].imm - depth : base == 5 && framed ? (int64_t)(int32_t)o[1].imm - frame : -1;
            if (o[0].type == CDISASM_OPERAND_MEMORY && !o[0].index_reg && buffer >= 0 && gpr_index(o[0].base_reg, &bits) == buffer && from >= 0) {
                if (!(changed >> from & 1)) kept |= 1u << from;
                if (from == back) returns = true;
            }
            if (to >= 0) {
                changed |= 1u << to;
                if (back == to) back = -1;
                if (buffer == to) return false;
                if (above == 0) back = to;
                if (above == 4) buffer = to;
            }
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_POP) depth -= 4;
        if (to >= 0) changed |= 1u << to, back = back == to ? -1 : back;
        if (to == 4) return false;
    }
    return false;
}
bool xdc_x86_reports_failure(const xdc_x86_image *image, uint64_t at)
{
    /* EAX, ECX, EDX, EBX, ESI and EDI into six variables, then SS. */
    static const uint8_t stores[6][2] = {{0xa3, 0}, {0x89, 0x0d}, {0x89, 0x15}, {0x89, 0x1d}, {0x89, 0x35}, {0x89, 0x3d}};
    const uint8_t *code;
    size_t left, i = 0;
    if (image->mode != 32 || at < image->address || at - image->address >= image->size) return false;
    code = image->code + (size_t)(at - image->address), left = image->size - (size_t)(at - image->address);
    if (left < 64) return false;
    for (size_t k = 0; image->valid && k < 64; ++k)
        if (!image->valid[(size_t)(at - image->address) + k]) return false;
    if (code[i] == 0x8b && code[i + 1] == 0xff) i += 2;
    if (code[i] != 0x55 || code[i + 1] != 0x8b || code[i + 2] != 0xec) return false;
    i += 3;
    if (code[i] == 0x81 && code[i + 1] == 0xec) i += 6;
    /* Linked statically it first asks whether INT 29h will do:
     * push 17h; call IsProcessorFeaturePresent; test eax, eax; je; [mov or
     * pop ecx;] int 29h. EBX, ESI and EDI are still the caller's. */
    for (unsigned steps = 0; steps < 10 && code[i] != stores[0][0]; ++steps) {
        cdisasm_instruction d;
        unsigned bits;
        const uint32_t length = xdc_x86_decode_at(image, at + i, &d);
        const int first = length && d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[0].reg, &bits) : -1;
        const bool known = length && ((d.name_id == CDISASM_X86_NAME_PUSH && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE) || d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_NOP ||
                                      (d.name_id == CDISASM_X86_NAME_TEST && first == 0) || d.name_id == CDISASM_X86_NAME_JE || (code[i] == 0xcd && code[i + 1] == 0x29) ||
                                      ((d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_POP) && first == 1));
        if (!known || i + length > 56) return false;
        i += length;
    }
    if (left < i + 40) return false;
    for (size_t k = 0; image->valid && k < i + 40; ++k)
        if (!image->valid[(size_t)(at - image->address) + k]) return false;
    for (unsigned k = 0; k < 6; ++k) {
        if (code[i] != stores[k][0] || (k && code[i + 1] != stores[k][1])) return false;
        i += k ? 6 : 5;
    }
    return code[i] == 0x66 && code[i + 1] == 0x8c && code[i + 2] == 0x15;
}
static bool nested(scan *s, scan_state *state, uint64_t target, bool tail, bool near_call, bool *ends)
{
    const unsigned slot = s->image->mode / 8;
    state->leaving = 0;
    const unsigned helper = s->image->mode == 16 ? xdc_x86_runtime_helper(s->image, target) : 0;
    const uint32_t room = state->size;
    if (s->image->mode == 16) state->size = 0;
    if (helper && !tail && ((helper & 0xff) == XDC_X86_HELPER16_COPY || (helper & 0xff) == XDC_X86_HELPER16_PUSH)) {
        /* Borland's structure copies: the size in CX, which is 0 after, and
         * no result. SCOPY@ removes the two far pointers it was given;
         * SPUSH@ takes its source in DX:AX and leaves the copy on the stack,
         * as many bytes as the MOV CX, N in front of the call says. */
        const bool push = (helper & 0xff) == XDC_X86_HELPER16_PUSH;
        read_gpr(s, state, 1, 16, false);
        if (push) read_gpr(s, state, 0, 16, false), read_gpr(s, state, 2, 16, false);
        for (int r = 0; r < 8; r++)
            if (r == 1 || (helper >> 8 >> r & 1)) write_gpr(s, state, r, 16);
        if (helper >> 8 & 1) leave(state, 0, LEFT_JUNK, 16);
        if (helper >> 8 & 4) leave(state, 1, LEFT_JUNK, 16);
        if (state->depth != DEPTH_UNKNOWN) state->depth = !push ? state->depth - 8 : room && !(room & 1) ? state->depth + (int32_t)room : DEPTH_UNKNOWN;
        return true;
    }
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
            if (r == 0 || r == 2 || (lost >> r & 1) || (kind >= XDC_X86_HELPER16_SDIV_REG && kind <= XDC_X86_HELPER16_UREM_REG && (r == 1 || r == 3))) write_gpr(s, state, r, 16);
        leave(state, 0, LEFT_VALUE, 16), leave(state, 1, LEFT_VALUE, 16);
        if (stack && state->depth != DEPTH_UNKNOWN) state->depth -= 8;
        return true;
    }
    if (s->image->mode == 32 && !tail && xdc_x86_is_stack_check(s->image, target)) {
        if (state->depth != DEPTH_UNKNOWN) state->depth -= 4;
        return true;
    }
    const unsigned watcom = s->image->mode == 32 && !tail ? xdc_x86_watcom_helper(s->image, target) : 0;
    if (watcom) {
        const bool divide = watcom == XDC_X86_HELPER_WATCOM_UDIV || watcom == XDC_X86_HELPER_WATCOM_SDIV, shift = watcom >= XDC_X86_HELPER_WATCOM_SHL;
        read_gpr(s, state, 0, 32, false), read_gpr(s, state, 2, 32, false), read_gpr(s, state, 3, shift ? 8 : 32, false);
        if (!shift) read_gpr(s, state, 1, 32, false);
        write_gpr(s, state, 0, 32), write_gpr(s, state, 1, 32), write_gpr(s, state, 2, 32);
        if (divide || shift) write_gpr(s, state, 3, 32);
        leave(state, 0, LEFT_VALUE, 32), leave(state, 1, LEFT_VALUE, 32);
        return true;
    }
    /* __SEH_prolog4, __EH_prolog3 and their kin, called in front of anything
     * else: they save EBX, ESI and EDI, make room and leave EBP where PUSH EBP
     * right after the return address would have. Their epilogue undoes it. */
    if (s->image->mode == 32 && !tail && s->straight && state->frame == DEPTH_UNKNOWN && state->depth != DEPTH_UNKNOWN && state->depth >= 0 && state->depth <= 8 &&
        xdc_x86_handler_helper(s->image, target)) {
        write_gpr(s, state, 0, 32), leave(state, 0, LEFT_JUNK, 32);
        state->saved |= UINT32_C(0xe8);
        write_gpr(s, state, 5, 32);
        state->frame = 4, state->depth = DEPTH_UNKNOWN, state->helped = true;
        return true;
    }
    if (s->image->mode == 32 && !tail && state->helped && state->frame == 4 && state->depth == DEPTH_UNKNOWN && xdc_x86_handler_helper(s->image, target)) {
        write_gpr(s, state, 1, 32);
        state->frame = DEPTH_UNKNOWN, state->depth = 0, state->helped = false;
        return true;
    }
    bool recursive = false;
    for (unsigned i = 0; i <= s->depth; i++) recursive |= s->active[i] == target;
    record_target(s, target);
    xdc_x86_callee_contract inner = {0};
    bool scanned = false;
    if (!recursive && s->depth + s->budget->skip + 1 < CALLEE_DEPTH_LIMIT) {
        xdc_x86_image body = *s->image;
        bool known = true;
        if (body.mode == 16 && !near_call && !tail && target >= body.address && target - body.address < body.size) known = real_far_segment(&body, target, &body.segment);
        if (!known) inner.returns = true; /* Its segment is not known: nothing of it is. */
        else if (!scan_body(&body, target, &inner, 0, NULL, s->active, s->depth + 1, s->budget)) return false;
        else record_child(s, target, body.segment), scanned = target >= body.address && target - body.address < body.size;
        if (scanned && body.mode == 64 && inner.gpr_bits[3] && xdc_x64_keeps_context(&body, target)) {
            memset(inner.gpr_bits, 0, sizeof(inner.gpr_bits));
            memset(inner.xmm_bits, 0, sizeof(inner.xmm_bits));
            inner.gpr_bits[1] = 64;
        }
        if (scanned && (inner.gpr_bits[3] || inner.gpr_bits[6]) && (xdc_x86_keeps_context(&body, target) || xdc_x86_reports_failure(&body, target))) memset(inner.gpr_bits, 0, sizeof(inner.gpr_bits));
    } else inner.returns = recursive; /* A recursive call's own inputs are found on the outer walk. */
    /* A 16-bit import has no body. Its declared result tells us which
     * registers can carry a value back through this wrapper, and the
     * callee's pop restores the stack before any following calls. */
    if (!recursive && s->image->mode == 16 && !near_call && !tail) {
        for (size_t i = 0; i < s->image->callee_count; ++i) {
            const xxdecompiler_source_callee *c = s->image->callees + i;
            if (c->address != target || !c->imported || c->infer_prototype || c->return_type.type_ref || c->return_type.is_pointer) continue;
            const xxdecompiler_type_kind k = c->return_type.kind;
            if (k == XXDECOMPILER_TYPE_VOID) inner.no_result = true;
            else if (k == XXDECOMPILER_TYPE_U4 || k == XXDECOMPILER_TYPE_I4) inner.result_bits = 32;
            else if (k == XXDECOMPILER_TYPE_U2 || k == XXDECOMPILER_TYPE_I2) inner.result_bits = 16;
            else continue;
            inner.stack_pop = c->stack_pop;
            inner.stack_pop_known = true;
            break;
        }
    }
    /* Windows on x64: a function of the system's with "..." is passed a real in
     * both registers of its place, and its stand-in reads all of them. */
    const bool variable = s->image->mode == 64 && !s->image->sysv && inner.passes_variable;
    for (int i = 0; variable && i < 4; i++) {
        static const unsigned char places[4] = {1, 2, 8, 9};
        if (inner.gpr_bits[places[i]]) inner.xmm_bits[i] = 0;
    }
    if (s->out) {
        for (int i = 0; i < 16; i++) {
            s->weak = !(inner.fresh_gpr >> i & 1);
            s->soft = variable || !(inner.firm_gpr >> i & 1) || (s->image->mode == 64 && inner.frame_address && inner.home_only[i]);
            if (inner.gpr_bits[i]) read_gpr(s, state, i, inner.gpr_bits[i], inner.home_only[i]);
            s->weak = s->soft = false;
            if (inner.xmm_bits[i]) read_xmm(s, state, i, inner.xmm_bits[i]);
        }
        if (!recursive && inner.effects_known) s->partial = s->partial || !inner.complete;
        else if (!recursive) s->out->complete = false;
        if (!recursive && !scanned && s->budget->calls && target >= s->image->address && target - s->image->address < s->image->size) record_call(s, state, target);
        else if (!recursive) open_registers(s, state, scanned ? inner.open_gpr : UINT32_MAX);
        if (tail && !recursive && (!scanned || inner.stack_open || state->depth != 0)) s->out->stack_open = true;
        if (inner.cut || (recursive && target != s->active[s->depth])) s->out->cut = true;
        s->out->gpr_changed |= (inner.cut || (recursive && target != s->active[s->depth]) ? UINT32_MAX : inner.gpr_changed) & ~state->saved;
        s->out->gpr_written |= inner.gpr_written & ~state->kept;
        s->out->calls_away |= inner.calls_away;
        s->out->xmm_written |= inner.xmm_written;
        if (tail) {
            if (inner.passes_variable || inner.frame_address) s->out->passes_variable = true;
            /* Too deep to be read, it may well return, and this body with it. */
            if (!recursive && (!scanned || (!inner.returns && (inner.unread || inner.path_lost || inner.cut)))) s->out->unread = true;
            if (state->depth != 0) s->out->complete = false;
            if (inner.stack_slots > s->out->stack_slots) s->out->stack_slots = inner.stack_slots;
            s->out->stack_spanned |= inner.stack_spanned;
            s->out->indexed_arguments |= inner.indexed_arguments;
            s->out->indirect_frame16 |= inner.indirect_frame16;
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
    /* Every path of a body read whole ends the program or goes on for ever:
     * the code behind the call belongs to something else. */
    if (scanned && !inner.returns && !inner.path_lost && !inner.unread && !inner.cut && s->out && s->image->mode != 16) {
        *ends = true;
        return true;
    }
    if (recursive) leave(state, 0, LEFT_VALUE, 32), leave(state, 1, LEFT_JUNK, 32), state->zeroed = target == s->active[s->depth]; /* What the other returns do, this one does. */
    else {
        /* A compiler that knows the body leaves RAX alone computes the result before the call. */
        const bool mine = !tail && s->image->mode != 16 && (state->fresh & 1) && scanned && inner.complete && !inner.cut && !inner.result_bits && !(inner.gpr_written & 1);
        const bool kept_call = !tail && s->image->mode == 64 && state->left[0] == LEFT_VALUE && !(state->fresh & 1) && scanned && inner.complete && !inner.cut && !inner.result_bits && inner.float_bits && !(inner.gpr_written & 1);
        /* Real-mode wrappers can pass AX on through calls nested beyond the
         * scan limit. Keep the candidate until AX is overwritten, unless the
         * callee is known to return no integer value. */
        if (s->image->mode == 16 && xdc_x86_ax_unknown(&inner)) inner.result_bits = 16;
        if (!mine) leave(state, 0, inner.result_bits ? LEFT_VALUE : LEFT_JUNK, inner.result_bits), state->zeroed = scanned && inner.upper_zero;
        leave(state, 1, s->image->mode != 64 && inner.result_bits == 2 * s->image->mode ? LEFT_VALUE : LEFT_JUNK, 32);
        leave(state, 2, inner.float_bits ? LEFT_VALUE : LEFT_JUNK, inner.float_bits);
        state->second = s->image->mode != 16 && scanned && inner.second_left;
        if (kept_call) state->two = true;
        if (!mine && s->image->mode != 16) {
            if (!scanned && s->depth + s->budget->skip + 1 >= CALLEE_DEPTH_LIMIT) state->unsure = target;
            else if (inner.result_unsure) state->unsure = inner.unsure_call;
        }
        /* A body that only jumps on through a pointer: what it returned, if
         * anything, is still there, as after a call through one. */
        if (!mine && !tail && s->image->mode != 16 && scanned && !inner.returns && inner.path_lost && !inner.result_bits && !inner.float_bits && !inner.x87_result)
            leave(state, 0, LEFT_VALUE, s->image->mode), state->zeroed = false, state->open_pair = s->image->mode == 32;
        if (s->image->mode == 32 && inner.result_bits == 64) state->width[0] = 8, state->known_pair = true;
        if (s->image->mode == 32 && !mine && scanned && inner.complete && !inner.cut && inner.result_bits == 32 && !inner.second_left && !inner.half_result) state->one_word = true;
        if (s->image->mode == 16 && inner.result_bits == 32) state->width[0] = 4;
    }
    if (tail) {
        if (recursive || inner.returns) returned(s, state);
        return true;
    }
    static const unsigned char sysv[] = {0, 1, 2, 6, 7, 8, 9, 10, 11};
    unsigned full = slot * 2;
    /* A body read whole, and all it calls, holds no write of these: Microsoft's
     * whole-program compiler goes on using its own arguments after the call. */
    const bool keeping = s->image->saves && s->image->mode == 32 && scanned && inner.returns;
    const uint32_t kept = keeping ? ~inner.gpr_changed : s->image->mode != 16 && !recursive && (inner.complete || inner.effects_known) && !inner.cut ? ~inner.gpr_written : 0;
    const uint32_t kept_xmm = s->image->mode != 16 && !recursive && (inner.complete || inner.effects_known) && !inner.cut ? ~inner.xmm_written : 0;
    for (unsigned i = 0; i < sizeof(sysv); i++)
        if (sysv[i] != 6 && sysv[i] != 7 && !(kept >> sysv[i] & 1)) state->gpr[sysv[i]] = (unsigned char)full;
    for (unsigned i = 0; i < 6; i++)
        if (!(kept_xmm >> i & 1)) state->xmm[i] = 32, state->copy[i] = 0;
    if (s->image->mode == 16 || (keeping && (inner.gpr_changed >> 3 & 1))) state->gpr[3] = (unsigned char)full;
    /* What the callee provably leaves alone is still this body's value. */
    if (watcom) dies(state, inner.gpr_changed & (inner.result_bits == 64 ? 0xb : 0xf));
    else
        dies(state, (s->image->mode == 16 ? UINT32_C(0xf) : UINT32_C(0xf07)) & (inner.complete || inner.effects_known ? inner.gpr_written : UINT32_MAX));
    state->dead_xmm |= UINT32_C(0x3f) & (inner.complete || inner.effects_known ? inner.xmm_written : UINT32_MAX);
    if (!(inner.complete || inner.effects_known) || (inner.gpr_written >> 2 & 1))
        state->high_junk = s->image->mode == 32 && !recursive && scanned && inner.returns && inner.result_bits <= 32 && !inner.result_unsure && !inner.path_lost && !inner.unread && !inner.tail_unknown && !inner.cut;
    if (state->depth != DEPTH_UNKNOWN) {
        if (recursive) state->depth = s->image->mode == 64 ? state->depth : DEPTH_UNKNOWN;
        else if (s->image->mode != 64 && !inner.stack_pop_known) state->depth = DEPTH_UNKNOWN;
        else state->depth -= (int32_t)inner.stack_pop + (near_call && inner.far_return ? 2 : 0); /* PUSH CS came first. */
    }
    /* Walking the argument area prevents a complete argument list,
     * but every reachable return can still agree on one value in ST0. */
    const bool variadic_float = inner.frame_address && inner.returns && inner.x87_result == 1 && !inner.path_lost && !inner.cut;
    if (!recursive && !inner.complete && !variadic_float && s->image->mode == 32 && state->x87 != DEPTH_UNKNOWN) {
        for (size_t i = 0; i < s->image->callee_count; i++) {
            const xxdecompiler_source_callee *c = s->image->callees + i;
            if (c->address != target || c->infer_prototype || c->return_type.type_ref) continue;
            if (!c->imported) {
                /* An incomplete scan of a throwing callee need not lose the
                 * x87 depth when its caller already proved an EAX result. */
                if (s->image->handler_results && !s->depth && !tail && !c->does_not_return &&
                    (c->return_type.kind == XXDECOMPILER_TYPE_I4 || c->return_type.kind == XXDECOMPILER_TYPE_U4) &&
                    !inner.x87_result && !inner.x87_input && !inner.x87_unknown) {
                    /* Keep the resolved low word for a subsequent CDQ.
                     * The other returns must still prove EDX:EAX. */
                    if (!inner.result_bits && !inner.no_result && !inner.float_bits)
                        leave(state, 0, LEFT_VALUE, 32);
                    return true;
                }
                continue;
            }
            const bool real = c->return_type.kind == XXDECOMPILER_TYPE_F4 || c->return_type.kind == XXDECOMPILER_TYPE_F8;
            state->x87 += real && !c->xmm_result && !c->return_type.is_pointer;
            return true;
        }
    }
    if (state->x87 != DEPTH_UNKNOWN) state->x87 = recursive || (!inner.complete && !variadic_float) || inner.x87_unknown ? DEPTH_UNKNOWN : state->x87 + (int32_t)inner.x87_result;
    return true;
}
/* The instruction treats its memory operand as a scalar IEEE value. */
static bool floating_access(const cdisasm_instruction *d)
{
    if (string_form(d)) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_CMPSS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_ROUNDSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_COMISS:
        case CDISASM_X86_NAME_UCOMISS:
        case CDISASM_X86_NAME_CVTSS2SD:
        case CDISASM_X86_NAME_CVTTSS2SI:
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_CMPSD:
        case CDISASM_X86_NAME_ADDSD:
        case CDISASM_X86_NAME_SUBSD:
        case CDISASM_X86_NAME_MULSD:
        case CDISASM_X86_NAME_DIVSD:
        case CDISASM_X86_NAME_ROUNDSD:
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
bool xdc_x86_real_floating_access(const cdisasm_instruction *d)
{
    return d->name_id == CDISASM_X86_NAME_FCOM || d->name_id == CDISASM_X86_NAME_FCOMP || floating_access(d);
}
static bool word_there(const xdc_x86_image *image, uint64_t address, uint32_t *value)
{
    const uint64_t at = address - image->address;
    if (address < image->address || at >= image->size || image->size - (size_t)at < 4) return false;
    for (unsigned i = 0; image->valid && i < 4; i++)
        if (!image->valid[(size_t)at + i]) return false;
    const uint8_t *p = image->code + (size_t)at;
    *value = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    return true;
}
/* Visual C++'s _CxxThrowException in 32-bit code: it copies a record that
 * begins with the code of its exceptions, or states that code itself. */
static bool raises(const xdc_x86_image *image, uint64_t address)
{
    const uint32_t CODE = UINT32_C(0xE06D7363);
    uint32_t v, there, flags;
    for (uint64_t at = address; at < address + 0x60 && word_there(image, at, &v); at++)
        if ((v == CODE && at > address && image->code[(size_t)(at - 1 - image->address)] == 0x68) || (!(v & 3) && word_there(image, v, &there) && there == CODE && word_there(image, v + 4, &flags) && flags == 1)) return true;
    return false;
}
/* C++ puts an object it throws where a parameter was. Of the first parameter no
 * variable arguments start (one before them has a name), so its address, on a
 * way that goes straight to a throw, says nothing of them. */
static bool only_thrown(const xdc_x86_image *image, const cdisasm_instruction *from)
{
    cdisasm_instruction d;
    uint64_t at = from->address + from->opcode_size;
    for (unsigned n = 0; n < 24; n++, at += d.opcode_size) {
        if (!xdc_x86_decode_at(image, at, &d) || !d.opcode_size || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || (d.opcode_groups & CDISASM_GROUP_JUMP)) return false;
        if (d.name_id == CDISASM_X86_NAME_CALL && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && raises(image, d.opcode[0].imm & UINT32_MAX)) return true;
    }
    return false;
}
static void incoming_slot(scan *s, const scan_state *state, const cdisasm_instruction *d, const cdisasm_opcode *o, unsigned *home_slot)
{
    unsigned bits;
    if (!s->out || !o->base_reg) return;
    int base = gpr_index(o->base_reg, &bits);
    /* The displacement alone cannot bound an indexed read or an access
     * through a copy of BP. A wide load may even straddle the return slot. */
    if (s->image->mode == 16 && (base != 5 || o->index_reg || o->size > 2 || (o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY))) s->out->indirect_frame16 = true;
    int32_t depth = base == 4 ? state->depth : base == 5 ? state->frame : base == 3 && s->image->mode == 16 && !o->index_reg ? state->base : state->held && base == state->held - 1 ? state->held_at : DEPTH_UNKNOWN;
    if (s->image->plain_cookie && o->index_reg && s->image->mode == 64 && s->image->sysv) {
        /* C++ passes a class by value there, and its elements are read with an
         * index, the frame's register in either place. No C text says so. */
        const int index = gpr_index(o->index_reg, &bits);
        const int32_t area = depth != DEPTH_UNKNOWN ? depth : o->scale > 1 ? DEPTH_UNKNOWN : index == 5 ? state->frame : state->held && index == state->held - 1 ? state->held_at : DEPTH_UNKNOWN;
        const int64_t from = (int64_t)o->imm - area;
        if (area != DEPTH_UNKNOWN && from >= 8 && from < 17 * 8) s->out->frame_address = true;
    }
    if (depth == DEPTH_UNKNOWN) {
        if (base == 4 || (base == 5 && state->gpr[5])) {
            if ((o->access & CDISASM_OPERAND_ACCESS_WRITE) && !(o->access & CDISASM_OPERAND_ACCESS_READ) && !(o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY)) s->out->stack_stored = true;
            else s->out->stack_open = true;
        }
        return;
    }
    int64_t at = (int64_t)(s->image->mode == 64 ? (int64_t)o->imm : s->image->mode == 16 ? (int64_t)(int16_t)o->imm : (int64_t)(int32_t)o->imm) - depth;
    const int64_t slot = s->image->mode / 8, first = s->image->sysv ? 8 : s->image->mode == 64 ? 40 : s->image->mode == 16 ? (s->far_body ? 4 : 2) : 4; /* Past the return address, and on x64 the home area. */
    if (s->image->mode == 16 && o->segment_reg && o->segment_reg != CDISASM_X86_REG_SS && o->segment_reg != CDISASM_X86_REG_DS) return;
    if (s->image->mode == 64 && !s->image->sysv && at >= slot && at < first) {
        const unsigned pos = (unsigned)(at / slot - 1), mask = 1u << pos;
        if (!o->index_reg && !(at % slot) && d->name_id == CDISASM_X86_NAME_MOVQ && o == d->opcode && d->operand_count == 2 &&
            d->opcode[1].type == CDISASM_OPERAND_REGISTER && d->opcode[1].reg == CDISASM_X86_REG_XMM0 + pos && !state->xmm[pos]) {
            s->xmm_home |= mask;
            *home_slot = mask;
        } else if (!o->index_reg && !(at % slot) && o->size == 4 && (o->access & CDISASM_OPERAND_ACCESS_READ) &&
                   ((d->name_id == CDISASM_X86_NAME_MOVD && d->operand_count == 2 &&
                     d->opcode[0].reg >= CDISASM_X86_REG_XMM0 && d->opcode[0].reg <= CDISASM_X86_REG_XMM15) ||
                    d->name_id == CDISASM_X86_NAME_MOVSS || d->name_id == CDISASM_X86_NAME_MULSS || d->name_id == CDISASM_X86_NAME_ADDSS ||
                    d->name_id == CDISASM_X86_NAME_SUBSS || d->name_id == CDISASM_X86_NAME_DIVSS || d->name_id == CDISASM_X86_NAME_CVTSS2SD)) {
            s->home_single |= mask;
            *home_slot = mask;
        } else s->home_other |= mask;
    }
    if ((o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) && s->image->mode == 64 && !s->image->sysv && at >= slot && at < first) {
        /* One of the four words the callee may use as it likes: scan_body_from. */
        s->home_address |= (unsigned char)(1u << (at / slot - 1));
        return;
    }
    if ((o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) && s->image->mode == 32 && !s->image->sysv && at == first && only_thrown(s->image, d)) return;
    if ((o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) && at >= slot && at < first + 16 * slot) {
        s->out->frame_address = s->partial = true;
        if (!s->out->variable_slot || (at - first) / slot + 1 < s->out->variable_slot) s->out->variable_slot = at < first ? 1 : (unsigned)((at - first) / slot + 1);
        return;
    }
    /* SysV can pass an entire structure on the stack, with the
     * independent integer arguments still starting in RDI. An index
     * into that area can reach past every directly addressed word. */
    if (s->image->mode == 64 && s->image->sysv && at >= first && o->index_reg &&
        (o->access & (CDISASM_OPERAND_ACCESS_READ | CDISASM_OPERAND_ACCESS_WRITE))) s->out->indexed_arguments = true;
    /* So does indexing it, as GCC does to walk the arguments. */
    if (s->image->mode == 32 && o->index_reg && (base == 4 || o->scale > 1) && at >= slot && at < first + 16 * slot) s->out->frame_address = true;
    unsigned size = o->size ? o->size : 1u;
    /* Watcom reads a narrow argument with the bytes before it (MOV EAX,
     * [ESP + 1]; SAR EAX, 24): what lies past the return address is one. */
    if (s->image->mode == 32 && at < first && at > first - 4 && at + size > first) size -= (unsigned)(first - at), at = first;
    if (at < first || at >= first + 64 * slot) return;
    /* Keep scalar-double evidence beyond word 15 without indexing the
     * per-word detail arrays. A double takes two caller stack positions. */
    if (s->image->mode == 32 && at >= first + 16 * slot && at < first + 32 * slot && (o->access & CDISASM_OPERAND_ACCESS_READ)) {
        const unsigned index = (unsigned)((at - first) / slot);
        if (size == 8 && !(at % slot)) s->out->wide_slots |= 1u << index;
        *(floating_access(d) ? &s->out->float_slots : &s->out->integer_slots) |= 1u << index;
    }
    if ((at - first) / slot < 16) {
        unsigned index = (unsigned)((at - first) / slot), width = (unsigned)((at - first) % slot + size) * 8;
        if (size == 10 && slot == 8 && s->image->sysv && !((at - first) & 15) && d->name_id == CDISASM_X86_NAME_FLD) s->out->x87_slots |= 1u << index;
        const bool fp = slot == 2 ? !(at % slot) && (size == 4 || size == 8) && xdc_x86_real_floating_access(d) : floating_access(d);
        if (slot == 2 && fp && (s->out->float_slots >> index & 1) && (s->out->wide_slots >> index & 1) != (size == 8))
            s->out->integer_slots |= 1u << index; /* Conflicting widths cannot describe a single floating argument. */
        if (size == 8 && (slot == 4 || (slot == 2 && fp))) s->out->wide_slots |= 1u << index;
        if (size == 8 && slot == 4 && d->name_id == CDISASM_X86_NAME_FILD) s->out->integer_pairs |= 1u << index;
        if (o->access & CDISASM_OPERAND_ACCESS_WRITE) {
            /* A real-mode double can overwrite four words. */
            for (unsigned i = index; i < 16 && (slot == 2 || i < index + 2) && first + i * slot < at + (int64_t)size; i++) s->out->stack_written |= 1u << i;
        }
        if (o->access & CDISASM_OPERAND_ACCESS_READ) *(fp ? &s->out->float_slots : &s->out->integer_slots) |= 1u << index;
        if (width > s->image->mode) width = s->image->mode;
        if (width > s->out->stack_bits[index]) s->out->stack_bits[index] = width;
        for (unsigned i = index + 1; i < 16 && first + i * slot < at + (int64_t)size; i++) s->out->stack_spanned |= 1u << i;
    }
    unsigned last = (unsigned)((at - first + size - 1) / slot) + 1;
    if (last > s->out->stack_slots) s->out->stack_slots = last;
}
/* The address of ECX's word as it was pushed: a parameter somebody reads
 * through a pointer. (Room for a variable looks the same; a parameter too
 * many is harmless, one too few is not.) */
static void pushed_parameter(scan *s, const scan_state *state)
{
    unsigned kept = 0;
    if (!s->out || state->branched) return;
    s->out->gpr_bits[1] = 32;
    s->other_use[1] = true;
    for (unsigned r = 0; r < s->out->room_count; r++)
        if (s->out->room[r] != s->ecx_push) s->out->room[kept++] = s->out->room[r];
        else {
            s->out->room_eax = (s->out->room_eax & ((1u << r) - 1)) | (s->out->room_eax >> (r + 1) << r);
            s->out->room_output = (s->out->room_output & ((1u << r) - 1)) | (s->out->room_output >> (r + 1) << r);
        }
    s->out->room_count = kept;
}
/* ECX pushed as it came: where its word is read before anything wrote it, it
 * is an argument. Anything that might write the word otherwise ends that. */
static void pushed_ecx(scan *s, scan_state *state, const cdisasm_instruction *d)
{
    if (!state->ecx_slot) return;
    if (state->depth == DEPTH_UNKNOWN || state->depth < state->ecx_slot) state->ecx_slot = 0;
    for (unsigned i = 0; i < d->operand_count && state->ecx_slot; i++) {
        const cdisasm_opcode *o = d->opcode + i;
        unsigned bits;
        /* ESP or EBP in another register is an address of the frame. */
        if (o->type == CDISASM_OPERAND_REGISTER && i && d->name_id == CDISASM_X86_NAME_MOV && o->reg == CDISASM_X86_REG_ESP && state->depth == state->ecx_slot &&
            d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg != CDISASM_X86_REG_EBP)
            pushed_parameter(s, state);
        if (o->type == CDISASM_OPERAND_REGISTER && i && d->name_id == CDISASM_X86_NAME_MOV && (o->reg == CDISASM_X86_REG_ESP || o->reg == CDISASM_X86_REG_EBP) &&
            !(d->opcode[0].type == CDISASM_OPERAND_REGISTER && (d->opcode[0].reg == CDISASM_X86_REG_EBP || d->opcode[0].reg == CDISASM_X86_REG_ESP)))
            state->ecx_slot = 0;
        if (o->type != CDISASM_OPERAND_MEMORY) continue;
        const int base = o->base_reg ? gpr_index(o->base_reg, &bits) : -1, index = o->index_reg ? gpr_index(o->index_reg, &bits) : -1;
        if (base != 4 && base != 5 && index != 5) continue;
        const int32_t depth = base == 4 ? state->depth : state->frame;
        const int64_t at = (int64_t)(int32_t)o->imm - depth, slot = -(int64_t)state->ecx_slot, size = o->size ? o->size : 1;
        if (depth == DEPTH_UNKNOWN || index >= 0 || (o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY)) {
            if (depth != DEPTH_UNKNOWN && index < 0 && at == slot) pushed_parameter(s, state);
            state->ecx_slot = 0;
        }
        else if (at < slot + 4 && at + size > slot) {
            if ((o->access & CDISASM_OPERAND_ACCESS_READ) && at == slot && size <= 4 && s->out) {
                if (s->out->gpr_bits[1] < (unsigned)size * 8) s->out->gpr_bits[1] = (unsigned)size * 8;
                s->other_use[1] = true;
            }
            if (o->access & CDISASM_OPERAND_ACCESS_WRITE) state->ecx_slot = 0;
        }
    }
}
enum { X87_UNKNOWN = 99 };
bool xdc_x86_x87_store_extends(const cdisasm_instruction *d, unsigned depth)
{
    return depth && depth < 8 && (d->name_id == CDISASM_X86_NAME_FST || d->name_id == CDISASM_X86_NAME_FSTP) && d->operand_count == 1 &&
           d->opcode[0].type == CDISASM_OPERAND_REGISTER && d->opcode[0].reg == CDISASM_X86_REG_ST0 + depth;
}
static int x87_effect(const cdisasm_instruction *d, unsigned depth)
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
        case CDISASM_X86_NAME_FSINCOS: return 1;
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
        case CDISASM_X86_NAME_FST: return xdc_x86_x87_store_extends(d, depth);
        case CDISASM_X86_NAME_FSTP: return xdc_x86_x87_store_extends(d, depth) - 1;
        case CDISASM_X86_NAME_FISTP:
        case CDISASM_X86_NAME_FISTTP:
        case CDISASM_X86_NAME_FADDP:
        case CDISASM_X86_NAME_FSUBP:
        case CDISASM_X86_NAME_FSUBRP:
        case CDISASM_X86_NAME_FMULP:
        case CDISASM_X86_NAME_FDIVP:
        case CDISASM_X86_NAME_FDIVRP:
        case CDISASM_X86_NAME_FCOMP:
        case CDISASM_X86_NAME_FICOMP:
        case CDISASM_X86_NAME_FUCOMP:
        case CDISASM_X86_NAME_FCOMIP:
        case CDISASM_X86_NAME_FUCOMIP: return -1;
        case CDISASM_X86_NAME_FCOMPP:
        case CDISASM_X86_NAME_FUCOMPP: return -2;
        default: return 0;
    }
}
/* A callee that consumes a value below its pushes cannot be described
 * as an ordinary C call with only register and memory arguments. */
static bool x87_input(const cdisasm_instruction *d, unsigned depth, int effect)
{
    if (effect < 0 && (unsigned)-effect > depth) return true;
    if (d->name_id == CDISASM_X86_NAME_FPATAN && depth < 2) return true;
    if (xdc_x86_x87_store_extends(d, depth)) return false;
    for (unsigned i = 0; i < d->operand_count; i++) {
        const cdisasm_opcode *o = d->opcode + i;
        if (o->type == CDISASM_OPERAND_REGISTER && o->reg >= CDISASM_X86_REG_ST0 && o->reg <= CDISASM_X86_REG_ST7 &&
            (unsigned)(o->reg - CDISASM_X86_REG_ST0) >= depth && (o->access & CDISASM_OPERAND_ACCESS_READ)) return true;
    }
    if (depth) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_FST:
        case CDISASM_X86_NAME_FIST:
        case CDISASM_X86_NAME_FABS:
        case CDISASM_X86_NAME_FCHS:
        case CDISASM_X86_NAME_FSQRT:
        case CDISASM_X86_NAME_FSIN:
        case CDISASM_X86_NAME_FCOS:
        case CDISASM_X86_NAME_FSINCOS:
        case CDISASM_X86_NAME_FPTAN:
        case CDISASM_X86_NAME_FRNDINT:
        case CDISASM_X86_NAME_FADD:
        case CDISASM_X86_NAME_FSUB:
        case CDISASM_X86_NAME_FSUBR:
        case CDISASM_X86_NAME_FMUL:
        case CDISASM_X86_NAME_FDIV:
        case CDISASM_X86_NAME_FDIVR:
        case CDISASM_X86_NAME_FCOM:
        case CDISASM_X86_NAME_FTST: return true;
        default: return false;
    }
}
int xdc_x86_x87_effect(const cdisasm_instruction *d, unsigned depth)
{
    const int effect = x87_effect(d, depth);
    return effect == X87_UNKNOWN ? XDC_X86_X87_UNKNOWN : effect;
}
static unsigned sse_read_bits(const cdisasm_instruction *d, const cdisasm_opcode *o)
{
    unsigned width = 0;
    for (unsigned i = 0; i < d->operand_count; i++)
        if (d->opcode[i].type == CDISASM_OPERAND_MEMORY && (d->opcode[i].size == 4 || d->opcode[i].size == 8)) width = d->opcode[i].size * 8u;
    switch (d->name_id) {
        case CDISASM_X86_NAME_SHUFPS:
        case CDISASM_X86_NAME_PSHUFD: {
            /* Each selector names one 32-bit lane. SHUFPS reads the
             * low pair from its old destination and the high pair from
             * its source. PSHUFD selects all four from one source. */
            if (d->operand_count != 3 || d->opcode[2].type != CDISASM_OPERAND_IMMEDIATE) return 128;
            unsigned lanes = (unsigned)d->opcode[2].imm;
            if (d->name_id == CDISASM_X86_NAME_SHUFPS) lanes = o == d->opcode ? lanes & 15 : lanes >> 4;
            return (lanes & 0xaa) ? 128 : (lanes & 0x55) ? 64 : 32;
        }
        case CDISASM_X86_NAME_MOVSS:
        case CDISASM_X86_NAME_CMPSS:
        case CDISASM_X86_NAME_ADDSS:
        case CDISASM_X86_NAME_SUBSS:
        case CDISASM_X86_NAME_MULSS:
        case CDISASM_X86_NAME_DIVSS:
        case CDISASM_X86_NAME_ROUNDSS:
        case CDISASM_X86_NAME_SQRTSS:
        case CDISASM_X86_NAME_MAXSS:
        case CDISASM_X86_NAME_MINSS:
        case CDISASM_X86_NAME_COMISS:
        case CDISASM_X86_NAME_UCOMISS:
        case CDISASM_X86_NAME_CVTSS2SD:
        case CDISASM_X86_NAME_CVTTSS2SI:
        case CDISASM_X86_NAME_CVTSS2SI:
        case CDISASM_X86_NAME_CVTTPS2DQ:
        case CDISASM_X86_NAME_UNPCKLPS:
        case CDISASM_X86_NAME_CVTPS2PD:
        case CDISASM_X86_NAME_MOVD: return 32;
        case CDISASM_X86_NAME_MOVSD:
        case CDISASM_X86_NAME_CMPSD:
        case CDISASM_X86_NAME_ADDSD:
        case CDISASM_X86_NAME_SUBSD:
        case CDISASM_X86_NAME_MULSD:
        case CDISASM_X86_NAME_DIVSD:
        case CDISASM_X86_NAME_ROUNDSD:
        case CDISASM_X86_NAME_SQRTSD:
        case CDISASM_X86_NAME_MAXSD:
        case CDISASM_X86_NAME_MINSD:
        case CDISASM_X86_NAME_COMISD:
        case CDISASM_X86_NAME_UCOMISD:
        case CDISASM_X86_NAME_CVTSD2SS:
        case CDISASM_X86_NAME_CVTTSD2SI:
        case CDISASM_X86_NAME_CVTTPD2DQ:
        case CDISASM_X86_NAME_CVTPD2PS:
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
    uint64_t other = 0; /* Where the last branch went, for a path that ends in a jump table; the scan checks every return. */
    for (unsigned steps = 0; steps < 4096; steps++) {
        cdisasm_instruction d;
        uint64_t target;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) break;
        if (d.name_id == CDISASM_X86_NAME_RET) return xdc_x86_far(&d);
        at += length;
        if (d.name_id == CDISASM_X86_NAME_JMP) {
            if (!direct_target(&d, &target)) {
                const cdisasm_opcode *o = d.opcode;
                uint64_t table, first;
                size_t offset;
                /* A switch: JMP CS:[BX + table]. Every entry is a case of this
                 * body, so the straight path from the first one ends in the
                 * body's own return. The table (after the jump, or before the
                 * function as Watcom puts it) and that case lie close by. */
                if (d.operand_count != 1 || o->type != CDISASM_OPERAND_MEMORY || o->segment_reg != CDISASM_X86_REG_CS || o->index_reg ||
                    (o->base_reg != CDISASM_X86_REG_BX && o->base_reg != CDISASM_X86_REG_SI && o->base_reg != CDISASM_X86_REG_DI))
                    goto elsewhere;
                table = image->segment + (o->imm & 0xffff);
                if (table + 4096 < at || table >= at + 4096 || table < image->address || table - image->address + 2 > image->size) goto elsewhere;
                offset = (size_t)(table - image->address);
                if (image->valid && (!image->valid[offset] || !image->valid[offset + 1])) goto elsewhere;
                first = image->segment + (image->code[offset] | (unsigned)image->code[offset + 1] << 8);
                if (first + 4096 < at || first >= at + 4096 || first < image->address || first - image->address >= image->size) goto elsewhere;
                at = first;
                continue;
            elsewhere:
                if (!other) break;
                at = other;
                other = 0;
                continue;
            }
            if (++follows > 64) break;
            if (target > at) at = target;
        } else if ((d.opcode_groups & CDISASM_GROUP_JUMP) && direct_target(&d, &target) && target > at) other = target;
    }
    return false;
}
/* It computes in a register and touches of the stack only what lies above `above` words and one more. */
static bool leaves_word(const cdisasm_instruction *d, unsigned above)
{
    static const uint32_t names[] = {CDISASM_X86_NAME_MOV, CDISASM_X86_NAME_ADD, CDISASM_X86_NAME_SUB, CDISASM_X86_NAME_IMUL, CDISASM_X86_NAME_XOR, CDISASM_X86_NAME_AND, CDISASM_X86_NAME_OR};
    bool known = false;
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) known = known || d->name_id == names[i];
    if (!known || d->operand_count < 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER) return false;
    for (unsigned i = 0; i < d->operand_count; i++) {
        const cdisasm_opcode *const o = d->opcode + i;
        if (o->type == CDISASM_OPERAND_REGISTER && o->reg == CDISASM_X86_REG_ESP) return false;
        if (o->type == CDISASM_OPERAND_MEMORY && (o->index_reg == CDISASM_X86_REG_ESP || (o->base_reg == CDISASM_X86_REG_ESP && (int64_t)o->imm < ((int64_t)above + 1) * 4))) return false;
    }
    return true;
}
/* Four PUSH [ESP + same displacement] in a row forward two adjacent
 * qwords in reverse word order. Only the helper tells us they are integers. */
static void forwarded_integer_pairs(scan *s, const cdisasm_instruction *first, int32_t depth)
{
    const cdisasm_opcode *p = first->opcode;
    if (!s->out || depth == DEPTH_UNKNOWN || p->type != CDISASM_OPERAND_MEMORY || p->base_reg != CDISASM_X86_REG_ESP ||
        p->index_reg || p->segment_reg || p->size != 4) return;
    const int64_t offset = (int64_t)(int32_t)p->imm - depth;
    if (offset < 16 || offset > 64 || offset % 4) return;
    cdisasm_instruction next;
    uint64_t at = first->address + first->opcode_size, target;
    for (unsigned i = 0; i < 3; i++) {
        const cdisasm_opcode *q = next.opcode;
        if (!xdc_x86_decode_at(s->image, at, &next) || next.name_id != CDISASM_X86_NAME_PUSH || q->type != CDISASM_OPERAND_MEMORY ||
            q->base_reg != p->base_reg || q->index_reg || q->segment_reg || q->size != 4 || q->imm != p->imm) return;
        at += next.opcode_size;
    }
    if (!xdc_x86_decode_at(s->image, at, &next) || next.name_id != CDISASM_X86_NAME_CALL || !direct_target(&next, &target)) return;
    const unsigned helper = xdc_x86_runtime_helper(s->image, target);
    if (!(helper & XDC_X86_HELPER32_STACK_PAIR) || (helper & 0xff) != XDC_X86_HELPER32_SDIV) return;
    const unsigned pairs = 5u << (offset / 4 - 4);
    s->out->wide_slots |= pairs;
    s->out->integer_pairs |= pairs;
}
/* A callee may report that it left its output alone. Keep the saved
 * argument unless that return leads directly out of the caller too. */
static bool output_failure(const xdc_x86_image *image, uint64_t at, bool zero)
{
    unsigned status = CDISASM_X86_REG_EAX;
    bool tested = false;
    for (unsigned step = 0; step < 8; ++step) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) return false;
        at += length;
        const cdisasm_opcode *to = d.opcode, *from = to + 1;
        if (tested) {
            if (d.name_id != CDISASM_X86_NAME_JE && d.name_id != CDISASM_X86_NAME_JNE) return false;
            if ((d.name_id == CDISASM_X86_NAME_JE) == zero && !direct_target(&d, &at)) return false;
            for (unsigned i = 0; i < 8; ++i) {
                const uint32_t n = xdc_x86_decode_at(image, at, &d);
                if (!n) return false;
                if (d.name_id == CDISASM_X86_NAME_RET) return true;
                if (d.name_id != CDISASM_X86_NAME_LEAVE && !(d.name_id == CDISASM_X86_NAME_POP && to->type == CDISASM_OPERAND_REGISTER && to->reg != CDISASM_X86_REG_EAX) &&
                    !(d.name_id == CDISASM_X86_NAME_ADD && to->reg == CDISASM_X86_REG_ESP && from->type == CDISASM_OPERAND_IMMEDIATE) &&
                    !(d.name_id == CDISASM_X86_NAME_MOV && to->type == CDISASM_OPERAND_REGISTER && from->type == CDISASM_OPERAND_IMMEDIATE)) return false;
                at += n;
            }
            return false;
        }
        if (d.name_id == CDISASM_X86_NAME_TEST && to->reg == status && from->reg == status) tested = true;
        else if (d.name_id == CDISASM_X86_NAME_MOV && to->type == CDISASM_OPERAND_REGISTER && from->reg == status) status = to->reg;
        else if (!(d.name_id == CDISASM_X86_NAME_MOV && to->type == CDISASM_OPERAND_REGISTER && to->reg != status && from->type == CDISASM_OPERAND_IMMEDIATE) &&
                 !(d.name_id == CDISASM_X86_NAME_ADD && to->reg == CDISASM_X86_REG_ESP && from->type == CDISASM_OPERAND_IMMEDIATE)) return false;
    }
    return false;
}
static bool output_status(const xdc_x86_image *image, uint64_t at, bool known, bool zero, uint64_t caller)
{
    cdisasm_instruction d;
    const uint32_t length = xdc_x86_decode_at(image, at, &d);
    if (!length) return false;
    if (d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].reg == CDISASM_X86_REG_EAX && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
        known = true;
        zero = !d.opcode[1].imm;
        if (!xdc_x86_decode_at(image, at + length, &d)) return false;
    }
    return known && d.name_id == CDISASM_X86_NAME_RET && output_failure(image, caller, zero);
}
/* The stack argument is loaded as a pointer whose first use is a whole
 * word store. A read or escape could depend on an initial value. */
static bool writes_output(const xdc_x86_image *image, uint64_t at, uint64_t caller, unsigned displacement, unsigned saved)
{
    unsigned pointer = 0, bits;
    bool constant = false, zero = false;
    for (unsigned i = 0; i < 24; ++i) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) return false;
        at += length;
        const cdisasm_opcode *to = d.opcode, *from = to + 1;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            uint64_t skip;
            if (!direct_target(&d, &skip) || d.name_id == CDISASM_X86_NAME_JMP || skip <= at) return false;
            if (output_status(image, skip, constant, zero, caller)) continue;
            if (!output_status(image, at, constant, zero, caller)) return false;
            at = skip;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_PUSH && !pointer && to->type == CDISASM_OPERAND_REGISTER && to->size == 4) {
            displacement += 4;
            saved += 4;
            continue;
        }
        if (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_ADD && d.name_id != CDISASM_X86_NAME_SUB &&
            d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST && d.name_id != CDISASM_X86_NAME_XOR) return false;
        if (written_register(&d, &bits) == 0) {
            constant = d.name_id == CDISASM_X86_NAME_MOV && bits == 32 && from->type == CDISASM_OPERAND_IMMEDIATE;
            zero = !from->imm;
        }
        if (pointer && d.name_id == CDISASM_X86_NAME_MOV && to->type == CDISASM_OPERAND_MEMORY && to->base_reg == pointer &&
            !to->index_reg && !to->imm && to->size == 4) return true;
        if (to->type != CDISASM_OPERAND_REGISTER || to->size != 4 || to->reg == CDISASM_X86_REG_ESP) return false;
        if (pointer && (to->reg == pointer || (from->type == CDISASM_OPERAND_REGISTER && from->reg == pointer))) return false;
        if (from->type == CDISASM_OPERAND_MEMORY) {
            if (from->index_reg || from->segment_reg || (from->base_reg && from->base_reg != CDISASM_X86_REG_ESP)) return false;
            if (from->base_reg != CDISASM_X86_REG_ESP) continue;
            if (from->imm >= saved || from->size > saved - from->imm) return false;
            if (from->imm == displacement) {
                if (pointer || d.name_id != CDISASM_X86_NAME_MOV || from->size != 4) return false;
                pointer = to->reg;
            } else if (from->imm < displacement + 4 && from->imm + from->size > displacement) return false;
        }
    }
    return false;
}
/* PUSH ECX can reserve a local even when the incoming ECX has another
 * use. Follow its slot to the call before discarding the initial store. */
static bool pushed_output(const xdc_x86_image *image, uint64_t at, int32_t depth, int32_t frame)
{
    if (depth == DEPTH_UNKNOWN) return false;
    unsigned address = 0, above = 0, position = 0;
    for (unsigned i = 0; i < 16; ++i) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) return false;
        at += length;
        const cdisasm_opcode *to = d.opcode, *from = to + 1;
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            uint64_t target;
            return position && direct_target(&d, &target) && writes_output(image, target, at, position, above + 4);
        }
        if (d.name_id == CDISASM_X86_NAME_PUSH && to->type == CDISASM_OPERAND_REGISTER && to->size == 4) {
            if (position && address && to->reg == address) return false;
            if (position) position += 4;
            else if ((address && to->reg == address) || (!above && to->reg == CDISASM_X86_REG_ESP)) position = 4;
            above += 4;
            continue;
        }
        if (d.operand_count != 2 || to->type != CDISASM_OPERAND_REGISTER || to->size != 4 || to->reg == CDISASM_X86_REG_ESP ||
            (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_LEA)) return false;
        if (from->type == CDISASM_OPERAND_MEMORY) {
            if (from->index_reg || (address && from->base_reg == address)) return false;
            const int64_t off = (int32_t)from->imm;
            const bool stack = from->base_reg == CDISASM_X86_REG_ESP || (frame != DEPTH_UNKNOWN && from->base_reg == CDISASM_X86_REG_EBP);
            const int64_t slot = from->base_reg == CDISASM_X86_REG_ESP ? (int64_t)above : (int64_t)frame - depth - 4;
            if (stack && off == slot && d.name_id == CDISASM_X86_NAME_LEA) address = to->reg;
            else if ((stack && off < slot + 4 && off + from->size > slot) || (address && to->reg == address)) return false;
        } else if (from->type == CDISASM_OPERAND_REGISTER && from->reg == CDISASM_X86_REG_ESP && !above) address = to->reg;
        else if (address && (from->reg == address || to->reg == address)) return false;
    }
    return false;
}
/* Turbo C++ passes a one-byte record with MOV AL,[data]; PUSH AX.
 * The high byte is padding only when neither the direct callee nor the
 * caller taking the word back with POP CX can observe it. Apply the same
 * proof to the caller's incoming registers and the lifted stack store. */
static bool byte_argument16(const xdc_x86_image *image, uint64_t at, uint64_t target, scan *s)
{
    cdisasm_instruction d;
    uint64_t to;
    if (xdc_x86_decode_at(image, at, &d) != 3 || d.name_id != CDISASM_X86_NAME_CALL || !direct_target(&d, &to) || (!s && target != to)) return false;
    at += d.opcode_size;
    if (xdc_x86_decode_at(image, at, &d) != 1 || d.name_id != CDISASM_X86_NAME_POP || d.opcode[0].reg != CDISASM_X86_REG_CX) return false;
    /* Only the epilogue may follow. */
    at++;
    if (!xdc_x86_decode_at(image, at, &d)) return false;
    if (d.name_id == CDISASM_X86_NAME_JMP && (!direct_target(&d, &at) || !xdc_x86_decode_at(image, at, &d))) return false;
    if (d.name_id == CDISASM_X86_NAME_POP && d.opcode[0].reg == CDISASM_X86_REG_BP && !xdc_x86_decode_at(image, at + d.opcode_size, &d)) return false;
    if (d.name_id != CDISASM_X86_NAME_RET) return false;
    xdc_x86_callee_contract body = {0};
    if (s) {
        if (s->depth + s->budget->skip + 1 >= CALLEE_DEPTH_LIMIT) return false;
        for (unsigned i = 0; i <= s->depth; i++) if (s->active[i] == to) return false;
        record_target(s, to);
        if (!scan_body(image, to, &body, 0, NULL, s->active, s->depth + 1, s->budget)) return false;
        record_child(s, to, image->segment);
    } else if (!xdc_x86_callee_scan(image, to, &body)) return false;
    return body.complete && body.returns && body.stack_pop_known && !body.stack_pop && !body.far_return && !body.far_mixed &&
           !body.frame_address && !body.cut && !body.stack_open && !body.passes_variable && !body.indirect_frame16 &&
           !body.stack_written && !body.gpr_bits[0] && body.stack_slots == 1 && body.stack_bits[0] == 8;
}
bool xdc_x86_byte_argument16(const xdc_x86_image *image, uint64_t at, uint64_t target)
{
    return byte_argument16(image, at, target, NULL);
}
/* x86-32: whether the slot pushed just before `at` is an argument of a call,
 * and not storage a later instruction fills. */
static bool pushed_argument(scan *s, uint64_t at, int32_t depth)
{
    const xdc_x86_image *image = s->image;
    unsigned above = 0; /* Slots pushed on top of it. */
    bool jumped = false, filled = false; /* filled: perhaps written since. */
    bool topmost = false; /* A call through a pointer found it on top of the stack. */
    bool through = false; /* There was one with the word somewhere on it. */
    for (unsigned steps = 0; steps < 64; steps++) {
        cdisasm_instruction d;
        uint64_t target = 0;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        /* Back at the caller with the word never taken off here: what was called through a pointer took it. */
        if (length && d.name_id == CDISASM_X86_NAME_RET && !jumped && through) return true;
        if (!length || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_JMP || (jumped && d.name_id == CDISASM_X86_NAME_CALL)) return false;
        if (d.opcode_groups & CDISASM_GROUP_JUMP) jumped = true;
        /* Read before anything wrote it: the pushed value is meant. */
        for (unsigned i = 0; i < d.operand_count; i++)
            if (d.opcode[i].type == CDISASM_OPERAND_MEMORY && d.opcode[i].base_reg == CDISASM_X86_REG_ESP && !d.opcode[i].index_reg && (int64_t)d.opcode[i].imm == (int64_t)above * 4 &&
                (d.opcode[i].access & CDISASM_OPERAND_ACCESS_READ) && !(d.opcode[i].flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY))
                return true;
        for (unsigned i = 0; i < d.operand_count; i++) {
            const cdisasm_opcode *const o = d.opcode + i;
            if (i && d.name_id == CDISASM_X86_NAME_MOV && o->type == CDISASM_OPERAND_REGISTER && o->reg == CDISASM_X86_REG_ESP) filled = true;
            if (o->type != CDISASM_OPERAND_MEMORY || o->base_reg != CDISASM_X86_REG_ESP || d.name_id == CDISASM_X86_NAME_PUSH) continue;
            if (d.name_id == CDISASM_X86_NAME_LEA ? (int64_t)o->imm <= (int64_t)above * 4 : (o->access & CDISASM_OPERAND_ACCESS_WRITE) && (int64_t)o->imm < (int64_t)above * 4 + 4 && (int64_t)o->imm + (int64_t)o->size > (int64_t)above * 4) filled = true;
        }
        at += length;
        /* Nobody removes it but the end of the frame: that call took it. */
        if (topmost && (d.name_id == CDISASM_X86_NAME_LEAVE ||
                        (d.name_id == CDISASM_X86_NAME_LEA && d.operand_count == 2 && d.opcode[0].reg == CDISASM_X86_REG_ESP && d.opcode[1].base_reg == CDISASM_X86_REG_EBP)))
            return true;
        if (d.name_id == CDISASM_X86_NAME_PUSH) above++;
        else if (d.name_id == CDISASM_X86_NAME_POP) {
            if (!above) return false;
            above--;
        } else if (d.name_id == CDISASM_X86_NAME_CALL) {
            cdisasm_instruction after;
            unsigned removed = direct_target(&d, &target) ? callee_removes(image, target) / 4 : 0;
            if (above < removed) return true;
            above -= removed;
            topmost = !above && !jumped && !direct_target(&d, &target);
            through = through || !direct_target(&d, &target);
            /* A word that only aligns the stack to 16 bytes at the call (GCC, Clang for Linux) looks the same. */
            const bool aligns = depth == DEPTH_UNKNOWN || !((depth + 8 + (int32_t)above * 4) & 15);
            uint32_t size = !removed ? xdc_x86_decode_at(image, at, &after) : 0;
            /* A call through an import's slot is read as a direct one and a NOP. */
            if (size && after.name_id == CDISASM_X86_NAME_NOP) size = xdc_x86_decode_at(image, at + size, &after);
            /* The result is often put away first. */
            bool computed = false; /* More than that happens: the word may be a local variable's place. */
            for (uint64_t behind = at + size; size && behind < at + 24 && ((after.name_id == CDISASM_X86_NAME_MOV && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                                              after.opcode[0].reg != CDISASM_X86_REG_ESP && after.opcode[1].type == CDISASM_OPERAND_REGISTER && after.opcode[1].reg != CDISASM_X86_REG_ESP) ||
                                              (!aligns && leaves_word(&after, above) && (computed = true)));
                 behind += size)
                size = xdc_x86_decode_at(image, behind, &after);
            if (size) {
                /* On top of the stack at a call through a pointer, and the
                 * frame ends behind it: nothing else was wanted there. */
                if (!above && after.name_id == CDISASM_X86_NAME_LEAVE && !direct_target(&d, &target)) return true;
                if (after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                    after.opcode[0].reg == CDISASM_X86_REG_ESP && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE) {
                    if (above >= after.opcode[1].imm / 4) return false;
                    /* GCC pushes what the alignment of the stack wants before
                     * the arguments: a callee read whole takes this many. */
                    xdc_x86_callee_contract inner = {0};
                    bool active = s->depth + s->budget->skip + 1 >= CALLEE_DEPTH_LIMIT || !direct_target(&d, &target);
                    for (unsigned i = 0; !active && i <= s->depth; i++) active = s->active[i] == target;
                    if (direct_target(&d, &target)) record_target(s, target);
                    if (active || !scan_body(image, target, &inner, 0, NULL, s->active, s->depth + 1, s->budget)) return true;
                    record_child(s, target, image->segment);
                    return !inner.returns || inner.stack_open || inner.frame_address || above < inner.stack_slots;
                }
                if (after.name_id == CDISASM_X86_NAME_POP && after.opcode[0].type == CDISASM_OPERAND_REGISTER && after.opcode[0].reg == CDISASM_X86_REG_ECX && !above && !(computed && direct_target(&d, &target)))
                    return true;
                /* The words come off later, together with others: whether the
                 * callee reads this one says its body. */
                if (!filled && direct_target(&d, &target) && s->depth + s->budget->skip + 1 < CALLEE_DEPTH_LIMIT) {
                    xdc_x86_callee_contract inner = {0};
                    bool active = false;
                    for (unsigned i = 0; !active && i <= s->depth; i++) active = s->active[i] == target;
                    record_target(s, target);
                    if (!active && scan_body(image, target, &inner, 0, NULL, s->active, s->depth + 1, s->budget)) {
                        record_child(s, target, image->segment);
                        if (inner.returns && above < inner.stack_slots) return true;
                    }
                }
            }
        } else if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_ESP)
            /* Taken off with what a call through a pointer had, and nothing wrote there: it was that call's. */
            return through && !filled && d.name_id == CDISASM_X86_NAME_ADD && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && d.opcode[1].imm / 4 > above;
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
                if (!direct_target(&d, &target)) {
                    /* A proven jump table: every place it goes to. */
                    bool found = false;
                    for (size_t i = 0; i < image->edge_count; i++) {
                        if (image->edges[i].from != at - length) continue;
                        found = true;
                        for (unsigned k = 0; k < seen_count && !known; k++) known = seen[k] == image->edges[i].to;
                        for (unsigned k = 0; k < work_count && !known; k++) known = work[k] == image->edges[i].to;
                        if (!known && work_count == 64) return false;
                        if (!known) work[work_count++] = image->edges[i].to;
                        known = false;
                    }
                    if (!found) return false;
                    break;
                }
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
/* The instructions a straight walk came by last. */
typedef struct walked {
    const xdc_x86_image *image;
    uint64_t at[64], least, most;
    unsigned count;
} walked;
static bool walked_met(const void *user, uint64_t address, cdisasm_instruction *d)
{
    const walked *const w = (const walked *)user;
    if (address < w->least || address > w->most) return false;
    for (unsigned i = 0; i < w->count && i < 64; i++)
        if (w->at[i] == address) return xdc_x86_decode_at(w->image, address, d) != 0;
    return false;
}
static bool restored(const xdc_x86_image *image, uint64_t at, int r)
{
    walked way = {image, {0}, at, at, 0};
    unsigned follows = 0, bits;
    bool popped = false;
    if (image->mode == 16) return restored_real(image, at, r);
    for (unsigned steps = 0; steps < 2048; steps++) {
        cdisasm_instruction d;
        uint64_t target;
        uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length) return false;
        way.at[way.count++ % 64] = at;
        if (at < way.least) way.least = at;
        if (at > way.most) way.most = at;
        if (d.name_id == CDISASM_X86_NAME_RET) return popped;
        if (d.name_id == CDISASM_X86_NAME_POP && d.opcode[0].type == CDISASM_OPERAND_REGISTER) popped = popped || gpr_index(d.opcode[0].reg, &bits) == r;
        else if (d.name_id != CDISASM_X86_NAME_LEAVE && d.name_id != CDISASM_X86_NAME_JMP) popped = false;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_JMP) {
            if (!direct_target(&d, &target)) {
                /* A proven jump table: every place it goes to restores it. */
                const uint64_t from = at - length;
                bool found = false;
                for (size_t i = 0; i < image->edge_count; i++) {
                    if (image->edges[i].from != from) continue;
                    bool known = false;
                    for (size_t k = 0; k < i && !known; k++) known = image->edges[k].from == from && image->edges[k].to == image->edges[i].to;
                    if (!known && (image->edges[i].to <= from || !restored(image, image->edges[i].to, r))) return false; /* Onward only: it ends. */
                    found = true;
                }
                /* Or one read here: its first case leads to the return like the others. */
                xdc_x86_switch cases;
                if (!found && xdc_x86_switch_at(image->cache, image->mode, &d, from < 4096 ? 0 : from - 4096, from + 0x10000, walked_met, &way, &cases) && xdc_x86_switch_case(image->cache, &cases, 0, &target)) {
                    at = target;
                    if (++follows > 64) return false;
                    continue;
                }
                return found;
            }
            if (target > at || popped) at = target;
            if (++follows > 64) return false;
        }
    }
    return false;
}
/* MOV AH, 4Ch or MOV (E)AX, 4Cxxh: INT 21h right behind it ends a DOS program. */
static bool asks_to_leave(const cdisasm_instruction *d)
{
    if (d->name_id != CDISASM_X86_NAME_MOV || d->operand_count != 2 || d->opcode[0].type != CDISASM_OPERAND_REGISTER || d->opcode[1].type != CDISASM_OPERAND_IMMEDIATE) return false;
    if (d->opcode[0].reg == CDISASM_X86_REG_AH) return (d->opcode[1].imm & 0xff) == 0x4c;
    return (d->opcode[0].reg == CDISASM_X86_REG_EAX || d->opcode[0].reg == CDISASM_X86_REG_AX) && (d->opcode[1].imm >> 8 & 0xff) == 0x4c;
}
/* x86-32: the register pushed just before `at` is popped from there on every
 * way to a return, and not written after that. A call that may take words off
 * the stack leaves only the epilogue's own pops as a proof. */
static bool restored_all(const xdc_x86_image *image, uint64_t at, int r, bool prologue)
{
    enum { PATHS = 768, SLOTS = 2048, LOST = 0x4000 };
    typedef struct way {
        uint64_t at;
        int above; /* Bytes pushed on top of it, LOST when not known; -1 once it is popped. */
    } way;
    way *seen = malloc(2 * PATHS * sizeof(*seen)), *work = seen + PATHS;
    uint16_t slots[SLOTS] = {0}; /* Of seen, + 1, by address. */
    unsigned seen_count = 0, work_count = 0, returns = 0;
    uint32_t framed = 0; /* The words read or addressed above EBP. */
    bool ok = seen != NULL;
    if (ok) work[work_count++] = (way){at, 0};
    while (ok && work_count) {
        way w = work[--work_count];
        bool leaving = false;
        while (ok) {
            cdisasm_instruction d;
            uint64_t target;
            unsigned bits;
            bool known = false;
            unsigned slot = (unsigned)(w.at * 2654435761u >> 7) % SLOTS;
            for (; !known && slots[slot]; slot = (slot + 1) % SLOTS) known = seen[slots[slot] - 1].at == w.at && seen[slots[slot] - 1].above == w.above;
            if (known) break;
            const uint32_t length = xdc_x86_decode_at(image, w.at, &d);
            if (seen_count == PATHS || !length || undescribed(&d)) {
                ok = false;
                break;
            }
            seen[seen_count++] = w;
            slots[slot] = (uint16_t)seen_count;
            const int first = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[0].reg, &bits) : -1;
            const uint64_t next = w.at + length;
            for (unsigned i = 0; i < d.operand_count; i++)
                if (d.opcode[i].type == CDISASM_OPERAND_MEMORY && (d.opcode[i].base_reg == CDISASM_X86_REG_EBP || d.opcode[i].base_reg == CDISASM_X86_REG_ESP) && (int32_t)d.opcode[i].imm >= 0)
                    framed |= d.opcode[i].base_reg != CDISASM_X86_REG_EBP || d.opcode[i].index_reg ? UINT32_MAX : (int32_t)d.opcode[i].imm < 128 ? UINT32_C(3) << ((int32_t)d.opcode[i].imm / 4) : 0;
            if (d.name_id == CDISASM_X86_NAME_RET) {
                ok = w.above == -1;
                returns++;
                break;
            }
            if (d.name_id == CDISASM_X86_NAME_INT3 || (leaving && d.name_id == CDISASM_X86_NAME_INT && d.operand_count && d.opcode[0].imm == 0x21)) break;
            leaving = asks_to_leave(&d);
            if (w.above == -1) {
                /* Given back: nothing but other restores and the result. What
                 * is used after its POP was only kept over a call. */
                for (unsigned i = 0; i < d.operand_count; i++)
                    if ((d.opcode[i].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[i].reg, &bits) == r) ||
                        (d.opcode[i].type == CDISASM_OPERAND_MEMORY && (gpr_index(d.opcode[i].base_reg, &bits) == r || gpr_index(d.opcode[i].index_reg, &bits) == r)))
                        ok = false;
                if (d.name_id == CDISASM_X86_NAME_CALL || (d.opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE)) || (r == 2 && (d.name_id == CDISASM_X86_NAME_MUL || d.name_id == CDISASM_X86_NAME_IMUL || d.name_id == CDISASM_X86_NAME_DIV ||
                                                                      d.name_id == CDISASM_X86_NAME_IDIV || d.name_id == CDISASM_X86_NAME_CDQ)))
                    ok = false;
            } else if (d.name_id == CDISASM_X86_NAME_PUSH) w.above += w.above == LOST ? 0 : 4;
            else if (d.name_id == CDISASM_X86_NAME_POP) {
                if (!w.above && first != r) ok = false;
                else if (!w.above) w.above = -1;
                else if (w.above != LOST) w.above -= 4;
                else if (first == r) {
                    /* Only an epilogue follows: pops, and the return. */
                    cdisasm_instruction after;
                    uint64_t tail = next;
                    for (unsigned i = 0; i < 8; i++) {
                        const uint32_t size = xdc_x86_decode_at(image, tail, &after);
                        if (!size || (after.name_id != CDISASM_X86_NAME_POP && after.name_id != CDISASM_X86_NAME_RET)) break;
                        if (after.name_id == CDISASM_X86_NAME_RET) {
                            w.above = -1;
                            break;
                        }
                        tail += size;
                    }
                }
            } else if (d.name_id == CDISASM_X86_NAME_LEAVE || d.name_id == CDISASM_X86_NAME_ENTER || (d.name_id == CDISASM_X86_NAME_CALL && w.above)) w.above = LOST;
            else if (first == 4 && w.above != LOST) {
                const bool number = d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
                const int64_t by = number ? (int64_t)(int32_t)d.opcode[1].imm : 0;
                if (number && by >= 0 && by < LOST / 2 && d.name_id == CDISASM_X86_NAME_SUB && w.above + by < LOST) w.above += (int)by;
                else if (number && by >= 0 && by <= w.above && d.name_id == CDISASM_X86_NAME_ADD) w.above -= (int)by;
                else if (number && d.name_id == CDISASM_X86_NAME_ADD && by >= 0) ok = false;
                else w.above = LOST;
            }
            w.at = next;
            if (d.name_id == CDISASM_X86_NAME_JMP) {
                if (!direct_target(&d, &target)) {
                    /* The prologue's own save comes back at every return, a switch's too. */
                    ok = prologue;
                    break;
                }
                w.at = target;
            } else if (ok && d.name_id != CDISASM_X86_NAME_CALL && direct_target(&d, &target)) {
                if (work_count == PATHS) ok = false;
                else work[work_count++] = (way){target, w.above};
            }
        }
    }
    free(seen);
    /* A body that never returns gives nothing back: there a push in front of
     * the frame, whose word nothing reads, is the proof. */
    for (unsigned i = 0; ok && !returns && i < 8; i++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        if (!length || d.name_id != CDISASM_X86_NAME_PUSH || d.opcode[0].type != CDISASM_OPERAND_REGISTER) break;
        at += length;
        if (d.opcode[0].reg == CDISASM_X86_REG_EBP) return !(framed >> (i + 1) & 1) && xdc_x86_decode_at(image, at, &d) && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_EBP && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_ESP;
    }
    return ok && returns;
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
bool xdc_x86_is_stack_check(const xdc_x86_image *image, uint64_t callee_address)
{
    static const uint8_t check[] = {0x50, 0x8b, 0x44, 0x24, 0x08, 0x50, 0x3b, 0xc4, 0x73};
    /* That of a DLL built with 10.0, which checks nothing. */
    static const uint8_t none[] = {0x87, 0x44, 0x24, 0x04, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00};
    /* 10.6 and 1.9: the same with the check itself in a function that follows
     * (its CMP EAX, ESP in either of the two encodings). */
    static const uint8_t apart[] = {0x87, 0x44, 0x24, 0x04, 0xe8, 0x07, 0x00, 0x00, 0x00, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00, 0x50, 0x39, 0xe0, 0x73};
    static const uint8_t apart_other[] = {0x87, 0x44, 0x24, 0x04, 0xe8, 0x07, 0x00, 0x00, 0x00, 0x8b, 0x44, 0x24, 0x04, 0xc2, 0x04, 0x00, 0x50, 0x3b, 0xc4, 0x73};
    const uint64_t callee = callee_address - image->address;
    if (image->mode != 32 || callee_address < image->address || callee >= image->size || image->size - callee < sizeof(apart)) return false;
    if (stack_check_dos(image, callee)) return true;
    const uint8_t *const sign = image->code[callee] != none[0] ? check : image->code[callee + 4] != apart[4] ? none : image->code[callee + 17] == apart[17] ? apart : apart_other;
    for (size_t i = 0; i < (sign == none ? sizeof(none) : sign == apart || sign == apart_other ? sizeof(apart) : sizeof(check)); i++)
        if ((image->valid && !image->valid[callee + i]) || image->code[callee + i] != sign[i]) return false;
    return true;
}
unsigned xdc_x86_stack_check(const xdc_x86_image *image, uint64_t entry)
{
    if (image->mode == 16) return xdc_x86_real_check_entry(image, entry);
    const uint64_t at = entry - image->address;
    if (image->mode != 32 || entry < image->address || at >= image->size || image->size - at < 16) return 0;
    const uint8_t *p = image->code + at;
    if (p[0] != 0x68 || p[5] != 0xe8) return 0;
    const uint32_t away = p[6] | (uint32_t)p[7] << 8 | (uint32_t)p[8] << 16 | (uint32_t)p[9] << 24;
    for (size_t i = 0; i < 10; i++)
        if (image->valid && !image->valid[at + i]) return 0;
    return xdc_x86_is_stack_check(image, (uint32_t)((uint32_t)entry + 10 + away)) ? 10 : 0;
}
bool xdc_x86_shared_end_calls(const xdc_x86_image *image, uint64_t entry, uint64_t size, uint64_t *targets, size_t capacity, size_t *count, xdc_x86_shared_calls *shared)
{
    enum { REACH = 4096 };
    uint64_t *queue = malloc(REACH * sizeof(*queue)), target;
    size_t head = 0, tail = 0;
    if (!queue) return false;
    shared->begin = entry;
    shared->end = entry + size;
    shared->count = 0;
    shared->overflow = false;
    queue[tail++] = entry;
    while (head < tail) {
        const uint64_t at = queue[head++];
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, at, &d);
        uint64_t next[2];
        unsigned follow = 0;
        if (!length || d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) continue;
        if (at < shared->begin) shared->begin = at;
        if (at + length > shared->end) shared->end = at + length;
        const bool direct = direct_target(&d, &target);
        if (d.name_id == CDISASM_X86_NAME_CALL && direct && (at < entry || at >= entry + size) && !xdc_x86_is_stack_check(image, target) && !xdc_x86_watcom_helper(image, target)) {
            if (shared->count < 64) {
                shared->site[shared->count] = at;
                shared->target[shared->count++] = target;
            } else shared->overflow = true;
            bool known = false;
            for (size_t i = 0; i < *count; i++) known = known || targets[i] == target;
            if (!known && *count < capacity) targets[(*count)++] = target;
        }
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && direct) next[follow++] = target;
        if (d.name_id != CDISASM_X86_NAME_JMP) next[follow++] = at + length;
        for (unsigned i = 0; i < follow; i++) {
            bool known = false;
            for (size_t k = 0; k < tail && !known; k++) known = queue[k] == next[i];
            if (!known && tail < REACH) queue[tail++] = next[i];
        }
    }
    free(queue);
    return true;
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
/* Whether an indirect jump goes to another function rather than to a case of a
 * switch: one through a fixed address (an import's slot), or to 0, as the
 * stand-in body of an import nothing is known about does. */
static bool jumps_away(const scan *s, uint64_t address, const cdisasm_instruction *d)
{
    const uint64_t at = address - s->image->address;
    if (s->image->mode == 16 || d->name_id != CDISASM_X86_NAME_JMP || !d->operand_count) return false;
    if (d->opcode[0].type == CDISASM_OPERAND_MEMORY) return !d->opcode[0].index_reg && !d->opcode[0].segment_reg && (!d->opcode[0].base_reg || d->opcode[0].base_reg == CDISASM_X86_REG_RIP);
    if (d->opcode[0].type != CDISASM_OPERAND_REGISTER || address < s->image->address || at < 3 || at >= s->image->size) return false;
    return s->image->mode == 64 ? d->opcode[0].reg == CDISASM_X86_REG_R11 && !memcmp(s->image->code + at - 3, "\x45\x31\xdb", 3)
                                : d->opcode[0].reg == CDISASM_X86_REG_ECX && !memcmp(s->image->code + at - 2, "\x31\xc9", 2);
}
/* A jump that is a call and a return: what it takes is the call's to say, but
 * its result is this body's. */
static bool tail_result(scan *s, scan_state *state, uint64_t target)
{
    const unsigned word = s->image->mode;
    const xdc_x86_image body = *s->image;
    xdc_x86_callee_contract inner = {0};
    if (!s->out || word == 16) return true;
    record_target(s, target);
    if (s->depth) s->upper_kept = true;
    if (target == s->active[0]) return true;
    if (s->depth + s->budget->skip + 1 >= CALLEE_DEPTH_LIMIT) {
        s->out->tail_unknown = s->upper_kept = true;
        unsure_result(s, target);
        return true;
    }
    if (!scan_body(&body, target, &inner, 0, NULL, s->active, s->depth + 1, s->budget)) return false;
    record_child(s, target, body.segment);
    if (!inner.returns) {
        if (inner.path_lost || inner.unread || inner.cut) s->upper_kept = true;
        return true;
    }
    leave(state, 0, inner.result_bits ? LEFT_VALUE : LEFT_JUNK, inner.result_bits > word ? word : inner.result_bits), state->zeroed = inner.upper_zero;
    leave(state, 1, word == 32 && inner.result_bits == 64 ? LEFT_VALUE : LEFT_JUNK, word == 32 && inner.result_bits == 64 ? 32 : 0), state->second = inner.second_left;
    leave(state, 2, inner.float_bits ? LEFT_VALUE : LEFT_JUNK, inner.float_bits);
    if (inner.result_unsure) state->unsure = inner.unsure_call, s->out->tail_unknown = true;
    else if (inner.x87_result) state->x87 = 1;
    returned(s, state);
    if (word == 32) {
        if (!s->out->returns) {
            s->out->stack_pop = inner.stack_pop, s->out->stack_pop_known = inner.stack_pop_known;
            s->out->x87_result = inner.x87_result, s->out->x87_unknown |= inner.x87_unknown;
        } else {
            if (s->out->stack_pop != inner.stack_pop || !inner.stack_pop_known) s->out->stack_pop_known = false;
            if (s->out->x87_result != inner.x87_result || inner.x87_unknown) s->out->x87_unknown = true, s->out->x87_result = 0;
        }
    }
    s->out->returns = true;
    return true;
}
bool xdc_x86_call_ends(const uint8_t *code, const uint8_t *valid, size_t size, size_t next)
{
    for (; valid && next && next <= size; next++) {
        if (valid[next - 1] == 3) return true;
        if (next == size || !valid[next] || code[next] != 0x90) return false;
    }
    return false;
}
/* An accumulator shifted across a pair of registers is combined
 * with the next byte in EDX:EAX. Copying that result back to the
 * accumulator for another iteration leaves both halves intact. */
static uint64_t shifted_pair(const scan *s, const cdisasm_instruction *shift, uint64_t next)
{
    const cdisasm_opcode *p = shift->opcode;
    if (shift->operand_count != 3 || p[0].type != CDISASM_OPERAND_REGISTER || p[1].type != CDISASM_OPERAND_REGISTER ||
        p[0].size != 4 || p[1].size != 4 || p[0].reg == p[1].reg || p[2].type != CDISASM_OPERAND_IMMEDIATE || !(p[2].imm & 31)) return 0;
    for (unsigned j = 0; j < 2; j++)
        if (p[j].reg == CDISASM_X86_REG_EAX || p[j].reg == CDISASM_X86_REG_EDX || p[j].reg == CDISASM_X86_REG_ESP) return 0;
    bool low = false, high = false, shifted = false;
    for (unsigned i = 0; i < 6; i++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(s->image, next, &d);
        const cdisasm_opcode *q = d.opcode;
        if (!length) break;
        if ((d.name_id == CDISASM_X86_NAME_CDQ && !high) ||
            (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && q[0].type == CDISASM_OPERAND_REGISTER && q[1].type == CDISASM_OPERAND_REGISTER &&
             ((high && q[0].reg == p[0].reg && q[1].reg == CDISASM_X86_REG_EDX) || (low && q[0].reg == p[1].reg && q[1].reg == CDISASM_X86_REG_EAX)))) {
            next += length;
            continue;
        }
        if (d.operand_count != 2 || q[0].type != CDISASM_OPERAND_REGISTER) break;
        if (d.name_id == CDISASM_X86_NAME_SHL && !shifted && q[0].reg == p[1].reg && q[1].type == CDISASM_OPERAND_IMMEDIATE && q[1].imm == p[2].imm) shifted = true;
        else if (d.name_id == CDISASM_X86_NAME_OR && q[1].type == CDISASM_OPERAND_REGISTER) {
            if (q[0].reg == CDISASM_X86_REG_EDX && q[1].reg == p[0].reg) high = true;
            else if (shifted && q[0].reg == CDISASM_X86_REG_EAX && q[1].reg == p[1].reg) low = true;
            else break;
            if (high && low) return next;
        } else break;
        next += length;
    }
    return 0;
}
static bool scan_met(const void *user, uint64_t address, cdisasm_instruction *d)
{
    const scan *const s = (const scan *)user;
    const size_t at = scan_index(s, address);
    return at != SIZE_MAX && s->states[at].seen && xdc_x86_decode_at(s->image, address, d) != 0;
}
/* On x86-32 a subtraction feeding a carry branch through SBB
 * is the low half of a comparison. It consumes EDX as scratch. */
static bool low_comparison_word(const scan *s, uint64_t next)
{
    cdisasm_instruction d;
    uint32_t length = xdc_x86_decode_at(s->image, next, &d);
    return length && d.name_id == CDISASM_X86_NAME_SBB && d.operand_count == 2 && d.opcode[0].size == 4 &&
           d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg != CDISASM_X86_REG_EDX &&
           xdc_x86_decode_at(s->image, next + length, &d) && (d.name_id == CDISASM_X86_NAME_JB || d.name_id == CDISASM_X86_NAME_JAE);
}
/* An accumulator decrement followed by a backward JNE is consumed
 * through its flags. Scalar SSE math can be scheduled in between. */
static bool x64_countdown(const scan *s, uint64_t address, uint64_t next)
{
    for (unsigned i = 0; i < 8; i++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(s->image, next, &d);
        uint64_t target;
        if (!length) break;
        if (d.name_id == CDISASM_X86_NAME_JNE) return direct_target(&d, &target) && target <= address;
        if (d.name_id != CDISASM_X86_NAME_MOVSD && d.name_id != CDISASM_X86_NAME_MOVSS &&
            d.name_id != CDISASM_X86_NAME_ADDSD && d.name_id != CDISASM_X86_NAME_ADDSS && d.name_id != CDISASM_X86_NAME_SUBSD && d.name_id != CDISASM_X86_NAME_SUBSS &&
            d.name_id != CDISASM_X86_NAME_MULSD && d.name_id != CDISASM_X86_NAME_MULSS && d.name_id != CDISASM_X86_NAME_DIVSD && d.name_id != CDISASM_X86_NAME_DIVSS) break;
        next += length;
    }
    return false;
}
/* DX shifts a bit into the carry, RCR consumes it for the low word.
 * The loop may be skipped entirely when the count is zero. */
static bool real_shift_high(const scan *s, const cdisasm_instruction *shift, uint64_t next)
{
    if ((shift->name_id != CDISASM_X86_NAME_SAR && shift->name_id != CDISASM_X86_NAME_SHR) ||
        shift->operand_count != 2 || shift->opcode[1].type != CDISASM_OPERAND_IMMEDIATE || shift->opcode[1].imm != 1) return false;
    cdisasm_instruction d;
    uint32_t length = xdc_x86_decode_at(s->image, next, &d);
    if (!length || d.name_id != CDISASM_X86_NAME_RCR || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_REGISTER ||
        d.opcode[0].size != 2 || d.opcode[1].type != CDISASM_OPERAND_IMMEDIATE || d.opcode[1].imm != 1) return false;
    const unsigned low = d.opcode[0].reg;
    if (low == CDISASM_X86_REG_AX) return true;
    if (low == CDISASM_X86_REG_DX) return false;
    next += length;
    length = xdc_x86_decode_at(s->image, next, &d);
    if (length && d.name_id == CDISASM_X86_NAME_LOOP) length = xdc_x86_decode_at(s->image, next + length, &d);
    return length && d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 &&
           d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_AX &&
           d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == low;
}
static bool step(scan *s, size_t at)
{
    scan_state state = s->states[at];
    uint64_t target;
    uint64_t address = at < s->span ? s->base + at : s->cold + (at - s->span);
    size_t offset = (size_t)(address - s->image->address), left = s->image->size - offset;
    if (left > 15) left = 15;
    for (size_t i = 0; s->image->valid && i < left; i++)
        if (!s->image->valid[offset + i]) left = i;
    cdisasm_instruction d;
    uint32_t length = !left ? 0 : xdc_x86_cached_decode(s->image->cache, s->image->mode, s->image->segment, s->image->dos_fp_emulator, s->image->code + offset, left, address, &d);
    if (s->image->mode == 16) {
        cdisasm_instruction probed;
        const uint32_t probe = xdc_x86_real_probe(s->image, address, &probed);
        if (probe) length = probe, d = probed;
    }
    if (!length || d.last_error_id) {
        if (s->out) s->out->complete = false, s->out->stack_open = s->out->unread = true;
        open_registers(s, &state, UINT32_MAX);
        return true;
    }
    if (s->at_site && ((direct_target(&d, &target) && target == s->site) || (d.address == s->site && (d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_JMP)))) {
        if (!s->at_site->seen) *s->at_site = state, s->at_site->seen = true;
        else {
            s->at_site->dead_gpr &= state.dead_gpr;
            for (unsigned i = 0; i < 16; i++) {
                if (state.gpr[i] < s->at_site->gpr[i]) s->at_site->gpr[i] = state.gpr[i];
                if (state.xmm[i] < s->at_site->xmm[i]) s->at_site->xmm[i] = state.xmm[i];
            }
        }
        /* A later visit brings the paths that joined since the first one. */
        s->at_site->dead_gpr &= state.dead_gpr, s->at_site->dead_xmm &= state.dead_xmm;
        s->at_site->spent_gpr |= state.spent_gpr, s->at_site->own_gpr |= state.own_gpr;
        s->at_site->high_junk = s->at_site->high_junk && state.high_junk;
        if (d.name_id == CDISASM_X86_NAME_JMP && d.address == s->site) return true; /* The function ends there. */
    }
    const unsigned word = s->image->mode, slot = word / 8;
    if (word == 16 && s->out && d.name_id == CDISASM_X86_NAME_CALL) s->out->indirect_frame16 = true;
    const uint64_t next = address + length;
    bool over = false;
    const bool pushed_constant = state.pushed_constant, edx_constant = state.edx_constant;
    const unsigned char stack_words = state.stack_words;
    state.stack_words = 0;
    state.pushed_constant = state.edx_constant = false;
    const bool leaves = state.leaving && state.leaving == address;
    state.leaving = 0;
    if (leaves && d.name_id == CDISASM_X86_NAME_INT && d.operand_count && d.opcode[0].imm == 0x21) return true;
    if (word == 32 && asks_to_leave(&d)) state.leaving = next;
    static const uint8_t variable[7] = XXDECOMPILER_SOURCE_VARIADIC_X86;
    if (s->out && length == 7 && !memcmp(s->image->code + offset, variable, 7)) s->out->passes_variable = true;
    unsigned bits;
    bool wide;
    if (word != 16 && d.name_id == CDISASM_X86_NAME_INT && d.operand_count && d.opcode[0].imm == 0x29) read_gpr(s, &state, 1, 32, false); /* __fastfail(ECX) */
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
    /* A high word accumulated from the sign extension of a signed
     * operand (CDQ) gives a signedness hint for that pair alone. */
    if (word == 32 && state.sign_pair && state.depth > 0 && (d.name_id == CDISASM_X86_NAME_ADC || d.name_id == CDISASM_X86_NAME_SBB)
        && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == CDISASM_X86_REG_EDX
        && d.opcode[0].type == CDISASM_OPERAND_MEMORY && d.opcode[0].base_reg == CDISASM_X86_REG_ESP && !d.opcode[0].index_reg && !d.opcode[0].segment_reg
        && d.opcode[0].imm < (uint32_t)state.depth) {
        const int32_t depth = state.depth - (int32_t)d.opcode[0].imm;
        s->signed_high = !s->signed_high || s->signed_high == depth ? depth : -1;
    }
    pushed_ecx(s, &state, &d);
    if (word == 32 && d.name_id == CDISASM_X86_NAME_SHLD) state.shift_pair = shifted_pair(s, &d, next);
    /* GCC implements division by a constant by shifting the high word
     * of a product. Keep its origin until EAX is replaced independently. */
    const bool shifted_product = word == 32 && state.high_fresh && state.product &&
                                 (d.name_id == CDISASM_X86_NAME_SHR || d.name_id == CDISASM_X86_NAME_SAR) &&
                                 d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_EDX;
    for (unsigned i = 0; i < d.operand_count; i++) {
        /* Any use of it, a store too. */
        const cdisasm_opcode *o = d.opcode + i;
        bool wide;
        unsigned size;
        if (o->type == CDISASM_OPERAND_REGISTER && (o->access & CDISASM_OPERAND_ACCESS_READ)) {
            const int g = gpr_index(o->reg, &size);
            if (!g) state.fresh &= (unsigned char)~1u;
            if (g == 2) state.fresh &= (unsigned char)~4u, state.high_fresh = state.sign_pair = false;
            if (!xmm_index(o->reg, &wide)) state.fresh &= (unsigned char)~2u;
        } else if (o->type == CDISASM_OPERAND_MEMORY) {
            const int b = gpr_index(o->base_reg, &size), x = gpr_index(o->index_reg, &size);
            if (!b || !x) state.fresh &= (unsigned char)~1u;
            if (b == 2 || x == 2) state.fresh &= (unsigned char)~4u, state.high_fresh = state.sign_pair = false;
        }
    }
    if (state.passing && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_MEMORY && (d.opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE) &&
        d.opcode[1].type == CDISASM_OPERAND_REGISTER) {
        bool wide;
        if (xmm_index(d.opcode[1].reg, &wide) == 0) leave(&state, 2, LEFT_USED, 0);
    }
    /* Unoptimized code loads a stack argument into EAX but converts
     * the same slot directly. EAX then holds a copy of an operand. */
    if (word == 64 && state.word_base[0] == 5 && state.depth != DEPTH_UNKNOWN && d.operand_count == 2 &&
        (d.name_id == CDISASM_X86_NAME_CVTSI2SD || d.name_id == CDISASM_X86_NAME_CVTSI2SS) &&
        d.opcode[1].type == CDISASM_OPERAND_MEMORY && d.opcode[1].base_reg == CDISASM_X86_REG_RSP && !d.opcode[1].index_reg &&
        (int64_t)d.opcode[1].imm - state.depth == state.word_at[0]) state.fresh &= (unsigned char)~1u;
    /* Addresses are read whatever the instruction does. */
    unsigned xmm_home = 0;
    for (unsigned i = 0; i < d.operand_count; i++)
        if (d.opcode[i].type == CDISASM_OPERAND_MEMORY) {
            int b = gpr_index(d.opcode[i].base_reg, &bits);
            if (b >= 0) read_gpr(s, &state, b, bits, false);
            used(&state, b);
            b = gpr_index(d.opcode[i].index_reg, &bits);
            if (b >= 0) read_gpr(s, &state, b, bits, false);
            used(&state, b);
            incoming_slot(s, &state, &d, d.opcode + i, &xmm_home);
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
    /* Operand-size overrides affect pushed bytes, never the address width. */
    const unsigned pushed = word == 16 && (d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE) ? 4 : slot;
    if (d.name_id == CDISASM_X86_NAME_PUSH) {
        const cdisasm_opcode *o = d.opcode;
        int r = o->type == CDISASM_OPERAND_REGISTER ? gpr_index(o->reg, &bits) : -1;
        if (word == 32) forwarded_integer_pairs(s, &d, state.depth);
        state.pushed_constant = word == 32 && o->type == CDISASM_OPERAND_IMMEDIATE && !(d.opcode_flags & CDISASM_PREFIX_OPERAND_SIZE);
        /* A push of an untouched register saves it, or (ECX on x86-32) only
         * makes room; its stored value is no argument of this body. */
        const bool watcom = word == 32 && s->image->saves && r >= 0 && r <= 3 && !state.gpr[r] && xdc_x86_watcom_saved(s->image, next, r, state.depth, callee_removes);
        /* Under the other conventions the same holds of a body that calls
         * nothing (32-bit Watcom's strcmp for them). */
        const bool leaf = word == 32 && !s->image->saves && (r == 1 || r == 2) && !state.gpr[r] && xdc_x86_watcom_saved(s->image, next, r, state.depth, NULL);
        const bool output = word == 32 && r == 1 && bits == 32 && !state.gpr[1] && !state.branched && !s->image->saves && pushed_output(s->image, next, state.depth, state.frame);
        const bool passed = !output && word == 32 && (r == 1 || r == 2) && !state.gpr[r] && !watcom && pushed_argument(s, next, state.depth);
        /* Real mode: the helpers of Microsoft C keep BX, CX and more so. */
        const bool kept = watcom || (s->image->saves && word == 32 && r >= 0 && r <= 3 && !state.gpr[r] && !(state.saved >> r & 1) && !passed && !pushed_argument(s, next, state.depth) &&
                                     restored_all(s->image, next, r, !state.branched));
        const bool saved = kept || leaf || (word == 16 && !state.branched && r >= 0 && r <= 3 && !state.gpr[r] && restored(s->image, next, r));
        /* A saved ESI can carry a short temporary. LEA and MOV read
         * all 32 bits even when only the low result is used. Retain the
         * ordinary input check for reads before the first SI write. */
        const bool saved_esi = word == 32 && r == 6 && !state.gpr[r] && restored_all(s->image, next, r, !state.branched);
        if (leaf || saved_esi) state.kept |= UINT32_C(1) << r;
        if (kept) {
            state.kept |= UINT32_C(1) << r;
            state.saved |= UINT32_C(1) << r;
            if (!state.branched) s->prologue |= UINT32_C(1) << r;
            if (s->out) {
                if (word == 32 && !(s->out->saved >> r & 1)) s->out->saved_push[r] = address;
                s->out->saved |= UINT32_C(1) << r;
            }
        }
        const bool empty = !r && s->image->eax_free && !state.gpr[0] && !(word == 32 && pushed_argument(s, next, state.depth));
        if (r >= 0 && !saved && !empty && !callee_saved(s, r) && (passed || s->image->saves || !(word == 32 && r == 1 && !state.gpr[1]))) { /* Watcom's fourth argument is in ECX. */
            if (word == 16 && !r && bits == 16 && state.gpr[0] == 2 && byte_argument16(s->image, next, 0, s)) bits = 8;
            s->weak = true;
            read_gpr(s, &state, r, bits, false);
            s->weak = false;
        }
        if (saved && r == 2 && word == 16 && state.depth != DEPTH_UNKNOWN) s->saved_dx = state.depth + (int32_t)pushed;
        used(&state, r);
        if (r == 4 && s->out) s->out->stack_open = true;
        if ((word == 32 || empty) && !passed && (!saved || (leaf && r == 1)) && s->out && !state.branched && r >= 0 && r < 3 && !state.gpr[r] && s->out->room_count < 8) {
            bool known = false;
            for (unsigned i = 0; i < s->out->room_count; i++) known = known || s->out->room[i] == address;
            if (!known) {
                if (output) s->out->room_output |= 1u << s->out->room_count;
                if (empty) s->out->room_eax |= 1u << s->out->room_count;
                s->out->room[s->out->room_count++] = address;
            }
        }
        if (state.depth != DEPTH_UNKNOWN) state.depth += (int32_t)pushed;
        if (word == 16 && s->image->saves && r == 2 && saved && !state.dx_slot && state.depth != DEPTH_UNKNOWN) state.dx_slot = state.depth;
        if (!output && word == 32 && s->image->fastcall && r == 1 && !state.gpr[1] && !state.ecx_slot && state.depth != DEPTH_UNKNOWN) state.ecx_slot = state.depth, s->ecx_push = address;
        enqueue(s, next, &state);
        return true;
    }
    if (d.name_id == CDISASM_X86_NAME_POP) {
        if (d.opcode[0].type == CDISASM_OPERAND_REGISTER) write_gpr(s, &state, gpr_index(d.opcode[0].reg, &bits), word);
        /* MSVC /O1 uses PUSH imm, POP reg as a short MOV immediate. */
        if (pushed_constant && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            (d.opcode[0].reg == CDISASM_X86_REG_EAX || d.opcode[0].reg == CDISASM_X86_REG_EDX)) {
            const bool high = d.opcode[0].reg == CDISASM_X86_REG_EDX;
            leave(&state, high ? 1u : 0u, LEFT_VALUE, 32);
            state.fresh |= high ? 4u : 1u;
            if (high) state.high_fresh = state.edx_constant = true, state.product = false;
            if (state.depth != DEPTH_UNKNOWN) state.depth -= (int32_t)pushed;
            enqueue(s, next, &state);
            return true;
        }
        /* The room a pushed (R)AX made, given back into it: no result. */
        if (s->out && (s->out->room_eax & 1) && s->out->room[0] == s->base && state.depth == (int32_t)pushed && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
            !gpr_index(d.opcode[0].reg, &bits))
            leave(&state, 0, LEFT_JUNK, word);
        /* A restored AX cannot forward the preceding call's result. */
        if (word == 16 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg == CDISASM_X86_REG_AX)
            leave(&state, 0, LEFT_JUNK, word);
        /* DX back from where it was saved is the caller's: no high half. */
        if (word == 16 && state.dx_slot && state.dx_slot == state.depth && d.opcode[0].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[0].reg, &bits) == 2)
            leave(&state, 1, LEFT_JUNK, 16);
        /* A popped EDX is the caller's own or discarded room, no high half,
         * but for Borland's, which computes there: ADC or SBB [ESP + 4], EDX;
         * POP EAX; POP EDX. */
        const bool pair = word == 32 && offset >= 5 && (s->image->code[offset - 5] == 0x11 || s->image->code[offset - 5] == 0x19) && !memcmp(s->image->code + offset - 4, "\x54\x24\x04\x58\x5a", 5);
        /* Borland also loads the pair before releasing the two locals.
         * POP EDX is then a second read of the very same upper word. */
        const bool local = stack_words == 3 && state.paired && state.depth > 0 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].size == 4;
        const bool reload = local && d.opcode[0].reg == CDISASM_X86_REG_EDX && state.word_at[1] == -state.depth;
        if (local && state.word_at[0] == -state.depth && d.opcode[0].reg != CDISASM_X86_REG_ESP && d.opcode[0].reg != CDISASM_X86_REG_EDX)
            state.stack_words = stack_words;
        if ((pair || reload) && s->out) s->out->high_popped = true;
        if (reload) s->popped_high = !s->popped_high || s->popped_high == state.depth ? state.depth : -1;
        else if (pair) leave(&state, 0, LEFT_VALUE, 32), leave(&state, 1, LEFT_VALUE, 32);
        else if ((word == 32 || (word == 16 && s->saved_dx && state.depth == s->saved_dx)) && d.opcode[0].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[0].reg, &bits) == 2) {
            /* restored_real checked the exits at the original PUSH. A
             * matching word POP from that depth returns the caller's DX,
             * even if a nested helper exhausted the body scan. */
            if (word == 16 && bits == 16 && s->out) s->out->restored_dx = true;
            leave(&state, 1, LEFT_JUNK, word);
        }
        if (state.depth != DEPTH_UNKNOWN) state.depth -= (int32_t)pushed;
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
    if (word != 16 && d.name_id == CDISASM_X86_NAME_CALL && direct_target(&d, &target)) {
        const unsigned probe = xdc_x86_stack_probe(s->image, target);
        if (probe == XDC_X86_PROBE_MOVES) {
            state.depth = state.size && state.depth != DEPTH_UNKNOWN ? state.depth + (int32_t)state.size : DEPTH_UNKNOWN;
            write_gpr(s, &state, 0, word);
            leave(&state, 0, LEFT_JUNK, word);
            dies(&state, 1u);
        }
        if (probe) {
            enqueue(s, next, &state);
            return true;
        }
        state.size = 0;
        /* It does not come back. */
        if (xdc_x86_security_report(s->image, target)) return true;
    } else if (d.name_id == CDISASM_X86_NAME_CALL && !(word == 16 && direct_target(&d, &target))) state.size = 0; /* nested() reads it for SPUSH@. */
    const unsigned converts = word == 32 && (d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_JMP) && direct_target(&d, &target) ? xdc_x86_runtime_helper(s->image, target) : 0;
    const bool converted = xdc_x86_truncation_helper(converts);
    bool returning = converted;
    if (word == 32 && xdc_x86_wide_helper(converts)) {
        wide_call(s, &state, converts);
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            enqueue(s, next, &state);
            return true;
        }
        if (s->out && state.depth != 0) s->out->complete = false;
        returning = !(converts & XDC_X86_HELPER32_STACK);
        if (!returning) {
            if (s->out) s->out->complete = false, s->out->path_lost = s->out->stack_open = true;
            open_registers(s, &state, UINT32_MAX);
            return true;
        }
    }
    if (converted) {
        /* A jump to a truncation helper returns from this body. */
        if (converts == XDC_X86_HELPER_DTOL3) {
            read_xmm(s, &state, 0, 64);
            leave(&state, 2, LEFT_JUNK, 0);
            state.copy[0] = 0;
        }
        const bool whole = converts != XDC_X86_HELPER_FTOL32, keeps = converts == XDC_X86_HELPER_FTOL_ECX;
        for (int r = 0; r < 3; r++)
            if (r != 1 || !keeps) write_gpr(s, &state, r, 32);
        dies(&state, keeps ? 0u : whole ? 2u : 6u);
        /* Legacy truncation helpers produce two words even for a C int.
         * Without a use of the high word, a call alone proves only EAX. */
        const bool scalar = keeps && d.name_id == CDISASM_X86_NAME_CALL;
        leave(&state, 0, LEFT_VALUE, 32), leave(&state, 1, !whole ? LEFT_JUNK : scalar ? LEFT_USED : LEFT_VALUE, 32);
        if (converts != XDC_X86_HELPER_DTOL3 && state.x87 != DEPTH_UNKNOWN) state.x87 = state.x87 ? state.x87 - 1 : DEPTH_UNKNOWN;
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            enqueue(s, next, &state);
            return true;
        }
        if (s->out && state.depth != 0) s->out->complete = false;
    }
    if (d.name_id == CDISASM_X86_NAME_RET || returning) {
        /* A register handed back as it came holds no result. */
        if (!returning && state.kept & 1) leave(&state, 0, LEFT_JUNK, word);
        if (!returning && state.kept & 4) leave(&state, 1, LEFT_JUNK, word);
        returned(s, &state);
        if (s->out) {
            unsigned pop = !returning && d.operand_count && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE ? (unsigned)(d.opcode[0].imm & 0xffff) : 0;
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
    s->straight = !state.branched;
    if ((d.opcode_groups & CDISASM_GROUP_JUMP) || d.name_id == CDISASM_X86_NAME_CALL) state.branched = true;
    if (d.name_id == CDISASM_X86_NAME_CALL) state.bounded = 0;
    if (d.name_id == CDISASM_X86_NAME_CALL && state.held && !callee_saved(s, state.held - 1)) state.held = 0;
    if (d.name_id == CDISASM_X86_NAME_CALL) {
        const bool last = word != 16 && next >= s->image->address && xdc_x86_nothing_follows(s->image->cache, next, s->image->code + (next - s->image->address),
                                                                                                              next - s->image->address < s->image->size ? s->image->size - (size_t)(next - s->image->address) : 0);
        if (direct_target(&d, &target)) {
            uint64_t cookie;
            /* The check of a stack cookie leaves the result alone. */
            if (word != 16 && ((converts >= 4 && !xdc_x86_wide_helper(converts)) || cookie_check_at(s->image, target, &cookie) ||
                              (s->image->cookie_import && s->image->cookie_target && target == s->image->cookie_target))) {
                enqueue(s, next, &state);
                return true;
            }
            if (!nested(s, &state, target, false, word == 16 && !xdc_x86_far(&d), &over)) return false;
            if (over) return true;
            /* A synthetic unwind call has no successor. Falling through
             * would add a spurious input to the next handler's return. */
            if (s->image->handler_results && !s->depth)
                for (size_t i = 0; i < s->image->callee_count; ++i)
                    if (s->image->callees[i].address == target && s->image->callees[i].does_not_return) return true;
        } else {
            const int32_t depth = state.depth, x87 = state.x87;
            if (d.opcode[0].type == CDISASM_OPERAND_REGISTER) read_gpr(s, &state, gpr_index(d.opcode[0].reg, &bits), word, false);
            if (s->out) s->out->complete = false, s->out->calls_away = true;
            const xxdecompiler_source_indirect_call *stated = NULL;
            for (size_t i = 0; s->image->site_reads && !stated && i < s->image->site_count; i++)
                if (s->image->sites[i].address == address) stated = s->image->sites + i;
            if (stated) stated_reads(s, &state, stated);
            if (!stated) open_registers(s, &state, UINT32_MAX);
            else if (s->out) s->out->gpr_changed |= ~state.saved;
            static const unsigned char clobbered[] = {0, 1, 2, 8, 9, 10, 11};
            /* Watcom: the callee keeps what is no argument of its own. EDX or ECX read afterwards is this body's. */
            for (unsigned i = 0; i < sizeof(clobbered); i++)
                if (!(s->image->saves && word == 32 && (clobbered[i] == 1 || clobbered[i] == 2) && !state.gpr[clobbered[i]])) state.gpr[clobbered[i]] = (unsigned char)(word / 4);
            for (unsigned i = 0; i < (s->image->sysv ? 16u : 6u); i++) state.xmm[i] = 32, state.copy[i] = 0;
            state.high_junk = false;
            dies(&state, 0xf07), state.dead_xmm |= s->image->sysv ? 0xffff : 0x3f;
            if (s->image->sysv) state.gpr[6] = state.gpr[7] = (unsigned char)(word / 4), dies(&state, 0xc0);
            if (word == 16) state.gpr[3] = 4, dies(&state, 8);
            if (word != 64) state.depth = DEPTH_UNKNOWN;
            state.x87 = DEPTH_UNKNOWN;
            for (unsigned i = 0; i < 3; i++) leave(&state, i, LEFT_JUNK, 0);
            /* What it returned, if anything, is still there at a return. */
            leave(&state, 0, LEFT_VALUE, word);
            state.open_pair = word == 32;
            for (size_t i = 0; i < s->image->site_count; i++) {
                const xxdecompiler_source_indirect_call *const known = s->image->sites + i;
                const xxdecompiler_type_kind result = known->return_type.kind;
                const bool real = result == XXDECOMPILER_TYPE_F4 || result == XXDECOMPILER_TYPE_F8;
                if (known->address != address || known->return_type.type_ref) continue;
                /* A known cdecl call leaves its argument words in place.
                 * An integer result also leaves the x87 depth unchanged. */
                if (word == 32 && !known->stack_unproven) {
                    if (depth != DEPTH_UNKNOWN) state.depth = depth - (int32_t)known->stack_pop;
                    if (x87 != DEPTH_UNKNOWN) state.x87 = x87 + real;
                }
                if (word == 32 && s->image->site_pairs && !known->return_type.is_pointer && (result == XXDECOMPILER_TYPE_U8 || result == XXDECOMPILER_TYPE_I8)) {
                    leave(&state, 0, LEFT_VALUE, 32), leave(&state, 1, LEFT_VALUE, 32);
                    state.width[0] = 8, state.known_pair = true;
                }
                if (!real && (result != XXDECOMPILER_TYPE_VOID || known->return_type.is_pointer)) continue;
                leave(&state, 0, LEFT_JUNK, 0);
                if (real && word == 64) leave(&state, 2, LEFT_VALUE, result == XXDECOMPILER_TYPE_F4 ? 32 : 64);
            }
        }
        if (word == 64 && xdc_x86_call_ends(s->image->code, s->image->valid, s->image->size, (size_t)(next - s->image->address))) return true;
        if (!last) enqueue(s, next, &state);
        return true;
    }
    if (d.opcode_groups & CDISASM_GROUP_JUMP) {
        if (!direct_target(&d, &target)) {
            uint32_t cases;
            if (d.operand_count && d.name_id == CDISASM_X86_NAME_JMP && table_cases(s, &state, d.opcode, &cases)) {
                const uint8_t *b = s->image->code + (size_t)((uint32_t)d.opcode[0].imm - s->image->address);
                state.bounded = 0;
                for (uint32_t i = 0; i < cases; i++, b += 4) enqueue(s, b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24, &state);
                return true;
            }
            xdc_x86_switch table;
            if (word != 16 && !s->image->edge_count && xdc_x86_switch_at(s->image->cache, word, &d, word == 32 ? s->entry : s->base, s->base + s->span, scan_met, s, &table)) {
                state.bounded = 0;
                for (uint32_t i = 0; i < table.count; i++)
                    if (xdc_x86_switch_case(s->image->cache, &table, i, &target)) enqueue(s, target, &state);
                return true;
            }
            if (d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER) read_gpr(s, &state, gpr_index(d.opcode[0].reg, &bits), word, false);
            else if (d.operand_count && s->image->edge_count) {
                read_gpr(s, &state, gpr_index(d.opcode[0].base_reg, &bits), word, false);
                read_gpr(s, &state, gpr_index(d.opcode[0].index_reg, &bits), word, false);
            }
            bool found = false;
            for (size_t i = 0; i < s->image->edge_count; i++) {
                const xdc_x86_jump_edge *e = s->image->edges + i;
                if (e->from != address) continue;
                if (e->to >= s->base && e->to - s->base < s->span) {
                    enqueue(s, e->to, &state);
                    found = true;
                } else {
                    found = false;
                    break;
                }
            }
            if (found) return true;
            for (size_t i = 0; word == 32 && i < s->image->tail_count; i++)
                for (size_t k = 0; s->image->tails[i].address == address && k < s->image->dest_count; k++)
                    if (s->image->dests[k].address == address) {
                        /* Through an import's slot. */
                        if (s->out) s->out->complete = false, s->out->path_lost = true;
                        return tail_result(s, &state, s->image->dests[k].target);
                    }
            for (size_t i = 0; i < s->image->site_count; i++) {
                /* A stated tail call: this body returns what it returns. */
                const xxdecompiler_source_type result = s->image->sites[i].return_type;
                const bool real = result.kind == XXDECOMPILER_TYPE_F4 || result.kind == XXDECOMPILER_TYPE_F8;
                if (s->image->sites[i].address != address || result.type_ref || !s->out) continue;
                s->out->complete = false;
                if (s->image->site_reads) stated_reads(s, &state, s->image->sites + i);
                for (unsigned k = 0; k < 3; k++) leave(&state, k, LEFT_JUNK, 0);
                if (real && word == 64) leave(&state, 2, LEFT_VALUE, result.kind == XXDECOMPILER_TYPE_F4 ? 32 : 64);
                else if (!real && (result.is_pointer || result.kind != XXDECOMPILER_TYPE_VOID)) leave(&state, 0, LEFT_VALUE, word);
                if (word == 32 && s->image->site_pairs && !result.is_pointer && (result.kind == XXDECOMPILER_TYPE_U8 || result.kind == XXDECOMPILER_TYPE_I8)) leave(&state, 1, LEFT_VALUE, 32), state.width[0] = 8, state.known_pair = true;
                returned(s, &state);
                s->upper_kept = true;
                if (!s->out->returns) {
                    s->out->stack_pop = s->image->sites[i].stack_pop;
                    s->out->stack_pop_known = true;
                    s->out->x87_result = real && word == 32;
                } else {
                    if (s->out->stack_pop != s->image->sites[i].stack_pop) s->out->stack_pop_known = false;
                    if (s->out->x87_result != (unsigned)(real && word == 32)) s->out->x87_unknown = true, s->out->x87_result = 0;
                }
                s->out->returns = true;
                return true;
            }
            /* The table's cases show what they do with the stack; that these are all is not proven. */
            const bool cases_seen = d.operand_count && open_table(s, &state, address, d.opcode);
            if (s->out) s->out->complete = false, s->out->path_lost = true, s->out->stack_open |= !cases_seen, s->out->calls_away |= jumps_away(s, address, &d);
            open_registers(s, &state, UINT32_MAX);
            return true;
        }
        if (d.name_id == CDISASM_X86_NAME_JMP) {
            /* A jump with nothing left on the stack to a lower address or far
             * ahead leaves this body: a tail call. Inside it, the same rules
             * apply to either reading, so following it is always correct. */
            if (!state.depth && !s->image->saves && microsoft_copy(s->image, target)) return nested(s, &state, target, true, false, &over);
            for (size_t i = 0; i < s->image->tail_count; i++)
                if (s->image->tails[i].address == address) {
                    if (s->at_site) return true; /* It does not come back to the site. */
                    if (s->out) s->out->complete = false, s->out->path_lost = true;
                    if (!tail_result(s, &state, target)) return false;
                    return true;
                }
            /* At an inter-function jump XMM0 may carry an argument.
             * Only a definition in the destination should outrank its
             * own integer result. */
            if (word == 64 && !state.depth && (target < s->entry || target < s->base || target - s->base >= s->span ||
                xdc_x86_call_ends(s->image->code, s->image->valid, s->image->size, (size_t)(next - s->image->address))))
                state.fresh &= (unsigned char)~2u;
            if (!branch_in_body(s, target, &state)) return nested(s, &state, target, true, false, &over);
            enqueue(s, target, &state);
            return true;
        }
        if (word == 16 && (d.name_id == CDISASM_X86_NAME_LOOP || d.name_id == CDISASM_X86_NAME_LOOPE || d.name_id == CDISASM_X86_NAME_LOOPNE || d.name_id == CDISASM_X86_NAME_JCXZ)) {
            read_gpr(s, &state, 1, 16, false);
            if (d.name_id != CDISASM_X86_NAME_JCXZ) write_gpr(s, &state, 1, 16);
        }
        scan_state below = state;
        const bool measured = word == 32 && state.compared && state.compared == address && state.compared_to < 1024;
        if (measured) below.bounded = state.compared_with, below.narrow = state.compared_narrow, below.bound = state.compared_to + (d.name_id == CDISASM_X86_NAME_JA || d.name_id == CDISASM_X86_NAME_JBE);
        if (!branch_in_body(s, target, &state)) {
            if (!nested(s, &state, target, true, false, &over)) return false;
        } else enqueue(s, target, measured && (d.name_id == CDISASM_X86_NAME_JBE || d.name_id == CDISASM_X86_NAME_JB) ? &below : &state);
        enqueue(s, next, measured && (d.name_id == CDISASM_X86_NAME_JA || d.name_id == CDISASM_X86_NAME_JAE) ? &below : &state);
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
        else if (d.name_id == CDISASM_X86_NAME_SUB && word != 16 && state.size && state.depth != DEPTH_UNKNOWN && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
                 gpr_index(d.opcode[1].reg, &bits) == 0 && bits == word)
            state.depth += (int32_t)state.size;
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
    uint32_t masked = 0; /* The bound of what this instruction writes. */
    if (word == 32 && d.operand_count == 2 && first >= 0 && first < 4 && bits == 8 && d.name_id == CDISASM_X86_NAME_CMP && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)
        state.compared = next, state.compared_narrow = true, state.compared_with = (unsigned char)(first + 1), state.compared_to = (uint8_t)d.opcode[1].imm;
    if (word == 32 && d.operand_count == 2 && first >= 0 && bits == 32) {
        const bool number = d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
        if (d.name_id == CDISASM_X86_NAME_CMP && number) state.compared = next, state.compared_narrow = false, state.compared_with = (unsigned char)(first + 1), state.compared_to = (uint32_t)d.opcode[1].imm;
        if (d.name_id == CDISASM_X86_NAME_AND && number && (uint32_t)d.opcode[1].imm < 1024) masked = (uint32_t)d.opcode[1].imm + 1;
        else if (d.name_id == CDISASM_X86_NAME_MOVZX && state.narrow && state.bounded && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[1].size == 1 && !high_byte(d.opcode[1].reg)) {
            unsigned low;
            if (gpr_index(d.opcode[1].reg, &low) == state.bounded - 1) masked = state.bound;
        } else masked = table_bound(s, &state, &d);
    }
    /* A copy of the stack pointer: the home area, the arguments on the stack
     * and the address of a variable one are reached through it as well. */
    const bool holds = word == 64 && d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && first >= 0 && first != 4 && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
                       gpr_index(d.opcode[1].reg, &bits) == 4 && bits == 64 && state.depth != DEPTH_UNKNOWN;
    if (s->out && state.held && first == state.held - 1 && d.name_id == CDISASM_X86_NAME_ADD && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE &&
        (int64_t)d.opcode[1].imm > state.held_at)
        s->out->frame_address = true, s->out->complete = false;
    /* An all-ones or all-zeros idiom reads nothing. */
    const uint32_t all_ones = d.opcode[0].size == 1 ? UINT8_MAX : d.opcode[0].size == 2 ? UINT16_MAX : UINT32_MAX;
    bool idiom = (same && (d.name_id == CDISASM_X86_NAME_XOR || d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_SBB || d.name_id == CDISASM_X86_NAME_XORPS ||
                           d.name_id == CDISASM_X86_NAME_XORPD || d.name_id == CDISASM_X86_NAME_PXOR)) ||
                 (d.operand_count == 2 && first >= 0 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE &&
                  ((d.name_id == CDISASM_X86_NAME_ADD && !d.opcode[1].imm) || /* Padding. */
                   (d.name_id == CDISASM_X86_NAME_OR && (d.opcode[1].imm & all_ones) == all_ones) || (d.name_id == CDISASM_X86_NAME_AND && !d.opcode[1].imm)));
    if (d.operand_count == 3 && d.opcode[1].type == CDISASM_OPERAND_REGISTER && d.opcode[2].type == CDISASM_OPERAND_REGISTER && d.opcode[1].reg == d.opcode[2].reg &&
        (d.name_id == CDISASM_X86_NAME_VXORPS || d.name_id == CDISASM_X86_NAME_VXORPD || d.name_id == CDISASM_X86_NAME_VPXOR || d.name_id == CDISASM_X86_NAME_VPCMPEQD))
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
    if (d.name_id == CDISASM_X86_NAME_MOV && word == 32 && s->out && first >= 0 && (s->out->saved >> first & 1) && !state.gpr[0] && d.opcode[1].type == CDISASM_OPERAND_REGISTER &&
        d.opcode[1].reg == CDISASM_X86_REG_EAX)
        s->moved = true;
    if (stores) {
        int r = gpr_index(d.opcode[1].reg, &bits), base = gpr_index(d.opcode[0].base_reg, &bits);
        /* Watcom saves by PUSH alone: a stored ESI is where a structure goes. */
        const bool held = state.held && base == state.held - 1;
        save = r >= 0 && callee_saved(s, r) && !state.gpr[r] && (base == 4 || base == 5 || held) && !s->image->saves && !(word == 32 && base == 5 && slot_loaded_elsewhere(s->image, next, d.opcode[0].imm, d.opcode[1].reg));
        int position = r == 1 ? 0 : r == 2 ? 1 : r == 8 ? 2 : r == 9 ? 3 : -1;
        home = word == 64 && position >= 0 && (held || (base == 4 && state.depth != DEPTH_UNKNOWN)) && !d.opcode[0].index_reg &&
               (int64_t)d.opcode[0].imm - (held ? state.held_at : state.depth) == 8 + 8 * position;
        /* Unoptimized code stores them through RBP. */
        const bool framed = word == 64 && position >= 0 && base == 5 && state.frame != DEPTH_UNKNOWN && !d.opcode[0].index_reg && (int64_t)d.opcode[0].imm - state.frame == 8 + 8 * position;
        if ((home || framed) && !state.gpr[r]) s->homed |= (unsigned char)(1u << position);
    }
    const bool real_described = word == 16 && (d.name_id == CDISASM_X86_NAME_CBW || d.name_id == CDISASM_X86_NAME_CWD ||
                                               ((d.name_id == CDISASM_X86_NAME_LODSB || d.name_id == CDISASM_X86_NAME_LODSW) &&
                                                !(d.opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE))));
    /* CMPXCHG takes its comparand in the accumulator and leaves there what the
     * memory held; RDTSC and XGETBV give EDX:EAX. */
    const bool swaps = word != 16 && d.operand_count == 2 && d.name_id == CDISASM_X86_NAME_CMPXCHG, wide_swap = word != 16 && d.name_id == CDISASM_X86_NAME_CMPXCHG8B,
               pair = word != 16 && (d.name_id == CDISASM_X86_NAME_RDTSC || d.name_id == CDISASM_X86_NAME_XGETBV);
    if (s->out && undescribed(&d) && !real_described && !swaps && !wide_swap && !pair) {
        s->out->complete = false, s->out->stack_open = true;
        open_registers(s, &state, UINT32_MAX);
    }
    /* A copy of the stack pointer, by which the slots may be read. */
    for (unsigned i = d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_XCHG; s->out && i < d.operand_count; i++)
        if (d.opcode[i].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[i].reg, &bits) == 4) s->out->stack_open = true;
    /* A software interrupt runs a service the image does not hold. In real
     * mode it may take and change any register (DOS and BIOS services do);
     * elsewhere a system call returns in (R)AX and, by SYSCALL, loses RCX and
     * R11. INT 29h (__fastfail) and INT3 never come back and are not this. */
    if ((d.name_id == CDISASM_X86_NAME_INT && !(d.operand_count && d.opcode[0].imm == 0x29)) || d.name_id == CDISASM_X86_NAME_INTO || d.name_id == CDISASM_X86_NAME_SYSCALL ||
        d.name_id == CDISASM_X86_NAME_SYSENTER) {
        if (s->out) s->out->complete = false, s->out->stack_open = true;
        open_registers(s, &state, UINT32_MAX);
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
        case CDISASM_X86_NAME_CMPSD:
        case CDISASM_X86_NAME_MOVSD:
            if (string_form(&d) && (d.opcode_flags & (CDISASM_PREFIX_REP | CDISASM_PREFIX_REPNE))) read_gpr(s, &state, 1, word, false);
            break;
        case CDISASM_X86_NAME_CMPXCHG:
            if (swaps) read_gpr(s, &state, 0, d.opcode[0].size * 8u, false), used(&state, 0);
            break;
        case CDISASM_X86_NAME_CMPXCHG8B:
            for (int r = 0; wide_swap && r < 4; r++) read_gpr(s, &state, r, 32, false), used(&state, r);
            break;
        case CDISASM_X86_NAME_XGETBV:
            if (pair) read_gpr(s, &state, 1, 32, false);
            break;
        case CDISASM_X86_NAME_CPUID:
            read_gpr(s, &state, 0, 32, false);
            for (int r = 0; r < 4; r++) write_gpr(s, &state, r, 32);
            break;
        default: break;
    }
    unsigned char copied = 0;
    for (unsigned i = 0; !idiom && i < d.operand_count; i++) {
        const cdisasm_opcode *o = d.opcode + i;
        /* A conditional write preserves the old destination when the
         * condition is false. Both values are inputs to the merge. */
        const bool kept = !i && d.name_id >= CDISASM_X86_NAME_CMOVA && d.name_id <= CDISASM_X86_NAME_CMOVS;
        if (o->type != CDISASM_OPERAND_REGISTER || (!kept && !(o->access & CDISASM_OPERAND_ACCESS_READ))) continue;
        int r = gpr_index(o->reg, &bits);
        /* Where no bit is set BSR and BSF leave what was there: with nothing
         * written yet that is nobody's value, not an argument. */
        if (!r && !i && !state.gpr[0] && !s->image->saves && s->image->mode != 16 && (d.name_id == CDISASM_X86_NAME_BSR || d.name_id == CDISASM_X86_NAME_BSF)) continue;
        if (r >= 0) {
            /* A segment register takes 16 bits of it. */
            if (d.name_id == CDISASM_X86_NAME_MOV && word != 16 && d.opcode[0].type == CDISASM_OPERAND_REGISTER && d.opcode[0].reg >= CDISASM_X86_REG_ES && d.opcode[0].reg <= CDISASM_X86_REG_GS) bits = 16;
            unsigned demand = bits;
            /* A mask keeps the low bits alone. */
            if (word == 32 && bits == 32 && !i && d.name_id == CDISASM_X86_NAME_AND && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (uint32_t)d.opcode[1].imm <= 0xffff)
                demand = (uint32_t)d.opcode[1].imm <= 0xff ? 8 : 16;
            if (!save && !(high_byte(o->reg) && (state.high >> r & 1))) read_gpr(s, &state, r, demand, home);
            /* A stored value may also be the result; a stored part of one is
             * not, and neither is a high half moved elsewhere. */
            /* A word copied to a local before EAX is filled is a spill.
             * An adjacent pair of loads can still establish a wide result. */
            const int32_t frame = d.opcode[0].base_reg == CDISASM_X86_REG_ESP ? state.depth :
                                  d.opcode[0].base_reg == CDISASM_X86_REG_EBP ? state.frame : DEPTH_UNKNOWN;
            const bool spill = word == 32 && r == 2 && stores && !d.opcode[0].index_reg && frame != DEPTH_UNKNOWN &&
                               (int32_t)d.opcode[0].imm < frame;
            /* A floating copy of the integer return may be stored.
             * Keep RAX as a candidate. An unconsumed XMM0 still wins. */
            const bool converted = word == 64 && r == 0 && i == 1 && d.opcode[0].reg == CDISASM_X86_REG_XMM0 &&
                                   (d.name_id == CDISASM_X86_NAME_CVTSI2SS || d.name_id == CDISASM_X86_NAME_CVTSI2SD);
            if (!converted && (d.name_id != CDISASM_X86_NAME_MOV || (stores ? bits < 32 || spill : r == 2))) used(&state, r);
            continue;
        }
        r = xmm_index(o->reg, &wide);
        /* A conversion only keeps the upper lanes of its destination. */
        if (r >= 0 && !i && (d.name_id == CDISASM_X86_NAME_CVTSI2SD || d.name_id == CDISASM_X86_NAME_CVTSI2SS || d.name_id == CDISASM_X86_NAME_CVTSS2SD || d.name_id == CDISASM_X86_NAME_CVTSD2SS)) continue;
        if (r >= 0) {
            /* A sign mask in memory states the scalar format it is applied to. */
            bool mask = (d.name_id == CDISASM_X86_NAME_XORPS || d.name_id == CDISASM_X86_NAME_ANDPS || d.name_id == CDISASM_X86_NAME_XORPD || d.name_id == CDISASM_X86_NAME_ANDPD) &&
                        d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_MEMORY && sign_mask(s, &d);
            /* A mask a scalar comparison made is applied to whole registers:
             * the argument is as wide as its scalar uses say. */
            const bool bitwise = !wide && !mask && (d.name_id == CDISASM_X86_NAME_XORPS || d.name_id == CDISASM_X86_NAME_ANDPS || d.name_id == CDISASM_X86_NAME_ORPS || d.name_id == CDISASM_X86_NAME_ANDNPS || d.name_id == CDISASM_X86_NAME_XORPD || d.name_id == CDISASM_X86_NAME_ANDPD || d.name_id == CDISASM_X86_NAME_ORPD || d.name_id == CDISASM_X86_NAME_ANDNPD);
            /* So is one copied whole to another register, whose uses count. */
            const bool copies = !wide && i == 1 && d.operand_count == 2 && d.opcode[0].type == CDISASM_OPERAND_REGISTER &&
                                (d.name_id == CDISASM_X86_NAME_MOVAPS || d.name_id == CDISASM_X86_NAME_MOVAPD ||
                                 d.name_id == CDISASM_X86_NAME_MOVUPS || d.name_id == CDISASM_X86_NAME_MOVUPD);
            if (copies) copied = state.xmm[r] < 32 ? (unsigned char)(r + 1) : state.copy[r];
            if ((bitwise || copies) && r < 16) s->bitwise[r] |= state.xmm[r] < 32;
            else if (xmm_home && d.name_id == CDISASM_X86_NAME_MOVQ) read_xmm(s, &state, r, 32);
            else read_xmm(s, &state, r, wide ? 128 : mask ? scalar_format(s, &d, &state) : sse_read_bits(&d, o));
        }
    }
    for (unsigned i = 0; i < d.operand_count; i++) {
        const cdisasm_opcode *o = d.opcode + i;
        if (o->type != CDISASM_OPERAND_REGISTER || !(o->access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
        int r = gpr_index(o->reg, &bits);
        if (r >= 0) {
            /* A high byte completes a written low byte and is no evidence of
             * one that is not. */
            /* EMX: MOV DH, 0ch makes a control word of FNSTCW's, no result. */
            if (s->control && r == 2 && high_byte(o->reg) && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[1].imm & 0xff) == 0xc) {
                write_gpr(s, &state, r, 16), leave(&state, 1, LEFT_JUNK, 32);
                continue;
            }
            if (high_byte(o->reg) && state.gpr[r] < 2) {
                state.high |= (unsigned char)(1u << r);
                state.bounded = 0;
                if (s->out) s->out->gpr_written |= UINT32_C(1) << r & ~state.kept, s->out->patched |= state.gpr[r] ? 0 : UINT32_C(1) << r;
                if (s->out && !(state.saved >> r & 1)) s->out->gpr_changed |= UINT32_C(1) << r;
                state.dead_gpr &= ~(UINT32_C(1) << r);
                state.spent_gpr &= ~(UINT32_C(1) << r), state.own_gpr |= UINT32_C(1) << r;
                continue;
            }
            write_gpr(s, &state, r, bits == 8 && r < 4 && (state.high >> r & 1) ? 16 : bits);
            if (!r && (d.name_id == CDISASM_X86_NAME_BSF || d.name_id == CDISASM_X86_NAME_BSR || d.name_id == CDISASM_X86_NAME_CMPXCHG)) state.zeroed = false; /* Not always written. */
            const int from = d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[1].reg, &bits) : -1;
            const bool argument = (from == 1 || from == 3) && !state.gpr[from];
            if (gpr_index(o->reg, &bits) != r) continue;
            for (unsigned k = 0; k < 2; k++)
                if (state.word_base[k] == r + 1) state.word_base[k] = 0;
            if (r == 0 || r == 2) {
                const bool low_byte = word == 16 && !r && bits == 8 && state.gpr[0] == 2 && !state.branched;
                leave(&state, r ? 1u : 0u, LEFT_VALUE, low_byte ? 8 : bits == 64 ? 64 : 32);
                if (bits >= 32) state.fresh |= r ? 4u : 1u;
                if (word == 64 && !r && bits >= 32 &&
                    (d.name_id == CDISASM_X86_NAME_DEC || (d.name_id == CDISASM_X86_NAME_SUB && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && d.opcode[1].imm == 1)) &&
                    x64_countdown(s, address, next)) state.fresh &= (unsigned char)~1u;
                if (!r && word == 64 && bits == 64 && from >= 0 && !state.gpr[from] && (from == 1 || from == 2 || from == 8 || from == 9 || (s->image->sysv && (from == 6 || from == 7)))) state.argument_copy = true;
                if (word != 64 && bits == word && r == 2)
                    state.edx_constant = (idiom && d.name_id != CDISASM_X86_NAME_ADD && d.name_id != CDISASM_X86_NAME_SBB) ||
                                         (d.name_id == CDISASM_X86_NAME_MOV && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE);
                /* A zero or -1 copied from EDX to EAX supplies both halves. */
                if (state.shift_pair && address == state.shift_pair) state.paired = true, state.shift_pair = 0;
                if (!r && bits == 32 && from == 2 && edx_constant) state.high_fresh = true;
                /* Turbo C copies a constant DX into AX for both halves of a
                 * long. The read did not consume the upper half at a join. */
                if (!r && word == 16 && bits == 16 && from == 2 && edx_constant)
                    state.left[1] = LEFT_VALUE, state.weak_high = true;
                if (bits >= 32 && r) state.high_fresh = true, state.product = shifted_product;
                if (r == 2 && word == 32 && bits == 32 && edx_constant && d.name_id == CDISASM_X86_NAME_SUB && low_comparison_word(s, next))
                    leave(&state, 1, LEFT_JUNK, 32);
                if (!r && state.high_fresh && state.product &&
                    (d.name_id == CDISASM_X86_NAME_MOV || d.name_id == CDISASM_X86_NAME_LEA || d.name_id == CDISASM_X86_NAME_INC || d.name_id == CDISASM_X86_NAME_DEC || d.name_id == CDISASM_X86_NAME_ADD ||
                     d.name_id == CDISASM_X86_NAME_SUB || d.name_id == CDISASM_X86_NAME_NEG || d.name_id == CDISASM_X86_NAME_IMUL || d.name_id == CDISASM_X86_NAME_POP))
                    leave(&state, 1, LEFT_JUNK, 32); /* The product is no longer returned as a pair. */
                const cdisasm_opcode *o1 = d.opcode + 1;
                if (word == 64 && !r && bits == 32 && d.name_id == CDISASM_X86_NAME_MOV && o1->type == CDISASM_OPERAND_MEMORY &&
                    o1->base_reg == CDISASM_X86_REG_RSP && !o1->index_reg && state.depth != DEPTH_UNKNOWN &&
                    (int64_t)o1->imm - state.depth >= 8 && (int64_t)o1->imm - state.depth < 4096) {
                    state.word_base[0] = 5;
                    state.word_at[0] = (int32_t)((int64_t)o1->imm - state.depth);
                }
                if (bits == word && d.name_id == CDISASM_X86_NAME_MOV && o1->type == CDISASM_OPERAND_MEMORY && o1->base_reg && !o1->index_reg &&
                    (word == 32 || (word == 16 && s->image->saves && !o1->segment_reg))) {
                    const unsigned k = r ? 1u : 0u;
                    unsigned size;
                    const int b = gpr_index(o1->base_reg, &size);
                    if (b >= 0 && b != r && (b != 4 || state.depth != DEPTH_UNKNOWN)) {
                        state.word_base[k] = (unsigned char)(b + 1);
                        state.word_at[k] = (int32_t)o1->imm - (b == 4 ? state.depth : 0);
                        state.paired = state.word_base[1 - k] == b + 1 && (int64_t)state.word_at[1] - state.word_at[0] == slot;
                        if (word == 32 && b == 4 && !o1->segment_reg && state.depth >= 8 && o1->imm == k * slot)
                            state.stack_words = (unsigned char)(stack_words | (1u << k));
                    }
                }
            }
            if (r == 2 && bits == word && word != 64 && s->image->saves)
                state.high_half = argument || d.name_id == CDISASM_X86_NAME_ADC || d.name_id == CDISASM_X86_NAME_SBB ||
                                  (word == 16 && (d.name_id == CDISASM_X86_NAME_RCL || d.name_id == CDISASM_X86_NAME_RCR || real_shift_high(s, &d, next)));
            continue;
        }
        r = xmm_index(o->reg, &wide);
        /* Integers put together in a vector are on their way to memory: they
         * do not outweigh a result in RAX, and are no floating one. */
        if (r == 0) {
            leave(&state, 2, integer_vector(&d) ? LEFT_USED : LEFT_VALUE, scalar_format(s, &d, &state));
            state.passing = word == 64 && (passing_vector(&d) || (d.name_id == CDISASM_X86_NAME_MOVSS && (s->xmm_home & xmm_home)));
        }
        if (r == 0 && !wide && !integer_vector(&d) && !state.passing) state.fresh |= 2;
        if (r >= 0) state.copy[r] = copied;
        if (r >= 0) state.xmm[r] = 32, state.dead_xmm &= ~(UINT32_C(1) << r);
        if (r >= 0 && s->out) s->out->xmm_written |= UINT32_C(1) << r;
    }
    if (d.name_id == CDISASM_X86_NAME_FNSTCW) s->control = true;
    switch (d.name_id) {
        case CDISASM_X86_NAME_CWD:
        case CDISASM_X86_NAME_CBW:
        case CDISASM_X86_NAME_LODSB:
        case CDISASM_X86_NAME_LODSW:
            if (word != 16 && d.name_id == CDISASM_X86_NAME_CWD) write_gpr(s, &state, 2, 16), leave(&state, 1, LEFT_JUNK, 16);
            if (word != 16) break;
            if (d.name_id == CDISASM_X86_NAME_CWD) write_gpr(s, &state, 2, 16), leave(&state, 1, LEFT_VALUE, 16);
            else write_gpr(s, &state, 0, d.name_id == CDISASM_X86_NAME_LODSB ? 8 : 16), leave(&state, 0, LEFT_VALUE, 16);
            if (d.name_id == CDISASM_X86_NAME_LODSB || d.name_id == CDISASM_X86_NAME_LODSW) write_gpr(s, &state, 6, 16);
            break;
        case CDISASM_X86_NAME_CDQ:
        case CDISASM_X86_NAME_CQO:
            write_gpr(s, &state, 2, word);
            leave(&state, 1, LEFT_VALUE, word);
            state.sign_pair = word == 32; /* The upper half of a number widened to 64 bits, or of a dividend. */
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
                 * where the body goes on to use it. Real-mode MUL also
                 * writes DX for an ordinary single-word product. */
                bool divide = d.name_id == CDISASM_X86_NAME_DIV || d.name_id == CDISASM_X86_NAME_IDIV;
                unsigned size = d.opcode[d.operand_count - 1].size * 8u;
                if (size == 8) {
                    /* AL and AH alone: DL still is what it was. */
                    write_gpr(s, &state, 0, 16), leave(&state, 0, LEFT_VALUE, word == 16 ? 16 : 32);
                    break;
                }
                write_gpr(s, &state, 0, word), write_gpr(s, &state, 2, word);
                leave(&state, 0, LEFT_VALUE, size == 64 ? 64 : 32);
                leave(&state, 1, divide ? LEFT_JUNK : LEFT_VALUE, size == 64 ? 64 : 32);
                if (!divide && word == 16 && size == 16) state.weak_high = true;
                if (!divide && word == 32 && size == 32) state.high_fresh = state.product = true, state.fresh |= 5;
            }
            break;
        case CDISASM_X86_NAME_CMPXCHG:
            if (swaps) write_gpr(s, &state, 0, d.opcode[0].size * 8u), state.zeroed = false, leave(&state, 0, LEFT_VALUE, d.opcode[0].size == 8 ? 64 : 32);
            break;
        case CDISASM_X86_NAME_CMPXCHG8B:
        case CDISASM_X86_NAME_RDTSC:
        case CDISASM_X86_NAME_XGETBV:
            if (!wide_swap && !pair) break;
            write_gpr(s, &state, 0, 32), write_gpr(s, &state, 2, 32);
            state.zeroed = false;
            leave(&state, 0, LEFT_VALUE, 32), leave(&state, 1, LEFT_VALUE, 32);
            break;
        default: break;
    }
    if (masked) state.bounded = (unsigned char)(first + 1), state.narrow = false, state.bound = masked;
    if (state.x87 != DEPTH_UNKNOWN) {
        const int effect = x87_effect(&d, (unsigned)state.x87);
        if (word == 32 && s->out && x87_input(&d, (unsigned)state.x87, effect)) s->out->x87_input = true;
        state.x87 = effect == X87_UNKNOWN || state.x87 + effect < 0 ? DEPTH_UNKNOWN : state.x87 + effect;
    }
    if (holds) state.held = (unsigned char)(first + 1), state.held_at = state.depth;
    if (word != 16 && first == 0 && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].size == 4 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && d.opcode[1].imm < 0x10000000)
        state.size = (uint32_t)d.opcode[1].imm;
    if (word == 16 && first == 1 && d.name_id == CDISASM_X86_NAME_MOV && d.opcode[0].size == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE) state.size = (uint32_t)d.opcode[1].imm & 0xffff;
    enqueue(s, next, &state);
    return true;
}
static bool scan_body_from(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out, uint64_t site, scan_state *at_site, const uint64_t *active, unsigned depth,
                           scan_budget *budget, const scan_state *initial);
static bool scan_body(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out, uint64_t site, scan_state *at_site, const uint64_t *active, unsigned depth,
                      scan_budget *budget)
{
    return scan_body_from(image, target, out, site, at_site, active, depth, budget, NULL);
}
/* initial: the state at `target` when the walk starts inside a body. */
static uint64_t mix(uint64_t h, uint64_t v)
{
    h = (h ^ v) * UINT64_C(0x9e3779b97f4a7c15);
    return h ^ h >> 29;
}
static const scan_record *known_at(const scan_budget *budget, uint64_t target, uint64_t segment, unsigned depth)
{
    for (unsigned i = 0; i < budget->count; i++)
        if (budget->known[i].target == target && budget->known[i].depth == depth && budget->known[i].segment == segment) return budget->known[i].record;
    return NULL;
}
static bool know(scan_budget *budget, uint64_t target, uint64_t segment, unsigned depth, scan_record *record)
{
    if (budget->count == budget->capacity) {
        scan_known *more = budget->count < 4096 ? realloc(budget->known, (budget->capacity + 64) * sizeof(*more)) : NULL;
        if (!more) return false;
        budget->known = more;
        budget->capacity += 64;
    }
    budget->known[budget->count++] = (scan_known){target, segment, depth, record};
    return true;
}
static void forget(scan_budget *budget)
{
    for (unsigned i = 0; i < budget->count; i++) free(budget->known[i].record);
    free(budget->known);
    budget->known = NULL, budget->count = budget->capacity = 0, budget->last = NULL;
}
/* An earlier question's scan of the body, with those of the bodies it went
 * into: it costs what it would cost to scan them now, so that no answer
 * depends on what was asked before it. */
static bool known_again(const xdc_x86_image *image, uint64_t target, uint64_t segment, unsigned depth, scan_budget *budget, unsigned *steps)
{
    if (known_at(budget, target, segment, depth)) return true;
    const uint64_t key[4] = {target, segment, depth + budget->skip, budget->question};
    scan_record *const record = malloc(sizeof(*record));
    if (!record) return false;
    if (!xdc_x86_kept_scan(image->cache, image->code, key, record, sizeof(*record)) || (*steps += record->steps) >= budget->left || !know(budget, target, segment, depth, record)) {
        free(record);
        return false;
    }
    for (unsigned i = 0; i < record->children; i++)
        if (!known_again(image, record->child[i], record->child_segment[i], depth + 1, budget, steps)) return false;
    return true;
}
static uint64_t question(const xdc_x86_image *image)
{
    uint64_t h = mix(1, (uint64_t)image->mode << 5 | (uint64_t)image->saves << 4 | (uint64_t)image->eax_free << 3 | (uint64_t)image->sysv << 2 | (uint64_t)image->fastcall << 1 | image->dos_fp_emulator);
    h = mix(mix(h, image->size), image->address);
    h = mix(h, (uint64_t)image->edge_count << 1 | (image->valid != NULL));
    for (size_t i = 0; i < image->edge_count; i++) h = mix(mix(h, image->edges[i].from), image->edges[i].to);
    h = mix(h, image->site_count);
    for (size_t i = 0; i < image->site_count; i++) {
        const xxdecompiler_source_indirect_call *const s = image->sites + i;
        uint64_t words[sizeof(s->return_type) / 8 + 1] = {0};
        memcpy(words, &s->return_type, sizeof(s->return_type));
        h = mix(mix(h, s->address), (uint64_t)s->stack_pop << 1 | s->stack_unproven);
        for (size_t k = 0; k < sizeof(words) / sizeof(*words); k++) h = mix(h, words[k]);
        for (size_t k = 0; image->site_reads && k < s->parameter_count; k++) h = mix(h, (uint64_t)s->parameters[k].register_index << 8 | (uint64_t)s->parameters[k].type.kind << 1 | s->parameters[k].unread);
    }
    for (size_t i = 0; i < image->callee_count; i++) {
        const xxdecompiler_source_callee *c = image->callees + i;
        if (image->handler_results) h = mix(mix(h, c->address), (uint64_t)c->imported << 1 | c->does_not_return);
        if ((c->imported || image->handler_results) && !c->infer_prototype && !c->return_type.type_ref) {
            h = mix(mix(h, c->address), (uint64_t)c->return_type.kind << 2 | (uint64_t)c->xmm_result << 1 | c->return_type.is_pointer);
            if (image->mode == 16) h = mix(h, c->stack_pop);
        }
    }
    h = mix(h, image->site_reads);
    h = mix(h, image->dest_count);
    for (size_t i = 0; i < image->dest_count; i++) h = mix(mix(mix(h, image->dests[i].address), image->dests[i].target), (uint64_t)image->dests[i].kind);
    h = mix(h, image->tail_count);
    for (size_t i = 0; i < image->tail_count; i++) h = mix(mix(h, image->tails[i].address), (uint64_t)image->tails[i].kind);
    return h;
}
static bool scan_body_from(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out, uint64_t site, scan_state *at_site, const uint64_t *active, unsigned depth,
                           scan_budget *budget, const scan_state *initial)
{
    if (!depth) budget->question = image->cache ? question(image) : 0;
    const uint64_t key[4] = {target, image->segment, depth + budget->skip, budget->question};
    if (out) *out = (xdc_x86_callee_contract){0};
    if (target < image->address || target - image->address >= image->size) return true;
    budget->last = NULL;
    if (out && !site && !initial && !image->saves && microsoft_copy(image, target)) {
        *out = (xdc_x86_callee_contract){.complete = true, .effects_known = true, .returns = true, .stack_pop_known = true, .stack_slots = 3, .integer_slots = 7, .result_bits = 32, .result_made = true};
        out->stack_bits[0] = out->stack_bits[1] = out->stack_bits[2] = 32;
        out->gpr_written = 7, out->xmm_written = 0xff;
        return true;
    }
    const bool keeps = out && !site && !initial && depth;
    if (keeps && !known_at(budget, target, image->segment, depth)) {
        const unsigned count = budget->count;
        unsigned steps = 0;
        if (known_again(image, target, image->segment, depth, budget, &steps)) budget->left -= steps;
        else
            while (budget->count > count) free(budget->known[--budget->count].record);
    }
    const scan_record *const found = keeps ? known_at(budget, target, image->segment, depth) : NULL;
    bool free_of = found != NULL;
    for (unsigned i = 0; free_of && i < depth; i++) free_of = !looked_for(found, active[i]);
    if (free_of) {
        budget->last = found;
        *out = found->contract;
        return true;
    }
    /* What is known holds elsewhere; here it takes another look, and what
     * comes of that depends on what is being read. */
    scan_record *record = keeps && !found && budget->count < 4096 ? calloc(1, sizeof(*record)) : NULL;
    scan s = {0};
    s.image = image;
    s.out = out;
    s.site = site;
    s.at_site = at_site;
    s.depth = depth;
    s.budget = budget;
    s.record = record;
    for (unsigned i = 0; i < depth; i++) s.active[i] = active[i];
    s.active[depth] = target;
    /* The body may continue before its entry (a rotated loop); the window
     * reaches a little back and mostly ahead. */
    size_t offset = (size_t)(target - image->address), back = offset < 4096 ? offset : 4096;
    s.far_body = image->mode == 16 && returns_far(image, target);
    s.base = target - back;
    s.entry = target;
    s.span = image->size - offset < CALLEE_SPAN ? image->size - offset + back : CALLEE_SPAN + back;
    s.capacity = s.span + (image->mode == 64 && s.span < image->size ? COLD_SPAN : 0);
    xdc_x86_scan_room room;
    bool ok = xdc_x86_scan_take(image->cache, s.capacity, sizeof(*s.states), &room);
    if (ok) {
        s.states = room.states;
        s.queue = room.queue;
        s.queued = room.marks;
        s.touched = room.touched;
        if (out) out->complete = true;
        s.fresh = 7;
        scan_state entry = {0};
        entry.fresh = 2; /* XMM0 as it came goes with either. */
        entry.frame = entry.base = DEPTH_UNKNOWN;
        if (initial) entry = *initial;
        enqueue(&s, target + (initial ? 0 : xdc_x86_stack_check(image, target)), &entry);
        while (ok && s.head != s.tail) {
            if (!budget->left) {
                /* Watcom: what the body's prologue saves comes back all the same, and is no argument. */
                if (out) out->complete = false, out->path_lost = out->stack_open = true, out->open_gpr = ~s.prologue, out->gpr_changed = ~s.prologue;
                break;
            }
            --budget->left;
            if (s.record) s.record->steps++;
            uint32_t at = s.queue[s.head];
            s.head = (s.head + 1) % (s.capacity + 1);
            s.queued[at] = 0;
            ok = step(&s, at);
        }
        /* A function with "..." walks from a home slot to the words after it,
         * so it stores every register from there on. Without that the slot
         * holds a variable, or an argument whose address is taken. */
        if (out) out->home_address = s.home_address;
        for (unsigned i = 0; out && i < 4; i++)
            if ((s.home_address >> i & 1) && (s.homed | ((1u << i) - 1)) == 0xf) out->frame_address = s.partial = true;
        if (out && out->stack_stored) out->stack_stored = !out->stack_open, out->stack_open = true;
        if (out) out->effects_known = out->complete, out->complete = out->complete && !s.partial;
        /* Tiny C spills a full qword even for float. Keep the low-word
         * interpretation only for exclusively scalar single reads. */
        for (unsigned i = 0; out && i < 4; i++)
            if ((s.xmm_home >> i & 1) && (!out->complete || !(s.home_single >> i & 1) || (s.home_other >> i & 1)) && out->xmm_bits[i] < 64)
                out->xmm_bits[i] = 64;
        for (unsigned i = 0; out && i < 16; i++)
            if (s.other_use[i]) out->home_only[i] = false;
        if (out) out->saved &= ~out->gpr_written;
        for (unsigned i = 0; out && i < 16; i++)
            if (s.bitwise[i] && !out->xmm_bits[i]) out->xmm_bits[i] = 128;
        if (out && out->returns) {
            /* An argument in EAX may be the result as it stands; without such
             * an argument, a path that leaves EAX alone returns nothing. */
            const bool missing = s.missing[0];
            if (s.argument_kept && !out->gpr_bits[0]) s.missing[0] = true;
            if (image->mode != 64 && image->saves) {
                /* Every register that is neither argument nor result comes
                 * back as it was: a changed EAX is a result unless it took an
                 * argument (and also then where that was moved out of its
                 * way), a changed EDX its high half. */
                if (s.value_used && (!out->gpr_bits[0] || s.moved) && !s.missing[0]) s.value[0] = true, s.widest[0] = image->mode;
                if (s.argument_kept && !s.missing[0] && out->complete && !out->gpr_bits[2] && (out->gpr_written >> 2 & 1) && s.value[1] && !s.missing[1]) s.value[0] = true, s.widest[0] = image->mode;
            }
            if (image->mode != 64 && image->saves && s.high_half && out->complete && !missing && !(out->saved & 5)) {
                /* An upper half was computed for the caller: the other paths
                 * hand back the pair as it came or theirs in the same place. */
                s.value[0] = s.value[1] = true, s.missing[0] = s.missing[1] = false, s.widest[0] = image->mode;
                out->gpr_bits[2] = image->mode;
                if (s.argument_kept) out->gpr_bits[0] = image->mode;
            }
            if (s.value[0] && !s.missing[0]) out->result_bits = s.widest[0];
            out->upper_zero = image->mode == 64 && !s.upper_kept && !out->path_lost && !out->unread;
            out->result_fresh = s.fresh;
            out->result_made = image->mode == 32 && out->complete && s.value[0] && !s.missing[0] && !s.argument_kept && !s.value_used;
            out->half_result = image->mode == 32 && s.open_pair && s.known_pair && !s.one_word && out->result_bits;
            if (image->mode == 32 && out->result_bits && s.value[1] && !s.missing[1]) out->result_bits = 64;
            out->signed_pair = out->result_bits == 64 && s.popped_high > 0 && s.popped_high == s.signed_high;
            /* The high word was compared on its way: it still is one where some
             * return leaves an EDX nothing read, or every one the word above
             * the low one's. */
            if (image->mode == 32 && !image->saves && out->result_bits == 32 && !s.missing[1] && !out->gpr_bits[2] && (s.high_fresh || !s.unpaired)) out->result_bits = 64;
            /* x64: the same for XMM0, where the body reads that argument in
             * the width the other returns leave (a loop that may not run). */
            if (s.float_kept && (out->xmm_bits[0] != s.widest[2] || !s.value[2])) s.missing[2] = true;
            if (image->mode == 64 && s.value[2] && !s.missing[2]) out->float_beside = s.widest[2];
            /* A floating value nothing reads is the result; RAX then holds what
             * was stored, or what a call left. */
            if (image->mode == 64 && out->result_bits && out->float_beside && (s.fresh & 3) == 2) out->result_bits = 0;
            if (image->mode == 64 && !out->result_bits && out->float_beside) out->float_bits = out->float_beside;
            /* Every return leaves in RAX the argument a MOV put there for it,
             * even where the body then used that copy as an address. */
            if (image->mode == 64 && !out->result_bits && !out->float_bits && out->returns && !s.copyless) out->result_bits = 64;
            /* Watcom can copy the high word to another register for a
             * post-increment while returning the original adjacent words. */
            if (image->mode == 16 && out->result_bits)
                out->result_bits = !s.missing[1] && (s.value[1] || (image->saves && !s.unpaired) || (s.weak_high && real_result_used(image, target, 32))) ? 32 : 16;
            if (image->mode == 16 && image->saves && out->complete && out->result_bits == 16 && s.widest[0] == 8 &&
                !s.argument_kept && !s.value_used && real_result_used(image, target, 8))
                out->result_bits = 8;
            /* A return that surely leaves nothing: there is no result at all.
             * Unless another one has a value made for it: then the first may
             * be on a way never taken (the exits of an unrolled loop). */
            out->no_result = s.nothing && !s.computed && !out->result_bits && !out->float_bits && !out->x87_result;
            if (s.nothing || out->result_bits || out->float_bits || out->x87_result) out->result_unsure = false;
        }
        for (size_t i = 0; i < s.touched_count; i++) s.states[s.touched[i]].seen = false, s.queued[s.touched[i]] = 0;
        xdc_x86_scan_give(image->cache, &room, true);
    }
    budget->last = NULL;
    if (s.record && ok && !out->cut && budget->left) {
        record->contract = *out;
        xdc_x86_keep_scan(image->cache, image->code, key, record, sizeof(*record));
        if (know(budget, target, image->segment, depth, record)) {
            budget->last = record;
            return true;
        }
    }
    free(record);
    return ok;
}
/* One function on its own. In programs that call back into themselves
 * everywhere the full depth costs more than one question may; then calls are
 * followed less far, and what they may take stays open as it does behind the
 * full depth. */
static bool scan_alone(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out)
{
    bool ok = true;
    const uint64_t key[4] = {target, image->segment, CALLEE_DEPTH_LIMIT + 1, image->cache ? question(image) : 0};
    scan_record *const record = image->cache && out ? calloc(1, sizeof(*record)) : NULL;
    if (record && xdc_x86_kept_scan(image->cache, image->code, key, record, sizeof(*record))) {
        *out = record->contract;
        free(record);
        return true;
    }
    for (unsigned skip = 0; ok && skip + 1 < CALLEE_DEPTH_LIMIT; skip++) {
        scan_budget budget = {CALLEE_STEP_LIMIT, 0, 0, skip, NULL};
        ok = scan_body(image, target, out, 0, NULL, NULL, 0, &budget);
        forget(&budget);
        if (budget.left || image->mode == 16) break;
    }
    if (ok && record) record->contract = *out, xdc_x86_keep_scan(image->cache, image->code, key, record, sizeof(*record));
    free(record);
    return ok;
}
/* x86-32: which of EAX, ECX and EDX, as `target` gets them, some body reads that
 * it or its callees reach with the register untouched, however deep. The
 * scan above stops at a depth, and what a function only hands on it would
 * miss there. `open`: what a call nobody can follow may read. */
static bool passed_down(const xdc_x86_image *image, uint64_t target, uint32_t wanted, uint32_t *read, uint32_t *open)
{
    enum { MOST = 1024 };
    typedef struct waiting {
        uint64_t target;
        uint32_t mask, done;
    } waiting;
    waiting *const list = malloc(MOST * sizeof(*list));
    scan_record *const record = malloc(sizeof(*record));
    const uint64_t asked = image->cache ? question(image) : 0;
    unsigned count = 1;
    bool ok = list && record, more = ok;
    *read = *open = 0;
    if (ok) list[0] = (waiting){target, wanted, 0};
    while (ok && more) {
        more = false;
        for (unsigned i = 0; ok && i < count; i++) {
            const uint32_t mask = list[i].mask & ~list[i].done & ~*read;
            if (!mask) continue;
            more = true;
            list[i].done |= mask;
            const uint64_t key[4] = {list[i].target, image->segment, CALLEE_DEPTH_LIMIT + 2, asked};
            if (!xdc_x86_kept_scan(image->cache, image->code, key, record, sizeof(*record))) {
                memset(record, 0, sizeof(*record));
                scan_budget budget = {CALLEE_STEP_LIMIT, 0, 0, CALLEE_DEPTH_LIMIT - 1, NULL};
                budget.calls = record;
                ok = scan_body(image, list[i].target, &record->contract, 0, NULL, NULL, 0, &budget);
                forget(&budget);
                if (!ok) break;
                xdc_x86_keep_scan(image->cache, image->code, key, record, sizeof(*record));
            }
            for (unsigned r = 0; r < 3; r++)
                if ((mask >> r & 1) && record->contract.gpr_bits[r]) *read |= UINT32_C(1) << r;
            *open |= mask & record->contract.open_gpr;
            for (unsigned k = 0; k < record->children; k++) {
                const uint32_t on = mask & (uint32_t)record->child_segment[k];
                unsigned at = 0;
                if (!on) continue;
                while (at < count && list[at].target != record->child[k]) at++;
                if (at == MOST) *open |= on;
                else if (at == count) list[count++] = (waiting){record->child[k], on, 0};
                else list[at].mask |= on;
            }
        }
    }
    free(list);
    free(record);
    return ok;
}
bool xdc_x86_callee_scan(const xdc_x86_image *image, uint64_t target, xdc_x86_callee_contract *out)
{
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
        return scan_alone(&body, target, out);
    }
    bool ok = scan_alone(image, target, out);
    if (ok && out && image->mode == 32 && !image->saves && !out->complete) {
        uint32_t wanted = 0, read, open;
        for (unsigned r = 0; r < 3; r++)
            if ((out->open_gpr >> r & 1) && !out->gpr_bits[r]) wanted |= UINT32_C(1) << r;
        if (wanted) {
            if (!passed_down(image, target, wanted, &read, &open)) return false;
            for (unsigned r = 0; r < 3; r++) {
                if (read >> r & 1) out->gpr_bits[r] = 32, out->firm_gpr |= UINT32_C(1) << r;
                else if ((wanted & ~open) >> r & 1) out->open_gpr &= ~(UINT32_C(1) << r);
            }
        }
    }
    /* The result of a call too deep to be read from here: that body, read for itself. */
    for (unsigned step = 0; ok && out && out->result_unsure && out->unsure_call != UINT64_MAX && step < 8; step++) {
        xdc_x86_callee_contract last = {0};
        ok = scan_alone(image, out->unsure_call, &last);
        if (!ok || !last.returns) break;
        if (last.result_unsure) {
            out->unsure_call = last.unsure_call;
            continue;
        }
        /* Its place on the x87 stack only a jump to it leaves as it is. */
        if (last.x87_result && !out->tail_unknown) break;
        if (last.x87_result) out->x87_result = 1, out->x87_unknown = last.x87_unknown;
        out->result_bits = last.result_bits;
        out->float_bits = last.float_bits;
        out->result_unsure = false;
    }
    return ok;
}
/* xdc_x86_words_at: bit k of `words`: [ESP + 4k] may be an argument of the next call. */
typedef struct words_state {
    uint32_t words, written; /* written: registers that no longer hold what the function got. */
    uint32_t doubles; /* A pair of words written as one floating value on every path. */
    unsigned char top; /* The register that holds ESP's value as well (Clang without optimization), plus one. */
    bool reached, lost;
} words_state;
/* What the walks of the two functions below have met, by byte offset. */
typedef struct words_walk {
    const xdc_x86_image *image;
    uint64_t entry, size;
    const words_state *states; /* x86-32 */
    const uint32_t *marks;     /* x64: bit 31. */
} words_walk;
static bool words_met(const void *user, uint64_t address, cdisasm_instruction *d)
{
    const words_walk *const w = (const words_walk *)user;
    const uint64_t at = address - w->entry;
    return at < w->size && (w->states ? w->states[at].reached : w->marks[at] >> 31) && xdc_x86_decode_at(w->image, address, d) != 0;
}
/* Express stores through a saved RSP relative to the current top of the
 * stack. Keep the relation only along a straight line. MSVC /O1 saves RSP
 * before the pushes and frame allocation, Clang may copy it after them. */
void xdc_x64_stack_aliases(xdc_x64_stack_copies *copies, cdisasm_instruction *d)
{
    unsigned bits;
    if (copies->next != d->address || (d->opcode_groups & (CDISASM_GROUP_JUMP | CDISASM_GROUP_CALL | CDISASM_GROUP_RETURN)))
        copies->valid = 0;
    copies->next = d->address + d->opcode_size;
    for (unsigned i = 0; i < d->operand_count; ++i) {
        cdisasm_opcode *o = d->opcode + i;
        if (o->type != CDISASM_OPERAND_MEMORY || !(o->access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
        const int base = gpr_index(o->base_reg, &bits);
        if (base < 0 || bits != 64 || !(copies->valid >> base & 1)) continue;
        o->base_reg = CDISASM_X86_REG_RSP;
        o->imm += copies->offset[base];
    }
    const cdisasm_opcode *p = d->opcode;
    int64_t change = 0;
    if (d->name_id == CDISASM_X86_NAME_PUSH) change = 8;
    if (d->name_id == CDISASM_X86_NAME_POP) change = -8;
    for (unsigned i = 0; i < d->operand_count; ++i) {
        if (p[i].type != CDISASM_OPERAND_REGISTER || !(p[i].access & CDISASM_OPERAND_ACCESS_WRITE)) continue;
        const int reg = gpr_index(p[i].reg, &bits);
        if (reg < 0) continue;
        copies->valid &= ~(1u << reg);
        if (reg == 4) {
            if (bits == 64 && !i && (d->name_id == CDISASM_X86_NAME_SUB || d->name_id == CDISASM_X86_NAME_ADD) &&
                d->operand_count == 2 && p[1].type == CDISASM_OPERAND_IMMEDIATE)
                change = (d->name_id == CDISASM_X86_NAME_SUB ? 1 : -1) * (int64_t)(int32_t)p[1].imm;
            else copies->valid = 0;
        } else if (bits == 64 && !i && d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 &&
                   p[1].type == CDISASM_OPERAND_REGISTER && p[1].reg == CDISASM_X86_REG_RSP) {
            copies->valid |= 1u << reg;
            copies->offset[reg] = 0;
        }
    }
    for (unsigned i = 0; change && i < 16; ++i)
        if (copies->valid >> i & 1) copies->offset[i] += change;
}
bool xdc_x64_words_at(const xdc_x86_image *image, uint64_t entry, uint64_t size, uint64_t target, const uint64_t *call_returns, size_t call_return_count, xdc_x64_site_words *sites,
                      size_t capacity, size_t *count, const char **problem)
{
    /* in[i]: bit 31 the instruction at i is reached, bit 30 behind some call,
     * bits 0..14 and 15..29 the 4- and 8-byte arguments respectively. */
    xdc_x64_stack_copies copies = {0};
    const uint32_t reached = UINT32_C(1) << 31, called = UINT32_C(1) << 30, words = called - 1;
    uint32_t *in, *work;
    uint8_t *waits; /* In the list already. */
    size_t depth = 0;
    uint64_t frame = 0; /* Above it are the saved registers and the return address. */
    *count = 0;
    if (entry < image->address || entry - image->address >= image->size || size > image->size - (entry - image->address) || !size || size > UINT32_C(0x1000000)) {
        *problem = "variadic callee";
        return true;
    }
    in = (uint32_t *)calloc((size_t)size, sizeof(*in));
    work = (uint32_t *)malloc((size_t)size * sizeof(*work));
    waits = (uint8_t *)calloc((size_t)size, 1);
    if (!in || !work || !waits) {
        free(in);
        free(work);
        free(waits);
        return false;
    }
    in[0] = reached, work[depth++] = 0;
    while (depth && !*problem) {
        const uint32_t at = work[--depth];
        waits[at] = 0;
        uint32_t state = in[at];
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, entry + at, &d);
        uint64_t to[2], destination = 0;
        unsigned ways = 0, bits;
        xdc_x86_switch table = {0};
        bool direct;
        if (!length) continue;
        xdc_x64_stack_aliases(&copies, &d);
        direct = direct_target(&d, &destination);
        to[ways++] = entry + at + length;
        if (d.name_id == CDISASM_X86_NAME_CALL) state = (state & ~words) | called;
        else if (d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) ways = 0;
        else if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            if (!direct) {
                const words_walk walk = {image, entry, size, NULL, in};
                if (!xdc_x86_switch_at(image->cache, 64, &d, entry, entry + size, words_met, &walk, &table)) *problem = "variadic callee"; /* Some way to a call is missing. */
            }
            if (d.name_id == CDISASM_X86_NAME_JMP) ways = 0;
            if (direct) to[ways++] = destination;
            for (size_t i = 0; i < call_return_count && destination == target; ++i)
                if (call_returns[i] == entry + at) *problem = "variadic callee";
        } else {
            const int first = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[0].reg, &bits) : -1;
            /* What was stored before the frame was made lies above it. */
            const int64_t by = first == 4 && d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE
                                   ? (d.name_id == CDISASM_X86_NAME_SUB ? 1 : d.name_id == CDISASM_X86_NAME_ADD ? -1 : 0) * (int64_t)(int32_t)(uint32_t)d.opcode[1].imm : 0;
            if (by > 0) { /* GCC writes 128 bytes as ADD RSP, -128. */
                state &= ~words;
                if ((uint64_t)by > frame) frame = (uint64_t)by;
            }
            /* RSP moves below the frame. */
            if ((state & called) && (d.name_id == CDISASM_X86_NAME_PUSH || by > 0 || (first == 4 && d.name_id == CDISASM_X86_NAME_SUB && !by))) *problem = "variadic callee";
            for (unsigned k = 0; k < d.operand_count; ++k) {
                const cdisasm_opcode *const o = d.opcode + k;
                if (o->type != CDISASM_OPERAND_MEMORY || !(o->access & CDISASM_OPERAND_ACCESS_WRITE) || (o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) || gpr_index(o->base_reg, &bits) != 4) continue;
                if (o->index_reg) *problem = "variadic callee";
                if (o->imm < 32 || o->imm >= 32 + 15 * 8) continue;
                const unsigned slot = (unsigned)(o->imm - 32) / 8;
                /* A partial slot has no established scalar width. Mark both
                 * bits so the call is declined if it reaches this slot. */
                if ((o->imm & 7) || (o->size != 4 && o->size != 8)) state |= UINT32_C(0x8001) << slot;
                else {
                    state &= ~(UINT32_C(0x8001) << slot);
                    state |= UINT32_C(1) << (slot + (o->size == 4 ? 0 : 15));
                }
            }
        }
        for (unsigned k = 0; k < ways + table.count; ++k) {
            size_t next;
            uint64_t goal = k < ways ? to[k] : 0;
            if (k >= ways) xdc_x86_switch_case(image->cache, &table, k - ways, &goal);
            if (goal < entry || goal - entry >= size) continue;
            next = (size_t)(goal - entry);
            if ((in[next] | state) == in[next]) continue;
            /* There is one place in the list for each. */
            in[next] |= state;
            if (!waits[next]) waits[next] = 1, work[depth++] = (uint32_t)next;
        }
    }
    free(waits);
    for (size_t at = 0; at < size && !*problem; ++at) {
        cdisasm_instruction d;
        uint64_t destination = 0;
        unsigned n = 0;
        if (!(in[at] & reached) || !xdc_x86_decode_at(image, entry + at, &d) || d.name_id != CDISASM_X86_NAME_CALL || !direct_target(&d, &destination) || destination != target) continue;
        const uint32_t small = in[at] & 0x7fff, wide = (in[at] >> 15) & 0x7fff;
        while (n < 15 && ((small | wide) >> n & 1) && 32 + 8 * ((uint64_t)n + 1) <= frame) ++n;
        if (*count == capacity || n > 11 || ((small & wide) & ((1u << n) - 1))) *problem = "variadic callee";
        else sites[(*count)++] = (xdc_x64_site_words){entry + at, n, 0, small};
    }
    free(in);
    free(work);
    return true;
}
/* What a call at this place takes off the stack (*pop) and the words from the
 * top that are surely its arguments. False: not known. */
static bool call_takes(const xdc_x86_image *image, const cdisasm_instruction *d, uint64_t next, unsigned *pop, unsigned *taken, bool *returns)
{
    uint64_t destination;
    *pop = *taken = 0;
    *returns = true;
    if (direct_target(d, &destination)) {
        xdc_x86_callee_contract body;
        if (!xdc_x86_callee_scan(image, destination, &body)) return false;
        *taken = body.stack_slots;
        if (body.frame_address) *taken = body.variable_slot > 1 ? body.variable_slot - 1 : 1;
        if (!body.returns && body.complete) *returns = false;
        if (body.returns && body.stack_pop_known) {
            *pop = body.stack_pop;
            return true;
        }
        if (!*returns) return true;
    }
    /* The caller takes the arguments off itself. */
    cdisasm_instruction after;
    unsigned bits;
    if (xdc_x86_decode_at(image, next, &after) && after.name_id == CDISASM_X86_NAME_POP && after.opcode[0].type == CDISASM_OPERAND_REGISTER && gpr_index(after.opcode[0].reg, &bits) == 1) return true;
    return xdc_x86_decode_at(image, next, &after) && after.name_id == CDISASM_X86_NAME_ADD && after.operand_count == 2 && after.opcode[0].type == CDISASM_OPERAND_REGISTER &&
           gpr_index(after.opcode[0].reg, &bits) == 4 && after.opcode[1].type == CDISASM_OPERAND_IMMEDIATE;
}
bool xdc_x86_words_at(const xdc_x86_image *image, uint64_t start, uint64_t base, uint64_t size, uint64_t target, const uint64_t *call_returns, size_t call_return_count, const uint64_t *room, unsigned room_count,
                      xdc_x64_site_words *sites, size_t capacity, size_t *count, const char **problem)
{
    words_state *in;
    uint32_t *work;
    unsigned char *queued;
    size_t depth = 0;
    *count = 0;
    if (start < base || start - base >= size || base < image->address || base - image->address >= image->size || size > image->size - (base - image->address) || !size || size > UINT32_C(0x1000000)) {
        *problem = "variadic callee";
        return true;
    }
    in = (words_state *)calloc((size_t)size, sizeof(*in));
    work = (uint32_t *)malloc((size_t)size * sizeof(*work));
    queued = (unsigned char *)calloc((size_t)size, 1);
    if (!in || !work || !queued) {
        free(in), free(work), free(queued);
        return false;
    }
    /* A jump to a shared suffix may go below the entry. Only the
     * caller's own entry has an empty argument stack. */
    const uint32_t first_offset = (uint32_t)(start - base);
    in[first_offset].reached = true, work[depth++] = first_offset, queued[first_offset] = 1;
    while (depth && !*problem) {
        const uint32_t at = work[--depth];
        words_state state = in[at];
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(image, base + at, &d);
        const uint64_t next = base + at + length;
        uint64_t to[2], destination = 0;
        unsigned ways = 0, bits;
        xdc_x86_switch table = {0};
        queued[at] = 0;
        if (!length) continue;
        const bool direct = direct_target(&d, &destination);
        to[ways++] = next;
        if (d.name_id == CDISASM_X86_NAME_CALL) {
            unsigned pop, taken;
            bool returns;
            if (!call_takes(image, &d, next, &pop, &taken, &returns)) state.lost = true;
            else if (!returns) ways = 0;
            else {
                state.words &= taken >= 32 ? 0 : ~((UINT32_C(1) << taken) - 1);
                state.words = pop / 4 >= 32 ? 0 : state.words >> pop / 4;
            }
            state.written |= 7;
            state.top = 0;
            state.doubles = 0;
        } else if (d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2) ways = 0;
        else if (d.opcode_groups & CDISASM_GROUP_JUMP) {
            if (!direct) {
                const words_walk walk = {image, base, size, in, NULL};
                if (!xdc_x86_switch_at(image->cache, 32, &d, base, base + size, words_met, &walk, &table)) *problem = "variadic callee"; /* Some way to a call is missing. */
            }
            if (d.name_id == CDISASM_X86_NAME_JMP) ways = 0;
            if (direct) to[ways++] = destination;
            for (size_t i = 0; i < call_return_count && destination == target; ++i)
                if (call_returns[i] == base + at) *problem = "variadic callee";
        } else {
            const int first = d.operand_count && d.opcode[0].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[0].reg, &bits) : -1;
            const int second = d.operand_count > 1 && d.opcode[1].type == CDISASM_OPERAND_REGISTER ? gpr_index(d.opcode[1].reg, &bits) : -1;
            const bool constant = d.operand_count == 2 && d.opcode[1].type == CDISASM_OPERAND_IMMEDIATE && !(d.opcode[1].imm & 3);
            if (d.name_id == CDISASM_X86_NAME_PUSH) {
                /* One of EBX, EBP, ESI and EDI as the function got it is saved,
                 * not passed; Watcom's EBX is an argument. */
                bool passed = !(first >= (image->saves ? 5 : 3) && !(state.written >> first & 1));
                for (unsigned i = 0; i < room_count; ++i) passed = passed && room[i] != d.address;
                state.words = state.words << 1 | passed;
                state.doubles <<= 1;
            } else if (d.name_id == CDISASM_X86_NAME_POP) state.words >>= 1, state.doubles >>= 1;
            else if (d.name_id == CDISASM_X86_NAME_LEAVE) state.words = state.doubles = 0;
            else if (first == 4) {
                if (constant && (d.name_id == CDISASM_X86_NAME_ADD || d.name_id == CDISASM_X86_NAME_SUB)) {
                    /* Borland allocates a double with ADD ESP,-8. Normalize
                     * the signed displacement before shifting the slot maps. */
                    const int64_t delta = (int32_t)d.opcode[1].imm;
                    const int64_t slots = (d.name_id == CDISASM_X86_NAME_ADD ? delta : -delta) / 4;
                    if (slots >= 32 || slots <= -32) state.words = state.doubles = 0;
                    else if (slots >= 0) state.words >>= slots, state.doubles >>= slots;
                    else state.words <<= -slots, state.doubles <<= -slots;
                } else if ((d.name_id == CDISASM_X86_NAME_MOV && second == 5) || (d.name_id == CDISASM_X86_NAME_LEA && gpr_index(d.opcode[1].base_reg, &bits) == 5) || d.name_id == CDISASM_X86_NAME_AND) state.words = state.doubles = 0;
                else if (d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST) state.lost = true;
            }
            /* A second name for ESP: what is written through it does not show. */
            else if (second == 4 && first != 5 && d.name_id == CDISASM_X86_NAME_MOV) {
                if (first < 0) state.lost = true;
            }
            if (d.name_id == CDISASM_X86_NAME_PUSH || d.name_id == CDISASM_X86_NAME_POP || d.name_id == CDISASM_X86_NAME_LEAVE || first == 4) state.top = 0;
            for (unsigned k = 0; k < d.operand_count; ++k) {
                const cdisasm_opcode *const o = d.opcode + k;
                if (o->type == CDISASM_OPERAND_REGISTER && (o->access & CDISASM_OPERAND_ACCESS_WRITE) && gpr_index(o->reg, &bits) >= 0 && !(d.name_id == CDISASM_X86_NAME_MOV && first == second)) state.written |= UINT32_C(1) << (gpr_index(o->reg, &bits) & 15);
                if (d.name_id == CDISASM_X86_NAME_PUSH || o->type != CDISASM_OPERAND_MEMORY || !(o->access & CDISASM_OPERAND_ACCESS_WRITE) || (o->flags & CDISASM_OPERAND_FLAG_ADDRESS_ONLY) ||
                    (gpr_index(o->base_reg, &bits) != 4 && !(state.top && gpr_index(o->base_reg, &bits) == (int)state.top - 1))) continue;
                if (o->index_reg) state.lost = true;
                for (int64_t byte = (int32_t)o->imm; byte < (int64_t)(int32_t)o->imm + (int64_t)o->size; ++byte)
                    if (byte >= 0 && byte < 32 * 4) {
                        const uint32_t bit = UINT32_C(1) << (byte / 4);
                        state.words |= bit;
                        state.doubles &= ~(bit | (bit >> 1));
                    }
                if (!(o->imm & 3) && o->imm < 31 * 4 && o->size == 8 &&
                    (d.name_id == CDISASM_X86_NAME_MOVSD || d.name_id == CDISASM_X86_NAME_FSTP || d.name_id == CDISASM_X86_NAME_FST))
                    state.doubles |= UINT32_C(1) << (o->imm / 4);
            }
            /* What is computed from that copy, or stored somewhere, is lost. */
            for (unsigned k = 1; k < d.operand_count && state.top; ++k)
                if (d.name_id != CDISASM_X86_NAME_CMP && d.name_id != CDISASM_X86_NAME_TEST &&
                    ((d.opcode[k].type == CDISASM_OPERAND_REGISTER && gpr_index(d.opcode[k].reg, &bits) == (int)state.top - 1) ||
                     (d.name_id == CDISASM_X86_NAME_LEA && d.opcode[k].type == CDISASM_OPERAND_MEMORY && (gpr_index(d.opcode[k].base_reg, &bits) == (int)state.top - 1 || gpr_index(d.opcode[k].index_reg, &bits) == (int)state.top - 1))))
                    state.lost = true;
            if (state.top && first == (int)state.top - 1 && (d.opcode[0].access & CDISASM_OPERAND_ACCESS_WRITE)) {
                if (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_LEA) state.lost = true; /* ADD EAX, 4 */
                state.top = 0;
            }
            if (second == 4 && first >= 0 && first != 5 && first != 4 && d.name_id == CDISASM_X86_NAME_MOV) {
                if (state.top) state.lost = true;
                state.top = (unsigned char)(first + 1);
            }
        }
        for (unsigned k = 0; k < ways + table.count; ++k) {
            uint64_t goal = k < ways ? to[k] : 0;
            if (k >= ways) xdc_x86_switch_case(image->cache, &table, k - ways, &goal);
            if (goal < base || goal - base >= size) continue;
            const size_t there = (size_t)(goal - base);
            words_state *const old = in + there;
            if (old->reached && old->top != state.top) state.top = 0, state.lost = true;
            const uint32_t doubles = old->reached ? old->doubles & state.doubles : state.doubles;
            if (old->reached && old->doubles == doubles && (old->words | state.words) == old->words && (old->written | state.written) == old->written && old->lost >= state.lost && old->top == state.top) continue;
            old->top = state.top;
            old->doubles = doubles;
            old->reached = true, old->lost = old->lost || state.lost, old->words |= state.words, old->written |= state.written;
            if (!queued[there]) work[depth++] = (uint32_t)there, queued[there] = 1;
        }
    }
    for (size_t at = 0; at < size && !*problem; ++at) {
        cdisasm_instruction d;
        uint64_t destination = 0;
        unsigned n = 0;
        if (!in[at].reached || !xdc_x86_decode_at(image, base + at, &d) || d.name_id != CDISASM_X86_NAME_CALL || !direct_target(&d, &destination) || destination != target) continue;
        while (n < 32 && (in[at].words >> n & 1)) ++n;
        if (*count == capacity || n > 15 || !n || in[at].lost) *problem = "variadic callee";
        else sites[(*count)++] = (xdc_x64_site_words){base + at, n, in[at].doubles & ((1u << (n - 1)) - 1), 0};
    }
    free(in), free(work), free(queued);
    return true;
}
bool xdc_x86_written_before(const xdc_x86_image *image, uint64_t entry, uint64_t callee, unsigned gpr_bits[16], unsigned xmm_bits[16])
{
    scan_budget budget = {CALLEE_STEP_LIMIT, 0, 0, image->mode == 16 ? 0 : CALLEE_SITE_SKIP, NULL};
    scan_state at = {0};
    /* The nested scans are only wanted for what a call clobbers. */
    bool ok = scan_body(image, entry, NULL, callee, &at, NULL, 0, &budget);
    forget(&budget);
    for (unsigned i = 0; i < 16; i++) {
        /* Watcom: what an earlier call left in EDX, EBX or ECX is nothing to pass; a result comes in EAX. */
        if (image->saves && image->mode == 32 && i && i < 4 && (at.dead_gpr >> i & 1)) at.gpr[i] = 0;
        gpr_bits[i] = at.gpr[i] * 4u;
        xmm_bits[i] = at.xmm[i] * 4u;
    }
    return ok;
}
static bool leftovers_at(const xdc_x86_image *image, uint64_t entry, uint64_t site, unsigned skip, xdc_x86_leftovers *out)
{
    scan_budget budget = {CALLEE_STEP_LIMIT, 0, 0, skip, NULL};
    scan_state at = {0};
    xdc_x86_callee_contract contract;
    bool ok = scan_body(image, entry, &contract, site, &at, NULL, 0, &budget);
    forget(&budget);
    *out = (xdc_x86_leftovers){0};
    /* Paths, not effects, matter here: only a walk that ended early or met an
     * unknown jump may have missed a way to the site. */
    if (ok && at.seen && !contract.path_lost) *out = (xdc_x86_leftovers){true, at.dead_gpr, at.dead_xmm};
    for (unsigned i = 0; out->complete && i < 8; i++)
        if (!at.xmm[i] && !(at.dead_xmm >> i & 1)) out->own_xmm |= UINT32_C(1) << i;
    if (out->complete) out->gpr_some = at.spent_gpr & ~at.own_gpr, out->gpr_own = at.own_gpr, out->gpr_left = at.spent_gpr;
    for (unsigned i = 0; out->complete && i < 16; i++)
        if (!at.gpr[i]) out->gpr_entry |= UINT32_C(1) << i;
    /* RDX, or EDX, is the second register of a result: what the body called
     * last left there may be half of what it returned. */
    if (at.second && (image->sysv || image->mode == 32)) out->gpr &= ~UINT32_C(4), out->gpr_some &= ~UINT32_C(4);
    out->second = at.second && image->mode == 32;
    out->high_junk = out->complete && (at.dead_gpr >> 2 & 1) && at.high_junk;
    /* Round a loop: every path from this call's own return back to it leaves a
     * register as the call left it. The second time round it holds nothing, and
     * an argument is put there before every execution of the call. */
    cdisasm_instruction d;
    const uint32_t length = ok && out->complete ? xdc_x86_decode_at(image, site, &d) : 0;
    if (length && d.name_id == CDISASM_X86_NAME_CALL) {
        scan_state after = {0}, again = {0};
        after.frame = after.base = after.depth = after.x87 = DEPTH_UNKNOWN;
        after.dead_gpr = image->mode == 16 ? UINT32_C(0xf) : image->sysv ? UINT32_C(0xfc7) : UINT32_C(0xf07);
        budget = (scan_budget){CALLEE_STEP_LIMIT, 0, 0, skip, NULL};
        ok = scan_body_from(image, site + length, &contract, site, &again, NULL, 0, &budget, &after);
        forget(&budget);
        if (ok && again.seen && !contract.path_lost) out->gpr_cycle = again.dead_gpr;
        /* But where the body puts something in RDX on the way in, each round may take it from the call before. */
        if (image->sysv || image->mode == 32) out->gpr_cycle &= ~(at.own_gpr & UINT32_C(4));
    }
    return ok;
}
/* Of the calls on the way only what every call does matters, and whether they
 * return. A call too deep to be read counts as one that does: a path more, and
 * no register dead that is not. In programs that call back into themselves
 * everywhere the full depth costs more than one question may. */
bool xdc_x86_leftovers_at(const xdc_x86_image *image, uint64_t entry, uint64_t site, xdc_x86_leftovers *out)
{
    static const unsigned skips[] = {CALLEE_SITE_SKIP, CALLEE_SITE_SKIP + 1, 0};
    for (unsigned i = image->mode == 16 ? 2 : 0; i < 3; i++) {
        if (!leftovers_at(image, entry, site, skips[i], out)) return false;
        if (out->complete) break;
    }
    return true;
}
unsigned xdc_x86_real_helper(const xdc_x86_image *image, uint64_t address);
static bool image_holds(const xdc_x86_image *image, size_t offset, const uint8_t *bytes, size_t size)
{
    if (offset > image->size || image->size - offset < size || memcmp(image->code + offset, bytes, size)) return false;
    for (size_t i = 0; image->valid && i < size; i++)
        if (!image->valid[offset + i]) return false;
    return true;
}
/* The C run-time libraries' conversion of ST0 to an integer, by its exact
 * bytes. The first three convert under a truncating control word and restore
 * the caller's; Microsoft's later one rounds to nearest and corrects the
 * result by the sign of what rounding added, which is the same truncation. */
static unsigned truncation_helper(const xdc_x86_image *image, size_t offset)
{
    static const uint8_t borland[] = {0x55, 0x8b, 0xec, 0x8d, 0x65, 0xf4, 0x9b, 0xd9, 0x7d, 0xfc, 0x9b, 0x8a, 0x45, 0xfd, 0x80, 0x4d, 0xfd, 0x0c, 0xd9, 0x6d,
                                        0xfc, 0xdf, 0x7d, 0xf4, 0x88, 0x45, 0xfd, 0xd9, 0x6d, 0xfc, 0x8b, 0x45, 0xf4, 0x8b, 0x55, 0xf8, 0x8b, 0xe5, 0x5d, 0xc3};
    static const uint8_t pelles[] = {0x83, 0xec, 0x0c, 0x9b, 0xd9, 0x7c, 0x24, 0x0a, 0x66, 0x8b, 0x44, 0x24, 0x0a, 0x80, 0xcc, 0x0c, 0x66, 0x89, 0x44, 0x24,
                                       0x08, 0xd9, 0x6c, 0x24, 0x08, 0xdf, 0x3c, 0x24, 0xd9, 0x6c, 0x24, 0x0a, 0x8b, 0x04, 0x24, 0x8b, 0x54, 0x24, 0x04, 0x83,
                                       0xc4, 0x0c, 0xc3};
    static const uint8_t microsoft[] = {0x55, 0x8b, 0xec, 0x83, 0xc4, 0xf4, 0x9b, 0xd9, 0x7d, 0xfe, 0x9b, 0x66, 0x8b, 0x45, 0xfe, 0x80, 0xcc, 0x0c, 0x66, 0x89,
                                          0x45, 0xfc, 0xd9, 0x6d, 0xfc, 0xdf, 0x7d, 0xf4, 0xd9, 0x6d, 0xfe, 0x8b, 0x45, 0xf4, 0x8b, 0x55, 0xf8, 0xc9, 0xc3};
    static const uint8_t rounding[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x20, 0x83, 0xe4, 0xf0, 0xd9, 0xc0, 0xd9, 0x54, 0x24, 0x18, 0xdf, 0x7c, 0x24, 0x10, 0xdf,
                                         0x6c, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x18, 0x8b, 0x44, 0x24, 0x10, 0x85, 0xc0, 0x74, 0x3c, 0xde, 0xe9, 0x85, 0xd2, 0x79,
                                         0x1e, 0xd9, 0x1c, 0x24, 0x8b, 0x0c, 0x24, 0x81, 0xf1, 0x00, 0x00, 0x00, 0x80, 0x81, 0xc1, 0xff, 0xff, 0xff, 0x7f, 0x83,
                                         0xd0, 0x00, 0x8b, 0x54, 0x24, 0x14, 0x83, 0xd2, 0x00, 0xeb, 0x2c, 0xd9, 0x1c, 0x24, 0x8b, 0x0c, 0x24, 0x81, 0xc1, 0xff,
                                         0xff, 0xff, 0x7f, 0x83, 0xd8, 0x00, 0x8b, 0x54, 0x24, 0x14, 0x83, 0xda, 0x00, 0xeb, 0x14, 0x8b, 0x54, 0x24, 0x14, 0xf7,
                                         0xc2, 0xff, 0xff, 0xff, 0x7f, 0x75, 0xb8, 0xd9, 0x5c, 0x24, 0x18, 0xd9, 0x5c, 0x24, 0x18, 0xc9, 0xc3};
    static const uint8_t scalar[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x83, 0xe4, 0xf8, 0xdd, 0x1c, 0x24, 0xf2, 0x0f, 0x2c, 0x04, 0x24, 0xc9, 0xc3};
    if (image_holds(image, offset, borland, sizeof(borland)) || image_holds(image, offset, pelles, sizeof(pelles)) || image_holds(image, offset, microsoft, sizeof(microsoft)))
        return XDC_X86_HELPER_FTOL_ECX;
    if (image_holds(image, offset, rounding, sizeof(rounding))) return XDC_X86_HELPER_FTOL;
    const uint8_t *at = image->code + offset;
    /* MSVC 19.44 __ftol2_sse. Check the FISTTP and software paths,
     * excluding the feature word and comparison operand relocations. */
    if (image->size - offset >= 124 && at[0] == 0x83 && at[1] == 0x3d) {
        uint64_t hash = UINT64_C(0xcbf29ce484222325);
        size_t i = 0;
        for (; i < 124 && (!image->valid || image->valid[offset + i]); i++) {
            const bool relocated = (i >= 2 && i < 6) || (i >= 0x71 && i < 0x75);
            hash = (hash ^ (relocated ? 0 : at[i])) * UINT64_C(0x100000001b3);
        }
        if (i == 124 && hash == UINT64_C(0xc944ba76bd752d9f)) return XDC_X86_HELPER_FTOL32;
    }
    /* MSVC 19.44 __dtol3. Match both the vector and scalar paths, ignoring
     * only the three relocated addresses (feature word and two FP constants). */
    if (image->size - offset >= 175 && at[0] == 0xf6 && at[1] == 0x05) {
        uint64_t hash = UINT64_C(0xcbf29ce484222325);
        size_t i = 0;
        for (; i < 175 && (!image->valid || image->valid[offset + i]); i++) {
            const bool relocated = (i >= 2 && i < 6) || (i >= 0x6c && i < 0x70) || (i >= 0xa3 && i < 0xa7);
            hash = (hash ^ (relocated ? 0 : at[i])) * UINT64_C(0x100000001b3);
        }
        if (i == 175 && hash == UINT64_C(0xc9e0d75035b84f00)) return XDC_X86_HELPER_DTOL3;
    }
    /* cmp [SSE2 present], 0; je rounding; CVTTSD2SI: the two agree on every
     * value an int holds. */
    if (image->size - offset < 9 + sizeof(scalar)) return 0;
    for (size_t i = 0; image->valid && i < 9; i++)
        if (!image->valid[offset + i]) return 0;
    if (at[0] == 0x83 && at[1] == 0x3d && !at[6] && at[7] == 0x74 && at[8] < 0x80 && image_holds(image, offset + 9, scalar, sizeof(scalar)) &&
        image_holds(image, offset + 9 + at[8], rounding, sizeof(rounding)))
        return XDC_X86_HELPER_FTOL32;
    return 0;
}
/* The 64-bit routines of Borland (__ll*), Digital Mars and Watcom, each known
 * by its size and the FNV-1a hash of all its bytes, those of the routines of
 * its own object it calls included (entry: where in them it starts). */
static unsigned wide_helper(const xdc_x86_image *image, size_t offset)
{
    static const struct {
        unsigned size, entry;
        uint32_t begins;
        uint64_t hash;
        unsigned helper;
    } known[] = {
        /* MSVC __alldvrm, including RET 16. */
        {223, 0, 0x33555657, UINT64_C(0x28294060b815c813), XDC_X86_HELPER32_SDIV | XDC_X86_HELPER32_STACK | XDC_X86_HELPER32_STACK_PAIR |
                                                          XDC_X86_HELPER32_REMAINDER | XDC_X86_HELPER32_REMAINDER_BC},
        {35, 0, 0x448b5052, UINT64_C(0xc224718eb17e57bf), XDC_X86_HELPER32_MUL | 0x0200 | XDC_X86_HELPER32_STACK}, /* __llmul */
        {73, 0, 0x57565355, UINT64_C(0x1635fd8c7f3378b5), XDC_X86_HELPER32_UDIV | 0x0200 | XDC_X86_HELPER32_STACK}, /* __lludiv */
        {120, 0, 0x57565355, UINT64_C(0x174761c6fb94b220), XDC_X86_HELPER32_SDIV | 0x0200 | XDC_X86_HELPER32_STACK}, /* __lldiv */
        {122, 0, 0x57565355, UINT64_C(0xba0289ee5a5b1d86), XDC_X86_HELPER32_SREM | 0x0200 | XDC_X86_HELPER32_STACK}, /* __llmod */
        {78, 0, 0x57565355, UINT64_C(0xc8c3d24358514993), XDC_X86_HELPER32_UREM | 0x0200 | XDC_X86_HELPER32_STACK}, /* __llumod */
        {28, 0, 0x7c20f980, UINT64_C(0xb1e09eb39c440390), XDC_X86_HELPER32_SHL}, /* __llshl */
        {28, 0, 0x7c20f980, UINT64_C(0xd852860438746700), XDC_X86_HELPER32_ASHR}, /* __llshr */
        {28, 0, 0x7c20f980, UINT64_C(0x109e8e638c0a5056), XDC_X86_HELPER32_LSHR}, /* __llushr */
        {219, 0, 0x840fc985, UINT64_C(0xf8ef3eba5a8478f2), XDC_X86_HELPER32_UDIV | XDC_X86_HELPER32_REMAINDER}, /* __ULDIV */
        {309, 220, 0x3379d285, UINT64_C(0x9e46c3a72f5155dd), XDC_X86_HELPER32_SDIV | XDC_X86_HELPER32_REMAINDER}, /* __LDIV */
        {28, 0, 0x0775d285, UINT64_C(0x7dde8773823ebc18), XDC_X86_HELPER32_MUL | 0x0200}, /* __I8M */
        {142, 0, 0x1a75c90b, UINT64_C(0x085f1c23760019d2), XDC_X86_HELPER32_UDIV | XDC_X86_HELPER32_REMAINDER}, /* __U8D */
        {227, 0, 0x1e78d20b, UINT64_C(0xa134feaaf0e11309), XDC_X86_HELPER32_SDIV | XDC_X86_HELPER32_REMAINDER}, /* __I8D */
        {26, 0, 0xe180cb8b, UINT64_C(0x6033ae852afbdb22), XDC_X86_HELPER32_SHL | 0x0200 | XDC_X86_HELPER32_COUNT_BL}, /* __I8LS */
        {26, 0, 0xe180cb8b, UINT64_C(0x1b83c5b64d840263), XDC_X86_HELPER32_LSHR | 0x0200 | XDC_X86_HELPER32_COUNT_BL}, /* __U8RS */
        {27, 0, 0xe180cb8b, UINT64_C(0x9fb0633e22affbe9), XDC_X86_HELPER32_ASHR | 0x0200 | XDC_X86_HELPER32_COUNT_BL}, /* __I8RS */
        {28, 0, 0x0775d285, UINT64_C(0xa40d1c240ef15db7), XDC_X86_HELPER32_MUL | 0x0200}, /* __I8M, 11.0 */
        {142, 0, 0x1a75c909, UINT64_C(0x6e8918827b62a398), XDC_X86_HELPER32_UDIV | XDC_X86_HELPER32_REMAINDER}, /* __U8D, 11.0 */
        {227, 0, 0x1e78d209, UINT64_C(0x60499a8f1666a921), XDC_X86_HELPER32_SDIV | XDC_X86_HELPER32_REMAINDER}, /* __I8D, 11.0 */
        {28, 0, 0xf63fe383, UINT64_C(0xbe0152c1da808678), XDC_X86_HELPER32_SHL | 0x0a00 | XDC_X86_HELPER32_COUNT_BL}, /* __I8LS, 11.0 */
        {28, 0, 0xf63fe383, UINT64_C(0x9d564d5fc546ca6a), XDC_X86_HELPER32_LSHR | 0x0a00 | XDC_X86_HELPER32_COUNT_BL}, /* __U8RS, 11.0 */
        {29, 0, 0xf63fe383, UINT64_C(0x40fc8058a696f919), XDC_X86_HELPER32_ASHR | 0x0a00 | XDC_X86_HELPER32_COUNT_BL}, /* __I8RS, 11.0 */
    };
    if (offset > image->size || image->size - offset < 4) return 0;
    const uint8_t *at = image->code + offset;
    const uint32_t begins = at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
    for (size_t k = 0; k < sizeof(known) / sizeof(*known); k++) {
        if (known[k].begins != begins || offset < known[k].entry || image->size - (offset - known[k].entry) < known[k].size) continue;
        const size_t from = offset - known[k].entry;
        uint64_t hash = UINT64_C(0xcbf29ce484222325);
        size_t i = 0;
        for (; i < known[k].size && (!image->valid || image->valid[from + i]); i++) hash = (hash ^ image->code[from + i]) * UINT64_C(0x100000001b3);
        if (i == known[k].size && hash == known[k].hash) return known[k].helper;
    }
    return 0;
}
unsigned xdc_x86_stack_probe(const xdc_x86_image *image, uint64_t address)
{
    static const struct {
        uint8_t size, kind, mode;
        uint64_t hash;
    } known[] = {
        {43, XDC_X86_PROBE_MOVES, 32, UINT64_C(0x9376a2406aeab0a8)}, /* Microsoft __chkstk */
        {45, XDC_X86_PROBE_MOVES, 32, UINT64_C(0x1a0d652a5dde16a7)}, /* the same with BND */
        {47, XDC_X86_PROBE_MOVES, 32, UINT64_C(0x7c52c4c6f72c1a6c)}, /* Microsoft 6.0 */
        {48, XDC_X86_PROBE_MOVES, 32, UINT64_C(0xab7cb9785d97ba92)}, /* libgcc ___chkstk */
        {50, XDC_X86_PROBE_MOVES, 32, UINT64_C(0xcfbefe64fe3c9775)}, /* compiler-rt */
        {42, XDC_X86_PROBE_KEEPS, 32, UINT64_C(0xa84e38dbc3a414fb)}, /* libgcc ___chkstk_ms */
        {78, XDC_X86_PROBE_KEEPS, 64, UINT64_C(0x00fb9a8a74f03b3e)}, /* Microsoft __chkstk */
        {81, XDC_X86_PROBE_KEEPS, 64, UINT64_C(0x20ddb7b4c0ef86cc)}, /* the same with BND */
        {77, XDC_X86_PROBE_KEEPS, 64, UINT64_C(0xb48d3f0c97441693)}, /* the one of Windows itself */
        {50, XDC_X86_PROBE_KEEPS, 64, UINT64_C(0x33b574715105fd5d)}, /* libgcc ___chkstk_ms */
        {48, XDC_X86_PROBE_KEEPS, 64, UINT64_C(0xd18789f846377edf)}, /* compiler-rt */
    };
    if (!image->code || address < image->address || address - image->address >= image->size) return 0;
    const size_t offset = (size_t)(address - image->address), room = image->size - offset;
    const uint8_t first = image->code[offset];
    if (first != 0x50 && first != 0x51 && first != 0x48) return 0;
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < 81 && i < room && (!image->valid || image->valid[offset + i]); i++) {
        hash = (hash ^ image->code[offset + i]) * UINT64_C(0x100000001b3);
        for (size_t k = 0; k < sizeof(known) / sizeof(*known); k++)
            if (known[k].size == i + 1 && known[k].mode == image->mode && known[k].hash == hash) return known[k].kind;
    }
    return 0;
}
unsigned xdc_x86_security_report(const xdc_x86_image *image, uint64_t address)
{
    if (image->mode != 32 || !image->code || address < image->address || address - image->address >= image->size) return 0;
    size_t at = (size_t)(address - image->address);
    if (image->size - at < 208) return 0;
    if (image->valid)
        for (size_t i = 0; i < 208; i++)
            if (!image->valid[at + i]) return 0;
    const uint8_t *c = image->code + at, *const end = c + 208;
    if (c[0] == 0x8b && c[1] == 0xff) c += 2;
    if (c[0] != 0x55 || c[1] != 0x8b || c[2] != 0xec) return 0;
    c += 3;
    if (c[0] == 0x81 && c[1] == 0xec) c += 6;
    /* IsProcessorFeaturePresent(PF_FASTFAIL_AVAILABLE), then INT 29h with the code. */
    static const uint8_t coded[] = {0x85, 0xc0, 0x74, 0x05, 0x8b, 0x4d, 0x08, 0xcd, 0x29};
    const bool code = c[0] == 0x6a && c[1] == 0x17 && c[2] == 0xff && c[3] == 0x15 && !memcmp(c + 8, coded, sizeof(coded));
    if (code) c += 8 + sizeof(coded);
    /* EAX, ECX, EDX, EBX, ESI, EDI one after another, then SS and CS. */
    if (c[0] != 0xa3) return 0;
    c += 5;
    static const uint8_t stores[5] = {0x0d, 0x15, 0x1d, 0x35, 0x3d};
    for (size_t i = 0; i < 5; i++, c += 6)
        if (c[0] != 0x89 || c[1] != stores[i]) return 0;
    if (c[0] != 0x66 || c[1] != 0x8c || c[2] != 0x15 || c[7] != 0x66 || c[8] != 0x8c || c[9] != 0x0d) return 0;
    /* STATUS_STACK_BUFFER_OVERRUN goes to the exception record. */
    for (c += 14; c + 10 <= end; c++)
        if (c[0] == 0xc7 && c[1] == 0x05 && c[6] == 0x09 && c[7] == 0x04 && c[8] == 0x00 && c[9] == 0xc0) return code ? 2 : 1;
    return 0;
}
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
    /* Watcom __CHP (11.0 and Open Watcom; 10.x): truncate ST0 under a control
     * word of its own and restore the caller's; every register is kept. */
    static const uint8_t chop[] = {0x68, 0x3f, 0x0c, 0x00, 0x00, 0xd9, 0x7c, 0x24, 0x02, 0xd9, 0x2c, 0x24, 0xd9, 0xfc, 0xd9, 0x6c, 0x24, 0x02, 0x8d, 0x64, 0x24, 0x04, 0xc3};
    static const uint8_t chop10[] = {0x50, 0x9b, 0xd9, 0x3c, 0x24, 0x9b, 0xff, 0x34, 0x24, 0xc6, 0x44, 0x24, 0x01, 0x1f, 0xd9,
                                     0x2c, 0x24, 0xd9, 0xfc, 0xd9, 0x6c, 0x24, 0x04, 0x9b, 0x8d, 0x64, 0x24, 0x08, 0xc3};
    for (unsigned k = 0; k < 2; k++) {
        const uint8_t *bytes = k ? chop10 : chop;
        const size_t size = k ? sizeof(chop10) : sizeof(chop);
        size_t i = 0;
        while (i < size && i < room && (!image->valid || image->valid[offset + i]) && image->code[offset + i] == bytes[i]) i++;
        if (i == size) return XDC_X86_HELPER_CHOP;
    }
    /* The library may put a near jump in front of the conversion. */
    if (room >= 5 && image->code[offset] == 0xe9) {
        for (size_t i = 0; image->valid && i < 5; i++)
            if (!image->valid[offset + i]) return 0;
        const uint8_t *rel = image->code + offset + 1;
        const uint32_t delta = rel[0] | (uint32_t)rel[1] << 8 | (uint32_t)rel[2] << 16 | (uint32_t)rel[3] << 24;
        const uint32_t to = (uint32_t)address + 5 + delta;
        if (to >= image->address && to - image->address < image->size) {
            const unsigned thunk = truncation_helper(image, (size_t)(to - image->address));
            if (thunk) return thunk;
        }
    }
    const unsigned truncates = truncation_helper(image, offset);
    if (truncates) return truncates;
    const unsigned wide = wide_helper(image, offset);
    if (wide) return wide;
    for (unsigned k = 0; k < 3; k++) {
        size_t i = 0;
        while (i < helpers[k].size && i < room && (!image->valid || image->valid[offset + i]) && image->code[offset + i] == helpers[k].bytes[i]) i++;
        if (i == helpers[k].size) return k + 1;
    }
    return xdc_x86_watcom_helper(image, address);
}
uint32_t xdc_x86_decode_at(const xdc_x86_image *image, uint64_t address, cdisasm_instruction *d)
{
    if (address < image->address || address - image->address >= image->size) return 0;
    size_t offset = (size_t)(address - image->address), left = image->size - offset;
    if (left > 15) left = 15;
    for (size_t i = 0; image->valid && i < left; i++)
        if (!image->valid[offset + i]) left = i;
    if (image->mode == 16) {
        const uint32_t probe = xdc_x86_real_probe(image, address, d);
        if (probe) return probe;
    }
    uint32_t length = !left ? 0 : xdc_x86_cached_decode(image->cache, image->mode, image->segment, image->dos_fp_emulator, image->code + offset, left, address, d);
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
    /* RET 0 is what Windows' own programs have there, room for a patch. */
    return length && d.name_id == CDISASM_X86_NAME_RET && (!d.operand_count || (d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && !(d.opcode[0].imm & 0xffff)));
}
bool xdc_x86_cookie(const xdc_x86_image *image, uint64_t entry, uint64_t *variable, uint64_t *check)
{
    *variable = *check = 0;
    uint64_t loaded[16], at = entry;
    size_t count = 0;
    bool framed = image->plain_cookie && image->mode != 16; /* XORed with the frame, as only the cookie is. */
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
        if (count && framed && d.name_id == CDISASM_X86_NAME_CALL && direct_target(&d, &target)) {
            if (cookie_check_at(image, target, &read)) {
                for (size_t i = 0; i < count; i++)
                    if (loaded[i] == read) {
                        *variable = read;
                        *check = target;
                        return true;
                    }
            } else if (image->cookie_import && image->cookie_target && target == image->cookie_target) {
                /* A COFF object calls the check through an external symbol:
                 * the address is not code of this image, and a capture such
                 * as `mov rcx,[rsp+0x48]` before the XOR leaves no absolute
                 * load to match. The call at the import's target names the
                 * check; the cookie's load is the lifter's. In x86-32 the
                 * check is a stdcall import (ECX holds the cookie). */
                *variable = 0;
                *check = target;
                return true;
            }
        }
        /* One follows a call that never returns, too, and a body that ends in
         * one makes no check: that of a body behind it names the same variable. */
        if (d.name_id == CDISASM_X86_NAME_INT3 && (!count || !framed)) return true;
        at += length;
    }
    return true;
}
