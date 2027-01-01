/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * A function with handlers as code without exceptions: see the header. */
#include <xxdecompiler/xxdecompiler_eh_flat.h>
#include "xxdecompiler_eh.h"
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
#endif
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_QUIET = 256, MOST_SITES = 400, MOST_CONTEXTS = 1200, MOST_STEPS = 40000, FUNCLET_ROOM = 0x88 };
#define NONE UINT32_MAX

/* One copy of code: the function's own, or a handler's behind one test. */
typedef struct context {
    uint32_t parent;   /* What it does not have is looked for there. */
    uint32_t back;     /* A funclet: the label its return leads to; else NONE. */
    uint32_t handler;  /* A funclet of a catch, or the catch of a landing pad, or NONE. */
    bool cleans;       /* A clean-up: what throws in there ends the program. */
    uint32_t site;
    int32_t away;      /* From RSP where it begins to the function's frame, if no register has that. */
} context;
typedef struct xxdecompiler_eh_place {
    uint32_t context;
    bool copied;
    uint64_t from;
    uint32_t to; /* Offset in the new code. */
    uint32_t next;
} place;
typedef struct work {
    uint32_t context;
    int32_t depth; /* How much lower RSP is than where the context begins (funclets). */
    uint64_t from;
} work;
/* A rel32 to be filled in: at old code of a context, or at a label. */
typedef struct fix {
    uint32_t at;
    uint32_t context, label;
    uint64_t from;
} fix;
#if XXDECOMPILER_ENABLE_X86
typedef struct dispatch {
    uint32_t context;
    uint64_t from, low, end;
    xdc_x86_switch table;
    size_t offset;
} dispatch;
#endif
typedef struct writer {
    const xxdecompiler_eh_flatten_input *in;
    xxdecompiler_eh_flat *flat;
    size_t size, room; /* Of the code. */
    context *contexts;
    place *places;
    work *works;
    fix *fixes;
#if XXDECOMPILER_ENABLE_X86
    dispatch *tables;
    size_t table_count, table_room;
#endif
    uint32_t *labels; /* Offsets, NONE while unknown. */
    uint32_t *waiting; /* Sites whose handlers are not written yet. */
    size_t context_count, context_room, place_count, place_room, work_count, work_room, fix_count, fix_room, label_count, label_room, waiting_count, waiting_room, site_room, clause_room, steps;
    uint32_t buckets[4096];
    uint32_t *site_labels, *site_contexts;
    int32_t *site_away;
    uint32_t *orders; /* The handlers each site meets, */
    uint32_t *site_order; /* from here; one more entry than sites. */
    size_t order_count, order_room;
    uint64_t quiet[MOST_QUIET]; /* Functions known to throw nothing, or being looked at; */
    bool loud[MOST_QUIET];      /* or known to. */
    size_t quiet_count;
    unsigned char *met; /* By handler. 1: of a call that throws nothing, 2: of one that may throw. */
    bool synchronous_leaf; /* No reachable call or transfer outside the function. */
    bool failed;
    char *message;
    size_t message_size;
} writer;

static bool fail(writer *w, const char *format, ...)
{
    if (!w->failed && w->message && w->message_size) {
        va_list list;
        va_start(list, format);
        vsnprintf(w->message, w->message_size, format, list);
        va_end(list);
    }
    w->failed = true;
    return false;
}
#if XXDECOMPILER_ENABLE_X86
static bool grow(writer *w, void **items, size_t *room, size_t count, size_t each)
{
    if (count < *room) return true;
    const size_t more = *room ? *room * 2 : 64;
    void *grown = realloc(*items, more * each);
    if (!grown) return fail(w, "out of memory");
    *items = grown;
    *room = more;
    return true;
}
#define ADD(w, items, count, room, ...) (grow(w, (void **)&(items), &(room), (count), sizeof(*(items))) ? ((items)[(count)++] = __VA_ARGS__, true) : false)

/* ---- bytes ---- */
static void put(writer *w, const uint8_t *bytes, size_t n)
{
    if (w->size + n > w->room) {
        fail(w, "its handlers are too long to be written out for every call");
        return;
    }
    memcpy(w->in->out + w->size, bytes, n);
    w->size += n;
}
#define PUT(w, ...) put(w, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))
static void put32(writer *w, uint32_t v) { PUT(w, (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)); }
static uint64_t here(const writer *w) { return w->in->address + w->size; }
/* A 4-byte distance from the end of the instruction, `behind` bytes after it. */
static void put_distance(writer *w, uint64_t to, unsigned behind) { put32(w, (uint32_t)(to - (here(w) + 4 + behind))); }
static uint32_t new_label(writer *w)
{
    const uint32_t label = (uint32_t)w->label_count;
    return ADD(w, w->labels, w->label_count, w->label_room, NONE) ? label : 0;
}
static void put_label(writer *w, uint32_t label)
{
    if (label < w->label_count) w->labels[label] = (uint32_t)w->size;
}
static void refer_label(writer *w, uint32_t label)
{
    (void)ADD(w, w->fixes, w->fix_count, w->fix_room, (fix){(uint32_t)w->size, NONE, label, 0});
    put32(w, 0);
}

/* ---- what is where ---- */
static unsigned bucket(uint32_t context, uint64_t from) { return (unsigned)((from * 0x9e3779b1u ^ context * 0x85ebca77u) >> 7 & 4095); }
static uint32_t own_place(const writer *w, uint32_t c, uint64_t from)
{
    for (uint32_t i = w->buckets[bucket(c, from)]; i != NONE; i = w->places[i].next)
        if (w->places[i].context == c && w->places[i].from == from) return w->places[i].to;
    return NONE;
}
static uint32_t find_place(const writer *w, uint32_t c, uint64_t from)
{
    for (; c != NONE; c = w->contexts[c].parent) {
        const uint32_t to = own_place(w, c, from);
        if (to != NONE) return to;
        /* A shared x86 catch tail runs on a different stack at each
         * nesting depth. Only the explicit funclet return changes back
         * to the parent context. */
        if (c && w->in->eh->calls_unknown && w->contexts[c].back != NONE) break;
    }
    return NONE;
}
static void put_place(writer *w, uint32_t c, uint64_t from)
{
    const unsigned b = bucket(c, from);
    const uint32_t i = (uint32_t)w->place_count;
    if (ADD(w, w->places, w->place_count, w->place_room, (place){c, false, from, (uint32_t)w->size, w->buckets[b]})) w->buckets[b] = i;
}
/* A jump's distance to old code, as the context has it. */
static void refer(writer *w, uint32_t c, uint64_t from, int32_t depth)
{
    (void)(ADD(w, w->fixes, w->fix_count, w->fix_room, (fix){(uint32_t)w->size, c, NONE, from}) && ADD(w, w->works, w->work_count, w->work_room, (work){c, depth, from}));
    put32(w, 0);
}
static uint32_t new_context(writer *w, uint32_t parent, uint32_t back, uint32_t handler, bool cleans, uint32_t site, int32_t away)
{
    if (w->context_count >= MOST_CONTEXTS) return fail(w, "it has too many handlers for its calls"), 0;
    const uint32_t c = (uint32_t)w->context_count;
    return ADD(w, w->contexts, w->context_count, w->context_room, (context){parent, back, handler, cleans, site, away}) ? c : 0;
}

/* ---- the tables ---- */
static const xxdecompiler_eh_state *state_at(const xxdecompiler_eh_function *eh, uint64_t address)
{
    for (size_t i = 0; i < eh->range_count; i++)
        if (address >= eh->ranges[i].begin && address < eh->ranges[i].end) return eh->ranges[i].state == XXDECOMPILER_EH_NONE ? NULL : eh->states + eh->ranges[i].state;
    return NULL;
}
static bool in_code(const writer *w, uint64_t address) { return address >= w->in->code->address && address - w->in->code->address < w->in->code->size; }
static const char *name_at(const writer *w, uint64_t address) { return w->in->code->name_at ? w->in->code->name_at(w->in->code->context, address) : NULL; }
static bool is(const char *name, const char *wanted)
{
    if (!name) return false;
    while (*name == '_') name++;
    return !strcmp(name, wanted);
}
/* __security_check_cookie: it returns, or the program ends. */
static bool checks_cookie(const xxdecompiler_eh_code *code, uint64_t address)
{
    if (address < code->address || address - code->address + 24 > code->size) return false;
    const uint8_t *p = code->data + (size_t)(address - code->address);
    if (*p == 0x48) p++;
    if (p[0] != 0x3b || p[1] != 0x0d) return false; /* CMP RCX/ECX,[cookie]; JNE */
    p += 6;
    if (*p == 0xf2) p++;
    if (p[0] != 0x75) return false;
    p += 2;
    if (*p == 0xf2) p++;
    return code->mode == 64 ? p[0] == 0x48 && p[1] == 0xc1 && p[2] == 0xc1 && p[3] == 0x10 : p[0] == 0xc3; /* ROL RCX,16 or RET */
}
/* Whether no exception can leave the function at `address`, by its own code. */
static bool throws_nothing(writer *w, uint64_t address, unsigned deep, unsigned *steps)
{
    enum { MOST_STARTS = 48, MOST_CODE = 600 };
    const xxdecompiler_eh_code *code = w->in->code;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = code->mode};
    const uint64_t mask = code->mode == 32 ? UINT32_MAX : UINT64_MAX;
    uint64_t starts[MOST_STARTS], seen[MOST_STARTS];
    size_t start_count = 0, seen_count = 0;
    for (size_t i = 0; i < w->quiet_count; i++)
        if (w->quiet[i] == address) return !w->loud[i];
    if ((w->in->cannot_throw && w->in->cannot_throw(w->in->context, address)) || checks_cookie(code, address)) return true;
    if (w->in->imported && w->in->imported(w->in->context, address)) return false;
    if (deep > 12 || w->quiet_count == MOST_QUIET) return false;
    const size_t own = w->quiet_count++;
    w->quiet[own] = address;
    w->loud[own] = false; /* One that calls itself does not throw for that. */
    bool good = true;
    starts[start_count++] = address;
    while (good && start_count) {
        uint64_t at = starts[--start_count];
        bool known = false;
        for (size_t i = 0; i < seen_count; i++) known = known || seen[i] == at;
        if (known) continue;
        if (seen_count == MOST_STARTS) good = false;
        else seen[seen_count++] = at;
        for (unsigned n = 0; good; n++) {
            cdisasm_instruction d;
            if (n > MOST_CODE || ++*steps > 20000 || !xdc_x86_decode_at(&image, at, &d) || !d.opcode_size) {
                good = false;
                break;
            }
            const cdisasm_opcode *const o = d.opcode;
            const bool call = d.name_id == CDISASM_X86_NAME_CALL, jump = !call && (d.opcode_groups & CDISASM_GROUP_JUMP);
            const bool direct = (call || jump) && d.operand_count == 1 && o[0].type == CDISASM_OPERAND_IMMEDIATE && (o[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE);
            const uint64_t target = direct ? o[0].imm & mask : 0;
            at += d.opcode_size;
            if (d.name_id == CDISASM_X86_NAME_RET || d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2 || d.name_id == CDISASM_X86_NAME_HLT) break;
            if (d.name_id == CDISASM_X86_NAME_SYSCALL || d.name_id == CDISASM_X86_NAME_INT) good = false;
            if (!call && !jump) continue;
            const bool leaves = direct && (call || (w->in->function_at && w->in->function_at(w->in->context, target)));
            if (!direct || (leaves && !throws_nothing(w, target, deep + 1, steps))) good = false;
            if (jump && !leaves) {
                if (start_count == MOST_STARTS) good = false;
                else starts[start_count++] = target;
            }
            if (jump && d.name_id == CDISASM_X86_NAME_JMP) break;
        }
    }
    if (!good) {
        /* What may have relied on this one meanwhile is asked again. */
        size_t kept = own + 1;
        w->loud[own] = true;
        for (size_t i = kept; i < w->quiet_count; i++)
            if (w->loud[i]) w->quiet[kept] = w->quiet[i], w->loud[kept++] = true;
        w->quiet_count = kept;
    }
    return good;
}
/* The handlers an exception of a call meets, first one first. False: none. */
static bool order_at(writer *w, uint32_t c, uint64_t address)
{
    const xxdecompiler_eh_function *eh = w->in->eh;
    const xxdecompiler_eh_state *s = state_at(eh, address);
    const size_t before = w->order_count;
    if (eh->itanium || !c) {
        for (uint32_t k = 0; s && k < s->count; k++) (void)ADD(w, w->orders, w->order_count, w->order_room, eh->order[s->first + k]);
        return w->order_count > before;
    }
    if (eh->funclets_unknown) return fail(w, "what an exception in a handler meets could not be read");
    /* In a clean-up nothing helps any more. */
    if (w->contexts[c].cleans) return ADD(w, w->orders, w->order_count, w->order_room, NONE);
    /* In a catch: the states of the catch itself, then those around its try block. */
    const xxdecompiler_eh_try *own = NULL;
    for (size_t t = 0; t < eh->try_count; t++)
        if (w->contexts[c].handler >= eh->tries[t].first_handler && w->contexts[c].handler - eh->tries[t].first_handler < eh->tries[t].handler_count) own = eh->tries + t;
    if (!own || (size_t)own->catch_high >= eh->state_count) return fail(w, "a catch belongs to no try block");
    /* The states of the catch itself lead to the one around its try block. */
    const int32_t around = eh->states[own->low].outer;
    const xxdecompiler_eh_state *from = around >= 0 ? eh->states + around : NULL;
    if (s && s->number > own->high) {
        int32_t at = s->number;
        while (at > own->high && (size_t)at < eh->state_count && eh->states[at].outer < at) at = eh->states[at].outer;
        if (at != around) return fail(w, "the states of its handlers are not in order");
        from = s;
    }
    for (uint32_t k = 0; from && k < from->count; k++) (void)ADD(w, w->orders, w->order_count, w->order_room, eh->order[from->first + k]);
    return w->order_count > before;
}
/* The same as clauses; false: nothing is done, or not understood. */
static bool clauses_at(writer *w, uint32_t at, uint32_t *first, uint32_t *count)
{
    const xxdecompiler_eh_function *eh = w->in->eh;
    bool cleans = false, ended = false;
    *first = (uint32_t)w->flat->clause_count;
    *count = 0;
    for (; at < w->order_count && !ended; at++) {
        const uint32_t i = w->orders[at];
        if (i == NONE) {
            (void)ADD(w, w->flat->clauses, w->flat->clause_count, w->clause_room, (xxdecompiler_eh_clause){XXDECOMPILER_EH_TERMINATE, i, 0, cleans});
            ended = true;
            break;
        }
        const xxdecompiler_eh_handler *h = eh->handlers + i;
        switch (h->kind) {
            case XXDECOMPILER_EH_CLEANUP: cleans = true; continue;
            case XXDECOMPILER_EH_CATCH:
                (void)ADD(w, w->flat->clauses, w->flat->clause_count, w->clause_room, (xxdecompiler_eh_clause){XXDECOMPILER_EH_CATCH, i, 0, cleans});
                ended = !h->type && !h->type_address;
                break;
            case XXDECOMPILER_EH_TERMINATE:
                (void)ADD(w, w->flat->clauses, w->flat->clause_count, w->clause_room, (xxdecompiler_eh_clause){XXDECOMPILER_EH_TERMINATE, i, 0, cleans});
                ended = true;
                break;
            default: return fail(w, "it has a handler that is no catch of C++");
        }
    }
    if (!ended && (cleans || w->flat->clause_count > *first)) (void)ADD(w, w->flat->clauses, w->flat->clause_count, w->clause_room, (xxdecompiler_eh_clause){XXDECOMPILER_EH_CLEANUP, NONE, 0, cleans});
    *count = (uint32_t)w->flat->clause_count - *first;
    return *count != 0;
}
/* A function that the tables run as a clean-up is a destructor, which never throws. */
static bool is_cleanup_function(const writer *w, uint64_t target)
{
    const xxdecompiler_eh_function *eh = w->in->eh;
    for (size_t i = 0; target && i < eh->handler_count; i++)
        if (eh->handlers[i].plain_destructor && eh->handlers[i].address == target) return true;
    return false;
}
/* The handlers from `at` on are met by a call. */
static void meets(writer *w, size_t at, unsigned char how)
{
    for (; at < w->order_count; at++)
        if (w->orders[at] != NONE && w->in->eh->handlers[w->orders[at]].kind != XXDECOMPILER_EH_TERMINATE) w->met[w->orders[at]] |= how;
}
/* Before (or behind) a call: the test whether it throws. Returns whether there is one. */
static bool put_test(writer *w, uint32_t c, uint64_t call, uint64_t next, uint64_t target, bool before, int32_t depth)
{
    uint32_t first, count;
    /* Visual C++'s runtime on x64 looks for the state of the address the call returns to. LLVM before 19
     * starts a range one byte into its first call for that reason, and ends it one byte behind the last. */
    uint64_t asked = call;
    if (!w->in->eh->itanium && w->in->code->mode == 64)
        for (size_t i = 0; i < w->in->eh->range_count; i++)
            if (next >= w->in->eh->ranges[i].begin && next < w->in->eh->ranges[i].end) asked = next;
    if (w->failed) return false;
    if (is_cleanup_function(w, target) || is(name_at(w, target), "cxa_begin_catch") || is(name_at(w, target), "cxa_get_exception_ptr") || is(name_at(w, target), "cxa_end_catch") || is(name_at(w, target), "cxa_allocate_exception") || is(name_at(w, target), "cxa_free_exception")) return false;
    const uint32_t order = (uint32_t)w->order_count;
    /* x64 of Microsoft: a catch without a record throws to the function around it, which order_at knows. */
    bool listed = !w->in->eh->range_count || !(w->in->eh->itanium || w->in->eh->calls_unknown);
    for (size_t i = 0; i < w->in->eh->range_count && !listed; i++) listed = call >= w->in->eh->ranges[i].begin && call < w->in->eh->ranges[i].end;
    /* A throw from the body and a rethrow from a catch may share just
     * the call instruction. On the body path, a preceding PUSH of the
     * exception object cannot change the proven unprotected state. */
    if (!listed && !c && before && !w->in->eh->itanium && w->in->code->mode == 32 && w->place_count >= 2) {
        const place *prev = w->places + w->place_count - 2;
        if (!prev->context && prev->copied && prev->from + 1 == call && prev->to + 1 == w->size &&
            (w->in->out[prev->to] & 0xf8) == 0x50) {
            for (size_t i = 0; i < w->in->eh->range_count; ++i) {
                const xxdecompiler_eh_range *range = w->in->eh->ranges + i;
                if (range->end == call && range->state == NONE) listed = true;
            }
        }
    }
    /* Two x86 catches can share the same non-returning call. The merged
     * instruction has no unique state, but each copy has its own catch
     * context. Without any nested states order_at can use its parent. */
    if (!listed && c && before && !w->in->eh->itanium && w->in->code->mode == 32 && !w->contexts[c].cleans) {
        const xxdecompiler_eh_function *eh = w->in->eh;
        const uint32_t handler = w->contexts[c].handler;
        if (handler < eh->handler_count && eh->handlers[handler].group < eh->try_count) {
            const xxdecompiler_eh_try *own = eh->tries + eh->handlers[handler].group;
            listed = own->catch_high > own->high && own->catch_high - own->high == 1;
        }
    }
    if (!listed) {
        unsigned steps = 0;
        if (target && in_code(w, target) && !(w->in->never_returns && w->in->never_returns(w->in->context, target)) && throws_nothing(w, target, 0, &steps)) return false;
        return fail(w, "which handlers the call at 0x%" PRIx64 " has is not known", call);
    }
    if (!order_at(w, c, asked) || !clauses_at(w, order, &first, &count)) {
        w->order_count = order;
        w->flat->plain_calls++;
        return false;
    }
    unsigned steps = 0;
    const bool ending = count == 1 && w->flat->clauses[first].kind == XXDECOMPILER_EH_TERMINATE;
    if (target && !w->in->code->arm && !(w->in->never_returns && w->in->never_returns(w->in->context, target)) && in_code(w, target) && throws_nothing(w, target, 0, &steps)) {
        meets(w, order, 1);
        w->flat->ending_calls += ending; /* The tables say what would happen all the same. */
        return w->flat->clause_count = first, w->order_count = order, false;
    }
    /* C++ says the same by itself. */
    if (is(name_at(w, target), "ZdlPv") || is(name_at(w, target), "ZdlPvm") || is(name_at(w, target), "ZdlPvj")) return meets(w, order, 1), w->flat->clause_count = first, w->order_count = order, false;
    if (count == 1 && w->flat->clauses[first].kind == XXDECOMPILER_EH_TERMINATE) {
        w->flat->ending_calls++;
        if (!w->in->test_ending) return w->flat->clause_count = first, w->order_count = order, false;
    }
    meets(w, order, 2);
    if (w->flat->site_count >= MOST_SITES) return fail(w, "it has too many calls that may throw");
    const uint32_t site = (uint32_t)w->flat->site_count, label = new_label(w);
    if (!ADD(w, w->flat->sites, w->flat->site_count, w->site_room, (xxdecompiler_eh_site){call, target, first, count, before, c != 0})) return false;
    w->site_labels = (uint32_t *)realloc(w->site_labels, (site + 1) * sizeof(uint32_t));
    w->site_contexts = (uint32_t *)realloc(w->site_contexts, (site + 1) * sizeof(uint32_t));
    w->site_away = (int32_t *)realloc(w->site_away, (site + 1) * sizeof(int32_t));
    w->site_order = (uint32_t *)realloc(w->site_order, (site + 2) * sizeof(uint32_t));
    if (!w->site_order || !w->site_labels || !w->site_contexts || !w->site_away) return fail(w, "out of memory");
    w->site_labels[site] = label;
    w->site_contexts[site] = c;
    w->site_order[site] = order;
    w->site_order[site + 1] = (uint32_t)w->order_count;
    w->site_away[site] = w->contexts[c].away + depth;
    (void)ADD(w, w->waiting, w->waiting_count, w->waiting_room, site);
    const uint64_t marker = w->flat->markers + (uint64_t)site * XXDECOMPILER_EH_SITE;
    PUT(w, 0x83, 0x3d); /* CMP dword [marker],0 */
    if (w->in->code->mode == 64) put_distance(w, marker, 1);
    else put32(w, (uint32_t)marker);
    PUT(w, 0);
    PUT(w, 0x0f, 0x85); /* JNE */
    refer_label(w, label);
    return true;
}

/* ---- instructions ---- */
static bool bytes_of(const writer *w, uint64_t at, const uint8_t **bytes, size_t n)
{
    const xxdecompiler_eh_code *code = w->in->code;
    if (at < code->address || at - code->address >= code->size || code->size - (size_t)(at - code->address) < n) return false;
    *bytes = code->data + (size_t)(at - code->address);
    return true;
}
static void put_call(writer *w, uint64_t target)
{
    PUT(w, 0xe8);
    put_distance(w, target, 0);
}
/* An instruction that is no jump, moved. */
static void put_moved(writer *w, const cdisasm_instruction *d, const uint8_t *bytes)
{
    const unsigned size = d->opcode_size, at = d->encoding.displacement_offset;
    bool relative = false;
    for (unsigned i = 0; i < d->operand_count; i++) relative = relative || (d->opcode[i].type == CDISASM_OPERAND_MEMORY && d->opcode[i].base_reg == CDISASM_X86_REG_RIP);
    if (!relative) {
        if (w->place_count) {
            place *p = &w->places[w->place_count - 1];
            if (p->to == w->size && p->from == d->address) p->copied = true;
        }
        put(w, bytes, size);
        return;
    }
    if (d->encoding.displacement_size != 4 || !at || at + 4 > size || (d->encoding.modrm & 0xc7) != 5) {
        fail(w, "an instruction could not be moved");
        return;
    }
    const uint32_t old = (uint32_t)bytes[at] | (uint32_t)bytes[at + 1] << 8 | (uint32_t)bytes[at + 2] << 16 | (uint32_t)bytes[at + 3] << 24;
    const uint64_t to = d->address + size + (uint64_t)(int64_t)(int32_t)old;
    put(w, bytes, at);
    put_distance(w, to, size - at - 4);
    put(w, bytes + at + 4, size - at - 4);
}
static bool is_register(const cdisasm_opcode *o, unsigned reg) { return o->type == CDISASM_OPERAND_REGISTER && o->reg == reg; }
/* x86: ESP as a handler `level` deep has it, or the function itself (0). */
static void put_esp(writer *w, uint32_t level)
{
    PUT(w, 0x8d, 0xa5); /* LEA ESP,[EBP-n] */
    put32(w, 0u - (w->in->stack + level * FUNCLET_ROOM));
}
static uint32_t level_of(const writer *w, uint32_t c)
{
    uint32_t level = 0;
    for (; c && c != NONE; c = w->contexts[c].parent) level++;
    return level;
}
static void put_rsp(writer *w, int32_t by) /* ADD or SUB RSP: only where no flags are wanted. */
{
    PUT(w, 0x48, 0x81, by < 0 ? 0xec : 0xc4);
    put32(w, by < 0 ? 0u - (uint32_t)by : (uint32_t)by);
}
/* The debugger's copy of the frame's address at entry to a Win64 funclet. */
static bool frame_copy(const cdisasm_instruction *d)
{
    const cdisasm_opcode *o = d->opcode;
    return d->name_id == CDISASM_X86_NAME_MOV && d->operand_count == 2 && is_register(o + 1, CDISASM_X86_REG_RDX) &&
           o[0].type == CDISASM_OPERAND_MEMORY && o[0].base_reg == CDISASM_X86_REG_RSP && !o[0].index_reg && o[0].imm == 16;
}
/* A funclet has the function's frame in RBP, which it saves and sets. Where
 * RBP is the function's own frame register it has that value already; else the
 * frame is as far from RSP as `away`, and is reached from there. So RBP needs
 * no saving. Returns whether the instruction was one for that. */
static bool put_in_funclet(writer *w, const cdisasm_instruction *d, const uint8_t *bytes, int32_t away, int32_t *depth)
{
    const cdisasm_opcode *const o = d->opcode;
    const bool kept = w->in->frame_register == 5;
    if (w->in->code->mode == 32) { /* EBP is the function's; ESP is set anew behind the handler. */
        if (is_register(o, CDISASM_X86_REG_EBP) && d->operand_count && d->name_id != CDISASM_X86_NAME_PUSH && d->name_id != CDISASM_X86_NAME_CMP && d->name_id != CDISASM_X86_NAME_TEST) fail(w, "a handler uses EBP for something else");
        return false;
    }
    if (w->in->frame_register >= 0 && !kept) return fail(w, "the function's frame is not in RBP"), true;
    if (d->name_id == CDISASM_X86_NAME_PUSH) {
        *depth += 8;
        if (is_register(o, CDISASM_X86_REG_RBP)) return put_rsp(w, -8), true;
        return false;
    }
    if (d->name_id == CDISASM_X86_NAME_POP) {
        *depth -= 8;
        if (is_register(o, CDISASM_X86_REG_RBP)) return put_rsp(w, 8), true;
        return false;
    }
    if (d->operand_count == 2 && is_register(o, CDISASM_X86_REG_RSP) && o[1].type == CDISASM_OPERAND_IMMEDIATE) {
        if (d->name_id == CDISASM_X86_NAME_SUB) *depth += (int32_t)o[1].imm;
        else if (d->name_id == CDISASM_X86_NAME_ADD) *depth -= (int32_t)o[1].imm;
        else fail(w, "a handler moves the stack in a way not known");
        return false;
    }
    if (d->operand_count == 2 && is_register(o, CDISASM_X86_REG_RSP) && d->name_id != CDISASM_X86_NAME_CMP && d->name_id != CDISASM_X86_NAME_TEST) return fail(w, "a handler moves the stack in a way not known"), true;
    if (!*depth && frame_copy(d)) return true;
    if (d->operand_count == 2 && is_register(o, CDISASM_X86_REG_RBP)) {
        const int64_t offset = kept ? w->in->frame_offset : 0;
        if (d->name_id == CDISASM_X86_NAME_MOV && is_register(o + 1, CDISASM_X86_REG_RDX) && !offset) return true;
        if (d->name_id == CDISASM_X86_NAME_LEA && o[1].base_reg == CDISASM_X86_REG_RDX && !o[1].index_reg && (int64_t)(int32_t)o[1].imm == offset) return true;
        return fail(w, "a handler uses RBP for something else"), true;
    }
    if (kept) return false;
    bool uses = false;
    for (unsigned i = 0; i < d->operand_count; i++) {
        if (is_register(o + i, CDISASM_X86_REG_RBP) || is_register(o + i, CDISASM_X86_REG_EBP) || (o[i].type == CDISASM_OPERAND_MEMORY && o[i].index_reg == CDISASM_X86_REG_RBP)) return fail(w, "a handler uses RBP for something else"), true;
        uses = uses || (o[i].type == CDISASM_OPERAND_MEMORY && o[i].base_reg == CDISASM_X86_REG_RBP);
    }
    if (!uses) return false;
    const unsigned modrm = d->encoding.modrm_offset, sib = d->encoding.sib_offset, place = d->encoding.displacement_offset, size = d->encoding.displacement_size, form = d->encoding.modrm >> 6;
    if (!modrm || (form != 1 && form != 2) || (size != 1 && size != 4) || (unsigned)(d->encoding.modrm & 7) != (sib ? 4u : 5u) || (sib && (d->encoding.sib & 7) != 5) || bytes[0] == 0x62) return fail(w, "an instruction of a handler could not be moved"), true;
    const int32_t old = size == 1 ? (int8_t)bytes[place] : (int32_t)((uint32_t)bytes[place] | (uint32_t)bytes[place + 1] << 8 | (uint32_t)bytes[place + 2] << 16 | (uint32_t)bytes[place + 3] << 24);
    put(w, bytes, modrm);
    PUT(w, (uint8_t)((d->encoding.modrm & 0x38) | 0x84), (uint8_t)(sib ? (d->encoding.sib & 0xf8) | 4 : 0x24));
    put32(w, (uint32_t)(old + away + *depth));
    put(w, bytes + place + size, d->opcode_size - place - size);
    return true;
}
/* An instruction with such a word (the address of a variable of another
 * module) with a load of it instead; its size, or 0. */
static unsigned put_replaced(writer *w, uint64_t at)
{
    const uint8_t *p;
    if (w->in->code->mode != 32 || !w->in->replaced || !bytes_of(w, at, &p, 8)) return 0;
    const unsigned before = p[0] == 0xc7 && p[1] == 0x04 && p[2] == 0x24 ? 3 : p[0] == 0xc7 && p[1] == 0x44 && p[2] == 0x24 ? 4 : (p[0] & 0xf8) == 0xb8 ? 1 : 0;
    for (unsigned i = 0; i < before; i++)
        if (w->in->code->valid && !w->in->code->valid[(size_t)(at - w->in->code->address) + i]) return 0;
    const uint64_t slot = before ? w->in->replaced(w->in->context, at + before) : 0;
    if (!slot) return 0;
    if (before == 1) {
        PUT(w, 0x8b, (uint8_t)(0x05 | (p[0] & 7) << 3)); /* MOV r,[slot] */
        put32(w, (uint32_t)slot);
        return 5;
    }
    PUT(w, 0x50, 0xa1); /* PUSH EAX; MOV EAX,[slot]; MOV [ESP+4+n],EAX; POP EAX */
    put32(w, (uint32_t)slot);
    PUT(w, 0x89, 0x84, 0x24);
    put32(w, 4 + (before == 4 ? (uint32_t)(int32_t)(int8_t)p[3] : 0));
    PUT(w, 0x58);
    return before + 4;
}
static const xxdecompiler_eh_handler *catch_of(const writer *w, uint32_t c) { return w->contexts[c].handler == NONE ? NULL : w->in->eh->handlers + w->contexts[c].handler; }
/* A Win64 catch returns a continuation address or index in RAX. If the
 * function only unwinds its stack from there to RET, this path supplies no
 * integer result. Stop at any other instruction, including a result reload. */
static bool x64_catch_epilogue(const writer *w, uint64_t at)
{
    const xxdecompiler_eh_code *code = w->in->code;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = code->mode};
    if (at < w->in->eh->address) return false;
    for (unsigned i = 0; i < 16 && at < w->in->end; i++) {
        cdisasm_instruction d;
        if (!xdc_x86_decode_at(&image, at, &d) || !d.opcode_size || d.opcode_size > w->in->end - at) return false;
        const cdisasm_opcode *o = d.opcode;
        if (d.name_id == CDISASM_X86_NAME_RET) return true;
        if (d.name_id == CDISASM_X86_NAME_POP && o->type == CDISASM_OPERAND_REGISTER && o->size == 8) {
            const unsigned r = o->reg - CDISASM_X86_REG_RAX;
            if (r >= 16 || !(0xf0e8u & (1u << r))) return false;
        } else if (d.name_id != CDISASM_X86_NAME_NOP &&
                   !(d.name_id == CDISASM_X86_NAME_ADD && d.operand_count == 2 && is_register(o, CDISASM_X86_REG_RSP) &&
                     o[1].type == CDISASM_OPERAND_IMMEDIATE)) return false;
        at += d.opcode_size;
    }
    return false;
}
/* An x86 catch can return through a little adapter that reloads the
 * result and jumps to the common epilogue. Keep that reload in each
 * copy of the handler instead of connecting otherwise separate cases. */
static uint64_t put_return_adapter(writer *w, uint64_t at)
{
    const xxdecompiler_eh_code *code = w->in->code;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = code->mode};
    const uint64_t start = at;
    for (unsigned i = 0; i < 16; ++i) {
        cdisasm_instruction d;
        if (find_place(w, 0, at) != NONE || !xdc_x86_decode_at(&image, at, &d) || !d.opcode_size) break;
        const cdisasm_opcode *o = d.opcode;
        if (d.name_id == CDISASM_X86_NAME_JMP && d.operand_count == 1 && o->type == CDISASM_OPERAND_IMMEDIATE &&
            (o->flags & CDISASM_OPERAND_FLAG_PC_RELATIVE) && find_place(w, 0, (uint32_t)o->imm) != NONE) {
            put(w, code->data + (size_t)(start - code->address), (size_t)(at - start));
            return (uint32_t)o->imm;
        }
        if (d.name_id != CDISASM_X86_NAME_NOP &&
            !(d.name_id == CDISASM_X86_NAME_MOV && d.operand_count == 2 && o[0].type == CDISASM_OPERAND_REGISTER &&
              o[0].size == 4 && o[0].reg != CDISASM_X86_REG_EBP && o[0].reg != CDISASM_X86_REG_ESP &&
              o[1].type == CDISASM_OPERAND_MEMORY && o[1].base_reg == CDISASM_X86_REG_EBP && !o[1].index_reg && !o[1].segment_reg)) break;
        at += d.opcode_size;
    }
    return start;
}
/* A catch may throw into another catch which returns straight to the
 * function. The skipped funclet's epilogue is then the unwinder's job.
 * Reload nonvolatile registers pushed in its prologue, from the slots
 * left above the throwing call's home area. RBP is handled separately
 * by put_in_funclet. */
static void put_unwind_pushes(writer *w, uint32_t c, uint32_t site, int32_t away)
{
    const xxdecompiler_eh_code *code = w->in->code;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = code->mode};
    const uint64_t start = catch_of(w, c)->address;
    int64_t slot = w->contexts[c].away;
    unsigned remaining = 0xf0e8u; /* RBX, RBP, RSI, RDI, R12-R15. */
    for (uint64_t at = start; at < w->flat->sites[site].call;) {
        cdisasm_instruction d;
        if (!xdc_x86_decode_at(&image, at, &d) || !d.opcode_size) break;
        const bool copy = at == start && frame_copy(&d);
        at += d.opcode_size;
        if (copy) continue;
        const cdisasm_opcode *o = d.opcode;
        if (d.name_id != CDISASM_X86_NAME_PUSH || o->type != CDISASM_OPERAND_REGISTER || o->size != 8) break;
        const unsigned r = o->reg - CDISASM_X86_REG_RAX;
        if (r >= 16 || !(remaining & (1u << r))) break;
        remaining &= ~(1u << r);
        slot += 8;
        if (slot + 32 > w->site_away[site]) break;
        if (r == 5) continue;
        PUT(w, r < 8 ? 0x48 : 0x4c, 0x8b, (uint8_t)(0x84 | (r & 7) << 3), 0x24); /* MOV r,[RSP+n] */
        put32(w, (uint32_t)(away - slot));
    }
}
/* The way back from a catch's funclet: the function goes on where the table or the code says. */
static void put_resume(writer *w, uint32_t c, unsigned selected_resume)
{
    const xxdecompiler_eh_handler *h = catch_of(w, c);
    uint32_t to = c, site = NONE;
    if (!h->resume_complete) {
        fail(w, "where the function goes on after a catch is not known");
        return;
    }
    if (!h->resume_count) { /* It never returns. */
        put_call(w, w->flat->terminate);
        return;
    }
    /* A catch in a catch may go on in the outer one's code; else in the function's. */
    for (bool inside = false; !inside && to;) {
        site = w->contexts[to].site;
        to = w->contexts[to].parent;
        const xxdecompiler_eh_handler *const outer = catch_of(w, to);
        const uint64_t address = h->resume[selected_resume == NONE ? 0 : selected_resume];
        inside = outer && address >= outer->address && address < outer->end;
        if (outer && !inside && w->in->code->mode == 64) put_unwind_pushes(w, to, site, w->contexts[c].away);
    }
    if (w->in->code->mode == 32) put_esp(w, level_of(w, to));
    else put_rsp(w, w->contexts[c].away - w->site_away[site]);
    const int32_t depth = w->site_away[site] - w->contexts[to].away;
    for (unsigned i = selected_resume == NONE ? 0 : selected_resume; i < h->resume_count; i++) {
        if (selected_resume == NONE && i + 1 < h->resume_count) {
            PUT(w, 0x83, 0xf8, (uint8_t)i, 0x0f, 0x84); /* CMP EAX,i; JE */
            refer(w, to, h->resume[i], depth);
        } else {
            uint64_t target = h->resume[i];
            if (!to && w->in->windows && w->in->code->mode == 64 && !w->in->eh->itanium &&
                h->resume_count == 1 && x64_catch_epilogue(w, target)) w->flat->x64_catch_epilogue = true;
            if (w->table_count && !to && w->in->code->mode == 32 && !w->in->eh->asynchronous)
                target = put_return_adapter(w, target);
            PUT(w, 0xe9);
            refer(w, to, target, depth);
            return;
        }
    }
}
/* A function of Itanium's runtime under the name the C text has for it, or 0. */
static uint64_t stands_for(const writer *w, const char *name)
{
    if (is(name, "cxa_begin_catch")) return w->flat->begin_catch;
    if (is(name, "cxa_get_exception_ptr")) return w->flat->caught_object;
    if (is(name, "cxa_end_catch")) return w->flat->end_catch;
    if (is(name, "cxa_allocate_exception")) return w->flat->allocate;
    if (is(name, "cxa_free_exception")) return w->flat->release;
    if (is(name, "cxa_throw")) return w->flat->throws;
    return is(name, "cxa_rethrow") ? w->flat->rethrow : 0;
}
/* Itanium: the register with the selector has a known value at a landing pad,
 * and the jumps that depend on it go one way. */
typedef struct selected {
    uint32_t known;    /* Registers, one bit each. */
    int64_t value[16];
    bool flags;        /* The last comparison: of a and b, */
    int64_t a, b;
    bool wide;         /* as 64-bit numbers. */
} selected;
static int register_index(const cdisasm_opcode *o, bool *wide)
{
    if (o->type != CDISASM_OPERAND_REGISTER) return -1;
    *wide = o->reg >= CDISASM_X86_REG_RAX && o->reg <= CDISASM_X86_REG_R15;
    if (*wide) return (int)(o->reg - CDISASM_X86_REG_RAX);
    return o->reg >= CDISASM_X86_REG_EAX && o->reg <= CDISASM_X86_REG_R15D ? (int)(o->reg - CDISASM_X86_REG_EAX) : -1;
}
/* What an instruction that is no jump makes of it. */
static void follow_selector(selected *s, const cdisasm_instruction *d, bool windows)
{
    const cdisasm_opcode *const o = d->opcode;
    bool wide = false, other = false;
    const int to = d->operand_count ? register_index(o, &wide) : -1, from = d->operand_count == 2 ? register_index(o + 1, &other) : -1;
    const bool has = to >= 0 && (s->known >> to & 1), imm = d->operand_count == 2 && o[1].type == CDISASM_OPERAND_IMMEDIATE;
    int64_t v = 0;
    switch (d->name_id) {
        case CDISASM_X86_NAME_CALL: s->known &= windows ? ~0xf07u : ~0xfc7u, s->flags = false; return;
        case CDISASM_X86_NAME_NOP:
        case CDISASM_X86_NAME_PUSH: return;
        case CDISASM_X86_NAME_CMP:
            s->flags = has && imm;
            if (s->flags) s->a = s->value[to], s->b = (int64_t)o[1].imm, s->wide = wide;
            return;
        case CDISASM_X86_NAME_TEST:
            s->flags = has && from == to;
            if (s->flags) s->a = s->value[to], s->b = 0, s->wide = wide;
            return;
        case CDISASM_X86_NAME_SUB:
        case CDISASM_X86_NAME_DEC:
            v = d->name_id == CDISASM_X86_NAME_DEC ? 1 : imm ? (int64_t)o[1].imm : 0;
            s->flags = has && (imm || d->operand_count == 1);
            if (s->flags) {
                s->a = s->value[to], s->b = v, s->wide = wide;
                s->value[to] = wide ? s->a - v : (int64_t)(uint32_t)(s->a - v);
                return;
            }
            break;
        case CDISASM_X86_NAME_MOV:
        case CDISASM_X86_NAME_MOVSXD:
            if (to >= 0 && from >= 0 && (s->known >> from & 1)) {
                v = s->value[from];
                s->known |= 1u << to;
                s->value[to] = d->name_id == CDISASM_X86_NAME_MOVSXD ? (int64_t)(int32_t)v : wide && other ? v : (int64_t)(uint32_t)v;
                return;
            }
            break;
        case CDISASM_X86_NAME_LEA:
        case CDISASM_X86_NAME_POP: break;
        default: s->flags = false; break;
    }
    /* What it writes is not known. */
    if (o->type == CDISASM_OPERAND_REGISTER && d->operand_count) {
        if (to >= 0) s->known &= ~(1u << to);
        else if (o->reg < CDISASM_X86_REG_EAX) s->known = 0;
    }
    if (d->operand_count < 2 && d->name_id != CDISASM_X86_NAME_POP) s->known = 0; /* MUL, CDQ, ... write more. */
    if (d->operand_count > 1 && o[1].type == CDISASM_OPERAND_REGISTER && (d->name_id == CDISASM_X86_NAME_XCHG || d->name_id == CDISASM_X86_NAME_XADD || d->name_id == CDISASM_X86_NAME_CMPXCHG)) s->known = 0;
}
/* 1: the jump is taken, 0: it is not, -1: that is not known. */
static int goes_where(const selected *s, uint8_t condition)
{
    if (!s->flags) return -1;
    const int64_t a = s->wide ? s->a : (int32_t)s->a, b = s->wide ? s->b : (int32_t)s->b;
    const uint64_t ua = s->wide ? (uint64_t)a : (uint32_t)a, ub = s->wide ? (uint64_t)b : (uint32_t)b;
    bool yes;
    switch (condition >> 1) {
        case 1: yes = ua < ub; break;
        case 2: yes = a == b; break;
        case 3: yes = ua <= ub; break;
        case 6: yes = a < b; break;
        case 7: yes = a <= b; break;
        default: return -1;
    }
    return yes != (condition & 1);
}
/* The rewritten graph adds exception edges at calls. Under /EHa a
 * dereference in a protected range needs its own edge too. x86 states
 * inferred at calls need not tell us the state at a load between calls. */
static bool protected_access(const writer *w, uint64_t at, const cdisasm_instruction *d)
{
    const xxdecompiler_eh_function *eh = w->in->eh;
    if (!eh->asynchronous || !eh->try_count || d->name_id == CDISASM_X86_NAME_LEA || d->name_id == CDISASM_X86_NAME_NOP) return false;
    const bool wide = w->in->code->mode == 64;
    if (wide && eh->ranges_known) {
        const xxdecompiler_eh_state *state = state_at(eh, at);
        if (!state || !state->count) return false;
    }
    for (unsigned i = 0; i < d->operand_count; i++) {
        const cdisasm_opcode *const o = d->opcode + i;
        if (o->type != CDISASM_OPERAND_MEMORY) continue;
        /* Unindexed stack slots, including the frame used by handlers. */
        if (!o->index_reg && (o->base_reg == (wide ? CDISASM_X86_REG_RSP : CDISASM_X86_REG_ESP) ||
            (w->in->frame_register == 5 && o->base_reg == (wide ? CDISASM_X86_REG_RBP : CDISASM_X86_REG_EBP)))) continue;
        return true;
    }
    return false;
}
typedef struct dispatch_walk {
    const writer *w;
    uint32_t context;
} dispatch_walk;
static bool copied_at(const void *user, uint64_t address, cdisasm_instruction *d)
{
    const dispatch_walk *walk = user;
    const xxdecompiler_eh_code *code = walk->w->in->code;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = code->mode};
    return own_place(walk->w, walk->context, address) != NONE && xdc_x86_decode_at(&image, address, d);
}
/* Redirect only the indexed memory operand. In particular leave a shared
 * x64 image base alone. A displacement may have to grow to four bytes.
 * Only a straight, verbatim suffix after the load can then be moved. */
static bool move_load(writer *w, const dispatch *s, const cdisasm_instruction *jump, const uint8_t *bytes)
{
    const xdc_x86_switch *table = &s->table;
    const dispatch_walk walk = {w, s->context};
    cdisasm_instruction d;
    if (!copied_at(&walk, table->load, &d)) return false;
    const bool memory_jump = table->load == s->from;
    const unsigned modrm = d.encoding.modrm_offset, sib = d.encoding.sib_offset, size = d.encoding.displacement_size;
    if (!modrm || sib != modrm + 1 || (size != 0 && size != 1 && size != 4) || d.opcode_size != sib + 1 + size ||
        (size && d.encoding.displacement_offset != sib + 1) || sib + 5 > 15) return false;
    const uint64_t dest = w->in->address + s->offset;
    const uint64_t word = dest - table->table + d.opcode[memory_jump ? 0 : 1].imm;
    if (w->in->code->mode == 64 ? word != (uint64_t)(int64_t)(int32_t)word : dest > UINT32_MAX) return false;
    const uint32_t where = own_place(w, s->context, table->load);
    if (memory_jump) put(w, bytes, jump->opcode_size);
    if (w->failed || where >= w->size || w->size - where < d.opcode_size || w->room - w->size < 4 - size ||
        memcmp(w->in->out + where, w->in->code->data + (size_t)(table->load - w->in->code->address), d.opcode_size)) return false;
    if (size != 4) {
        size_t k = w->place_count;
        while (k && w->places[k - 1].to > where) {
            place *p = w->places + --k;
            if (p->context != s->context || (!p->copied && p->from != s->from) || p->to - where != p->from - table->load) return false;
            p->to += 4 - size;
        }
        if (!k || w->places[k - 1].from != table->load || !w->places[k - 1].copied) return false;
        const size_t after = where + d.opcode_size;
        memmove(w->in->out + after + 4 - size, w->in->out + after, w->size - after);
        w->size += 4 - size;
        w->in->out[where + modrm] = (uint8_t)((d.encoding.modrm & 0x3f) | 0x80);
    }
    for (size_t i = w->place_count; i--;) {
        if (w->places[i].to != where) continue;
        w->places[i].copied = false;
        break;
    }
    for (unsigned i = 0; i < 4; ++i) w->in->out[where + sib + 1 + i] = (uint8_t)(word >> (8 * i));
    if (!memory_jump) put(w, bytes, jump->opcode_size);
    return !w->failed;
}
/* Each copy gets a private table, allocated backwards below the markers.
 * Its entries are filled when every case has a place in this context. */
static void put_switch(writer *w, uint32_t c, const cdisasm_instruction *jump, const uint8_t *bytes, int32_t depth)
{
    const xxdecompiler_eh_flatten_input *in = w->in;
    const xxdecompiler_eh_handler *h = catch_of(w, c);
    const dispatch_walk walk = {w, c};
    const uint64_t low = h && h->funclet ? h->address : in->eh->address, end = h && h->funclet ? h->end : in->end;
    xdc_eh_dispatch cases;
    if (!xdc_eh_switch(in->code, jump->address, low, end, copied_at, &walk, &cases)) {
        fail(w, "the destinations of an indirect jump at 0x%" PRIx64 " could not be proved", jump->address);
        return;
    }
    const size_t size = cases.table.width * cases.table.count;
    if (!in->immutable || !in->immutable(in->context, cases.table.table, size)) {
        fail(w, "a switch table is not in read-only memory");
        return;
    }
    if (w->table_count >= 128 || size > w->room - w->size) {
        fail(w, "no room for the switch tables");
        return;
    }
    w->room -= size;
    const dispatch s = {c, jump->address, low, end, cases.table, w->room};
    if (!move_load(w, &s, jump, bytes)) {
        fail(w, "the indexed load of a switch table could not be moved");
        return;
    }
    if (!ADD(w, w->tables, w->table_count, w->table_room, s)) return;
    for (uint32_t i = 0; i < cases.table.count; ++i) {
        const uint64_t to = cases.targets[i];
        if (in->function_at && in->function_at(in->context, to)) {
            fail(w, "a switch case leads to another function");
            return;
        }
        if (!ADD(w, w->works, w->work_count, w->work_room, (work){c, depth, to})) return;
    }
}
static bool finish_switch(writer *w, const dispatch *s)
{
    const dispatch_walk walk = {w, s->context};
    const xdc_x86_switch *t = &s->table;
    xdc_eh_dispatch cases;
    /* A later case might jump in after the bound or change the address
     * used for the load. Prove the same table with the whole graph. */
    if (!xdc_eh_switch(w->in->code, s->from, s->low, s->end, copied_at, &walk, &cases) ||
        cases.table.load != t->load || cases.table.table != t->table || cases.table.base != t->base ||
        cases.table.count != t->count || cases.table.width != t->width || cases.table.bounded != t->bounded)
        return fail(w, "the switch table changed after following its cases");
    for (uint32_t i = 0; i < t->count; ++i) {
        const uint64_t original = cases.targets[i];
        const uint32_t to = find_place(w, s->context, original);
        if (to == NONE) return fail(w, "a switch case leads nowhere");
        for (size_t j = 0; j < w->table_count; ++j) {
            const dispatch *other = w->tables + j;
            if (other->context == s->context && original > other->table.bounded && original <= other->from)
                return fail(w, "a switch case bypasses the index check");
        }
        const uint64_t word = w->in->address + to - t->base;
        if (t->width == 4 && (t->base ? word != (uint64_t)(int64_t)(int32_t)word : word > UINT32_MAX))
            return fail(w, "a relocated switch case is too far away");
        for (unsigned k = 0; k < t->width; ++k)
            w->in->out[s->offset + i * t->width + k] = (uint8_t)(word >> (8 * k));
    }
    return true;
}

/* Copies the code at `from` until it leaves or comes to code that is there.
 * As long as a selector is known the code is for that alone, and nobody else
 * is led to it. */
static void put_run(writer *w, uint32_t c, uint64_t from, int32_t depth, selected *selector)
{
    const xxdecompiler_eh_code *code = w->in->code;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size, .address = code->address, .mode = code->mode};
    const bool itanium = w->in->eh->itanium;
    const uint64_t mask = code->mode == 32 ? UINT32_MAX : UINT64_MAX;
    if (!selector && find_place(w, c, from) != NONE) return;
    uint64_t moved_up = UINT64_MAX; /* x86, Itanium: this SUB ESP stands behind the call before it already. */
    while (!w->failed) {
        if (selector && !selector->known && !selector->flags) selector = NULL;
        cdisasm_instruction d;
        const uint8_t *bytes;
        const context *const now = w->contexts + c;
        const uint32_t back = now->back;
        const xxdecompiler_eh_handler *const caught = catch_of(w, c);
        if (from == moved_up) {
            cdisasm_instruction n;
            moved_up = UINT64_MAX;
            if (!xdc_x86_decode_at(&image, from, &n) || !n.opcode_size) {
                fail(w, "the code at 0x%" PRIx64 " could not be read", from);
                return;
            }
            from += n.opcode_size;
            continue;
        }
        /* Up to there the stack is not as another way in would have it. */
        const bool places = !selector && moved_up == UINT64_MAX;
        if (places && find_place(w, c, from) != NONE) {
            PUT(w, 0xe9);
            refer(w, c, from, depth);
            return;
        }
        if (++w->steps > MOST_STEPS) {
            fail(w, "its handlers are too long to be written out for every call");
            return;
        }
        const uint32_t start = (uint32_t)w->size;
        const unsigned size = put_replaced(w, from);
        if (size) {
            const size_t end = w->size;
            w->size = start; /* What is there gets its place. */
            if (places) put_place(w, c, from);
            if (selector && (selector->known &= ~7u) == 0) selector->flags = false;
            w->size = end;
            from += size;
            continue;
        }
        if (!xdc_x86_decode_at(&image, from, &d) || !d.opcode_size || !bytes_of(w, from, &bytes, d.opcode_size)) {
            fail(w, "the code at 0x%" PRIx64 " could not be read", from);
            return;
        }
        const cdisasm_opcode *const o = d.opcode;
        const uint64_t next = from + d.opcode_size;
        const bool call = d.name_id == CDISASM_X86_NAME_CALL, jump = !call && (d.opcode_groups & CDISASM_GROUP_JUMP);
        const bool direct = (call || jump) && d.operand_count == 1 && o[0].type == CDISASM_OPERAND_IMMEDIATE && (o[0].flags & CDISASM_OPERAND_FLAG_PC_RELATIVE);
        const uint64_t target = direct ? o[0].imm & mask : 0;
        if (call || (jump && !direct) || from < w->in->eh->address || next > w->in->end ||
            (d.opcode_groups & (CDISASM_GROUP_CALL | CDISASM_GROUP_INTERRUPT | CDISASM_GROUP_INTERRUPT_RETURN | CDISASM_GROUP_PRIVILEGED)) ||
            d.name_id == CDISASM_X86_NAME_SYSCALL || d.name_id == CDISASM_X86_NAME_UD2)
            w->synchronous_leaf = false;
        if (!call && protected_access(w, from, &d)) {
            fail(w, "Visual C++ /EHa can catch hardware faults at the memory access at 0x%" PRIx64 ". Its handler coverage cannot be preserved", from);
            return;
        }
        if (places) put_place(w, c, from);
        if (selector && !jump) follow_selector(selector, &d, w->in->windows);
        if (call) {
            uint64_t slot = 0;
            if (!direct && o[0].type == CDISASM_OPERAND_MEMORY && !o[0].index_reg && (o[0].base_reg == CDISASM_X86_REG_RIP || !o[0].base_reg)) slot = ((o[0].flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS) ? o[0].address : o[0].imm) & mask;
            const char *name = name_at(w, direct ? target : slot);
            const uint64_t instead = itanium ? stands_for(w, name) : 0;
            if (itanium && direct && (is(name, "cxa_call_terminate") || is(name, "clang_call_terminate") || is(name, "ZSt9terminatev"))) {
                put_call(w, w->flat->terminate);
                return;
            }
            if (instead == w->flat->begin_catch) selector = NULL;
            if (itanium && is(name, "Unwind_Resume")) {
                put_call(w, w->flat->leave);
                return;
            }
            const bool ends = instead ? instead == w->flat->rethrow || instead == w->flat->throws : direct && w->in->never_returns && w->in->never_returns(w->in->context, target);
            if (ends) (void)put_test(w, c, from, next, target, true, depth);
            if (instead) put_call(w, instead);
            else if (direct) put_call(w, target);
            else put_moved(w, &d, bytes);
            if (ends) return;
            uint64_t behind = next;
            const bool over = itanium && caught && !selector && is(name, "cxa_end_catch"); /* Before the catch has begun it ends one around it. */
            if (code->mode == 32) {
                /* What puts the stack right belongs to the call; a handler gets it that way. */
                cdisasm_instruction n;
                const uint8_t *more;
                while (!itanium && xdc_x86_decode_at(&image, behind, &n) && n.opcode_size && bytes_of(w, behind, &more, n.opcode_size)) {
                    const bool pop = n.name_id == CDISASM_X86_NAME_POP && is_register(n.opcode, CDISASM_X86_REG_ECX);
                    if (!pop && !((n.name_id == CDISASM_X86_NAME_ADD || n.name_id == CDISASM_X86_NAME_SUB) && is_register(n.opcode, CDISASM_X86_REG_ESP) && n.opcode[1].type == CDISASM_OPERAND_IMMEDIATE)) break;
                    if (!selector) put_place(w, c, behind);
                    put(w, more, n.opcode_size);
                    behind += n.opcode_size;
                }
                /* What the called function took off the stack is put back further on: a handler gets it so, and
                 * only right behind the call does it say that the function took it. */
                uint64_t at = next;
                bool reads = false;
                for (unsigned k = 0; itanium && !over && k < 12 && xdc_x86_decode_at(&image, at, &n) && n.opcode_size && n.name_id != CDISASM_X86_NAME_CALL && n.name_id != CDISASM_X86_NAME_RET && !(n.opcode_groups & CDISASM_GROUP_JUMP); k++, at += n.opcode_size) {
                    if (n.name_id == CDISASM_X86_NAME_PUSH || n.name_id == CDISASM_X86_NAME_POP || n.name_id == CDISASM_X86_NAME_LEAVE) break;
                    if (n.operand_count == 2 && is_register(n.opcode, CDISASM_X86_REG_ESP)) {
                        if (n.name_id != CDISASM_X86_NAME_SUB || n.opcode[1].type != CDISASM_OPERAND_IMMEDIATE) break;
                        if (reads) {
                            fail(w, "the stack is read before what a call took off it is put back");
                            return;
                        }
                        PUT(w, 0x81, 0xec); /* SUB ESP */
                        put32(w, (uint32_t)n.opcode[1].imm);
                        moved_up = at;
                        break;
                    }
                    for (unsigned i = 0; i < n.operand_count; i++)
                        reads = reads || is_register(n.opcode + i, CDISASM_X86_REG_ESP) || (n.opcode[i].type == CDISASM_OPERAND_MEMORY && n.opcode[i].base_reg == CDISASM_X86_REG_ESP);
                }
            }
            (void)put_test(w, c, from, next, direct ? target : slot, false, depth);
            if (over) {
                /* The catch is over: what follows is the code around it. */
                PUT(w, 0xe9);
                refer(w, w->contexts[c].parent, behind, 0);
                return;
            }
            from = behind;
            continue;
        }
        if (jump) {
            const bool always = d.name_id == CDISASM_X86_NAME_JMP;
            if (!direct) {
                if (!always || !places) fail(w, "a handler has an unresolved indirect branch");
                else put_switch(w, c, &d, bytes, depth);
                return;
            }
            const bool leaves = w->in->function_at && w->in->function_at(w->in->context, target);
            if (leaves) w->synchronous_leaf = false;
            const uint64_t instead = itanium && always && leaves && back == NONE ? stands_for(w, name_at(w, target)) : 0;
            if (instead) { /* A last call stays one: the frame is gone. */
                PUT(w, 0xe9);
                put_distance(w, instead, 0);
                return;
            }
            if (always && leaves) {
                if (back != NONE) { /* A funclet's last call. */
                    put_call(w, target);
                    PUT(w, 0xe9);
                    refer_label(w, back);
                } else {
                    PUT(w, 0xe9);
                    put_distance(w, target, 0);
                }
                return;
            }
            if (always && selector) {
                from = target;
                continue;
            }
            if (always) {
                PUT(w, 0xe9);
                refer(w, c, target, depth);
                return;
            }
            const uint8_t *p = bytes;
            while (*p == 0x2e || *p == 0x3e || *p == 0xf2) p++;
            const uint8_t condition = (*p & 0xf0) == 0x70 ? *p & 15 : *p == 0x0f && (p[1] & 0xf0) == 0x80 ? p[1] & 15 : 0xff;
            if (condition == 0xff || leaves) {
                fail(w, leaves ? "a condition leads into another function" : "it has a jump that cannot be moved");
                return;
            }
            const int way = selector ? goes_where(selector, condition) : -1;
            if (way >= 0) {
                from = way ? target : next;
                continue;
            }
            selector = NULL;
            PUT(w, 0x0f, (uint8_t)(0x80 | condition));
            refer(w, c, target, depth);
            from = next;
            continue;
        }
        if (d.name_id == CDISASM_X86_NAME_RET) {
            if (back != NONE && depth && code->mode == 64) {
                fail(w, "a handler returns with another stack than it got");
                return;
            }
            if (back == NONE) put(w, bytes, d.opcode_size);
            else if (caught) put_resume(w, c, NONE);
            else {
                PUT(w, 0xe9);
                refer_label(w, back);
            }
            return;
        }
        if (d.name_id == CDISASM_X86_NAME_INT3 || d.name_id == CDISASM_X86_NAME_UD2 || d.name_id == CDISASM_X86_NAME_HLT) {
            put(w, bytes, d.opcode_size);
            return;
        }
        const bool lea = d.name_id == CDISASM_X86_NAME_LEA && o[0].type == CDISASM_OPERAND_REGISTER && o[0].reg == CDISASM_X86_REG_RAX && o[1].base_reg == CDISASM_X86_REG_RIP;
        if (caught && back != NONE && (lea || (code->mode == 32 && d.name_id == CDISASM_X86_NAME_MOV && is_register(o, CDISASM_X86_REG_EAX) && o[1].type == CDISASM_OPERAND_IMMEDIATE))) {
            /* The address the function goes on at: which one it is, instead. */
            unsigned i = 0;
            while (i < caught->resume_count && caught->resume[i] != ((lea ? o[1].address : o[1].imm) & mask)) i++;
            if (i < caught->resume_count) {
                /* An immediate continuation followed by RET has one
                 * successor. Dispatching all alternatives here would
                 * read result slots written only by other switch arms. */
                if (code->mode == 32 && caught->resume_count > 1 && in_code(w, next) &&
                    (!code->valid || code->valid[next - code->address]) &&
                    code->data[next - code->address] == 0xc3) {
                    put_resume(w, c, i);
                    return;
                }
                if (caught->resume_count > 1) {
                    PUT(w, 0xb8);
                    put32(w, i);
                }
                from = next;
                continue;
            }
        }
        if (back == NONE || !put_in_funclet(w, &d, bytes, now->away, &depth)) put_moved(w, &d, bytes);
        from = next;
    }
}
/* RDX: the function's frame, as the runtime gives it to a funclet. */
static void put_frame(writer *w, int32_t away)
{
    const int r = w->in->frame_register;
    if (w->in->code->mode == 32) return; /* EBP */
    if (r < 0) {
        PUT(w, 0x48, 0x8d, 0x94, 0x24); /* LEA RDX,[RSP+away] */
        put32(w, (uint32_t)away);
        return;
    }
    PUT(w, (uint8_t)(0x48 | (r >> 3)), 0x8d, (uint8_t)(0x90 | (r & 7)));
    if ((r & 7) == 4) PUT(w, 0x24);
    put32(w, 0u - w->in->frame_offset);
}
/* The object a catch gets, at its place in the frame. */
static void put_object(writer *w, const xxdecompiler_eh_handler *h, uint64_t marker, xxdecompiler_eh_clause *clause, uint32_t k, int32_t away)
{
    const uint32_t place = (uint32_t)(int32_t)h->object;
    const unsigned size = h->by_reference || h->scalar == 'p' ? 8 : h->scalar_size;
    if (!h->has_object) return;
    if (w->in->code->mode == 32) {
        const uint32_t value = (uint32_t)(marker + XXDECOMPILER_EH_SITE_OBJECT);
        const unsigned bytes = h->by_reference || h->scalar == 'p' ? 4 : h->scalar_size;
        if (!bytes) {
            PUT(w, 0x8d, 0x8d); /* LEA ECX,[EBP+object]; PUSH ECX; CALL the copy; POP ECX */
            put32(w, place);
            PUT(w, 0x51);
            clause->copy = marker + XXDECOMPILER_EH_SITE_COPY + k;
            put_call(w, clause->copy);
            PUT(w, 0x83, 0xc4, 4);
        } else if (h->scalar == 'f' && !h->by_reference) {
            PUT(w, bytes == 4 ? 0xd9 : 0xdd, 0x05); /* FLD [value]; FSTP [EBP+object] */
            put32(w, value);
            PUT(w, bytes == 4 ? 0xd9 : 0xdd, 0x9d);
            put32(w, place);
        } else {
            for (unsigned at = 0; at < bytes; at += 4) {
                if (bytes >= 4) PUT(w, 0x8b, 0x0d); /* MOV or MOVZX ECX,[value]; to [EBP+object] */
                else PUT(w, 0x0f, bytes == 1 ? 0xb6 : 0xb7, 0x0d);
                put32(w, value + at);
                if (bytes == 2) PUT(w, 0x66);
                PUT(w, bytes == 1 ? 0x88 : 0x89, 0x8d);
                put32(w, place + at);
            }
        }
        return;
    }
    if (!size) {
        PUT(w, 0x48, 0x8d, 0x8a); /* LEA RCX,[RDX+object]; CALL the copy */
        put32(w, place);
        clause->copy = marker + XXDECOMPILER_EH_SITE_COPY + k;
        put_call(w, clause->copy);
        put_frame(w, away);
        return;
    }
    if (h->scalar == 'f' && !h->by_reference) {
        PUT(w, size == 4 ? 0xf3 : 0xf2, 0x0f, 0x10, 0x05); /* MOVSS/MOVSD XMM0,[value]; to [RDX+object] */
        put_distance(w, marker + XXDECOMPILER_EH_SITE_OBJECT, 0);
        PUT(w, size == 4 ? 0xf3 : 0xf2, 0x0f, 0x11, 0x82);
        put32(w, place);
        return;
    }
    if (size == 8) PUT(w, 0x48, 0x8b, 0x0d); /* MOV RCX/ECX, MOVZX ECX,[value] */
    else if (size == 4) PUT(w, 0x8b, 0x0d);
    else PUT(w, 0x0f, size == 1 ? 0xb6 : 0xb7, 0x0d);
    put_distance(w, marker + XXDECOMPILER_EH_SITE_OBJECT, 0);
    if (size == 2) PUT(w, 0x66);
    if (size == 8) PUT(w, 0x48);
    PUT(w, size == 1 ? 0x88 : 0x89, 0x8a); /* MOV [RDX+object],CL/CX/ECX/RCX */
    put32(w, place);
}
/* What follows an exception of a site. */
static void put_site(writer *w, uint32_t site)
{
    const xxdecompiler_eh_function *eh = w->in->eh;
    const xxdecompiler_eh_site s = w->flat->sites[site];
    const xxdecompiler_eh_state *state = state_at(eh, s.call);
    const uint64_t marker = w->flat->markers + (uint64_t)site * XXDECOMPILER_EH_SITE;
    uint32_t *labels = (uint32_t *)calloc(s.clause_count + 1, sizeof(*labels));
    if (!labels || (eh->itanium && !state)) {
        free(labels);
        fail(w, "out of memory");
        return;
    }
    put_label(w, w->site_labels[site]);
    for (uint32_t k = 0; k < s.clause_count; k++) {
        labels[k] = new_label(w);
        if (k + 1 < s.clause_count) {
            PUT(w, 0x83, 0x3d); /* CMP dword [clause],k + 1 */
            if (w->in->code->mode == 64) put_distance(w, marker + XXDECOMPILER_EH_SITE_CLAUSE, 1);
            else put32(w, (uint32_t)(marker + XXDECOMPILER_EH_SITE_CLAUSE));
            PUT(w, (uint8_t)(k + 1), 0x0f, 0x84); /* JE */
        } else PUT(w, 0xe9);
        refer_label(w, labels[k]);
    }
    for (uint32_t k = 0; k < s.clause_count && !w->failed; k++) {
        const xxdecompiler_eh_clause clause = w->flat->clauses[s.first_clause + k];
        const xxdecompiler_eh_handler *h = clause.kind == XXDECOMPILER_EH_CATCH ? eh->handlers + clause.handler : NULL;
        put_label(w, labels[k]);
        if (eh->itanium) {
            if (clause.kind == XXDECOMPILER_EH_TERMINATE) {
                put_call(w, w->flat->terminate);
                continue;
            }
            if (!h && !clause.cleans) { /* It never comes to the landing pad. */
                put_call(w, w->flat->leave);
                continue;
            }
            const uint32_t c = new_context(w, w->site_contexts[site], NONE, h ? clause.handler : NONE, !h, site, 0);
            if (w->in->code->mode == 32) {
                PUT(w, 0xa1); /* MOV EAX,[exception] */
                put32(w, (uint32_t)(marker + XXDECOMPILER_EH_SITE_EXCEPTION));
            } else {
                PUT(w, 0x48, 0x8b, 0x05); /* MOV RAX,[exception]; MOV EDX,selector; the landing pad */
                put_distance(w, marker + XXDECOMPILER_EH_SITE_EXCEPTION, 0);
            }
            PUT(w, 0xba);
            put32(w, h ? (uint32_t)h->selector : 0);
            selected s0 = {.known = 1u << 2};
            s0.value[2] = h ? (uint32_t)h->selector : 0;
            put_run(w, c, state->landing_pad, 0, &s0);
            continue;
        }
        const uint32_t level = level_of(w, w->site_contexts[site]) + 1;
        if (w->in->code->mode == 64) put_rsp(w, -FUNCLET_ROOM);
        else put_esp(w, level);
        for (uint32_t i = w->site_order[site]; i < w->site_order[site + 1]; i++) {
            const uint32_t index = w->orders[i];
            if (index == NONE) break;
            const xxdecompiler_eh_handler *g = eh->handlers + index;
            if (h && index == clause.handler) break;
            if (g->kind == XXDECOMPILER_EH_TERMINATE) break;
            if (g->kind != XXDECOMPILER_EH_CLEANUP) continue;
            put_frame(w, w->site_away[site] + FUNCLET_ROOM);
            if (g->plain_destructor && w->in->code->mode == 32) {
                PUT(w, g->by_pointer ? 0x8b : 0x8d, 0x8d); /* MOV/LEA ECX,[EBP+object] */
                put32(w, (uint32_t)(int32_t)g->object);
                put_call(w, g->address);
                continue;
            }
            if (g->plain_destructor) {
                PUT(w, 0x48, g->by_pointer ? 0x8b : 0x8d, 0x8a); /* MOV/LEA RCX,[RDX+object] */
                put32(w, (uint32_t)(int32_t)g->object);
                put_call(w, g->address);
                continue;
            }
            const uint32_t back = new_label(w), c = new_context(w, w->site_contexts[site], back, NONE, true, site, w->site_away[site] + FUNCLET_ROOM);
            /* Its code goes elsewhere: a label is where it comes back to. */
            PUT(w, 0xe9);
            refer(w, c, g->address, 0);
            put_label(w, back);
            if (w->in->code->mode == 32) put_esp(w, level);
        }
        if (!h) {
            put_call(w, clause.kind == XXDECOMPILER_EH_TERMINATE ? w->flat->terminate : w->flat->leave);
            continue;
        }
        put_frame(w, w->site_away[site] + FUNCLET_ROOM);
        put_object(w, h, marker, w->flat->clauses + s.first_clause + k, k, w->site_away[site] + FUNCLET_ROOM);
        const uint32_t c = new_context(w, w->site_contexts[site], new_label(w), clause.handler, false, site, w->site_away[site] + FUNCLET_ROOM);
        PUT(w, 0xe9);
        refer(w, c, h->address, 0);
    }
    free(labels);
}
#endif

bool xxdecompiler_eh_original(const xxdecompiler_eh_flat *flat, uint64_t address, uint64_t *original)
{
    if (address < flat->address || address - flat->address >= flat->size) return false;
    for (size_t i = 0; i < flat->place_count; i++) {
        const place *p = &flat->places[i];
        if (p->copied && p->to == address - flat->address) {
            *original = p->from;
            return true;
        }
    }
    return false;
}
void xxdecompiler_eh_flat_free(xxdecompiler_eh_flat *flat)
{
    free(flat->places);
    free(flat->sites);
    free(flat->clauses);
    memset(flat, 0, sizeof(*flat));
}
bool xxdecompiler_eh_flatten(const xxdecompiler_eh_flatten_input *in, xxdecompiler_eh_flat *flat, char *message, size_t message_size)
{
    writer w = {.in = in, .flat = flat, .message = message, .message_size = message_size};
    memset(flat, 0, sizeof(*flat));
    if (message && message_size) *message = 0;
    memset(w.buckets, 0xff, sizeof(w.buckets));
    w.room = in->room / 4 * 3;
    flat->eh = in->eh;
    flat->address = in->address;
    flat->leave = in->address + w.room + 16;
    flat->terminate = flat->leave + 16;
    flat->begin_catch = flat->leave + 32;
    flat->caught_object = flat->leave + 48;
    flat->end_catch = flat->leave + 64;
    flat->rethrow = flat->leave + 80;
    flat->allocate = flat->leave + 96;
    flat->release = flat->leave + 112;
    flat->throws = flat->leave + 128;
    flat->markers = flat->leave + 160;
    if (MOST_SITES * (size_t)XXDECOMPILER_EH_SITE + 512 > in->room / 4) return fail(&w, "no room");
    if (in->eh->unlisted || (!in->eh->ranges_known && !in->eh->calls_unknown)) return fail(&w, "which calls the handlers are for is not known");
#if XXDECOMPILER_ENABLE_X86
    if (in->code->arm || (in->code->mode != 64 && (in->code->mode != 32 || (!in->eh->itanium && in->frame_register != 5)))) return fail(&w, "handlers of this processor are not read yet");
    if ((w.met = calloc(in->eh->handler_count + 1, 1)) == NULL) return fail(&w, "out of memory");
    /* MSVC can keep a catch funclet even when the optimized /EHsc body
     * contains no calls. Require an explicit flag and a complete walk. */
    w.synchronous_leaf = in->code->mode == 64 && !in->eh->itanium && in->eh->synchronous && !in->eh->asynchronous &&
                         in->eh->try_count && in->eh->range_count && in->eh->ranges_known && !in->eh->calls_unknown &&
                         !in->eh->funclets_unknown && in->end > in->eh->address;
    if (new_context(&w, NONE, NONE, NONE, false, NONE, 0) == 0 && !w.failed) (void)ADD(&w, w.works, w.work_count, w.work_room, (work){0, 0, in->eh->address});
    while (!w.failed && (w.work_count || w.waiting_count)) {
        if (!w.work_count) {
            /* Handlers in the order of their calls. */
            const uint32_t site = w.waiting[0];
            memmove(w.waiting, w.waiting + 1, --w.waiting_count * sizeof(*w.waiting));
            put_site(&w, site);
            continue;
        }
        /* The function's own code first: what a handler shares with it is not written twice. */
        size_t best = w.work_count - 1;
        for (size_t i = 0; i < w.work_count; i++)
            if (w.works[i].context < w.works[best].context) best = i;
        const work now = w.works[best];
        w.works[best] = w.works[--w.work_count];
        put_run(&w, now.context, now.from, now.depth, NULL);
    }
    for (size_t i = 0; !w.failed && i < w.table_count; ++i) (void)finish_switch(&w, w.tables + i);
    if (w.table_count) {
        flat->table_offset = w.room;
        flat->table_size = in->room / 4 * 3 - w.room;
    }
    free(w.tables);
    for (size_t i = 0; !w.failed && i < w.fix_count; i++) {
        const fix *f = w.fixes + i;
        const uint32_t to = f->label != NONE ? w.labels[f->label] : find_place(&w, f->context, f->from);
        if (to == NONE) {
            fail(&w, "a jump leads nowhere");
            break;
        }
        const uint32_t away = to - (f->at + 4);
        for (unsigned k = 0; k < 4; k++) in->out[f->at + k] = (uint8_t)(away >> (8 * k));
    }
#else
    fail(&w, "no decoder");
#endif
    for (size_t i = 0; w.met && i < in->eh->handler_count; i++) flat->idle_handlers += w.met[i] == 1;
    /* The tables have it, no call found leads to it: then something was read wrong, or stands where nothing was read.
     * Itanium's tables list every call (put_test asks for that), and one of theirs can be out of reach. */
    for (size_t i = 0; !w.failed && !in->eh->itanium && !w.synchronous_leaf && i < in->eh->handler_count; i++)
        if (!w.met[i] && in->eh->handlers[i].kind == XXDECOMPILER_EH_CATCH) fail(&w, "no call leads to one of its handlers");
    flat->size = w.size;
    bool leaves = flat->plain_calls != 0;
    for (size_t i = 0; i < flat->clause_count; i++) leaves = leaves || flat->clauses[i].kind == XXDECOMPILER_EH_CLEANUP;
    flat->ends_program = in->eh->is_noexcept || (flat->ending_calls && !leaves);
    free(w.met);
    free(w.contexts);
    flat->places = w.places;
    flat->place_count = w.place_count;
    free(w.works);
    free(w.fixes);
    free(w.labels);
    free(w.waiting);
    free(w.site_labels);
    free(w.site_contexts);
    free(w.site_away);
    free(w.site_order);
    free(w.orders);
    return !w.failed;
}
