/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * try, catch and throw. The C text comes from code in which every exception is
 * a test behind the call that throws (xxdecompiler_eh_flat.h):
 *     x = f(); if (*(uint32_t *)marker == 0) NORMAL else HANDLERS
 * which is
 *     try { x = f(); } catch (T e) { HANDLER } ... NORMAL
 * A test in any other form is refused. */
#include "xxdecompiler_cpp_lift.h"
#include <xxdecompiler/xxdecompiler_eh_flat.h>
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
#endif
#include <stdio.h>
#include <string.h>

enum { MOST_NODES = 200000, MOST_ROUNDS = 2000 };

typedef struct list {
    cpp_node **items;
    size_t count, room;
} list;
enum { MOST_COPIES = 64, MOST_VARIABLES = 256, MOST_OBJECTS = 64 };
typedef struct spill {
    const cpp_name *saved;
    size_t first, second;
    struct spill *next;
} spill;
typedef struct eh {
    cpp_lifter *l;
    cpp_function *f;
    const xxdecompiler_eh_flat *flat;
    unsigned variables, labels;
    size_t made;
    bool shared_return;
    bool removed_handlers;
    spill *spills;
    const cpp_name *reused[MOST_COPIES];
    size_t reused_count;
    struct {
        const cpp_name *at;
        int64_t offset, end;
        size_t site;
    } copies[MOST_COPIES]; /* Where caught objects were copied to. */
    size_t copy_count;
    const cpp_name *made_names[MOST_VARIABLES]; /* Variables of the catches. */
    size_t variable_count;
    struct {
        const char *name;
        int open;
    } arrivals[MOST_COPIES]; /* Itanium: how many catches are not over yet at a label. */
    size_t arrival_count;
    struct {
        const cpp_name *room;
        int64_t offset;
    } tried[MOST_OBJECTS]; /* Rooms that became no object. */
    size_t tried_count;
    struct {
        const cpp_class_use *use;
        int64_t need, size;
    } objects[MOST_OBJECTS]; /* Classes of local objects. */
    size_t object_count;
} eh;

static cpp_node *node(eh *e, cpp_node_kind kind) { return cpp_node_new(e->f, kind, NULL); }
static bool give_up(eh *e, const char *why)
{
    (void)cpp_give_up(e->l, "%s", why);
    e->l->failed = true;
    return false;
}
static bool add(eh *e, list *to, cpp_node *x)
{
    if (!x) return false;
    if (to->count == to->room) {
        const size_t room = to->room ? 2 * to->room : 8;
        cpp_node **grown = cpp_new(e->l->arena, room * sizeof(*grown));
        if (!grown) return false;
        if (to->count) memcpy(grown, to->items, to->count * sizeof(*grown));
        to->items = grown;
        to->room = room;
    }
    to->items[to->count++] = x;
    return true;
}
static bool add_all(eh *e, list *to, cpp_node *const *items, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (!add(e, to, items[i])) return false;
    return true;
}
static cpp_node *block_of(eh *e, const list *from)
{
    cpp_node *b = node(e, CPP_BLOCK);
    if (b) b->items = from->items, b->count = from->count;
    return b;
}
static bool quiet(const cpp_node *s) { return s->kind == CPP_COMMENT || s->kind == CPP_EMPTY || (s->kind == CPP_DECLARE && !s->a); }

/* ---- Statements in general ------------------------------------------------- */
/* Every part of a statement is a block. */
static bool wrap(eh *e, cpp_node *s)
{
    cpp_node **parts[3];
    size_t n = 0;
    if (!s) return true;
    switch (s->kind) {
        case CPP_BLOCK:
            for (size_t i = 0; i < s->count; ++i)
                if (!wrap(e, s->items[i])) return false;
            return true;
        case CPP_IF: parts[n++] = &s->b, parts[n++] = &s->c; break;
        case CPP_WHILE:
        case CPP_DO:
        case CPP_SWITCH: parts[n++] = &s->b; break;
        case CPP_FOR: parts[n++] = &s->d; break;
        default: return true;
    }
    while (n--) {
        cpp_node **p = parts[n];
        if (!*p) continue;
        if ((*p)->kind != CPP_BLOCK) {
            list one = {0};
            if (!add(e, &one, *p) || (*p = block_of(e, &one)) == NULL) return false;
        }
        if (!wrap(e, *p)) return false;
    }
    return true;
}
/* The blocks inside a statement. */
static size_t inner(cpp_node *s, cpp_node **blocks, size_t room)
{
    size_t n = 0;
    switch (s->kind) {
        case CPP_BLOCK: blocks[n++] = s; break;
        case CPP_IF:
            blocks[n++] = s->b;
            if (s->c) blocks[n++] = s->c;
            break;
        case CPP_WHILE:
        case CPP_DO:
        case CPP_SWITCH: blocks[n++] = s->b; break;
        case CPP_FOR: blocks[n++] = s->d; break;
        case CPP_TRY:
            blocks[n++] = s->a;
            for (size_t i = 0; i < s->count && n < room; ++i) blocks[n++] = s->items[i]->b;
            break;
        default: break;
    }
    return n;
}
enum { INNER = 40 };
static const cpp_node *called(const cpp_node *x)
{
    while (x && x->kind == CPP_CAST) x = x->a;
    return x && x->kind == CPP_CALL ? x : NULL;
}
static bool is_callee(const cpp_node *call, const char *name) { return call && call->a->kind == CPP_NAME && !strcmp(call->a->name->text, name); }
static bool is_runtime(const cpp_node *s, const char *name) { return s->kind == CPP_EXPRESSION && is_callee(called(s->a), name); }
static bool has_break(cpp_node *b)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_BREAK) return true;
        if (s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_FOR || s->kind == CPP_SWITCH) continue;
        for (size_t n = inner(s, in, INNER); n--;)
            if (has_break(in[n])) return true;
    }
    return false;
}
static bool has_continue(cpp_node *b)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_CONTINUE) return true;
        if (s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_FOR) continue;
        for (size_t n = inner(s, in, INNER); n--;)
            if (has_continue(in[n])) return true;
    }
    return false;
}
static bool always_true(const cpp_node *x)
{
    int64_t v;
    return !x || (cpp_number_of(x, &v) && v) || (x->kind == CPP_VERBATIM && !strcmp(x->text, "true"));
}
static bool unreachable_call(const cpp_node *x)
{
    if (x && x->a->kind == CPP_VERBATIM && !strcmp(x->a->text, "__builtin_unreachable")) return true;
    int64_t assumed;
    return x && x->count == 1 && (is_callee(x, "__assume") ||
           (x->a->kind == CPP_VERBATIM && !strcmp(x->a->text, "__assume"))) &&
           cpp_number_of(x->items[0], &assumed) && !assumed;
}
static bool falls(cpp_node *const *items, size_t count);
static bool goes_on(cpp_node *s) /* Whether control can come out behind the statement. */
{
    switch (s->kind) {
        case CPP_RETURN:
        case CPP_GOTO:
        case CPP_BREAK:
        case CPP_CONTINUE:
        case CPP_THROW: return false;
        case CPP_EXPRESSION: {
            const cpp_node *x = called(s->a);
            if (unreachable_call(x)) return false;
            return !x || !((x->a->kind == CPP_NAME && x->a->name->no_return) || (x->a->kind == CPP_VERBATIM && (!strcmp(x->a->text, "__builtin_trap") || !strcmp(x->a->text, "std::terminate") || !strcmp(x->a->text, "__cxxabiv1::__cxa_throw"))));
        }
        case CPP_BLOCK: return falls(s->items, s->count);
        case CPP_IF: return !s->c || falls(s->b->items, s->b->count) || falls(s->c->items, s->c->count);
        case CPP_WHILE: return !always_true(s->a) || has_break(s->b);
        case CPP_FOR: return !always_true(s->b) || has_break(s->d);
        case CPP_TRY:
            if (falls(s->a->items, s->a->count)) return true;
            for (size_t i = 0; i < s->count; ++i)
                if (falls(s->items[i]->b->items, s->items[i]->b->count)) return true;
            return false;
        default: return true;
    }
}
static bool falls(cpp_node *const *items, size_t count)
{
    bool on = true;
    for (size_t i = 0; i < count; ++i) {
        if (items[i]->kind == CPP_LABEL || items[i]->kind == CPP_CASE || items[i]->kind == CPP_DEFAULT) on = true;
        if (on) on = goes_on(items[i]);
    }
    return on;
}
static bool defines(cpp_node *const *items, size_t count, const char *label)
{
    for (size_t i = 0; i < count; ++i) {
        cpp_node *in[INNER];
        if (items[i]->kind == CPP_LABEL && !strcmp(items[i]->text, label)) return true;
        for (size_t n = inner(items[i], in, INNER); n--;)
            if (defines(in[n]->items, in[n]->count, label)) return true;
    }
    return false;
}
static size_t uses_of(cpp_node *const *items, size_t count, const char *label)
{
    size_t found = 0;
    for (size_t i = 0; i < count; ++i) {
        cpp_node *in[INNER];
        found += items[i]->kind == CPP_GOTO && !strcmp(items[i]->text, label);
        for (size_t n = inner(items[i], in, INNER); n--;) found += uses_of(in[n]->items, in[n]->count, label);
    }
    return found;
}

/* ---- Markers --------------------------------------------------------------- */
static const cpp_node *bare(const cpp_node *x)
{
    while (x->kind == CPP_CAST) x = x->a;
    return x;
}
/* "*(uint32_t *)0x180241048" */
static bool marker(const eh *e, const cpp_node *x, size_t *site, unsigned *place)
{
    int64_t value;
    if (x->kind != CPP_UNARY || strcmp(x->op, "*") || !cpp_number_of(bare(x->a), &value)) return false;
    const uint64_t at = (e->l->pointer == 4 ? (uint32_t)value : (uint64_t)value) - e->flat->markers;
    if (at >= e->flat->site_count * XXDECOMPILER_EH_SITE) return false;
    *site = (size_t)(at / XXDECOMPILER_EH_SITE);
    *place = (unsigned)(at % XXDECOMPILER_EH_SITE);
    return true;
}
static bool mentions_site(const eh *e, const cpp_node *x, size_t site, unsigned place, bool any)
{
    size_t s;
    unsigned p;
    int64_t value;
    if (!x) return false;
    if (marker(e, x, &s, &p) && (any || (s == site && p == place))) return true;
    if (any && cpp_number_of(x, &value)) {
        const uint64_t at = e->l->pointer == 4 ? (uint32_t)value : (uint64_t)value;
        if (at >= e->flat->address && at < e->flat->markers + (e->flat->site_count + 1) * XXDECOMPILER_EH_SITE) return true;
    }
    if (mentions_site(e, x->a, site, place, any) || mentions_site(e, x->b, site, place, any) || mentions_site(e, x->c, site, place, any) || mentions_site(e, x->d, site, place, any)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (mentions_site(e, x->items[i], site, place, any)) return true;
    return false;
}
static bool constant(const cpp_node *x, int64_t *value)
{
    if (x->kind == CPP_VERBATIM && (!strcmp(x->text, "true") || !strcmp(x->text, "false"))) return *value = x->text[0] == 't', true;
    return cpp_number_of(x, value);
}
/* The value of a condition in which one marker has a known value. */
static bool value_with(const eh *e, const cpp_node *x, size_t site, unsigned place, int64_t given, int64_t *value)
{
    size_t s;
    unsigned p;
    int64_t a, b;
    if (constant(x, value)) return true;
    if (marker(e, x, &s, &p)) return s == site && p == place ? (*value = given, true) : false;
    if (x->kind == CPP_CAST && x->type && x->type->kind == CPP_INTEGER) return value_with(e, x->a, site, place, given, value) && *value >= 0 && *value < 128;
    if (x->kind == CPP_UNARY && !strcmp(x->op, "!")) return value_with(e, x->a, site, place, given, &a) ? (*value = !a, true) : false;
    if (x->kind != CPP_BINARY) return false;
    const bool has_a = value_with(e, x->a, site, place, given, &a), has_b = value_with(e, x->b, site, place, given, &b);
    if (!strcmp(x->op, "&&") || !strcmp(x->op, "||")) {
        const bool both = x->op[0] == '&';
        if (has_a && (a != 0) != both) return *value = !both, true;
        if (has_a && has_b) return *value = b != 0, true;
        return false;
    }
    if (!has_a || !has_b) return false;
    if (!strcmp(x->op, "==")) *value = a == b;
    else if (!strcmp(x->op, "!=")) *value = a != b;
    else if (!strcmp(x->op, "<")) *value = a < b;
    else if (!strcmp(x->op, ">")) *value = a > b;
    else if (!strcmp(x->op, "<=")) *value = a <= b;
    else if (!strcmp(x->op, ">=")) *value = a >= b;
    else if (!strcmp(x->op, "-")) *value = a - b;
    else if (!strcmp(x->op, "+")) *value = a + b;
    else return false;
    return true;
}
/* What is left of a condition then. */
static cpp_node *without(eh *e, cpp_node *x, size_t site, unsigned place, int64_t given)
{
    int64_t v;
    if (x->kind == CPP_BINARY && (!strcmp(x->op, "&&") || !strcmp(x->op, "||"))) {
        const bool both = x->op[0] == '&';
        if (value_with(e, x->a, site, place, given, &v) && (v != 0) == both) return without(e, x->b, site, place, given);
        if (value_with(e, x->b, site, place, given, &v) && (v != 0) == both) return without(e, x->a, site, place, given);
        cpp_node *y = cpp_new(e->l->arena, sizeof(*y));
        if (!y) return NULL;
        *y = *x;
        y->a = without(e, x->a, site, place, given);
        y->b = without(e, x->b, site, place, given);
        return y->a && y->b ? y : NULL;
    }
    return x;
}

/* ---- Copies ---------------------------------------------------------------- */
typedef struct copier {
    size_t site;       /* Its clause is known: */
    int64_t clause;
    unsigned suffix;   /* For the labels, or 0. */
    cpp_node *const *from; /* Where the labels are defined. */
    size_t count;
} copier;
static cpp_node *copy(eh *e, const copier *k, const cpp_node *x)
{
    if (!x) return NULL;
    if (++e->made > MOST_NODES) return give_up(e, "its handlers are too long to be written out for every call"), NULL;
    cpp_node *y = cpp_new(e->l->arena, sizeof(*y));
    if (!y) return NULL;
    *y = *x;
    if ((x->kind == CPP_LABEL || x->kind == CPP_GOTO) && k->suffix && defines(k->from, k->count, x->text)) y->text = cpp_text(e->l->arena, "%s_%u", x->text, k->suffix);
    if ((x->a && !(y->a = copy(e, k, x->a))) || (x->b && !(y->b = copy(e, k, x->b))) || (x->c && !(y->c = copy(e, k, x->c))) || (x->d && !(y->d = copy(e, k, x->d)))) return NULL;
    if (x->count) {
        if ((y->items = cpp_new(e->l->arena, x->count * sizeof(*y->items))) == NULL) return NULL;
        for (size_t i = 0; i < x->count; ++i)
            if ((y->items[i] = copy(e, k, x->items[i])) == NULL) return NULL;
    }
    return y;
}
static cpp_node *go(eh *e, const char *label);
static size_t labels_wanted(const cpp_node *s, const cpp_node *root, const cpp_node *own) /* Labels in s that something outside `own` goes to. */
{
    cpp_node *in[INNER];
    if (s->kind == CPP_LABEL) return uses_of(root->items, root->count, s->text) > uses_of(own->items, own->count, s->text);
    for (size_t n = inner((cpp_node *)s, in, INNER); n--;)
        for (size_t i = 0; i < in[n]->count; ++i)
            if (labels_wanted(in[n]->items[i], root, own)) return 1;
    return 0;
}
/* The block with the first label in b that something outside `own` goes to. */
static cpp_node *wanted_in(cpp_node *b, const cpp_node *root, const cpp_node *own, size_t *at)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER], *found;
        if (b->items[i]->kind == CPP_LABEL && labels_wanted(b->items[i], root, own)) return *at = i, b;
        for (size_t n = inner(b->items[i], in, INNER), k = 0; k < n; ++k)
            if ((found = wanted_in(in[k], root, own, at)) != NULL) return found;
    }
    return NULL;
}
/* Whether the end of block x is the end of b. */
static bool ends_at(const cpp_node *b, const cpp_node *x)
{
    if (b == x) return true;
    if (!b || !b->count) return false;
    const cpp_node *const last = b->items[b->count - 1];
    return last->kind == CPP_IF && (ends_at(last->b, x) || ends_at(last->c, x));
}
/* The branches a known clause takes. */
static bool choose(eh *e, size_t site, unsigned place, int64_t given, cpp_node *b, const cpp_node *root)
{
    list out = {0};
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        int64_t v;
        if (s->kind == CPP_IF && (mentions_site(e, s->a, site, place, false) || constant(s->a, &v))) {
            if (value_with(e, s->a, site, place, given, &v)) {
                cpp_node *taken = v ? s->b : s->c, *dead = v ? s->c : s->b;
                size_t from = 0;
                if (taken && (!choose(e, site, place, given, taken, root) || !add_all(e, &out, taken->items, taken->count))) return false;
                /* The branch not taken may hold a place that others go to. */
                cpp_node *other = dead ? wanted_in(dead, root, dead, &from) : NULL;
                if (other) {
                    const char *over = cpp_text(e->l->arena, "over_%u", ++e->labels);
                    cpp_node *label = node(e, CPP_LABEL);
                    if (!choose(e, site, place, given, dead, root) || !label || !add(e, &out, go(e, over))) return false;
                    label->text = over;
                    while ((other = wanted_in(dead, root, dead, &from)) != NULL) {
                        if (!ends_at(dead, other) && falls(other->items + from, other->count - from)) return give_up(e, "handlers share a part that goes on in one of them");
                        if (!add_all(e, &out, other->items + from, other->count - from)) return false;
                        if (falls(out.items, out.count) && !add(e, &out, go(e, over))) return false;
                        other->count = from;
                    }
                    if (!add(e, &out, label)) return false;
                }
                continue;
            }
            if ((s->a = without(e, s->a, site, place, given)) == NULL) return false;
        }
        for (size_t n = inner(s, in, INNER); n--;)
            if (!choose(e, site, place, given, in[n], root)) return false;
        if (!add(e, &out, s)) return false;
    }
    b->items = out.items;
    b->count = out.count;
    return true;
}
/* Takes away what no path leads to, and labels nobody goes to. */
static bool prune(eh *e, cpp_node *b, cpp_node *root)
{
    list out = {0};
    bool on = true, changed = false;
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_LABEL) {
            if (!uses_of(root->items, root->count, s->text)) {
                changed = true;
                continue;
            }
            on = true;
        } else if (s->kind == CPP_CASE || s->kind == CPP_DEFAULT) on = true;
        if (!on && !(s->kind == CPP_DECLARE)) {
            /* A label inside may still be wanted. */
            bool wanted = false;
            for (size_t n = inner(s, in, INNER); n-- && !wanted;) wanted = in[n]->count != 0 && goes_on(s);
            if (s->kind != CPP_COMMENT) changed = true;
            (void)wanted;
            continue;
        }
        for (size_t n = inner(s, in, INNER); n--;)
            if (prune(e, in[n], root)) changed = true;
        if (s->kind == CPP_EMPTY) continue;
        (void)add(e, &out, s);
        on = on && goes_on(s);
    }
    b->items = out.items;
    b->count = out.count;
    return changed;
}
/* Whether code that nothing leads to has a label something goes to. */
static bool jumps_into_dead(cpp_node *b, cpp_node *root)
{
    bool on = true;
    size_t dead = 0, end = 0; /* What nothing leads to; its own jumps do not count. */
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_LABEL || s->kind == CPP_CASE || s->kind == CPP_DEFAULT) on = true;
        if (!on && i >= end)
            for (dead = i, end = i; end < b->count && b->items[end]->kind != CPP_LABEL && b->items[end]->kind != CPP_CASE && b->items[end]->kind != CPP_DEFAULT;) ++end;
        for (size_t n = inner(s, in, INNER); n--;) {
            if (!on)
                for (size_t k = 0; k < in[n]->count; ++k) {
                    const cpp_node run = {.kind = CPP_BLOCK, .items = b->items + dead, .count = end - dead};
                    if (labels_wanted(in[n]->items[k], root, &run)) return true;
                }
            if (jumps_into_dead(in[n], root)) return true;
        }
        on = on && goes_on(s);
    }
    return false;
}

/* ---- What is caught -------------------------------------------------------- */
typedef struct caught {
    const xxdecompiler_eh_handler *h;
    size_t site;
    cpp_name *e;         /* NULL until it is read. */
    cpp_node *address;   /* The place a class by value was copied to: the variable, */
    int64_t offset;      /* and how far in it. */
    cpp_name *at;
    bool used;
} caught;
static bool taken(const eh *e, const char *name)
{
    for (const cpp_name *n = e->f->names; n; n = n->next)
        if (!strcmp(n->text, name)) return true;
    return false;
}
static cpp_name *variable(eh *e, const char *stem, const cpp_type *type)
{
    cpp_name *n = cpp_new(e->l->arena, sizeof(*n));
    if (!n) return NULL;
    do n->text = e->variables++ ? cpp_text(e->l->arena, "%s_%u", stem, e->variables) : stem;
    while (n->text && taken(e, n->text));
    n->kind = CPP_LOCAL;
    n->type = type;
    n->next = e->f->names;
    e->f->names = n;
    if (e->variable_count < MOST_VARIABLES) e->made_names[e->variable_count] = n;
    ++e->variable_count;
    return n->text ? n : NULL;
}
static const char *class_part(eh *e, const char *type) /* "const Err &" is of Err. */
{
    size_t n;
    if (!type) return NULL;
    if (!strncmp(type, "const ", 6)) type += 6;
    if (!strncmp(type, "volatile ", 9)) type += 9;
    n = strlen(type);
    if (n > 2 && !strcmp(type + n - 2, " &")) n -= 2;
    return cpp_text(e->l->arena, "%.*s", (int)n, type);
}
/* A class of the program derived from one of the standard library says so. */
static void standard_bases(eh *e, const cpp_class_use *use, unsigned depth)
{
    if (use->header || use->index == CPP_NONE || depth > 16) return;
    const xxdecompiler_cpp_class *k = e->l->p->classes + use->index;
    for (size_t i = 0; i < k->base_count; ++i) {
        cpp_class_use *const base = cpp_use_class(e->l, k->bases[i].type);
        if (base && (base->exact || !cpp_use_standard(e->l, base, true))) standard_bases(e, base, depth + 1);
    }
}
static bool give_class(eh *e, cpp_name *v, const char *name, const char *key, uint64_t size, bool known)
{
    cpp_class_use *use = cpp_use_named(e->l, name);
    if (!use || !cpp_whole(e->l, use) || (!use->exact && !cpp_use_standard(e->l, use, false))) return give_up(e, "a class that is caught cannot be declared");
    standard_bases(e, use, 0);
    use->complete = true;
    if (key && !use->key) use->key = key;
    if (size && use->index == CPP_NONE && (!use->size || size < use->size)) use->size = size, use->why = known ? "as the program throws one" : "the room the function gives a copy";
    v->of = use;
    v->is_reference = true;
    return true;
}
static const cpp_type *scalar_type(const eh *e, const xxdecompiler_eh_handler *h)
{
    static const char *const names[2][4] = {{"int8_t", "int16_t", "int32_t", "int64_t"}, {"uint8_t", "uint16_t", "uint32_t", "uint64_t"}};
    const unsigned at = h->scalar_size == 1 ? 0 : h->scalar_size == 2 ? 1 : h->scalar_size == 4 ? 2 : 3;
    if (h->scalar == 'f') return cpp_scalar(e->f, h->scalar_size == 4 ? "float" : "double");
    if (h->scalar == 'b') return cpp_scalar(e->f, "bool");
    return cpp_scalar(e->f, names[h->scalar == 'u'][at]);
}
/* Which size it has nothing says; the text reads no more than the code. */
static bool give_enum(eh *e, const char *name)
{
    const char *last = name;
    for (const char *p = name; (p = strstr(p, "::")) != NULL; p += 2) last = p + 2;
    if (strchr(name, '<') || strchr(name, '`') || strchr(name, '(')) return give_up(e, "an enumeration that is caught cannot be declared");
    const char *line = last == name ? cpp_text(e->l->arena, "enum %s : int {};", name) : cpp_text(e->l->arena, "namespace %.*s { enum %s : int {}; }", (int)(last - name - 2), name, last);
    if (!line) return false;
    if (e->l->enums && strstr(e->l->enums, line)) return true;
    e->l->enums = cpp_text(e->l->arena, "%s%s\n", e->l->enums ? e->l->enums : "", line);
    return e->l->enums != NULL;
}
/* The variable of the catch. */
static bool name_it(eh *e, caught *c, uint64_t size)
{
    const cpp_type *const any = cpp_pointer_to(e->f, cpp_scalar(e->f, "void"));
    const char scalar = c->h->scalar;
    c->used = true;
    if (c->e) return true;
    if (!scalar || !c->h->type || strchr(c->h->type, '(')) return give_up(e, "the type of what is caught is not known");
    c->e = variable(e, "e", scalar == 'c' || scalar == 'p' ? any : scalar_type(e, c->h));
    if (!c->e || !c->e->type) return give_up(e, "what is caught cannot be written");
    if (scalar == 'e' && !give_enum(e, class_part(e, c->h->type))) return false;
    c->e->is_constant = scalar == 'c' && !strncmp(c->h->type, "const ", 6);
    if (scalar == 'c') return give_class(e, c->e, class_part(e, c->h->type), c->h->key, size, c->h->object_size != 0);
    return true;
}
/* A class or an enumeration that is only named in the catch, or in the type of a pointer. */
static bool declare_type(eh *e, const xxdecompiler_eh_handler *h)
{
    cpp_name none = {0};
    if (!h->type || (h->scalar != 'c' && h->scalar != 'e' && h->scalar != 'p')) return true;
    const char *name = class_part(e, h->type);
    if (!name) return false;
    if (h->scalar == 'p') {
        size_t n = strlen(name);
        if (!h->key) return true;
        while (n && (name[n - 1] == '*' || name[n - 1] == ' ')) --n;
        name = cpp_text(e->l->arena, "%.*s", (int)n, name);
        if (!name || strchr(name, '*')) return give_up(e, "the type of what is caught cannot be declared");
        if (!strcmp(h->key, "enum")) return give_enum(e, name);
    } else if (h->scalar == 'e') return give_enum(e, name);
    return give_class(e, &none, name, h->key, h->object_size, true);
}
/* The address of the object: what a reference holds. */
static cpp_node *address_of(eh *e, caught *c, const cpp_type *type)
{
    cpp_node *x = cpp_name_node(e->f, c->e);
    if (!x) return NULL;
    if (c->h->scalar == 'c' && !e->l->plain) return cpp_cast_to(e->f, type, x);
    if (c->h->scalar == 'c') {
        x->name = c->e;
        x->type = cpp_scalar(e->f, "uint8_t");
    }
    cpp_node *y = cpp_node_new(e->f, CPP_UNARY, cpp_pointer_to(e->f, c->h->scalar == 'c' ? cpp_scalar(e->f, "void") : x->type));
    if (!y) return NULL;
    strcpy(y->op, "&");
    y->a = x;
    return cpp_cast_to(e->f, type, y);
}
/* Reads of the marker's object become the variable. */
static cpp_node *replace(eh *e, caught *c, cpp_node *x)
{
    size_t site;
    unsigned place;
    int64_t n = 0;
    if (!x || e->l->failed) return x;
    if (marker(e, x, &site, &place) && site == c->site && place != 0 && place != XXDECOMPILER_EH_SITE_CLAUSE) {
        const xxdecompiler_eh_handler *h = c->h;
        if (place == XXDECOMPILER_EH_SITE_OBJECT + 4 && !h->by_reference && h->scalar != 'f' && h->scalar != 'p' && h->scalar != 'c' && h->scalar_size == 8 && x->type && x->type->kind == CPP_INTEGER && x->type->size == 4 && name_it(e, c, 0)) {
            /* x86-32 reads the upper half by itself. */
            cpp_node *const up = cpp_node_new(e->f, CPP_BINARY, cpp_scalar(e->f, "uint64_t"));
            if (!up) return x;
            strcpy(up->op, ">>");
            up->a = cpp_cast_to(e->f, up->type, cpp_name_node(e->f, c->e));
            up->b = cpp_number(e->f, 32);
            return cpp_cast_to(e->f, x->type, up);
        }
        if (place != XXDECOMPILER_EH_SITE_OBJECT || !x->type || !name_it(e, c, 0)) return give_up(e, "what is caught is read in an unknown way"), x;
        if (h->by_reference) return x->type->size == e->l->pointer ? address_of(e, c, x->type) : (give_up(e, "a reference is read in parts"), x);
        if (x->type->size > (h->scalar == 'p' ? e->l->pointer : h->scalar_size) || (x->type->kind == CPP_REAL) != (h->scalar == 'f')) return give_up(e, "what is caught is read as another type"), x;
        return cpp_cast_to(e->f, x->type, cpp_name_node(e->f, c->e));
    }
    if (c->at) {
        /* Into the copy. */
        if (!c->offset && x->kind == CPP_UNARY && !strcmp(x->op, "&") && x->a->kind == CPP_NAME && x->a->name == c->at)
            return address_of(e, c, cpp_pointer_to(e->f, c->at->type->to));
        const cpp_node *base = NULL;
        if (x->kind == CPP_INDEX && x->a->kind == CPP_NAME && x->a->name == c->at && cpp_number_of(x->b, &n)) base = x->a;
        else if (x->kind == CPP_BINARY && !strcmp(x->op, "+") && x->a->kind == CPP_NAME && x->a->name == c->at && cpp_number_of(x->b, &n)) base = x->a;
        else if (x->kind == CPP_NAME && x->name == c->at) base = x, n = 0;
        if (base) {
            const cpp_type *const item = c->at->type->to;
            const int64_t behind = n * (int64_t)item->size - c->offset;
            if (behind < 0 || (c->h->object_size && behind >= (int64_t)c->h->object_size)) return x; /* Another variable beside it. */
            if (!name_it(e, c, 0)) return x;
            cpp_node *y = cpp_node_new(e->f, CPP_BINARY, cpp_pointer_to(e->f, item)), *z;
            if (!y) return x;
            strcpy(y->op, "+");
            y->a = address_of(e, c, cpp_pointer_to(e->f, item));
            y->b = cpp_number(e->f, (uint64_t)(behind / item->size));
            if (behind % item->size) return give_up(e, "a handler uses the frame around what it caught"), x;
            if (!behind) y = y->a;
            if (x->kind != CPP_INDEX) return y;
            if ((z = cpp_node_new(e->f, CPP_UNARY, item)) == NULL) return x;
            strcpy(z->op, "*");
            z->a = y;
            return z;
        }
    }
    x->a = replace(e, c, x->a);
    x->b = replace(e, c, x->b);
    x->c = replace(e, c, x->c);
    x->d = replace(e, c, x->d);
    for (size_t i = 0; i < x->count; ++i) x->items[i] = replace(e, c, x->items[i]);
    return x;
}
static const cpp_node *copy_address(const cpp_node *argument, int64_t *n)
{
    const cpp_node *q = bare(argument);
    *n = 0;
    if (q->kind == CPP_BINARY && !strcmp(q->op, "+") && cpp_number_of(q->b, n)) q = q->a;
    if (q->kind == CPP_UNARY && !strcmp(q->op, "&") && !*n) {
        q = q->a;
        if (q->kind == CPP_INDEX && cpp_number_of(q->b, n)) q = q->a;
    }
    return q->kind == CPP_NAME && q->name->type && q->name->type->kind == CPP_ARRAY && *n >= 0 && (uint64_t)*n < q->name->type->count ? q : NULL;
}
/* The array and the item that "__eh_copy_3(aiStack_38 + 8);" names. False: another statement; *p is NULL if it is not known. */
static bool copy_place(const cpp_node *s, const cpp_node **p, int64_t *n)
{
    const cpp_node *x = s->kind == CPP_EXPRESSION ? called(s->a) : NULL;
    if (!x || x->a->kind != CPP_NAME || strncmp(x->a->name->text, "__eh_copy_", 10)) return false;
    *p = x->count ? copy_address(x->items[0], n) : NULL;
    return true;
}
/* On x86 the PUSH before the synthetic copy can survive as a separate
 * assignment. Accept only the immediately preceding, private one-use
 * word. The object must fit in the frame and have a known extent. */
static const cpp_node *pushed_copy(const cpp_node *before, const cpp_node *s, uint64_t size, int64_t *n)
{
    const cpp_node *call = called(s->a), *set = before->kind == CPP_EXPRESSION ? before->a : NULL;
    if (!size || !call || call->count != 1 || !set || set->kind != CPP_ASSIGN || strcmp(set->op, "=") || set->a->kind != CPP_NAME) return NULL;
    const cpp_name *word = set->a->name;
    const cpp_node *argument = call->items[0];
    if (argument->kind != CPP_NAME || argument->name != word || word->kind != CPP_LOCAL || !word->type || word->type->size != 4 ||
        word->type->kind != CPP_INTEGER || word->type->is_volatile || word->addressed || word->writes != 1 || word->reads != 1) return NULL;
    const cpp_node *address = set->b;
    while (address->kind == CPP_CAST) {
        if (!address->type || address->type->size != 4 || (address->type->kind != CPP_INTEGER && address->type->kind != CPP_POINTER)) return NULL;
        address = address->a;
    }
    const cpp_node *p = copy_address(address, n);
    if (!p || p->name->kind != CPP_LOCAL || !p->name->type->to || !p->name->type->to->size ||
        size > p->name->type->size || (uint64_t)*n > (p->name->type->size - size) / p->name->type->to->size) return NULL;
    return p;
}
/* "__eh_copy_3(aiStack_38 + 8);" goes; its argument is where the object is. */
static bool take_copy(eh *e, caught *c, cpp_node *b)
{
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *p;
        int64_t n;
        if (!copy_place(b->items[i], &p, &n)) continue;
        if (!p && i && e->l->p->x86_32 && !c->h->by_reference && c->h->scalar == 'c') {
            p = pushed_copy(b->items[i - 1], b->items[i], c->h->object_size, &n);
            if (p && (b->items[i - 1] = node(e, CPP_EMPTY)) == NULL) return false;
        }
        if (!p) return give_up(e, "where the caught object is copied to is not known");
        c->at = p->name;
        c->offset = n * (int64_t)p->name->type->to->size;
        if (!name_it(e, c, c->h->object_size ? c->h->object_size : p->name->type->size - (uint64_t)c->offset)) return false;
        if (e->copy_count == MOST_COPIES) return give_up(e, "it has too many handlers");
        e->copies[e->copy_count].at = c->at;
        e->copies[e->copy_count].offset = c->offset;
        e->copies[e->copy_count].site = c->site;
        e->copies[e->copy_count++].end = c->h->object_size ? c->offset + c->h->object_size : INT64_MAX;
        b->items[i] = node(e, CPP_EMPTY);
        return b->items[i] != NULL;
    }
    return true;
}

/* Whether x uses bytes `from` to `end` of an array of the frame. */
static bool uses_place(const cpp_node *x, const cpp_name *at, int64_t from, int64_t end)
{
    int64_t n = 0;
    const cpp_node *base = NULL;
    if (!x) return false;
    if ((x->kind == CPP_INDEX || (x->kind == CPP_BINARY && !strcmp(x->op, "+"))) && x->a->kind == CPP_NAME && cpp_number_of(x->b, &n)) base = x->a;
    else if (x->kind == CPP_NAME) base = x, n = -1;
    if (base) return base->name == at && (n < 0 || ((n + 1) * (int64_t)at->type->to->size > from && n * (int64_t)at->type->to->size < end));
    if (uses_place(x->a, at, from, end) || uses_place(x->b, at, from, end) || uses_place(x->c, at, from, end) || uses_place(x->d, at, from, end)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (uses_place(x->items[i], at, from, end)) return true;
    return false;
}
/* A handler can hold a call that throws anew (the program's loop, written into
 * it once more), whose catch puts its own object where this one's was. */
typedef struct renewed {
    bool caught, again;  /* Such a catch was passed; a label or a loop was. */
    bool read_again;     /* Read behind one of these. */
    bool read_after;     /* Read behind such a catch. */
    bool unknown;        /* A copy not yet written, to this place or an unknown one. */
} renewed;
static void look_for_renewed(const eh *e, const caught *c, int64_t end, cpp_node *b, renewed *r)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        const cpp_node *p;
        int64_t n;
        if (copy_place(s, &p, &n) && c->at && (!p || (p->name == c->at && (uint64_t)n * c->at->type->to->size < (uint64_t)end))) r->unknown = true;
        if (s->kind == CPP_LABEL || s->kind == CPP_DO || s->kind == CPP_WHILE || s->kind == CPP_FOR) r->again = true;
        const size_t inside = inner(s, in, INNER);
        const bool part = inside && s->kind != CPP_BLOCK && s->kind != CPP_TRY;
        const cpp_node *const own = inside ? part ? s->a : NULL : s;
        if (own && ((c->at && uses_place(own, c->at, c->offset, end)) || mentions_site(e, own, c->site, XXDECOMPILER_EH_SITE_OBJECT, false) || mentions_site(e, own, c->site, XXDECOMPILER_EH_SITE_OBJECT + 4, false) || mentions_site(e, own, c->site, XXDECOMPILER_EH_SITE_EXCEPTION, false))) {
            r->read_again = r->read_again || r->again;
            r->read_after = r->read_after || r->caught;
        }
        for (size_t k = 0; k < inside; ++k) look_for_renewed(e, c, end, in[k], r);
        if (s->kind != CPP_TRY) continue;
        if (s->value == c->site + 1) r->caught = true;
        for (size_t k = 0; c->at && k < e->copy_count; ++k)
            if (s->value == e->copies[k].site + 1 && e->copies[k].at == c->at && e->copies[k].offset < end && e->copies[k].end > c->offset) r->caught = true;
    }
}
static bool stays_caught(eh *e, const caught *c, cpp_node *h)
{
    renewed r = {0};
    look_for_renewed(e, c, c->h->object_size ? c->offset + c->h->object_size : INT64_MAX, h, &r);
    return !(r.unknown || r.read_after || (r.caught && r.read_again)) || give_up(e, "what is caught is read where another exception may have taken its place");
}

/* ---- Itanium: what the runtime is asked for -------------------------------- */
enum { MOST_NAMES = 8 };
typedef struct exception {
    caught *c;               /* NULL: a clean-up. */
    const cpp_name *own[MOST_NAMES], *object[MOST_NAMES]; /* Variables that hold the exception, and the address of what is caught. */
    size_t own_count, object_count;
    const cpp_node *begun;   /* Where the catch began. */
    bool failed;
} exception;
static size_t refers(const cpp_node *x, const cpp_name *n)
{
    if (!x) return 0;
    size_t found = (x->kind == CPP_NAME && x->name == n) + refers(x->a, n) + refers(x->b, n) + refers(x->c, n) + refers(x->d, n);
    for (size_t i = 0; i < x->count; ++i) found += refers(x->items[i], n);
    return found;
}
static size_t sets(const cpp_node *x, const cpp_name *n)
{
    if (!x) return 0;
    size_t found = (x->kind == CPP_ASSIGN && x->a->kind == CPP_NAME && x->a->name == n) + (x->kind == CPP_DECLARE && x->a && x->name == n) + sets(x->a, n) + sets(x->b, n) + sets(x->c, n) + sets(x->d, n);
    for (size_t i = 0; i < x->count; ++i) found += sets(x->items[i], n);
    return found;
}
static bool among(const cpp_name *const *names, size_t count, const cpp_name *n)
{
    for (size_t i = 0; i < count; ++i)
        if (names[i] == n) return true;
    return false;
}
static bool is_exception(const eh *e, const exception *x, size_t which, const cpp_node *n)
{
    size_t site;
    unsigned place;
    /* A narrowing copy of a reused slot is a result, never the saved
     * pointer. Leave it for result_uses, including after end_catch. */
    while (n->kind == CPP_CAST) {
        if (!n->type || n->type->size < e->l->pointer) return false;
        n = n->a;
    }
    return n->kind == CPP_NAME ? among(x->own, x->own_count, n->name) : marker(e, n, &site, &place) && site == which && place == XXDECOMPILER_EH_SITE_EXCEPTION;
}
/* __eh_begin_catch(exception) */
static bool is_object(const eh *e, const exception *x, size_t which, const cpp_node *n)
{
    const cpp_node *c = called(n);
    return c && c->count == 1 && (is_callee(c, "__eh_begin_catch") || is_callee(c, "__eh_caught_object")) && is_exception(e, x, which, c->items[0]);
}
static cpp_name *set_by(const cpp_node *s, const cpp_node **value)
{
    if (s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && !s->a->op[1] && s->a->a->kind == CPP_NAME) return *value = s->a->b, s->a->a->name;
    if (s->kind == CPP_DECLARE && s->a) return *value = s->a, s->name;
    return NULL;
}
/* Clang -O0 can route two landing pads through a shared outer catch.
 * The initial selector takes a constant branch. A jump back into its
 * other arm tests a fresh selector after the inner catch has ended. */
static const cpp_node *spill_begin(const cpp_node *s, const cpp_name *saved)
{
    const cpp_node *value = NULL;
    if (!set_by(s, &value) && s->kind == CPP_EXPRESSION) value = s->a;
    const cpp_node *call = called(value);
    if (!is_callee(call, "__eh_begin_catch") || call->count != 1) return NULL;
    const cpp_node *arg = call->items[0];
    while (arg->kind == CPP_CAST) {
        if (!arg->type || arg->type->size != 8 || (arg->type->kind != CPP_INTEGER && arg->type->kind != CPP_POINTER)) return NULL;
        arg = arg->a;
    }
    return arg->kind == CPP_NAME && arg->name == saved ? call : NULL;
}
static bool spill_local(const cpp_name *n, unsigned size)
{
    return n && n->kind == CPP_LOCAL && n->type && n->type->kind == CPP_INTEGER &&
           n->type->size == size && !n->type->is_volatile && !n->addressed;
}
static bool spill_marker(const eh *e, const cpp_node *value, size_t *site, unsigned expected)
{
    unsigned place;
    return marker(e, value, site, &place) && place == expected && value->type && !value->type->is_volatile &&
           value->type->kind == CPP_INTEGER && value->type->size == (expected == XXDECOMPILER_EH_SITE_EXCEPTION ? 8u : 4u);
}
static bool selector_number(const cpp_node *x, int64_t *value)
{
    return constant(x, value) && *value >= 0 && *value <= INT32_MAX;
}
static bool split_spill(eh *e, cpp_node *b)
{
    const cpp_node *root = e->f->body, *value;
    size_t first, second, site;
    int64_t direct, initial, match, k;
    if (b->count < 2) return true;
    cpp_node *store = b->items[b->count - 2], *branch = b->items[b->count - 1];
    if (branch->kind != CPP_IF || !branch->c || !constant(branch->a, &direct)) return true;
    const cpp_name *saved = set_by(store, &value);
    if (!spill_local(saved, 8) || store->kind != CPP_EXPRESSION ||
        !spill_marker(e, value, &first, XXDECOMPILER_EH_SITE_EXCEPTION)) return true;
    cpp_node *outer = branch->b, *body = branch->c;
    if (outer->count < 4 || body->count < 3 || refers(branch, saved) != 4) return true;
    const cpp_name *tag = set_by(outer->items[0], &value);
    if (!spill_local(tag, 4) || !selector_number(value, &initial) || refers(root, tag) != 4) return true;
    cpp_node *label = outer->items[1], *guard = outer->items[2], *jump = body->items[body->count - 1];
    if (label->kind != CPP_LABEL || jump->kind != CPP_GOTO || strcmp(label->text, jump->text) ||
        uses_of(root->items, root->count, label->text) != 1 || labels_wanted(branch, root, body)) return true;
    if (guard->kind != CPP_IF || guard->c || guard->a->kind != CPP_BINARY || strcmp(guard->a->op, "!=") ||
        guard->a->a->kind != CPP_NAME || guard->a->a->name != tag || !selector_number(guard->a->b, &match) ||
        (direct && match != initial)) return true;
    if (!guard->b->count || !is_runtime(guard->b->items[0], "__eh_leave") || called(guard->b->items[0]->a)->count) return true;
    const cpp_node *enter = spill_begin(body->items[0], saved), *resume = spill_begin(outer->items[3], saved);
    cpp_node *test = body->items[body->count - 2];
    if (!enter || !resume || test->kind != CPP_IF || !test->c || test->a->kind != CPP_BINARY ||
        strcmp(test->a->op, "==") || !spill_marker(e, test->a->a, &second, XXDECOMPILER_EH_SITE_CLAUSE) ||
        first == second || !selector_number(test->a->b, &k)) return true;
    for (unsigned i = 0; i < 2; ++i) {
        cpp_node *arm = i ? test->c : test->b;
        if (arm->count != 3 || arm->items[0]->kind != CPP_EXPRESSION || set_by(arm->items[0], &value) != saved ||
            !spill_marker(e, value, &site, XXDECOMPILER_EH_SITE_EXCEPTION) || site != second ||
            !is_runtime(arm->items[1], "__eh_end_catch") || called(arm->items[1]->a)->count ||
            set_by(arm->items[2], &value) != tag ||
            !selector_number(value, &k) || (k == match) != (i == 0)) return true;
    }

    list out = {0};
    spill *pair = cpp_new(e->l->arena, sizeof(*pair));
    if (!pair || !add_all(e, &out, b->items, b->count - 2)) return false;
    *pair = (spill){saved, first, direct ? first : second, e->spills};
    e->spills = pair;
    if (direct) resume->items[0] = store->a->b;
    else {
        /* Restore the selector test before the outer catch. Both paths
         * close the inner catch, including propagation to the caller. */
        enter->items[0] = store->a->b;
        resume->items[0] = test->b->items[0]->a->b;
        test->a->op[0] = '!';
        guard->a = test->a;
        if (!add_all(e, &out, body->items, body->count - 2) || !add(e, &out, test->b->items[1]) || !add(e, &out, guard)) return false;
    }
    if (!add_all(e, &out, outer->items + 3, outer->count - 3)) return false;
    b->items = out.items;
    b->count = out.count;
    return true;
}
static bool reuse_slot(eh *e, const cpp_name *slot)
{
    if (among(e->reused, e->reused_count, slot)) return true;
    if (e->reused_count == MOST_COPIES) return false;
    e->reused[e->reused_count++] = slot;
    return true;
}
/* MinGW x64 can save both the exception and its selector across the
 * inner end_catch. The selector comparison has already been propagated
 * to constants, but a full-width store survives when the same slot also
 * holds a narrow payload or result. Only remove the spill if result_uses
 * can subsequently prove every remaining access independent of it. */
static bool selector_spill(eh *e, cpp_node *b)
{
    if (b->count < 5) return true;
    const cpp_node *value;
    size_t site;
    int64_t tag, tested, match;
    const cpp_name *saved = set_by(b->items[0], &value);
    if (!saved || !spill_marker(e, value, &site, XXDECOMPILER_EH_SITE_EXCEPTION)) return true;
    cpp_node *store = b->items[1], *end = b->items[2], *guard = b->items[3];
    const cpp_name *slot = set_by(store, &value);
    if (store->kind != CPP_EXPRESSION || !slot || slot == saved || slot->kind != CPP_LOCAL ||
        !slot->type || slot->type->kind != CPP_INTEGER || slot->type->size != 8 || slot->type->is_volatile ||
        !selector_number(value, &tag) || !is_runtime(end, "__eh_end_catch") || called(end->a)->count ||
        guard->kind != CPP_IF || guard->c || guard->a->kind != CPP_BINARY || strcmp(guard->a->op, "!=") ||
        !selector_number(guard->a->a, &tested) || tested != tag || !selector_number(guard->a->b, &match) ||
        !guard->b->count || !is_runtime(guard->b->items[0], "__eh_leave") || called(guard->b->items[0]->a)->count ||
        !spill_begin(b->items[4], saved)) return true;
    if (!reuse_slot(e, slot)) return false;
    guard->a = cpp_number(e->f, tag != match);
    b->items[1] = node(e, CPP_EMPTY);
    return guard->a && b->items[1];
}
static bool split_spills(eh *e, cpp_node *b)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        for (size_t n = inner(b->items[i], in, INNER); n--;)
            if (!split_spills(e, in[n])) return false;
    }
    return selector_spill(e, b) && split_spill(e, b);
}
static bool shared_spill(const eh *e, size_t first, size_t second)
{
    for (const spill *s = e->spills; s; s = s->next)
        if (s->first == first && s->second == second) return true;
    return false;
}
static bool take_names(eh *e, exception *x, size_t which, cpp_node *b, const cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        const cpp_node *value = NULL;
        const cpp_name *n = set_by(s, &value);
        const bool own = n && is_exception(e, x, which, value), object = n && !own && is_object(e, x, which, value);
        if (own || object) {
            if ((own ? x->own_count : x->object_count) == MOST_NAMES || sets(root, n) != 1) return give_up(e, "the exception is kept in an unknown way");
            if (own) x->own[x->own_count++] = n;
            else x->object[x->object_count++] = n;
        }
        const bool begins = (object && is_callee(called(value), "__eh_begin_catch")) || (is_runtime(s, "__eh_begin_catch") && is_object(e, x, which, s->a));
        if (own || object || begins) {
            cpp_node *y = node(e, s->kind == CPP_DECLARE ? CPP_DECLARE : CPP_EMPTY);
            if (!y) return false;
            y->name = s->name;
            y->type = s->type;
            if (begins) x->begun = y;
            b->items[i] = y;
            continue;
        }
        for (size_t n2 = inner(s, in, INNER), k = 0; k < n2; ++k)
            if (!take_names(e, x, which, in[k], root)) return false;
    }
    return true;
}
static cpp_node *put_object(eh *e, exception *x, size_t which, cpp_node *n)
{
    if (!n || e->l->failed) return n;
    if (is_object(e, x, which, n) || (n->kind == CPP_NAME && among(x->object, x->object_count, n->name))) {
        const cpp_type *const any = cpp_pointer_to(e->f, cpp_scalar(e->f, "void")), *const type = n->kind == CPP_NAME && n->type ? n->type : any;
        if (!x->c || !x->c->h->type || !name_it(e, x->c, 0)) return give_up(e, "what is caught is read in an unknown way"), n;
        return x->c->h->scalar == 'p' ? cpp_cast_to(e->f, type, cpp_name_node(e->f, x->c->e)) : address_of(e, x->c, type);
    }
    n->a = put_object(e, x, which, n->a);
    n->b = put_object(e, x, which, n->b);
    n->c = put_object(e, x, which, n->c);
    n->d = put_object(e, x, which, n->d);
    for (size_t i = 0; i < n->count; ++i) n->items[i] = put_object(e, x, which, n->items[i]);
    return n;
}
/* "*(uint32_t *)&e" is e. */
static cpp_node *plain_reads(eh *e, const caught *c, cpp_node *n)
{
    if (!n) return n;
    if (n->kind == CPP_UNARY && !strcmp(n->op, "*") && n->type) {
        const cpp_node *p = n->a;
        int64_t v;
        for (;;) {
            if (p->kind == CPP_CAST) p = p->a;
            else if (p->kind == CPP_BINARY && !strcmp(p->op, "+") && cpp_number_of(p->b, &v) && !v) p = p->a;
            else break;
        }
        if (p->kind == CPP_UNARY && !strcmp(p->op, "&") && p->a->kind == CPP_NAME && p->a->name == c->e && n->type->size == c->h->scalar_size && (n->type->kind == CPP_REAL) == (c->h->scalar == 'f')) return cpp_cast_to(e->f, n->type, cpp_name_node(e->f, c->e));
    }
    if (n->kind == CPP_ASSIGN && n->a->kind == CPP_UNARY) n->a->a = plain_reads(e, c, n->a->a); /* It stays a place. */
    else n->a = plain_reads(e, c, n->a);
    n->b = plain_reads(e, c, n->b);
    n->c = plain_reads(e, c, n->c);
    n->d = plain_reads(e, c, n->d);
    for (size_t i = 0; i < n->count; ++i) n->items[i] = plain_reads(e, c, n->items[i]);
    return n;
}
static size_t addresses(const cpp_node *x, const cpp_name *n)
{
    if (!x) return 0;
    size_t found = (x->kind == CPP_UNARY && !strcmp(x->op, "&") && x->a->kind == CPP_NAME && x->a->name == n) + addresses(x->a, n) + addresses(x->b, n) + addresses(x->c, n) + addresses(x->d, n);
    for (size_t i = 0; i < x->count; ++i) found += addresses(x->items[i], n);
    return found;
}
/* Nobody can have changed the object before the last time it is read: a copy does as well. */
static bool copy_does(const cpp_node *h, const cpp_node *begun, const cpp_name *n)
{
    bool on = false, call = false;
    if (addresses(h, n)) return false;
    for (size_t i = 0; i < h->count; ++i) {
        const cpp_node *s = h->items[i];
        if (s == begun) {
            on = true;
            continue;
        }
        const bool reads = refers(s, n) != 0, calls = cpp_has_call(s);
        if (reads && (!on || call || (calls && s->kind != CPP_EXPRESSION && s->kind != CPP_DECLARE && s->kind != CPP_RETURN))) return false;
        call = call || (on && calls);
    }
    return true;
}
/* GCC 15 can reuse the saved exception slot for an integer result once
 * __cxa_begin_catch has consumed the pointer. Recognize only a store to
 * the low word, not an escaped address or a read-modify-write. */
static cpp_node *result_store(const cpp_node *s, const cpp_name *slot)
{
    if (s->kind != CPP_EXPRESSION || s->a->kind != CPP_ASSIGN || strcmp(s->a->op, "=")) return NULL;
    const cpp_node *to = s->a->a, *value = s->a->b;
    if (to->kind != CPP_UNARY || strcmp(to->op, "*") || !to->type || to->type->kind != CPP_INTEGER ||
        to->type->size != 4 || to->type->is_volatile || to->a->kind != CPP_CAST ||
        !value->type || value->type->kind != CPP_INTEGER || value->type->size != 4) return NULL;
    const cpp_node *address = to->a->a;
    if (address->kind != CPP_UNARY || strcmp(address->op, "&") || address->a->kind != CPP_NAME ||
        address->a->name != slot || refers(value, slot)) return NULL;
    return address->a;
}
static bool result_after_begin(eh *e, const exception *x, const cpp_node *h, const cpp_name *slot)
{
    if (!x->begun || !e->l->p->windows || e->l->pointer != 8 || slot->kind != CPP_LOCAL || !slot->type ||
        slot->type->kind != CPP_INTEGER || slot->type->size != 8 || slot->type->is_volatile) return false;
    for (size_t i = 1; i < h->count; ++i) {
        if (h->items[i - 1] != x->begun || !result_store(h->items[i], slot)) continue;
        return reuse_slot(e, slot);
    }
    return false;
}
/* After the handlers and common returns have been put together, check
 * every remaining use, including those outside the copied handler.
 * Only narrow reads after a store in the same straight-line block are
 * valid. Assign the whole local so that these reads have defined bits. */
static bool result_uses(cpp_node *n, const cpp_name *slot, bool written)
{
    if (!n) return true;
    if (n->kind == CPP_BLOCK) {
        written = false;
        for (size_t i = 0; i < n->count; ++i) {
            cpp_node *s = n->items[i];
            cpp_node *name = result_store(s, slot);
            if (name) {
                s->a->a = name;
                s->a->type = slot->type;
                written = true;
            } else {
                if (s->kind == CPP_LABEL || s->kind == CPP_CASE || s->kind == CPP_DEFAULT) written = false;
                if (!result_uses(s, slot, written)) return false;
                if (s->kind != CPP_EXPRESSION && s->kind != CPP_EMPTY) written = false;
            }
        }
        return true;
    }
    if (n->kind == CPP_CAST && n->a->kind == CPP_NAME && n->a->name == slot)
        return written && n->type && n->type->kind == CPP_INTEGER && n->type->size && n->type->size <= 4;
    if ((n->kind == CPP_NAME || (n->kind == CPP_DECLARE && n->a)) && n->name == slot) return false;
    if (!result_uses(n->a, slot, written) || !result_uses(n->b, slot, written) ||
        !result_uses(n->c, slot, written) || !result_uses(n->d, slot, written)) return false;
    for (size_t i = 0; i < n->count; ++i)
        if (!result_uses(n->items[i], slot, written)) return false;
    return true;
}
/* The exception of a site in one of its handlers. */
static bool take_exception(eh *e, caught *c, size_t which, cpp_node *h, const char **type)
{
    exception x = {.c = c};
    for (size_t before = 1; before != x.own_count + x.object_count;) {
        before = x.own_count + x.object_count;
        if (!take_names(e, &x, which, h, h)) return false;
    }
    (void)put_object(e, &x, which, h);
    for (size_t i = 0; i < x.own_count; ++i)
        if (refers(h, x.own[i]) && !result_after_begin(e, &x, h, x.own[i])) return give_up(e, "the exception is used in an unknown way");
    if (e->l->failed || !c) return !e->l->failed;
    /* Of an end before that the catches around are meant. */
    for (size_t i = 0; x.begun && i < h->count && h->items[i] != x.begun; ++i)
        if (is_runtime(h->items[i], "__eh_end_catch")) h->items[i]->value = 1;
    *type = c->h->type;
    if (!*type || c->h->scalar == 'p') return true;
    if (c->h->scalar != 'c' && c->e) (void)plain_reads(e, c, h);
    if (c->h->scalar == 'c' || (c->e && !copy_does(h, x.begun, c->e))) *type = cpp_text(e->l->arena, "%s &", *type);
    return *type != NULL;
}

static cpp_node *go(eh *e, const char *label);
static bool pure_set(const cpp_node *s);
static bool only_locals(const cpp_node *x);
/* What of a catch is over when __cxa_end_catch is called. C++ does it where the
 * handler is left: so what is still done behind it has to stand outside. */
enum { KIND_CLEANS = 1, KIND_PLAIN, KIND_OBJECT }; /* Of a CPP_CATCH, in `value`: a clean-up; what is caught has no destructor; it may have one. */
enum { MOST_DEPTH = 16 };
typedef struct ending {
    unsigned kinds[MOST_DEPTH]; /* The catches around, the innermost last. */
    size_t depth;
    size_t early;               /* So many around the innermost were over before it began. */
    list *out;                  /* What has to stand behind the try, */
    const char *label;          /* where this leads there. */
} ending;
static bool only_ends(const cpp_node *s)
{
    if (quiet(s) || pure_set(s)) return true;
    if (s->kind == CPP_GOTO || s->kind == CPP_BREAK || s->kind == CPP_CONTINUE || s->kind == CPP_LABEL || s->kind == CPP_THROW) return true;
    return s->kind == CPP_RETURN && (!s->a || (!cpp_has_effect(s->a) && only_locals(s->a)));
}
static bool objects_ended(const ending *at, int ended)
{
    for (int k = 0; k < ended; ++k)
        if (at->kinds[at->depth - 1 - (size_t)k] == KIND_OBJECT) return true;
    return false;
}
/* Every way to a label has as many catches open. */
static bool arrives(eh *e, const char *label, int open)
{
    for (size_t i = 0; i < e->arrival_count; ++i)
        if (!strcmp(e->arrivals[i].name, label)) return e->arrivals[i].open == open;
    if (e->arrival_count == MOST_COPIES) return false;
    e->arrivals[e->arrival_count].name = label;
    e->arrivals[e->arrival_count++].open = open;
    return true;
}
static int open_at(const eh *e, const char *label)
{
    for (size_t i = 0; i < e->arrival_count; ++i)
        if (!strcmp(e->arrivals[i].name, label)) return e->arrivals[i].open;
    return -1;
}
static bool has_try(cpp_node *s)
{
    cpp_node *in[INNER];
    if (s->kind == CPP_TRY) return true;
    for (size_t n = inner(s, in, INNER); n--;)
        for (size_t i = 0; i < in[n]->count; ++i)
            if (has_try(in[n]->items[i])) return true;
    return false;
}
static bool asks_runtime(const cpp_node *x)
{
    if (!x) return false;
    if (is_runtime(x, "__eh_end_catch") || is_runtime(x, "__eh_rethrow")) return true;
    if (asks_runtime(x->a) || asks_runtime(x->b) || asks_runtime(x->c) || asks_runtime(x->d)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (asks_runtime(x->items[i])) return true;
    return false;
}
/* catch (...) { clean-up; end of the catches it leaves; clean-up; throw; } */
static bool end_clean_up(eh *e, cpp_node *b, const ending *at, int ended)
{
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (is_runtime(s, "__eh_end_catch")) {
            if ((size_t)ended >= at->depth) return give_up(e, "where a handler ends is not known (1)");
            ++ended;
            if ((b->items[i] = node(e, CPP_EMPTY)) == NULL) return false;
        } else if (asks_runtime(s)) return give_up(e, "where a handler ends is not known (2)");
        else if (!only_ends(s) && objects_ended(at, ended)) return give_up(e, "a clean-up around a handler comes after the end of what it caught");
    }
    return true;
}
/* `ended`: how many of the catches are over; -1: no path leads here. */
static bool end_catches(eh *e, cpp_node *b, ending *at, int *ended, bool last, bool looped)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        const bool objects = objects_ended(at, *ended);
        if (is_runtime(s, "__eh_end_catch")) {
            if (looped || *ended < 0 || (size_t)*ended >= at->depth) return give_up(e, "where a handler ends is not known");
            if (s->value) {
                ++at->early;
                if (at->early >= at->depth || at->kinds[at->depth - 1 - at->early] != KIND_PLAIN || *ended) return give_up(e, "a handler is over before the one in it begins");
            } else *ended += 1 + (int)at->early, at->early = 0;
            if ((b->items[i] = node(e, CPP_EMPTY)) == NULL) return false;
            continue;
        }
        if (is_runtime(s, "__eh_rethrow")) {
            if (!at->depth || *ended > 0) return give_up(e, "an exception is thrown again outside of its handler");
            if ((b->items[i] = s = node(e, CPP_THROW)) == NULL) return false;
        }
        if (s->kind == CPP_LABEL) {
            const int open = open_at(e, s->text);
            if (*ended < 0) *ended = open < 0 ? 0 : (int)at->depth - open;
            if (*ended < 0 || !arrives(e, s->text, (int)at->depth - *ended)) return give_up(e, "where a handler ends is not known");
            continue;
        }
        if (s->kind == CPP_GOTO && *ended >= 0 && !arrives(e, s->text, (int)at->depth - *ended)) return give_up(e, "where a handler ends is not known");
        if (*ended > 0 && !only_ends(s)) {
            if (*ended != 1 || looped || !at->out || at->label || (!last && falls(b->items + i, b->count - i))) {
                /* An exception without a destructor may as well be over later. */
                if (objects || has_try(s)) return give_up(e, "what is done behind a handler cannot be told from what it does");
                goto stays;
            }
            at->label = cpp_text(e->l->arena, "behind_%u", ++e->labels);
            if (!add_all(e, at->out, b->items + i, b->count - i)) return false;
            if (!at->label || (b->items[i] = go(e, at->label)) == NULL || !arrives(e, at->label, (int)at->depth - *ended)) return false;
            b->count = i + 1;
            *ended = -1;
            return true;
        }
    stays:;
        if (s->kind == CPP_RETURN && at->depth && *ended >= 0 && (size_t)*ended != at->depth) {
            bool plain = true;
            for (size_t k = 0; k < at->depth; ++k) plain = plain && at->kinds[k] == KIND_PLAIN;
            if (!plain) return give_up(e, "a handler is left without its end");
        }
        const bool here_last = last && i + 1 == b->count;
        if (s->kind == CPP_TRY) {
            list behind_it = {0};
            ending inside = {.depth = at->depth + 1, .out = &behind_it};
            int body = *ended, join = -1;
            if (at->depth + 1 == MOST_DEPTH) return give_up(e, "its handlers are too deep in each other");
            memcpy(inside.kinds, at->kinds, sizeof(at->kinds));
            ending same = *at;
            same.out = NULL;
            if (!end_catches(e, s->a, &same, &body, false, looped)) return false;
            if (body >= 0 && falls(s->a->items, s->a->count)) join = body;
            for (size_t k = 0; k < s->count; ++k) {
                cpp_node *const c = s->items[k];
                const bool cleans = c->value == KIND_CLEANS;
                int own = *ended > 0 ? *ended : 0;
                /* A clean-up is no catch of its own. */
                inside.kinds[at->depth] = (unsigned)c->value;
                inside.depth = at->depth + !cleans;
                inside.label = NULL;
                inside.early = 0;
                const size_t before = behind_it.count;
                if (!cleans && own) return give_up(e, "a handler stands behind the end of another");
                if (cleans) {
                    if (!end_clean_up(e, c->b, at, own)) return false;
                    continue;
                }
                if (!end_catches(e, c->b, &inside, &own, true, looped)) return false;
                if (inside.label) {
                    if (before) return give_up(e, "what is done behind a handler cannot be told from what it does");
                    cpp_node *label = node(e, CPP_LABEL);
                    list whole = {0};
                    if (!label || !add(e, &whole, label) || !add_all(e, &whole, behind_it.items, behind_it.count)) return false;
                    label->text = inside.label;
                    behind_it = whole;
                } else if (own >= 0 && falls(c->b->items, c->b->count)) {
                    if (!own && c->value == KIND_OBJECT) return give_up(e, "a handler is left without its end");
                    if (own) --own;
                    if (join >= 0 && join != own && at->depth) return give_up(e, "where a handler ends is not known");
                    join = own;
                }
            }
            if (behind_it.count) {
                /* goto over; behind: ...; over: */
                list whole = {0};
                cpp_node *label = node(e, CPP_LABEL);
                if (!label || (label->text = cpp_text(e->l->arena, "over_%u", ++e->labels)) == NULL || !add_all(e, &whole, b->items, i + 1)) return false;
                if (goes_on(s) && !add(e, &whole, go(e, label->text))) return false;
                if (!add_all(e, &whole, behind_it.items, behind_it.count) || !add(e, &whole, label)) return false;
                if (!add_all(e, &whole, b->items + i + 1, b->count - i - 1)) return false;
                b->items = whole.items;
                b->count = whole.count;
            }
            *ended = join;
            continue;
        }
        if (s->kind == CPP_IF) {
            int yes = *ended, no = *ended;
            if (!end_catches(e, s->b, at, &yes, here_last, looped) || (s->c && !end_catches(e, s->c, at, &no, here_last, looped))) return false;
            if (!falls(s->b->items, s->b->count)) yes = -1;
            if (s->c && !falls(s->c->items, s->c->count)) no = -1;
            if (yes >= 0 && no >= 0 && yes != no) return give_up(e, "where a handler ends is not known");
            *ended = yes >= 0 ? yes : no;
            continue;
        }
        const bool loop = s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_FOR || s->kind == CPP_SWITCH;
        for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
            if (!end_catches(e, in[k], at, ended, here_last && !loop, looped || (loop && at->depth))) return false;
        if (!goes_on(s)) *ended = -1;
        else if (*ended < 0 && loop) *ended = 0;
    }
    return true;
}

/* ---- One test -------------------------------------------------------------- */
static bool find_test_of(const eh *e, cpp_node *b, size_t site, cpp_node **where, size_t *index)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if ((s->kind == CPP_IF || s->kind == CPP_DO || s->kind == CPP_WHILE) && mentions_site(e, s->a, site, 0, false)) return *where = b, *index = i, true;
        for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
            if (find_test_of(e, in[k], site, where, index)) return true;
    }
    return false;
}
static bool find_test(const eh *e, cpp_node *b, cpp_node **where, size_t *index, size_t *site)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_IF || s->kind == CPP_DO || s->kind == CPP_WHILE)
            for (size_t k = 0; k < e->flat->site_count; ++k)
                if (mentions_site(e, s->a, k, 0, false)) {
                    *where = b, *index = i, *site = k;
                    return true;
                }
        const size_t n = inner(s, in, INNER);
        for (size_t k = 0; k < n; ++k)
            if (find_test(e, in[k], where, index, site)) return true;
    }
    return false;
}
/* The engine may have written the code of a call into its own handler. The
 * inner one goes first: which clause it takes has nothing to do with the outer. */
static void find_innermost(const eh *e, cpp_node **where, size_t *index, size_t site)
{
    for (bool deeper = true; deeper;) {
        cpp_node *const s = (*where)->items[*index], *branch[2] = {s->b, s->c};
        int64_t v;
        deeper = false;
        if (s->kind != CPP_IF) return;
        if (value_with(e, s->a, site, 0, 1, &v)) branch[v ? 1 : 0] = NULL;
        for (int k = 0; k < 2 && !deeper; ++k)
            deeper = branch[k] && find_test_of(e, branch[k], site, where, index);
    }
}
static bool leaves_only(const cpp_node *b)
{
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (s->kind == CPP_THROW && !s->a) return true;
        if (!quiet(s) && !is_runtime(s, "__eh_end_catch")) return false;
    }
    return false;
}
/* __eh_leave and __eh_terminate as C++. */
static bool speak(eh *e, cpp_node *b)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        const cpp_node *x = s->kind == CPP_EXPRESSION ? called(s->a) : NULL;
        if (is_callee(x, "__eh_leave")) {
            if ((b->items[i] = node(e, CPP_THROW)) == NULL) return false;
        } else if (is_callee(x, "__eh_terminate")) {
            cpp_node *y = node(e, CPP_EXPRESSION), *c = node(e, CPP_CALL), *v = node(e, CPP_VERBATIM);
            if (!y || !c || !v) return false;
            v->text = "std::terminate";
            c->a = v;
            c->type = cpp_scalar(e->f, "void");
            y->a = c;
            b->items[i] = y;
            e->l->uses_exception = true;
        }
        for (size_t n = inner(s, in, INNER); n--;)
            if (!speak(e, in[n])) return false;
    }
    return true;
}
static bool tidy(eh *e, cpp_node *b)
{
    for (unsigned i = 0; i < 100 && !jumps_into_dead(b, b); ++i)
        if (!prune(e, b, b)) return true;
    return !e->l->failed;
}
static bool only_locals(const cpp_node *x) /* Reads nothing but variables whose address nobody has. */
{
    if (!x) return true;
    if (x->kind == CPP_NAME) return x->name->kind != CPP_CALLEE && !x->name->addressed && (!x->type || x->type->kind != CPP_ARRAY);
    if (x->kind == CPP_INDEX || x->kind == CPP_CALL || (x->kind == CPP_UNARY && (x->op[0] == '*' || x->op[1]))) return false;
    return only_locals(x->a) && only_locals(x->b) && only_locals(x->c);
}
static bool pure_set(const cpp_node *s) { return s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && !s->a->op[1] && s->a->a->kind == CPP_NAME && !cpp_has_effect(s->a->b) && only_locals(s->a->b); }
/* The one call a statement makes, last of all it does. */
static const cpp_node *call_of(const eh *e, const cpp_node *s, const xxdecompiler_eh_site *site)
{
    const cpp_node *x = s->kind == CPP_EXPRESSION || s->kind == CPP_DECLARE || s->kind == CPP_RETURN ? s->a : NULL;
    if (x && x->kind == CPP_ASSIGN && !x->op[1] && x->a->kind == CPP_NAME) x = x->b;
    x = x ? called(x) : NULL;
    if (!x) return NULL;
    for (size_t i = 0; i < x->count; ++i)
        if (cpp_has_effect(x->items[i])) return NULL;
    if (x->a->kind != CPP_NAME) return cpp_has_effect(x->a) || site->target ? NULL : x;
    if (x->a->name->kind == CPP_CALLEE && site->target && x->a->name->address && x->a->name->address != site->target) return NULL;
    (void)e;
    return x;
}
static bool calls_anything(cpp_node *const *items, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (cpp_has_call(items[i])) return true;
    return false;
}
static cpp_node *go(eh *e, const char *label)
{
    cpp_node *g = node(e, CPP_GOTO);
    if (g) g->text = label;
    return g;
}
/* do BODY while (C): while (1) { BODY if (!C) break; } */
static bool open_loop(eh *e, cpp_node *b, size_t k)
{
    cpp_node *s = b->items[k], *test = node(e, CPP_IF), *not = cpp_node_new(e->f, CPP_UNARY, cpp_scalar(e->f, "int32_t"));
    list body = {0}, out = {0};
    if (has_continue(s->b)) return give_up(e, "a loop goes on from its middle to a call that throws");
    if (!test || !not) return false;
    strcpy(not->op, "!");
    not->a = s->a;
    test->a = not;
    if (!add(e, &out, node(e, CPP_BREAK)) || (test->b = block_of(e, &out)) == NULL) return false;
    if (!add_all(e, &body, s->b->items, s->b->count) || !add(e, &body, test)) return false;
    s->kind = CPP_WHILE;
    s->a = cpp_number(e->f, 1);
    return s->a && (s->b = block_of(e, &body)) != NULL;
}
/* Where control goes behind item k of a block: the rest of it and of those around it. False: into a loop's next round. */
static bool behind(eh *e, cpp_node *b, const cpp_node *target, size_t skip, list *out)
{
    if (b == target) return add_all(e, out, b->items + skip, b->count - skip);
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        for (size_t n = inner(s, in, INNER); n--;) {
            const size_t before = out->count;
            if (!behind(e, in[n], target, skip, out)) continue;
            if (!falls(out->items + before, out->count - before)) return true;
            if (s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_FOR || s->kind == CPP_SWITCH || s->kind == CPP_TRY) return false;
            return add_all(e, out, b->items + i + 1, b->count - i - 1);
        }
    }
    return false;
}
static bool find_label(cpp_node *b, const char *label, cpp_node **where, size_t *index)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        if (b->items[i]->kind == CPP_LABEL && !strcmp(b->items[i]->text, label)) return *where = b, *index = i, true;
        for (size_t n = inner(b->items[i], in, INNER); n--;)
            if (find_label(in[n], label, where, index)) return true;
    }
    return false;
}
static cpp_node *loop_around(cpp_node *b, const cpp_node *target, cpp_node *loop, cpp_node *in_block, size_t at, cpp_node **block, size_t *index)
{
    if (b == target) {
        *block = in_block, *index = at;
        return loop;
    }
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        const bool is_loop = s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_FOR || s->kind == CPP_SWITCH;
        for (size_t n = inner(s, in, INNER); n--;) {
            cpp_node *found = is_loop ? loop_around(in[n], target, s, b, i, block, index) : loop_around(in[n], target, loop, in_block, at, block, index);
            if (found) return found;
        }
    }
    return NULL;
}
/* Whether x asks for the exception of a site. What stands under a new test of
 * that site belongs to the next exception of the same call, not to this one. */
static bool asks_for(const eh *e, const cpp_node *x, size_t site)
{
    size_t s;
    unsigned p;
    if (!x || (x->kind == CPP_IF && mentions_site(e, x->a, site, 0, false))) return false;
    if (marker(e, x, &s, &p) && s == site && p) return true;
    if (asks_for(e, x->a, site) || asks_for(e, x->b, site) || asks_for(e, x->c, site) || asks_for(e, x->d, site)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (asks_for(e, x->items[i], site)) return true;
    return false;
}
/* A handler that is only a jump to where the handlers are: that code itself. */
static bool follow(eh *e, cpp_node *from, size_t site, list *h)
{
    for (unsigned round = 0; round < 8; ++round) {
        size_t last = h->count;
        cpp_node *where = NULL;
        size_t index = 0;
        list more = {0};
        while (last && quiet(h->items[last - 1])) --last;
        if (!last) return true;
        cpp_node *const s = h->items[last - 1];
        if (s->kind == CPP_GOTO) {
            if (!find_label(e->f->body, s->text, &where, &index)) return true;
            if (!behind(e, e->f->body, where, index + 1, &more)) return true;
        } else if (s->kind == CPP_BREAK) {
            cpp_node *loop = loop_around(e->f->body, from, NULL, NULL, 0, &where, &index);
            if (!loop || !where || !behind(e, e->f->body, where, index + 1, &more)) return true;
        } else return true;
        for (size_t i = 0; i < more.count; ++i)
            if (!goes_on(more.items[i])) more.count = i + 1;
        bool needed = false;
        for (size_t i = 0; i < more.count && !needed; ++i) needed = asks_for(e, more.items[i], site);
        if (!needed) return true;
        h->count = last - 1;
        if (!add_all(e, h, more.items, more.count)) return false;
    }
    return give_up(e, "its handlers are entered in an unknown way");
}
static bool transform(eh *e, cpp_node *b, size_t k, size_t which)
{
    const xxdecompiler_eh_site *const site = e->flat->sites + which;
    cpp_node *const s = b->items[k];
    list normal = {0}, thrown = {0}, moved = {0}, out = {0}, rest = {0}, tail = {0};
    size_t at = k;
    cpp_node *call = NULL;
    if (s->kind == CPP_DO) return open_loop(e, b, k);
    if (s->kind != CPP_IF) return give_up(e, "a loop starts with the test of an exception");
    /* Both ways. */
    for (int way = 0; way < 2; ++way) {
        list *to = way ? &thrown : &normal;
        int64_t v;
        if (value_with(e, s->a, which, 0, way, &v)) {
            cpp_node *branch = v ? s->b : s->c;
            if (branch && !add_all(e, to, branch->items, branch->count)) return false;
        } else {
            const copier plain = {0};
            cpp_node *c = way ? copy(e, &plain, s) : s;
            cpp_node *test = c ? cpp_new(e->l->arena, sizeof(*test)) : NULL;
            if (!test) return false;
            *test = *c;
            if ((test->a = without(e, s->a, which, 0, way)) == NULL || mentions_site(e, test->a, which, 0, false)) return give_up(e, "the test of an exception is part of another condition");
            if (!add(e, to, test)) return false;
        }
    }
    if (!add_all(e, &rest, b->items + k + 1, b->count - k - 1)) return false;
    /* The call. */
    if (site->before) {
        size_t i = 0;
        while (i < normal.count && (quiet(normal.items[i]) || pure_set(normal.items[i]))) ++i;
        if (i == normal.count) {
            if (falls(normal.items, normal.count)) {
                /* The call stands behind the test. */
                if (!add_all(e, &normal, rest.items, rest.count)) return false;
                rest.count = 0;
                while (i < normal.count && (quiet(normal.items[i]) || pure_set(normal.items[i]))) ++i;
            }
        }
        if (i == normal.count || !call_of(e, normal.items[i], site)) return give_up(e, "a call that throws is not where its test is");
        call = normal.items[i];
        for (size_t j = 0; j < i; ++j)
            if (!add(e, &out, normal.items[j])) return false;
        normal.items += i + 1;
        normal.count -= i + 1;
        normal.room = normal.count;
        list head = {0};
        if (!add_all(e, &head, b->items, k) || !add_all(e, &head, out.items, out.count)) return false;
        out = head;
    } else {
        while (at && (quiet(b->items[at - 1]) || pure_set(b->items[at - 1])) && !call_of(e, b->items[at - 1], site)) --at;
        if (!at || !call_of(e, b->items[at - 1], site)) return give_up(e, "a call that throws is not where its test is");
        call = b->items[--at];
        if (!add_all(e, &out, b->items, at)) return false;
        for (size_t i = at + 1; i < k; ++i)
            if (!add(e, b->items[i]->kind == CPP_EXPRESSION ? &moved : &out, b->items[i])) return false;
        if (call->kind == CPP_DECLARE) {
            /* Its variable is wanted behind the try. */
            cpp_node *d = node(e, CPP_DECLARE), *x = node(e, CPP_EXPRESSION), *set = cpp_node_new(e->f, CPP_ASSIGN, call->type);
            if (!d || !x || !set) return false;
            d->type = call->type;
            d->name = call->name;
            strcpy(set->op, "=");
            set->a = cpp_name_node(e->f, call->name);
            set->b = call->a;
            x->a = set;
            call = x;
            if (!add(e, &out, d)) return false;
        }
    }
    if (call->kind == CPP_RETURN) return give_up(e, "a call that throws gives the result");
    if (!follow(e, b, which, &thrown)) return false;
    /* With a test before a non-returning call we have removed the call
     * from normal. Only the exceptional path can reach the following code. */
    const bool normal_falls = !site->before && falls(normal.items, normal.count), thrown_falls = falls(thrown.items, thrown.count);
    const char *after = NULL;
    list behind_it = {0};
    bool inside = false;
    if (thrown_falls && !normal_falls) {
        /* What follows is the handlers' alone, up to a label the function goes to. */
        size_t i = 0;
        for (; i < rest.count; ++i)
            if (rest.items[i]->kind == CPP_LABEL) {
                const size_t all = uses_of(e->f->body->items, e->f->body->count, rest.items[i]->text), own = uses_of(rest.items, i, rest.items[i]->text) + uses_of(thrown.items, thrown.count, rest.items[i]->text);
                if (all > own) break;
            }
        if (!add_all(e, &thrown, rest.items, i)) return false;
        if (i < rest.count && falls(thrown.items, thrown.count) && !add(e, &thrown, go(e, rest.items[i]->text))) return false;
        if (!add_all(e, &behind_it, rest.items + i, rest.count - i)) return false;
        /* Or to the end of the block, over what only the function does. */
        if (i == rest.count && falls(thrown.items, thrown.count)) after = cpp_text(e->l->arena, "after_%u", ++e->labels);
    } else {
        if (!add_all(e, &behind_it, rest.items, rest.count)) return false;
        if (thrown_falls && normal_falls && normal.count) {
            inside = !calls_anything(normal.items, normal.count) && !calls_anything(moved.items, moved.count);
            for (size_t i = 0; inside && i < normal.count; ++i) inside = normal.items[i]->kind != CPP_LABEL;
            if (!inside) after = cpp_text(e->l->arena, "after_%u", ++e->labels);
        }
    }
    for (size_t i = 0; i < thrown.count; ++i) {
        /* A handler nobody can jump into. */
        cpp_node *const t = thrown.items[i];
        if (t->kind != CPP_LABEL || uses_of(e->f->body->items, e->f->body->count, t->text) <= uses_of(thrown.items, thrown.count, t->text)) continue;
        /* An end that both have: it goes behind the try. */
        bool own = falls(thrown.items + i, thrown.count - i);
        for (size_t j = i; j < thrown.count && !own; ++j) own = mentions_site(e, thrown.items[j], which, XXDECOMPILER_EH_SITE_CLAUSE, false) || mentions_site(e, thrown.items[j], which, XXDECOMPILER_EH_SITE_OBJECT, false);
        for (size_t j = i; j < thrown.count && !own; ++j) own = asks_runtime(thrown.items[j]);
        if (own || tail.count) return give_up(e, "the function jumps into a handler");
        if (!add_all(e, &tail, thrown.items + i, thrown.count - i)) return false;
        thrown.count = i;
        if (!add(e, &thrown, go(e, t->text))) return false;
        break;
    }
    /* The clause of this exception is not that of the next one of the same call. */
    for (size_t i = 0; i < thrown.count; ++i)
        if (mentions_site(e, thrown.items[i], which, 0, false)) return give_up(e, "a handler comes back to the call it belongs to");
    cpp_node *try = node(e, CPP_TRY);
    list body = {0}, catches = {0};
    if (!try || !add(e, &body, call)) return false;
    if (inside && (!add_all(e, &body, moved.items, moved.count) || !add_all(e, &body, normal.items, normal.count))) return false;
    if ((try->a = block_of(e, &body)) == NULL) return false;
    const cpp_node *const call_node = call_of(e, call, site);
    if (call_node && call_node->a->kind == CPP_NAME) {
        cpp_name *name = call_node->a->name;
        name->throws = true;
        /* Imports in the C text may have only a name. Keep the throwing
         * call's slot for the ThrowInfo lookup. */
        if (!e->flat->eh->itanium && site->before && name->kind == CPP_CALLEE && !name->address)
            name->address = site->target;
    }
    for (uint32_t n = 0; n < site->clause_count; ++n) {
        const xxdecompiler_eh_clause *clause = e->flat->clauses + site->first_clause + n;
        const copier k2 = {which, n + 1, ++e->labels, thrown.items, thrown.count};
        list own = {0};
        cpp_node *c = node(e, CPP_CATCH), *h;
        for (size_t i = 0; i < moved.count; ++i)
            if (!add(e, &own, copy(e, &(copier){0}, moved.items[i]))) return false;
        for (size_t i = 0; i < thrown.count; ++i)
            if (!add(e, &own, copy(e, &k2, thrown.items[i]))) return false;
        if (!c || (h = block_of(e, &own)) == NULL) return false;
        if (!choose(e, which, XXDECOMPILER_EH_SITE_CLAUSE, n + 1, h, h)) return false;
        if (after && falls(h->items, h->count)) {
            list longer = {0};
            if (!add_all(e, &longer, h->items, h->count) || !add(e, &longer, go(e, after)) || (h = block_of(e, &longer)) == NULL) return false;
        }
        if (!tidy(e, h) || !speak(e, h)) return false;
        c->value = KIND_CLEANS;
        if (e->flat->eh->itanium && clause->kind != XXDECOMPILER_EH_CATCH && !take_exception(e, NULL, which, h, NULL)) return false;
        if (clause->kind == XXDECOMPILER_EH_CATCH) {
            caught what = {.h = e->flat->eh->handlers + clause->handler, .site = which};
            c->text = what.h->type;
            c->value = what.h->type && what.h->scalar && what.h->scalar != 'c' ? KIND_PLAIN : KIND_OBJECT;
            if (e->flat->eh->itanium) {
                if (!stays_caught(e, &what, h) || !take_exception(e, &what, which, h, &c->text)) return false;
            } else {
                if (!take_copy(e, &what, h) || !stays_caught(e, &what, h)) return false;
                (void)replace(e, &what, h);
            }
            if (e->l->failed) return false;
            c->name = what.used ? what.e : NULL;
            /* Both reference and value catches use an address in the tree.
             * Only a value catch owns a copy that C++ will destroy. */
            if (c->name && what.h->scalar == 'c' && !what.h->by_reference) c->of = c->name->of;
            if (what.h->type && !what.h->type_known) return give_up(e, "the file does not say the name of a type that is caught");
            if ((!what.e || what.h->scalar == 'p') && !declare_type(e, what.h)) return false;
        } else if (leaves_only(h)) continue; /* What C++ does by itself. */
        c->b = h;
        if (!add(e, &catches, c)) return false;
    }
    try->value = which + 1;
    try->items = catches.items;
    try->count = catches.count;
    if (!catches.count) {
        if (!add_all(e, &out, body.items, body.count)) return false;
    } else if (!add(e, &out, try)) return false;
    if (!inside && (!add_all(e, &out, moved.items, moved.count) || !add_all(e, &out, normal.items, normal.count))) return false;
    if (after) {
        cpp_node *label = node(e, CPP_LABEL);
        if (!label) return false;
        label->text = after;
        if (!add(e, &out, label)) return false;
    }
    if (!add_all(e, &out, behind_it.items, behind_it.count)) return false;
    if (tail.count) {
        const char *over = falls(out.items, out.count) ? cpp_text(e->l->arena, "over_%u", ++e->labels) : NULL;
        cpp_node *label = node(e, CPP_LABEL);
        if (!label || (over && !add(e, &out, go(e, over))) || !add_all(e, &out, tail.items, tail.count)) return false;
        label->text = over;
        if (over && !add(e, &out, label)) return false;
    }
    b->items = out.items;
    b->count = out.count;
    return true;
}
/* Jumps to the end of the loop around them. */
static bool go_on(eh *e, cpp_node *b, const char *label)
{
    bool changed = false;
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_GOTO && !strcmp(s->text, label)) {
            if ((b->items[i] = node(e, CPP_CONTINUE)) == NULL) return false;
            changed = true;
        } else if (s->kind == CPP_SWITCH) {
            for (size_t n = inner(s, in, INNER); n--;)
                if (go_on(e, in[n], label)) changed = true;
        } else if (s->kind != CPP_WHILE && s->kind != CPP_DO && s->kind != CPP_FOR)
            for (size_t n = inner(s, in, INNER); n--;)
                if (go_on(e, in[n], label)) changed = true;
    }
    return changed;
}
/* A jump to what comes next anyway. */
static bool drop_jumps(eh *e, cpp_node *b, const char *next)
{
    bool changed = false;
    for (size_t i = b->count; i--;) {
        cpp_node *s = b->items[i], *in[INNER];
        size_t j = i + 1;
        const char *follows = NULL;
        while (j < b->count && quiet(b->items[j])) ++j;
        if (j < b->count) follows = b->items[j]->kind == CPP_LABEL ? b->items[j]->text : NULL;
        else follows = next;
        if (s->kind == CPP_GOTO && follows && !strcmp(s->text, follows)) {
            if ((b->items[i] = node(e, CPP_EMPTY)) == NULL) return false;
            changed = true;
            continue;
        }
        const bool loop = s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_FOR || s->kind == CPP_SWITCH;
        for (size_t n = inner(s, in, INNER); n--;) {
            if (drop_jumps(e, in[n], loop ? NULL : follows)) changed = true;
            for (size_t k = in[n]->count; loop && s->kind != CPP_SWITCH && k-- && (in[n]->items[k]->kind == CPP_LABEL || quiet(in[n]->items[k]));)
                if (in[n]->items[k]->kind == CPP_LABEL && go_on(e, in[n], in[n]->items[k]->text)) changed = true;
        }
    }
    return changed;
}

/* The end of a block, from a label on, that others go to as well: it goes to
 * the end of the function, out of the handlers. */
static bool shared_ends(eh *e, cpp_node *b, cpp_node *root, list *ends, cpp_node *finish)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER], *after = NULL;
        /* GCC shares the assignment of the result at the very end of
         * nested branches. It falls straight through to the same return
         * in the enclosing block. Take that return along with the label. */
        if (b->items[i]->kind == CPP_IF && e->flat->eh->itanium) {
            if (i + 1 == b->count) after = finish;
            else if (b == root && b->items[i + 1]->kind == CPP_RETURN &&
                     b->items[i + 1]->a && b->items[i + 1]->a->kind == CPP_NAME) after = b->items[i + 1];
        }
        for (size_t n = inner(b->items[i], in, INNER); n--;)
            if (!shared_ends(e, in[n], root, ends, after)) return false;
    }
    if (b == root) return true;
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (s->kind != CPP_LABEL || uses_of(root->items, root->count, s->text) <= uses_of(b->items, b->count, s->text)) continue;
        const bool falls_out = falls(b->items + i, b->count - i);
        if (falls_out) {
            if (!finish || i + 1 == b->count) continue;
            bool assignments = true;
            for (size_t j = i + 1; j < b->count; ++j) assignments = assignments && pure_set(b->items[j]);
            if (!assignments) continue;
        }
        bool own = false;
        cpp_node whole = {.kind = CPP_BLOCK, .items = b->items + i, .count = b->count - i};
        own = asks_runtime(&whole);
        for (size_t k = 0; k < e->flat->site_count && !own; ++k)
            own = !mentions_site(e, &whole, k, 0, false) && (mentions_site(e, &whole, k, XXDECOMPILER_EH_SITE_CLAUSE, false) || mentions_site(e, &whole, k, XXDECOMPILER_EH_SITE_OBJECT, false) || mentions_site(e, &whole, k, XXDECOMPILER_EH_SITE_EXCEPTION, false));
        for (size_t k = i; k < b->count && !own; ++k) own = b->items[k]->kind == CPP_CASE || b->items[k]->kind == CPP_DEFAULT || b->items[k]->kind == CPP_DECLARE || has_continue(&whole) || has_break(&whole);
        if (own) continue;
        cpp_node *g = go(e, s->text);
        list kept = {0};
        if (!g || !add_all(e, ends, b->items + i, b->count - i) || !add_all(e, &kept, b->items, i) || !add(e, &kept, g)) return false;
        if (falls_out) {
            if (!add(e, ends, copy(e, &(copier){0}, finish))) return false;
            e->shared_return = true;
        }
        b->items = kept.items;
        b->count = kept.count;
        break;
    }
    return true;
}
static bool move_ends(eh *e, cpp_node *root)
{
    list ends = {0}, all = {0};
    if (!shared_ends(e, root, root, &ends, NULL)) return false;
    if (!ends.count) return true;
    if (!add_all(e, &all, root->items, root->count)) return false;
    if (falls(all.items, all.count) && !add(e, &all, node(e, CPP_RETURN))) return false;
    if (!add_all(e, &all, ends.items, ends.count)) return false;
    root->items = all.items;
    root->count = all.count;
    return true;
}
/* One try can have a different entrance to each catch for each call:
 * GCC folds values known at that call into the assignments leading to
 * a common exit. Combine only consecutive calls whose catches all go
 * straight to those same exits. No handler falls into the next call. */
static bool common_catches(const cpp_node *first, const cpp_node *next)
{
    if (next->kind != CPP_TRY || !next->count || next->count != first->count ||
        next->a->count != 1 || next->a->items[0]->kind != CPP_EXPRESSION) return false;
    for (size_t j = 0; j < next->count; ++j) {
        const cpp_node *a = first->items[j], *b = next->items[j];
        if (b->value == KIND_CLEANS || (b->text && b->value != KIND_PLAIN) || (a->text == NULL) != (b->text == NULL) ||
            (b->text && strcmp(a->text, b->text)) || (a->name == NULL) != (b->name == NULL)) return false;
        const cpp_node *body = b->b;
        if (!a->b->count || !body->count || body->items[body->count - 1]->kind != CPP_GOTO ||
            a->b->items[a->b->count - 1]->kind != CPP_GOTO ||
            strcmp(a->b->items[a->b->count - 1]->text, body->items[body->count - 1]->text)) return false;
        for (size_t i = 0; i + 1 < body->count; ++i)
            if (!pure_set(body->items[i])) return false;
    }
    return true;
}
static void same_parameter(cpp_node *x, const cpp_name *from, cpp_name *to)
{
    if (!x || !from || from == to) return;
    if (x->kind == CPP_NAME && x->name == from) x->name = to, x->text = to->text;
    same_parameter(x->a, from, to);
    same_parameter(x->b, from, to);
    same_parameter(x->c, from, to);
    same_parameter(x->d, from, to);
    for (size_t i = 0; i < x->count; ++i) same_parameter(x->items[i], from, to);
}
/* Two copies of the outer catch have the same continuation. Apart from the
 * catch parameter, Clang can give the first assignment its own temporary in
 * each copy. Only a local confined to that copy can be renamed. */
static bool private_result(const cpp_node *root, const cpp_node *body, const cpp_name *n)
{
    return n && n->kind == CPP_LOCAL && n->type && !n->type->is_volatile && !n->addressed &&
           sets(root, n) == 1 && refers(root, n) == refers(body, n);
}
static bool same_catch(eh *e, const cpp_node *a, const cpp_node *b, const cpp_node *body)
{
    if ((a->text == NULL) != (b->text == NULL) || (a->text && strcmp(a->text, b->text)) || a->value != b->value ||
        (a->name == NULL) != (b->name == NULL) || a->b->count != body->count) return false;
    for (size_t i = 0; i < body->count; ++i) {
        const cpp_node_kind kind = body->items[i]->kind;
        if (kind != CPP_EXPRESSION && kind != CPP_GOTO && kind != CPP_RETURN && kind != CPP_THROW) return false;
    }
    cpp_node *other = copy(e, &(copier){0}, body);
    if (!other) return false;
    same_parameter(other, b->name, a->name);
    /* The two copies can name both the exception and the result of a
     * later call differently. Rename only private, single-definition
     * locals whose first use is their assignment. Compare every statement,
     * including the callee and its arguments, in the original order. */
    for (size_t i = 0; i < body->count; ++i) {
        const cpp_node *x = NULL, *y = NULL;
        cpp_name *left = set_by(a->b->items[i], &x), *right = set_by(body->items[i], &y);
        if (left == right || !left || !right) continue;
        if (!private_result(e->f->body, a->b, left) || !private_result(e->f->body, body, right) ||
            !cpp_same_type(left->type, right->type) || refers(x, left) || refers(y, right)) return false;
        for (size_t j = 0; j < i; ++j)
            if (refers(a->b->items[j], left) || refers(body->items[j], right)) return false;
        same_parameter(other, right, left);
    }
    return cpp_same_node(a->b, other);
}
/* Flattening gives the call and a throw in its first handler a copy each
 * of the enclosing handler. Restore its scope:
 *   try { f(); } catch (T) { ... try { throw ...; } catch (U) { H } } catch (U) { H }
 *   try { try { f(); } catch (T) { ... throw ...; } } catch (U) { H }
 * When T == U the second arm of f is unreachable. The LSDA can repeat
 * the first selector there (GCC), or omit the second arm (Clang). */
static bool nest_has_throwing_call(const cpp_node *x)
{
    if (!x) return false;
    if (x->kind == CPP_CALL) {
        const cpp_node *c = x->a;
        if (c && c->kind == CPP_NAME && c->name && !c->name->throws) return false;
        return true;
    }
    if (nest_has_throwing_call(x->a) || nest_has_throwing_call(x->b) ||
        nest_has_throwing_call(x->c) || nest_has_throwing_call(x->d))
        return true;
    for (size_t i = 0; i < x->count; ++i)
        if (nest_has_throwing_call(x->items[i])) return true;
    return false;
}
static bool nest_safe_prefix(const cpp_node *b, size_t count)
{
    for (size_t k = 0; k < count; ++k) {
        const cpp_node *item = b->items[k], *value;
        if (quiet(item)) continue;
        if (item->kind != CPP_EXPRESSION) return false;
        if (cpp_has_call(item)) {
            const cpp_node *alloc = set_by(item, &value) ? called(value) : NULL;
            if (is_callee(alloc, "__eh_allocate") && alloc->count == 1 && !cpp_has_call(alloc->items[0])) continue;
            if (nest_has_throwing_call(item)) return false;
        }
    }
    return true;
}
static const cpp_node *nest_label_return(const cpp_node *b, const char *label)
{
    if (!b || !label) return NULL;
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (s->kind == CPP_LABEL && s->text && !strcmp(s->text, label)) {
            for (size_t j = i + 1; j < b->count; ++j) {
                if (quiet(b->items[j])) continue;
                if (b->items[j]->kind == CPP_RETURN && !nest_has_throwing_call(b->items[j]->a)) return b->items[j];
                return NULL;
            }
            return NULL;
        }
        if (s->kind == CPP_IF) {
            const cpp_node *r = nest_label_return(s->b, label);
            if (r) return r;
            r = nest_label_return(s->c, label);
            if (r) return r;
        }
    }
    return NULL;
}
static bool nest_match_try(eh *e, cpp_node *s, cpp_node *next, const cpp_node *tail, const cpp_node *h_root, bool update)
{
    if (next->kind != CPP_TRY || !next->value || !next->count || next->a->count != 1) return false;
    if (s->count == 1 ? next->count != 1 : s->count != 1 + next->count) return false;
    cpp_node *first = s->items[0], *outer = next->items[0], *call = next->a->items[0];
    const xxdecompiler_eh_site *a = e->flat->sites + s->value - 1, *b = e->flat->sites + next->value - 1;
    const xxdecompiler_eh_clause *direct = e->flat->clauses + a->first_clause, *again = e->flat->clauses + b->first_clause;
    if (!b->in_handler || !b->before || !outer->text || outer->value == KIND_CLEANS || direct->cleans ||
        call->kind != CPP_EXPRESSION || !called(call->a)) return false;
    if (s->count == 1 || (s->count == 2 && direct[0].handler == direct[1].handler)) {
        cpp_node body = *outer->b;
        if (e->flat->eh->itanium) {
            if (!body.count || !is_runtime(body.items[0], "__eh_end_catch") || !body.items[0]->value) return false;
            ++body.items;
            --body.count;
        }
        if (!first->text || (first->name && refers(&body, first->name))) return false;
        if (strcmp(first->text, outer->text)) {
            if (!is_runtime(call, "__eh_rethrow") || outer->value != KIND_PLAIN || direct->kind != XXDECOMPILER_EH_CATCH ||
                again->kind != XXDECOMPILER_EH_CATCH) return false;
            const xxdecompiler_eh_handler *from = e->flat->eh->handlers + direct->handler, *to = e->flat->eh->handlers + again->handler;
            if (!from->type_address || from->type_address != to->type_address || from->scalar != to->scalar) return false;
        }
        if (update) *outer->b = body;
        return true;
    }
    for (size_t k = 0; k < next->count; ++k) {
        cpp_node *outer_k = next->items[k];
        if (!outer_k->text || outer_k->value == KIND_CLEANS || direct[1 + k].kind != XXDECOMPILER_EH_CATCH ||
            direct[1 + k].cleans || again[k].kind != XXDECOMPILER_EH_CATCH) return false;
        cpp_node body = *outer_k->b;
        if (e->flat->eh->itanium) {
            if (!body.count || !is_runtime(body.items[0], "__eh_end_catch") || !body.items[0]->value) return false;
            ++body.items;
            --body.count;
        }
        if (tail && falls(body.items, body.count)) {
            list full = {0};
            if (!add_all(e, &full, body.items, body.count) || !add(e, &full, (cpp_node *)tail)) return false;
            body.items = full.items;
            body.count = full.count;
        } else if (body.count && body.items[body.count - 1]->kind == CPP_GOTO && h_root) {
            const cpp_node *ret = nest_label_return(h_root, body.items[body.count - 1]->text);
            if (ret) {
                list full = {0};
                if (!add_all(e, &full, body.items, body.count - 1) || !add(e, &full, (cpp_node *)ret)) return false;
                body.items = full.items;
                body.count = full.count;
            }
        }
        const xxdecompiler_eh_handler *from = e->flat->eh->handlers + direct[1 + k].handler;
        const xxdecompiler_eh_handler *to = e->flat->eh->handlers + again[k].handler;
        if (from != to) {
            if (!e->flat->eh->itanium) return false;
            if (!to->body) {
                if (!e->l->p->windows || e->l->pointer != 8 || from->body || !is_callee(called(call->a), "__eh_throw") ||
                    !from->type_known || !to->type_known || !from->type_address || from->type_address != to->type_address ||
                    !from->selector || !to->selector || (next->count == 1 && from->selector != to->selector)) return false;
            } else if (from->body ? from->body != to->body : !shared_spill(e, s->value - 1, next->value - 1)) return false;
        }
        if (!same_catch(e, s->items[1 + k], outer_k, &body)) return false;
    }
    if (update)
        for (size_t k = 0; k < next->count; ++k) next->items[k] = s->items[1 + k];
    return true;
}
static bool nest_has_label(const cpp_node *b, const char *label)
{
    if (!b || !label) return false;
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (s->kind == CPP_LABEL && s->text && !strcmp(s->text, label)) return true;
        if (s->kind == CPP_IF && (nest_has_label(s->b, label) || nest_has_label(s->c, label))) return true;
    }
    return false;
}
static bool nest_label_is_try(const cpp_node *b, const char *label)
{
    if (!b || !label) return false;
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (s->kind == CPP_LABEL && s->text && !strcmp(s->text, label)) {
            for (size_t j = i + 1; j < b->count; ++j) {
                if (quiet(b->items[j])) continue;
                return b->items[j]->kind == CPP_TRY;
            }
            return false;
        }
        if (s->kind == CPP_TRY) {
            if (nest_label_is_try(s->a, label)) return true;
            for (size_t k = 0; k < s->count; ++k)
                if (nest_label_is_try(s->items[k]->b, label)) return true;
        } else if (s->kind == CPP_IF) {
            if (nest_label_is_try(s->b, label) || nest_label_is_try(s->c, label)) return true;
        }
    }
    return false;
}
static bool nest_collect_tries(eh *e, cpp_node *s, cpp_node *block, const cpp_node *h_root, const cpp_node *tail,
                               cpp_node **first_match, size_t *match_count)
{
    for (size_t i = 0; i < block->count; ++i) {
        cpp_node *item = block->items[i];
        if (quiet(item) || item->kind == CPP_LABEL) continue;
        if (item->kind == CPP_GOTO) {
            if (!nest_has_label(h_root, item->text) && nest_label_is_try(e->f->body, item->text)) return false;
            continue;
        }
        if (item->kind == CPP_RETURN) {
            if (nest_has_throwing_call(item->a)) return false;
            continue;
        }
        if (item->kind == CPP_EXPRESSION) {
            const cpp_node *value;
            if (cpp_has_call(item)) {
                const cpp_node *alloc = set_by(item, &value) ? called(value) : NULL;
                if (!(is_callee(alloc, "__eh_allocate") && alloc->count == 1 && !cpp_has_call(alloc->items[0])) &&
                    nest_has_throwing_call(item))
                    return false;
            }
            continue;
        }
        if (item->kind == CPP_IF) {
            if (nest_has_throwing_call(item->a)) return false;
            if (!nest_collect_tries(e, s, item->b, h_root, tail, first_match, match_count)) return false;
            if (item->c && !nest_collect_tries(e, s, item->c, h_root, tail, first_match, match_count)) return false;
            continue;
        }
        if (item->kind == CPP_TRY) {
            if (!nest_match_try(e, s, item, tail, h_root, false)) return false;
            if (!*first_match) *first_match = item;
            ++*match_count;
            continue;
        }
        return false;
    }
    return true;
}
static void nest_apply_tries(eh *e, cpp_node *s, cpp_node *block, const cpp_node *h_root, const cpp_node *tail,
                             cpp_node *outer)
{
    for (size_t i = 0; i < block->count; ++i) {
        cpp_node *item = block->items[i];
        if (item->kind == CPP_IF) {
            nest_apply_tries(e, s, item->b, h_root, tail, outer);
            if (item->c) nest_apply_tries(e, s, item->c, h_root, tail, outer);
        } else if (item->kind == CPP_TRY) {
            if (item == outer) (void)nest_match_try(e, s, item, tail, h_root, true);
            block->items[i] = item->a->items[0];
        }
    }
}
static void nest_handlers(eh *e, cpp_node *block)
{
    for (size_t i = 0; i < block->count; ++i) {
        cpp_node *s = block->items[i], *in[INNER];
        for (size_t n = inner(s, in, INNER); n--;)
            nest_handlers(e, in[n]);
        if (s->kind != CPP_TRY || !s->value || !s->count || s->items[0]->value != KIND_PLAIN) continue;
        cpp_node *first = s->items[0], *h = first->b;
        if (!h->count) continue;
        size_t at = h->count - 1;
        const cpp_node *tail = h->items[at]->kind == CPP_RETURN ? h->items[at] : NULL;
        if (tail) {
            if (!at || !only_locals(tail->a) || cpp_has_effect(tail->a)) continue;
            --at;
        }
        if (nest_safe_prefix(h, at)) {
            cpp_node *last = h->items[at];
            if (!tail && last->kind == CPP_TRY) {
                if (!nest_match_try(e, s, last, NULL, h, true)) continue;
                h->items[at] = last->a->items[0];
                s->count = 1;
                last->a->items[0] = s;
                block->items[i] = last;
                continue;
            }
            if (!tail && e->flat->eh->itanium && last->kind == CPP_IF && last->c && !cpp_has_call(last->a)) {
                cpp_node *arm = last->b, *other = last->c;
                if (arm->count != 1 || arm->items[0]->kind != CPP_TRY) arm = last->c, other = last->b;
                if (arm->count == 1 && arm->items[0]->kind == CPP_TRY) {
                    bool other_safe = true;
                    for (size_t j = 0; j < other->count; ++j)
                        if (cpp_has_call(other->items[j]) && !is_runtime(other->items[j], "__eh_end_catch")) other_safe = false;
                    cpp_node *next = arm->items[0];
                    cpp_node *call = next->a->count == 1 ? next->a->items[0] : NULL;
                    const xxdecompiler_eh_site *a_site = e->flat->sites + s->value - 1;
                    const xxdecompiler_eh_clause *d0 = e->flat->clauses + a_site->first_clause;
                    if (other_safe && next->count == 1 && call && is_runtime(call, "__eh_rethrow") &&
                        (s->count != 2 || d0[0].handler == d0[1].handler) && nest_match_try(e, s, next, NULL, h, true)) {
                        arm->items[0] = call;
                        s->count = 1;
                        next->a->items[0] = s;
                        block->items[i] = next;
                        continue;
                    }
                }
            }
            if (s->count > 1 && last->kind == CPP_IF && last->c && last->b->count && last->c->count &&
                !cpp_has_call(last->a) && nest_safe_prefix(last->b, last->b->count - 1) &&
                nest_safe_prefix(last->c, last->c->count - 1)) {
                cpp_node *nb = last->b->items[last->b->count - 1], *nc = last->c->items[last->c->count - 1];
                if (nest_match_try(e, s, nb, tail, h, false) && nest_match_try(e, s, nc, tail, h, false)) {
                    (void)nest_match_try(e, s, nb, tail, h, true);
                    last->b->items[last->b->count - 1] = nb->a->items[0];
                    last->c->items[last->c->count - 1] = nc->a->items[0];
                    if (tail) --h->count;
                    s->count = 1;
                    nb->a->items[0] = s;
                    block->items[i] = nb;
                    continue;
                }
            }
        }
        if (s->count > 1) {
            cpp_node *outer = NULL;
            size_t match_count = 0;
            if (nest_collect_tries(e, s, h, h, tail, &outer, &match_count) && match_count > 0 && outer) {
                nest_apply_tries(e, s, h, h, tail, outer);
                s->count = 1;
                outer->a->items[0] = s;
                block->items[i] = outer;
            }
        }
    }
}
/* A switch can have a copy of the same try around each of its calls. The
 * selector and everything between those calls would also enter the try.
 * Admit only scalar computations on local values, with no memory access,
 * lifetime change or potentially throwing operation. */
static bool switch_value(const cpp_node *x)
{
    int64_t n;
    switch (x->kind) {
        case CPP_NUMBER: return x->type && x->type->kind == CPP_INTEGER;
        case CPP_NAME:
            return x->name->kind != CPP_CALLEE && !x->name->addressed && x->type && !x->type->is_volatile &&
                   (x->type->kind == CPP_INTEGER || x->type->kind == CPP_BOOL);
        case CPP_CAST:
            return (x->type->kind == CPP_INTEGER || x->type->kind == CPP_BOOL) && switch_value(x->a);
        case CPP_UNARY:
            return !x->op[1] && strchr("+-!~", x->op[0]) && switch_value(x->a);
        case CPP_BINARY:
            if ((x->op[0] == '/' || x->op[0] == '%') && (!cpp_number_of(x->b, &n) || !n || n == -1)) return false;
            return switch_value(x->a) && switch_value(x->b);
        case CPP_TERNARY: return switch_value(x->a) && switch_value(x->b) && switch_value(x->c);
        default: return false;
    }
}
static bool switch_step(const cpp_node *s)
{
    const cpp_node *v;
    if (s->kind == CPP_RETURN) return !s->a || switch_value(s->a);
    if (s->kind == CPP_EXPRESSION) return set_by(s, &v) && switch_value(s->a->a) && switch_value(v);
    return s->kind == CPP_COMMENT || s->kind == CPP_EMPTY || s->kind == CPP_BREAK || s->kind == CPP_GOTO;
}
/* A break in an inner catch leaves the switch. Outside it, the same
 * continuation is implicit. The printer can also have copied the shared
 * return into only some of the handlers. */
static bool switch_exit(const cpp_node *s, const cpp_node *after)
{
    if (!s || s->kind == CPP_BREAK) return true;
    if (s->kind == CPP_GOTO && after && after->kind == CPP_LABEL) return !strcmp(s->text, after->text);
    return s->kind == CPP_RETURN && switch_step(s) && cpp_same_node(s, after);
}
static bool switch_catch_body(cpp_node *body, const cpp_node *next, const cpp_node *after)
{
    cpp_node *end = body->count ? body->items[body->count - 1] : NULL;
    if (!end || goes_on(end)) {
        if (!switch_exit(next, after)) return false;
    } else if (switch_exit(end, after)) --body->count;
    for (size_t i = 0; i < body->count; ++i) {
        const cpp_node *s = body->items[i];
        if (s->kind != CPP_EXPRESSION && s->kind != CPP_RETURN && s->kind != CPP_GOTO) return false;
        if (cpp_has_call(s)) return false;
    }
    return true;
}
static bool same_switch_try(eh *e, const cpp_node *first, const cpp_node *next, const cpp_node *s,
                            const cpp_node *following, const cpp_node *after)
{
    if (!s->value || s->value > e->flat->site_count || !s->count || s->count != first->count) return false;
    const xxdecompiler_eh_site *a = e->flat->sites + first->value - 1, *b = e->flat->sites + s->value - 1;
    if (b->before || b->in_handler || a->clause_count != b->clause_count || b->clause_count < s->count ||
        !s->a->count || s->a->items[0]->kind != CPP_EXPRESSION || !call_of(e, s->a->items[0], b)) return false;
    for (size_t i = 1; i < s->a->count; ++i)
        if (!switch_step(s->a->items[i])) return false;
    for (size_t i = 0; i < b->clause_count; ++i) {
        const xxdecompiler_eh_clause *left = e->flat->clauses + a->first_clause + i;
        const xxdecompiler_eh_clause *right = e->flat->clauses + b->first_clause + i;
        if (left->handler != right->handler || left->kind != right->kind || right->cleans || right->copy) return false;
        if (i >= s->count) {
            /* The trailing unmatched exception propagates to the caller. */
            if (i + 1 != b->clause_count || right->kind != XXDECOMPILER_EH_CLEANUP || right->handler != XXDECOMPILER_EH_NONE) return false;
            continue;
        }
        const cpp_node *c = s->items[i];
        if (right->kind != XXDECOMPILER_EH_CATCH || c->value == KIND_CLEANS || (c->text && c->value != KIND_PLAIN)) return false;
        cpp_node body = *c->b;
        if (!switch_catch_body(&body, following, after)) return false;
        if (s != first) {
            cpp_node h = *first->items[i], reference = *h.b;
            h.b = &reference;
            if (!switch_catch_body(&reference, next, after) || !same_catch(e, &h, c, &body)) return false;
        }
    }
    return true;
}
/* A shared return block can leave a jump table as nested equality
 * tests. Recover dense zero-based arms before comparing their catches.
 * The empty final else falls through to the original continuation. */
static bool protected_dispatch(eh *e, cpp_node *head)
{
    cpp_node *selector = NULL, *arm = head;
    size_t count = 0;
    for (;;) {
        cpp_node *test = arm->a, *body = arm->b;
        int64_t key;
        if (test->kind != CPP_BINARY || strcmp(test->op, "==") || test->a->kind != CPP_NAME ||
            !switch_value(test->a) || test->a->type->kind != CPP_INTEGER || test->a->type->size < 4 ||
            (selector && selector->name != test->a->name) || test->b->kind != CPP_NUMBER ||
            !cpp_number_of(test->b, &key) || key != (int64_t)count || !body->count) return true;
        selector = test->a;
        cpp_node *end = body->items[body->count - 1];
        if (end->kind != CPP_RETURN && end->kind != CPP_GOTO) return true;
        bool guarded = false;
        for (size_t j = 0; j < body->count; ++j) {
            cpp_node *s = body->items[j];
            if (s->kind == CPP_TRY) guarded = true;
            else if (!switch_step(s) || s->kind == CPP_BREAK) return true;
        }
        if (!guarded || has_break(body)) return true;
        ++count;
        if (!arm->c || !arm->c->count) break;
        if (arm->c->count != 1 || arm->c->items[0]->kind != CPP_IF) return true;
        arm = arm->c->items[0];
    }
    if (count < 3) return true;
    list cases = {0};
    arm = head;
    for (size_t i = 0; i < count; ++i) {
        cpp_node *label = cpp_node_new(e->f, CPP_CASE, NULL);
        if (!label) return false;
        label->a = arm->a->b;
        if (!add(e, &cases, label) || !add_all(e, &cases, arm->b->items, arm->b->count)) return false;
        if (i + 1 < count) arm = arm->c->items[0];
    }
    cpp_node *dispatch = block_of(e, &cases);
    if (!dispatch) return false;
    head->kind = CPP_SWITCH;
    head->a = selector;
    head->b = dispatch;
    head->c = NULL;
    return true;
}

static bool switch_handlers(eh *e, cpp_node *block)
{
    for (size_t at = 0; at < block->count; ++at) {
        cpp_node *sw = block->items[at], *in[INNER];
        if (sw->kind == CPP_IF && !protected_dispatch(e, sw)) return false;
        for (size_t n = inner(sw, in, INNER); n--;)
            if (!switch_handlers(e, in[n])) return false;
        if (sw->kind != CPP_SWITCH || !switch_value(sw->a)) continue;
        const cpp_node *after = at + 1 < block->count ? block->items[at + 1] : NULL, *next = NULL;
        cpp_node *first = NULL, *b = sw->b;
        size_t arms = 0;
        bool label = false, ok = true;
        for (size_t i = 0; ok && i < b->count; ++i) {
            cpp_node *s = b->items[i];
            int64_t value;
            if (s->kind == CPP_DEFAULT || (s->kind == CPP_CASE && cpp_number_of(s->a, &value))) label = true;
            else if (s->kind == CPP_TRY) {
                const cpp_node *following = i + 1 < b->count ? b->items[i + 1] : NULL;
                if (!first) first = s, next = following;
                ok = label && same_switch_try(e, first, next, s, following, after);
                label = false;
                ++arms;
            } else ok = switch_step(s);
        }
        if (!ok || arms < 2) continue;
        list body = {0}, one = {0};
        for (size_t i = 0; i < b->count; ++i) {
            cpp_node *s = b->items[i];
            if (s->kind == CPP_TRY) {
                if (!add_all(e, &body, s->a->items, s->a->count)) return false;
            } else if (!add(e, &body, s)) return false;
        }
        if (!add(e, &one, sw) || !(first->a = block_of(e, &one))) return false;
        for (size_t i = 0; i < first->count; ++i)
            if (!switch_catch_body(first->items[i]->b, next, after)) return false;
        b->items = body.items;
        b->count = body.count;
        block->items[at] = first;
    }
    return !e->l->failed;
}

static bool combine_calls(eh *e, cpp_node *root)
{
    list out = {0};
    for (size_t i = 0; i < root->count;) {
        cpp_node *first = root->items[i];
        size_t n = 0;
        /* Limit the nesting of the dispatch in each catch. */
        while (i + n < root->count && n < 32 && common_catches(first, root->items[i + n])) ++n;
        if (n < 2) {
            if (!add(e, &out, first)) return false;
            ++i;
            continue;
        }
        const cpp_type *type = cpp_scalar(e->f, "uint32_t");
        cpp_name *index = variable(e, "call_index", type);
        cpp_node *decl = node(e, CPP_DECLARE);
        if (!type || !index || !decl) return false;
        decl->name = index;
        decl->type = type;
        list body = {0};
        for (size_t k = 0; k < n; ++k) {
            cpp_node *s = node(e, CPP_EXPRESSION), *set = cpp_node_new(e->f, CPP_ASSIGN, type);
            if (!s || !set || !(set->a = cpp_name_node(e->f, index)) || !(set->b = cpp_number(e->f, k))) return false;
            strcpy(set->op, "=");
            s->a = set;
            if (!add(e, &body, s) || !add(e, &body, root->items[i + k]->a->items[0])) return false;
        }
        if (!(first->a = block_of(e, &body))) return false;
        for (size_t j = 0; j < first->count; ++j) {
            cpp_node *c = first->items[j], *next = NULL;
            cpp_node *exit = c->b->items[c->b->count - 1];
            for (size_t k = n; k--;) {
                cpp_node *other = root->items[i + k]->items[j];
                cpp_node *arm = other->b;
                --arm->count; /* Common jump. */
                same_parameter(arm, other->name, c->name);
                if (!next) next = arm;
                else {
                    cpp_node *branch = node(e, CPP_IF), *test = cpp_node_new(e->f, CPP_BINARY, type);
                    if (!branch || !test || !(test->a = cpp_name_node(e->f, index)) || !(test->b = cpp_number(e->f, k))) return false;
                    strcpy(test->op, "==");
                    branch->a = test;
                    branch->b = arm;
                    branch->c = next;
                    list part = {0};
                    if (!add(e, &part, branch) || (!k && !add(e, &part, exit)) || !(next = block_of(e, &part))) return false;
                }
            }
            c->b = next;
        }
        if (!add(e, &out, decl) || !add(e, &out, first)) return false;
        i += n;
    }
    root->items = out.items;
    root->count = out.count;
    return true;
}
/* goto end; ... end: return x; */
static bool write_ends(eh *e, cpp_node *b, const char *label, cpp_node *const *what, size_t count)
{
    list out = {0};
    bool changed = false;
    const copier plain = {0};
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        for (size_t n = inner(s, in, INNER); n--;)
            if (write_ends(e, in[n], label, what, count)) changed = true;
        if (s->kind == CPP_GOTO && !strcmp(s->text, label)) {
            for (size_t k = 0; k < count; ++k)
                if (!add(e, &out, copy(e, &plain, what[k]))) return false;
            changed = true;
        } else if (!add(e, &out, s)) return false;
    }
    b->items = out.items;
    b->count = out.count;
    return changed;
}
static bool inline_ends(eh *e, cpp_node *root)
{
    bool changed = false;
    for (size_t i = 0; i < root->count; ++i) {
        size_t end = i + 1;
        if (root->items[i]->kind != CPP_LABEL) continue;
        while (end < root->count && root->items[end]->kind == CPP_EXPRESSION) ++end;
        if (end == root->count || root->items[end]->kind != CPP_RETURN || end - i > 2) continue;
        const size_t uses = uses_of(root->items, root->count, root->items[i]->text);
        if (end - i == 2 && uses > 2) continue;
        if (uses && write_ends(e, root, root->items[i]->text, root->items + i + 1, end - i)) changed = true;
        if (changed) break; /* The items are new ones. */
    }
    return changed;
}
/* Where a caught object was copied to in the frame nothing else may be. If the
 * program does not say how large it is, all behind its start was taken for it. */
static bool uses_copy(const eh *e, const cpp_node *x)
{
    for (size_t i = 0; i < e->copy_count; ++i)
        if (uses_place(x, e->copies[i].at, e->copies[i].offset, e->copies[i].end)) return true;
    return false;
}
/* A jump to a jump goes on to where that leads. */
static bool thread_jumps(eh *e, cpp_node *b, cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        size_t j = i + 1;
        for (size_t n = inner(b->items[i], in, INNER), k = 0; k < n; ++k)
            if (thread_jumps(e, in[k], root)) return true;
        while (j < b->count && quiet(b->items[j])) ++j;
        if (b->items[i]->kind != CPP_LABEL || j >= b->count || b->items[j]->kind != CPP_GOTO || !strcmp(b->items[j]->text, b->items[i]->text)) continue;
        if (uses_of(root->items, root->count, b->items[i]->text) && write_ends(e, root, b->items[i]->text, b->items + j, 1)) return true;
    }
    return false;
}
/* No jump leads into a try block or a handler. */
static bool jumps_enter(cpp_node *b, cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        for (size_t n = inner(b->items[i], in, INNER); n--;) {
            if (b->items[i]->kind == CPP_TRY && labels_wanted(in[n], root, in[n])) return true;
            if (jumps_enter(in[n], root)) return true;
        }
    }
    return false;
}
/* Every jump has one place to go to. */
static size_t labels_named(cpp_node *b, const char *name)
{
    size_t found = 0;
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        if (b->items[i]->kind == CPP_LABEL && !strcmp(b->items[i]->text, name)) ++found;
        for (size_t n = inner(b->items[i], in, INNER); n--;) found += labels_named(in[n], name);
    }
    return found;
}
static bool jumps_arrive(cpp_node *b, cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        if (b->items[i]->kind == CPP_GOTO && labels_named(root, b->items[i]->text) != 1) return false;
        for (size_t n = inner(b->items[i], in, INNER); n--;)
            if (!jumps_arrive(in[n], root)) return false;
    }
    return true;
}

/* The runtime's functions that are left, under their own names. */
static cpp_node *verbatim(eh *e, const char *text)
{
    cpp_node *v = node(e, CPP_VERBATIM);
    if (v) v->text = text;
    return v;
}
static bool as_type(eh *e, cpp_node **x, const char *cast)
{
    int64_t v;
    const bool none = (cpp_number_of(bare(*x), &v) && !v) || (bare(*x)->kind == CPP_VERBATIM && !strcmp(bare(*x)->text, "nullptr"));
    if (none) return (*x = verbatim(e, "nullptr")) != NULL;
    cpp_node *c = cpp_node_new(e->f, CPP_CALL, (*x)->type);
    if (!c || (c->a = verbatim(e, cast)) == NULL || (c->items = cpp_new(e->l->arena, sizeof(*c->items))) == NULL) return false;
    c->items[0] = *x;
    c->count = 1;
    *x = c;
    return true;
}
/* The one value a variable has. */
static const cpp_node *value_of(const cpp_node *b, const cpp_name *n)
{
    cpp_node *in[INNER];
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *value = NULL;
        if (set_by(b->items[i], &value) == n) return value;
        for (size_t k = inner(b->items[i], in, INNER); k--;)
            if ((value = value_of(in[k], n)) != NULL) return value;
    }
    return NULL;
}
/* Throwing a pointer to a class requires a complete pointee. Reuse
 * the declaration logic for catch parameters, without attributing the
 * pointer's size to the class itself. */
static bool declare_thrown_pointer(eh *e, const xxdecompiler_cpp_thrown *t)
{
    if (t->scalar != 'p' || !t->key) return true;
    const xxdecompiler_eh_handler type = {.type = t->type, .scalar = 'p', .key = t->key};
    return declare_type(e, &type);
}
static cpp_node *thrown_value(eh *e, const xxdecompiler_cpp_thrown *t, cpp_node *value)
{
    cpp_type *type = cpp_new(e->l->arena, sizeof(*type));
    if (!type) return NULL;
    type->kind = CPP_NAMED;
    type->size = t->size;
    type->name = t->type;
    cpp_node *x = cpp_node_new(e->f, CPP_CAST, type);
    if (x) x->a = value;
    return x;
}
static cpp_class_use *aggregate_use(eh *e, const xxdecompiler_cpp_thrown *t)
{
    if (e->l->plain || !e->flat || !t->type || !t->size) return NULL;
    cpp_class_use *use = cpp_use_named(e->l, t->type);
    if (!use || !use->exact || (use->index != CPP_NONE && !use->complete) || use->library || use->methods || use->slot_count ||
        (use->size && use->size != t->size) || (use->key && !strcmp(use->key, "union"))) return NULL;
    if (use->index != CPP_NONE && (e->l->p->classes[use->index].base_count || e->l->p->classes[use->index].table_count)) return NULL;
    return use;
}
/* Whole exception object stored across one or more contiguous scalar fields,
 * with no copy or destruction to spell. Its name must be known from a catch. */
static cpp_node *aggregate_fields(eh *e, const xxdecompiler_cpp_thrown *t, const int64_t *offsets, const cpp_type *const *types,
                                  cpp_node *const *values, size_t count)
{
    cpp_class_use *use = aggregate_use(e, t), *owner;
    if (!use || !count || count > 16) return NULL;
    size_t order[16];
    for (size_t i = 0; i < count; ++i) order[i] = i;
    for (size_t i = 0; i < count; ++i)
        for (size_t j = i + 1; j < count; ++j)
            if (offsets[order[j]] < offsets[order[i]]) {
                size_t tmp = order[i];
                order[i] = order[j];
                order[j] = tmp;
            }
    uint64_t cursor = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t k = order[i];
        if (!types[k] || types[k]->kind != CPP_INTEGER || types[k]->is_volatile || !values[k] ||
            offsets[k] != (int64_t)cursor || types[k]->size > t->size - cursor) return NULL;
        cursor += types[k]->size;
    }
    if (cursor != t->size) return NULL;
    cpp_node *init = node(e, CPP_LIST);
    if (!init || !(init->items = cpp_new(e->l->arena, count * sizeof(*init->items)))) return NULL;
    for (size_t i = 0; i < count; ++i) {
        const size_t k = order[i];
        const cpp_field *field = cpp_field_at(e->l, use, offsets[k], types[k], &owner);
        if (!field || owner != use || field->offset != offsets[k] || field->type->size != types[k]->size ||
            field->type->kind != CPP_INTEGER) return NULL;
        if (!(init->items[i] = cpp_cast_to(e->f, field->type, values[k]))) return NULL;
    }
    if (use->index == CPP_NONE && !use->note) use->note = "field inferred from the store of the thrown object";
    if (!use->size) use->size = t->size, use->why = "as the program throws one";
    use->complete = true;
    init->count = count;
    init->of = use;
    return init;
}
/* p = __cxa_allocate_exception(4); *(int *)p = v; __cxa_throw(p, &typeid(int), 0); is throw (int)v; */
static bool throws_value(eh *e, cpp_node *b, size_t at, cpp_node *root)
{
    const cpp_node *const x = called(b->items[at]->a), *info = bare(x->items[1]), *p = bare(x->items[0]);
    int64_t address, none, size = 0;
    xxdecompiler_cpp_thrown t = {0};
    const cpp_name *through = NULL;
    size_t made = at, stored_indices[16], store_count = 0;
    int64_t store_offsets[16];
    const cpp_type *store_types[16];
    cpp_node *store_values[16];
    if (x->count != 3 || !cpp_number_of(bare(x->items[2]), &none) || none) return true;
    if (info->kind == CPP_NAME && info->name->type && sets(root, info->name) == 1) {
        through = info->name;
        if ((info = value_of(root, through)) == NULL) return true;
        info = bare(info);
    }
    const bool slot = info->kind == CPP_UNARY && !strcmp(info->op, "*");
    if (slot) info = bare(info->a);
    if (!cpp_number_of(info, &address) || !e->l->p->thrown || !e->l->p->thrown(e->l->p->context, 0, (uint64_t)address, slot, &t)) return true;
    if (t.scalar == 'e' || t.scalar == 'b' || (!t.size && t.scalar != 'c')) return true;
    if (p->kind != CPP_NAME || sets(root, p->name) != 1) return true;
    const size_t refs = (size_t)refers(root, p->name);
    if (refs < 3) return true;
    for (size_t i = at; i--;) {
        cpp_node *const s = b->items[i];
        const cpp_node *value = NULL;
        if (set_by(s, &value) == p->name) {
            const cpp_node *const c = called(value);
            if (!c || !is_callee(c, "__eh_allocate") || c->count != 1 || !cpp_number_of(bare(c->items[0]), &size) ||
                size <= 0 || (t.size && size != (int64_t)t.size)) return true;
            made = i;
            break;
        }
        if (quiet(s)) continue;
        if (s->kind != CPP_EXPRESSION || cpp_has_call(s)) return true;
        if (!refers(s, p->name)) {
            if (!store_count && !pure_set(s) && !(through && set_by(s, &value) == through)) return true; /* It may change the value. */
            if (store_count && !pure_set(s) && !(through && set_by(s, &value) == through)) return true;
            continue;
        }
        const cpp_node *to = s->a->kind == CPP_ASSIGN && !s->a->op[1] ? s->a->a : NULL;
        if (!to || to->kind != CPP_UNARY || strcmp(to->op, "*") || !to->type || refers(s->a->b, p->name)) return true;
        if (t.scalar != 'c' && (store_count || to->type->size != t.size || (to->type->kind == CPP_REAL) != (t.scalar == 'f'))) return true;
        if (t.scalar == 'c' && (store_count >= 16 || (t.size && to->type->size > t.size))) return true;
        int64_t off = 0;
        to = bare(to->a);
        if (to->kind == CPP_BINARY && !strcmp(to->op, "+") && cpp_number_of(to->b, &off)) to = bare(to->a);
        if (to->kind != CPP_NAME || to->name != p->name || off < 0 || (t.size && (uint64_t)off + s->a->a->type->size > t.size)) return true;
        stored_indices[store_count] = i;
        store_offsets[store_count] = off;
        store_types[store_count] = s->a->a->type;
        store_values[store_count] = s->a->b;
        ++store_count;
    }
    if (made == at || !store_count || refs != 2 + store_count) return true;
    if (t.scalar == 'c' && !t.size) {
        if (size > UINT32_MAX) return true;
        t.size = (uint32_t)size;
        for (size_t k = 0; k < store_count; ++k)
            if ((uint64_t)store_offsets[k] + store_types[k]->size > t.size) return true;
    }
    for (size_t k = 0; k < store_count; ++k) {
        for (size_t i = stored_indices[k] + 1; i < at; ++i) {
            const cpp_node *ignored = NULL;
            const cpp_name *const n = set_by(b->items[i], &ignored);
            if (n && refers(store_values[k], n)) return true;
        }
    }
    if (!declare_thrown_pointer(e, &t)) return false;
    cpp_node *const s = node(e, CPP_THROW), *const gone = node(e, b->items[made]->kind == CPP_DECLARE ? CPP_DECLARE : CPP_EMPTY);
    if (!s || !gone) return false;
    if (t.scalar == 'c') {
        if (!(s->a = aggregate_fields(e, &t, store_offsets, store_types, store_values, store_count))) return true;
    } else if (!(s->a = thrown_value(e, &t, cpp_cast_to(e->f, store_types[0], store_values[0])))) return false;
    gone->name = b->items[made]->name;
    gone->type = b->items[made]->type;
    b->items[made] = gone;
    for (size_t k = 0; k < store_count; ++k) {
        cpp_node *empty = node(e, CPP_EMPTY);
        if (!empty) return false;
        b->items[stored_indices[k]] = empty;
    }
    b->items[at] = s;
    if (through && refers(root, through) == 1)
        for (size_t i = 0; i < at; ++i) {
            const cpp_node *ignored = NULL;
            if (b->items[i]->kind == CPP_EXPRESSION && set_by(b->items[i], &ignored) == through && (b->items[i] = node(e, CPP_EMPTY)) == NULL) return false;
        }
    return true;
}
static const cpp_node *word_casts(const cpp_node *x)
{
    while (x->kind == CPP_CAST && x->type && x->type->size == 4 &&
           (x->type->kind == CPP_POINTER || x->type->kind == CPP_INTEGER)) x = x->a;
    return x;
}
/* A push on x86 is often written as an assignment to a word on
 * the stack. Only follow a local through the straight-line preparation
 * of this call. In particular do not look past a store through a pointer. */
static const cpp_node *throw_argument(const eh *e, const cpp_node *b, size_t at, const cpp_node *arg)
{
    if (!e->l->p->x86_32) return bare(arg);
    arg = word_casts(arg);
    if (arg->kind != CPP_NAME || arg->name->kind != CPP_LOCAL ||
        !arg->type || arg->type->kind != CPP_INTEGER || arg->type->size != 4 || arg->type->is_volatile) return arg;
    while (at) {
        const cpp_node *const s = b->items[--at], *value;
        if (quiet(s)) continue;
        const cpp_name *const to = set_by(s, &value);
        if (!to) {
            if (s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && !strcmp(s->a->op, "=") &&
                s->a->a->kind == CPP_INDEX && !cpp_has_effect(s->a->b)) continue;
            break;
        }
        if (cpp_has_effect(value)) break;
        if (to == arg->name) return word_casts(value);
    }
    return arg;
}
static cpp_node *throw_copy(eh *e, const xxdecompiler_cpp_thrown *t, cpp_node *arg, const cpp_node *address)
{
    if (e->l->p->x86_32 && address->kind == CPP_UNARY && !strcmp(address->op, "&") &&
        address->a->kind == CPP_NAME && address->a->type && address->a->type->kind == CPP_INTEGER &&
        address->a->type->size == t->size && (t->scalar == 'i' || t->scalar == 'u' || t->scalar == 'p')) {
        /* Use the type from ThrowInfo even if the storage is unsigned. */
        return thrown_value(e, t, address->a);
    }
    /* The runtime copies what stands there. */
    cpp_node *const star = cpp_node_new(e->f, CPP_UNARY, NULL), *const cast = thrown_value(e, &(xxdecompiler_cpp_thrown){cpp_text(e->l->arena, "%s *", t->type), 'p', e->l->pointer, NULL}, arg);
    if (!star || !cast) return NULL;
    star->type = cpp_new(e->l->arena, sizeof(cpp_type));
    if (!star->type) return NULL;
    *(cpp_type *)star->type = (cpp_type){.kind = CPP_NAMED, .size = t->size, .name = t->type};
    strcpy(star->op, "*");
    star->a = cast;
    return star;
}
/* Visual C++ passes the address of the stack copy to _CxxThrowException.
 * The last store must cover exactly that place. Read it back once, keeping
 * the assignment itself in case the frame is still used by a handler. */
static cpp_node *stack_aggregate(eh *e, const xxdecompiler_cpp_thrown *t, const cpp_node *address, const cpp_node *b, size_t at_stmt, const cpp_node *call)
{
    int64_t at;
    const cpp_node *base = cpp_split(e->l, address, &at), *room;
    const cpp_node *array_var = base->kind == CPP_UNARY && !strcmp(base->op, "&") ? base->a : base;
    const bool scalar_local = base->kind == CPP_UNARY && !strcmp(base->op, "&") && !at && base->a->kind == CPP_NAME &&
                              base->a->name->kind == CPP_LOCAL && (!base->a->type || base->a->type->kind != CPP_ARRAY);
    const bool array_local = !scalar_local && array_var->kind == CPP_NAME && array_var->name->kind == CPP_LOCAL &&
                             array_var->type && array_var->type->kind == CPP_ARRAY &&
                             at >= 0 && (uint64_t)at + t->size <= array_var->type->size;
    if (!scalar_local && !array_local) return NULL;
    int64_t offsets[16];
    const cpp_type *types[16];
    cpp_node *values[16];
    size_t count = 0;
    uint64_t covered = 0;
    for (size_t i = at_stmt; i-- && covered < t->size && count < 16;) {
        const cpp_node *s = b->items[i];
        if (quiet(s)) continue;
        if (s->kind != CPP_EXPRESSION || cpp_has_call(s) || s->a->kind != CPP_ASSIGN || strcmp(s->a->op, "=")) break;
        const cpp_node *place = s->a->a;
        int64_t offset = 0;
        if (scalar_local && place->kind == CPP_NAME && place->name == base->a->name) offset = 0;
        else if (array_local && cpp_access(e->l, place, &room, &offset) && room->kind == CPP_NAME && room->name == array_var->name) offset -= at;
        else if (e->l->p->x86_32 && place->kind == CPP_NAME && place->name->kind == CPP_LOCAL &&
                 place->type && !place->type->is_volatile && !cpp_has_effect(s->a->b)) {
            bool arg_spill = false;
            for (size_t k = 0; k < 2 && k < call->count; ++k) {
                const cpp_node *arg = word_casts(call->items[k]);
                if (arg->kind == CPP_NAME && arg->name == place->name) arg_spill = true;
            }
            if (arg_spill) continue;
            break;
        } else break;
        if (offset < 0 || !place->type || (uint64_t)offset + place->type->size > t->size) break;
        offsets[count] = offset;
        types[count] = place->type;
        values[count] = copy(e, &(copier){0}, place);
        covered += place->type->size;
        ++count;
    }
    return covered == t->size ? aggregate_fields(e, t, offsets, types, values, count) : NULL;
}
/* Apart from this store and load, every use of the frame array must be
 * an element outside the spilled pointer. In particular no address escapes. */
static bool private_spill(const cpp_node *x, const cpp_node *store, const cpp_node *load, const cpp_name *room, int64_t at)
{
    if (!x || x == store || x == load) return true;
    if (x->kind == CPP_NAME) return x->name != room;
    if (x->kind == CPP_UNARY && !strcmp(x->op, "&") && refers(x, room)) return false;
    if (x->kind == CPP_INDEX && x->a->kind == CPP_NAME && x->a->name == room) {
        int64_t n;
        if (!cpp_number_of(x->b, &n) || n < 0 || (uint64_t)n >= room->type->count) return false;
        return !uses_place(x, room, at, at + store->type->size);
    }
    if (!private_spill(x->a, store, load, room, at) || !private_spill(x->b, store, load, room, at) ||
        !private_spill(x->c, store, load, room, at) || !private_spill(x->d, store, load, room, at)) return false;
    for (size_t i = 0; i < x->count; ++i)
        if (!private_spill(x->items[i], store, load, room, at)) return false;
    return true;
}
/* A reference to the newly thrown object can be stored in a stack word
 * or a frame array and immediately dereferenced. The array need not have
 * pointer alignment in C++. Use the reference directly for that access. */
static void read_reference(eh *e, const cpp_node *c)
{
    if (!c->name || !c->name->is_reference || c->of || c->b->count < 2) return;
    cpp_node *first = c->b->items[0], *second = c->b->items[1];
    if (first->kind != CPP_EXPRESSION || first->a->kind != CPP_ASSIGN || strcmp(first->a->op, "=")) return;
    cpp_node *store = first->a, *value = second->a;
    const cpp_node *room;
    int64_t at, offset;
    const cpp_node *base = cpp_split(e->l, store->b, &offset);
    if (base->kind != CPP_NAME || base->name != c->name || offset ||
        !store->a->type || store->a->type->size != e->l->pointer || store->a->type->is_volatile) return;
    if (second->kind == CPP_EXPRESSION && value->kind == CPP_ASSIGN && !strcmp(value->op, "=")) value = value->b;
    else if (second->kind != CPP_RETURN) return;
    if (!value || value->kind != CPP_UNARY || strcmp(value->op, "*")) return;
    cpp_node **load = &value->a;
    while ((*load)->kind == CPP_CAST) load = &(*load)->a;
    if (!cpp_same_node(store->a, *load)) return;
    if (e->l->p->x86_32 && store->a->kind == CPP_NAME) {
        /* A standalone x86 stack word must be private to these two uses. */
        const cpp_name *name = store->a->name;
        if (name->kind != CPP_LOCAL || name->addressed || store->a->type->kind != CPP_INTEGER ||
            word_casts(store->b) != base || word_casts(value->a) != *load ||
            refers(e->f->body, name) != 2 || sets(e->f->body, name) != 1) return;
    } else if (!cpp_access(e->l, store->a, &room, &at) ||
               room->kind != CPP_NAME || room->name->kind != CPP_LOCAL || !room->type || room->type->kind != CPP_ARRAY ||
               at < 0 || (uint64_t)at + e->l->pointer > room->type->size ||
               !private_spill(e->f->body, store->a, *load, room->name, at)) return;
    *load = store->b;
    first->kind = CPP_EMPTY;
    first->a = NULL;
}
/* These statements stay at their original positions in the inner catch.
 * A store can be observable, but a call could acquire a new handler. */
static bool rethrow_step(const cpp_node *s)
{
    return quiet(s) || (s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && !cpp_has_call(s->a));
}
/* A call that supplies the condition may have its own copy of this
 * very same outer handler. Only unwrap the call if both the site and
 * the complete continuation agree. */
static bool condition_call(eh *e, const cpp_node *call, const cpp_node *outer, uint32_t handler,
                           const cpp_node *join, cpp_node *end)
{
    if (!call->value || call->value > e->flat->site_count || call->count != 1 || call->a->count != 1) return false;
    const cpp_node *value;
    if (!set_by(call->a->items[0], &value) || !called(value)) return false;
    const xxdecompiler_eh_site *site = e->flat->sites + call->value - 1;
    if (site->before || !site->in_handler || !site->clause_count) return false;
    const xxdecompiler_eh_clause *clause = e->flat->clauses + site->first_clause;
    if (clause->cleans || clause->kind != XXDECOMPILER_EH_CATCH || clause->handler != handler) return false;
    cpp_node *caught = call->items[0], body = *caught->b;
    if (join) {
        if (!body.count || body.items[body.count - 1]->kind != CPP_GOTO ||
            strcmp(body.items[body.count - 1]->text, join->text) ||
            uses_of(e->f->body->items, e->f->body->count, join->text) != 1) return false;
        list full = {0};
        if (!add_all(e, &full, body.items, body.count - 1) || !add(e, &full, end)) return false;
        body.items = full.items;
    }
    return same_catch(e, outer, caught, &body);
}
/* The condition tree can jump to one shared destination. No call or
 * other transfer may acquire a new handler, and no label can be entered. */
static bool rethrow_paths(const cpp_node *block, size_t count, const char *label, size_t *edges)
{
    for (size_t i = 0; i < count; ++i) {
        const cpp_node *s = block->items[i];
        if (s->kind == CPP_IF) {
            if (cpp_has_effect(s->a) || !rethrow_paths(s->b, s->b->count, label, edges) ||
                (s->c && !rethrow_paths(s->c, s->c->count, label, edges))) return false;
        } else if (s->kind == CPP_GOTO && !strcmp(s->text, label)) {
            ++*edges;
        } else if (!rethrow_step(s)) return false;
    }
    return true;
}
/* A second arm can construct a new exception instead of returning.
 * Keep its value and all the statements that prepared it. Only the
 * duplicated outer try may be removed, after checking the throw site. */
static bool alternative_throw(eh *e, const cpp_node *arm, const cpp_node *outer, uint32_t handler)
{
    if (!arm->value || arm->value > e->flat->site_count || arm->count != 1 || arm->a->count != 1) return false;
    const cpp_node *raised = arm->a->items[0], *caught = arm->items[0];
    if (raised->kind != CPP_THROW || !raised->a || cpp_has_call(raised->a)) return false;
    const xxdecompiler_eh_site *site = e->flat->sites + arm->value - 1;
    if (!site->before || !site->in_handler || !site->clause_count) return false;
    const xxdecompiler_eh_clause *clause = e->flat->clauses + site->first_clause;
    /* A synthetic empty cleanup can terminate the list of clauses. */
    if (site->clause_count > 1 &&
        (site->clause_count != 2 || clause[1].kind != XXDECOMPILER_EH_CLEANUP || clause[1].cleans)) return false;
    return !clause->cleans && clause->kind == XXDECOMPILER_EH_CATCH && clause->handler == handler &&
           same_catch(e, outer, caught, caught->b);
}
/* Check the entire ordered suffix on both paths. The last, empty clean-up
 * propagates an unmatched exception. */
static bool same_rethrow_handlers(eh *e, const cpp_node *s, const cpp_node *next,
                                  const xxdecompiler_eh_clause *direct, const xxdecompiler_eh_clause *again)
{
    if (direct[s->count].kind != XXDECOMPILER_EH_CLEANUP || direct[s->count].cleans ||
        again[next->count].kind != XXDECOMPILER_EH_CLEANUP || again[next->count].cleans) return false;
    for (size_t i = 1; i < next->count; ++i) {
        const xxdecompiler_eh_clause *a = direct + i + 1, *b = again + i;
        const cpp_node *caught = next->items[i], *body = caught->b;
        if (a->kind != XXDECOMPILER_EH_CATCH || b->kind != XXDECOMPILER_EH_CATCH || a->cleans || b->cleans ||
            a->handler != b->handler || caught->value != KIND_PLAIN ||
            !body->count || body->items[body->count - 1]->kind != CPP_RETURN ||
            !same_catch(e, s->items[i + 1], caught, body)) return false;
    }
    return true;
}
/* A flat list has the handlers of each MSVC try in table order, from
 * innermost to outermost. Preserve siblings, but put a new try around each
 * complete intermediate group. Reuse the rethrow site for the last group. */
static cpp_node *rethrow_body(eh *e, cpp_node *s, const xxdecompiler_eh_clause *direct, size_t first_count, size_t *outer_at)
{
    const xxdecompiler_eh_function *f = e->flat->eh;
    const xxdecompiler_eh_try *inner = NULL;
    cpp_node *body = s;
    if (s->count >= INNER) return NULL;
    for (size_t i = 0; i < s->count;) {
        const uint32_t group = f->handlers[direct[i].handler].group;
        if (group >= f->try_count) return NULL;
        const xxdecompiler_eh_try *scope = f->tries + group;
        const size_t count = scope->handler_count;
        if (!count || count > s->count - i || (!inner && count != first_count)) return NULL;
        for (size_t j = 0; j < count; ++j) {
            const uint32_t id = direct[i + j].handler;
            if (id != scope->first_handler + j || f->handlers[id].group != group) return NULL;
        }
        if (inner) {
            if (scope->low > inner->low || scope->high < inner->catch_high) return NULL;
            if (i + count == s->count) {
                *outer_at = i;
                return body;
            }
            list wrapped = {0};
            cpp_node *layer = node(e, CPP_TRY);
            if (!layer || !add(e, &wrapped, body) || !(layer->a = block_of(e, &wrapped))) return NULL;
            layer->items = s->items + i;
            layer->count = count;
            body = layer;
        }
        inner = scope;
        i += count;
    }
    return NULL;
}
/* Clang can spill the result on all three paths and return it just
 * past the try. Both copies of the catch must fall through to that
 * exact return, with no intervening code to move across a handler. */
static bool shared_catch_result(const cpp_node *block, size_t index, const cpp_node *body)
{
    if (index + 1 >= block->count || body->count != 1 || !pure_set(body->items[0])) return false;
    const cpp_node *result = body->items[0]->a->a, *ret = block->items[index + 1];
    return result->name->kind == CPP_LOCAL && !result->name->addressed && result->type && !result->type->is_volatile &&
           ret->kind == CPP_RETURN && cpp_same_node(ret->a, result);
}
/* MSVC can put one copy of the outer handler around a conditional
 * rethrow and another beside the inner handler. Only after say_throws
 * can we distinguish a rethrow from a call that might return. */
static void conditional_rethrow(eh *e, cpp_node *block, size_t index)
{
    cpp_node *s = block->items[index];
    if (!e->flat || !s->value || s->value > e->flat->site_count || s->count < 2) return;
    cpp_node *first = s->items[0], *outer = s->items[1], *h = first->b;
    const bool catch_all = !outer->text && !outer->name && outer->value == KIND_OBJECT;
    if (first->value != KIND_PLAIN || !first->text ||
        (!catch_all && (outer->value != KIND_PLAIN || !outer->text)) ||
        (s->count == 2 && !catch_all && strcmp(first->text, outer->text)) || !h->count) return;
    size_t at = h->count - 1;
    cpp_node *end = h->items[at]->kind == CPP_RETURN ? h->items[at] : NULL;
    if (end) {
        if (!at || !only_locals(end->a) || cpp_has_effect(end->a)) return;
        --at;
    }
    cpp_node *join = NULL;
    if (end && at && h->items[at]->kind == CPP_LABEL) join = h->items[at--];
    cpp_node *test = h->items[at];
    cpp_node *call = NULL, *other = NULL, *next, **site;
    cpp_node *alternative = NULL;
    cpp_node *right = NULL;
    bool shared_raise = false;
    size_t label = 0;
    if (e->l->p->x86_32 && join && at && test->kind == CPP_TRY) {
        /* Nonthrowing paths jump over the rethrow to the return shared
         * by both arms. Leave the jump and label together in this catch. */
        size_t edges = 0;
        if (!rethrow_paths(h, at, join->text, &edges) || !edges ||
            uses_of(e->f->body->items, e->f->body->count, join->text) != edges) return;
        site = &h->items[at];
        next = *site;
    } else {
        if (test->kind != CPP_IF || !test->c || cpp_has_effect(test->a)) return;
        if (at && h->items[at - 1]->kind == CPP_TRY) call = h->items[at - 1];
        if (join && !call) return;
        /* No other call may come under the outer catch. */
        for (size_t i = 0; i < at; ++i)
            if (h->items[i] != call && !rethrow_step(h->items[i])) return;
        cpp_node *arm = test->b;
        other = test->c;
        if (!end && arm->count == 1 && arm->items[0]->kind == CPP_GOTO) {
            /* MSVC shares either the rethrow or the normal return. Prove
             * every edge of the short-circuit chain before moving a site. */
            const char *target = arm->items[0]->text;
            size_t edges = 1;
            /* A call on the right of || executes only when the first
             * comparison failed. Keep its assignment inside that arm. */
            size_t pos = 0;
            if (other->count == 2 && other->items[0]->kind == CPP_TRY && other->items[1]->kind == CPP_IF) {
                right = other;
                pos = 1;
            }
            while (other->count == pos + 1 && other->items[pos]->kind == CPP_IF) {
                cpp_node *branch = other->items[pos];
                pos = 0;
                if (!branch->c || cpp_has_effect(branch->a) || branch->b->count != 1 ||
                    branch->b->items[0]->kind != CPP_GOTO || strcmp(branch->b->items[0]->text, target)) return;
                ++edges;
                other = branch->c;
            }
            cpp_node *where;
            if (edges < 2 || !find_label(block, target, &where, &label) || where != block || label <= index ||
                label + 1 >= block->count || goes_on(block->items[label - 1]) ||
                uses_of(e->f->body->items, e->f->body->count, target) != edges) return;
            if (right && (edges != 2 || s->count != 2)) return;
            if (other->count == 1 && other->items[0]->kind == CPP_TRY) {
                /* The jumps already leave the catch. Keep the shared
                 * normal continuation outside both handlers. */
                if (right || call || block->items[block->count - 1]->kind != CPP_RETURN) return;
                arm = other;
                next = arm->items[0];
                other = NULL;
            } else {
                shared_raise = true;
                next = block->items[label + 1];
                if (next->kind != CPP_TRY || !other->count) return;
                cpp_node *last = other->items[other->count - 1];
                if (last->kind == CPP_TRY) alternative = last;
                else if (last->kind != CPP_RETURN) return;
            }
        } else {
            if (arm->count != 1 || arm->items[0]->kind != CPP_TRY) arm = test->c, other = test->b;
            if (arm->count != 1 || arm->items[0]->kind != CPP_TRY) return;
            next = arm->items[0];
        }
        for (size_t i = 0; other && i < other->count; ++i) {
            cpp_node *x = other->items[i];
            if (x == alternative && i + 1 == other->count) continue;
            if (x->kind == CPP_RETURN && i + 1 == other->count && !cpp_has_effect(x->a)) continue;
            if (!rethrow_step(x)) return;
        }
        site = arm->items;
    }
    if (!next->value || next->value > e->flat->site_count || next->count != s->count - 1 || next->a->count != 1) return;
    cpp_node *raise = next->a->items[0], *caught = next->items[0];
    if (raise->kind != CPP_THROW || raise->a) return;
    const xxdecompiler_eh_site *a = e->flat->sites + s->value - 1, *b = e->flat->sites + next->value - 1;
    if (!b->before || !b->in_handler || a->clause_count < 2 || !b->clause_count) return;
    const xxdecompiler_eh_clause *direct = e->flat->clauses + a->first_clause, *again = e->flat->clauses + b->first_clause;
    if (direct[0].cleans || direct[1].cleans || again->cleans || direct[0].kind != XXDECOMPILER_EH_CATCH ||
        direct[1].kind != XXDECOMPILER_EH_CATCH || again->kind != XXDECOMPILER_EH_CATCH ||
        direct[0].handler == direct[1].handler || direct[1].handler != again->handler) return;
    if (alternative && (right || next->count != 1 || !alternative_throw(e, alternative, outer, direct[1].handler))) return;
    /* The handler may share its return with the if on x86 or with
     * the out-of-line try on x64. Compare the entire continuation. */
    cpp_node body = *caught->b;
    const size_t tail = shared_raise ? block->count - label - 2 : 0;
    cpp_node *nested = s;
    size_t outer_at = 1;
    if (next->count > 1) {
        if (!shared_raise || tail || a->clause_count != s->count + 1 || b->clause_count != next->count + 1 ||
            !same_rethrow_handlers(e, s, next, direct, again)) return;
        nested = rethrow_body(e, s, direct, 1, &outer_at);
        if (!nested) return;
    }
    if (tail && !falls(body.items, body.count)) return;
    if (tail || (end && falls(body.items, body.count))) {
        list full = {0};
        if (!add_all(e, &full, body.items, body.count)) return;
        if (tail && !add_all(e, &full, block->items + label + 2, tail)) return;
        if (end && !add(e, &full, end)) return;
        body.items = full.items;
        body.count = full.count;
    }
    if (!body.count || !same_catch(e, outer, caught, &body)) return;
    cpp_node *last = body.items[body.count - 1];
    /* An identical bare rethrow in both copies of the outer handler
     * propagates the current exception and needs no return continuation. */
    const bool propagates = shared_raise && !tail && last->kind == CPP_THROW && !last->a;
    /* Several protected calls can share a single out-of-line exit.
     * same_catch compared both jumps, including the target. For a
     * rethrow in place the exit must remain outside the nested try. */
    bool jumps = call && !join && last->kind == CPP_GOTO;
    if (!jumps && !e->l->p->x86_32 && !shared_raise && !end && last->kind == CPP_GOTO) {
        cpp_node *where;
        size_t to;
        jumps = find_label(block, last->text, &where, &to) && where == block && to > index;
    }
    const bool shared_result = !e->l->p->x86_32 && !shared_raise && !end && !call && shared_catch_result(block, index, &body);
    if (!propagates && !shared_result && last->kind != CPP_RETURN && !jumps) return;
    if (call) {
        if (shared_raise || !condition_call(e, call, outer, direct[1].handler, join, end)) return;
        h->items[at - 1] = call->a->items[0];
        if (join) {
            h->items[at + 1] = end;
            --h->count;
        }
    }
    if (right) {
        if (!condition_call(e, right->items[0], outer, direct[1].handler, NULL, NULL)) return;
        /* Both edges targeted the same bare rethrow. Leave the two
         * tests nested so the call cannot be hoisted or duplicated. */
        cpp_node *second = copy(e, &(copier){0}, raise);
        if (!second) return;
        right->items[0] = right->items[0]->a->items[0];
        right->items[1]->b->items[0] = second;
        block->count = label;
    } else if (shared_raise) {
        cpp_node *condition = test->a;
        for (cpp_node *branch = test; branch->c != other;) {
            branch = branch->c->items[0];
            cpp_node *either = cpp_node_new(e->f, CPP_BINARY, condition->type);
            if (!either) return;
            strcpy(either->op, "||");
            either->a = condition;
            either->b = branch->a;
            condition = either;
        }
        test->a = condition;
        test->c = other;
        if (alternative) other->items[other->count - 1] = alternative->a->items[0];
        block->count = label;
    }
    *site = raise;
    next->a->items[0] = nested;
    next->items = s->items + outer_at;
    next->count = s->count - outer_at;
    s->count = 1;
    block->items[index] = next;
}
/* A shared branch of a handler can have several predecessors and even
 * another join before the rethrow. Keep those edges intact. The tail
 * belongs to this catch only if all entries are from it or the tail
 * itself, and the rethrow is protected by the same enclosing scope. */
static bool handler_edges(const eh *e, const cpp_node *b, const cpp_node *h, const cpp_node *tail,
                          uint32_t outer, bool *entered, bool *raised)
{
    for (size_t i = 0; i < b->count; ++i) {
        const cpp_node *s = b->items[i];
        if (s->kind == CPP_LABEL) {
            const size_t from = uses_of(h->items, h->count, s->text);
            if (from + uses_of(tail->items, tail->count, s->text) !=
                uses_of(e->f->body->items, e->f->body->count, s->text)) return false;
            if (from) *entered = true;
        } else if (s->kind == CPP_IF) {
            if (!handler_edges(e, s->b, h, tail, outer, entered, raised) ||
                (s->c && !handler_edges(e, s->c, h, tail, outer, entered, raised))) return false;
        } else if (s->kind == CPP_THROW && !s->a && outer == XXDECOMPILER_EH_NONE) {
            *raised = true;
        } else if (s->kind == CPP_TRY) {
            if (!s->value || s->value > e->flat->site_count || s->a->count != 1) return false;
            const xxdecompiler_eh_site *site = e->flat->sites + s->value - 1;
            if (!site->in_handler || !site->clause_count) return false;
            /* A non-returning helper can rethrow the active exception
             * too. Keep the call itself inside its original catch. */
            const cpp_node *step = s->a->items[0];
            if (!(site->before && step->kind == CPP_THROW && !step->a) && !call_of(e, step, site)) return false;
            const xxdecompiler_eh_clause *clause = e->flat->clauses + site->first_clause;
            if (clause->kind != XXDECOMPILER_EH_CATCH || clause->handler != outer || clause->cleans) return false;
            *raised = true;
        } else if (s->kind != CPP_GOTO && s->kind != CPP_RETURN && !rethrow_step(s) &&
                   !(s->kind == CPP_EXPRESSION && !goes_on(b->items[i]))) return false;
    }
    return true;
}

/* A loop continuation can stand between two fragments of a catch.
 * Move only the fragments entered by that catch. Explicitly branch
 * back to any shared continuation that used to follow by fallthrough. */
static void gather_rethrow(eh *e, cpp_node *block, size_t index, cpp_node *s)
{
    if (!e->flat || !s->value || s->value > e->flat->site_count || !s->count) return;
    const xxdecompiler_eh_site *site = e->flat->sites + s->value - 1;
    if (site->clause_count < s->count) return;
    const xxdecompiler_eh_clause *direct = e->flat->clauses + site->first_clause;
    const xxdecompiler_eh_function *f = e->flat->eh;
    for (size_t j = 0; j < s->count; ++j) {
        cpp_node *h = s->items[j]->b;
        if (s->items[j]->value != KIND_PLAIN || falls(h->items, h->count) ||
            direct[j].kind != XXDECOMPILER_EH_CATCH || direct[j].cleans || direct[j].handler >= f->handler_count) continue;
        const uint32_t group = f->handlers[direct[j].handler].group;
        if (group >= f->try_count) continue;
        const xxdecompiler_eh_try *scope = f->tries + group;
        const size_t offset = direct[j].handler - scope->first_handler;
        if (offset >= scope->handler_count || offset > j) continue;
        const size_t next = j - offset + scope->handler_count;
        if (next > s->count || (next < s->count && direct[next].kind != XXDECOMPILER_EH_CATCH)) continue;
        const uint32_t outer = next == s->count ? XXDECOMPILER_EH_NONE : direct[next].handler;
        list kept = {0}, moved = {0};
        size_t start = 0;
        bool moving = false;
        for (size_t at = index + 1; at < block->count; ++at) {
            cpp_node *label = block->items[at];
            if (label->kind != CPP_LABEL) continue;
            bool take = (moving || !goes_on(block->items[at - 1])) && uses_of(h->items, h->count, label->text);
            for (size_t k = 0; take && k < s->count; ++k) {
                cpp_node *other = s->items[k]->b;
                if (other != h && uses_of(other->items, other->count, label->text)) take = false;
            }
            if (take == moving) continue;
            if (!add_all(e, moving ? &moved : &kept, block->items + start, at - start)) return;
            if (moving && goes_on(block->items[at - 1]) && !add(e, &moved, go(e, label->text))) return;
            start = at;
            moving = take;
        }
        if (!start) continue;
        if (!add_all(e, moving ? &moved : &kept, block->items + start, block->count - start)) return;
        cpp_node tail = {.kind = CPP_BLOCK, .items = moved.items, .count = moved.count};
        bool entered = false, raised = false;
        if (falls(tail.items, tail.count) ||
            !handler_edges(e, &tail, h, &tail, outer, &entered, &raised) || !entered || !raised) continue;
        list full = {0};
        if (!add_all(e, &full, h->items, h->count) || !add_all(e, &full, tail.items, tail.count)) return;
        h->items = full.items;
        h->count = full.count;
        block->items = kept.items;
        block->count = kept.count;
    }
}

/* A rethrow in each of several nested catches produces a copy of every
 * remaining handler at each site. Follow the site IDs, since private
 * labels and result temporaries differ between those copies. No other
 * throwing operation may acquire a new handler in the process. */
static bool rethrow_chain(eh *e, cpp_node *b, const xxdecompiler_eh_clause *suffix, size_t count,
                          size_t *raises, bool update)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i];
        if (s->kind == CPP_IF) {
            if (cpp_has_call(s->a) || !rethrow_chain(e, s->b, suffix, count, raises, update) ||
                (s->c && !rethrow_chain(e, s->c, suffix, count, raises, update))) return false;
        } else if (s->kind == CPP_TRY) {
            if (!s->value || s->value > e->flat->site_count || s->count != count || s->a->count != 1) return false;
            const xxdecompiler_eh_site *site = e->flat->sites + s->value - 1;
            if (!site->in_handler || site->clause_count < count) return false;
            /* A helper can rethrow the current exception. Keep its call
             * inside the catch, including its normal continuation. */
            const cpp_node *step = s->a->items[0];
            if (!(site->before && step->kind == CPP_THROW && !step->a) &&
                !(step->kind == CPP_EXPRESSION && call_of(e, step, site))) return false;
            const xxdecompiler_eh_clause *again = e->flat->clauses + site->first_clause;
            for (size_t j = 0; j < count; ++j)
                if (again[j].kind != XXDECOMPILER_EH_CATCH || again[j].cleans || again[j].handler != suffix[j].handler) return false;
            ++*raises;
            if (update) b->items[i] = s->a->items[0];
        } else if (s->kind != CPP_GOTO && s->kind != CPP_LABEL &&
                   !(s->kind == CPP_RETURN && !cpp_has_call(s->a)) &&
                   !(s->kind == CPP_EXPRESSION && unreachable_call(called(s->a))) && !rethrow_step(s)) return false;
    }
    return true;
}

static void nested_rethrows(eh *e, cpp_node *block, size_t index)
{
    cpp_node *s = block->items[index];
    if (!e->flat || !s->value || s->value > e->flat->site_count || s->count < 2 || s->count >= INNER) return;
    const xxdecompiler_eh_site *site = e->flat->sites + s->value - 1;
    if (site->clause_count < s->count) return;
    const xxdecompiler_eh_clause *direct = e->flat->clauses + site->first_clause;
    for (size_t i = 0; i < s->count; ++i)
        if (direct[i].kind != XXDECOMPILER_EH_CATCH || direct[i].cleans || direct[i].handler >= e->flat->eh->handler_count) return;
    const xxdecompiler_eh_function *f = e->flat->eh;
    const uint32_t group = f->handlers[direct->handler].group;
    if (group >= f->try_count) return;
    const size_t first = f->tries[group].handler_count;
    if (!first || first >= s->count) return;
    /* A copy inside a handler can be the suffix of a longer chain.
     * Leave its catch-all attached until the parent examines that chain. */
    if (site->in_handler && first + 1 == s->count && !s->items[first]->text) return;
    size_t outer = 0;
    cpp_node *nested = rethrow_body(e, s, direct, first, &outer);
    if (!nested) return;
    /* Each intermediate scope must have its own rethrow to the
     * following scope. Keep siblings of the outermost handler together. */
    for (size_t i = 0; i < outer;) {
        const size_t next = i + f->tries[f->handlers[direct[i].handler].group].handler_count;
        size_t raises = 0;
        for (; i < next; ++i)
            if (s->items[i]->value != KIND_PLAIN ||
                !rethrow_chain(e, s->items[i]->b, direct + next, s->count - next, &raises, false)) return;
        if (!raises) return;
    }
    cpp_node *last = node(e, CPP_TRY);
    list body = {0};
    if (!last || !add(e, &body, nested) || !(last->a = block_of(e, &body))) return;
    for (size_t i = 0; i < outer;) {
        const size_t next = i + f->tries[f->handlers[direct[i].handler].group].handler_count;
        size_t raises = 0;
        for (; i < next; ++i) (void)rethrow_chain(e, s->items[i]->b, direct + next, s->count - next, &raises, true);
    }
    last->items = s->items + outer;
    last->count = s->count - outer;
    s->count = first;
    block->items[index] = last;
    e->removed_handlers = true;
}

static bool say_throws(eh *e, cpp_node *b, cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        const cpp_node *const x = s->kind == CPP_EXPRESSION ? called(s->a) : NULL;
        int64_t info;
        xxdecompiler_cpp_thrown t = {0};
        if (x && e->l->p->itanium) {
            if (is_callee(x, "__eh_throw") && x->count == 3 && !throws_value(e, b, i, root)) return false;
        } else if (x && x->a->kind == CPP_NAME && x->a->name->address && x->count == 2 && e->l->p->thrown &&
                   cpp_number_of(throw_argument(e, b, i, x->items[1]), &info) &&
                   e->l->p->thrown(e->l->p->context, x->a->name->address, e->l->pointer == 4 ? (uint32_t)info : (uint64_t)info, false, &t)) {
            const cpp_node *const address = throw_argument(e, b, i, x->items[0]);
            int64_t none;
            if (!info) {
                if (!cpp_number_of(address, &none) || none) continue;
                if ((b->items[i] = node(e, CPP_THROW)) == NULL) return false;
            } else if (t.scalar == 'c' || t.scalar == 'e') {
                cpp_node *value = t.scalar == 'c' ? stack_aggregate(e, &t, address, b, i, x) : NULL;
                if (!value) {
                    cpp_say(e->l, "0x%llx: %s is thrown.", (unsigned long long)info, t.type);
                    continue;
                }
                if (!(s = node(e, CPP_THROW))) return false;
                s->a = value;
                b->items[i] = s;
            } else {
                if (!declare_thrown_pointer(e, &t)) return false;
                if ((s = node(e, CPP_THROW)) == NULL || !(s->a = throw_copy(e, &t, x->items[0], address))) return false;
                b->items[i] = s;
            }
            if (i + 1 < b->count && !goes_on(b->items[i + 1]) && b->items[i + 1]->kind == CPP_EXPRESSION && (b->items[i + 1] = node(e, CPP_EMPTY)) == NULL) return false; /* __assume(0) */
            continue;
        }
        for (size_t n = inner(s, in, INNER); n--;)
            if (!say_throws(e, in[n], root)) return false;
        if (s->kind == CPP_TRY && !e->l->p->itanium) {
            for (size_t k = 0; k < s->count; ++k) read_reference(e, s->items[k]);
        }
    }
    /* A shared rethrow can follow the try that branches to it. */
    if (!e->l->p->itanium && e->l->p->windows) {
        for (size_t i = 0; i < b->count; ++i)
            if (b->items[i]->kind == CPP_TRY) {
                conditional_rethrow(e, b, i);
                gather_rethrow(e, b, i, b->items[i]);
                nested_rethrows(e, b, i);
            } else if (b->items[i]->kind == CPP_WHILE) {
                cpp_node *loop = b->items[i]->b;
                for (size_t j = 0; j < loop->count; ++j)
                    if (loop->items[j]->kind == CPP_TRY) gather_rethrow(e, b, i, loop->items[j]);
            }
    }
    return true;
}
static bool say_runtime(eh *e, cpp_node *x)
{
    if (!x) return true;
    if (!say_runtime(e, x->a) || !say_runtime(e, x->b) || !say_runtime(e, x->c) || !say_runtime(e, x->d)) return false;
    for (size_t i = 0; i < x->count; ++i)
        if (!say_runtime(e, x->items[i])) return false;
    if (x->kind != CPP_CALL || x->a->kind != CPP_NAME || strncmp(x->a->name->text, "__eh_", 5)) return true;
    const char *const name = x->a->name->text, *instead = NULL;
    if (!strcmp(name, "__eh_allocate") && x->count == 1) instead = "__cxxabiv1::__cxa_allocate_exception";
    else if (!strcmp(name, "__eh_free") && x->count == 1) instead = "__cxxabiv1::__cxa_free_exception";
    else if (!strcmp(name, "__eh_throw") && x->count == 3) {
        instead = "__cxxabiv1::__cxa_throw";
        if (!as_type(e, x->items + 1, "reinterpret_cast<std::type_info *>") || !as_type(e, x->items + 2, /* MinGW on x86: _GLIBCXX_CDTOR_CALLABI. */
            e->l->p->windows && e->l->pointer == 4 ? "reinterpret_cast<void (__attribute__((thiscall)) *)(void *)>" : "reinterpret_cast<void (*)(void *)>")) return false;
    } else return give_up(e, "the runtime is called in an unknown way");
    e->l->uses_runtime = true;
    return (x->a = verbatim(e, instead)) != NULL;
}
/* A jump to a clean-up that ends in __eh_leave is that clean-up. */
static bool write_leaves(eh *e, cpp_node *b, cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        for (size_t n = inner(b->items[i], in, INNER), k = 0; k < n; ++k)
            if (!write_leaves(e, in[k], root)) return false;
        size_t end = i + 1;
        if (b->items[i]->kind != CPP_LABEL) continue;
        while (end < b->count && end - i < 12 && (quiet(b->items[end]) || (b->items[end]->kind == CPP_EXPRESSION && !is_runtime(b->items[end], "__eh_leave")))) ++end;
        if (end == b->count || !is_runtime(b->items[end], "__eh_leave")) continue;
        const char *const label = b->items[i]->text;
        cpp_node *const *const what = b->items + i + 1;
        if (!uses_of(root->items, root->count, label)) continue;
        (void)write_ends(e, root, label, what, end - i);
        if (e->l->failed) return false;
        for (i = 0; i < b->count && !(b->items[i]->kind == CPP_LABEL && !strcmp(b->items[i]->text, label));) ++i; /* The items are new ones. */
    }
    return true;
}

/* What only has a meaning inside its handler: "throw;" and what is caught. */
static bool of_handler(const eh *e, const cpp_node *x)
{
    if (!x) return false;
    if (x->kind == CPP_THROW || x->kind == CPP_BREAK || x->kind == CPP_CONTINUE || x->kind == CPP_TRY || asks_runtime(x)) return true;
    if (x->kind == CPP_NAME)
        for (size_t i = 0; i < e->variable_count && i < MOST_VARIABLES; ++i)
            if (e->made_names[i] == x->name) return true;
    if (e->variable_count > MOST_VARIABLES) return true;
    if (of_handler(e, x->a) || of_handler(e, x->b) || of_handler(e, x->c) || of_handler(e, x->d)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (of_handler(e, x->items[i])) return true;
    return false;
}
/* The end of a handler that others go to as well stands at the function's end. */
static bool hoist(eh *e, cpp_node *b, cpp_node *root, bool inside)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (inside && s->kind == CPP_LABEL && uses_of(root->items, root->count, s->text) > uses_of(b->items, b->count, s->text) && !falls(b->items + i, b->count - i) && !falls(root->items, root->count)) {
            bool own = false;
            for (size_t k = i; k < b->count && !own; ++k) own = of_handler(e, b->items[k]);
            if (!own) {
                list out = {0}, kept = {0};
                cpp_node *const *const tail = b->items + i;
                const size_t count = b->count - i;
                if (!add_all(e, &kept, b->items, i) || !add(e, &kept, go(e, s->text))) return false;
                if (!add_all(e, &out, root->items, root->count) || !add_all(e, &out, tail, count)) return false;
                b->items = kept.items;
                b->count = kept.count;
                root->items = out.items;
                root->count = out.count;
                return true;
            }
        }
        for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
            if (hoist(e, in[k], root, inside || s->kind == CPP_TRY)) return true;
    }
    return false;
}
static bool asks_any(const cpp_node *x) /* Calls one of the __eh_ functions. */
{
    if (!x) return false;
    if (x->kind == CPP_CALL && x->a->kind == CPP_NAME && !strncmp(x->a->name->text, "__eh_", 5)) return true;
    if (asks_any(x->a) || asks_any(x->b) || asks_any(x->c) || asks_any(x->d)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (asks_any(x->items[i])) return true;
    return false;
}
/* Part of a handler that one jump alone leads to stands where that jump is. */
static bool gather(eh *e, cpp_node *b, cpp_node *root)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        for (size_t n = inner(b->items[i], in, INNER), k = 0; k < n; ++k)
            if (gather(e, in[k], root)) return true;
        const char *const label = b->items[i]->text;
        if (b->items[i]->kind != CPP_LABEL || !i || goes_on(b->items[i - 1]) || uses_of(root->items, root->count, label) != 1) continue;
        size_t end = i + 1;
        bool asks = false, leaves = false;
        while (end < b->count && b->items[end]->kind != CPP_LABEL) {
            cpp_node one = {.kind = CPP_BLOCK, .items = b->items + end, .count = 1};
            asks = asks || asks_any(b->items[end]);
            leaves = leaves || has_break(&one) || has_continue(&one);
            if (!goes_on(b->items[end++])) break;
        }
        if (!asks || leaves || uses_of(b->items + i + 1, end - i - 1, label)) continue;
        list what = {0};
        if (!add_all(e, &what, b->items + i + 1, end - i - 1)) return false;
        if (falls(what.items, what.count)) {
            if (end == b->count || b->items[end]->kind != CPP_LABEL) continue;
            if (!add(e, &what, go(e, b->items[end]->text))) return false;
        }
        for (size_t k = 0; k < what.count; ++k)
            if ((what.items[k] = copy(e, &(copier){0}, what.items[k])) == NULL) return false;
        if (write_ends(e, root, label, what.items, what.count)) return true;
    }
    return false;
}

/* ---- Local objects --------------------------------------------------------- */
/* ctor(room, x); ... every way out: dtor(room);
 * is "{ T object(x); ... }" where the exception tables have the same dtor run
 * on every way out of there. Anything that does not fit leaves the text as it
 * is, which says the same with the calls written out. */
typedef struct object_room {
    cpp_name *room; /* An array or one integer local in the frame, */
    int64_t offset; /* bytes in it, */
    int64_t need;   /* and how far behind that the text reads or writes. */
    const cpp_name *destructor;
    cpp_node *const *items; /* The statements it lives in. */
    size_t count;
    const cpp_node *closing; /* The destructor's call where they end, or NULL. */
    cpp_name *object;
    int64_t starts[16]; /* Every place in the array that is destroyed: an object ends where the next one starts. */
    size_t start_count;
} object_room;
/* A single field can occupy a whole stack local. In that case only
 * &room is its address. Passing room itself reads the field. */
static bool place_in(const cpp_node *x, cpp_name **room, int64_t *offset)
{
    int64_t n = 0;
    x = bare(x);
    if (x->kind == CPP_UNARY && !strcmp(x->op, "&")) {
        x = x->a;
        if (x->kind == CPP_NAME && x->name->kind == CPP_LOCAL && x->name->type && x->name->type->kind == CPP_INTEGER &&
            x->name->type->size && !x->name->type->is_volatile && !x->name->type->is_const && !x->name->type->reference) {
            *room = x->name;
            *offset = 0;
            return true;
        }
        if (x->kind == CPP_INDEX) {
            if (!cpp_number_of(x->b, &n)) return false;
            x = x->a;
        }
    } else if (x->kind == CPP_BINARY && !strcmp(x->op, "+") && x->a->kind == CPP_NAME) {
        if (!cpp_number_of(x->b, &n)) return false;
        x = x->a;
    }
    if (x->kind != CPP_NAME || x->name->kind != CPP_LOCAL || !x->name->type || x->name->type->kind != CPP_ARRAY || !x->name->type->to || !x->name->type->to->size || n < 0) return false;
    *room = x->name;
    *offset = n * (int64_t)x->name->type->to->size;
    return *offset < (int64_t)(x->name->type->count * x->name->type->to->size);
}
/* "f(room + 3);" and nothing else that is the object's. */
static const cpp_node *call_on(const cpp_node *s, cpp_name **room, int64_t *offset)
{
    const cpp_node *const x = s->kind == CPP_EXPRESSION && s->a->kind == CPP_CALL ? s->a : NULL;
    if (!x || x->a->kind != CPP_NAME || x->a->name->kind != CPP_CALLEE || !x->a->name->address || x->a->name->no_return || !x->count || !place_in(x->items[0], room, offset)) return NULL;
    for (size_t i = 1; i < x->count; ++i)
        if (refers(x->items[i], *room) || cpp_has_effect(x->items[i])) return NULL;
    return x;
}
static bool destroys(const object_room *o, const cpp_node *s)
{
    cpp_name *room;
    int64_t offset;
    const cpp_node *const x = call_on(s, &room, &offset);
    return x && x->count == 1 && x->a->name == o->destructor && room == o->room && offset == o->offset;
}
static bool is_own(const object_room *o, int64_t offset)
{
    int64_t start = -1;
    for (size_t i = 0; i < o->start_count; ++i)
        if (o->starts[i] <= offset && o->starts[i] > start) start = o->starts[i];
    return start < 0 || start == o->offset;
}
/* Uses of the storage that are, or may be, the object's. */
static size_t own_uses(const object_room *o, const cpp_node *x, bool given)
{
    cpp_name *room;
    int64_t offset = 0;
    if (!x) return 0;
    if (given && place_in(x, &room, &offset) && room == o->room) return is_own(o, offset);
    if (x->kind == CPP_INDEX && x->a->kind == CPP_NAME && x->a->name == o->room && o->room->type->kind == CPP_ARRAY && cpp_number_of(x->b, &offset))
        return is_own(o, offset * (int64_t)o->room->type->to->size);
    size_t found = (x->kind == CPP_NAME && x->name == o->room) + own_uses(o, x->a, false) + own_uses(o, x->b, false) + own_uses(o, x->c, false) + own_uses(o, x->d, false);
    for (size_t i = 0; i < x->count; ++i) found += own_uses(o, x->items[i], x->kind == CPP_CALL);
    return found;
}
static bool rethrows(const cpp_node *s) { return s->kind == CPP_THROW && !s->a; }
/* Every use of the room is a field of the object or its address given to a call. */
static bool uses_fit(object_room *o, const cpp_node *x, bool given)
{
    cpp_name *room;
    int64_t offset;
    if (!x || !own_uses(o, x, given)) return true;
    if (given && place_in(x, &room, &offset)) {
        if (offset > o->need + o->offset) o->need = offset - o->offset;
        return room == o->room && offset >= o->offset;
    }
    if (x->kind == CPP_NAME && x->name == o->room && o->room->type->kind == CPP_INTEGER) {
        o->need = o->room->type->size;
        return true;
    }
    if (x->kind == CPP_INDEX && x->a->kind == CPP_NAME && x->a->name == o->room) {
        if (o->room->type->kind != CPP_ARRAY) return false;
        int64_t n = 0;
        const int64_t size = o->room->type->to->size;
        if (!cpp_number_of(x->b, &n) || n * size < o->offset || (uint64_t)n >= o->room->type->count) return false;
        if ((n + 1) * size - o->offset > o->need) o->need = (n + 1) * size - o->offset;
        return true;
    }
    if (x->kind == CPP_NAME || (x->kind == CPP_UNARY && !strcmp(x->op, "&"))) return false;
    if (!uses_fit(o, x->a, false) || !uses_fit(o, x->b, false) || !uses_fit(o, x->c, false) || !uses_fit(o, x->d, false)) return false;
    for (size_t i = 0; i < x->count; ++i)
        if (!uses_fit(o, x->items[i], x->kind == CPP_CALL)) return false;
    return true;
}
static bool calls_thrower(const cpp_node *x)
{
    if (!x) return false;
    if (x->kind == CPP_CALL && (x->a->kind != CPP_NAME || x->a->name->kind != CPP_CALLEE || x->a->name->throws || x->a->name->no_return)) {
        /* What only turns bits into a value is no call. */
        cpp_node one = *x;
        one.kind = CPP_CALL;
        if (cpp_has_call(&one)) return true;
    }
    if (calls_thrower(x->a) || calls_thrower(x->b) || calls_thrower(x->c) || calls_thrower(x->d)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (calls_thrower(x->items[i])) return true;
    return false;
}
typedef struct around {
    unsigned loops, breaks;  /* Around the statement, in the object's life. */
    bool in_try, in_handler; /* Likewise. */
    bool all;                /* The innermost handler is catch (...). */
} around;
/* Whether the object is destroyed on every way out, and last of all. */
static bool lives(const object_room *o, cpp_node *const *items, size_t count, around at)
{
    for (size_t i = 0; i < count; ++i) {
        cpp_node *const s = items[i], *in[INNER];
        const cpp_node *const next = i + 1 < count ? items[i + 1] : NULL;
        if (destroys(o, s)) {
            if (s == o->closing) continue;
            if (!next) return false;
            if (rethrows(next)) {
                if (!at.in_handler || !at.all || i + 2 != count) return false;
            } else if (at.in_handler) return false; /* The exception would end first. */
            else if (next->kind == CPP_RETURN) {
                if (!only_locals(next->a) || cpp_has_effect(next->a ? next->a : next)) return false;
            } else if (next->kind != CPP_GOTO || defines(o->items, o->count, next->text)) return false;
            ++i;
            continue;
        }
        switch (s->kind) {
            case CPP_RETURN: return false;
            case CPP_GOTO:
                if (!defines(o->items, o->count, s->text)) return false;
                break;
            case CPP_BREAK:
                if (!at.breaks) return false;
                break;
            case CPP_CONTINUE:
                if (!at.loops) return false;
                break;
            case CPP_THROW:
                if (!s->a || !at.in_try || at.in_handler) return false;
                break;
            case CPP_DECLARE:
            case CPP_EXPRESSION:
            case CPP_CASE:
                if (!at.in_try && calls_thrower(s->a)) return false;
                break;
            case CPP_LABEL:
            case CPP_DEFAULT:
            case CPP_COMMENT:
            case CPP_EMPTY: break;
            case CPP_TRY: {
                around body = at;
                body.in_try = true;
                /* What no handler takes would leave without the destructor. */
                if (!s->count || s->items[s->count - 1]->text || at.in_handler || !lives(o, s->a->items, s->a->count, body)) return false;
                for (size_t k = 0; k < s->count; ++k) {
                    around handler = at;
                    handler.in_try = false;
                    handler.in_handler = true;
                    handler.all = !s->items[k]->text;
                    if (!lives(o, s->items[k]->b->items, s->items[k]->b->count, handler)) return false;
                }
                break;
            }
            case CPP_BLOCK:
            case CPP_IF:
            case CPP_WHILE:
            case CPP_DO:
            case CPP_FOR:
            case CPP_SWITCH: {
                around inside = at;
                if (s->kind == CPP_SWITCH) ++inside.breaks;
                else if (s->kind != CPP_BLOCK && s->kind != CPP_IF) ++inside.breaks, ++inside.loops;
                if (!at.in_try && (calls_thrower(s->kind == CPP_BLOCK ? NULL : s->a) || (s->kind == CPP_FOR && (calls_thrower(s->b) || calls_thrower(s->c))))) return false;
                for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
                    if (!lives(o, in[k]->items, in[k]->count, inside)) return false;
                break;
            }
            default: return false;
        }
    }
    return true;
}
/* No jump from elsewhere leads into its life. */
static bool entered(const object_room *o, cpp_node *const *items, size_t count, const cpp_node *root)
{
    for (size_t i = 0; i < count; ++i) {
        cpp_node *in[INNER];
        if (items[i]->kind == CPP_LABEL && uses_of(root->items, root->count, items[i]->text) != uses_of(o->items, o->count, items[i]->text)) return true;
        for (size_t n = inner(items[i], in, INNER), k = 0; k < n; ++k)
            if (entered(o, in[k]->items, in[k]->count, root)) return true;
    }
    return false;
}
/* The room becomes the object. */
static cpp_node *put_object_in(eh *e, const object_room *o, cpp_node *x, bool given)
{
    cpp_name *room;
    int64_t offset = 0;
    if (!x || e->l->failed || !own_uses(o, x, given)) return x;
    const bool scalar = o->room->type->kind == CPP_INTEGER;
    const cpp_type *const item = scalar ? o->room->type : o->room->type->to;
    const bool address = given && place_in(x, &room, &offset);
    const bool field = scalar ? x->kind == CPP_NAME && x->name == o->room : !address && x->kind == CPP_INDEX && x->a->kind == CPP_NAME && x->a->name == o->room;
    if (field && !scalar) {
        (void)cpp_number_of(x->b, &offset);
        offset *= item->size;
    }
    if (address || field) {
        cpp_node *y = cpp_cast_to(e->f, cpp_pointer_to(e->f, item), cpp_name_node(e->f, o->object));
        offset -= o->offset;
        if (y && offset) {
            cpp_node *const sum = cpp_node_new(e->f, CPP_BINARY, cpp_pointer_to(e->f, item));
            if (!sum) return give_up(e, "no memory"), x;
            strcpy(sum->op, "+");
            sum->a = y;
            sum->b = cpp_number(e->f, (uint64_t)offset / item->size);
            y = sum;
        }
        if (y && address && x->type) y = cpp_cast_to(e->f, x->type->kind == CPP_ARRAY ? cpp_pointer_to(e->f, item) : x->type, y);
        if (y && field) {
            cpp_node *const star = cpp_node_new(e->f, CPP_UNARY, item);
            if (star) strcpy(star->op, "*"), star->a = y;
            y = star;
        }
        return y ? y : (give_up(e, "no memory"), x);
    }
    x->a = put_object_in(e, o, x->a, false);
    x->b = put_object_in(e, o, x->b, false);
    x->c = put_object_in(e, o, x->c, false);
    x->d = put_object_in(e, o, x->d, false);
    for (size_t i = 0; i < x->count; ++i) x->items[i] = put_object_in(e, o, x->items[i], x->kind == CPP_CALL);
    return x;
}
static bool drop_destruction(eh *e, const object_room *o, cpp_node *b)
{
    list kept = {0};
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        if (destroys(o, b->items[i])) continue;
        for (size_t n = inner(b->items[i], in, INNER), k = 0; k < n; ++k)
            if (!drop_destruction(e, o, in[k])) return false;
        if (!add(e, &kept, b->items[i])) return false;
    }
    b->items = kept.items;
    b->count = kept.count;
    return true;
}
/* try { ... } catch (...) { throw; } is what is in it. */
static bool drop_empty_tries(eh *e, cpp_node *b)
{
    list kept = {0};
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *const s = b->items[i], *in[INNER];
        for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
            if (!drop_empty_tries(e, in[k])) return false;
        if (s->kind == CPP_TRY && s->count && !s->items[s->count - 1]->text && s->items[s->count - 1]->b->count == 1 && rethrows(s->items[s->count - 1]->b->items[0])) --s->count;
        if (s->kind == CPP_TRY && !s->count ? !add_all(e, &kept, s->a->items, s->a->count) : !add(e, &kept, s)) return false;
    }
    b->items = kept.items;
    b->count = kept.count;
    return true;
}
/* The block that holds every use of the room. */
static cpp_node *home_of(cpp_node *b, const object_room *o)
{
    for (;;) {
        cpp_node *only = NULL, *in[INNER], *next = NULL;
        size_t users = 0;
        for (size_t i = 0; i < b->count; ++i)
            if (b->items[i]->kind != CPP_DECLARE && own_uses(o, b->items[i], false)) only = b->items[i], ++users;
        if (users != 1) return b;
        const size_t all = own_uses(o, only, false);
        for (size_t n = inner(only, in, INNER), k = 0; k < n; ++k)
            if (own_uses(o, in[k], false) == all) next = in[k];
        if (!next) return b;
        b = next;
    }
}
static bool drop_declaration(eh *e, cpp_node *b, const cpp_name *room)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *in[INNER];
        if (b->items[i]->kind == CPP_DECLARE && b->items[i]->name == room && (b->items[i] = node(e, CPP_EMPTY)) == NULL) return false;
        for (size_t n = inner(b->items[i], in, INNER), k = 0; k < n; ++k)
            if (!drop_declaration(e, in[k], room)) return false;
    }
    return true;
}
static bool starts_with_value(const cpp_node *b, const cpp_name *room)
{
    for (size_t i = 0; i < b->count; ++i)
        if (b->items[i]->kind == CPP_DECLARE && b->items[i]->name == room && b->items[i]->a) return true;
    return false;
}
/* C spells a Microsoft thiscall as fastcall with an unused EDX position.
 * A zero at one call site is not proof: require every path of the actual
 * callee to leave the incoming EDX unread and to pop its stack arguments. */
static bool x86_member_inputs(const xxdecompiler_eh_code *code, uint64_t address, size_t words)
{
#if XXDECOMPILER_ENABLE_X86
    if (!code || !code->data || code->mode != 32 || code->arm || !address || words > 16) return false;
    const xdc_x86_image image = {.code = code->data, .valid = code->valid, .size = code->size,
                                 .address = code->address, .mode = 32, .fastcall = true};
    xdc_x86_callee_contract inputs = {0};
    if (!xdc_x86_callee_scan(&image, address, &inputs) || !inputs.complete || inputs.path_lost || inputs.calls_away ||
        inputs.frame_address || inputs.stack_open || (inputs.open_gpr & 7) || inputs.gpr_bits[0] || inputs.gpr_bits[2] ||
        inputs.gpr_bits[1] != 32 || !inputs.stack_pop_known || inputs.stack_pop != words * 4 || inputs.stack_slots != words) return false;
    for (size_t i = 0; i < words; ++i)
        if (!inputs.stack_bits[i]) return false;
    return true;
#else
    (void)code;
    (void)address;
    (void)words;
    return false;
#endif
}
/* 1: it is an object now; 0: the text is as it was; -1: no memory. */
static int make_object(eh *e, object_room *o)
{
    cpp_lifter *const l = e->l;
    cpp_node *const root = e->f->body, *const home = home_of(root, o);
    size_t first = 0, last = 0, end;
    for (size_t i = 0, any = 0; i < home->count; ++i)
        if (home->items[i]->kind != CPP_DECLARE && own_uses(o, home->items[i], false)) {
            if (!any++) first = i;
            last = i;
        }
    cpp_name *room;
    int64_t offset;
    const cpp_node *const make = call_on(home->items[first], &room, &offset);
    if (!make || last == first || room != o->room || offset != o->offset || make->a->name == o->destructor || starts_with_value(root, o->room)) return 0;
    const cpp_type *const t = make->a->name->type;
    const size_t skipped = l->p->x86_32 && make->count > 1 ? 2 : 1;
    if (!t || t->kind != CPP_FUNCTION || t->variadic || t->unstated || t->parameter_count != make->count) return 0;
    /* Where its life ends. */
    end = last + 1;
    if (destroys(o, home->items[last])) {
        if (end < home->count && home->items[end]->kind == CPP_RETURN && only_locals(home->items[end]->a)) ++end;
        else o->closing = home->items[last];
    } else if (goes_on(home->items[last])) return 0;
    o->items = home->items + first + 1;
    o->count = end - first - 1;
    if (!lives(o, o->items, o->count, (around){0}) || entered(o, o->items, o->count, root)) return 0;
    for (size_t i = 0; i < o->count; ++i)
        if (!uses_fit(o, o->items[i], false)) return 0;
    /* Its class. */
    const cpp_type *const storage = o->room->type;
    int64_t size = (int64_t)(storage->kind == CPP_INTEGER ? storage->size : storage->count * storage->to->size) - o->offset;
    for (size_t i = 0; i < o->start_count; ++i)
        if (o->starts[i] > o->offset && o->starts[i] - o->offset < size) size = o->starts[i] - o->offset;
    xxdecompiler_cpp_known made, gone;
    xxdecompiler_cpp_role makes, ends;
    cpp_class_use *use = cpp_class_of_function(l, o->destructor, &gone, &ends);
    if (use) {
        if (ends != XXDECOMPILER_CPP_ROLE_DESTRUCTOR || cpp_class_of_function(l, make->a->name, &made, &makes) != use || makes != XXDECOMPILER_CPP_ROLE_CONSTRUCTOR || !cpp_whole(l, use)) return 0;
        if (cpp_part_only(l, make->a->name->text, use) || cpp_part_only(l, o->destructor->text, use)) return 0;
        if (made.text && (!made.has_parameters || made.parameter_count != make->count - skipped)) return 0;
        if (l->p->x86_32 && make->count > 1 && !t->convention) return 0;
        if (use->index != CPP_NONE && ((int64_t)cpp_class_size(l, use->index) < o->need || (int64_t)cpp_class_size(l, use->index) > size)) return 0;
    } else {
        /* Functions with names of their own are not said to be something else. */
        if (cpp_known_of(l, o->destructor->address, o->destructor->text, &gone) || cpp_known_of(l, make->a->name->address, make->a->name->text, &made)) return 0;
        if (skipped == 2 && (!t->convention || strcmp(t->convention, "__fastcall") || cpp_has_effect(make->items[1]) ||
            !x86_member_inputs(l->p->x86_code, make->a->name->address, make->count - skipped) ||
            !x86_member_inputs(l->p->x86_code, o->destructor->address, 0))) return 0;
        if ((use = cpp_use_neutral(l, cpp_text(l->arena, "the room the function gives an object that 0x%llx destroys", (unsigned long long)o->destructor->address), "a class whose name nothing states")) == NULL) return -1;
        use->slots = NULL;
        use->slot_count = 0;
        made.text = gone.text = NULL;
    }
    if (use->index == CPP_NONE) {
        size_t known = 0;
        while (known < e->object_count && e->objects[known].use != use) ++known;
        if (known == MOST_OBJECTS) return 0;
        if (known == e->object_count) e->objects[e->object_count].use = use, e->objects[e->object_count].need = 0, e->objects[e->object_count++].size = size;
        const int64_t need = o->need > e->objects[known].need ? o->need : e->objects[known].need, least = size < e->objects[known].size ? size : e->objects[known].size;
        if (need > least || (use->size && (int64_t)use->size < need)) return 0;
        e->objects[known].need = need;
        e->objects[known].size = least;
        if (!use->size || (int64_t)use->size > least) {
            use->size = (uint64_t)least;
            if (!use->why) use->why = "the room the function gives an object";
        }
    }
    cpp_method *const constructor = cpp_add_method(l, use, XXDECOMPILER_CPP_ROLE_CONSTRUCTOR, make->a->name->address, use->last, NULL, t->parameters + skipped, make->count - skipped);
    cpp_method *const destructor = cpp_add_method(l, use, XXDECOMPILER_CPP_ROLE_DESTRUCTOR, o->destructor->address, use->last, NULL, NULL, 0);
    if (!constructor || !destructor || destructor->address != o->destructor->address) return 0;
    if (made.text) constructor->said = made.text;
    if (gone.text) destructor->said = gone.text;
    use->complete = true;
    cpp_node *const s = node(e, CPP_OBJECT), *const life = node(e, CPP_BLOCK);
    list inside = {0}, whole = {0};
    if (!s || !life || (o->object = variable(e, "object", cpp_pointer_to(e->f, cpp_scalar(e->f, "void")))) == NULL) return -1;
    o->object->of = use;
    o->object->is_reference = true;
    s->name = o->object;
    s->of = use;
    s->value = make->a->name->address;
    s->items = make->items + skipped;
    s->count = make->count - skipped;
    life->items = (cpp_node **)o->items;
    life->count = o->count;
    if (!drop_destruction(e, o, life) || put_object_in(e, o, life, false) != life || l->failed || !add(e, &inside, s) || !add_all(e, &inside, life->items, life->count)) return -1;
    if (!add_all(e, &whole, home->items, first)) return -1;
    if (end == home->count) {
        if (!add_all(e, &whole, inside.items, inside.count)) return -1;
    } else if (!add(e, &whole, block_of(e, &inside)) || !add_all(e, &whole, home->items + end, home->count - end)) return -1;
    home->items = whole.items;
    home->count = whole.count;
    return (refers(root, o->room) || drop_declaration(e, root, o->room)) && drop_empty_tries(e, root) ? 1 : -1;
}
/* What the clean-ups destroy in the array. False: too much. */
static bool find_starts(const cpp_node *b, object_room *o)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *const s = b->items[i], *in[INNER];
        for (size_t k = 0; s->kind == CPP_TRY && k < s->count; ++k) {
            const cpp_node *const h = s->items[k]->b, *x;
            if (s->items[k]->text || !h->count || !rethrows(h->items[h->count - 1])) continue;
            for (size_t n = 0; n + 1 < h->count; ++n) {
                cpp_name *room;
                int64_t offset;
                size_t known = 0;
                if ((x = call_on(h->items[n], &room, &offset)) == NULL || x->count != 1 || room != o->room) continue;
                while (known < o->start_count && o->starts[known] != offset) ++known;
                if (known < o->start_count) continue;
                if (known == sizeof(o->starts) / sizeof(*o->starts)) return false;
                o->starts[o->start_count++] = offset;
            }
        }
        for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
            if (!find_starts(in[k], o)) return false;
    }
    return true;
}
/* A clean-up: catch (...) { ...; dtor(room); throw; } */
static bool find_object(const eh *e, const cpp_node *b, object_room *o)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *const s = b->items[i], *in[INNER];
        for (size_t k = 0; s->kind == CPP_TRY && k < s->count; ++k) {
            const cpp_node *const h = s->items[k]->b, *x;
            if (s->items[k]->text || h->count < 2 || !rethrows(h->items[h->count - 1])) continue;
            *o = (object_room){0};
            if ((x = call_on(h->items[h->count - 2], &o->room, &o->offset)) == NULL || x->count != 1) continue;
            o->destructor = x->a->name;
            bool tried = false;
            for (size_t n = 0; n < e->tried_count && !tried; ++n) tried = e->tried[n].room == o->room && e->tried[n].offset == o->offset;
            if (!tried) return true;
        }
        for (size_t n = inner(s, in, INNER), k = 0; k < n; ++k)
            if (find_object(e, in[k], o)) return true;
    }
    return false;
}
static bool put_objects(eh *e)
{
    object_room o;
    if (e->l->plain) return true;
    cpp_count_uses(e->f);
    while (e->tried_count < MOST_OBJECTS && find_object(e, e->f->body, &o)) {
        e->tried[e->tried_count].room = o.room;
        e->tried[e->tried_count++].offset = o.offset;
        const int is = find_starts(e->f->body, &o) ? make_object(e, &o) : 0;
        if (is < 0) return *e->l->reason ? false : cpp_give_up(e->l, "no memory");
        /* Those inside it may show now. */
        if (is) e->tried_count = 0;
    }
    return true;
}

/* x86 can leave the result register untouched all the way through a
 * shared epilogue. A call cannot supply a value when it threw. */
static bool returns_only(cpp_node *b, const cpp_name *result, size_t *returns)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_RETURN) {
            const cpp_node *x = s->a ? bare(s->a) : NULL;
            if (!x || x->kind != CPP_NAME || x->name != result) return false;
            ++*returns;
        }
        if (s->kind == CPP_DECLARE && s->name == result && s->a) return false;
        for (size_t n = inner(s, in, INNER); n--;)
            if (!returns_only(in[n], result, returns)) return false;
    }
    return true;
}

static void clear_result(cpp_node *b, const cpp_name *result)
{
    for (size_t i = 0; i < b->count; ++i) {
        cpp_node *s = b->items[i], *in[INNER];
        if (s->kind == CPP_RETURN) s->a = NULL;
        if (s->kind == CPP_DECLARE && s->name == result) s->kind = CPP_EMPTY;
        for (size_t n = inner(s, in, INNER); n--;) clear_result(in[n], result);
    }
}

static bool discard_missing_result(eh *e)
{
    cpp_node *b = e->f->body;
    if (!e->l->p->x86_32 || e->flat->eh->itanium || e->f->type->to->kind != CPP_INTEGER) return true;
    size_t i = 0;
    while (i < b->count && b->items[i]->kind == CPP_DECLARE) ++i;
    if (i + 2 != b->count || b->items[i]->kind != CPP_TRY || b->items[i + 1]->kind != CPP_RETURN) return true;
    cpp_node *s = b->items[i];
    /* The same call can now be protected by multiple nested scopes. */
    while (s->a->count == 1 && s->a->items[0]->kind == CPP_TRY) s = s->a->items[0];
    if (s->a->count != 1 || s->a->items[0]->kind != CPP_EXPRESSION) return true;
    cpp_node *statement = s->a->items[0];
    const cpp_node *value;
    cpp_name *result = set_by(statement, &value);
    if (!result || result->kind != CPP_LOCAL || result->addressed || !result->type || result->type->is_volatile || !called(value)) return true;
    size_t returns = 0;
    if (!returns_only(b, result, &returns) || returns < 2 || refers(b, result) != returns + 1) return true;
    xxdecompiler_cpp_known known = {0};
    if (cpp_known_of(e->l, e->l->address, e->f->name, &known) && known.result_stated)
        return give_up(e, "a handler returns the missing result of a throwing call");
    cpp_type *function = cpp_new(e->l->arena, sizeof(*function));
    if (!function) return false;
    *function = *e->f->type;
    function->to = cpp_scalar(e->f, "void");
    if (!function->to) return false;
    e->f->type = function;
    statement->a = statement->a->b;
    clear_result(b, result);
    return true;
}

/* Check the final lexical scopes, after folding duplicated handler copies.
 * The protected body inherits its enclosing context. Only a catch starts
 * a new context in which the current exception can be rethrown. */
static bool check_handlers(cpp_lifter *l, const cpp_node *block, bool caught)
{
    for (size_t i = 0; i < block->count; ++i) {
        cpp_node *s = block->items[i], *in[INNER];
        if (!caught && rethrows(s)) return cpp_give_up(l, "a rethrow is outside its handler");
        if (s->kind == CPP_TRY) {
            if (!check_handlers(l, s->a, caught)) return false;
            for (size_t j = 0; j < s->count; ++j) {
                const cpp_node *h = s->items[j];
                for (size_t k = 0; k < j; ++k) {
                    const char *type = s->items[k]->text;
                    if (!type || (h->text && !strcmp(type, h->text)))
                        return cpp_give_up(l, "the same try has overlapping handlers");
                }
                if (!check_handlers(l, h->b, true)) return false;
            }
        } else {
            for (size_t n = inner(s, in, INNER); n--;)
                if (!check_handlers(l, in[n], caught)) return false;
        }
    }
    return true;
}

bool cpp_put_tries(cpp_lifter *l)
{
    eh e = {.l = l, .f = l->f, .flat = l->p->flat};
    cpp_node *where;
    size_t index, site;
    l->note_count = 0;
    if (!e.flat) return l->plain || (say_throws(&e, l->f->body, l->f->body) && check_handlers(l, l->f->body, false));
    cpp_count_uses(l->f);
    if (!wrap(&e, l->f->body)) return cpp_give_up(l, "no memory");
    if (e.flat->eh->itanium && l->p->windows && l->pointer == 8) {
        if (!split_spills(&e, l->f->body)) return cpp_give_up(l, "no memory");
        for (const spill *s = e.spills; s; s = s->next)
            if (refers(l->f->body, s->saved) || sets(l->f->body, s->saved)) return give_up(&e, "the exception is kept in an unknown way");
    }
    if (!move_ends(&e, l->f->body)) return cpp_give_up(l, "no memory");
    if (e.flat->eh->itanium && !write_leaves(&e, l->f->body, l->f->body)) return cpp_give_up(l, "no memory");
    if (e.flat->eh->itanium)
        for (unsigned i = 0; i < 1000 && gather(&e, l->f->body, l->f->body) && tidy(&e, l->f->body); ++i) {
        }
    if (l->failed) return false;
    for (unsigned round = 0; find_test(&e, l->f->body, &where, &index, &site); ++round) {
        if (round == MOST_ROUNDS) return cpp_give_up(l, "it has too many calls that may throw");
        find_innermost(&e, &where, &index, site);
        if (!transform(&e, where, index, site)) return *l->reason ? false : cpp_give_up(l, "its handlers could not be written");
    }
    if (!tidy(&e, l->f->body)) return cpp_give_up(l, "its handlers could not be written");
    nest_handlers(&e, l->f->body);
    if (e.flat->eh->itanium) {
        ending all = {0};
        int ended = 0;
        if (!end_catches(&e, l->f->body, &all, &ended, true, false) || !tidy(&e, l->f->body)) return *l->reason ? false : cpp_give_up(l, "its handlers could not be written");
    }
    for (unsigned i = 0; i < 100 && hoist(&e, l->f->body, l->f->body, false); ++i) {
    }
    for (unsigned i = 0; i < 100 && thread_jumps(&e, l->f->body, l->f->body) && tidy(&e, l->f->body); ++i) {
    }
    while (drop_jumps(&e, l->f->body, NULL) && tidy(&e, l->f->body)) {
    }
    /* Funclet copies can have distinct private labels at the common return.
     * Compare their handlers once those jumps are gone. */
    if (!e.flat->eh->itanium) nest_handlers(&e, l->f->body);
    if (e.shared_return && !combine_calls(&e, l->f->body)) return cpp_give_up(l, "no memory");
    for (unsigned i = 0; i < 100 && inline_ends(&e, l->f->body) && tidy(&e, l->f->body); ++i) {
    }
    if (l->failed) return false;
    if (mentions_site(&e, l->f->body, 0, 0, true)) return cpp_give_up(l, "a handler is reached in an unknown way");
    if (e.copy_count && uses_copy(&e, l->f->body)) return cpp_give_up(l, "the place of a caught object in the frame is used for more");
    if (!jumps_arrive(l->f->body, l->f->body) || jumps_enter(l->f->body, l->f->body)) return cpp_give_up(l, "a handler goes to a place inside another");
    if (!say_throws(&e, l->f->body, l->f->body)) return false;
    if (e.removed_handlers && (!tidy(&e, l->f->body) || !jumps_arrive(l->f->body, l->f->body) || jumps_enter(l->f->body, l->f->body)))
        return cpp_give_up(l, "a rethrow has an unresolved continuation");
    if (!discard_missing_result(&e)) return false;
    if (e.flat->eh->itanium && !say_runtime(&e, l->f->body)) return false;
    for (size_t i = 0; i < e.reused_count; ++i)
        if (!result_uses(l->f->body, e.reused[i], false)) return give_up(&e, "the exception is used in an unknown way");
    if (!put_objects(&e)) return false;
    if (!e.flat->eh->itanium && !switch_handlers(&e, l->f->body)) return cpp_give_up(l, "switch handlers could not be written");
    if (!check_handlers(l, l->f->body, false)) return false;
    l->is_noexcept = e.flat->ends_program;
    if (e.flat->idle_handlers)
        cpp_say(l, "Not in the text: %zu handler%s or clean-up%s of the program that only calls which throw nothing lead to.", e.flat->idle_handlers, e.flat->idle_handlers == 1 ? "" : "s", e.flat->idle_handlers == 1 ? "" : "s");
    l->throws_out = !l->is_noexcept && !l->plain;
    return l->arena->status == XXDECOMPILER_OK;
}
