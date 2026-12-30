/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_cpp_library.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BODIES = 96, SLOTS = 512, DEEP = 32 };

/* ---- Notes --------------------------------------------------------------- */
void cpp_say(cpp_lifter *l, const char *format, ...)
{
    char text[1024];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    for (size_t i = 0; i < l->note_count; ++i)
        if (!strcmp(l->notes[i], text)) return;
    if (l->note_count < CPP_NOTES && (l->notes[l->note_count] = cpp_text(l->arena, "%s", text)) != NULL) ++l->note_count;
}
bool cpp_give_up(cpp_lifter *l, const char *format, ...)
{
    va_list list;
    if (l->failed) return false;
    va_start(list, format);
    vsnprintf(l->reason, sizeof(l->reason), format, list);
    va_end(list);
    l->failed = true;
    return false;
}
void cpp_mention_function(cpp_lifter *l, uint64_t address, const char *text)
{
    cpp_mention **m = &l->mentions;
    for (; *m; m = &(*m)->next)
        if ((*m)->address == address) return;
    if ((*m = cpp_new(l->arena, sizeof(**m))) != NULL) (*m)->address = address, (*m)->text = text;
}

/* ---- What the program states --------------------------------------------- */
bool cpp_known_of(cpp_lifter *l, uint64_t address, const char *name, xxdecompiler_cpp_known *k)
{
    memset(k, 0, sizeof(*k));
    if (l->p->known && l->p->known(l->p->context, address, name, k)) return true;
    memset(k, 0, sizeof(*k));
    return false;
}
size_t cpp_table_at(const cpp_lifter *l, uint64_t address, int64_t *offset)
{
    if (address < 4096) return CPP_NONE;
    for (size_t k = 0; k < l->p->class_count; ++k)
        for (size_t t = 0; t < l->p->classes[k].table_count; ++t)
            if (l->p->classes[k].tables[t].address == address) {
                if (offset) *offset = l->p->classes[k].tables[t].offset;
                return k;
            }
    return CPP_NONE;
}
const xxdecompiler_cpp_table *cpp_table_of(const cpp_lifter *l, size_t type, int64_t offset)
{
    const xxdecompiler_cpp_class *k = type < l->p->class_count ? l->p->classes + type : NULL;
    for (size_t t = 0; k && t < k->table_count; ++t)
        if (k->tables[t].offset == offset) return k->tables + t;
    return NULL;
}
size_t cpp_type_info_at(const cpp_lifter *l, uint64_t address)
{
    if (address < 4096) return CPP_NONE;
    for (size_t k = 0; k < l->p->class_count; ++k)
        if (l->p->classes[k].type_info == address) return k;
    return CPP_NONE;
}
/* A virtual edge is a valid declaration, but not a fixed subobject offset.
 * Still bound malformed hierarchies, including cycles through virtual edges. */
enum { FIXED_BASES, VIRTUAL_BASES, BAD_BASES };
static int hierarchy(const cpp_lifter *l, size_t type, unsigned depth, unsigned *left)
{
    if (depth > DEEP || type >= l->p->class_count || !*left) return BAD_BASES;
    --*left;
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    int result = FIXED_BASES;
    for (size_t i = 0; i < k->base_count; ++i) {
        const int below = hierarchy(l, k->bases[i].type, depth + 1, left);
        if (below == BAD_BASES) return BAD_BASES;
        if (below == VIRTUAL_BASES || k->bases[i].is_virtual) result = VIRTUAL_BASES;
    }
    return result;
}
static int bases_of(const cpp_lifter *l, size_t type) { return hierarchy(l, type, 0, &(unsigned){4096}); }
bool cpp_has_virtual_base(const cpp_lifter *l, size_t type) { return bases_of(l, type) != FIXED_BASES; }
bool cpp_whole(const cpp_lifter *l, const cpp_class_use *use) { return use->index == CPP_NONE || bases_of(l, use->index) != BAD_BASES; }
static bool base_at(const cpp_lifter *l, size_t type, size_t base, int64_t *offset, unsigned depth)
{
    if (type >= l->p->class_count) return false;
    if (type == base) {
        *offset = 0;
        return true;
    }
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    for (size_t i = 0; depth < DEEP && i < k->base_count; ++i) {
        int64_t within;
        if (k->bases[i].is_virtual || !base_at(l, k->bases[i].type, base, &within, depth + 1)) continue;
        *offset = k->bases[i].offset + within;
        return true;
    }
    return false;
}
bool cpp_base_at(const cpp_lifter *l, size_t type, size_t base, int64_t *offset) { return base_at(l, type, base, offset, 0); }

/* A single secondary table and no other base to which it could belong.
 * Its offset applies to the complete object only, never to an upcast. */
const xxdecompiler_cpp_table *cpp_virtual_table(const cpp_lifter *l, size_t type, size_t base)
{
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    if (k->base_count != 1 || !k->bases[0].is_virtual || k->bases[0].type != base || cpp_has_virtual_base(l, base)) return NULL;
    const xxdecompiler_cpp_table *only = NULL;
    for (size_t i = 0; i < k->table_count; ++i) {
        if (!k->tables[i].offset) continue;
        if (only || k->tables[i].offset < (int64_t)l->pointer) return NULL;
        only = k->tables + i;
    }
    return only;
}

/* A fixed base can supply the vbptr. Only follow fixed edges, as the
 * displacement is precisely what we are still trying to identify. An
 * entry of zero asks whether a prospective field touches a table pointer. */
static bool search_virtual(const cpp_lifter *l, size_t type, int64_t pointer, int64_t entry, unsigned size, const xxdecompiler_cpp_base **found)
{
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    for (size_t i = 0; i < k->base_count; ++i) {
        const xxdecompiler_cpp_base *b = k->bases + i;
        if (!b->is_virtual) {
            if (b->offset >= 0 && b->offset < pointer + (int64_t)size && !search_virtual(l, b->type, pointer - b->offset, entry, size, found)) return false;
            continue;
        }
        const int64_t at = l->p->itanium ? 0 : b->vbptr;
        if (!entry) {
            if (pointer < at + l->pointer && pointer + size > at) return false;
        } else if (at == pointer && entry == (l->p->itanium ? b->offset : b->vbentry)) {
            if (*found) return false;
            *found = b;
        }
    }
    return true;
}
const xxdecompiler_cpp_base *cpp_virtual_base(const cpp_lifter *l, size_t type, int64_t pointer, int64_t entry)
{
    const xxdecompiler_cpp_base *match = NULL;
    int64_t fixed;
    if (pointer < 0 || pointer > 0xfffff || (l->p->itanium ? entry >= -2 * (int64_t)l->pointer : entry <= 0) || bases_of(l, type) != VIRTUAL_BASES) return NULL;
    if (!search_virtual(l, type, pointer, entry, 1, &match) || !match || cpp_base_at(l, type, match->type, &fixed)) return NULL;
    return match;
}

/* The table that shows how many functions a class has: its own, else the
 * shortest of a class whose object starts with one of it. */
static const xxdecompiler_cpp_table *family_table(const cpp_lifter *l, size_t type)
{
    const xxdecompiler_cpp_table *t = cpp_table_of(l, type, 0), *best = NULL;
    if (t || type >= l->p->class_count) return t;
    for (size_t k = 0; k < l->p->class_count; ++k) {
        int64_t offset;
        if (k == type) continue;
        t = cpp_base_at(l, k, type, &offset) ? cpp_table_of(l, k, offset) : cpp_virtual_table(l, k, type);
        if (t && (!best || t->slot_count < best->slot_count)) best = t;
    }
    /* A base without virtual functions at the start of a derived class that has some. */
    return best && l->p->classes[type].base_count == 0 && best->slot_count == 0 ? NULL : best;
}
size_t cpp_slot_count(const cpp_lifter *l, size_t type)
{
    const xxdecompiler_cpp_table *t = family_table(l, type);
    return t ? t->slot_count > SLOTS ? SLOTS : t->slot_count : 0;
}
size_t cpp_primary_base(const cpp_lifter *l, size_t type)
{
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    for (size_t i = 0; i < k->base_count; ++i)
        if (!k->bases[i].is_virtual && !k->bases[i].offset && cpp_slot_count(l, k->bases[i].type)) return k->bases[i].type;
    return CPP_NONE;
}
size_t cpp_part_at(const cpp_lifter *l, size_t type, int64_t offset)
{
    for (unsigned depth = 0; depth < DEEP; ++depth) {
        if (!offset) return cpp_slot_count(l, type) ? type : CPP_NONE;
        const xxdecompiler_cpp_class *k = l->p->classes + type;
        size_t best = CPP_NONE;
        for (size_t i = 0; i < k->base_count; ++i)
            if (!k->bases[i].is_virtual && k->bases[i].offset <= offset && (best == CPP_NONE || k->bases[i].offset >= k->bases[best].offset)) best = i;
        if (best == CPP_NONE) return CPP_NONE;
        offset -= k->bases[best].offset;
        type = k->bases[best].type;
    }
    return CPP_NONE;
}

/* ---- The classes the text uses ------------------------------------------- */
bool cpp_plain_name(const char *name)
{
    static const char *const reserved[] = {
        "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "const", "constexpr", "continue", "decltype", "default", "delete", "do", "double", "else", "enum",
        "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not", "nullptr", "operator", "or", "private",
        "protected", "public", "register", "return", "short", "signed", "sizeof", "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef", "typeid", "typename", "union",
        "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while", "xor", "concept", "requires", "size_t", "ptrdiff_t", "div", "exp", "log", "sin", "cos", "tan", "abs", "main", "offsetof", "NULL"};
    if (!name || !(isalpha((unsigned char)*name) || *name == '_')) return false;
    for (const char *p = name; *p; ++p)
        if (!isalnum((unsigned char)*p) && *p != '_') return false;
    for (size_t i = 0; i < sizeof(reserved) / sizeof(*reserved); ++i)
        if (!strcmp(reserved[i], name)) return false;
    return strncmp(name, "param_", 6) && strncmp(name, "field_", 6) && strncmp(name, "slot_", 5) && strncmp(name, "class_", 6) && strncmp(name, "unknown_", 8);
}
/* Whether a scope of `name` is `other`: "a::b" for "a::b::c". */
static bool scope_of(const char *name, const char *other)
{
    const size_t size = strlen(other);
    return !strncmp(name, other, size) && !strncmp(name + size, "::", 2);
}
/* "a::b::c": the program's own words, where no part of it needs more than a namespace. */
static bool scoped_name(cpp_lifter *l, cpp_class_use *use, const char *stated)
{
    const char *p = stated, *last = stated;
    for (const char *end; (end = strstr(p, "::")) != NULL; p = last = end + 2)
        if (!cpp_plain_name(cpp_text(l->arena, "%.*s", (int)(end - p), p))) return false;
    if (!cpp_plain_name(last) || scope_of(stated, "std")) return false;
    for (const cpp_class_use *o = l->uses; o; o = o->next)
        if (o != use && o->exact && (scope_of(stated, o->name) || scope_of(o->name, stated))) return false;
    for (size_t k = 0; last != stated && k < l->p->class_count; ++k)
        if (scope_of(stated, l->p->classes[k].name)) return false;
    use->last = last;
    use->scope = last == stated ? NULL : cpp_text(l->arena, "%.*s", (int)(last - stated - 2), stated);
    return true;
}
static cpp_class_use *new_use(cpp_lifter *l, const char *stated)
{
    cpp_class_use *use = cpp_new(l->arena, sizeof(*use)), **at = &l->uses;
    if (!use) return NULL;
    use->index = CPP_NONE;
    /* An unnamed namespace gives its direct members unqualified names.
     * Retain the full spelling for lookup and fall back on any conflict. */
    static const char anonymous[] = "(anonymous namespace)::";
    const bool unnamed = !strncmp(stated, anonymous, sizeof(anonymous) - 1) && cpp_plain_name(stated + sizeof(anonymous) - 1);
    /* The definition's own name is separate from the local names below.
     * A local class's outer scope cannot declare a namespace of that name. */
    const bool local = l->f && l->f->name && scope_of(stated, l->f->name);
    use->stated = stated;
    use->name = unnamed ? stated + sizeof(anonymous) - 1 : local ? cpp_text(l->arena, "local_%s", stated) : stated;
    if (!use->name) return NULL;
    use->exact = scoped_name(l, use, use->name);
    for (size_t i = 0; (unnamed || local) && use->exact && i < l->p->class_count; ++i)
        if (!strcmp(l->p->classes[i].name, use->name) || scope_of(l->p->classes[i].name, use->name)) use->exact = false;
    for (const cpp_class_use *o = l->uses; (unnamed || local) && use->exact && o; o = o->next)
        if (!strcmp(o->name, use->name)) use->exact = false;
    for (const cpp_name *n = l->f ? l->f->names : NULL; n && use->exact; n = n->next)
        if (!strcmp(n->text, use->name) || scope_of(use->name, n->text)) use->exact = false; /* The function or something in it is called the same. */
    if (use->exact && unnamed) use->scope = "";
    else if (use->exact && !local) use->stated = NULL;
    else if (!use->exact) {
        char *name = cpp_text(l->arena, "class_%s", stated);
        if (!name) return NULL;
        for (char *p = name; *p; ++p)
            if (!isalnum((unsigned char)*p)) *p = '_';
        use->name = name;
        use->scope = NULL;
        for (const cpp_class_use *o = l->uses; o; o = o->next)
            if (!strcmp(o->name, name)) use->name = cpp_text(l->arena, "%s_%u", name, ++l->neutral);
    }
    if (!use->exact) use->last = use->name;
    while (*at) at = &(*at)->next;
    return *at = use;
}
cpp_class_use *cpp_use_class(cpp_lifter *l, size_t type)
{
    cpp_class_use *use;
    if (type >= l->p->class_count) return NULL;
    for (use = l->uses; use; use = use->next)
        if (use->index == type) return use;
    if ((use = new_use(l, l->p->classes[type].name)) == NULL) return NULL;
    use->index = type;
    use->key = l->p->classes[type].key;
    use->slot_count = cpp_slot_count(l, type);
    use->slots = cpp_new(l->arena, (use->slot_count + 1) * sizeof(*use->slots));
    return use->slots ? use : NULL;
}
cpp_class_use *cpp_use_named(cpp_lifter *l, const char *name)
{
    for (size_t k = 0; k < l->p->class_count; ++k)
        if (!strcmp(l->p->classes[k].name, name)) return cpp_use_class(l, k);
    for (cpp_class_use *use = l->uses; use; use = use->next)
        if (use->index == CPP_NONE && !strcmp(use->stated ? use->stated : use->name, name)) return use;
    return new_use(l, name);
}
/* The exception classes of the standard library that its headers declare: a
 * destructor and what(), and nothing else a handler can use by its name. */
static const struct {
    const char *name, *header;
    unsigned char itanium, microsoft; /* The size in pointers; 0: it depends on the version. */
} standard_classes[] = {
    {"std::exception", "exception", 1, 3},       {"std::bad_exception", "exception", 1, 3},   {"std::bad_alloc", "new", 1, 3},
    {"std::bad_array_new_length", "new", 1, 3},  {"std::bad_cast", "typeinfo", 1, 3},         {"std::bad_typeid", "typeinfo", 1, 3},
    {"std::logic_error", "stdexcept", 2, 0},     {"std::domain_error", "stdexcept", 2, 0},    {"std::invalid_argument", "stdexcept", 2, 0},
    {"std::length_error", "stdexcept", 2, 0},    {"std::out_of_range", "stdexcept", 2, 0},    {"std::runtime_error", "stdexcept", 2, 0},
    {"std::range_error", "stdexcept", 2, 0},     {"std::overflow_error", "stdexcept", 2, 0},  {"std::underflow_error", "stdexcept", 2, 0},
};
/* The class goes by its real name from now on, unless the text already says
 * something of its contents that the header may not. A part of another class
 * needs a known size. */
bool cpp_use_standard(cpp_lifter *l, cpp_class_use *use, bool part)
{
    const char *const stated = use->stated ? use->stated : use->name;
    if (use->header) return true;
    if (use->exact || use->library || use->methods || use->fields || use == l->owner) return false;
    for (size_t i = 0; use->slots && use->index != CPP_NONE && i < use->slot_count; ++i)
        if (use->slots[i].used || use->slots[i].conflict) return false;
    for (const cpp_name *n = l->f ? l->f->names : NULL; n; n = n->next)
        if (!strcmp(n->text, "std")) return false;
    for (size_t i = 0; i < sizeof(standard_classes) / sizeof(standard_classes[0]); ++i) {
        if (strcmp(stated, standard_classes[i].name)) continue;
        const unsigned words = l->p->itanium ? standard_classes[i].itanium : standard_classes[i].microsoft;
        const uint64_t end = words ? words * l->pointer : use->size;
        if (part && (!end || (use->size && use->size != end))) return false;
        use->name = standard_classes[i].name;
        use->last = use->name + 5;
        use->scope = "std";
        use->stated = NULL;
        use->header = standard_classes[i].header;
        use->exact = use->laid = true;
        use->text = "";
        /* What follows a part of this class in a derived one. */
        use->align = l->pointer;
        use->end = end;
        use->unfit = !end || (use->size && use->size != end);
        if (use->index == CPP_NONE) {
            use->slot_count = l->p->itanium ? 3 : 2;
            use->slots = cpp_new(l->arena, use->slot_count * sizeof(*use->slots));
            if (!use->slots) return false;
        }
        for (size_t k = 0; k < use->slot_count; ++k) use->slots[k].name = NULL;
        return true;
    }
    return false;
}
/* One whose name nobody states: key tells it from others. */
cpp_class_use *cpp_use_neutral(cpp_lifter *l, const char *key, const char *note)
{
    char name[32];
    for (cpp_class_use *use = l->uses; use; use = use->next)
        if (use->why && use->index == CPP_NONE && !strcmp(use->why, key)) return use;
    cpp_class_use *use = cpp_new(l->arena, sizeof(*use)), **at = &l->uses;
    if (!use) return NULL;
    snprintf(name, sizeof(name), "class_%u", ++l->neutral);
    use->index = CPP_NONE;
    use->name = use->last = cpp_text(l->arena, "%s", name);
    use->why = key;
    use->note = note;
    use->slot_count = SLOTS;
    use->slots = cpp_new(l->arena, (SLOTS + 1) * sizeof(*use->slots));
    while (*at) at = &(*at)->next;
    return use->name && use->slots ? (*at = use) : NULL;
}

/* ---- Bodies -------------------------------------------------------------- */
bool cpp_number_of(const cpp_node *x, int64_t *value)
{
    if (x->kind == CPP_NUMBER && x->type && x->type->kind == CPP_INTEGER) {
        *value = (int64_t)x->value;
        return true;
    }
    if (x->kind == CPP_UNARY && !strcmp(x->op, "-") && cpp_number_of(x->a, value)) {
        *value = (int64_t)(0 - (uint64_t)*value);
        return true;
    }
    if (x->kind == CPP_CALL && x->a->kind == CPP_VERBATIM && strstr(x->a->text, "INT64_C") && x->count == 1) return cpp_number_of(x->items[0], value);
    if (x->kind == CPP_CAST && x->type->kind == CPP_INTEGER && cpp_number_of(x->a, value)) {
        const unsigned bits = 8 * x->type->size;
        if (bits < 64) {
            *value = (int64_t)((uint64_t)*value << (64 - bits)) >> (64 - bits);
            if (!x->type->is_signed) *value = (int64_t)((uint64_t)*value & (UINT64_MAX >> (64 - bits)));
        }
        return true;
    }
    return false;
}
const cpp_node *cpp_split(const cpp_lifter *l, const cpp_node *x, int64_t *offset)
{
    int64_t by;
    *offset = 0;
    for (;;) {
        const cpp_type *a = x->a ? x->a->type : NULL;
        if (x->kind == CPP_CAST && (cpp_is_pointer(x->type) || (x->type->kind == CPP_INTEGER && x->type->size == l->pointer)) && a &&
            (cpp_is_pointer(a) || (a->kind == CPP_INTEGER && a->size == l->pointer))) {
            x = x->a;
            continue;
        }
        if (x->kind == CPP_BINARY && (x->op[0] == '+' || x->op[0] == '-') && !x->op[1] && x->type) {
            const cpp_node *rest = x->a, *number = x->b;
            if (x->op[0] == '+' && !cpp_number_of(number, &by)) rest = x->b, number = x->a;
            if (cpp_number_of(number, &by) && rest->type && (cpp_is_pointer(rest->type) || (rest->type->kind == CPP_INTEGER && rest->type->size == l->pointer))) {
                const unsigned scale = cpp_is_pointer(rest->type) ? rest->type->to ? rest->type->to->size : 0 : 1;
                if (!scale) return x;
                if (l->pointer == 4) by = (int32_t)(uint32_t)(uint64_t)by;
                *offset += x->op[0] == '-' ? -(by * (int64_t)scale) : by * (int64_t)scale;
                x = rest;
                continue;
            }
            return x;
        }
        if (x->kind == CPP_UNARY && x->op[0] == '&' && !x->op[1]) {
            if (x->a->kind == CPP_NAME && a && a->kind == CPP_ARRAY) {
                x = x->a;
                continue;
            }
            if (x->a->kind == CPP_UNARY && !strcmp(x->a->op, "*")) {
                x = x->a->a;
                continue;
            }
            if (x->a->kind == CPP_INDEX && cpp_number_of(x->a->b, &by) && x->a->type && x->a->type->size) {
                *offset += by * (int64_t)x->a->type->size;
                x = x->a->a;
                continue;
            }
        }
        return x;
    }
}
bool cpp_access(const cpp_lifter *l, const cpp_node *x, const cpp_node **base, int64_t *offset)
{
    int64_t by;
    if (x->kind == CPP_UNARY && !strcmp(x->op, "*") && x->type && x->type->size) {
        *base = cpp_split(l, x->a, offset);
        return true;
    }
    if (x->kind == CPP_INDEX && cpp_number_of(x->b, &by) && x->type && x->type->size && cpp_is_pointer(x->a->type)) {
        *base = cpp_split(l, x->a, offset);
        *offset += by * (int64_t)x->type->size;
        return true;
    }
    return false;
}
bool cpp_same_node(const cpp_node *a, const cpp_node *b)
{
    if (a == b) return true;
    if (!a || !b || a->kind != b->kind || strcmp(a->op, b->op) || a->name != b->name || a->value != b->value || a->count != b->count) return false;
    if ((a->text != NULL) != (b->text != NULL) || (a->text && strcmp(a->text, b->text))) return false;
    if (a->kind == CPP_CAST && !cpp_same_type(a->type, b->type)) return false;
    if (!cpp_same_node(a->a, b->a) || !cpp_same_node(a->b, b->b) || !cpp_same_node(a->c, b->c)) return false;
    for (size_t i = 0; i < a->count; ++i)
        if (!cpp_same_node(a->items[i], b->items[i])) return false;
    return true;
}
static bool is_first(const cpp_lifter *l, const cpp_node *x, const cpp_name *first)
{
    int64_t offset;
    const cpp_node *base = cpp_split(l, x, &offset);
    return base->kind == CPP_NAME && base->name == first && !offset;
}
static void returns(const cpp_lifter *l, const cpp_node *x, const cpp_name *first, unsigned *same, unsigned *other)
{
    if (!x) return;
    if (x->kind == CPP_RETURN) {
        if (x->a && is_first(l, x->a, first)) ++*same;
        else ++*other;
        return;
    }
    returns(l, x->b, first, same, other);
    returns(l, x->c, first, same, other);
    returns(l, x->d, first, same, other);
    for (size_t i = 0; x->kind == CPP_BLOCK && i < x->count; ++i) returns(l, x->items[i], first, same, other);
}
static const cpp_node *call_in(const cpp_node *s)
{
    const cpp_node *x = s->kind == CPP_EXPRESSION || s->kind == CPP_DECLARE ? s->a : NULL;
    if (x && x->kind == CPP_ASSIGN && !x->op[1]) x = x->b;
    while (x && x->kind == CPP_CAST) x = x->a;
    return x && x->kind == CPP_CALL && x->a->kind == CPP_NAME && x->a->name->kind == CPP_CALLEE ? x : NULL;
}
/* "(flags & 1) != 0" */
static bool tests_bit(const cpp_node *x, const cpp_name *first)
{
    int64_t value;
    if (x->kind == CPP_CAST) return tests_bit(x->a, first);
    if (x->kind == CPP_BINARY && !strcmp(x->op, "!=") && cpp_number_of(x->b, &value) && !value) return tests_bit(x->a, first);
    if (x->kind != CPP_BINARY || strcmp(x->op, "&") || !cpp_number_of(x->b, &value) || value != 1) return false;
    for (x = x->a; x->kind == CPP_CAST;) x = x->a;
    return x->kind == CPP_NAME && x->name->kind == CPP_PARAMETER && x->name != first;
}
static void read_life(cpp_lifter *l, cpp_life *life, const cpp_function *f)
{
    const cpp_name *first = f->parameter_count ? f->parameters[0] : NULL;
    unsigned same = 0, other = 0;
    size_t begun = CPP_NONE, ended = CPP_NONE;
    const cpp_node *call = NULL, *last_call = NULL, *freeing = NULL;
    unsigned effects = 0;
    bool stores_first = false;
    if (!first || !first->type || first->type->kind == CPP_REAL || first->type->size != l->pointer) return;
    returns(l, f->body, first, &same, &other);
    for (size_t i = 0; i < f->body->count; ++i) {
        const cpp_node *s = f->body->items[i], *base, *c = call_in(s);
        int64_t offset, value, place = 0;
        if (s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && !s->a->op[1] && cpp_access(l, s->a->a, &base, &offset) && base->kind == CPP_NAME && base->name == first && !offset &&
            cpp_number_of(s->a->b, &value)) {
            const size_t type = cpp_table_at(l, l->pointer == 4 ? (uint32_t)value : (uint64_t)value, &place);
            if (type != CPP_NONE && !place) {
                if (begun == CPP_NONE) begun = type, stores_first = !effects;
                ended = type;
                continue;
            }
        }
        if (c && c->count && is_first(l, c->items[0], first)) {
            if (!effects) call = c;
            last_call = c;
        }
        if (s->kind == CPP_IF && !s->c && tests_bit(s->a, first)) {
            const cpp_node *inner = s->b->kind == CPP_BLOCK && s->b->count == 1 ? s->b->items[0] : s->b;
            const cpp_node *d = call_in(inner);
            if (d && d->count && d->count <= 2 && is_first(l, d->items[0], first)) freeing = d;
        }
        if (s->kind != CPP_DECLARE && s->kind != CPP_COMMENT && s->kind != CPP_EMPTY && cpp_has_effect(s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && s->a->a->kind == CPP_NAME ? s->a->b : s)) ++effects;
    }
    const cpp_node *release = freeing;
    xxdecompiler_cpp_known k;
    if (!release && last_call && cpp_known_of(l, last_call->a->name->address, last_call->a->name->text, &k) && k.role == XXDECOMPILER_CPP_ROLE_DELETE) release = last_call;
    if (freeing && !l->p->itanium && same && !other) life->role = XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR;
    if (release) {
        int64_t size;
        life->release = release->a->name->address;
        if (release->count == 2 && cpp_number_of(release->items[1], &size) && size > 0 && size < INT32_MAX) life->size = (uint64_t)size;
        /* The first thing it does is to call one function with the object alone. */
        if (call && call != release && (call->count == 1 || (l->p->x86_32 && call->count == 2))) life->destructor = call->a->name->address;
        life->type = begun;
        return;
    }
    if (same && !other && ended != CPP_NONE && !l->p->itanium) {
        life->role = XXDECOMPILER_CPP_ROLE_CONSTRUCTOR;
        life->type = ended;
    } else if (begun != CPP_NONE && stores_first && !l->p->itanium) life->type = begun; /* Perhaps a destructor. */
}
const cpp_life *cpp_life_of(cpp_lifter *l, uint64_t address)
{
    cpp_life *life;
    for (life = l->lives; life; life = life->next)
        if (life->address == address) return life;
    if ((life = cpp_new(l->arena, sizeof(*life))) == NULL) return NULL;
    life->address = address;
    life->type = CPP_NONE;
    life->next = l->lives;
    l->lives = life;
    if (!address || !l->p->body || l->bodies >= BODIES) return life;
    ++l->bodies;
    const char *text = l->p->body(l->p->context, address);
    cpp_function *f = text && strlen(text) < 65536 ? cpp_new(l->arena, sizeof(*f)) : NULL;
    if (!f || !cpp_read(f, l->arena, text, l->pointer)) return life;
    read_life(l, life, f);
    if (life->role == XXDECOMPILER_CPP_ROLE_UNKNOWN && life->type != CPP_NONE && !life->release && !l->p->itanium) {
        /* It is the destructor when the function that destroys and frees such an object calls it. */
        const xxdecompiler_cpp_table *t = cpp_table_of(l, life->type, 0);
        const size_t type = life->type;
        life->type = CPP_NONE;
        for (size_t i = 0; t && i < t->slot_count && i < 64; ++i) {
            const cpp_life *d = cpp_life_of(l, t->slots[i]);
            if (!d || d->role != XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR) continue;
            if (d->destructor == address) life->role = XXDECOMPILER_CPP_ROLE_DESTRUCTOR, life->type = type;
            break;
        }
    }
    return life;
}

/* ---- Places in the tables ------------------------------------------------ */
static bool known_slot(cpp_lifter *l, size_t type, size_t slot, xxdecompiler_cpp_known *k)
{
    const xxdecompiler_cpp_table *t = family_table(l, type);
    if (t && slot < t->slot_count && t->slots[slot] && cpp_known_of(l, t->slots[slot], NULL, k) && k->member && k->role != XXDECOMPILER_CPP_ROLE_C && k->role != XXDECOMPILER_CPP_ROLE_PURE_VIRTUAL) return true;
    /* The class's own is empty there; one that fills it has the name. */
    for (size_t d = 0; d < l->p->class_count; ++d) {
        int64_t offset;
        if (d == type || !cpp_base_at(l, d, type, &offset) || (t = cpp_table_of(l, d, offset)) == NULL || slot >= t->slot_count) continue;
        if (t->slots[slot] && cpp_known_of(l, t->slots[slot], NULL, k) && k->member && k->role != XXDECOMPILER_CPP_ROLE_C && k->role != XXDECOMPILER_CPP_ROLE_PURE_VIRTUAL) return true;
    }
    return false;
}
static bool second_part(const cpp_lifter *l, size_t type)
{
    for (size_t k = 0; k < l->p->class_count; ++k)
        for (size_t i = 0; i < l->p->classes[k].base_count; ++i) {
            const xxdecompiler_cpp_base *b = l->p->classes[k].bases + i;
            if (b->type == type && (b->is_virtual ? cpp_table_of(l, k, 0) != NULL : b->offset != 0)) return true;
        }
    return false;
}
/* Whether the order of floating and other arguments could be lost: the C text
 * then has them in the order of the registers, not in the source's. */
static bool mixed(const cpp_lifter *l, const xxdecompiler_cpp_known *k)
{
    bool real = false, whole = false;
    for (size_t i = 0; i < k->parameter_count; ++i)
        if (k->parameters[i].letter == 'f' || k->parameters[i].letter == 'd') real = true;
        else whole = true;
    return l->p->itanium && l->pointer == 8 && real && whole;
}
static cpp_slot *describe_slot(cpp_lifter *l, cpp_class_use *use, size_t slot)
{
    cpp_slot *s = use->slots + slot;
    xxdecompiler_cpp_known k = {0};
    if (s->name) return s;
    s->stated_count = CPP_NONE;
    s->result = cpp_scalar(l->f, "void");
    if (use->header) {
        /* The destructor, which has two places in the Itanium ABI, then what(). */
        const size_t what = l->p->itanium ? 2 : 1;
        s->destructor = slot == 0;
        s->deleting = l->p->itanium && slot == 1;
        s->is_const = s->stated = s->used = s->declared = slot == what;
        if (slot == what) {
            s->stated_count = 0;
            cpp_type *character = cpp_new(l->arena, sizeof(*character));
            const cpp_type *const plain = cpp_scalar(l->f, "char");
            if (!character || !plain) return NULL;
            *character = *plain;
            character->is_const = true;
            s->result = cpp_pointer_to(l->f, character);
        }
        s->name = slot < what ? "~" : slot == what ? "what" : cpp_text(l->arena, "slot_%u", (unsigned)slot);
        return s->result ? s : NULL;
    }
    if (use->index == CPP_NONE) {
        s->name = cpp_text(l->arena, "slot_%u", (unsigned)slot);
        return s;
    }
    if (known_slot(l, use->index, slot, &k)) {
        if (k.role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR) s->destructor = true;
        else if (k.role == XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR) *(l->p->itanium ? &s->deleting : &s->destructor) = true;
        else if (k.role == XXDECOMPILER_CPP_ROLE_MEMBER || k.role == XXDECOMPILER_CPP_ROLE_SCOPED) {
            s->stated = cpp_plain_name(k.member) && (use->last == NULL || strcmp(k.member, use->last));
            s->is_const = k.is_const;
            /* Two of one name are overloads: a compiler may order them anew. */
            const xxdecompiler_cpp_table *t = family_table(l, use->index);
            for (size_t i = 0; s->stated && t && i < t->slot_count && i < SLOTS; ++i) {
                xxdecompiler_cpp_known o;
                if (i != slot && t->slots[i] && cpp_known_of(l, t->slots[i], NULL, &o) && o.member && !strcmp(o.member, k.member)) s->stated = false;
            }
            for (const cpp_class_use *o = l->uses; o; o = o->next)
                if (!strcmp(o->name, k.member)) s->stated = false;
            if (k.has_parameters && !mixed(l, &k) && !k.result_in_memory) {
                s->stated_count = k.parameter_count;
                s->parameter_count = k.parameter_count;
                s->parameters = cpp_new(l->arena, (k.parameter_count + 1) * sizeof(*s->parameters));
                if (!s->parameters) return NULL;
                for (size_t i = 0; i < k.parameter_count; ++i) s->parameters[i] = cpp_letter_type(l->f, k.parameters[i].letter);
            }
            if (s->stated) s->name = cpp_text(l->arena, "%s", k.member);
        }
    } else if (!l->p->itanium && slot < 64) {
        const xxdecompiler_cpp_table *t = family_table(l, use->index);
        const cpp_life *life = t ? cpp_life_of(l, t->slots[slot]) : NULL;
        s->destructor = life && life->role == XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR;
    }
    if (s->destructor || s->deleting) s->name = "~";
    if (!s->name) s->name = second_part(l, use->index) ? cpp_text(l->arena, "%s_slot_%u", use->last, (unsigned)slot) : cpp_text(l->arena, "slot_%u", (unsigned)slot);
    return s->name ? s : NULL;
}
cpp_slot *cpp_slot_of(cpp_lifter *l, cpp_class_use *use, size_t slot)
{
    if (slot >= use->slot_count) return NULL;
    if (use->index != CPP_NONE)
        for (size_t base; !use->header && (base = cpp_primary_base(l, use->index)) != CPP_NONE && cpp_slot_count(l, base) > slot;)
            if ((use = cpp_use_class(l, base)) == NULL) return NULL;
    cpp_slot *s = describe_slot(l, use, slot);
    if (!s || !s->stated || use->index == CPP_NONE) return s;
    /* Itanium: a function that overrides one of a later base has a place of
     * its own, too. Both are one function to C++. */
    const xxdecompiler_cpp_class *k = l->p->classes + use->index;
    for (size_t i = 0; i < k->base_count; ++i) {
        cpp_class_use *b = k->bases[i].is_virtual || k->bases[i].offset ? cpp_use_class(l, k->bases[i].type) : NULL;
        for (size_t j = 0; b && j < b->slot_count; ++j) {
            cpp_slot *o = cpp_slot_of(l, b, j);
            if (o && o->stated && !strcmp(o->name, s->name)) return o;
        }
    }
    return s;
}
/* Of two types a place is used with, the one that holds both. */
static const cpp_type *joined(const cpp_lifter *l, const cpp_type *a, const cpp_type *b, bool result)
{
    if (!a || !b || cpp_same_type(a, b)) return a ? a : b;
    if (result && a->kind == CPP_VOID) return b;
    if (result && b->kind == CPP_VOID) return a;
    const bool real = a->kind == CPP_REAL || b->kind == CPP_REAL;
    if (real) return NULL;
    if (a->size != b->size) return l->pointer == 4 && !result && a->size + b->size > 8 ? NULL : a->size > b->size ? a : b;
    return cpp_is_pointer(a) ? b : a;
}
bool cpp_slot_says(cpp_lifter *l, cpp_slot *s, const cpp_type *result, const cpp_type **parameters, size_t count)
{
    if (s->conflict) return false;
    if (s->used) {
        const cpp_type *r = joined(l, s->result, result, true);
        bool good = r != NULL && s->parameter_count == count;
        for (size_t i = 0; good && i < count; ++i) good = joined(l, s->parameters[i], parameters[i], false) != NULL;
        if (!good || (l->frozen && result->kind != CPP_VOID && s->result->kind == CPP_VOID)) {
            if (!l->frozen) s->conflict = true;
            return false;
        }
        if (l->frozen) return true;
        s->result = r;
        for (size_t i = 0; i < count; ++i) s->parameters[i] = joined(l, s->parameters[i], parameters[i], false);
        return true;
    }
    if (l->frozen) return false;
    s->used = true;
    s->result = result;
    s->parameter_count = count;
    s->parameters = cpp_new(l->arena, (count + 1) * sizeof(*s->parameters));
    if (!s->parameters) return false;
    if (count) memcpy((void *)s->parameters, (const void *)parameters, count * sizeof(*parameters));
    return true;
}
bool cpp_slot_owner(cpp_lifter *l, uint64_t address, size_t *type, size_t *slot, int64_t *delta)
{
    xxdecompiler_cpp_known k;
    size_t best = CPP_NONE, place = 0;
    int64_t away = 0;
    if (!address || (cpp_known_of(l, address, NULL, &k) && (k.role == XXDECOMPILER_CPP_ROLE_PURE_VIRTUAL || k.role == XXDECOMPILER_CPP_ROLE_THUNK))) return false;
    for (unsigned pass = 0; pass < 2 && best == CPP_NONE; ++pass) { /* First the tables of whole objects, then those of their parts. */
        for (size_t c = 0; c < l->p->class_count; ++c)
            for (size_t t = 0; t < l->p->classes[c].table_count; ++t) {
                const xxdecompiler_cpp_table *w = l->p->classes[c].tables + t;
                int64_t offset;
                if ((w->offset != 0) != (pass != 0)) continue;
                for (size_t i = 0; i < w->slot_count; ++i) {
                    if (w->slots[i] != address) continue;
                    if (best == CPP_NONE) best = c, place = i, away = w->offset;
                    else if (place != i) return false; /* One body for two functions. */
                    else if (cpp_base_at(l, best, c, &offset) && !offset) best = c;
                    else if (!cpp_base_at(l, c, best, &offset) || offset) return false;
                }
            }
    }
    if (best == CPP_NONE || bases_of(l, best) == BAD_BASES || (away && (l->p->itanium || cpp_has_virtual_base(l, best)))) return false;
    /* A base that no object is made of has no table; the function may be its. */
    for (size_t b = away ? cpp_part_at(l, best, away) : cpp_primary_base(l, best); b != CPP_NONE && cpp_slot_count(l, b) > place; b = cpp_primary_base(l, b))
        if (!cpp_table_of(l, b, 0)) return false;
    for (size_t c = 0; !away && c < l->p->class_count; ++c) /* The parts must agree. */
        for (size_t t = 0; t < l->p->classes[c].table_count; ++t) {
            const xxdecompiler_cpp_table *w = l->p->classes[c].tables + t;
            for (size_t i = 0; w->offset && i < w->slot_count; ++i) {
                int64_t offset;
                if (w->slots[i] != address) continue;
                if (i != place) return false;
                const size_t part = cpp_part_at(l, c, w->offset);
                /* Where a virtual base is, its class's tables do not say. */
                if (part == CPP_NONE && cpp_has_virtual_base(l, c)) continue;
                if (part == CPP_NONE || !cpp_base_at(l, part, best, &offset) || offset) return false;
            }
        }
    *type = best;
    *slot = place;
    *delta = away;
    return true;
}
/* The same where the function's name states its class. */
bool cpp_slot_of_named(const cpp_lifter *l, uint64_t address, size_t type, size_t *slot)
{
    bool found = false;
    if (!address || bases_of(l, type) == BAD_BASES) return false;
    for (size_t c = 0; c < l->p->class_count; ++c) {
        int64_t offset;
        const xxdecompiler_cpp_table *t = cpp_base_at(l, c, type, &offset) ? cpp_table_of(l, c, offset) : NULL;
        for (size_t i = 0; t && i < t->slot_count; ++i) {
            if (t->slots[i] != address) continue;
            if (found && *slot != i) return false;
            found = true;
            *slot = i;
        }
    }
    return found;
}
uint64_t cpp_class_size(cpp_lifter *l, size_t type)
{
    cpp_class_use *use = cpp_use_class(l, type);
    const xxdecompiler_cpp_table *t = cpp_table_of(l, type, 0);
    /* A deleting destructor frees the complete object, not the fixed part
     * that the layout pass can account for before the virtual bases. */
    if (!use || use->size || use->sizing || !t || cpp_has_virtual_base(l, type)) return use ? use->size : 0;
    use->sizing = true;
    for (size_t i = 0; i < t->slot_count && i < 64; ++i) {
        const cpp_slot *s = cpp_slot_of(l, use, i);
        const cpp_life *life = s && (l->p->itanium ? s->deleting : s->destructor) ? cpp_life_of(l, t->slots[i]) : NULL;
        if (!life || !life->size) continue;
        use->size = life->size;
        use->why = "its deleting destructor frees so much";
        break;
    }
    return use->size;
}

/* ---- Members ------------------------------------------------------------- */
const cpp_type *cpp_letter_type(const cpp_function *f, char letter)
{
    switch (letter) {
        case 'B': return cpp_scalar(f, "uint8_t");
        case 'b': return cpp_scalar(f, "int8_t");
        case 'H': return cpp_scalar(f, "uint16_t");
        case 'h': return cpp_scalar(f, "int16_t");
        case 'w': return cpp_scalar(f, "wchar_t");
        case 'u': return cpp_scalar(f, "uint32_t");
        case 'i': return cpp_scalar(f, "int32_t");
        case 'q': return cpp_scalar(f, "int64_t");
        case 'Q': return cpp_scalar(f, "uint64_t");
        case 'l':
        case 'n': return cpp_scalar(f, "ptrdiff_t");
        case 'L':
        case 'z': return cpp_scalar(f, "size_t");
        case 'f': return cpp_scalar(f, "float");
        case 'd': return cpp_scalar(f, "double");
        default: return cpp_pointer_to(f, cpp_scalar(f, "void"));
    }
}
cpp_method *cpp_add_method(cpp_lifter *l, cpp_class_use *use, xxdecompiler_cpp_role role, uint64_t address, const char *name, const cpp_type *result, const cpp_type **parameters, size_t count)
{
    cpp_method **at = &use->methods, *m;
    for (; *at; at = &(*at)->next) {
        m = *at;
        if (m->role != role) continue;
        if (role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR) return m;
        if (m->address == address && m->parameter_count == count) return m;
        if (strcmp(m->name, name) || m->parameter_count != count) continue;
        bool same = true;
        for (size_t i = 0; same && i < count; ++i) same = cpp_same_type(m->parameters[i], parameters[i]);
        if (same) return NULL; /* Another function the declaration would not tell apart. */
    }
    if (l->frozen || (*at = m = cpp_new(l->arena, sizeof(*m))) == NULL) return NULL;
    m->role = role;
    m->address = address;
    m->name = name;
    m->slot = CPP_NONE;
    m->result = result;
    m->parameters = parameters;
    m->parameter_count = count;
    use->complete = true;
    return m;
}

/* ---- Fields -------------------------------------------------------------- */
static bool holds(const cpp_type *a, const cpp_type *b) { return a->size == b->size && (a->kind == CPP_REAL) == (b->kind == CPP_REAL); }
static cpp_class_use *field_owner(cpp_lifter *l, cpp_class_use *use, int64_t *offset, unsigned size)
{
    for (unsigned depth = 0; use && depth < DEEP; ++depth) {
        if (use->index == CPP_NONE) return use->slots && *offset < (int64_t)l->pointer ? NULL : use;
        const xxdecompiler_cpp_class *k = l->p->classes + use->index;
        size_t in = CPP_NONE, after = CPP_NONE;
        const int bases = bases_of(l, use->index);
        if (bases == BAD_BASES || (bases == VIRTUAL_BASES && !search_virtual(l, use->index, *offset, 0, size, NULL))) return NULL;
        for (size_t t = 0; t < k->table_count; ++t) {
            const int64_t at = k->tables[t].offset;
            if (*offset + size <= at) continue;
            if (*offset < at + (int64_t)l->pointer || (bases == VIRTUAL_BASES && at && cpp_part_at(l, use->index, at) == CPP_NONE)) return NULL;
        }
        if (cpp_slot_count(l, use->index) && *offset < (int64_t)l->pointer) return NULL;
        for (size_t i = 0; i < k->base_count; ++i) {
            if (k->bases[i].is_virtual) continue;
            if (k->bases[i].offset <= *offset) in = i;
            else if (after == CPP_NONE) after = i;
        }
        if (in == CPP_NONE) return use;
        const int64_t start = k->bases[in].offset, end = after == CPP_NONE ? INT64_MAX : k->bases[after].offset;
        if (*offset + (int64_t)size > end) return NULL;
        if (after == CPP_NONE) {
            /* Behind the last base: the class's own, or still the base's. */
            const uint64_t room = cpp_class_size(l, k->bases[in].type);
            if (!room) {
                use->base_unsure = true;
                return use;
            }
            if (*offset >= start + (int64_t)room) return use;
            /* Data of the base reaches into the last of its aligned units, else its size would be smaller.
               Behind a table pointer a unit of 8 needs 16 bytes at least. */
            uint64_t unit = 8;
            if (l->pointer == 4 && (room % 8 || (room < 16 && cpp_slot_count(l, k->bases[in].type)))) unit = 4;
            if (l->p->itanium && *offset > start + (int64_t)room - (int64_t)unit) {
                use->base_unsure = true; /* A derived class may use what the base only pads. */
                return use;
            }
        }
        *offset -= start;
        use = cpp_use_class(l, k->bases[in].type);
    }
    return NULL;
}
cpp_field *cpp_field_at(cpp_lifter *l, cpp_class_use *use, int64_t offset, const cpp_type *type, cpp_class_use **owner)
{
    cpp_field **at, *f;
    if (use->library) {
        *owner = use;
        return type ? cpp_library_field(use, offset, type) : NULL;
    }
    if (!type || !type->size || type->size > 8 || offset < 0 || offset > 0xfffff || offset % type->size || (type->kind != CPP_INTEGER && type->kind != CPP_BOOL && type->kind != CPP_REAL && type->kind != CPP_POINTER))
        return NULL;
    if ((use = field_owner(l, use, &offset, type->size)) == NULL || use->header || (use->size && (uint64_t)offset + type->size > use->size)) return NULL;
    *owner = use;
    for (at = &use->fields; *at; at = &(*at)->next) {
        f = *at;
        if (f->offset != offset || !holds(f->type, type)) continue;
        if (!l->frozen) ++f->count;
        return !l->frozen || f->chosen ? f : NULL;
    }
    if (l->frozen || (*at = f = cpp_new(l->arena, sizeof(*f))) == NULL) return NULL;
    f->offset = offset;
    f->type = type->kind == CPP_POINTER ? cpp_scalar(l->f, l->pointer == 4 ? "uint32_t" : "uint64_t") : type;
    f->count = 1;
    f->name = cpp_text(l->arena, "field_%llx", (unsigned long long)offset);
    use->complete = true;
    return f;
}
void cpp_settle_fields(cpp_lifter *l)
{
    for (cpp_class_use *use = l->uses; use; use = use->next)
        for (;;) {
            cpp_field *best = NULL;
            for (cpp_field *f = use->fields; f; f = f->next) {
                bool open = !f->chosen;
                for (const cpp_field *o = use->fields; open && o; o = o->next)
                    if (o->chosen && o->offset < f->offset + (int64_t)f->type->size && f->offset < o->offset + (int64_t)o->type->size) open = false;
                if (open && (!best || f->count > best->count)) best = f;
            }
            if (!best) break;
            best->chosen = true;
        }
}
