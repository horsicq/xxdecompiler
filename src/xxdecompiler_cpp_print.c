/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_cpp_lift.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- What C converts by itself and C++ does not ---------------------------- */
typedef struct legalizer {
    cpp_lifter *l;
    cpp_function *f;
} legalizer;
static const cpp_type *address_type(const cpp_function *f) { return cpp_scalar(f, "uintptr_t"); }
static cpp_node *fit(cpp_function *f, cpp_node *x, const cpp_type *to)
{
    if (!x || !to || to->kind == CPP_VOID || to->kind == CPP_ARRAY || to->kind == CPP_NAMED) return x;
    const cpp_type *from = x->type;
    int64_t value;
    if (to->kind == CPP_POINTER) {
        /* (void *)p of the right p. */
        if (x->kind == CPP_CAST && x->type->kind == CPP_POINTER && x->a->type && x->a->type->kind == CPP_POINTER && cpp_same_type(x->a->type, to)) return x->a;
        if (x->kind == CPP_NUMBER && cpp_number_of(x, &value) && !value) {
            cpp_node *n = cpp_node_new(f, CPP_VERBATIM, to);
            if (n) n->text = "nullptr";
            return n;
        }
        if (cpp_is_pointer(from)) {
            if (from->kind != CPP_FUNCTION && cpp_same_type(from->to, to->to)) return x;
            if (to->to->kind == CPP_VOID && from->to && from->to->kind != CPP_FUNCTION && !from->to->is_const && !from->to->is_volatile && from->kind != CPP_FUNCTION) return x;
        }
        return cpp_cast_to(f, to, x);
    }
    if (cpp_is_pointer(from) && to->kind == CPP_INTEGER) return cpp_cast_to(f, to, to->size == f->pointer ? x : cpp_cast_to(f, address_type(f), x));
    if (cpp_is_pointer(from) && to->kind == CPP_REAL) return cpp_cast_to(f, to, cpp_cast_to(f, address_type(f), x));
    return x;
}
static bool compares(const char *op) { return !strcmp(op, "==") || !strcmp(op, "!=") || !strcmp(op, "<") || !strcmp(op, ">") || !strcmp(op, "<=") || !strcmp(op, ">="); }
static bool legal(cpp_function *f, cpp_node **at)
{
    cpp_node *x = *at;
    if (!x) return true;
    if (!legal(f, &x->a) || !legal(f, &x->b) || !legal(f, &x->c) || !legal(f, &x->d)) return false;
    for (size_t i = 0; i < x->count; ++i)
        if (!legal(f, x->items + i)) return false;
    switch (x->kind) {
        case CPP_CAST:
            /* Casts between pointers and integers of their size change nothing: the last one says it all. */
            for (;;) {
                const cpp_node *y = x->a;
                if (y->kind != CPP_CAST || !x->type->size || x->type->size != f->pointer || y->type->size != f->pointer || !y->a->type || y->a->type->size != f->pointer || x->type->kind == CPP_REAL ||
                    y->type->kind == CPP_REAL || y->a->type->kind == CPP_REAL || y->a->type->kind == CPP_NAMED || y->a->type->kind == CPP_ARRAY)
                    break;
                x->a = y->a;
            }
            if (cpp_same_type(x->type, x->a->type)) *at = x->a;
            else if (cpp_is_pointer(x->a->type) && x->type->kind == CPP_INTEGER && x->type->size != f->pointer) x->a = cpp_cast_to(f, address_type(f), x->a);
            break;
        case CPP_ASSIGN:
            if (!x->op[1]) x->b = fit(f, x->b, x->a->type);
            else if (cpp_is_pointer(x->b->type)) x->b = cpp_cast_to(f, address_type(f), x->b);
            break;
        case CPP_BINARY:
            if (x->op[0] == '+' && !x->op[1] && x->b->kind == CPP_NUMBER && !x->b->value && x->b->type->kind == CPP_INTEGER && x->type && cpp_same_type(x->a->type, x->type)) {
                *at = x->a;
                break;
            }
            /* A pointer that is compared with 0 as a number. */
            if ((!strcmp(x->op, "==") || !strcmp(x->op, "!=")) && x->a->kind == CPP_CAST && x->a->type->kind == CPP_INTEGER && x->a->type->size == f->pointer && x->a->a->type && x->a->a->type->kind == CPP_POINTER &&
                x->b->kind == CPP_NUMBER && !x->b->value && x->b->type->kind == CPP_INTEGER)
                x->a = x->a->a;
            if (compares(x->op) && (cpp_is_pointer(x->a->type) || cpp_is_pointer(x->b->type))) {
                if (cpp_is_pointer(x->a->type) && cpp_is_pointer(x->b->type)) {
                    if (!cpp_same_type(x->a->type->to, x->b->type->to)) x->a = fit(f, x->a, cpp_pointer_to(f, cpp_scalar(f, "void"))), x->b = fit(f, x->b, cpp_pointer_to(f, cpp_scalar(f, "void")));
                } else {
                    cpp_node **pointer = cpp_is_pointer(x->a->type) ? &x->a : &x->b, **other = pointer == &x->a ? &x->b : &x->a;
                    int64_t value;
                    while ((*other)->kind == CPP_NUMBER && (*pointer)->kind == CPP_CAST && (*pointer)->a->type && (*pointer)->a->type->kind == CPP_POINTER) *pointer = (*pointer)->a;
                    if ((x->op[0] == '=' || x->op[0] == '!') && cpp_number_of(*other, &value) && !value && (*other)->kind == CPP_NUMBER) *other = fit(f, *other, cpp_pointer_to(f, cpp_scalar(f, "void")));
                    else {
                        *pointer = cpp_cast_to(f, address_type(f), *pointer);
                        *other = cpp_cast_to(f, address_type(f), *other);
                    }
                }
            }
            break;
        case CPP_TERNARY: {
            const cpp_type *b = x->b->type, *c = x->c->type;
            if (cpp_is_pointer(b) || cpp_is_pointer(c)) {
                const cpp_type *t = cpp_is_pointer(b) ? b : c;
                if (t->kind == CPP_ARRAY) t = cpp_pointer_to(f, t->to);
                if (!cpp_same_type(b, c)) x->b = fit(f, x->b, t), x->c = fit(f, x->c, t);
            }
            break;
        }
        case CPP_CALL: {
            const cpp_type *t = x->a->type;
            if (t && t->kind == CPP_POINTER) t = t->to;
            if (!t || t->kind != CPP_FUNCTION) break;
            if (t->unstated && x->a->kind != CPP_VERBATIM && x->count) return false;
            for (size_t i = 0; i < x->count && i < t->parameter_count; ++i) x->items[i] = fit(f, x->items[i], t->parameters[i]);
            break;
        }
        case CPP_LIST:
            for (size_t i = 0; x->type && x->type->to && i < x->count; ++i)
                if (!cpp_same_type(x->items[i]->type, x->type->to)) x->items[i] = cpp_cast_to(f, x->type->to, x->items[i]);
            break;
        case CPP_DECLARE:
            if (x->a) x->a = fit(f, x->a, x->type);
            break;
        case CPP_NEW:
        case CPP_METHOD:
            break;
        case CPP_RETURN:
            if (x->a) x->a = fit(f, x->a, f->type->to);
            break;
        default: break;
    }
    return f->arena->status == XXDECOMPILER_OK;
}
/* Variables that are pointers to objects now get that type, and what is put
 * into them a cast. */
static void retype(cpp_lifter *l, cpp_node *s)
{
    if (!s) return;
    cpp_node *place = s->kind == CPP_DECLARE ? NULL : s->kind == CPP_ASSIGN ? s->a : NULL;
    const cpp_name *v = s->kind == CPP_DECLARE ? s->name : place && place->kind == CPP_NAME ? place->name : NULL;
    if (v && v->of && !v->is_this) {
        cpp_type *k = cpp_new(l->arena, sizeof(*k));
        if (!k) return;
        k->kind = CPP_CLASS;
        k->of = v->of;
        const cpp_type *t = cpp_pointer_to(l->f, k);
        if (s->kind == CPP_DECLARE) s->type = t;
        else {
            /* The value of the whole keeps its old type only as a statement; nothing else is made of such. */
            cpp_node *n = cpp_name_node(l->f, place->name);
            if (n) n->type = t, s->a = n, s->type = t;
        }
    }
    retype(l, s->a);
    retype(l, s->b);
    retype(l, s->c);
    retype(l, s->d);
    for (size_t i = 0; i < s->count; ++i) retype(l, s->items[i]);
}
static bool has_label(const cpp_node *s)
{
    if (!s) return false;
    if (s->kind == CPP_LABEL || s->kind == CPP_CASE || s->kind == CPP_DEFAULT) return true;
    if (s->kind == CPP_BLOCK || s->kind == CPP_TRY || s->kind == CPP_CATCH)
        for (size_t i = 0; i < s->count; ++i)
            if (has_label(s->items[i])) return true;
    if (s->kind == CPP_TRY || s->kind == CPP_CATCH) return has_label(s->a) || has_label(s->b);
    return s->kind >= CPP_IF && s->kind <= CPP_SWITCH && (has_label(s->b) || has_label(s->c) || has_label(s->d));
}
/* C++ lets no jump pass a variable that starts with a value. */
static bool split_starts(cpp_lifter *l, cpp_node *s, bool top)
{
    if (!s) return true;
    if (s->kind == CPP_BLOCK) {
        bool begun = !top;
        for (size_t i = 0; i < s->count; ++i) {
            cpp_node *x = s->items[i];
            if (x->kind == CPP_DECLARE && x->a && begun) {
                if (x->a->kind == CPP_LIST) return false;
                cpp_node *set = cpp_node_new(l->f, CPP_ASSIGN, x->type), *block = cpp_new(l->arena, sizeof(*block)), **grown = cpp_new(l->arena, (s->count + 2) * sizeof(*grown));
                if (!set || !block || !grown) return false;
                set->op[0] = '=';
                set->a = cpp_name_node(l->f, x->name);
                set->a->type = x->type;
                set->b = x->a;
                block->kind = CPP_EXPRESSION;
                block->a = set;
                x->a = NULL;
                memcpy(grown, s->items, (i + 1) * sizeof(*grown));
                grown[i + 1] = block;
                memcpy(grown + i + 2, s->items + i + 1, (s->count - i - 1) * sizeof(*grown));
                s->items = grown;
                ++s->count;
                ++i;
            } else if (x->kind != CPP_DECLARE && x->kind != CPP_COMMENT && x->kind != CPP_EMPTY) begun = true;
            if (!split_starts(l, x, false)) return false;
        }
        return true;
    }
    if (s->kind == CPP_TRY || s->kind == CPP_CATCH) {
        for (size_t i = 0; i < s->count; ++i)
            if (!split_starts(l, s->items[i], false)) return false;
        return split_starts(l, s->a, false) && split_starts(l, s->b, false);
    }
    return s->kind < CPP_IF || s->kind > CPP_SWITCH || (split_starts(l, s->b, false) && split_starts(l, s->c, false) && split_starts(l, s->d, false));
}

/* ---- Types ----------------------------------------------------------------- */
static bool print_type(xdc_buffer *o, const cpp_type *t, const char *name);
static bool print_parameters(xdc_buffer *o, const cpp_type *const *types, size_t count, bool variadic)
{
    if (!count && !variadic) return xdc_append(o, "void");
    for (size_t i = 0; i < count; ++i)
        if ((i && !xdc_append(o, ", ")) || !print_type(o, types[i], "")) return false;
    return !variadic || xdc_append(o, count ? ", ..." : "...");
}
static bool print_type(xdc_buffer *o, const cpp_type *t, const char *name)
{
    /* The declarator grows outwards from the name. */
    xdc_buffer inner;
    bool good = true, starred = false;
    char text[32];
    xdc_buffer_init(&inner, 65536);
    good = xdc_append(&inner, name);
    for (; good && t; t = t->to) {
        if (t->kind == CPP_POINTER) {
            xdc_buffer next;
            xdc_buffer_init(&next, 65536);
            const char *convention = t->to && t->to->kind == CPP_FUNCTION && t->to->convention ? t->to->convention : "";
            good = xdc_printf(&next, "%s%s%s%s%s", convention, *convention ? " " : "", t->reference ? "&" : "*", t->is_const ? " const " : "", inner.data ? inner.data : "");
            xdc_buffer_free(&inner);
            inner = next;
            starred = true;
        } else if (t->kind == CPP_ARRAY || t->kind == CPP_FUNCTION) {
            if (starred) {
                xdc_buffer next;
                xdc_buffer_init(&next, 65536);
                good = xdc_printf(&next, "(%s)", inner.data ? inner.data : "");
                xdc_buffer_free(&inner);
                inner = next;
            }
            if (t->kind == CPP_ARRAY) {
                snprintf(text, sizeof(text), "[%llu]", (unsigned long long)t->count);
                good = good && xdc_append(&inner, text);
            } else good = good && xdc_append(&inner, "(") && print_parameters(&inner, t->parameters, t->parameter_count, t->variadic) && xdc_append(&inner, ")");
            starred = false;
        } else break;
    }
    const char *base = !t ? "void" : t->kind == CPP_CLASS ? t->of->name : t->kind == CPP_BOOL ? "bool" : t->name;
    if (good) good = xdc_printf(o, "%s%s%s%s%s", t && t->is_const ? "const " : "", t && t->is_volatile ? "volatile " : "", base, inner.data && *inner.data && *inner.data != '[' ? " " : "", inner.data ? inner.data : "");
    xdc_buffer_free(&inner);
    return good;
}

/* ---- Names ----------------------------------------------------------------- */
/* C takes these as names, C++ does not. */
static const char *name_text(cpp_lifter *l, const char *name)
{
    static const char *const words[] = {"and", "asm", "bool", "catch", "class", "concept", "const_cast", "constexpr", "decltype", "delete", "dynamic_cast", "explicit", "export", "false", "friend", "mutable", "namespace", "new",
                                        "noexcept", "not", "nullptr", "operator", "or", "private", "protected", "public", "requires", "reinterpret_cast", "static_cast", "template", "this", "throw", "true", "try", "typeid",
                                        "typename", "using", "virtual", "wchar_t", "xor", "alignas", "alignof", "static_assert", "thread_local", "compl", "bitand", "bitor", "char8_t", "char16_t", "char32_t"};
    for (size_t i = 0; i < sizeof(words) / sizeof(*words); ++i)
        if (!strcmp(words[i], name)) return cpp_text(l->arena, "%s_", name);
    return name;
}

/* ---- Expressions ----------------------------------------------------------- */
enum { P_COMMA = 1, P_ASSIGN, P_OR, P_AND, P_BITOR, P_XOR, P_BITAND, P_EQUAL, P_LESS, P_SHIFT, P_ADD, P_MULTIPLY, P_UNARY, P_POSTFIX, P_PRIMARY };
static unsigned level_of(const cpp_node *x)
{
    static const struct {
        const char *op;
        unsigned level;
    } levels[] = {{",", P_COMMA}, {"||", P_OR}, {"&&", P_AND}, {"|", P_BITOR}, {"^", P_XOR}, {"&", P_BITAND}, {"==", P_EQUAL}, {"!=", P_EQUAL}, {"<", P_LESS}, {">", P_LESS}, {"<=", P_LESS},
                  {">=", P_LESS}, {"<<", P_SHIFT}, {">>", P_SHIFT}, {"+", P_ADD}, {"-", P_ADD}, {"*", P_MULTIPLY}, {"/", P_MULTIPLY}, {"%", P_MULTIPLY}};
    switch (x->kind) {
        case CPP_ASSIGN:
        case CPP_TERNARY: return P_ASSIGN;
        case CPP_BINARY:
            for (size_t i = 0; i < sizeof(levels) / sizeof(*levels); ++i)
                if (!strcmp(levels[i].op, x->op)) return levels[i].level;
            return P_COMMA;
        case CPP_UNARY:
        case CPP_CAST:
        case CPP_TYPEID:
        case CPP_NEW:
        case CPP_DELETE: return P_UNARY;
        case CPP_CALL:
        case CPP_INDEX:
        case CPP_POSTFIX:
        case CPP_FIELD:
        case CPP_METHOD:
        case CPP_NAMED_CAST: return P_POSTFIX;
        default: return P_PRIMARY;
    }
}
/* Comparison mode controls floating exceptions. The displayed value is the
 * same packed set of flags for COMI and UCOMI. */
#define COMPARE_HELPER(name, type) \
    {#name, "/* CF/PF/ZF in bits 0/1/2. Unordered sets all three. Floating exceptions are omitted. */\n" \
     "static inline uint8_t " #name "(" #type " a, " #type " b, int mode)\n" \
     "{\n    (void)mode;\n    return a < b ? 1 : a == b ? 4 : a > b ? 0 : 7;\n}\n"}
/* What the C text uses and leaves to its reader. */
static const struct {
    const char *name, *text;
} helpers[] = {
    COMPARE_HELPER(FLOAT4_COMPARE, float),
    COMPARE_HELPER(FLOAT8_COMPARE, double),
    COMPARE_HELPER(FLOAT10_COMPARE, long double),
    {"FLOAT4_BITS", "static inline float FLOAT4_BITS(uint32_t v) { float r; memcpy(&r, &v, 4); return r; }\n"},
    {"FLOAT8_BITS", "static inline double FLOAT8_BITS(uint64_t v) { double r; memcpy(&r, &v, 8); return r; }\n"},
    {"FLOAT4_RAW_BITS", "static inline uint32_t FLOAT4_RAW_BITS(float v) { uint32_t r; memcpy(&r, &v, 4); return r; }\n"},
    {"FLOAT8_RAW_BITS", "static inline uint64_t FLOAT8_RAW_BITS(double v) { uint64_t r; memcpy(&r, &v, 8); return r; }\n"},
};
#undef COMPARE_HELPER
static bool expression(cpp_lifter *l, xdc_buffer *o, const cpp_node *x, unsigned least);
static bool list(cpp_lifter *l, xdc_buffer *o, const cpp_node *x)
{
    for (size_t i = 0; i < x->count; ++i)
        if ((i && !xdc_append(o, ", ")) || !expression(l, o, x->items[i], P_ASSIGN)) return false;
    return true;
}
/* `this` of a const member function points to a const object, which the C text
 * does not know: where that does not fit, the text says so. */
static bool const_this(const cpp_lifter *l, const cpp_node *x) { return x->kind == CPP_VERBATIM && !strcmp(x->text, "this") && l->defines == CPP_DEFINES_METHOD && l->method && l->method->is_const; }
/* The object whose member is read, or whose const function is called. */
/* "&e" of a reference: what stands before a "." instead, or NULL. */
static const cpp_name *referred(const cpp_node *x) { return x->kind == CPP_UNARY && !strcmp(x->op, "&") && x->a->kind == CPP_NAME && x->a->name->is_reference ? x->a->name : NULL; }
static bool read_object(cpp_lifter *l, xdc_buffer *o, const cpp_node *x)
{
    if (const_this(l, x)) return xdc_append(o, "this");
    if (x->kind == CPP_NAMED_CAST && const_this(l, x->a) && x->type->to)
        return xdc_printf(o, "%s<const ", x->text) && print_type(o, x->type, "") && xdc_append(o, ">(this)");
    return expression(l, o, x, P_POSTFIX);
}
/* GCC and Clang have no _Interlocked functions outside <intrin.h>: their own ones stand in the text. */
static const struct {
    const char *name, *own;
    char form; /* What follows the address: v the value, 1 the number, s value and order, c the comparand first. */
} atomics[] = {{"_InterlockedExchangeAdd", "__sync_fetch_and_add", 'v'}, {"_InterlockedOr", "__sync_fetch_and_or", 'v'}, {"_InterlockedAnd", "__sync_fetch_and_and", 'v'},
               {"_InterlockedXor", "__sync_fetch_and_xor", 'v'}, {"_InterlockedExchange", "__atomic_exchange_n", 's'}, {"_InterlockedCompareExchange", "__sync_val_compare_and_swap", 'c'},
               {"_InterlockedIncrement", "__sync_add_and_fetch", '1'}, {"_InterlockedDecrement", "__sync_sub_and_fetch", '1'}};
static int atomic_of(const cpp_lifter *l, const cpp_node *x)
{
    if (!l->p->itanium || x->a->kind != CPP_VERBATIM || !x->count || x->items[0]->kind != CPP_CAST) return -1;
    for (size_t i = 0; i < sizeof(atomics) / sizeof(*atomics); ++i) {
        const size_t n = strlen(atomics[i].name);
        const char *rest = x->a->text + n;
        if (!strncmp(x->a->text, atomics[i].name, n) && (!*rest || !strcmp(rest, "8") || !strcmp(rest, "16") || !strcmp(rest, "64")) && x->count == (atomics[i].form == '1' ? 1u : atomics[i].form == 'c' ? 3u : 2u)) return (int)i;
    }
    return -1;
}
static bool atomic(cpp_lifter *l, xdc_buffer *o, const cpp_node *x, int which)
{
    const char form = atomics[which].form;
    const cpp_node *to = x->items[0];
    const char *rest = x->a->text + strlen(atomics[which].name);
    /* "long" may have 64 bits here. */
    if (!xdc_printf(o, "%s((volatile int%s_t *)", atomics[which].own, *rest ? rest : "32") || !expression(l, o, to->a, P_UNARY) || !xdc_append(o, ", ")) return false;
    if (form == '1') return xdc_append(o, "1)");
    if (form == 'c') return expression(l, o, x->items[2], P_ASSIGN) && xdc_append(o, ", ") && expression(l, o, x->items[1], P_ASSIGN) && xdc_append(o, ")");
    return expression(l, o, x->items[1], P_ASSIGN) && xdc_append(o, form == 's' ? ", __ATOMIC_SEQ_CST)" : ")");
}
static bool expression(cpp_lifter *l, xdc_buffer *o, const cpp_node *x, unsigned least)
{
    const unsigned level = level_of(x);
    bool good = level >= least || xdc_append(o, "(");
    if (!good) return false;
    switch (x->kind) {
        case CPP_NUMBER:
        case CPP_STRING: good = xdc_append(o, x->text); break;
        case CPP_VERBATIM:
            for (size_t i = 0; i < sizeof(helpers) / sizeof(*helpers); ++i)
                if (!strcmp(helpers[i].name, x->text)) l->helpers |= 1u << i;
            if (const_this(l, x) && x->type) {
                good = xdc_append(o, "const_cast<") && print_type(o, x->type, "") && xdc_append(o, ">(this)");
                break;
            }
            if (!l->p->itanium && x->text[0] == '_' && strncmp(x->text, "__builtin", 9)) l->uses_intrinsics = true;
            good = xdc_append(o, x->text);
            break;
        case CPP_NAME:
            x->name->mentioned = true;
            good = xdc_append(o, name_text(l, x->text));
            break;
        case CPP_CALL:
            if (!l->p->itanium && x->a->kind == CPP_VERBATIM && !strcmp(x->a->text, "__builtin_unreachable")) return xdc_append(o, "__assume(0)");
            if (atomic_of(l, x) >= 0) return atomic(l, o, x, atomic_of(l, x));
            good = expression(l, o, x->a, P_POSTFIX) && xdc_append(o, "(") && list(l, o, x) && xdc_append(o, ")"); break;
        case CPP_INDEX: good = expression(l, o, x->a, P_POSTFIX) && xdc_append(o, "[") && expression(l, o, x->b, 0) && xdc_append(o, "]"); break;
        case CPP_UNARY: {
            if (referred(x) && x->a->name->is_constant && x->type && x->type->kind == CPP_POINTER) {
                good = xdc_append(o, "(") && print_type(o, x->type, "") && xdc_append(o, ")&") && expression(l, o, x->a, P_UNARY);
                break;
            }
            const bool spaced = x->a->kind == CPP_UNARY && x->a->op[0] == x->op[0] && strchr("+-&", x->op[0]);
            const bool negative = x->op[0] == '-' && x->a->kind == CPP_NUMBER && x->a->text[0] == '-';
            good = xdc_append(o, x->op) && (!(spaced || negative) || xdc_append(o, " ")) && expression(l, o, x->a, P_UNARY);
            break;
        }
        case CPP_POSTFIX: good = expression(l, o, x->a, P_POSTFIX) && xdc_append(o, x->op); break;
        case CPP_BINARY:
            good = expression(l, o, x->a, level) && xdc_printf(o, x->op[0] == ',' ? "%s " : " %s ", x->op) && expression(l, o, x->b, level + 1);
            break;
        case CPP_ASSIGN: good = expression(l, o, x->a, P_UNARY) && xdc_printf(o, " %s ", x->op) && expression(l, o, x->b, P_ASSIGN); break;
        case CPP_TERNARY:
            good = expression(l, o, x->a, P_OR) && xdc_append(o, " ? ") && expression(l, o, x->b, P_ASSIGN) && xdc_append(o, " : ") && expression(l, o, x->c, P_ASSIGN);
            break;
        case CPP_CAST: {
            /* A pointer by way of a number is the pointer. */
            const cpp_node *y = x->a;
            if (x->type->kind == CPP_POINTER && y->kind == CPP_CAST && y->type->kind == CPP_INTEGER && y->type->size == l->pointer && y->a->type && y->a->type->kind == CPP_POINTER &&
                cpp_same_type(x->type, y->a->type)) {
                good = expression(l, o, y->a, P_UNARY);
                break;
            }
            good = xdc_append(o, "(") && print_type(o, x->type, "") && xdc_append(o, ")") && (const_this(l, x->a) ? xdc_append(o, "this") : expression(l, o, x->a, P_UNARY));
            break;
        }
        case CPP_LIST: good = (!x->of || xdc_append(o, x->of->name)) && xdc_append(o, "{") && list(l, o, x) && xdc_append(o, "}"); break;
        case CPP_FIELD:
            if (x->a->kind == CPP_UNARY && !strcmp(x->a->op, "&") && x->a->type && x->a->type->to && x->a->type->to->kind == CPP_CLASS && x->a->type->to->of->library) {
                good = expression(l, o, x->a->a, P_POSTFIX) && xdc_printf(o, ".%s", x->text); /* A reference. */
                break;
            }
            good = referred(x->a) ? expression(l, o, x->a->a, P_POSTFIX) && xdc_printf(o, ".%s", x->text) : read_object(l, o, x->a) && xdc_printf(o, "->%s", x->text);
            break;
        case CPP_METHOD:
            good = (!x->constant || *x->constant ? read_object(l, o, x->a) : expression(l, o, x->a, P_POSTFIX)) && xdc_append(o, "->") && (!x->of || xdc_printf(o, "%s::", x->of->name)) && xdc_append(o, x->text) && xdc_append(o, "(") && list(l, o, x) && xdc_append(o, ")");
            break;
        case CPP_NEW:
            good = xdc_append(o, "new ") && (!x->a || (xdc_append(o, "(") && expression(l, o, x->a, P_ASSIGN) && xdc_append(o, ") "))) && xdc_printf(o, "%s(", x->of->name) && list(l, o, x) && xdc_append(o, ")");
            break;
        case CPP_TYPEID: good = xdc_append(o, "&typeid(*") && expression(l, o, x->a, P_UNARY) && xdc_append(o, ")"); break;
        case CPP_DELETE: good = xdc_append(o, "delete ") && expression(l, o, x->a, P_UNARY); break;
        case CPP_NAMED_CAST: good = xdc_printf(o, "%s<", x->text) && print_type(o, x->type, "") && xdc_append(o, ">(") && expression(l, o, x->a, 0) && xdc_append(o, ")"); break;
        default: good = false; break;
    }
    return good && (level >= least || xdc_append(o, ")"));
}

/* ---- Statements ------------------------------------------------------------ */
static bool indent(xdc_buffer *o, unsigned depth)
{
    while (depth--)
        if (!xdc_append(o, "    ")) return false;
    return true;
}
static bool statement(cpp_lifter *l, xdc_buffer *o, const cpp_node *s, unsigned depth);
static bool ends_control(const cpp_node *s)
{
    if (s->kind == CPP_EXPRESSION) {
        const cpp_node *x = s->a;
        return x->kind == CPP_CALL && x->a->kind == CPP_NAME && x->a->name->no_return;
    }
    return false;
}
static bool is_unreachable(const cpp_node *s) { return s->kind == CPP_EXPRESSION && s->a->kind == CPP_CALL && s->a->a->kind == CPP_VERBATIM && !strcmp(s->a->a->text, "__builtin_unreachable"); }
static bool block(cpp_lifter *l, xdc_buffer *o, const cpp_node *s, unsigned depth)
{
    if (!xdc_append(o, "{\n")) return false;
    if (s->kind != CPP_BLOCK) {
        if (!statement(l, o, s, depth + 1)) return false;
    } else {
        bool labelled = false;
        for (size_t i = 0; i < s->count; ++i) {
            const cpp_node_kind kind = s->items[i]->kind;
            if (i && ends_control(s->items[i - 1]) && is_unreachable(s->items[i])) continue;
            if (!statement(l, o, s->items[i], depth + 1)) return false;
            if (kind != CPP_COMMENT && kind != CPP_EMPTY) labelled = kind == CPP_LABEL || kind == CPP_CASE || kind == CPP_DEFAULT;
        }
        /* A label needs something behind it. */
        if (labelled && !(indent(o, depth + 1) && xdc_append(o, ";\n"))) return false;
    }
    return indent(o, depth) && xdc_append(o, "}");
}
static bool statement(cpp_lifter *l, xdc_buffer *o, const cpp_node *s, unsigned depth)
{
#define E(x) expression(l, o, x, 0)
#define A(t) xdc_append(o, t)
    if (s->kind == CPP_EMPTY) return true;
    if (s->note && !(indent(o, depth) && A(s->note->text) && A("\n"))) return false;
    if (!indent(o, s->kind == CPP_LABEL || s->kind == CPP_CASE || s->kind == CPP_DEFAULT ? depth ? depth - 1 : 0 : depth)) return false;
    switch (s->kind) {
        case CPP_COMMENT: return A(s->text) && A("\n");
        case CPP_BLOCK: return block(l, o, s, depth) && A("\n");
        case CPP_DECLARE: return print_type(o, s->type, name_text(l, s->name->text)) && (!s->a || (A(" = ") && expression(l, o, s->a, P_ASSIGN))) && A(";\n");
        case CPP_EXPRESSION: return E(s->a) && A(";\n");
        case CPP_IF:
            if (!A("if (") || !E(s->a) || !A(") ") || !block(l, o, s->b, depth)) return false;
            if (s->c && (!A(" else ") || !block(l, o, s->c, depth))) return false;
            return A("\n");
        case CPP_WHILE: return A("while (") && E(s->a) && A(") ") && block(l, o, s->b, depth) && A("\n");
        case CPP_DO: return A("do ") && block(l, o, s->b, depth) && A(" while (") && E(s->a) && A(");\n");
        case CPP_FOR: return A("for (") && (!s->a || E(s->a)) && A("; ") && (!s->b || E(s->b)) && A("; ") && (!s->c || E(s->c)) && A(") ") && block(l, o, s->d, depth) && A("\n");
        case CPP_SWITCH: return A("switch (") && E(s->a) && A(") ") && block(l, o, s->b, depth) && A("\n");
        case CPP_CASE: return A("case ") && E(s->a) && A(":\n");
        case CPP_DEFAULT: return A("default:\n");
        case CPP_OBJECT:
            /* "T x();" would declare a function. */
            if (!xdc_printf(o, "%s %s", s->of->name, name_text(l, s->name->text))) return false;
            return (!s->count || (A("(") && list(l, o, s) && A(")"))) && A("; /* destroyed at the end of its block */\n");
        case CPP_THROW: return s->a ? A("throw ") && E(s->a) && A(";\n") : A("throw;\n");
        case CPP_TRY:
            if (!A("try ") || !block(l, o, s->a, depth)) return false;
            for (size_t i = 0; i < s->count; ++i) {
                const cpp_node *c = s->items[i];
                const char *type = c->text ? c->text : "...";
                const size_t n = strlen(type);
                if (!xdc_printf(o, " catch (%s%s%s) ", type, c->name && type[n - 1] != '*' && type[n - 1] != '&' ? " " : "", c->name ? name_text(l, c->name->text) : "") || !block(l, o, c->b, depth)) return false;
            }
            return A("\n");
        case CPP_LABEL: return A(s->text) && A(":\n");
        case CPP_GOTO: return A("goto ") && A(s->text) && A(";\n");
        case CPP_BREAK: return A("break;\n");
        case CPP_CONTINUE: return A("continue;\n");
        case CPP_RETURN: return s->a ? A("return ") && E(s->a) && A(";\n") : A("return;\n");
        default: return false;
    }
#undef E
#undef A
}

/* ---- Classes --------------------------------------------------------------- */
static uint64_t up(uint64_t n, uint64_t to) { return to ? (n + to - 1) / to * to : n; }
static bool pad(xdc_buffer *o, uint64_t from, uint64_t to) { return from >= to || xdc_printf(o, "    uint8_t unknown_%llx[%llu];\n", (unsigned long long)from, (unsigned long long)(to - from)); }
static bool print_method(cpp_lifter *l, xdc_buffer *o, const cpp_class_use *use, const cpp_method *m, bool is_virtual)
{
    const bool plain = m->role == XXDECOMPILER_CPP_ROLE_MEMBER;
    if (!xdc_append(o, is_virtual ? "    virtual " : "    ")) return false;
    if (plain && !print_type(o, m->result, "")) return false;
    if (!xdc_printf(o, "%s%s(", plain ? " " : m->role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR ? "~" : "", plain ? m->name : use->last)) return false;
    if (m->parameter_count && !print_parameters(o, m->parameters, m->parameter_count, false)) return false;
    if (!xdc_printf(o, ")%s%s; /* ", plain && m->is_const ? " const" : "", l->is_noexcept && m->defined && m->role != XXDECOMPILER_CPP_ROLE_DESTRUCTOR ? " noexcept" : "")) return false;
    if (m->slot != CPP_NONE && !xdc_printf(o, "virtual, place %u; ", (unsigned)m->slot)) return false;
    (void)l;
    return xdc_printf(o, "0x%llx%s%s */\n", (unsigned long long)m->address, m->said ? " " : "", m->said ? m->said : "");
}
static cpp_method *method_of(const cpp_class_use *use, xxdecompiler_cpp_role role)
{
    for (cpp_method *m = use->methods; m; m = m->next)
        if (m->role == role) return m;
    return NULL;
}
static size_t next_fixed(const xxdecompiler_cpp_class *k, size_t i)
{
    while (++i < k->base_count && k->bases[i].is_virtual) {}
    return i;
}
/* On Microsoft targets an override can live only in the virtual base's
 * table. It needs no new primary slot at the top of the object. */
static bool virtual_overrides(cpp_lifter *l, xdc_buffer *o, const cpp_class_use *use, const xxdecompiler_cpp_class *k)
{
    if (l->p->itanium || use->slot_count || k->base_count != 1 || !k->bases[0].is_virtual) return true;
    const size_t base = k->bases[0].type;
    const xxdecompiler_cpp_table *part = cpp_virtual_table(l, use->index, base), *original = cpp_table_of(l, base, 0);
    if (!part || !original || part->slot_count != original->slot_count) return true;
    cpp_class_use *b = cpp_use_class(l, base);
    if (!b) return false;
    for (size_t i = 0; i < part->slot_count && i < b->slot_count; ++i) {
        if (!part->slots[i] || !original->slots[i] || part->slots[i] == original->slots[i]) continue;
        const cpp_slot *s = cpp_slot_of(l, b, i);
        if (!s || s->destructor || s->deleting || s->conflict || !strcmp(s->name, use->last)) continue;
        const cpp_method *m = use->methods;
        while (m && strcmp(m->name, s->name)) m = m->next;
        if (m) continue;
        if (!xdc_append(o, "    ") || !print_type(o, s->result, "") || !xdc_printf(o, " %s(", s->name) ||
            (s->parameter_count && !print_parameters(o, s->parameters, s->parameter_count, false)) ||
            !xdc_printf(o, ")%s override; /* inferred from %s, place %u, 0x%llx */\n", s->is_const ? " const" : "", b->name, (unsigned)i, (unsigned long long)part->slots[i])) return false;
    }
    return true;
}
static bool lay(cpp_lifter *l, cpp_class_use *use)
{
    xdc_buffer o;
    uint64_t at = 0, align = 1;
    bool good = true, unknown_said = false;
    if (use->laid) return !use->unfit;
    if (use->laying) return false;
    if (!use->size && use->index != CPP_NONE) cpp_class_size(l, use->index);
    use->laying = true;
    const xxdecompiler_cpp_class *k = use->index == CPP_NONE ? NULL : l->p->classes + use->index;
    const size_t primary = k ? cpp_primary_base(l, use->index) : CPP_NONE, first = primary == CPP_NONE ? 0 : cpp_slot_count(l, primary);
    const size_t own_end = k ? use->slot_count : use->slots ? CPP_NONE : 0;
    xdc_buffer_init(&o, 1 << 20);
    const bool dynamic = k && cpp_has_virtual_base(l, use->index);
    if ((own_end || (dynamic && l->p->itanium)) && primary == CPP_NONE) at = align = l->pointer;
    for (size_t i = 0; good && k && i < k->base_count; ++i) {
        cpp_class_use *b = cpp_use_class(l, k->bases[i].type);
        if (!b) {
            good = false;
            break;
        }
        b->complete = true;
        if (k->bases[i].is_virtual) {
            good = lay(l, b);
            continue;
        }
        const size_t next = next_fixed(k, i);
        if (next < k->base_count) {
            const uint64_t room = (uint64_t)(k->bases[next].offset - k->bases[i].offset);
            if (!b->laid && (!b->room || b->room > room)) b->room = room;
        }
        good = lay(l, b) && up(at, b->align) == (uint64_t)k->bases[i].offset;
        at = (uint64_t)k->bases[i].offset + (l->p->itanium ? b->end : up(b->end ? b->end : 1, b->align));
        /* An empty base takes no room of its own. */
        if (!b->end) at = (uint64_t)k->bases[i].offset;
        if (b->align > align) align = b->align;
    }
    /* A vbptr may already be supplied by a non-virtual base. The virtual
     * bases themselves are placed by the compiler after this fixed part. */
    if (dynamic && !l->p->itanium)
        for (size_t i = 0; i < k->base_count; ++i)
            if (k->bases[i].is_virtual && k->bases[i].vbptr >= 0 && (uint64_t)k->bases[i].vbptr >= at) {
                at = (uint64_t)k->bases[i].vbptr + l->pointer;
                if (align < l->pointer) align = l->pointer;
            }
    /* Constructors and destructors, then the table, then the rest. */
    for (const cpp_method *m = use->methods; good && m; m = m->next)
        if (m->role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR) good = print_method(l, &o, use, m, false);
    size_t last = first;
    if (own_end == CPP_NONE) {
        for (size_t i = 0; i < use->slot_count; ++i)
            if (use->slots[i].name) last = i + 1;
    } else last = own_end;
    const cpp_method *destroys = method_of(use, XXDECOMPILER_CPP_ROLE_DESTRUCTOR);
    bool destructor_said = false;
    const xxdecompiler_cpp_table *t = k ? cpp_table_of(l, use->index, 0) : NULL;
    for (size_t i = first; good && i < last; ++i) {
        const cpp_slot *s = cpp_slot_of(l, use, i);
        if (!s) {
            good = false;
            break;
        }
        if (s->conflict) unknown_said = false;
        if (s->deleting) {
            if (!destructor_said) good = false; /* The two places come together. */
            continue;
        }
        const uint64_t address = t && i < t->slot_count ? t->slots[i] : 0;
        if (s->destructor) {
            if (destructor_said) good = false;
            destructor_said = true;
            good = good && xdc_printf(&o, "    virtual ~%s(); /* place %u%s */\n", use->last, (unsigned)i, l->p->itanium ? " and the next" : "");
            continue;
        }
        /* One that is defined or called by its name is this class's own function there. */
        const cpp_method *m = use->methods;
        while (m && !(m->role == XXDECOMPILER_CPP_ROLE_MEMBER && m->slot == i && m->name && !strcmp(m->name, s->name))) m = m->next;
        good = good && xdc_append(&o, "    virtual ") && print_type(&o, s->result, "") && xdc_printf(&o, " %s(", s->name) && (!s->parameter_count || print_parameters(&o, s->parameters, s->parameter_count, false)) &&
               xdc_printf(&o, ")%s%s; /* place %u", s->is_const ? " const" : "", l->is_noexcept && m && m->defined ? " noexcept" : "", (unsigned)i);
        if (good && address) good = xdc_printf(&o, ", 0x%llx", (unsigned long long)address);
        if (good && m && m->said) good = xdc_printf(&o, " %s", m->said);
        if (good && !s->used && !unknown_said) good = xdc_append(&o, "; what it takes and gives back is not known"), unknown_said = true;
        good = good && xdc_append(&o, " */\n");
    }
    if (good && dynamic) good = virtual_overrides(l, &o, use, k);
    if (good && destroys && !destructor_said) good = print_method(l, &o, use, destroys, false);
    for (const cpp_method *m = use->methods; good && m; m = m->next) {
        if (m->role != XXDECOMPILER_CPP_ROLE_MEMBER || (m->slot != CPP_NONE && m->slot >= first && m->slot < last && (!k || cpp_slot_of(l, use, m->slot)->name == m->name || !strcmp(cpp_slot_of(l, use, m->slot)->name, m->name))))
            continue;
        good = print_method(l, &o, use, m, false);
    }
    /* The fields, by offset. */
    const bool skip_start = !l->p->itanium && l->pointer == 4 && own_end && primary == CPP_NONE && at == 4;
    /* It would move the table pointer's neighbour too: with data at 4, eight bytes behind it are two fields written at once. */
    if (skip_start) {
        bool at_start = false, wide = false;
        for (const cpp_field *f = use->fields; f; f = f->next)
            if (f->chosen && f->offset >= 4 && f->offset < 8) at_start = true;
            else if (f->chosen && f->type->size == 8) wide = true;
        use->packed = at_start && wide;
    }
    for (int64_t past = -1; good;) {
        const cpp_field *next = NULL;
        for (const cpp_field *f = use->fields; f; f = f->next)
            if (f->chosen && f->offset > past && (!next || f->offset < next->offset)) next = f;
        if (!next) break;
        past = next->offset;
        if ((uint64_t)next->offset < at) {
            good = false;
            break;
        }
        const uint64_t unit = use->packed && next->type->size > 4 ? 4 : next->type->size, natural = up(at, unit);
        /* Microsoft's compiler aligns what follows its table pointer by itself. */
        if (natural != (uint64_t)next->offset && !(skip_start && !use->packed && next->type->size == 8 && next->offset == 8)) good = pad(&o, at, (uint64_t)next->offset);
        at = (uint64_t)next->offset + next->type->size;
        if (unit > align) align = unit;
        good = good && xdc_append(&o, "    ") && print_type(&o, next->type, next->name) && xdc_append(&o, ";\n");
    }
    if (good && use->size) {
        if (at > use->size || use->size % align) good = false;
        else if (up(at ? at : 1, align) != use->size) {
            /* A derived class may have put its data where this one has none. */
            const uint64_t to = use->limit > at && up(use->limit, align) == use->size ? use->limit : use->size;
            good = pad(&o, at, to);
            at = to;
        }
    }
    if (good && use->room && up(at, align) < use->room && !use->size) good = pad(&o, at, use->room), at = use->room;
    /* On x86-32 a part may start later than the one before it ends: a double aligns it to 8. */
    if (good && !dynamic && !use->size && use->room && l->pointer == 8) use->size = up(at, align), use->why = "the next part of a derived object starts there";
    use->end = at;
    use->align = align;
    use->text = good ? cpp_text(l->arena, "%s", o.data ? o.data : "") : NULL;
    xdc_buffer_free(&o);
    use->unfit = !use->text;
    use->laid = true;
    use->laying = false;
    return !use->unfit;
}
static bool forward(const cpp_type *t, bool (*say)(void *, cpp_class_use *), void *context)
{
    for (; t; t = t->to) {
        if (t->kind == CPP_CLASS) return say(context, t->of);
        for (size_t i = 0; i < t->parameter_count; ++i)
            if (!forward(t->parameters[i], say, context)) return false;
    }
    return true;
}
typedef struct speaker {
    cpp_lifter *l;
    xdc_buffer *o;
} speaker;
static bool print_class(cpp_lifter *l, xdc_buffer *o, cpp_class_use *use);
static bool say_name(void *context, cpp_class_use *use)
{
    speaker *s = context;
    if (use->printed || use->laying || use->header) return true;
    use->laying = true; /* Its name is said now. */
    if (use->scope && !xdc_printf(s->o, "namespace%s%s { ", *use->scope ? " " : "", use->scope)) return false;
    return xdc_printf(s->o, "%s %s;%s\n", use->key && !strcmp(use->key, "class") ? "class" : "struct", use->last, use->scope ? " }" : "");
}
static bool print_class(cpp_lifter *l, xdc_buffer *o, cpp_class_use *use)
{
    speaker s = {l, o};
    if (use->header) use->printed = true;
    if (use->printed) return true;
    const xxdecompiler_cpp_class *k = use->index == CPP_NONE ? NULL : l->p->classes + use->index;
    const char *key = use->key && !strcmp(use->key, "class") ? "class" : "struct";
    if (!lay(l, use)) return cpp_give_up(l, "the parts of the class %s do not fit together", use->stated ? use->stated : use->name);
    for (size_t i = 0; k && i < k->base_count; ++i)
        if (!print_class(l, o, cpp_use_class(l, k->bases[i].type))) return false;
    for (const cpp_method *m = use->methods; m; m = m->next)
        for (size_t i = 0; i < m->parameter_count; ++i)
            if (m->parameters[i]->to && m->parameters[i]->to->kind == CPP_CLASS && m->parameters[i]->to->of != use && !forward(m->parameters[i], say_name, &s)) return false;
    use->printed = true;
    if (!xdc_append(o, "/* ")) return false;
    if (k) {
        if (!xdc_printf(o, "%s: described by the program.", use->stated ? use->stated : use->name)) return false;
        for (size_t t = 0; t < k->table_count; ++t)
            if (!(k->tables[t].offset ? xdc_printf(o, " For the part at %lld: 0x%llx.", (long long)k->tables[t].offset, (unsigned long long)k->tables[t].address) :
                                        xdc_printf(o, " Virtual functions at 0x%llx.", (unsigned long long)k->tables[t].address)))
                return false;
        if (k->type_info && !xdc_printf(o, " type_info at 0x%llx.", (unsigned long long)k->type_info)) return false;
    } else if (!xdc_printf(o, "%s: %s.", use->name, use->note ? use->note : "only its name is known")) return false;
    if (use->size && !xdc_printf(o, " Size %llu: %s.", (unsigned long long)use->size, use->why ? use->why : "stated")) return false;
    if (!xdc_append(o, use->size ? " */\n" : " Its size is not known. */\n")) return false;
    if (use->packed && !xdc_append(o, "#pragma pack(push, 4)\n")) return false;
    if ((use->scope && !xdc_printf(o, "namespace%s%s {\n", *use->scope ? " " : "", use->scope)) || !xdc_printf(o, "%s %s", key, use->last)) return false;
    for (size_t i = 0; k && i < k->base_count; ++i)
        if (!xdc_printf(o, "%s public %s%s", i ? "," : " :", k->bases[i].is_virtual ? "virtual " : "", cpp_use_class(l, k->bases[i].type)->name)) return false;
    if (!xdc_append(o, " {\n") || (!strcmp(key, "class") && !xdc_append(o, "public:\n")) || !xdc_append(o, use->text) || !xdc_append(o, use->scope ? "};\n}\n" : "};\n")) return false;
    if (use->packed && !xdc_append(o, "#pragma pack(pop)\n")) return false;
    if (use->size && !xdc_printf(o, "static_assert(sizeof(%s) == %llu, \"the size of %s\");\n", use->name, (unsigned long long)use->size, use->name)) return false;
    for (const cpp_field *f = use->fields; f; f = f->next)
        if (f->chosen && !xdc_printf(o, "static_assert(offsetof(%s, %s) == %lld, \"%s\");\n", use->name, f->name, (long long)f->offset, f->name)) return false;
    return xdc_append(o, "\n");
}
/* What the derived classes leave to their bases. */
void cpp_measure(cpp_lifter *l)
{
    /* What a class leaves to its last base may come from one derived from it. */
    bool changed = true;
    for (unsigned round = 0; changed && round < 32; ++round) {
        changed = false;
        for (cpp_class_use *use = l->uses; use; use = use->next) {
            const xxdecompiler_cpp_class *k = use->index == CPP_NONE ? NULL : l->p->classes + use->index;
            if (!k || !use->complete || use->laid || !k->base_count) continue;
            for (size_t i = 0; i < k->base_count; ++i) {
                cpp_class_use *b = cpp_use_class(l, k->bases[i].type);
                if (!b) continue;
                if (!b->complete) b->complete = changed = true;
                if (k->bases[i].is_virtual) continue;
                const size_t next = next_fixed(k, i);
                uint64_t to = next < k->base_count ? (uint64_t)k->bases[next].offset : use->limit ? use->limit : UINT64_MAX;
                if (next < k->base_count) {
                    const uint64_t room = to - (uint64_t)k->bases[i].offset;
                    if (!b->room || b->room > room) b->room = room;
                    continue;
                }
                for (const cpp_field *f = use->fields; f; f = f->next)
                    if (f->chosen && (uint64_t)f->offset < to) to = (uint64_t)f->offset;
                if (to != UINT64_MAX && to > (uint64_t)k->bases[i].offset && (!b->limit || b->limit > to - (uint64_t)k->bases[i].offset)) {
                    b->limit = to - (uint64_t)k->bases[i].offset;
                    changed = true;
                }
            }
        }
    }
}
static bool in_use(const cpp_lifter *l, const cpp_class_use *use)
{
    const cpp_name *n = l->f->names;
    while (n && n->of != use) n = n->next;
    return n != NULL;
}
bool cpp_print_classes(cpp_lifter *l, xdc_buffer *out)
{
    cpp_measure(l);
    for (cpp_class_use *use = l->uses; use; use = use->next)
        if (use->complete && (!use->library || in_use(l, use)) && !print_class(l, out, use)) return false;
    return true;
}

/* ---- The whole text --------------------------------------------------------- */
static bool print_extern(cpp_lifter *l, xdc_buffer *o, const cpp_name *n)
{
    const cpp_type *t = n->type;
    xdc_buffer name;
    xdc_buffer_init(&name, 65536);
    bool good = xdc_printf(&name, "%s%s%s(", t->convention ? t->convention : "", t->convention ? " " : "", name_text(l, n->text)) && print_parameters(&name, t->parameters, t->parameter_count, t->variadic) &&
                xdc_append(&name, ")") && xdc_printf(o, "extern \"C\" %s", n->no_return ? "[[noreturn]] " : "") && print_type(o, t->to, name.data) && xdc_append(o, n->throws ? " noexcept(false)" : "") && xdc_printf(o, ";%s%s\n", n->said ? " " : "", n->said ? n->said : "");
    xdc_buffer_free(&name);
    return good;
}
static const cpp_type *parameter_type(cpp_lifter *l, const cpp_name *v)
{
    if (!v->of) return v->type;
    cpp_type *k = cpp_new(l->arena, sizeof(*k)), *p = cpp_new(l->arena, sizeof(*p));
    if (!k || !p) return v->type;
    k->kind = CPP_CLASS;
    k->of = v->of;
    *p = *cpp_pointer_to(l->f, k);
    p->reference = v->is_reference;
    return p;
}
static bool print_definition(cpp_lifter *l, xdc_buffer *o)
{
    cpp_function *f = l->f;
    xdc_buffer head;
    bool good;
    /* The C++ entry point has C++ linkage and returns int even when
     * only an unsigned result register was recovered. */
    const bool entry = l->defines == CPP_DEFINES_FREE && !strcmp(l->defined_name, "main");
    xdc_buffer_init(&head, 1 << 20);
    if (l->defines == CPP_DEFINES_FREE) good = xdc_printf(&head, "%s%s%s(", f->type->convention ? f->type->convention : "", f->type->convention ? " " : "", name_text(l, l->defined_name));
    else good = xdc_printf(&head, "%s::%s%s(", l->owner->name, l->defines == CPP_DEFINES_DESTRUCTOR ? "~" : "", l->defines == CPP_DEFINES_METHOD ? l->method->name : l->owner->last);
    for (size_t i = l->first_parameter; good && i < f->parameter_count; ++i) good = (i == l->first_parameter || xdc_append(&head, ", ")) && print_type(&head, parameter_type(l, f->parameters[i]), name_text(l, f->parameters[i]->text));
    if (good && f->type->variadic) good = xdc_append(&head, f->parameter_count > l->first_parameter ? ", ..." : "...");
    if (good && l->defines == CPP_DEFINES_FREE && !f->parameter_count && !f->type->variadic) good = xdc_append(&head, "void");
    good = good && xdc_append(&head, ")") && (!l->method || !l->method->is_const || l->defines != CPP_DEFINES_METHOD || xdc_append(&head, " const")) && (!l->is_noexcept || xdc_append(&head, " noexcept"));
    /* Visual C++ with /EHsc destroys nothing when an exception leaves a function with C linkage, unless that says that it throws. */
    if (good && l->throws_out && !l->is_noexcept && l->defines == CPP_DEFINES_FREE && l->c_linkage) good = xdc_append(&head, " noexcept(false)");
    if (good && l->defines == CPP_DEFINES_FREE && l->c_linkage && !entry) good = xdc_append(o, "extern \"C\" ");
    if (good && entry) good = xdc_printf(o, "int %s", head.data);
    else good = good && (l->drop_result ? xdc_append(o, head.data) : print_type(o, f->type->to, head.data));
    xdc_buffer_free(&head);
    for (size_t i = 0; good && i < l->initializer_count; ++i)
        good = xdc_printf(o, "%s%s(", i ? ", " : "\n    : ", l->initializers[i].of->name) && list(l, o, l->initializers[i].call) && xdc_append(o, ")");
    return good && xdc_append(o, "\n") && block(l, o, f->body, 0) && xdc_append(o, "\n");
}
bool cpp_print(cpp_lifter *l, xdc_buffer *out)
{
    cpp_function *f = l->f;
    xdc_buffer text;
    speaker s = {l, out};
    if (!l->plain) retype(l, f->body);
    for (size_t i = 0; i < l->initializer_count; ++i) {
        cpp_node *c = l->initializers[i].call;
        for (size_t j = 0; j < c->count; ++j)
            if (!legal(f, c->items + j)) return cpp_give_up(l, "a call without a prototype");
    }
    if (!legal(f, &f->body)) return cpp_give_up(l, "a call without a prototype");
    if (has_label(f->body) && !split_starts(l, f->body, true)) return cpp_give_up(l, "a jump past an array with values");
    bool uses_stdexcept = false;
    for (const cpp_class_use *use = l->uses; use; use = use->next) {
        if (!use->header) continue;
        if (!strcmp(use->header, "new")) l->uses_new = true;
        else if (!strcmp(use->header, "typeinfo")) l->uses_typeinfo = true;
        else if (!strcmp(use->header, "exception")) l->uses_exception = true;
        else uses_stdexcept = true;
    }
    xdc_buffer_init(&text, out->limit);
    bool good = print_definition(l, &text);
    for (size_t i = 0; good && i < f->header_count; ++i) {
        const char *h = f->headers[i];
        good = !strcmp(h, "#include <stdbool.h>") || xdc_printf(out, "%s\n", h);
    }
    good = good && (l->plain || xdc_append(out, "#include <stddef.h>\n")) && (!l->uses_new || xdc_append(out, "#include <new>\n")) && (!l->uses_typeinfo || xdc_append(out, "#include <typeinfo>\n")) && (!l->uses_exception || xdc_append(out, "#include <exception>\n")) && (!uses_stdexcept || xdc_append(out, "#include <stdexcept>\n")) && (!l->uses_runtime || xdc_append(out, "#include <cxxabi.h>\n#include <typeinfo>\n")) &&
           (!l->uses_intrinsics || xdc_append(out, "#include <intrin.h>\n")) && (!l->helpers || xdc_append(out, "#include <string.h>\n")) && xdc_append(out, "\n");
    for (size_t i = 0; good && i < sizeof(helpers) / sizeof(*helpers); ++i)
        if (l->helpers >> i & 1) good = xdc_append(out, helpers[i].text);
    good = good && (!l->helpers || xdc_append(out, "\n")) && (!l->enums || (xdc_append(out, l->enums) && xdc_append(out, "\n"))) && cpp_print_classes(l, out);
    /* Classes only pointed to. */
    for (size_t i = 0; good && i < f->parameter_count; ++i)
        if (f->parameters[i]->of) good = say_name(&s, f->parameters[i]->of);
    for (const cpp_name *n = f->names; good && n; n = n->next)
        if (n->kind == CPP_LOCAL && n->of) good = say_name(&s, n->of);
    /* The first declared comes first. */
    size_t count = 0;
    for (const cpp_name *n = f->names; n; n = n->next) ++count;
    const cpp_name **order = cpp_new(l->arena, (count + 1) * sizeof(*order));
    if (!order) good = false;
    else {
        size_t i = count;
        for (const cpp_name *n = f->names; n; n = n->next) order[--i] = n;
        for (i = 0; good && i < count; ++i)
            if (order[i]->kind == CPP_CALLEE && order[i]->mentioned) good = print_extern(l, out, order[i]);
    }
    for (const cpp_mention *m = l->mentions; good && m; m = m->next)
        if (m->address) good = xdc_printf(out, "/* %s: 0x%llx */\n", m->text, (unsigned long long)m->address);
    for (size_t i = 0; good && i < f->comment_count; ++i)
        if (!l->p->itanium || strncmp(f->comments[i], "/* _Interlocked", 15)) good = xdc_printf(out, "%s\n", f->comments[i]); /* There the own names of GCC and Clang stand in the text. */
    for (size_t i = 0; good && i < l->note_count; ++i) good = xdc_append(out, "/* ") && xdc_append(out, l->notes[i]) && xdc_append(out, " */\n");
    good = good && xdc_append_n(out, text.data ? text.data : "", text.size);
    xdc_buffer_free(&text);
    return good;
}
