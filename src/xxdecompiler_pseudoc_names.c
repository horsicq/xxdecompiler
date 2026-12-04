/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_names.h"
#include <stdio.h>
#include <string.h>

static bool letter(unsigned char c)
{
    return c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
static bool component(const char *text, size_t size)
{
    static const char *const keywords[] = {
        "alignas",  "alignof",  "and",       "and_eq",       "asm",       "auto",       "bitand",        "bitor",       "bool",
        "break",    "case",     "catch",     "char",         "char8_t",   "char16_t",   "char32_t",      "class",       "compl",
        "concept",  "const",    "consteval", "constexpr",    "constinit", "const_cast", "continue",      "co_await",    "co_return",
        "co_yield", "decltype", "default",   "delete",       "do",        "double",     "dynamic_cast",  "else",        "enum",
        "explicit", "export",   "extern",    "false",        "float",     "for",        "friend",        "goto",        "if",
        "inline",   "int",      "long",      "mutable",      "namespace", "new",        "noexcept",      "not",         "not_eq",
        "nullptr",  "operator", "or",        "or_eq",        "private",   "protected",  "public",        "register",    "reinterpret_cast",
        "requires", "return",   "short",     "signed",       "sizeof",    "static",     "static_assert", "static_cast", "struct",
        "switch",   "template", "this",      "thread_local", "throw",     "true",       "try",           "typedef",     "typeid",
        "typename", "union",    "unsigned",  "using",        "virtual",   "void",       "volatile",      "wchar_t",     "while",
        "xor",      "xor_eq"};
    if (!size || !letter((unsigned char)*text)) return false;
    for (size_t i = 1; i < size; i++)
        if (!letter((unsigned char)text[i]) && !(text[i] >= '0' && text[i] <= '9')) return false;
    for (size_t i = 0; i < sizeof(keywords) / sizeof(*keywords); i++)
        if (strlen(keywords[i]) == size && !memcmp(text, keywords[i], size)) return false;
    return true;
}
bool xdc_name_valid(const char *name, bool empty)
{
    if (!name) return false;
    size_t length = 0;
    while (length <= XDC_NAME_LIMIT && name[length]) length++;
    if (length > XDC_NAME_LIMIT || (!length && !empty)) return false;
    if (!length) return true;
    const char *start = name;
    for (;;) {
        const char *end = strstr(start, "::");
        size_t count = end ? (size_t)(end - start) : strlen(start);
        if (!component(start, count)) return false;
        if (!end) return true;
        start = end + 2;
    }
}
bool xdc_name_in_scope(const char *identity, const char *scope)
{
    if (!xdc_name_valid(identity, false) || !xdc_name_valid(scope, true)) return false;
    const char *last = NULL;
    for (const char *p = identity; (p = strstr(p, "::")); p += 2) last = p;
    size_t length = last ? (size_t)(last - identity) : 0;
    return strlen(scope) == length && !memcmp(identity, scope, length);
}
static bool prefix(const char *path, const char *name)
{
    size_t size = strlen(name);
    return !strncmp(path, name, size) && path[size] == ':' && path[size + 1] == ':';
}
bool xdc_name_environment_valid(const xdc_name_environment *e)
{
    if (!e || !xdc_name_valid(e->scope, true) || e->symbol_count > 129 || e->local_count > 16 || (e->symbol_count && !e->symbols) || (e->local_count && !e->locals))
        return false;
    for (size_t i = 0; i < e->local_count; i++) {
        if (!xdc_name_valid(e->locals[i], false) || strstr(e->locals[i], "::")) return false;
        for (size_t j = 0; j < i; j++)
            if (!strcmp(e->locals[j], e->locals[i])) return false;
    }
    for (size_t i = 0; i < e->symbol_count; i++) {
        if (!xdc_name_valid(e->symbols[i], false)) return false;
        /* One namespace member cannot be both an object and a namespace. */
        if (prefix(e->scope, e->symbols[i]) || !strcmp(e->scope, e->symbols[i])) return false;
        for (size_t j = 0; j < i; j++)
            if (!strcmp(e->symbols[i], e->symbols[j]) || prefix(e->symbols[i], e->symbols[j]) || prefix(e->symbols[j], e->symbols[i])) return false;
    }
    return true;
}
/* 0 absent; 1 namespace; 2 ordinary symbol. */
static unsigned lookup(const xdc_name_environment *e, const char *name)
{
    if (!strcmp(name, e->scope) || prefix(e->scope, name)) return 1;
    for (size_t i = 0; i < e->symbol_count; i++) {
        if (!strcmp(name, e->symbols[i])) return 2;
        if (prefix(e->symbols[i], name)) return 1;
    }
    return 0;
}
static bool resolves(const xdc_name_environment *e, const char *reference, const char *identity)
{
    if (!strncmp(reference, "::", 2)) return !strcmp(reference + 2, identity) && lookup(e, identity) == 2;
    const char *separator = strstr(reference, "::");
    size_t first = separator ? (size_t)(separator - reference) : strlen(reference);
    for (size_t i = 0; i < e->local_count; i++)
        if (strlen(e->locals[i]) == first && !memcmp(e->locals[i], reference, first)) return false;
    char scope[XDC_NAME_LIMIT + 1];
    snprintf(scope, sizeof(scope), "%s", e->scope);
    for (;;) {
        char candidate[2 * XDC_NAME_LIMIT + 3];
        int size = snprintf(candidate, sizeof(candidate), "%s%s%.*s", scope, *scope ? "::" : "", (int)first, reference);
        if (size < 0 || (size_t)size >= sizeof(candidate)) return false;
        unsigned kind = lookup(e, candidate);
        if (kind) {
            if (!separator) return kind == 2 && !strcmp(candidate, identity);
            if (kind != 1) return false;
            size_t used = strlen(candidate), tail = strlen(separator);
            if (used + tail >= sizeof(candidate)) return false;
            memcpy(candidate + used, separator, tail + 1);
            return lookup(e, candidate) == 2 && !strcmp(candidate, identity);
        }
        if (!*scope) return false;
        char *last = NULL;
        for (char *p = scope; (p = strstr(p, "::")); p += 2) last = p;
        if (last) *last = 0;
        else *scope = 0;
    }
}
bool xdc_name_reference(const xdc_name_environment *e, const char *identity, char *out, size_t size)
{
    if (!out || !size || !xdc_name_environment_valid(e) || !xdc_name_valid(identity, false)) return false;
    if (lookup(e, identity) != 2) return false;
    const char *candidates[XDC_NAME_LIMIT / 3 + 2];
    size_t count = 0;
    candidates[count++] = identity;
    for (const char *p = identity; (p = strstr(p, "::")); p += 2) candidates[count++] = p + 2;
    for (size_t i = count; i > 0; i--)
        if (resolves(e, candidates[i - 1], identity)) {
            size_t n = strlen(candidates[i - 1]);
            if (n >= size) return false;
            memcpy(out, candidates[i - 1], n + 1);
            return true;
        }
    int n = snprintf(out, size, "::%s", identity);
    return n >= 0 && (size_t)n < size;
}
