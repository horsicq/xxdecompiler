/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_cpp_tree.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *cpp_new(xdc_arena *arena, size_t size)
{
    void *p = xdc_arena_alloc(arena, size ? size : 1);
    if (p) memset(p, 0, size ? size : 1);
    return p;
}
char *cpp_text(xdc_arena *arena, const char *format, ...)
{
    va_list list, again;
    va_start(list, format);
    va_copy(again, list);
    const int size = vsnprintf(NULL, 0, format, list);
    char *text = size < 0 ? NULL : cpp_new(arena, (size_t)size + 1);
    if (text) vsnprintf(text, (size_t)size + 1, format, again);
    va_end(again);
    va_end(list);
    return text;
}

/* ---- Types --------------------------------------------------------------- */
static const struct scalar {
    const char *name;
    cpp_type_kind kind;
    unsigned size; /* 0: a pointer's. */
    bool is_signed;
} scalars[] = {
    {"void", CPP_VOID, 0, false}, {"bool", CPP_BOOL, 1, false}, {"_Bool", CPP_BOOL, 1, false}, {"char", CPP_INTEGER, 1, true},
    {"int8_t", CPP_INTEGER, 1, true}, {"uint8_t", CPP_INTEGER, 1, false}, {"int16_t", CPP_INTEGER, 2, true}, {"uint16_t", CPP_INTEGER, 2, false},
    {"int32_t", CPP_INTEGER, 4, true}, {"uint32_t", CPP_INTEGER, 4, false}, {"int64_t", CPP_INTEGER, 8, true}, {"uint64_t", CPP_INTEGER, 8, false},
    {"uintptr_t", CPP_INTEGER, 0, false}, {"intptr_t", CPP_INTEGER, 0, true}, {"size_t", CPP_INTEGER, 0, false}, {"ptrdiff_t", CPP_INTEGER, 0, true},
    {"int", CPP_INTEGER, 4, true}, {"unsigned int", CPP_INTEGER, 4, false}, {"unsigned", CPP_INTEGER, 4, false}, {"short", CPP_INTEGER, 2, true}, {"unsigned short", CPP_INTEGER, 2, false},
    {"signed char", CPP_INTEGER, 1, true}, {"unsigned char", CPP_INTEGER, 1, false}, {"long long", CPP_INTEGER, 8, true}, {"long", CPP_INTEGER, 4, true}, {"unsigned long long", CPP_INTEGER, 8, false},
    {"float", CPP_REAL, 4, true}, {"double", CPP_REAL, 8, true}, {"long double", CPP_REAL, 16, true}, {"wchar_t", CPP_INTEGER, 2, false},
    {"va_list", CPP_NAMED, 0, false}, {"__int128", CPP_NAMED, 16, true}, {"unsigned __int128", CPP_NAMED, 16, false},
};
static const char *const type_words[] = {"void", "bool", "_Bool", "char", "int8_t", "uint8_t", "int16_t", "uint16_t", "int32_t", "uint32_t", "int64_t", "uint64_t", "uintptr_t", "intptr_t", "size_t",
                                         "ptrdiff_t", "int", "unsigned", "signed", "short", "long", "float", "double", "wchar_t", "va_list", "__int128", "const", "volatile"};
static bool type_word(const char *word)
{
    for (size_t i = 0; i < sizeof(type_words) / sizeof(*type_words); ++i)
        if (!strcmp(type_words[i], word)) return true;
    return !strncmp(word, "__m", 3) && isdigit((unsigned char)word[3]);
}
const cpp_type *cpp_scalar(const cpp_function *f, const char *name)
{
    cpp_type *t;
    for (size_t i = 0; i < sizeof(scalars) / sizeof(*scalars); ++i) {
        if (strcmp(scalars[i].name, name)) continue;
        if ((t = cpp_new(f->arena, sizeof(*t))) == NULL) return NULL;
        t->kind = scalars[i].kind;
        t->size = scalars[i].size ? scalars[i].size : t->kind == CPP_INTEGER ? f->pointer : 0;
        t->is_signed = scalars[i].is_signed;
        t->name = scalars[i].name;
        return t;
    }
    if (strncmp(name, "__m", 3) || (t = cpp_new(f->arena, sizeof(*t))) == NULL) return NULL;
    t->kind = CPP_NAMED;
    t->name = cpp_text(f->arena, "%s", name);
    return t;
}
const cpp_type *cpp_pointer_to(const cpp_function *f, const cpp_type *to)
{
    cpp_type *t = cpp_new(f->arena, sizeof(*t));
    if (!t) return NULL;
    t->kind = CPP_POINTER;
    t->size = f->pointer;
    t->to = to;
    return t;
}
bool cpp_same_type(const cpp_type *a, const cpp_type *b)
{
    if (a == b) return true;
    if (!a || !b || a->kind != b->kind || a->is_const != b->is_const || a->is_volatile != b->is_volatile) return false;
    switch (a->kind) {
        case CPP_VOID:
        case CPP_BOOL: return true;
        case CPP_INTEGER:
        case CPP_REAL: return a->size == b->size && a->is_signed == b->is_signed && !strcmp(a->name, b->name);
        case CPP_NAMED: return !strcmp(a->name, b->name);
        case CPP_POINTER: return cpp_same_type(a->to, b->to);
        case CPP_ARRAY: return a->count == b->count && cpp_same_type(a->to, b->to);
        case CPP_CLASS: return a->of == b->of;
        case CPP_FUNCTION:
            if (!cpp_same_type(a->to, b->to) || a->parameter_count != b->parameter_count || a->variadic != b->variadic || !a->convention != !b->convention ||
                (a->convention && strcmp(a->convention, b->convention)))
                return false;
            for (size_t i = 0; i < a->parameter_count; ++i)
                if (!cpp_same_type(a->parameters[i], b->parameters[i])) return false;
            return true;
    }
    return false;
}
bool cpp_is_pointer(const cpp_type *t) { return t && (t->kind == CPP_POINTER || t->kind == CPP_ARRAY || t->kind == CPP_FUNCTION); }

/* ---- Tokens -------------------------------------------------------------- */
typedef enum token_kind { END, WORD, NUMBER, TEXT, SIGN, COMMENT, HEADER } token_kind;
typedef struct token {
    token_kind kind;
    const char *text; /* Zero-ended. */
} token;
typedef struct reader {
    cpp_function *f;
    token *tokens;
    size_t count, at;
    unsigned depth;
    const cpp_type *result; /* Of the function being read. */
} reader;
enum { DEPTH = 1500 };

static bool fail(reader *r, const char *format, const char *what)
{
    if (!r->f->problem[0]) snprintf(r->f->problem, sizeof(r->f->problem), format, what);
    return false;
}
static bool scan(reader *r, const char *p)
{
    static const char *const signs[] = {"<<=", ">>=", "...", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "->"};
    size_t room = strlen(p) / 2 + 16;
    bool line = true;
    r->tokens = cpp_new(r->f->arena, room * sizeof(*r->tokens));
    while (r->tokens && *p) {
        const char *q = p;
        token_kind kind = SIGN;
        if (*p == '\n') line = true;
        if (isspace((unsigned char)*p)) {
            ++p;
            continue;
        }
        if (*p == '#' && line) {
            kind = HEADER;
            while (*q && *q != '\n') ++q;
        } else if (p[0] == '/' && p[1] == '*') {
            const char *end = strstr(p + 2, "*/");
            if (!end) return fail(r, "%s", "a comment without an end");
            kind = COMMENT;
            q = end + 2;
        } else if (isalpha((unsigned char)*p) || *p == '_') {
            kind = WORD;
            while (isalnum((unsigned char)*q) || *q == '_') ++q;
        } else if (isdigit((unsigned char)*p) || (*p == '.' && isdigit((unsigned char)p[1]))) {
            kind = NUMBER;
            const bool hex = p[0] == '0' && (p[1] == 'x' || p[1] == 'X');
            while (isalnum((unsigned char)*q) || *q == '.' || ((*q == '+' || *q == '-') && (hex ? q[-1] == 'p' || q[-1] == 'P' : q[-1] == 'e' || q[-1] == 'E'))) ++q;
        } else if (*p == '"' || *p == '\'') {
            kind = TEXT;
            for (++q; *q && *q != *p; ++q)
                if (*q == '\\' && q[1]) ++q;
            if (!*q) return fail(r, "%s", "a string without an end");
            ++q;
        } else {
            q = p + 1;
            for (size_t i = 0; i < sizeof(signs) / sizeof(*signs); ++i)
                if (!strncmp(p, signs[i], strlen(signs[i]))) {
                    q = p + strlen(signs[i]);
                    break;
                }
        }
        line = false;
        if (r->count + 1 >= room) {
            token *grown = cpp_new(r->f->arena, 2 * room * sizeof(*grown));
            if (!grown) return false;
            memcpy(grown, r->tokens, r->count * sizeof(*grown));
            r->tokens = grown;
            room *= 2;
        }
        r->tokens[r->count].kind = kind;
        if ((r->tokens[r->count++].text = cpp_text(r->f->arena, "%.*s", (int)(q - p), p)) == NULL) return false;
        p = q;
    }
    if (r->tokens) r->tokens[r->count] = (token){END, ""};
    return r->tokens != NULL;
}
static const token *peek(const reader *r, size_t ahead) { return r->tokens + (r->at + ahead < r->count ? r->at + ahead : r->count); }
static bool is(const reader *r, const char *text)
{
    const token *t = peek(r, 0);
    return (t->kind == SIGN || t->kind == WORD) && !strcmp(t->text, text);
}
static bool take(reader *r, const char *text)
{
    if (!is(r, text)) return false;
    ++r->at;
    return true;
}
static bool need(reader *r, const char *text)
{
    if (take(r, text)) return true;
    char what[96];
    snprintf(what, sizeof(what), "\"%.24s\" where \"%s\" was expected", peek(r, 0)->text, text);
    return fail(r, "%s", what);
}

/* ---- Names --------------------------------------------------------------- */
static cpp_name *find(const cpp_function *f, const char *text)
{
    for (cpp_name *n = f->names; n; n = n->next)
        if (!strcmp(n->text, text)) return n;
    return NULL;
}
static cpp_name *add_name(cpp_function *f, const char *text, cpp_name_kind kind, const cpp_type *type)
{
    cpp_name *n = cpp_new(f->arena, sizeof(*n));
    if (!n) return NULL;
    n->text = text;
    n->kind = kind;
    n->type = type;
    n->next = f->names;
    f->names = n;
    return n;
}

/* ---- Nodes --------------------------------------------------------------- */
cpp_node *cpp_node_new(const cpp_function *f, cpp_node_kind kind, const cpp_type *type)
{
    cpp_node *x = cpp_new(f->arena, sizeof(*x));
    if (x) x->kind = kind, x->type = type;
    return x;
}
cpp_node *cpp_number(const cpp_function *f, uint64_t value)
{
    cpp_node *x = cpp_node_new(f, CPP_NUMBER, cpp_scalar(f, value >> 32 ? "uint64_t" : value >> 31 ? "uint32_t" : "int32_t"));
    if (!x) return NULL;
    x->value = value;
    x->text = cpp_text(f->arena, value < 10 ? "%llu" : "0x%llx", (unsigned long long)value);
    return x;
}
cpp_node *cpp_cast_to(const cpp_function *f, const cpp_type *type, cpp_node *a)
{
    cpp_node *x = cpp_node_new(f, CPP_CAST, type);
    if (x) x->a = a;
    return x;
}
cpp_node *cpp_name_node(const cpp_function *f, cpp_name *name)
{
    cpp_node *x = cpp_node_new(f, CPP_NAME, name->type);
    if (x) x->name = name, x->text = name->text;
    return x;
}
static const cpp_type *decayed(const cpp_function *f, const cpp_type *t)
{
    return t && t->kind == CPP_ARRAY ? cpp_pointer_to(f, t->to) : t && t->kind == CPP_FUNCTION ? cpp_pointer_to(f, t) : t;
}
static const cpp_type *promoted(const cpp_function *f, const cpp_type *t)
{
    return t && (t->kind == CPP_BOOL || (t->kind == CPP_INTEGER && t->size < 4)) ? cpp_scalar(f, "int32_t") : t;
}
static const cpp_type *arithmetic(const cpp_function *f, const cpp_type *a, const cpp_type *b)
{
    a = promoted(f, a);
    b = promoted(f, b);
    if (!a || !b) return NULL;
    if (a->kind == CPP_REAL || b->kind == CPP_REAL) return a->kind != CPP_REAL ? b : b->kind != CPP_REAL || a->size >= b->size ? a : b;
    if (a->kind != CPP_INTEGER || b->kind != CPP_INTEGER) return NULL;
    if (a->size != b->size) return a->size > b->size ? a : b;
    return a->is_signed ? b : a;
}
const cpp_type *cpp_type_of(const cpp_function *f, const cpp_node *x)
{
    const cpp_type *a = x->a ? x->a->type : NULL, *b = x->b ? x->b->type : NULL;
    switch (x->kind) {
        case CPP_CALL: return a && a->kind == CPP_FUNCTION ? a->to : a && a->kind == CPP_POINTER && a->to && a->to->kind == CPP_FUNCTION ? a->to->to : NULL;
        case CPP_INDEX: return cpp_is_pointer(a) ? a->to : cpp_is_pointer(b) ? b->to : NULL;
        case CPP_UNARY:
            if (x->op[0] == '*') return cpp_is_pointer(a) ? a->kind == CPP_FUNCTION ? a : a->to : NULL;
            if (x->op[0] == '&') return a ? cpp_pointer_to(f, a) : NULL;
            if (x->op[0] == '!') return cpp_scalar(f, "int32_t");
            if (x->op[1]) return a; /* ++ -- */
            return promoted(f, a);
        case CPP_POSTFIX:
        case CPP_ASSIGN: return a;
        case CPP_BINARY:
            if (strchr("<>=!", x->op[0]) && strcmp(x->op, "<<") && strcmp(x->op, ">>")) return cpp_scalar(f, "int32_t");
            if (!strcmp(x->op, "&&") || !strcmp(x->op, "||")) return cpp_scalar(f, "int32_t");
            if (!strcmp(x->op, "<<") || !strcmp(x->op, ">>")) return promoted(f, a);
            if (x->op[0] == ',') return b;
            if (cpp_is_pointer(a) && cpp_is_pointer(b)) return cpp_scalar(f, "ptrdiff_t");
            if (cpp_is_pointer(a)) return decayed(f, a);
            if (cpp_is_pointer(b)) return decayed(f, b);
            return arithmetic(f, a, b);
        case CPP_TERNARY: {
            const cpp_type *c = x->c ? x->c->type : NULL;
            if (cpp_is_pointer(b)) return decayed(f, b);
            if (cpp_is_pointer(c)) return decayed(f, c);
            if (b && c && b->kind == CPP_VOID) return b;
            return b && c && cpp_same_type(b, c) ? promoted(f, b) : arithmetic(f, b, c);
        }
        default: return x->type;
    }
}

/* ---- Declarators --------------------------------------------------------- */
static bool at_type(const reader *r, size_t ahead)
{
    const token *t = peek(r, ahead);
    return t->kind == WORD && type_word(t->text);
}
static const cpp_type *read_base(reader *r)
{
    char spelled[64] = "";
    bool is_const = false, is_volatile = false;
    while (at_type(r, 0)) {
        const char *word = peek(r, 0)->text;
        ++r->at;
        if (!strcmp(word, "const")) {
            is_const = true;
            continue;
        }
        if (!strcmp(word, "volatile")) {
            is_volatile = true;
            continue;
        }
        if (strlen(spelled) + strlen(word) + 2 > sizeof(spelled)) return fail(r, "%s", "an unknown type"), NULL;
        if (spelled[0]) strcat(spelled, " ");
        strcat(spelled, word);
        if (strcmp(word, "unsigned") && strcmp(word, "signed") && strcmp(word, "long") && strcmp(word, "short")) break;
    }
    /* Only Microsoft's intrinsics take a "long", by address: 32 bits there. */
    const cpp_type *t = spelled[0] && (is_volatile || strcmp(spelled, "long")) ? cpp_scalar(r->f, spelled) : NULL;
    if (!t) return fail(r, "the type \"%s\"", spelled[0] ? spelled : peek(r, 0)->text), NULL;
    while (take(r, "const")) is_const = true;
    if (!is_const && !is_volatile) return t;
    cpp_type *c = cpp_new(r->f->arena, sizeof(*c));
    if (c) *c = *t, c->is_const = is_const, c->is_volatile = is_volatile;
    return c;
}
static bool convention_word(const char *word) { return !strcmp(word, "__fastcall") || !strcmp(word, "__thiscall") || !strcmp(word, "__stdcall") || !strcmp(word, "__cdecl") || !strcmp(word, "__vectorcall"); }
static const cpp_type *read_declarator(reader *r, const cpp_type *t, const char **name, cpp_type **inner);
/* "(uint32_t, void *)", behind the opening parenthesis. */
static bool read_parameters(reader *r, cpp_type *function, const char ***names)
{
    const cpp_type *types[256];
    const char *found[256];
    size_t n = 0;
    if (take(r, ")")) {
        function->unstated = true;
        return true;
    }
    if (is(r, "void") && !strcmp(peek(r, 1)->text, ")")) {
        r->at += 2;
        return true;
    }
    do {
        if (take(r, "...")) {
            function->variadic = true;
            break;
        }
        if (n == 256) return fail(r, "%s", "too many parameters");
        found[n] = NULL;
        const cpp_type *base = read_base(r);
        if (!base || (types[n] = read_declarator(r, base, found + n, NULL)) == NULL) return false;
        ++n;
    } while (take(r, ","));
    if (!need(r, ")")) return false;
    function->parameters = cpp_new(r->f->arena, (n + 1) * sizeof(*function->parameters));
    if (!function->parameters) return false;
    memcpy((void *)function->parameters, types, n * sizeof(*types));
    function->parameter_count = n;
    if (names) {
        if ((*names = cpp_new(r->f->arena, (n + 1) * sizeof(**names))) == NULL) return false;
        memcpy((void *)*names, found, n * sizeof(*found));
    }
    return true;
}
static const cpp_type *read_suffix(reader *r, const cpp_type *t)
{
    if (take(r, "[")) {
        cpp_type *a = cpp_new(r->f->arena, sizeof(*a));
        if (!a) return NULL;
        if (peek(r, 0)->kind != NUMBER) return fail(r, "%s", "an array without a size"), NULL;
        a->count = strtoull(peek(r, 0)->text, NULL, 0);
        ++r->at;
        if (!need(r, "]")) return NULL;
        a->kind = CPP_ARRAY;
        if ((a->to = read_suffix(r, t)) == NULL) return NULL;
        a->size = (unsigned)(a->count * a->to->size);
        return a;
    }
    if (take(r, "(")) {
        cpp_type *function = cpp_new(r->f->arena, sizeof(*function));
        if (!function) return NULL;
        function->kind = CPP_FUNCTION;
        function->to = t;
        return read_parameters(r, function, NULL) ? function : NULL;
    }
    return t;
}
static const cpp_type *read_declarator(reader *r, const cpp_type *t, const char **name, cpp_type **inner)
{
    (void)inner;
    while (t && take(r, "*")) {
        t = cpp_pointer_to(r->f, t);
        while (t && take(r, "const")) {
            cpp_type *c = cpp_new(r->f->arena, sizeof(*c));
            if (c) *c = *t, c->is_const = true;
            t = c;
        }
    }
    if (!t) return NULL;
    if (is(r, "(") && (!strcmp(peek(r, 1)->text, "*") || convention_word(peek(r, 1)->text))) {
        /* RESULT (convention *name)(parameters) */
        const char *convention = NULL;
        unsigned stars = 0;
        uint64_t count = 0;
        bool array = false;
        ++r->at;
        if (convention_word(peek(r, 0)->text)) convention = peek(r, 0)->text, ++r->at;
        while (take(r, "*")) ++stars;
        if (peek(r, 0)->kind == WORD && name) *name = peek(r, 0)->text, ++r->at;
        if (take(r, "[")) {
            array = true;
            count = strtoull(peek(r, 0)->text, NULL, 0);
            ++r->at;
            if (!need(r, "]")) return NULL;
        }
        if (!need(r, ")")) return NULL;
        const cpp_type *f = read_suffix(r, t);
        if (!f) return NULL;
        if (f->kind == CPP_FUNCTION && convention && strcmp(convention, "__cdecl")) {
            cpp_type *c = cpp_new(r->f->arena, sizeof(*c));
            if (!c) return NULL;
            *c = *f;
            c->convention = convention;
            f = c;
        }
        while (f && stars--) f = cpp_pointer_to(r->f, f);
        if (f && array) {
            cpp_type *a = cpp_new(r->f->arena, sizeof(*a));
            if (!a) return NULL;
            a->kind = CPP_ARRAY, a->to = f, a->count = count, a->size = (unsigned)(count * f->size);
            f = a;
        }
        return f;
    }
    if (peek(r, 0)->kind == WORD && name) *name = peek(r, 0)->text, ++r->at;
    /* A parameter list only follows a function's own name, which is read elsewhere. */
    return is(r, "[") ? read_suffix(r, t) : t;
}

/* ---- Expressions --------------------------------------------------------- */
static cpp_node *read_assignment(reader *r);
static cpp_node *read_expression(reader *r);
static cpp_node *finish(reader *r, cpp_node *x)
{
    if (x) x->type = cpp_type_of(r->f, x);
    return x;
}
static bool read_arguments(reader *r, cpp_node *x, const char *end)
{
    cpp_node *found[256];
    if (!take(r, end)) {
        do {
            if (x->count == 256) return fail(r, "%s", "too many arguments");
            if ((found[x->count] = read_assignment(r)) == NULL) return false;
            ++x->count;
        } while (take(r, ","));
        if (!need(r, end)) return false;
    }
    x->items = cpp_new(r->f->arena, (x->count + 1) * sizeof(*x->items));
    if (x->items && x->count) memcpy(x->items, found, x->count * sizeof(*found));
    return x->items != NULL;
}
static const cpp_type *number_type(reader *r, const char *text, uint64_t *value)
{
    const bool hex = text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
    const char *end = text + strlen(text);
    char *stop;
    if (strpbrk(text, hex ? ".pP" : ".eE")) return cpp_scalar(r->f, end[-1] == 'f' || end[-1] == 'F' ? "float" : end[-1] == 'L' || end[-1] == 'l' ? "long double" : "double");
    if (!hex && (end[-1] == 'f' || end[-1] == 'F')) return cpp_scalar(r->f, "float");
    *value = strtoull(text, &stop, 0);
    bool is_unsigned = false, is_long = false;
    for (; *stop; ++stop) {
        if (*stop == 'u' || *stop == 'U') is_unsigned = true;
        else if (*stop == 'l' || *stop == 'L') is_long = true;
        else return NULL;
    }
    if (!is_long && !(*value >> 31)) return cpp_scalar(r->f, is_unsigned ? "uint32_t" : "int32_t");
    if (!is_long && !(*value >> 32) && (hex || is_unsigned)) return cpp_scalar(r->f, "uint32_t");
    return cpp_scalar(r->f, is_unsigned || *value >> 63 ? "uint64_t" : "int64_t");
}
/* What the driver's or the compiler's own functions return. */
static const struct known {
    const char *name, *result;
} known[] = {
    {"FLOAT4_BITS", "float"}, {"FLOAT8_BITS", "double"}, {"FLOAT4_RAW_BITS", "uint32_t"}, {"FLOAT8_RAW_BITS", "uint64_t"}, {"UINT64_C", "uint64_t"}, {"INT64_C", "int64_t"},
    {"FLOAT10_COMPARE", "uint8_t"}, {"FLOAT8_COMPARE", "uint8_t"}, {"FLOAT4_COMPARE", "uint8_t"},
    {"__builtin_unreachable", "void"}, {"__builtin_trap", "void"}, {"__debugbreak", "void"}, {"va_start", "void"}, {"va_end", "void"}, {"fma", "double"}, {"fmaf", "float"},
    {"sqrt", "double"}, {"sqrtf", "float"}, {"fabs", "double"}, {"fabsf", "float"}, {"floor", "double"}, {"ceil", "double"}, {"trunc", "double"}, {"rint", "double"}, {"nearbyint", "double"},
    {"floorf", "float"}, {"ceilf", "float"}, {"truncf", "float"}, {"rintf", "float"}, {"nearbyintf", "float"}, {"fmin", "double"}, {"fmax", "double"}, {"memcpy", NULL}, {"memset", NULL}, {"memmove", NULL},
    {"__readgsqword", "uint64_t"}, {"__readfsdword", "uint32_t"},
};
static cpp_node *read_primary(reader *r)
{
    const token *t = peek(r, 0);
    cpp_node *x;
    if (take(r, "(")) {
        x = read_expression(r);
        return x && need(r, ")") ? x : NULL;
    }
    ++r->at;
    if (t->kind == NUMBER) {
        if ((x = cpp_node_new(r->f, CPP_NUMBER, NULL)) == NULL) return NULL;
        x->text = t->text;
        x->type = number_type(r, t->text, &x->value);
        return x->type ? x : (fail(r, "the number %s", t->text), NULL);
    }
    if (t->kind == TEXT) {
        const cpp_type *c = cpp_scalar(r->f, "char");
        if (!c || (x = cpp_node_new(r->f, CPP_STRING, NULL)) == NULL) return NULL;
        x->text = t->text;
        if (t->text[0] == '"') {
            cpp_type *k = cpp_new(r->f->arena, sizeof(*k));
            if (!k) return NULL;
            *k = *c;
            k->is_const = true;
            x->type = cpp_pointer_to(r->f, k);
            while (peek(r, 0)->kind == TEXT && peek(r, 0)->text[0] == '"') {
                x->text = cpp_text(r->f->arena, "%s %s", x->text, peek(r, 0)->text);
                ++r->at;
            }
        } else x->type = c;
        return x;
    }
    if (t->kind == WORD) {
        cpp_name *n = find(r->f, t->text);
        if (n) return cpp_name_node(r->f, n);
        if (!strcmp(t->text, "true") || !strcmp(t->text, "false")) {
            x = cpp_node_new(r->f, CPP_VERBATIM, cpp_scalar(r->f, "bool"));
            if (x) x->text = t->text;
            return x;
        }
        /* A function of the compiler's: only ever called. */
        if (!is(r, "(")) return fail(r, "the unknown name %s", t->text), NULL;
        cpp_type *type = cpp_new(r->f->arena, sizeof(*type));
        if (!type || (x = cpp_node_new(r->f, CPP_VERBATIM, type)) == NULL) return NULL;
        type->kind = CPP_FUNCTION;
        type->unstated = true;
        for (size_t i = 0; i < sizeof(known) / sizeof(*known); ++i)
            if (!strcmp(known[i].name, t->text) && known[i].result) type->to = cpp_scalar(r->f, known[i].result);
        x->text = t->text;
        return x;
    }
    return fail(r, "\"%s\"", t->text), NULL;
}
static cpp_node *read_postfix(reader *r)
{
    cpp_node *x = read_primary(r), *y;
    while (x) {
        if (take(r, "[")) {
            if ((y = cpp_node_new(r->f, CPP_INDEX, NULL)) == NULL) return NULL;
            y->a = x;
            if ((y->b = read_expression(r)) == NULL || !need(r, "]")) return NULL;
        } else if (take(r, "(")) {
            if ((y = cpp_node_new(r->f, CPP_CALL, NULL)) == NULL) return NULL;
            y->a = x;
            if (!read_arguments(r, y, ")")) return NULL;
        } else if (is(r, "++") || is(r, "--")) {
            if ((y = cpp_node_new(r->f, CPP_POSTFIX, NULL)) == NULL) return NULL;
            strcpy(y->op, peek(r, 0)->text);
            ++r->at;
            y->a = x;
        } else if (is(r, ".") || is(r, "->")) return fail(r, "%s", "a member of a structure"), NULL;
        else return x;
        x = finish(r, y);
    }
    return NULL;
}
static cpp_node *read_unary(reader *r)
{
    const token *t = peek(r, 0);
    cpp_node *x = NULL;
    if (++r->depth > DEPTH) return fail(r, "%s", "expressions nested too deeply"), NULL;
    if (is(r, "(") && at_type(r, 1)) {
        ++r->at;
        const cpp_type *base = read_base(r), *type = base ? read_declarator(r, base, NULL, NULL) : NULL;
        if (type && need(r, ")")) {
            if (is(r, "{")) return fail(r, "%s", "a value of a structure"), NULL;
            cpp_node *a = read_unary(r);
            if (a) x = cpp_cast_to(r->f, type, a);
        }
    } else if (t->kind == SIGN && strchr("*&-+!~", t->text[0]) && (!t->text[1] || !strcmp(t->text, "++") || !strcmp(t->text, "--"))) {
        ++r->at;
        if ((x = cpp_node_new(r->f, CPP_UNARY, NULL)) != NULL) {
            strcpy(x->op, t->text);
            x->a = read_unary(r);
            x = x->a ? finish(r, x) : NULL;
        }
    } else if (is(r, "sizeof")) fail(r, "%s", "sizeof");
    else x = read_postfix(r);
    --r->depth;
    return x;
}
static unsigned precedence(const token *t)
{
    static const struct level {
        const char *op;
        unsigned at;
    } levels[] = {{"*", 10}, {"/", 10}, {"%", 10}, {"+", 9}, {"-", 9}, {"<<", 8}, {">>", 8}, {"<", 7}, {">", 7}, {"<=", 7}, {">=", 7}, {"==", 6}, {"!=", 6}, {"&", 5}, {"^", 4}, {"|", 3}, {"&&", 2}, {"||", 1}};
    if (t->kind != SIGN) return 0;
    for (size_t i = 0; i < sizeof(levels) / sizeof(*levels); ++i)
        if (!strcmp(levels[i].op, t->text)) return levels[i].at;
    return 0;
}
static cpp_node *read_binary(reader *r, unsigned least)
{
    cpp_node *x = read_unary(r);
    while (x) {
        const token *t = peek(r, 0);
        const unsigned level = precedence(t);
        if (!level || level < least) return x;
        ++r->at;
        cpp_node *y = cpp_node_new(r->f, CPP_BINARY, NULL);
        if (!y) return NULL;
        strcpy(y->op, t->text);
        y->a = x;
        if ((y->b = read_binary(r, level + 1)) == NULL) return NULL;
        x = finish(r, y);
    }
    return NULL;
}
static cpp_node *read_assignment(reader *r)
{
    cpp_node *x, *y = NULL;
    if (++r->depth > DEPTH) return fail(r, "%s", "expressions nested too deeply"), NULL;
    x = read_binary(r, 1);
    if (x && take(r, "?")) {
        if ((y = cpp_node_new(r->f, CPP_TERNARY, NULL)) == NULL) return NULL;
        y->a = x;
        if ((y->b = read_expression(r)) == NULL || !need(r, ":") || (y->c = read_assignment(r)) == NULL) return NULL;
        x = finish(r, y);
    } else if (x) {
        const token *t = peek(r, 0);
        const size_t n = strlen(t->text);
        if (t->kind == SIGN && t->text[n - 1] == '=' && strcmp(t->text, "==") && strcmp(t->text, "!=") && strcmp(t->text, "<=") && strcmp(t->text, ">=")) {
            ++r->at;
            if ((y = cpp_node_new(r->f, CPP_ASSIGN, NULL)) == NULL) return NULL;
            strcpy(y->op, t->text);
            y->a = x;
            if ((y->b = read_assignment(r)) == NULL) return NULL;
            x = finish(r, y);
        }
    }
    --r->depth;
    return x;
}
static cpp_node *read_expression(reader *r)
{
    cpp_node *x = read_assignment(r);
    while (x && take(r, ",")) {
        cpp_node *y = cpp_node_new(r->f, CPP_BINARY, NULL);
        if (!y) return NULL;
        strcpy(y->op, ",");
        y->a = x;
        if ((y->b = read_assignment(r)) == NULL) return NULL;
        x = finish(r, y);
    }
    return x;
}

/* ---- Statements ---------------------------------------------------------- */
typedef struct statements {
    cpp_node **items;
    size_t count, room;
} statements;
static bool keep(reader *r, statements *s, cpp_node *x)
{
    if (!x) return false;
    if (s->count == s->room) {
        const size_t room = s->room ? 2 * s->room : 8;
        cpp_node **grown = cpp_new(r->f->arena, room * sizeof(*grown));
        if (!grown) return false;
        if (s->count) memcpy(grown, s->items, s->count * sizeof(*grown));
        s->items = grown;
        s->room = room;
    }
    s->items[s->count++] = x;
    return true;
}
static cpp_node *read_statement(reader *r);
static cpp_node *read_block(reader *r)
{
    statements s = {0};
    cpp_node *x = cpp_node_new(r->f, CPP_BLOCK, NULL);
    while (x && !take(r, "}")) {
        if (peek(r, 0)->kind == END) return fail(r, "%s", "a block without an end"), NULL;
        if (!keep(r, &s, read_statement(r))) return NULL;
    }
    if (x) x->items = s.items, x->count = s.count;
    return x;
}
static cpp_node *read_condition(reader *r)
{
    cpp_node *x = need(r, "(") ? read_expression(r) : NULL;
    return x && need(r, ")") ? x : NULL;
}
static cpp_node *read_declaration(reader *r)
{
    const cpp_type *base = read_base(r);
    const char *name = NULL;
    const cpp_type *t = base ? read_declarator(r, base, &name, NULL) : NULL;
    cpp_node *x = t ? cpp_node_new(r->f, CPP_DECLARE, t) : NULL;
    if (!x) return NULL;
    if (!name) return fail(r, "%s", "a declaration without a name"), NULL;
    if (find(r->f, name)) return fail(r, "%s is declared twice", name), NULL;
    if ((x->name = add_name(r->f, name, CPP_LOCAL, t)) == NULL) return NULL;
    if (take(r, "=")) {
        if (is(r, "{")) {
            ++r->at;
            if ((x->a = cpp_node_new(r->f, CPP_LIST, t)) == NULL || !read_arguments(r, x->a, "}")) return NULL;
        } else if ((x->a = read_assignment(r)) == NULL) return NULL;
    }
    return need(r, ";") ? x : NULL;
}
static cpp_node *read_statement(reader *r)
{
    const token *t = peek(r, 0);
    cpp_node *x = NULL;
#define MADE(k) ((x = cpp_node_new(r->f, k, NULL)) != NULL)
    if (++r->depth > DEPTH) return fail(r, "%s", "statements nested too deeply"), NULL;
    if (t->kind == COMMENT) {
        ++r->at;
        if (MADE(CPP_COMMENT)) x->text = t->text;
    } else if (take(r, "{")) x = read_block(r);
    else if (take(r, ";")) x = cpp_node_new(r->f, CPP_EMPTY, NULL);
    else if (take(r, "if")) {
        if (MADE(CPP_IF)) {
            if ((x->a = read_condition(r)) == NULL || (x->b = read_statement(r)) == NULL) return NULL;
            if (take(r, "else") && (x->c = read_statement(r)) == NULL) return NULL;
        }
    } else if (take(r, "while")) {
        if (MADE(CPP_WHILE) && ((x->a = read_condition(r)) == NULL || (x->b = read_statement(r)) == NULL)) return NULL;
    } else if (take(r, "do")) {
        if (MADE(CPP_DO) && ((x->b = read_statement(r)) == NULL || !need(r, "while") || (x->a = read_condition(r)) == NULL || !need(r, ";"))) return NULL;
    } else if (take(r, "for")) {
        if (MADE(CPP_FOR)) {
            if (!need(r, "(") || (!is(r, ";") && (x->a = read_expression(r)) == NULL) || !need(r, ";") || (!is(r, ";") && (x->b = read_expression(r)) == NULL) || !need(r, ";") ||
                (!is(r, ")") && (x->c = read_expression(r)) == NULL) || !need(r, ")") || (x->d = read_statement(r)) == NULL)
                return NULL;
        }
    } else if (take(r, "switch")) {
        if (MADE(CPP_SWITCH) && ((x->a = read_condition(r)) == NULL || (x->b = read_statement(r)) == NULL)) return NULL;
    } else if (take(r, "case")) {
        if (MADE(CPP_CASE) && ((x->a = read_binary(r, 1)) == NULL || !need(r, ":"))) return NULL;
    } else if (is(r, "default") && !strcmp(peek(r, 1)->text, ":")) {
        r->at += 2;
        x = cpp_node_new(r->f, CPP_DEFAULT, NULL);
    } else if (take(r, "goto")) {
        if (MADE(CPP_GOTO)) {
            x->text = peek(r, 0)->text;
            ++r->at;
            if (!need(r, ";")) return NULL;
        }
    } else if (take(r, "break")) x = need(r, ";") ? cpp_node_new(r->f, CPP_BREAK, NULL) : NULL;
    else if (take(r, "continue")) x = need(r, ";") ? cpp_node_new(r->f, CPP_CONTINUE, NULL) : NULL;
    else if (take(r, "return")) {
        if (MADE(CPP_RETURN) && ((!is(r, ";") && (x->a = read_expression(r)) == NULL) || !need(r, ";"))) return NULL;
    } else if (t->kind == WORD && !at_type(r, 0) && !strcmp(peek(r, 1)->text, ":") && peek(r, 1)->kind == SIGN) {
        r->at += 2;
        if (MADE(CPP_LABEL)) x->text = t->text;
    } else if (at_type(r, 0)) x = read_declaration(r);
    else if (MADE(CPP_EXPRESSION) && ((x->a = read_expression(r)) == NULL || !need(r, ";"))) return NULL;
#undef MADE
    --r->depth;
    return x;
}

/* ---- The function -------------------------------------------------------- */
static uint64_t address_in(const char *text)
{
    if (!strncmp(text, "func_", 5) || !strncmp(text, "FUN_", 4)) text += text[0] == 'f' ? 5 : 4;
    else if (!strncmp(text, "/* ", 3)) text += 3;
    else return 0;
    char *stop;
    const bool prefixed = text[0] == '0' && text[1] == 'x';
    const uint64_t address = strtoull(text, &stop, 16);
    return stop == text || (*stop && *stop != ' ' && prefixed) || (*stop && !prefixed) ? 0 : address;
}
static bool read_callee(reader *r, bool no_return)
{
    const cpp_type *base = read_base(r), *t;
    const char *name = NULL, *convention = NULL;
    cpp_type *function = cpp_new(r->f->arena, sizeof(*function));
    if (!base || !function) return false;
    t = base;
    while (t && take(r, "*")) t = cpp_pointer_to(r->f, t);
    if (!t) return false;
    if (convention_word(peek(r, 0)->text)) convention = peek(r, 0)->text, ++r->at;
    if (peek(r, 0)->kind != WORD) return fail(r, "the declaration at \"%s\"", peek(r, 0)->text);
    name = peek(r, 0)->text;
    ++r->at;
    if (!is(r, "(")) return fail(r, "%s, which is no function", name);
    ++r->at;
    function->kind = CPP_FUNCTION;
    function->to = t;
    function->convention = convention && strcmp(convention, "__cdecl") ? convention : NULL;
    if (!read_parameters(r, function, NULL) || !need(r, ";")) return false;
    if (find(r->f, name)) return fail(r, "%s is declared twice", name);
    cpp_name *n = add_name(r->f, name, CPP_CALLEE, function);
    if (!n) return false;
    n->no_return = no_return;
    n->address = address_in(name);
    if (peek(r, 0)->kind == COMMENT && !strncmp(peek(r, 0)->text, "/* 0x", 5)) {
        n->said = peek(r, 0)->text;
        n->address = address_in(n->said);
        ++r->at;
    }
    return true;
}
bool cpp_read(cpp_function *f, xdc_arena *arena, const char *text, unsigned pointer)
{
    reader r = {0};
    const char **names = NULL;
    memset(f, 0, sizeof(*f));
    f->arena = arena;
    f->pointer = pointer;
    r.f = f;
    if (!scan(&r, text)) return false;
    f->headers = cpp_new(arena, (r.count + 1) * sizeof(*f->headers));
    f->comments = cpp_new(arena, (r.count + 1) * sizeof(*f->comments));
    if (!f->headers || !f->comments) return false;
    for (;;) {
        const token *t = peek(&r, 0);
        if (t->kind == HEADER) {
            if (strncmp(t->text, "#include ", 9)) return fail(&r, "the line %s", t->text);
            f->headers[f->header_count++] = t->text;
            ++r.at;
        } else if (t->kind == COMMENT) {
            f->comments[f->comment_count++] = t->text;
            ++r.at;
        } else if (is(&r, "extern") || (is(&r, "_Noreturn") && !strcmp(peek(&r, 1)->text, "extern"))) {
            const bool no_return = take(&r, "_Noreturn");
            ++r.at;
            const bool also = take(&r, "_Noreturn");
            if (!read_callee(&r, no_return || also)) return false;
        } else break;
    }
    /* RESULT convention name(parameters) { */
    const cpp_type *base = read_base(&r), *t = base;
    cpp_type *function = cpp_new(arena, sizeof(*function));
    if (!base || !function) return false;
    while (t && take(&r, "*")) t = cpp_pointer_to(f, t);
    if (!t) return false;
    if (convention_word(peek(&r, 0)->text)) {
        if (strcmp(peek(&r, 0)->text, "__cdecl")) function->convention = peek(&r, 0)->text;
        ++r.at;
    }
    if (peek(&r, 0)->kind != WORD) return fail(&r, "\"%s\" where the function's name was expected", peek(&r, 0)->text);
    f->name = peek(&r, 0)->text;
    ++r.at;
    function->kind = CPP_FUNCTION;
    function->to = t;
    if (!need(&r, "(") || !read_parameters(&r, function, &names) || !need(&r, "{")) return false;
    function->unstated = false;
    f->type = function;
    f->parameter_count = function->parameter_count;
    f->parameters = cpp_new(arena, (f->parameter_count + 1) * sizeof(*f->parameters));
    if (!f->parameters) return false;
    for (size_t i = 0; i < f->parameter_count; ++i) {
        const char *name = names[i] ? names[i] : cpp_text(arena, "unnamed_%u", (unsigned)i + 1);
        if (!name) return false;
        if (find(f, name)) return fail(&r, "%s is declared twice", name);
        if ((f->parameters[i] = add_name(f, name, CPP_PARAMETER, function->parameters[i])) == NULL) return false;
        f->parameters[i]->index = i;
    }
    f->body = read_block(&r);
    if (!f->body) return false;
    if (peek(&r, 0)->kind != END) return fail(&r, "\"%s\" behind the function", peek(&r, 0)->text);
    return arena->status == XXDECOMPILER_OK;
}

/* ---- What the tree says -------------------------------------------------- */
static void count(cpp_node *x, bool written, bool read)
{
    if (!x) return;
    switch (x->kind) {
        case CPP_NAME:
            x->name->writes += written;
            x->name->reads += read;
            return;
        case CPP_ASSIGN:
            count(x->a, true, x->op[1] != 0);
            count(x->b, false, true);
            return;
        case CPP_POSTFIX: count(x->a, true, true); return;
        case CPP_UNARY:
            if (x->op[0] == '&' && x->a->kind == CPP_NAME) {
                ++x->a->name->addressed;
                count(x->a, false, true);
            } else count(x->a, x->op[1] != 0, true);
            return;
        case CPP_DECLARE:
            if (x->a) ++x->name->writes;
            count(x->a, false, true);
            return;
        case CPP_CALL: /* va_start and the like write what they are given. */
            for (size_t i = 0; i < x->count; ++i) count(x->items[i], x->a->kind == CPP_VERBATIM && !strncmp(x->a->text, "va_", 3), true);
            count(x->a, false, true);
            return;
        default: break;
    }
    count(x->a, false, true);
    count(x->b, false, true);
    count(x->c, false, true);
    count(x->d, false, true);
    for (size_t i = 0; i < x->count; ++i) count(x->items[i], false, true);
}
void cpp_count_uses(cpp_function *f)
{
    for (cpp_name *n = f->names; n; n = n->next) n->writes = n->reads = n->addressed = 0;
    count(f->body, false, false);
}
static bool effect(const cpp_node *x, bool stores)
{
    if (!x) return false;
    switch (x->kind) {
        case CPP_CALL:
            /* These only turn bits into a value. */
            if (x->a->kind == CPP_VERBATIM && (strstr(x->a->text, "_BITS") || strstr(x->a->text, "INT64_C") || strstr(x->a->text, "_COMPARE"))) break;
            return true;
        case CPP_METHOD:
        case CPP_NEW:
        case CPP_OBJECT:
        case CPP_DELETE: return true;
        case CPP_ASSIGN:
            if (stores) return true;
            break;
        case CPP_POSTFIX:
        case CPP_UNARY:
            if (stores && x->op[1]) return true;
            break;
        default: break;
    }
    if (effect(x->a, stores) || effect(x->b, stores) || effect(x->c, stores) || effect(x->d, stores)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (effect(x->items[i], stores)) return true;
    return false;
}
bool cpp_has_effect(const cpp_node *x) { return effect(x, true); }
bool cpp_has_call(const cpp_node *x) { return effect(x, false); }
