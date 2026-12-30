/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <xxdecompiler/xxdecompiler_prototypes.h>
#include <string.h>
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <cdisasm/cdisasm_x86.h>

/* printf() of a program is often a small function of its own: the headers of
 * Microsoft's C runtime define it as one that hands its arguments to
 * __stdio_common_vfprintf. Its name is not in the file, but what it does is:
 * straight-line code that passes one of its own parameters on as the format
 * and the address behind its last one as the va_list. The format then says
 * what a call of it passes, as it does for printf. */

/* The functions that read a va_list as a format says: `name FORMAT LIST`,
 * counted from 1, W for a wchar_t text. scanf's are not here: whether the
 * lengths of the _s forms are among the arguments is a flag. */
static const struct {
    const char *name;
    unsigned char format, list;
    char kind;
} readers[] = {{"vprintf", 1, 2, 'P'},
               {"vprintf_s", 1, 2, 'P'},
               {"_vscprintf", 1, 2, 'P'},
               {"vwprintf", 1, 2, 'W'},
               {"vwprintf_s", 1, 2, 'W'},
               {"_vscwprintf", 1, 2, 'W'},
               {"vfprintf", 2, 3, 'P'},
               {"__vfprintf_chk", 3, 4, 'P'},
               {"__vprintf_chk", 2, 3, 'P'},
               {"__vsnprintf_chk", 5, 6, 'P'},
               {"__vsprintf_chk", 4, 5, 'P'},
               {"vfprintf_s", 2, 3, 'P'},
               {"vsprintf", 2, 3, 'P'},
               {"vfwprintf", 2, 3, 'W'},
               {"vfwprintf_s", 2, 3, 'W'},
               {"vsprintf_s", 3, 4, 'P'},
               {"vsnprintf", 3, 4, 'P'},
               {"_vsnprintf", 3, 4, 'P'},
               {"vswprintf_s", 3, 4, 'W'},
               {"_vsnwprintf", 3, 4, 'W'},
               {"_vsnprintf_s", 4, 5, 'P'},
               {"_vsnwprintf_s", 4, 5, 'W'},
               {"__stdio_common_vfprintf", 3, 5, 'P'},
               {"__stdio_common_vfprintf_s", 3, 5, 'P'},
               {"__stdio_common_vfwprintf", 3, 5, 'W'},
               {"__stdio_common_vfwprintf_s", 3, 5, 'W'},
               {"__stdio_common_vsprintf", 4, 6, 'P'},
               {"__stdio_common_vsprintf_s", 4, 6, 'P'},
               {"__stdio_common_vswprintf", 4, 6, 'W'},
               {"__stdio_common_vswprintf_s", 4, 6, 'W'},
               {"__stdio_common_vsnprintf_s", 5, 7, 'P'},
               {"__stdio_common_vsnwprintf_s", 5, 7, 'W'},
               {"wvsprintfA", 2, 3, 'w'},
               {"wvsprintfW", 2, 3, 'x'}};

enum { FRAME_WORDS = 256, AREA_WORDS = 32, STEPS = 96, DEPTH = 4, UNKNOWN = 0, ENTRY = 1, PLACE = 2, IMPORT = 3, HANDED = 4, LITERAL = 5 };
/* What a register or a word of the stack holds. */
typedef struct held {
    unsigned char is; /* ENTRY: argument `value`; PLACE: the address `value` bytes from the entry's stack pointer; IMPORT: the import at `value`; HANDED: what the caller left in a register that x86-32 has no name for. */
    int64_t value;
} held;
typedef struct walk {
    xdc_x86_image image;
    unsigned word;
    held reg[16], memory[FRAME_WORDS + AREA_WORDS]; /* memory: from -FRAME_WORDS words. */
    char letters[AREA_WORDS];
    uint32_t used; /* Bit i: the code itself uses argument i. */
    int fixed;    /* How many there are before the variable ones; 0: not read yet. */
    int format, list_kind;
    uint64_t literal; /* A constant format substituted by the compiler in a local clone. */
    int list;     /* A function that was handed a va_list: which parameter it is. */
    bool check_vfprintf; /* Also require the stream to reach the UCRT reader. */
    char result;
    unsigned depth;
    const xxdecompiler_source_function *image_of;
    const xxdecompiler_prototype_target *target;
    xxdecompiler_prototype_lookup lookup;
    void *user;
    uint32_t *paths; /* How many more may be followed. */
    uint64_t check; /* __security_check_cookie, or 0. */
} walk;
static int general(unsigned r, unsigned *bits)
{
    if (r >= CDISASM_X86_REG_RAX && r <= CDISASM_X86_REG_R15) return *bits = 64, (int)(r - CDISASM_X86_REG_RAX);
    if (r >= CDISASM_X86_REG_EAX && r <= CDISASM_X86_REG_R15D) return *bits = 32, (int)(r - CDISASM_X86_REG_EAX);
    if (r >= CDISASM_X86_REG_AX && r <= CDISASM_X86_REG_R15W) return *bits = 16, (int)(r - CDISASM_X86_REG_AX);
    if (r >= CDISASM_X86_REG_AL && r <= CDISASM_X86_REG_BL) return *bits = 8, (int)(r - CDISASM_X86_REG_AL);
    if (r >= CDISASM_X86_REG_SPL && r <= CDISASM_X86_REG_R15B) return *bits = 8, (int)(r - CDISASM_X86_REG_SPL + 4);
    return -1;
}
static held *word_at(walk *w, int64_t offset)
{
    const int64_t at = offset / (int)w->word + FRAME_WORDS;
    return offset % (int)w->word || at < 0 || at >= FRAME_WORDS + AREA_WORDS ? NULL : w->memory + at;
}
/* The code computes with it: an argument is then a named one. An address made
 * of the frame's own would be a way into it that is not followed. */
static bool use(walk *w, held v)
{
    if (v.is == PLACE || v.is == HANDED) return false;
    if (v.is == ENTRY && v.value < AREA_WORDS) w->used |= UINT32_C(1) << v.value;
    return true;
}
/* Where a memory operand is: its place on the stack, or false for another. */
static bool operand_place(walk *w, const cdisasm_opcode *o, bool *stack, int64_t *offset)
{
    unsigned bits;
    const int base = o->base_reg ? general(o->base_reg, &bits) : -1, index = o->index_reg ? general(o->index_reg, &bits) : -1;
    *stack = false;
    if (o->segment_reg == CDISASM_X86_REG_FS || o->segment_reg == CDISASM_X86_REG_GS) return false;
    if (index >= 0 && (w->reg[index].is == PLACE || !use(w, w->reg[index]))) return false;
    if (o->base_reg && base < 0) return true; /* RIP: a variable. */
    if (base < 0) return true;
    if (w->reg[base].is != PLACE) return use(w, w->reg[base]);
    if (index >= 0) return false;
    *stack = true;
    *offset = (int64_t)w->reg[base].value + (w->word == 8 ? (int64_t)o->imm : (int64_t)(int32_t)o->imm);
    return *offset > -(int64_t)FRAME_WORDS * w->word && *offset < (int64_t)AREA_WORDS * w->word;
}
static bool store(walk *w, int64_t offset, unsigned bytes, held v)
{
    held *const at = word_at(w, offset);
    if (at && bytes == w->word) {
        *at = v;
        return true;
    }
    if (!bytes || bytes > 16 || !use(w, v)) return false;
    for (int64_t i = 0; i < bytes; ++i) {
        const int64_t byte = offset + i, whole = byte - ((byte % (int)w->word) + (int)w->word) % (int)w->word;
        held *const part = word_at(w, whole);
        if (!part) return false;
        part->is = UNKNOWN;
    }
    return true;
}
static bool read(walk *w, const cdisasm_opcode *o, unsigned bytes, held *v)
{
    unsigned bits;
    v->is = UNKNOWN;
    if (o->type == CDISASM_OPERAND_IMMEDIATE) return true;
    if (o->type == CDISASM_OPERAND_REGISTER) {
        const int r = general(o->reg, &bits);
        if (r < 0) return false;
        if (bits != w->word * 8) return use(w, w->reg[r]);
        *v = w->reg[r];
        return true;
    }
    if (o->type == CDISASM_OPERAND_MEMORY) {
        bool stack;
        int64_t offset;
        if (!operand_place(w, o, &stack, &offset)) return false;
        if (!stack) {
            /* An import's slot, which only the loader writes. */
            const xxdecompiler_source_function *const f = w->image_of;
            for (size_t i = 0; !o->index_reg && (!o->base_reg || general(o->base_reg, &bits) < 0) && bytes == w->word && i < f->import_slot_count; ++i)
                if (f->import_slots[i].slot == (w->word == 8 ? o->imm : (uint32_t)o->imm)) v->is = IMPORT, v->value = (int64_t)f->import_slots[i].target;
            return true;
        }
        const int64_t whole = offset - ((offset % (int)w->word) + (int)w->word) % (int)w->word;
        held *const at = word_at(w, whole);
        if (!at || offset + bytes > whole + w->word) return false;
        if (offset == whole && bytes == w->word) *v = *at;
        else return use(w, *at);
        return true;
    }
    return false;
}
static bool write(walk *w, const cdisasm_opcode *o, unsigned bytes, held v)
{
    unsigned bits;
    if (o->type == CDISASM_OPERAND_REGISTER) {
        const int r = general(o->reg, &bits);
        if (r < 0 || (r == 4 && v.is != PLACE)) return false;
        if (bits != w->word * 8) {
            if (!use(w, v)) return false;
            v.is = UNKNOWN;
        }
        w->reg[r] = v;
        if (!r) w->result = bits == 64 ? 'Q' : 'i';
        return true;
    }
    if (o->type == CDISASM_OPERAND_MEMORY) {
        bool stack;
        int64_t offset;
        if (!operand_place(w, o, &stack, &offset)) return false;
        return stack ? store(w, offset, bytes, v) : use(w, v);
    }
    return false;
}
/* What a call finds in a place of xxdecompiler_prototype_place. */
static bool passed(walk *w, unsigned place, held *v)
{
    if (place < 16) {
        *v = w->reg[place];
        return true;
    }
    if (place < XXDECOMPILER_SOURCE_X64_STACK0 || place > XXDECOMPILER_SOURCE_X64_STACK15) return false;
    const held *const at = word_at(w, (int64_t)w->reg[4].value + (int64_t)(place - XXDECOMPILER_SOURCE_X64_STACK0) * w->word);
    if (!at) return false;
    *v = *at;
    return true;
}
/* A callee that was passed this may write what it points to, and what is
 * behind that in the frame. */
static void lend(walk *w, held v)
{
    held *at;
    if (v.is != PLACE) return;
    for (int64_t offset = v.value - ((v.value % (int)w->word) + (int)w->word) % (int)w->word; offset < 0 && (at = word_at(w, offset)) != NULL; offset += w->word) at->is = UNKNOWN;
}
static bool holds_area(const walk *w)
{
    for (size_t i = 0; i < FRAME_WORDS; ++i)
        if (w->memory[i].is == PLACE && w->memory[i].value > 0) return true;
    return false;
}
/* A call of a function whose prototype is known; list and format: those of its
 * parameters, counted from 1, when it reads a va_list as a format says. */
static bool known_call(walk *w, const xxdecompiler_prototype *p, unsigned format_at, unsigned list_at, char list_kind)
{
    xxdecompiler_source_parameter places[XXDECOMPILER_PROTOTYPE_PARAMETERS];
    held lent[2 * XXDECOMPILER_PROTOTYPE_PARAMETERS];
    size_t count = 0, lent_count = 0;
    const int fixed = w->fixed, format = w->format, kind = w->list_kind, list = w->list;
    const uint64_t literal = w->literal;
    if (p->variadic || p->does_not_return || (w->word == 4 && p->convention == 's' && strncmp(p->name, "wvsprintf", 9)) ||
        !xxdecompiler_prototype_place(p, NULL, w->target, places, XXDECOMPILER_PROTOTYPE_PARAMETERS, &count))
        return false;
    if (list_at && (count < list_at || count < format_at || p->parameters[format_at - 1] != 'p' || p->parameters[list_at - 1] != 'p')) return false;
    if (w->check_vfprintf && list_at && strcmp(p->name, "__stdio_common_vfprintf")) return false;
    for (size_t i = 0; i < count; ++i) {
        const bool wide = w->word == 4 && strchr("qQd", p->parameters[i]) != NULL;
        for (unsigned part = 0; part <= wide; ++part) {
            held v;
            if (!passed(w, places[i].register_index + part, &v) || v.is == HANDED) return false; /* An argument in a register: a static function's own convention. */
            if (w->check_vfprintf && list_at && i == 1 && (v.is != ENTRY || v.value != 0)) return false;
            if (list_at && i + 1 == list_at) {
                if (v.is == ENTRY && w->depth) {
                    w->list = (int)v.value + 1;
                    continue;
                }
                const int first = w->word == 8 ? 8 : 4;
                if (v.is != PLACE || v.value < first + (int)w->word || v.value % (int)w->word) return false;
                w->fixed = (int)((v.value - first) / (int)w->word);
                continue;
            }
            if (list_at && i + 1 == format_at) {
                if (v.is == LITERAL && v.value && !w->depth) {
                    w->literal = (uint64_t)v.value;
                    w->format = 0;
                } else if (v.is == ENTRY) {
                    w->literal = 0;
                    w->format = (int)v.value + 1;
                } else return false;
                w->list_kind = list_kind;
            }
            if (v.is == PLACE && (v.value >= 0 || (!list_at && holds_area(w)))) return false;
            lent[lent_count++] = v;
            if (v.is != ENTRY) continue;
            use(w, v);
            if (v.value < AREA_WORDS && !wide && (!w->letters[v.value] || p->parameters[i] == 'p')) w->letters[v.value] = p->parameters[i];
        }
    }
    /* A second reader must read the same as the first. */
    if (list_at && kind && (fixed != w->fixed || format != w->format || kind != w->list_kind || list != w->list || literal != w->literal)) return false;
    if (list_at && w->fixed)
        /* Each of them is where the list says: the first four of x64 were
         * saved there, and nothing has been stored over the others. */
        for (int i = w->fixed; i < AREA_WORDS - 1; ++i) {
            const held *const at = word_at(w, (w->word == 8 ? 8 : 4) + (int64_t)i * w->word);
            if (!at || at->is != ENTRY || at->value != i) return false;
        }
    for (size_t i = 0; i < lent_count; ++i) lend(w, lent[i]);
    for (size_t i = 0; i < count; ++i) /* The words that hold its arguments are the callee's. */
        for (unsigned part = 0; places[i].register_index >= XXDECOMPILER_SOURCE_X64_STACK0 && part <= (w->word == 4 && strchr("qQd", p->parameters[i]) != NULL); ++part) {
            held *const at = word_at(w, (int64_t)w->reg[4].value + (int64_t)(places[i].register_index + part - XXDECOMPILER_SOURCE_X64_STACK0) * w->word);
            if (at) at->is = UNKNOWN;
        }
    return true;
}
/* A call of a function of the image: it takes nothing of the variable
 * arguments when its body reads no register or stack slot that has any. */
static bool plain_call(walk *w, uint64_t address)
{
    static const unsigned char order[4] = {1, 2, 8, 9};
    xdc_x86_callee_contract contract;
    if (*w->paths < 6) return false; /* Reading a whole function costs as much as some paths. */
    *w->paths -= 6;
    if (!xdc_x86_callee_scan(&w->image, address, &contract) || !contract.complete || !contract.returns || contract.frame_address || !contract.stack_pop_known || contract.stack_pop) return false;
    for (unsigned r = 0; r < 16; ++r) {
        bool argument = false;
        if (!contract.gpr_bits[r]) continue;
        for (unsigned k = 0; k < 4; ++k) argument = argument || (w->word == 8 && order[k] == r);
        if (!argument || w->reg[r].is == PLACE) return false;
        use(w, w->reg[r]);
    }
    for (unsigned i = 0; i < 16; ++i)
        if (contract.xmm_bits[i]) return false;
    for (unsigned i = 0; i < contract.stack_slots; ++i) {
        held *const at = word_at(w, (int64_t)w->reg[4].value + (int64_t)(i + (w->word == 8 ? 4 : 0)) * w->word);
        if (!at || !use(w, *at)) return false;
        at->is = UNKNOWN;
    }
    w->result = contract.result_bits == 64 ? 'Q' : 'i';
    return true;
}
static bool follow(walk *w, uint64_t address);
/* A function of the image that only hands a va_list on, with its format. */
static bool passing_call(walk *w, uint64_t address)
{
    walk inner;
    xxdecompiler_prototype shape;
    int count;
    if (w->depth + 1 >= DEPTH) return false;
    memset(&inner, 0, sizeof(inner));
    inner.paths = w->paths, inner.image_of = w->image_of, inner.target = w->target, inner.lookup = w->lookup, inner.user = w->user, inner.depth = w->depth + 1;
    if (!follow(&inner, address) || !inner.list || inner.fixed || (inner.used >> (inner.list - 1) & 1)) return false;
    count = inner.list > inner.format ? inner.list : inner.format;
    for (int i = count; i < AREA_WORDS; ++i)
        if (inner.used >> i & 1) count = i + 1;
    if (count > XXDECOMPILER_PROTOTYPE_PARAMETERS) return false;
    memset(&shape, 0, sizeof(shape));
    shape.result = inner.result;
    for (int i = 0; i < count; ++i) shape.parameters[i] = inner.letters[i] && !strchr("qQdf", inner.letters[i]) ? inner.letters[i] : w->word == 8 ? 'Q' : 'u';
    shape.parameters[inner.format - 1] = shape.parameters[inner.list - 1] = 'p';
    if (!known_call(w, &shape, (unsigned)inner.format, (unsigned)inner.list, (char)inner.list_kind)) return false;
    w->result = inner.result;
    return true;
}
static bool local_call(walk *w, uint64_t address)
{
    const walk before = *w;
    if (passing_call(w, address)) return true;
    *w = before;
    return plain_call(w, address);
}
static bool call(walk *w, uint64_t callee)
{
    static const unsigned char lost[7] = {0, 1, 2, 8, 9, 10, 11};
    xxdecompiler_prototype known;
    size_t popped = 0;
    if (w->check && callee == w->check) {
        w->reg[1].is = UNKNOWN;
        return true;
    }
    memset(&known, 0, sizeof(known));
    if (w->lookup(w->user, callee, &known)) {
        const size_t count = sizeof(readers) / sizeof(*readers);
        size_t reader = 0;
        while (reader < count && strcmp(readers[reader].name, known.name)) ++reader;
        if (reader == count ? !known_call(w, &known, 0, 0, 0) : !known_call(w, &known, readers[reader].format, readers[reader].list, readers[reader].kind)) return false;
        w->result = known.result;
        if (w->word == 4 && known.convention == 's') popped = strlen(known.parameters) * 4;
    } else if (!local_call(w, callee)) return false;
    w->reg[4].value += (int64_t)popped;
    for (size_t i = 0; i < (w->word == 8 ? 7u : 3u); ++i) w->reg[lost[i]].is = UNKNOWN;
    /* What a callee may write: the words it was passed. */
    for (int k = 0; k < (w->word == 8 ? 4 : 0); ++k) {
        held *const home = word_at(w, w->reg[4].value + k * 8);
        if (home) home->is = UNKNOWN;
    }
    return true;
}
static bool step(walk *w, const cdisasm_instruction *d, bool *done)
{
    const cdisasm_opcode *const o = d->opcode;
    const unsigned word = w->word, bytes = d->operand_count ? o[0].size : 0;
    held a, b;
    switch (d->name_id) {
        case CDISASM_X86_NAME_NOP:
        case CDISASM_X86_NAME_ENDBR64:
        case CDISASM_X86_NAME_ENDBR32: return true;
        case CDISASM_X86_NAME_PUSH:
            if (d->operand_count != 1 || (o[0].type == CDISASM_OPERAND_REGISTER && bytes != word) || !read(w, o, word, &a)) return false;
            w->reg[4].value -= (int64_t)word;
            return store(w, w->reg[4].value, word, a);
        case CDISASM_X86_NAME_POP: {
            const held *const top = word_at(w, w->reg[4].value);
            if (d->operand_count != 1 || o[0].type != CDISASM_OPERAND_REGISTER || bytes != word || !top || w->reg[4].value >= 0) return false;
            a = *top;
            w->reg[4].value += (int64_t)word;
            return write(w, o, word, a);
        }
        case CDISASM_X86_NAME_LEAVE:
            if (w->reg[5].is != PLACE || w->reg[5].value >= 0) return false;
            w->reg[4] = w->reg[5];
            {
                const held *const top = word_at(w, w->reg[4].value);
                if (!top) return false;
                w->reg[5] = *top;
            }
            w->reg[4].value += (int64_t)word;
            return true;
        case CDISASM_X86_NAME_MOV: return d->operand_count == 2 && read(w, o + 1, o[1].type == CDISASM_OPERAND_MEMORY ? o[1].size : bytes, &a) && write(w, o, bytes, a);
        case CDISASM_X86_NAME_LEA: {
            bool stack;
            int64_t offset = 0;
            if (d->operand_count != 2 || !operand_place(w, o + 1, &stack, &offset)) return false;
            a.is = stack ? PLACE : UNKNOWN;
            a.value = offset;
            if (word == 8 && o[1].base_reg == CDISASM_X86_REG_RIP && !o[1].index_reg)
                a = (held){LITERAL, (int64_t)(d->address + d->opcode_size + o[1].imm)};
            return write(w, o, bytes, a);
        }
        case CDISASM_X86_NAME_ADD:
        case CDISASM_X86_NAME_SUB:
            if (d->operand_count == 2 && o[0].type == CDISASM_OPERAND_REGISTER && o[1].type == CDISASM_OPERAND_IMMEDIATE && bytes == word) {
                const int64_t by = (int64_t)(int32_t)o[1].imm;
                if (!read(w, o, word, &a)) return false;
                if (a.is == PLACE) {
                    if (by < -4096 || by > 4096) return false;
                    a.value += (d->name_id == CDISASM_X86_NAME_ADD ? by : -by);
                    return write(w, o, word, a);
                }
            } /* fallthrough */
        case CDISASM_X86_NAME_XOR:
        case CDISASM_X86_NAME_OR:
        case CDISASM_X86_NAME_AND:
        case CDISASM_X86_NAME_SBB:
        case CDISASM_X86_NAME_SAR:
        case CDISASM_X86_NAME_SHR:
        case CDISASM_X86_NAME_SHL:
        case CDISASM_X86_NAME_CMOVS:
        case CDISASM_X86_NAME_CMOVNS:
        case CDISASM_X86_NAME_CMOVL:
        case CDISASM_X86_NAME_CMOVGE:
        case CDISASM_X86_NAME_MOVSXD:
        case CDISASM_X86_NAME_MOVSX:
        case CDISASM_X86_NAME_MOVZX:
        case CDISASM_X86_NAME_NEG:
        case CDISASM_X86_NAME_NOT:
        case CDISASM_X86_NAME_INC:
        case CDISASM_X86_NAME_DEC:
        case CDISASM_X86_NAME_SETL:
        case CDISASM_X86_NAME_SETGE:
        case CDISASM_X86_NAME_TEST:
        case CDISASM_X86_NAME_CMP: {
            const bool same = d->operand_count == 2 && o[0].type == CDISASM_OPERAND_REGISTER && o[1].type == CDISASM_OPERAND_REGISTER && o[0].reg == o[1].reg;
            if (d->operand_count < 1 || d->operand_count > 2) return false;
            /* The stack cookie. */
            if (d->name_id == CDISASM_X86_NAME_XOR && d->operand_count == 2 && !same && bytes == word && o[0].type == CDISASM_OPERAND_REGISTER && o[1].type == CDISASM_OPERAND_REGISTER &&
                read(w, o, bytes, &a) && a.is == UNKNOWN && read(w, o + 1, bytes, &b) && b.is == PLACE && w->check)
                return true;
            if (!(same && (d->name_id == CDISASM_X86_NAME_XOR || d->name_id == CDISASM_X86_NAME_SBB))) {
                if (!read(w, o, bytes, &a) || !use(w, a)) return false;
                if (d->operand_count == 2 && (!read(w, o + 1, o[1].size ? o[1].size : bytes, &b) || !use(w, b))) return false;
            }
            if (d->name_id == CDISASM_X86_NAME_TEST || d->name_id == CDISASM_X86_NAME_CMP) return true;
            a.is = UNKNOWN;
            return write(w, o, bytes, a);
        }
        case CDISASM_X86_NAME_CALL:
            if (d->operand_count != 1) return false;
            if (o[0].type == CDISASM_OPERAND_IMMEDIATE && (o[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) return call(w, o[0].imm);
            return bytes == word && read(w, o, word, &a) && a.is == IMPORT && call(w, (uint64_t)a.value);
        case CDISASM_X86_NAME_RET:
            *done = true;
            if (w->reg[0].is == ENTRY && !use(w, w->reg[0])) return false; /* return va_arg(ap, int); */
            return !d->operand_count && w->reg[4].is == PLACE && !w->reg[4].value;
        default: return false;
    }
}
/* From here to the return. A branch forward is followed both ways, and what
 * its two sides read must be the same: a side that reads nothing leaves the
 * arguments where they are. */
static bool run(walk *w, uint64_t address, unsigned branches)
{
    for (unsigned steps = 0; steps < STEPS; ++steps) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(&w->image, address, &d);
        bool done = false;
        if (!length) return false;
        if ((d.opcode_groups & CDISASM_GROUP_JUMP) && d.operand_count == 1 && d.opcode[0].type == CDISASM_OPERAND_IMMEDIATE && (d.opcode[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE)) {
            const uint64_t target = d.opcode[0].imm;
            if (d.name_id == CDISASM_X86_NAME_JMP) {
                if (!w->reg[4].value) {
                    /* Perhaps the last call, whose result this one returns. */
                    walk last = *w;
                    last.reg[4].value = w->word;
                    if (call(&last, target)) {
                        *w = last;
                        return true;
                    }
                }
                if (target <= address) return false;
                address = target;
                continue;
            }
            if (target <= address || branches >= 8 || !*w->paths) return false;
            --*w->paths;
            walk other = *w;
            if (!run(&other, target, branches + 1) || !run(w, address + length, branches + 1)) return false;
            if (other.list_kind && w->list_kind && (other.fixed != w->fixed || other.format != w->format || other.list != w->list || other.list_kind != w->list_kind || other.literal != w->literal)) return false;
            if (other.list_kind) w->fixed = other.fixed, w->format = other.format, w->list = other.list, w->list_kind = other.list_kind, w->literal = other.literal;
            w->used |= other.used;
            if (w->result != other.result) w->result = strchr("dfq", w->result ? w->result : 'd') || strchr("dfq", other.result ? other.result : 'd') ? 'd' : w->result == 'Q' || w->result == 'p' || other.result == 'Q' || other.result == 'p' ? 'Q' : 'i';
            for (int i = 0; i < AREA_WORDS; ++i)
                if (!w->letters[i]) w->letters[i] = other.letters[i];
            return true;
        }
        if (!step(w, &d, &done)) return false;
        if (done) return true;
        address += length;
    }
    return false;
}
/* From the entry to the return, one instruction after the other. */
static bool follow(walk *w, uint64_t address)
{
    const xxdecompiler_source_function *const f = w->image_of;
    uint64_t variable = 0;
    w->word = f->mode == XXDECOMPILER_X86_64 ? 8 : 4;
    w->image = (xdc_x86_image){f->image_code, f->image_valid, f->image_size, f->image_address, w->word * 8, .cache = f->code_cache};
    w->image.eax_free = true;
    if (!xdc_x86_cookie(&w->image, address, &variable, &w->check)) return false;
    for (int i = 0; w->word == 4 && i < 8; ++i) w->reg[i].is = HANDED;
    w->reg[4].is = PLACE;
    if (w->word == 8) w->reg[1] = (held){ENTRY, 0}, w->reg[2] = (held){ENTRY, 1}, w->reg[8] = (held){ENTRY, 2}, w->reg[9] = (held){ENTRY, 3};
    for (int i = w->word == 8 ? 4 : 0; i < AREA_WORDS - 1; ++i) w->memory[FRAME_WORDS + 1 + i] = (held){ENTRY, i};
    return run(w, address, 0);
}
/* A constant-propagated clone can still receive its original format
 * in the last named slot. Only treat this as a format parameter when
 * every direct call here prepares exactly the same address. */
static bool caller_format(const walk *w, uint64_t address)
{
    static const unsigned regs[] = {1, 2, 8, 9};
    const xxdecompiler_source_function *f = w->image_of;
    if (w->word != 8 || w->fixed < 1 || w->fixed > 4 || (w->used >> (w->fixed - 1) & 1)) return false;
    const unsigned slot = regs[w->fixed - 1];
    bool ready = false, found = false;
    uint64_t at = f->address;
    for (unsigned i = 0; i < STEPS && at - f->address < f->code_size; i++) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(&w->image, at, &d);
        if (!length || length > f->code_size - (at - f->address)) return false;
        at += length;
        if (d.name_id == CDISASM_X86_NAME_RET) return found;
        const cdisasm_opcode *o = d.opcode;
        if (d.name_id == CDISASM_X86_NAME_CALL || d.name_id == CDISASM_X86_NAME_JMP) {
            const bool match = d.operand_count == 1 && o->type == CDISASM_OPERAND_IMMEDIATE && o->imm == address;
            if (match && !ready) return false;
            if (d.name_id == CDISASM_X86_NAME_JMP) return match;
            found = found || match;
            ready = false;
            continue;
        }
        if (d.opcode_groups & CDISASM_GROUP_JUMP) return false;
        /* Ignore only instructions with no implicit register writes. */
        if (d.name_id != CDISASM_X86_NAME_MOV && d.name_id != CDISASM_X86_NAME_LEA && d.name_id != CDISASM_X86_NAME_NOP) ready = false;
        for (unsigned k = 0; k < d.operand_count; ++k) {
            unsigned bits;
            if (o[k].type != CDISASM_OPERAND_REGISTER || !(o[k].access & CDISASM_OPERAND_ACCESS_WRITE) || general(o[k].reg, &bits) != (int)slot) continue;
            ready = bits == 64 && d.name_id == CDISASM_X86_NAME_LEA && d.operand_count == 2 && o[1].base_reg == CDISASM_X86_REG_RIP &&
                    !o[1].index_reg && at + o[1].imm == w->literal;
        }
    }
    return false;
}
/* A SysV AMD64 va_list is a descriptor, not a cursor into the caller's
 * stack. Check the descriptor that actually reaches a vprintf reader,
 * including its incoming stack pointer and both register save areas. */
static const unsigned sysv_gprs[] = {7, 6, 2, 1, 8, 9};
static bool sysv_reader(walk *w, uint64_t address, int64_t vectors)
{
    xxdecompiler_prototype p = {0};
    if (!w->lookup(w->user, address, &p) || p.variadic || p.does_not_return || p.result != 'i') return false;
    size_t i = 0;
    while (i < sizeof(readers) / sizeof(*readers) && strcmp(readers[i].name, p.name)) ++i;
    if (i == sizeof(readers) / sizeof(*readers) || readers[i].kind != 'P') return false;
    const unsigned last = readers[i].list, format = readers[i].format;
    if (last > 6 || strlen(p.parameters) != last || p.parameters[last - 1] != 'p' || p.parameters[format - 1] != 'p') return false;
    const held list = w->reg[sysv_gprs[last - 1]], text = w->reg[sysv_gprs[format - 1]];
    if (list.is != PLACE || list.value < w->reg[4].value || list.value > -24 || text.is != ENTRY) return false;
    const held *const cursor = word_at(w, list.value);
    if (!cursor || cursor[0].is != LITERAL || cursor[1].is != PLACE || cursor[1].value != 8 || cursor[2].is != PLACE) return false;
    /* Only named integer arguments. The first unused vector is XMM0. */
    const uint64_t offsets = (uint64_t)cursor[0].value;
    const unsigned gp = (uint32_t)offsets;
    if (offsets >> 32 != 48 || !gp || gp > 48 || gp % 8 || text.value >= gp / 8) return false;
    const int64_t saved = cursor[2].value;
    if (saved < w->reg[4].value || saved + 48 != vectors || saved + 176 > 0) return false;
    for (unsigned j = gp / 8; j < 6; ++j) {
        const held *const slot = word_at(w, saved + 8 * j);
        if (!slot || slot->is != ENTRY || slot->value != j) return false;
    }
    for (unsigned j = 0; j + 1 < last; ++j) {
        const held v = w->reg[sysv_gprs[j]];
        if (v.is == PLACE || !use(w, v)) return false;
        if (v.is == ENTRY) w->letters[v.value] = p.parameters[j];
    }
    w->fixed = (int)(gp / 8);
    w->format = (int)text.value + 1;
    w->list_kind = 'P';
    w->result = p.result;
    return true;
}
/* AL guards eight consecutive XMM saves and no other work. */
static bool sysv_vectors(walk *w, uint64_t *at, int64_t *start)
{
    cdisasm_instruction d;
    uint32_t length = xdc_x86_decode_at(&w->image, *at, &d);
    if (!length || d.name_id != CDISASM_X86_NAME_JE || d.operand_count != 1 || d.opcode[0].type != CDISASM_OPERAND_IMMEDIATE) return false;
    const uint64_t end = d.opcode[0].imm;
    *at += length;
    for (unsigned j = 0; j < 8; ++j) {
        bool stack;
        int64_t offset;
        length = xdc_x86_decode_at(&w->image, *at, &d);
        if (!length || d.name_id != CDISASM_X86_NAME_MOVAPS || d.operand_count != 2 || d.opcode[0].type != CDISASM_OPERAND_MEMORY ||
            d.opcode[1].type != CDISASM_OPERAND_REGISTER || d.opcode[1].reg != CDISASM_X86_REG_XMM0 + j ||
            !operand_place(w, d.opcode, &stack, &offset) || !stack) return false;
        if (!j) *start = offset;
        if (offset != *start + j * 16 || offset < w->reg[4].value || offset > -16) return false;
        *at += length;
    }
    return *at == end;
}
static bool sysv_wrapper(walk *w, uint64_t address)
{
    const xxdecompiler_source_function *f = w->image_of;
    int64_t vectors = 0;
    w->word = 8;
    w->image = (xdc_x86_image){f->image_code, f->image_valid, f->image_size, f->image_address, 64, .sysv = true, .cache = f->code_cache};
    w->reg[4].is = PLACE;
    for (unsigned i = 0; i < 6; ++i) w->reg[sysv_gprs[i]] = (held){ENTRY, i};
    for (unsigned i = 0; i < STEPS; ++i) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(&w->image, address, &d);
        if (!length) return false;
        address += length;
        const cdisasm_opcode *const p = d.opcode;
        bool done = false;
        if (w->fixed) {
            /* The reader's result is still in EAX at RET. */
            if (d.name_id != CDISASM_X86_NAME_RET && d.name_id != CDISASM_X86_NAME_LEAVE && d.name_id != CDISASM_X86_NAME_NOP &&
                !(d.name_id == CDISASM_X86_NAME_POP && p->reg != CDISASM_X86_REG_RAX) &&
                !(d.name_id == CDISASM_X86_NAME_ADD && p->reg == CDISASM_X86_REG_RSP)) return false;
        } else if (d.name_id == CDISASM_X86_NAME_TEST && d.operand_count == 2 && p[0].type == CDISASM_OPERAND_REGISTER &&
                   p[1].type == CDISASM_OPERAND_REGISTER && p[0].reg == CDISASM_X86_REG_AL && p[1].reg == CDISASM_X86_REG_AL) {
            if (vectors || w->result || !sysv_vectors(w, &address, &vectors)) return false;
            continue;
        } else if (d.name_id == CDISASM_X86_NAME_CALL) {
            if (!vectors || d.operand_count != 1 || p->type != CDISASM_OPERAND_IMMEDIATE || !sysv_reader(w, p->imm, vectors)) return false;
            continue;
        } else if (d.name_id == CDISASM_X86_NAME_MOVABS && d.operand_count == 2 && p[1].type == CDISASM_OPERAND_IMMEDIATE) {
            /* Clang sets gp_offset and fp_offset with one qword. */
            if (p->type != CDISASM_OPERAND_REGISTER || p->size != 8 || !write(w, p, 8, (held){LITERAL, (int64_t)p[1].imm})) return false;
            continue;
        } else if (d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && p->type == CDISASM_OPERAND_MEMORY) {
            bool stack;
            int64_t offset;
            if (!operand_place(w, p, &stack, &offset) || !stack || (vectors && offset < vectors + 128 && offset + p->size > vectors)) return false;
            if (p->size == 4 && p[1].type == CDISASM_OPERAND_IMMEDIATE) {
                /* GCC may initialize the two offsets in either order. */
                if (offset % 4) return false;
                const unsigned shift = (offset & 4) ? 32 : 0;
                held *const pair = word_at(w, offset - (offset & 4));
                if (!pair) return false;
                const uint64_t before = pair->is == LITERAL ? (uint64_t)pair->value : 0;
                *pair = (held){LITERAL, (int64_t)((before & ~((uint64_t)UINT32_MAX << shift)) | ((uint64_t)(uint32_t)p[1].imm << shift))};
                continue;
            }
        } else if (d.name_id != CDISASM_X86_NAME_ENDBR64 && d.name_id != CDISASM_X86_NAME_NOP && d.name_id != CDISASM_X86_NAME_MOV &&
                   d.name_id != CDISASM_X86_NAME_LEA && !(d.name_id == CDISASM_X86_NAME_SUB && p->reg == CDISASM_X86_REG_RSP && !vectors) &&
                   !(d.name_id == CDISASM_X86_NAME_PUSH && !vectors)) return false;
        if (!step(w, &d, &done)) return false;
        if (done) return w->fixed != 0;
    }
    return false;
}
#endif

bool xxdecompiler_prototype_body_is_vfprintf(const xxdecompiler_source_function *image, uint64_t address, xxdecompiler_prototype_lookup lookup, void *user)
{
#if XXDECOMPILER_ENABLE_X86
    if (!image || !lookup || !image->image_code || image->family != XXDECOMPILER_FAMILY_X86 ||
        image->mode != XXDECOMPILER_X86_64 || image->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS ||
        image->system != XXDECOMPILER_SOURCE_SYSTEM_WINDOWS) return false;
    xxdecompiler_prototype_target target;
    xxdecompiler_prototype_target_of(image, &target);
    uint32_t paths = 48;
    /* As in passing_call, the list itself must be an incoming parameter. */
    walk w = {.paths = &paths, .image_of = image, .target = &target, .lookup = lookup, .user = user, .depth = 1, .check_vfprintf = true};
    return follow(&w, address) && !w.fixed && w.list_kind == 'P' && w.format == 2 && w.list == 3 &&
           w.used == 3 && w.letters[0] == 'p' && w.result == 'i';
#else
    (void)image, (void)address, (void)lookup, (void)user;
    return false;
#endif
}

bool xxdecompiler_prototype_of_wrapper(const xxdecompiler_source_function *image, uint64_t address, xxdecompiler_prototype_lookup lookup, void *user, xxdecompiler_prototype *found)
{
#if XXDECOMPILER_ENABLE_X86
    xxdecompiler_prototype_target target;
    walk w;
    uint32_t paths = 48;
    if (!image || !lookup || !found || !image->image_code || image->family != XXDECOMPILER_FAMILY_X86) return false;
    const bool sysv = image->mode == XXDECOMPILER_X86_64 && image->abi == XXDECOMPILER_SOURCE_ABI_X64_SYSV && image->system == XXDECOMPILER_SOURCE_SYSTEM_LINUX;
    if (!sysv && (image->system != XXDECOMPILER_SOURCE_SYSTEM_WINDOWS ||
                  (image->mode != XXDECOMPILER_X86_32 && !(image->mode == XXDECOMPILER_X86_64 && image->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS)))) return false;
    xxdecompiler_prototype_target_of(image, &target);
    memset(&w, 0, sizeof(w));
    w.paths = &paths, w.image_of = image, w.target = &target, w.lookup = lookup, w.user = user;
    /* The variable arguments are all behind the last one the code uses. */
    if (!(sysv ? sysv_wrapper(&w, address) : follow(&w, address))) return false;
    if (!w.fixed || w.fixed > XXDECOMPILER_PROTOTYPE_PARAMETERS || w.used >> w.fixed || w.format > w.fixed) return false;
    if (w.literal) {
        if (!caller_format(&w, address)) return false;
        w.format = w.fixed;
        w.letters[w.fixed - 1] = 'p';
    }
    if (strchr("dfqQ", w.result) && !(w.word == 8 && w.result == 'Q')) return false;
    memset(found, 0, sizeof(*found));
    found->result = w.result == 'Q' || w.result == 'p' ? 'Q' : 'i';
    for (int i = 0; i < w.fixed; ++i) found->parameters[i] = w.letters[i] ? w.letters[i] : w.word == 8 ? 'Q' : 'u';
    found->variadic = true;
    found->format = w.list_kind == 'w' || w.list_kind == 'x' ? XXDECOMPILER_FORMAT_WSPRINTF : XXDECOMPILER_FORMAT_PRINTF;
    found->format_wide = w.list_kind == 'W' || w.list_kind == 'x';
    found->format_parameter = (unsigned char)w.format;
    return true;
#else
    (void)image, (void)address, (void)lookup, (void)user, (void)found;
    return false;
#endif
}
