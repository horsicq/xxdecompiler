/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_cpp_library.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

typedef enum family { STRING, OLD_STRING, VECTOR, VECTOR_BOOL, UNIQUE_PTR, SHARED_PTR, COUNTERS, MAP, MAP_NODE, LIST, LIST_NODE, HASH, FUNCTION, STRING_VIEW, OPTIONAL } family;
typedef enum library { MICROSOFT, MICROSOFT_DEBUG, LIBSTDCXX, LIBCXX, LIBCXX_APPLE } library;

/* ---- Layouts --------------------------------------------------------------- */
typedef struct row {
    char kind; /* 'c' a class, 'm' its member, 's' the other name of the last one. */
    family of;
    library in;
    const char *name, *what;
    int words, bytes;
    char width;
} row;
static const row rows[] = {
#define XDL_CLASS(family, library, words, bytes) {'c', family, library, #family, NULL, words, bytes, 0},
#define XDL_MEMBER(name, words, bytes, width, path, what) {'m', STRING, MICROSOFT, name, what, words, bytes, width},
#define XDL_SHORT(name) {'s', STRING, MICROSOFT, name, NULL, 0, 0, 0},
#include "xxdecompiler_cpp_library.def"
#undef XDL_CLASS
#undef XDL_MEMBER
#undef XDL_SHORT
};
enum { ROWS = sizeof(rows) / sizeof(*rows) };
struct cpp_library_class {
    family of;
    library in;
    const char *element;    /* "int"; NULL: not known. */
    unsigned element_size;  /* 0: not known. */
    const char *title;      /* "std::vector<int>" */
};
static size_t row_of(family of, library in)
{
    for (size_t i = 0; i < ROWS; ++i)
        if (rows[i].kind == 'c' && rows[i].of == of && rows[i].in == in) return i;
    /* What Apple's AArch64 does not do in its own way. */
    return in == LIBCXX_APPLE ? row_of(of, LIBCXX) : SIZE_MAX;
}
static bool is_name(const char *name, const char *list)
{
    const size_t n = strlen(name);
    for (const char *p = list; (p = strstr(p, name)) != NULL; p += n)
        if ((p == list || p[-1] == ' ') && (!p[n] || p[n] == ' ')) return true;
    return false;
}

/* ---- Names ----------------------------------------------------------------- */
/* 0: not known, or not the same everywhere. */
static unsigned scalar_size(const cpp_lifter *l, const char *text)
{
    static const struct {
        const char *name;
        unsigned size;
    } sizes[] = {{"bool", 1}, {"char", 1}, {"signed char", 1}, {"unsigned char", 1}, {"char8_t", 1}, {"short", 2}, {"unsigned short", 2}, {"char16_t", 2}, {"int", 4}, {"unsigned int", 4},
                 {"char32_t", 4}, {"long long", 8}, {"unsigned long long", 8}, {"__int64", 8}, {"unsigned __int64", 8}, {"float", 4}, {"double", 8}};
    if (!text) return 0;
    for (size_t i = 0; i < sizeof(sizes) / sizeof(*sizes); ++i)
        if (!strcmp(sizes[i].name, text)) return sizes[i].size;
    if (!l->p->itanium && (!strcmp(text, "long") || !strcmp(text, "unsigned long"))) return 4;
    if (!l->p->itanium && !strcmp(text, "wchar_t")) return 2;
    const size_t n = strlen(text);
    return n > 1 && text[n - 1] == '*' && !strstr(text, "::*") ? l->pointer : 0;
}
static const char *trimmed(cpp_lifter *l, const char *from, const char *to)
{
    while (from < to && *from == ' ') ++from;
    while (to > from && to[-1] == ' ') --to;
    return cpp_text(l->arena, "%.*s", (int)(to - from), from);
}
/* The arguments of "name<a, b>"; 0: it is no template with all of its text in the brackets. */
static size_t arguments_of(cpp_lifter *l, const char *text, const char **found, size_t room)
{
    const char *p = strchr(text, '<'), *start;
    unsigned depth = 0;
    size_t count = 0;
    if (!p) return 0;
    for (start = ++p;; ++p) {
        if (!*p) return 0;
        if (*p == '<' || *p == '(' || *p == '[' || *p == '{') ++depth;
        else if (depth && (*p == '>' || *p == ')' || *p == ']' || *p == '}')) --depth;
        else if (!depth && (*p == ',' || *p == '>')) {
            if (count == room || p == start || (found[count++] = trimmed(l, start, p)) == NULL) return 0;
            start = p + 1;
            if (*p == '>') return p[1] ? 0 : count;
        }
    }
}
/* What an identifier can be of the text. */
static char *identifier(cpp_lifter *l, const char *text)
{
    char *name = cpp_text(l->arena, "%.120s", text), *o = name;
    if (!name) return NULL;
    for (const char *p = name; *p; ++p) {
        if (isalnum((unsigned char)*p) || *p == '_') *o++ = *p;
        else if (*p == '*' && o + 1 < p + 1) *o++ = 'p';
        else if (o > name && o[-1] != '_') *o++ = '_';
    }
    while (o > name && o[-1] == '_') --o;
    *o = 0;
    return name;
}
static const char *filled(cpp_lifter *l, const char *what, const char *element)
{
    const char *at = strchr(what, '$');
    if (!at) return what;
    size_t n = element ? strlen(element) : 1;
    if (element && n > 2 && !strcmp(element + n - 2, "[]")) n -= 2; /* unique_ptr<int[]> */
    return cpp_text(l->arena, "%.*s%.*s%s", (int)(at - what), what, (int)n, element ? element : "T", at + 1);
}
static cpp_class_use *made(cpp_lifter *l, family of, library in, const char *title, const char *element, unsigned element_size, const char *origin)
{
    static const char *const libraries[] = {"Microsoft's library", "Microsoft's library in its debug form", "libstdc++", "libc++", "libc++"};
    const size_t at = of == OPTIONAL ? 0 : row_of(of, in);
    cpp_class_use *use, **end = &l->uses;
    if (at == SIZE_MAX || !title) return NULL;
    for (; (use = *end) != NULL; end = &use->next)
        if (use->library && use->library->of == of && use->library->in == in && !strcmp(use->library->title, title)) return use;
    struct cpp_library_class *k = cpp_new(l->arena, sizeof(*k));
    if ((use = cpp_new(l->arena, sizeof(*use))) == NULL || !k) return NULL;
    *k = (struct cpp_library_class){of, in, element, element_size, title};
    use->library = k;
    use->index = CPP_NONE;
    use->name = identifier(l, title);
    for (bool again = use->name != NULL; again;) {
        again = false;
        for (const cpp_name *n = l->f->names; n && !again; n = n->next) again = !strcmp(n->text, use->name);
        for (const cpp_class_use *o = l->uses; o && !again; o = o->next) again = !strcmp(o->name, use->name);
        again = again || (l->f->name && !strcmp(l->f->name, use->name));
        if (again) use->name = cpp_text(l->arena, "%s_", use->name);
        again = again && use->name;
    }
    use->last = use->name;
    use->complete = use->laid = true;
    const char *word = l->pointer == 4 ? "uint32_t" : "uint64_t", *text = "", *nodes = "";
    uint64_t end_of = 0;
    cpp_field **field = &use->fields;
#define FIELD(name_, offset_, type_) \
    if ((*field = cpp_new(l->arena, sizeof(**field))) == NULL) return NULL; \
    (*field)->name = name_, (*field)->offset = (int64_t)(offset_), (*field)->type = cpp_scalar(l->f, type_), (*field)->chosen = true, field = &(*field)->next
#define PAD(to) \
    if ((uint64_t)(to) > end_of) text = cpp_text(l->arena, "%s    uint8_t unknown_%llx[%llu];\n", text, (unsigned long long)end_of, (unsigned long long)((uint64_t)(to) - end_of)), end_of = (uint64_t)(to)
    if (of == OPTIONAL) {
        const char *type = !strcmp(element, "float") ? "float" : !strcmp(element, "double") ? "double" : element_size == 1 ? "uint8_t" : element_size == 2 ? "uint16_t" : element_size == 4 ? "uint32_t" : "uint64_t";
        const char *value = in <= MICROSOFT_DEBUG ? "_Value" : in == LIBSTDCXX ? "_M_value" : "__val_", *engaged = in <= MICROSOFT_DEBUG ? "_Has_value" : in == LIBSTDCXX ? "_M_engaged" : "__engaged_";
        FIELD(value, 0, type);
        FIELD(engaged, element_size, "uint8_t");
        text = cpp_text(l->arena, "    %s %s; /* %s: the value, where there is one */\n    uint8_t %s; /* whether there is one */\n", type, value, element, engaged);
        end_of = element_size + 1;
        use->size = 2 * (uint64_t)element_size;
        PAD(use->size);
    } else {
        use->size = (uint64_t)(rows[at].words * (int)l->pointer + rows[at].bytes);
        for (size_t i = at + 1; text && i < ROWS && rows[i].kind != 'c'; ++i) {
            const row *r = rows + i;
            if (r->kind != 'm') continue;
            const uint64_t offset = (uint64_t)(r->words * (int)l->pointer + r->bytes);
            const char *type = r->width == '4' ? "uint32_t" : r->width == '1' ? "uint8_t" : r->width == 'f' ? "float" : word, *what = filled(l, r->what, element);
            PAD(offset);
            FIELD(r->name, offset, type);
            if (r->width == 't') {
                const unsigned letter = element_size == 2 ? 2 : element_size == 4 ? 4 : 1;
                text = cpp_text(l->arena, "%s    union {\n        %s %s; /* %s */\n        %s %s[%u]; /* a short text itself */\n    };\n", text, word, r->name, what, letter == 4 ? "uint32_t" : letter == 2 ? "uint16_t" : element_size ? "char" : "uint8_t",
                                rows[i + 1].name, 16 / letter);
                end_of = offset + 16;
            } else {
                text = cpp_text(l->arena, "%s    %s %s; /* %s */\n", text, type, r->name, what);
                end_of = offset + (r->width == '4' || r->width == 'f' ? 4 : r->width == '1' ? 1 : l->pointer);
            }
        }
        if (!text) return NULL;
        PAD(use->size);
        /* The nodes have no declaration of their own: their elements could not be told. */
        const size_t node = of == MAP ? row_of(MAP_NODE, in) : of == LIST ? row_of(LIST_NODE, in) : SIZE_MAX;
        for (size_t i = node + 1; node != SIZE_MAX && nodes && i < ROWS && rows[i].kind != 'c'; ++i)
            nodes = cpp_text(l->arena, "%s%s %s at %u", nodes, *nodes ? "," : ". A node has", rows[i].name, (unsigned)(rows[i].words * (int)l->pointer + rows[i].bytes));
        if (nodes && *nodes) nodes = cpp_text(l->arena, "%s, then its element", nodes);
    }
#undef FIELD
#undef PAD
    use->text = text;
    use->end = use->size;
    use->align = l->pointer;
    use->why = "the library's layout";
    use->note = cpp_text(l->arena, "%s of %s; %s%s%s", title, libraries[in], origin, element || strstr(title, "<T>") == NULL ? "" : ". What T is, is not stated", nodes ? nodes : "");
    if (!use->text || !use->note || !use->name) return NULL;
    return *end = use;
}
/* "std::vector<int>", as xxdemangle_short_name writes it: every argument that is
 * left is one the program chose itself. */
static const struct template_name {
    const char *name;
    family of;
    size_t arguments;
} templates[] = {{"vector", VECTOR, 1}, {"unique_ptr", UNIQUE_PTR, 1}, {"shared_ptr", SHARED_PTR, 1}, {"weak_ptr", SHARED_PTR, 1}, {"map", MAP, 2}, {"multimap", MAP, 2}, {"set", MAP, 1}, {"multiset", MAP, 1}, {"list", LIST, 1},
                 {"unordered_map", HASH, 2}, {"unordered_multimap", HASH, 2}, {"unordered_set", HASH, 1}, {"unordered_multiset", HASH, 1}, {"function", FUNCTION, 1}, {"optional", OPTIONAL, 1}};
static const struct text_name {
    const char *name, *element;
} texts[] = {{"string", "char"}, {"wstring", "wchar_t"}, {"u8string", "char8_t"}, {"u16string", "char16_t"}, {"u32string", "char32_t"}};
static cpp_class_use *of_text(cpp_lifter *l, library in, bool old, const char *brief, const char *origin)
{
    const char *found[4], *rest = brief + 5;
    if (strncmp(brief, "std::", 5)) return NULL;
    for (size_t i = 0; i < sizeof(texts) / sizeof(*texts); ++i) {
        const size_t n = strlen(texts[i].name);
        if (strncmp(rest, texts[i].name, n) || (rest[n] && strcmp(rest + n, "_view"))) continue;
        const bool view = rest[n] != 0;
        const unsigned size = !strcmp(texts[i].element, "wchar_t") ? 0 : scalar_size(l, texts[i].element);
        return made(l, view ? STRING_VIEW : old ? OLD_STRING : STRING, in, brief, texts[i].element, size ? size : !l->p->itanium ? 2 : 0, origin);
    }
    const size_t head = strcspn(rest, "<"), count = arguments_of(l, brief, found, 4);
    if (!count) return NULL;
    for (size_t i = 0; i < sizeof(templates) / sizeof(*templates); ++i) {
        const struct template_name *t = templates + i;
        if (strlen(t->name) != head || strncmp(t->name, rest, head) || t->arguments != count) continue;
        const unsigned size = scalar_size(l, found[0]);
        if (t->of == VECTOR && !strcmp(found[0], "bool")) return made(l, VECTOR_BOOL, in, brief, found[0], 0, origin);
        if (t->of == OPTIONAL && !size) return NULL;
        return made(l, t->of, in, brief, found[0], size, origin);
    }
    return NULL;
}
cpp_class_use *cpp_library_named(cpp_lifter *l, const char *full, const char *brief)
{
    library in;
    bool old = false;
    if (!full || !brief) return NULL;
    if (!l->p->itanium) {
        if (l->p->microsoft_library == XXDECOMPILER_CPP_MICROSOFT_UNKNOWN) return NULL;
        in = l->p->microsoft_library == XXDECOMPILER_CPP_MICROSOFT_DEBUG ? MICROSOFT_DEBUG : MICROSOFT;
        if (strstr(full, "std::__")) return NULL; /* Clang for Windows with a library of its own. */
    } else if (!strncmp(full, "std::__1::", 10) || !strncmp(full, "std::__ndk1::", 13)) in = l->p->returns_this ? LIBCXX_APPLE : LIBCXX;
    else {
        in = LIBSTDCXX;
        const bool marked = !strncmp(full, "std::__cxx11::", 14);
        old = !marked;
        /* A list without the mark is the old one, which has no size. */
        if (!strncmp(brief, "std::list<", 10) && !marked) return NULL;
    }
    return of_text(l, in, old, brief, "a name in the program says so");
}
/* "std::_Ref_count_obj2<Shape>": the counters a shared_ptr leads to. */
static bool counters_name(const char *brief)
{
    static const char *const names[] = {"std::_Ref_count_obj2<", "std::_Ref_count_obj<", "std::_Ref_count<", "std::_Ref_count_resource<", "std::_Ref_count_obj_alloc3<", "std::_Ref_count_resource_alloc<",
                                        "std::_Sp_counted_ptr_inplace<", "std::_Sp_counted_ptr<", "std::_Sp_counted_deleter<", "std::__shared_ptr_emplace<", "std::__shared_ptr_pointer<"};
    for (size_t i = 0; brief && i < sizeof(names) / sizeof(*names); ++i)
        if (!strncmp(brief, names[i], strlen(names[i]))) return true;
    return false;
}

/* ---- Fields ---------------------------------------------------------------- */
cpp_field *cpp_library_field(const cpp_class_use *use, int64_t offset, const cpp_type *type)
{
    for (cpp_field *f = use->fields; f; f = f->next)
        if (f->offset == offset && f->type->size == type->size && (f->type->kind == CPP_REAL) == (type->kind == CPP_REAL)) return f;
    return NULL;
}
cpp_field *cpp_library_wider(const cpp_class_use *use, int64_t offset, const cpp_type *type)
{
    if (!type || type->kind != CPP_INTEGER || type->size < 4) return NULL;
    for (cpp_field *f = use->fields; f; f = f->next)
        if (f->offset == offset && f->type->kind == CPP_INTEGER && f->type->size > type->size) return f;
    return NULL;
}

/* ---- What a condition is made of -------------------------------------------- */
enum { LOADS = 8, NUMBERS = 16, STEPS = 400, BODIES = 12, DEPTH = 3 };
typedef struct parts {
    const cpp_lifter *l;
    struct {
        const cpp_name *base;
        int64_t offset;
    } loads[LOADS];
    size_t load_count;
    uint64_t numbers[NUMBERS];
    size_t number_count;
    unsigned steps;
    bool early; /* What is read here, is read while the parameters have the caller's values. */
    bool other; /* Something else is read or called. */
} parts;
/* The one value of each variable that is set once, where it is set. */
static void note_value(cpp_name *v, const cpp_node *value)
{
    int64_t n;
    const cpp_node *x = value;
    while (x->kind == CPP_CAST) x = x->a;
    if (cpp_number_of(x, &n) && !n) {
        ++v->zeros;
        if (v->set_to) return;
    }
    v->set_to = value;
}
static void note_values(cpp_node *s)
{
    if (!s) return;
    if (s->kind == CPP_DECLARE && s->a) note_value(s->name, s->a);
    if (s->kind == CPP_ASSIGN && !s->op[1] && s->a->kind == CPP_NAME) note_value(s->a->name, s->b);
    note_values(s->a);
    note_values(s->b);
    note_values(s->c);
    note_values(s->d);
    for (size_t i = 0; i < s->count; ++i) note_values(s->items[i]);
}
static bool settled(const cpp_name *v) { return v->kind == CPP_LOCAL && v->writes == 1 && !v->addressed && v->set_to; }
static bool plain_value(const cpp_node *x) { return !x || (x->kind != CPP_ASSIGN && x->kind != CPP_CALL && plain_value(x->a) && plain_value(x->b) && plain_value(x->c) && plain_value(x->d)); }
static void note_start(cpp_node *body)
{
    for (size_t i = 0; body && i < body->count; ++i) {
        cpp_node *s = body->items[i];
        if (s->kind == CPP_COMMENT || s->kind == CPP_EMPTY || (s->kind == CPP_DECLARE && !s->a)) continue;
        cpp_name *v = NULL;
        const cpp_node *value = NULL;
        if (s->kind == CPP_DECLARE) v = s->name, value = s->a;
        else if (s->kind == CPP_EXPRESSION && s->a && s->a->kind == CPP_ASSIGN && !s->a->op[1] && s->a->a->kind == CPP_NAME) v = s->a->a->name, value = s->a->b;
        if (!v || v->kind != CPP_LOCAL || !plain_value(value)) return;
        v->early = true;
    }
}
/* The variable an address starts from, copies of it looked through. */
static const cpp_name *root(const cpp_lifter *l, const cpp_node *x, int64_t *offset)
{
    *offset = 0;
    for (unsigned i = 0; x && i < 16; ++i) {
        int64_t by;
        const cpp_node *base = cpp_split(l, x, &by);
        *offset += by;
        if (base->kind != CPP_NAME || base->name->kind == CPP_CALLEE) return NULL;
        if (!settled(base->name)) return base->name;
        const cpp_node *next = cpp_split(l, base->name->set_to, &by);
        if (next->kind != CPP_NAME || next->name->kind == CPP_CALLEE) return base->name;
        x = base->name->set_to;
    }
    return NULL;
}
/* The same for one that is otherwise only set to 0: "p = new ...; or none". */
static const cpp_name *root_or_none(const cpp_lifter *l, const cpp_node *x, int64_t *offset)
{
    const cpp_name *v = root(l, x, offset);
    int64_t more;
    if (!v || v->kind != CPP_LOCAL || v->addressed || !v->zeros || v->writes != v->zeros + 1 || !v->set_to) return v;
    const cpp_name *w = root(l, v->set_to, &more);
    *offset += w ? more : 0;
    return w ? w : v;
}
static bool holds_still(const cpp_name *v) { return v && !v->addressed && (v->kind == CPP_PARAMETER ? !v->writes : settled(v)); }
static void take_apart(parts *p, const cpp_node *x)
{
    int64_t value, offset;
    const cpp_node *base;
    if (!x || p->other) return;
    if (++p->steps > STEPS) {
        p->other = true;
        return;
    }
    if (cpp_number_of(x, &value)) {
        if (p->number_count < NUMBERS) p->numbers[p->number_count++] = p->l->pointer == 4 ? (uint32_t)value : (uint64_t)value;
        else p->other = true;
        return;
    }
    if (cpp_access(p->l, x, &base, &offset)) {
        int64_t more;
        const cpp_name *v = root(p->l, base, &more);
        if (!v || x->type->size != p->l->pointer || !(holds_still(v) || (p->early && v->kind == CPP_PARAMETER && !v->addressed))) {
            p->other = true;
            return;
        }
        offset += more;
        for (size_t i = 0; i < p->load_count; ++i)
            if (p->loads[i].base == v && p->loads[i].offset == offset) return;
        if (p->load_count == LOADS) p->other = true;
        else p->loads[p->load_count].base = v, p->loads[p->load_count++].offset = offset;
        return;
    }
    switch (x->kind) {
        case CPP_NAME:
            if (settled(x->name)) {
                const bool before = p->early;
                p->early = x->name->early;
                take_apart(p, x->name->set_to);
                p->early = before;
            }
            return;
        case CPP_CAST: take_apart(p, x->a); return;
        case CPP_BINARY:
            take_apart(p, x->a);
            take_apart(p, x->b);
            return;
        case CPP_UNARY:
            if (x->op[0] == '*' || x->op[0] == '&' || x->op[1]) p->other = true;
            else take_apart(p, x->a);
            return;
        default: p->other = true; return;
    }
}
/* The most elements the library lets a container of elements of any size have. */
static bool is_maximum(const cpp_lifter *l, uint64_t n)
{
    const uint64_t all = l->pointer == 4 ? UINT32_MAX : UINT64_MAX, half = all >> 1;
    if (n < all / 65536) return false;
    if (n <= half && half - n < 4096) return true; /* In bytes: as many whole elements as fit. */
    const uint64_t a = all / n, b = half / n;
    return (a && all / a == n) || (b && half / b == n);
}

/* ---- What the library throws ------------------------------------------------- */
typedef struct finding { /* A parameter of a function points to such an object. */
    struct finding *next;
    uint64_t address;
    size_t parameter;
    family of;
    unsigned letter; /* STRING: the size of a character, 0: not known. */
} finding;
typedef struct prover {
    cpp_lifter *l;
    unsigned bodies;
} prover;
static const cpp_function *body_of(prover *p, uint64_t address)
{
    cpp_lifter *l = p->l;
    if (!address || !l->p->library_body || p->bodies >= BODIES) return NULL;
    const char *text = l->p->library_body(l->p->context, address);
    if (!text || strlen(text) > 65536) return NULL;
    ++p->bodies;
    cpp_function *f = cpp_new(l->arena, sizeof(*f));
    if (!f || !cpp_read(f, l->arena, text, l->pointer)) return NULL;
    cpp_count_uses(f);
    note_values(f->body);
    note_start(f->body);
    return f;
}
static const cpp_node *call_of(const cpp_node *s)
{
    const cpp_node *x = s && (s->kind == CPP_EXPRESSION || s->kind == CPP_RETURN || s->kind == CPP_DECLARE) ? s->a : NULL;
    if (x && x->kind == CPP_ASSIGN && !x->op[1] && x->a->kind == CPP_NAME) x = x->b;
    while (x && x->kind == CPP_CAST) x = x->a;
    return x && x->kind == CPP_CALL && x->a->kind == CPP_NAME && x->a->name->kind == CPP_CALLEE ? x : NULL;
}
static bool leaves(const cpp_node *s) { return s && (s->kind == CPP_RETURN || s->kind == CPP_GOTO || (s->kind == CPP_BLOCK && s->count && leaves(s->items[s->count - 1]))); }
static const cpp_node *first_call(const cpp_node *s)
{
    if (!s) return NULL;
    if (s->kind != CPP_BLOCK) return call_of(s);
    for (size_t i = 0; i < s->count; ++i) {
        const cpp_node *x = s->items[i];
        if (x->kind == CPP_COMMENT || x->kind == CPP_EMPTY || (x->kind == CPP_DECLARE && !x->a)) continue;
        return x->kind == CPP_BLOCK ? first_call(x) : call_of(x);
    }
    return NULL;
}
/* The text of the std::length_error (or, with `range`, of the
 * std::out_of_range) that a call throws, or NULL. */
static const char *thrown(prover *p, const cpp_node *call, bool range, unsigned depth)
{
    cpp_lifter *l = p->l;
    if (!call || !l->p->throws || !l->p->text_at || depth > 2) return NULL;
    const cpp_name *callee = call->a->name;
    if (call->count) {
        int64_t at;
        const cpp_node *x = call->items[0];
        while (x->kind == CPP_CAST) x = x->a;
        if (cpp_number_of(x, &at)) return l->p->throws(l->p->context, callee->address, callee->text, range) ? l->p->text_at(l->p->context, l->pointer == 4 ? (uint32_t)at : (uint64_t)at) : NULL;
    }
    /* _Xlength(), which has the text in it. */
    const cpp_function *f = body_of(p, callee->address);
    return f ? thrown(p, first_call(f->body), range, depth + 1) : NULL;
}
static bool guard(prover *p, const cpp_node *condition, const char *text, finding *found, const cpp_name **object)
{
    const cpp_lifter *l = p->l;
    parts w = {0};
    w.l = l;
    take_apart(&w, condition);
    const int64_t word = l->pointer, proxy = !l->p->itanium && l->p->microsoft_library == XXDECOMPILER_CPP_MICROSOFT_DEBUG ? word : 0;
    if (w.other || !w.load_count) return false;
    bool limit = false;
    uint64_t largest = 0;
    for (size_t i = 0; i < w.number_count; ++i)
        if (is_maximum(l, w.numbers[i])) limit = true, largest = w.numbers[i];
    if (!limit) return false;
    const uint64_t half = l->pointer == 4 ? INT32_MAX : INT64_MAX;
    *object = w.loads[0].base;
    found->letter = 0;
    if (l->p->itanium ? !strncmp(text, "vector::_M_", 11) || !strcmp(text, "vector::reserve") : !strcmp(text, "vector too long")) {
        found->of = VECTOR;
        if (w.load_count != 2 || w.loads[1].base != *object) return false;
        const int64_t a = w.loads[0].offset, b = w.loads[1].offset;
        return (a == proxy && b == proxy + word) || (b == proxy && a == proxy + word);
    }
    if (w.load_count != 1) return false;
    const int64_t at = w.loads[0].offset;
    if (l->p->itanium ? !strncmp(text, "basic_string::", 14) : !strcmp(text, "string too long")) {
        found->of = STRING;
        if (!l->p->itanium) found->letter = largest == half ? 1 : largest == half - 1 ? 2 : 0;
        return at == (l->p->itanium ? word : proxy + 16);
    }
    if (l->p->itanium) return false;
    found->of = !strcmp(text, "list too long") ? LIST : !strcmp(text, "map/set too long") ? MAP : STRING;
    return found->of != STRING && at == proxy + word;
}
/* "vector::_M_range_check: __n (which is %zu) >= this->size() (which is %zu)": what it calls size() is one. */
static bool range_check(prover *p, const cpp_node *call, finding *found, const cpp_name **object)
{
    const cpp_lifter *l = p->l;
    if (!l->p->itanium || call->count < 3) return false;
    const char *text = thrown(p, call, true, 0);
    const bool vector = text && !strcmp(text, "vector::_M_range_check: __n (which is %zu) >= this->size() (which is %zu)");
    if (!vector && (!text || strcmp(text, "basic_string::at: __n (which is %zu) >= this->size() (which is %zu)"))) return false;
    parts w = {0};
    w.l = l;
    take_apart(&w, call->items[2]);
    if (w.other || !w.load_count) return false;
    *object = w.loads[0].base;
    found->of = vector ? VECTOR : STRING;
    found->letter = 0;
    if (!vector) return w.load_count == 1 && w.loads[0].offset == l->pointer;
    return w.load_count == 2 && w.loads[1].base == *object && w.loads[0].offset + w.loads[1].offset == l->pointer && (!w.loads[0].offset || !w.loads[1].offset);
}
typedef struct claims { /* For the function whose text is being written. */
    prover *p;
    const cpp_function *f;
    void (*say)(struct claims *c, const cpp_name *v, const finding *found);
    finding *list; /* For a callee: by its parameters. */
} claims;
static const finding *findings_of(prover *p, uint64_t address, unsigned depth);
static void search(claims *c, const cpp_node *s, unsigned depth)
{
    finding found = {0};
    const cpp_name *object;
    const char *text;
    if (!s) return;
    if (s->kind == CPP_IF)
        for (unsigned side = 0; side < 2; ++side) {
            const cpp_node *call = first_call(side ? s->c : s->b);
            if (call && (text = thrown(c->p, call, false, 0)) != NULL && guard(c->p, s->a, text, &found, &object)) c->say(c, object, &found);
        }
    for (size_t i = 0; s->kind == CPP_BLOCK && i + 1 < s->count; ++i) { /* "if (it fits) { ...; return; } throw" */
        const cpp_node *x = s->items[i], *call = x->kind == CPP_IF && !x->c && leaves(x->b) ? call_of(s->items[i + 1]) : NULL;
        if (call && (text = thrown(c->p, call, false, 0)) != NULL && guard(c->p, x->a, text, &found, &object)) c->say(c, object, &found);
    }
    if (s->kind == CPP_CALL && s->a->kind == CPP_NAME && s->a->name->kind == CPP_CALLEE) {
        if (range_check(c->p, s, &found, &object)) c->say(c, object, &found);
        bool may = false;
        for (size_t i = 0; i < s->count; ++i) {
            int64_t offset;
            const cpp_name *v = root(c->p->l, s->items[i], &offset);
            if (v && !offset && holds_still(v)) may = true;
        }
        for (const finding *g = may && depth < DEPTH ? findings_of(c->p, s->a->name->address, depth + 1) : NULL; g; g = g->next) {
            int64_t offset;
            const cpp_name *v = g->parameter < s->count ? root(c->p->l, s->items[g->parameter], &offset) : NULL;
            if (v && !offset && holds_still(v)) c->say(c, v, g);
        }
    }
    search(c, s->a, depth);
    search(c, s->b, depth);
    search(c, s->c, depth);
    search(c, s->d, depth);
    for (size_t i = 0; i < s->count; ++i) search(c, s->items[i], depth);
}
static void say_parameter(claims *c, const cpp_name *v, const finding *found)
{
    if (v->kind != CPP_PARAMETER) return;
    for (const finding *g = c->list; g; g = g->next)
        if (g->parameter == v->index && g->of == found->of) return;
    finding *g = cpp_new(c->p->l->arena, sizeof(*g));
    if (!g) return;
    *g = *found;
    g->parameter = v->index;
    g->next = c->list;
    c->list = g;
}
typedef struct seen_body {
    struct seen_body *next;
    uint64_t address;
    finding *list;
} seen_body;
/* What the function at an address proves of its own parameters. */
static const finding *findings_of(prover *p, uint64_t address, unsigned depth)
{
    cpp_lifter *l = p->l;
    seen_body *b = l->library_bodies;
    if (!address) return NULL;
    for (; b; b = b->next)
        if (b->address == address) return b->list;
    if ((b = cpp_new(l->arena, sizeof(*b))) == NULL) return NULL;
    b->address = address;
    b->next = l->library_bodies;
    l->library_bodies = b;
    const cpp_function *f = body_of(p, address);
    if (!f) return NULL;
    claims c = {p, f, say_parameter, NULL};
    search(&c, f->body, depth);
    return b->list = c.list;
}

/* ---- Proofs ------------------------------------------------------------------ */
/* What an own variable is; two proofs that disagree leave it without a name. */
static void claim(cpp_lifter *l, const cpp_name *const_v, cpp_class_use *use)
{
    cpp_name *v = (cpp_name *)const_v;
    if (!use || !holds_still(v) || !v->type || v->type->size != l->pointer || (v->type->kind != CPP_INTEGER && v->type->kind != CPP_POINTER) || (v->of && !v->claimed)) return;
    if (v->kind == CPP_PARAMETER && l->method) return; /* Its class declares it already. */
    if (v->claimed && v->of != use) {
        /* A type whose element is known says more than one whose is not. */
        if (v->of && v->of->library->of == use->library->of && !use->library->element) return;
        if (!v->of || v->of->library->of != use->library->of || v->of->library->element) use = NULL;
    }
    v->claimed = true;
    v->of = use;
}
static library default_library(const cpp_lifter *l)
{
    return l->p->itanium ? LIBSTDCXX : l->p->microsoft_library == XXDECOMPILER_CPP_MICROSOFT_DEBUG ? MICROSOFT_DEBUG : MICROSOFT;
}
static void say_own(claims *c, const cpp_name *v, const finding *found)
{
    cpp_lifter *l = c->p->l;
    const char *title = found->of == VECTOR ? "std::vector<T>" : found->of == LIST ? "std::list<T>" : found->of == MAP ? "std::map, multimap, set or multiset" : found->letter == 1 ? "std::string or u8string" :
                        found->letter == 2 ? "std::wstring or u16string" : "std::basic_string<T>";
    cpp_class_use *use = made(l, found->of, default_library(l), title, NULL, found->of == STRING ? found->letter : 0, "the library's own error stands behind the library's own condition on it");
    claim(l, v, use);
}
/* "*(uint64_t *)(v + offset) = value" anywhere in the text. */
typedef struct store {
    struct store *next;
    const cpp_name *v;
    int64_t offset;
    const cpp_node *value;
} store;
static void find_stores(cpp_lifter *l, const cpp_node *s, store **list)
{
    const cpp_node *base;
    int64_t offset, more;
    if (!s) return;
    if (s->kind == CPP_ASSIGN && !s->op[1] && cpp_access(l, s->a, &base, &offset) && s->a->type->size == l->pointer) {
        const cpp_name *v = root(l, base, &more);
        store *w = holds_still(v) ? cpp_new(l->arena, sizeof(*w)) : NULL;
        if (w) *w = (store){*list, v, offset + more, s->b}, *list = w;
    }
    find_stores(l, s->a, list);
    find_stores(l, s->b, list);
    find_stores(l, s->c, list);
    find_stores(l, s->d, list);
    for (size_t i = 0; i < s->count; ++i) find_stores(l, s->items[i], list);
}
static bool constant(const cpp_lifter *l, const cpp_node *x, uint64_t *value)
{
    int64_t n;
    for (unsigned i = 0; i < 16; ++i) {
        while (x->kind == CPP_CAST) x = x->a;
        if (x->kind != CPP_NAME || !settled(x->name)) break;
        x = x->name->set_to;
    }
    if (!cpp_number_of(x, &n)) return false;
    *value = l->pointer == 4 ? (uint32_t)n : (uint64_t)n;
    return true;
}
/* The short name of the class whose table is stored at the start of the object. */
static const char *table_name(cpp_lifter *l, const store *list, const cpp_name *v)
{
    const char *name = NULL;
    for (; list; list = list->next) {
        uint64_t address;
        int64_t part = 1;
        if (list->v != v || list->offset || !constant(l, list->value, &address)) continue;
        const size_t type = cpp_table_at(l, address, &part);
        if (type == CPP_NONE || part || !l->p->classes[type].brief) continue;
        if (name && strcmp(name, l->p->classes[type].brief)) return NULL;
        name = l->p->classes[type].brief;
    }
    return name;
}
static void prove_stores(cpp_lifter *l, const store *list)
{
    const library in = default_library(l);
    const char *found[16];
    for (const store *w = list; w; w = w->next) {
        uint64_t address;
        int64_t offset;
        if (!w->offset) {
            const char *name = table_name(l, list, w->v);
            const size_t count = counters_name(name) ? arguments_of(l, name, found, 16) : 0;
            if (count) claim(l, w->v, made(l, COUNTERS, in, name, NULL, 0, "its table is stored in it. It counts the owners of what a std::shared_ptr points to"));
            continue;
        }
        const cpp_name *x = root_or_none(l, w->value, &offset);
        if (w->offset == l->pointer && x && !offset && x != w->v && holds_still(x) && counters_name(table_name(l, list, x))) {
            /* The other half: the object. One that keeps a weak_ptr to itself is no shared_ptr. */
            const store *o = list;
            while (o && (o->v != w->v || o->offset)) o = o->next;
            if (o && root(l, o->value, &offset) != w->v) claim(l, w->v, made(l, SHARED_PTR, in, "std::shared_ptr<T>", NULL, 0, "the counters it leads to are made here"));
        }
        if (!l->p->itanium && w->offset == 5 * (int64_t)l->pointer + 16 && x && !offset) {
            const char *name = table_name(l, list, x);
            const size_t count = name && (!strncmp(name, "std::_Func_impl_no_alloc<", 25) || !strncmp(name, "std::_Func_impl<", 16)) ? arguments_of(l, name, found, 16) : 0;
            const size_t first = name && !strncmp(name, "std::_Func_impl<", 16) ? 2 : 1; /* That one names an allocator, too. */
            if (count > first) {
                const char *list_text = "";
                for (size_t i = first + 1; list_text && i < count; ++i) list_text = cpp_text(l->arena, "%s%s%s", list_text, *list_text ? ", " : "", found[i]);
                const char *signature = cpp_text(l->arena, "%s (%s)", found[first], list_text ? list_text : "");
                claim(l, w->v, made(l, FUNCTION, in, cpp_text(l->arena, "std::function<%s>", signature), signature, 0, cpp_text(l->arena, "the table of %s is stored in it", name)));
            }
        }
        if (l->p->itanium && w->offset == 3 * (int64_t)l->pointer && constant(l, w->value, &address)) {
            xxdecompiler_cpp_known k;
            const char *const handler = "std::_Function_handler<";
            if (cpp_known_of(l, address, NULL, &k) && k.one_meaning && k.class_brief && k.member && !strcmp(k.member, "_M_invoke") && !strncmp(k.class_brief, handler, strlen(handler)) && arguments_of(l, k.class_brief, found, 16) == 2)
                claim(l, w->v, made(l, FUNCTION, in, cpp_text(l->arena, "std::function<%s>", found[0]), found[0], 0, "the function that calls it bears its name"));
        }
    }
}
/* A member function of such a class is called with the variable as `this`. */
static void prove_calls(cpp_lifter *l, const cpp_node *s)
{
    /* Members that are not static and whose result never comes back in memory. */
    static const char members[] = "_M_realloc_insert _M_realloc_append _M_default_append _M_fill_insert _M_fill_assign _M_insert_aux _M_assign_aux _M_range_insert _M_create _M_append _M_assign _M_replace _M_replace_aux "
                                  "_M_mutate _M_dispose _M_construct _M_clear push_back pop_back resize reserve append assign clear swap __push_back_slow_path __emplace_back_slow_path __append __grow_by __grow_by_and_replace "
                                  "__assign_with_size __assign_external";
    int64_t offset;
    if (!s) return;
    if (s->kind == CPP_CALL && s->count && s->a->kind == CPP_NAME && s->a->name->kind == CPP_CALLEE) {
        xxdecompiler_cpp_known k;
        const cpp_name *v = root(l, s->items[0], &offset);
        /* The head of a tree stands behind the comparison of its container. */
        const cpp_name *tree = l->p->itanium && s->count == 4 ? root(l, s->items[3], &offset) : NULL;
        if (tree && offset == l->pointer && holds_still(tree) && cpp_known_of(l, s->a->name->address, s->a->name->text, &k) && k.text && !strncmp(k.text, "std::_Rb_tree_insert_and_rebalance(", 35))
            claim(l, tree, made(l, MAP, LIBSTDCXX, "std::map, multimap, set or multiset", NULL, 0, "its head is given to the library's function that adds a node"));
        v = root(l, s->items[0], &offset);
        /* Microsoft's linker makes one function of two equal ones: only a name of another file is sure. */
        if (v && !offset && holds_still(v) && cpp_known_of(l, s->a->name->address, s->a->name->text, &k) && k.one_meaning && k.class_brief && k.member && (l->p->itanium || k.imported) &&
            (k.role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR || k.role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR || ((k.role == XXDECOMPILER_CPP_ROLE_MEMBER || k.role == XXDECOMPILER_CPP_ROLE_SCOPED) && is_name(k.member, members))))
            claim(l, v, cpp_library_named(l, k.class_name, k.class_brief));
    }
    prove_calls(l, s->a);
    prove_calls(l, s->b);
    prove_calls(l, s->c);
    prove_calls(l, s->d);
    for (size_t i = 0; i < s->count; ++i) prove_calls(l, s->items[i]);
}
/* The object ends where the class does; what is used behind it belongs to a larger one. */
static void refuse_larger(cpp_lifter *l, const cpp_node *x)
{
    const cpp_node *base;
    int64_t offset, more;
    if (!x) return;
    if (cpp_access(l, x, &base, &offset)) {
        cpp_name *v = (cpp_name *)root(l, base, &more);
        offset += more;
        if (v && v->claimed && v->of && v->of->library->of != COUNTERS && (offset < 0 || (uint64_t)offset + x->type->size > v->of->size)) v->of = NULL;
    }
    refuse_larger(l, x->a);
    refuse_larger(l, x->b);
    refuse_larger(l, x->c);
    refuse_larger(l, x->d);
    for (size_t i = 0; i < x->count; ++i) refuse_larger(l, x->items[i]);
}
void cpp_library_start(cpp_lifter *l)
{
    note_values(l->f->body);
    note_start(l->f->body);
}
void cpp_library_prove(cpp_lifter *l)
{
    store *stores = NULL;
    prover p = {l, 0};
    if (!l->p->itanium && l->p->microsoft_library == XXDECOMPILER_CPP_MICROSOFT_UNKNOWN) return;
    prove_calls(l, l->f->body);
    find_stores(l, l->f->body, &stores);
    prove_stores(l, stores);
    /* libc++ keeps its functions' names; its texts prove nothing here. */
    if (!(l->p->itanium && l->p->returns_this)) {
        claims c = {&p, l->f, say_own, NULL};
        search(&c, l->f->body, 0);
    }
    refuse_larger(l, l->f->body);
}

/* ---- Operations --------------------------------------------------------------- */
/* The member of a proven object that an expression reads at this moment. */
static const cpp_field *read_member(cpp_lifter *l, const cpp_node *x, const cpp_name **object)
{
    const cpp_node *base;
    int64_t offset;
    for (unsigned i = 0; i < 8; ++i) {
        x = cpp_value_of(l, x);
        if (x->kind != CPP_CAST || !x->a->type || x->a->type->kind == CPP_REAL || x->type->kind == CPP_REAL || x->type->size < 4) break;
        x = x->a;
    }
    if (!cpp_access(l, x, &base, &offset) || base->kind != CPP_NAME || !base->name->of || !base->name->of->library) return NULL;
    *object = base->name;
    offset += base->name->delta;
    const cpp_field *f = cpp_library_field(base->name->of, offset, x->type);
    return f ? f : cpp_library_wider(base->name->of, offset, x->type);
}
static const char *const FIRST = "_Myfirst _M_start __begin_", *const LAST = "_Mylast _M_finish __end_", *const END = "_Myend _M_end_of_storage __cap_",
                  *const SIZE = "_Mysize _M_string_length _M_node_count _M_size _M_element_count _M_len __size_", *const COUNT = "_Rep _M_pi __cntrl_";
static const cpp_name *member(cpp_lifter *l, const cpp_node *x, const char *names, family of)
{
    const cpp_name *v;
    const cpp_field *f = read_member(l, x, &v);
    return f && v->of->library->of == of && is_name(f->name, names) ? v : NULL;
}
static const char *spoken(cpp_lifter *l, const cpp_name *v, const char *what)
{
    return cpp_text(l->arena, "/* %s%s%s */", v->text, v->is_reference ? "." : "->", what);
}
static const cpp_node *bare(cpp_lifter *l, const cpp_node *x)
{
    x = cpp_value_of(l, x);
    while (x->kind == CPP_CAST && x->type->kind == CPP_INTEGER && x->type->size >= 4) x = cpp_value_of(l, x->a);
    return x;
}
/* last - first, or end - first. */
static const cpp_name *difference(cpp_lifter *l, const cpp_node *x, bool *room)
{
    x = bare(l, x);
    if (x->kind != CPP_BINARY || strcmp(x->op, "-")) return NULL;
    const cpp_name *a = member(l, x->a, LAST, VECTOR), *b = member(l, x->b, FIRST, VECTOR);
    *room = !a;
    if (!a) a = member(l, x->a, END, VECTOR);
    return a && a == b ? a : NULL;
}
static const char *vector_size(cpp_lifter *l, const cpp_node *x)
{
    bool room;
    int64_t by;
    const cpp_name *v = difference(l, x, &room);
    uint64_t scale = 1;
    if (!v) {
        const cpp_node *y = bare(l, x);
        if (y->kind != CPP_BINARY || (strcmp(y->op, ">>") && strcmp(y->op, "/")) || !cpp_number_of(y->b, &by) || by <= 0 || (y->op[0] == '>' && by > 12) || (v = difference(l, y->a, &room)) == NULL) return NULL;
        scale = y->op[0] == '>' ? UINT64_C(1) << by : (uint64_t)by;
    }
    const char *what = room ? "capacity()" : "size()";
    const unsigned size = v->of->library->element_size;
    if (size && scale != size) return scale == 1 ? spoken(l, v, cpp_text(l->arena, "%s * %u, in bytes", what, size)) : NULL;
    if (size) return spoken(l, v, what);
    return spoken(l, v, scale == 1 ? cpp_text(l->arena, "%s in bytes", what) : cpp_text(l->arena, "%s, if an element has %u bytes", what, (unsigned)scale));
}
/* The shared_ptr whose number of owners an expression is. */
static const cpp_name *owners_of(cpp_lifter *l, const cpp_node *x)
{
    const cpp_node *base;
    int64_t offset;
    if ((x->kind != CPP_UNARY && x->kind != CPP_INDEX) || !cpp_access(l, x, &base, &offset) || x->type->size != 4 || offset != l->pointer || (l->p->itanium && l->p->returns_this)) return NULL;
    return member(l, base, COUNT, SHARED_PTR);
}
static const char *of_expression(cpp_lifter *l, const cpp_node *x);
static const char *comparison(cpp_lifter *l, const cpp_node *x)
{
    int64_t n;
    const cpp_name *v;
    if (!strcmp(x->op, "==") || !strcmp(x->op, "!="))
        for (unsigned side = 0; side < 2; ++side)
            if ((v = member(l, side ? x->b : x->a, FIRST, VECTOR)) != NULL && v == member(l, side ? x->a : x->b, LAST, VECTOR)) return spoken(l, v, "empty()");
    /* Where a text is: 15 characters fit into the object, or 7 wide ones. */
    if (!l->p->itanium && strchr("<>", x->op[0]) && x->op[0] && cpp_number_of(x->b, &n) && (v = member(l, x->a, "_Myres", STRING)) != NULL && v->of->library->element_size) {
        const int64_t most = 16 / v->of->library->element_size - 1;
        if ((!strcmp(x->op, ">") && n == most) || (!strcmp(x->op, "<=") && n == most) || (!strcmp(x->op, "<") && n == most + 1) || (!strcmp(x->op, ">=") && n == most + 1)) return spoken(l, v, "data(): the text is in the object itself or where _Ptr points");
    }
    return NULL;
}
static const char *of_expression(cpp_lifter *l, const cpp_node *x)
{
    static const family sized[] = {STRING, MAP, LIST, HASH, STRING_VIEW, VECTOR_BOOL};
    const char *text = NULL;
    const cpp_name *v;
    if (!x) return NULL;
    if (x->kind == CPP_ASSIGN) { /* What it sets is no reading. */
        if ((text = of_expression(l, x->b)) != NULL || x->a->kind == CPP_NAME) return text;
        return of_expression(l, x->a->a);
    }
    if (x->kind == CPP_BINARY && ((text = vector_size(l, x)) != NULL || (text = comparison(l, x)) != NULL)) return text;
    if (x->kind == CPP_UNARY || x->kind == CPP_INDEX) {
        const cpp_node *base;
        int64_t offset;
        const cpp_field *f = cpp_access(l, x, &base, &offset) ? read_member(l, x, &v) : NULL;
        if (f) {
            const struct cpp_library_class *k = v->of->library;
            /* A short text of libc++ has its length elsewhere. */
            for (size_t i = 0; i < sizeof(sized) / sizeof(*sized); ++i)
                if (k->of == sized[i] && is_name(f->name, SIZE) && !(k->of == STRING && k->in >= LIBCXX)) return spoken(l, v, "size()");
            if (k->of == OPTIONAL && is_name(f->name, "_Has_value _M_engaged __engaged_")) return spoken(l, v, "has_value()");
            return NULL;
        }
        if ((v = owners_of(l, x)) != NULL) return spoken(l, v, "use_count()");
    }
    if ((text = of_expression(l, x->a)) != NULL || (text = of_expression(l, x->b)) != NULL || (text = of_expression(l, x->c)) != NULL) return text;
    for (size_t i = 0; i < x->count && !text; ++i) text = of_expression(l, x->items[i]);
    return text;
}
/* The variable whose member `names` a statement sets, and what to. */
static const cpp_name *sets(cpp_lifter *l, const cpp_node *s, const char *names, family of, const cpp_node **to)
{
    const cpp_node *x = s->kind == CPP_EXPRESSION ? s->a : NULL;
    if (!x || x->kind != CPP_ASSIGN || x->op[1]) return NULL;
    *to = x->b;
    return x->a->kind == CPP_NAME ? NULL : member(l, x->a, names, of);
}
static bool moves_end(cpp_lifter *l, const cpp_node *s, const cpp_name *v)
{
    const cpp_node *to = NULL;
    if (!s || !v) return false;
    if (s->kind == CPP_BLOCK) {
        for (size_t i = 0; i < s->count; ++i)
            if (moves_end(l, s->items[i], v)) return true;
        return false;
    }
    if (sets(l, s, LAST, VECTOR, &to) != v) return false;
    int64_t by;
    const cpp_node *base = cpp_split(l, cpp_value_of(l, to), &by);
    const unsigned size = v->of->library->element_size;
    return by > 0 && (!size || by == (int64_t)size) && member(l, base, LAST, VECTOR) == v;
}
static bool hands_over(cpp_lifter *l, const cpp_node *s, const cpp_name *v)
{
    if (!s) return false;
    if (s->kind == CPP_BLOCK) {
        for (size_t i = 0; i < s->count; ++i)
            if (hands_over(l, s->items[i], v)) return true;
        return false;
    }
    const cpp_node *call = call_of(s);
    int64_t offset;
    const cpp_node *base = call && call->count ? cpp_split(l, call->items[0], &offset) : NULL;
    return base && base->kind == CPP_NAME && base->name == v && !offset;
}
/* One more owner, or one less: an atomic operation on the counter behind a shared_ptr. */
static const char *owners(cpp_lifter *l, const cpp_node *x)
{
    const char *text = NULL;
    if (!x) return NULL;
    if (x->kind == CPP_CALL && x->a->kind == CPP_VERBATIM && x->count) {
        const char *name = x->a->text;
        int64_t offset, by = 0;
        const cpp_node *base = cpp_split(l, x->items[0], &offset);
        const cpp_name *v = member(l, base, COUNT, SHARED_PTR);
        const bool more = strstr(name, "Increment") != NULL, less = strstr(name, "Decrement") != NULL;
        const bool adds = (strstr(name, "ExchangeAdd") || strstr(name, "fetch_and_add") || strstr(name, "fetch_add") || strstr(name, "add_and_fetch")) && x->count >= 2 && cpp_number_of(x->items[1], &by);
        by = (int32_t)by;
        if (v && offset == l->pointer && (more || (adds && by == 1))) return cpp_text(l->arena, "/* one more owner of what %s owns */", v->text);
        if (v && offset == l->pointer && (less || (adds && by == -1))) return cpp_text(l->arena, "/* one owner less of what %s owns */", v->text);
    }
    if ((text = owners(l, x->a)) != NULL || (text = owners(l, x->b)) != NULL || (text = owners(l, x->c)) != NULL) return text;
    for (size_t i = 0; i < x->count && !text; ++i) text = owners(l, x->items[i]);
    return text;
}
const char *cpp_library_remark(cpp_lifter *l, const cpp_node *s)
{
    static const family counted[] = {STRING, MAP, LIST, HASH};
    const cpp_node *to;
    const cpp_name *v;
    const char *text;
    bool any = false;
    for (const cpp_class_use *use = l->uses; use && !any; use = use->next) any = use->library != NULL;
    if (!any || s->kind < CPP_DECLARE || s->kind == CPP_BLOCK || s->kind == CPP_COMMENT || s->kind == CPP_FOR || s->kind == CPP_DO || s->kind == CPP_WHILE || s->kind == CPP_CASE) return NULL;
    if (s->kind == CPP_IF && s->a->kind == CPP_BINARY && (!strcmp(s->a->op, "==") || !strcmp(s->a->op, "!=")) && s->c) {
        const cpp_node *full = s->a->op[0] == '=' ? s->b : s->c, *fits = s->a->op[0] == '=' ? s->c : s->b;
        for (unsigned side = 0; side < 2; ++side)
            if ((v = member(l, side ? s->a->b : s->a->a, LAST, VECTOR)) != NULL && v == member(l, side ? s->a->a : s->a->b, END, VECTOR) && moves_end(l, fits, v) && hands_over(l, full, v))
                return spoken(l, v, "push_back(...) or emplace_back(...)");
    }
    for (size_t i = 0; i < sizeof(counted) / sizeof(*counted); ++i) {
        int64_t by;
        if ((v = sets(l, s, SIZE, counted[i], &to)) == NULL) continue;
        const cpp_node *x = cpp_value_of(l, to), *base = cpp_split(l, x, &by);
        if (member(l, base, SIZE, counted[i]) != v) break;
        return by == 1 || by == -1 ? cpp_text(l->arena, "/* %s has one %s %s */", v->text, counted[i] == STRING ? "character" : "element", by > 0 ? "more" : "less") : NULL;
    }
    if ((v = sets(l, s, LAST, VECTOR, &to)) != NULL) {
        int64_t by;
        const cpp_node *x = cpp_value_of(l, to);
        if (member(l, to, FIRST, VECTOR) == v) return spoken(l, v, "clear()");
        const cpp_node *base = cpp_split(l, x, &by);
        const unsigned size = v->of->library->element_size;
        if (by < 0 && by >= -4096 && member(l, base, LAST, VECTOR) == v && (!size || by == -(int64_t)size))
            return spoken(l, v, size ? "pop_back()" : cpp_text(l->arena, "pop_back(), if an element has %u bytes", (unsigned)-by));
    }
    if ((text = owners(l, s->a)) != NULL) return text;
    /* The same without an atomic operation, where the program has one thread. */
    if (s->kind == CPP_EXPRESSION && s->a && s->a->kind == CPP_ASSIGN && (v = owners_of(l, s->a->a)) != NULL) {
        int64_t by = 0;
        const char *op = s->a->op;
        if (!op[1]) {
            const cpp_node *x = cpp_value_of(l, s->a->b), *base = cpp_split(l, x, &by);
            if (owners_of(l, cpp_value_of(l, base)) != v) by = 0;
        } else if (!cpp_number_of(s->a->b, &by) || !strchr("+-", op[0])) by = 0;
        else if (op[0] == '-') by = -by;
        return by == 1 ? cpp_text(l->arena, "/* one more owner of what %s owns */", v->text) : by == -1 ? cpp_text(l->arena, "/* one owner less of what %s owns */", v->text) : NULL;
    }
    return of_expression(l, s->a);
}
