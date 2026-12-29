/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Whole-file loadability: marshal data that CPython's own loader refuses.
 *
 * xxbyte's marshal reader is deliberately lenient (it also serves raw and
 * disassembly output of damaged files). Structured source makes a stronger
 * claim: that the module is what CPython would load. A file that CPython
 * cannot load has no such meaning, so the whole unit becomes a fallback.
 * Every rule below is an error of CPython's marshal loader (3.6 to 3.13);
 * compiler output never triggers one. */
#include "xxdecompiler_python_loadable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOADABLE_WORK (8u * 1024u * 1024u)
#define LOADABLE_DEPTH 200u

typedef struct loadable_state
{
    const xxbyte_python_file *file;
    size_t work;
    char *reason;
    size_t cap;
} loadable_state;

static bool refuse(loadable_state *s, const char *text, uint32_t offset)
{
    if (s->reason && s->cap)
        snprintf(s->reason, s->cap, "input is not loadable by CPython: %s (marshal offset %u)", text, (unsigned)offset);
    return false;
}

static bool spend(loadable_state *s, size_t n)
{
    if (s->work < n)
        return false;
    s->work -= n;
    return true;
}

/* UTF-8 as CPython's marshal decodes it: strict, surrogates allowed
 * ("surrogatepass"), no overlong forms, nothing above U+10FFFF. */
static bool utf8_surrogatepass(const uint8_t *p, size_t n)
{
    size_t i = 0;
    while (i < n)
    {
        uint8_t c = p[i];
        size_t more;
        uint32_t cp, min;
        if (c < 0x80u)
        {
            i++;
            continue;
        }
        if (c >= 0xc2u && c <= 0xdfu)
            more = 1, cp = c & 0x1fu, min = 0x80u;
        else if (c >= 0xe0u && c <= 0xefu)
            more = 2, cp = c & 0x0fu, min = 0x800u;
        else if (c >= 0xf0u && c <= 0xf4u)
            more = 3, cp = c & 0x07u, min = 0x10000u;
        else
            return false;
        if (n - i - 1 < more)
            return false;
        for (size_t k = 1; k <= more; k++)
        {
            if ((p[i + k] & 0xc0u) != 0x80u)
                return false;
            cp = (cp << 6) | (p[i + k] & 0x3fu);
        }
        if (cp < min || cp > 0x10ffffu)
            return false;
        i += more + 1;
    }
    return true;
}

/* hash() of a marshal constant succeeds: no list, dict, set or NULL inside
 * a tuple, code constants or frozen element. */
static bool hashable(loadable_state *s, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > LOADABLE_DEPTH || !spend(s, 1) || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK)
        return false;
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NULL:
    case XXBYTE_PYTHON_OBJECT_LIST:
    case XXBYTE_PYTHON_OBJECT_DICT:
    case XXBYTE_PYTHON_OBJECT_SET:
    case XXBYTE_PYTHON_OBJECT_SLICE:
        return false;
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK || !hashable(s, child, depth + 1))
                return false;
        }
        return true;
    case XXBYTE_PYTHON_OBJECT_CODE:
    {
        xxbyte_python_code_view v;
        if (xxbyte_python_object_code_view(s->file, object, &v) != XXBYTE_STATUS_OK)
            return false;
        return !v.members[XXBYTE_PYTHON_CODE_CONSTS] || hashable(s, v.members[XXBYTE_PYTHON_CODE_CONSTS], depth + 1);
    }
    default:
        return true;
    }
}

static bool check_object(loadable_state *s, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK)
        return refuse(s, "unreadable object", 0);
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_FLOAT_TEXT:
    case XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT:
        if (!(d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT))
            return refuse(s, "float text is not a number", d.span.offset);
        return true;
    case XXBYTE_PYTHON_OBJECT_LONG:
    {
        uint16_t digits[64];
        size_t count = 0, first = 0;
        int negative = 0;
        uint16_t last = 0;
        for (;;)
        {
            size_t total = 0;
            if (xxbyte_python_long_digits(s->file, object, first, digits, 64, &total, &negative) != XXBYTE_STATUS_OK)
                return refuse(s, "unreadable long", d.span.offset);
            count = total - first < 64 ? total - first : 64;
            if (!spend(s, count + 1))
                return refuse(s, "validation work limit", d.span.offset);
            for (size_t i = 0; i < count; i++)
            {
                if (digits[i] >= 0x8000u)
                    return refuse(s, "long digit out of range", d.span.offset);
                last = digits[i];
            }
            first += count;
            if (first >= total)
            {
                if (total && !last)
                    return refuse(s, "unnormalized long", d.span.offset);
                return true;
            }
        }
    }
    case XXBYTE_PYTHON_OBJECT_STR:
        if (!(d.flags & (XXBYTE_PYTHON_OBJECT_ASCII | XXBYTE_PYTHON_OBJECT_LATIN1)))
        {
            const uint8_t *bytes;
            if (!spend(s, d.count / 16u + 1u))
                return refuse(s, "validation work limit", d.span.offset);
            if (xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK ||
                !utf8_surrogatepass(bytes, d.count))
                return refuse(s, "string is not UTF-8", d.span.offset);
        }
        return true;
    case XXBYTE_PYTHON_OBJECT_SLICE:
        if (xxbyte_python_file_mode(s->file) < XXBYTE_PYTHON_MODE(3, 14))
            return refuse(s, "slice constant before CPython 3.14", d.span.offset);
        return true;
    case XXBYTE_PYTHON_OBJECT_TUPLE:
    case XXBYTE_PYTHON_OBJECT_LIST:
    case XXBYTE_PYTHON_OBJECT_SET:
    case XXBYTE_PYTHON_OBJECT_FROZENSET:
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            xxbyte_python_object_desc c;
            if (!spend(s, 1))
                return refuse(s, "validation work limit", d.span.offset);
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK ||
                xxbyte_python_object_info(s->file, child, &c) != XXBYTE_STATUS_OK)
                return refuse(s, "unreadable container item", d.span.offset);
            if (c.kind == XXBYTE_PYTHON_OBJECT_NULL)
                return refuse(s, "NULL object in a container", d.span.offset);
            if ((d.kind == XXBYTE_PYTHON_OBJECT_SET || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET) && !hashable(s, child, 0))
                return refuse(s, s->work ? "unhashable set item" : "validation work limit", d.span.offset);
        }
        return true;
    case XXBYTE_PYTHON_OBJECT_DICT:
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object key, value;
            if (!spend(s, 1))
                return refuse(s, "validation work limit", d.span.offset);
            if (xxbyte_python_dict_entry(s->file, object, i, &key, &value) != XXBYTE_STATUS_OK)
                return refuse(s, "unreadable dict entry", d.span.offset);
            if (!hashable(s, key, 0))
                return refuse(s, s->work ? "unhashable dict key" : "validation work limit", d.span.offset);
        }
        return true;
    default:
        return true;
    }
}

/* Children of a container or code object, through dict entries and every
 * code member; returns the number written (at most cap) or SIZE_MAX. */
static size_t edges(const xxbyte_python_file *file, xxbyte_python_object object, size_t first, xxbyte_python_object *out, size_t cap,
                    size_t *total)
{
    xxbyte_python_object_desc d;
    size_t n = 0;
    *total = 0;
    if (xxbyte_python_object_info(file, object, &d) != XXBYTE_STATUS_OK)
        return SIZE_MAX;
    if (d.kind == XXBYTE_PYTHON_OBJECT_CODE)
    {
        xxbyte_python_code_view v;
        if (xxbyte_python_object_code_view(file, object, &v) != XXBYTE_STATUS_OK)
            return SIZE_MAX;
        *total = XXBYTE_PYTHON_CODE_FIELD_COUNT;
        for (size_t i = first; i < XXBYTE_PYTHON_CODE_FIELD_COUNT && n < cap; i++)
            out[n++] = v.members[i];
        return n;
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_DICT)
    {
        *total = (size_t)d.count * 2u;
        for (size_t i = first; i < *total && n < cap; i++)
        {
            xxbyte_python_object key, value;
            if (xxbyte_python_dict_entry(file, object, (uint32_t)(i / 2u), &key, &value) != XXBYTE_STATUS_OK)
                return SIZE_MAX;
            out[n++] = (i & 1u) ? value : key;
        }
        return n;
    }
    if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_LIST || d.kind == XXBYTE_PYTHON_OBJECT_SET ||
        d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || d.kind == XXBYTE_PYTHON_OBJECT_SLICE)
    {
        *total = d.count;
        for (size_t i = first; i < *total && n < cap; i++)
            if (xxbyte_python_object_child(file, object, (uint32_t)i, &out[n++]) != XXBYTE_STATUS_OK)
                return SIZE_MAX;
        return n;
    }
    return 0;
}

/* A reference cycle (an object that contains itself) is never compiler
 * output and cannot be printed as a literal. Iterative depth-first search
 * with a bounded explicit stack. */
static bool acyclic(loadable_state *s, size_t count)
{
    typedef struct frame
    {
        xxbyte_python_object object;
        size_t next;
    } frame;
    uint8_t *state = (uint8_t *)calloc(count + 1, 1);
    frame *stack = (frame *)malloc(4096 * sizeof(*stack));
    bool ok = state && stack;
    if (!ok)
        refuse(s, "validation allocation failed", 0);
    for (size_t start = 1; ok && start <= count; start++)
    {
        size_t depth = 0;
        if (state[start])
            continue;
        state[start] = 1;
        stack[depth].object = (xxbyte_python_object)start;
        stack[depth++].next = 0;
        while (ok && depth)
        {
            frame *f = stack + depth - 1;
            xxbyte_python_object child = 0;
            size_t total = 0;
            if (!spend(s, 1))
            {
                ok = refuse(s, "validation work limit", 0);
                break;
            }
            size_t got = edges(s->file, f->object, f->next, &child, 1, &total);
            if (got == SIZE_MAX)
            {
                ok = refuse(s, "unreadable container", 0);
                break;
            }
            if (!got)
            {
                state[f->object] = 2;
                --depth;
                continue;
            }
            f->next++;
            if (!child || child > count || state[child] == 2)
                continue;
            if (state[child] == 1)
            {
                ok = refuse(s, "an object contains itself", 0);
                break;
            }
            if (depth >= 4096)
            {
                ok = refuse(s, "container nesting limit", 0);
                break;
            }
            state[child] = 1;
            stack[depth].object = child;
            stack[depth++].next = 0;
        }
    }
    free(state);
    free(stack);
    return ok;
}

bool xdc_python_loadable(const xxbyte_python_file *file, char *reason, size_t cap)
{
    loadable_state s;
    size_t count = xxbyte_python_object_count(file);
    s.file = file;
    s.work = LOADABLE_WORK;
    s.reason = reason;
    s.cap = cap;
    if (!file)
        return refuse(&s, "no file", 0);
    for (size_t i = 1; i <= count; i++)
    {
        if (!spend(&s, 1))
            return refuse(&s, "validation work limit", 0);
        if (!check_object(&s, (xxbyte_python_object)i))
            return false;
    }
    return acyclic(&s, count);
}

static bool member_text(const xxbyte_python_file *file, xxbyte_python_object member, const uint8_t **text, size_t *size)
{
    xxbyte_python_object_desc d;
    if (!member || xxbyte_python_object_info(file, member, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR ||
        xxbyte_python_string_bytes(file, member, 0, d.count, text) != XXBYTE_STATUS_OK)
        return false;
    *size = d.count;
    return true;
}

static bool comprehension_name(const uint8_t *p, size_t n)
{
    static const char *const names[] = {"<listcomp>", "<setcomp>", "<dictcomp>", "<genexpr>"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (strlen(names[i]) == n && !memcmp(p, names[i], n))
            return true;
    return false;
}

static bool slot_zero_is(const xxbyte_python_file *file, const xxbyte_python_code_view *v, xxbyte_python_object_kind kind)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return v->metadata.const_count && v->members[XXBYTE_PYTHON_CODE_CONSTS] &&
           xxbyte_python_object_child(file, v->members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) == XXBYTE_STATUS_OK &&
           xxbyte_python_object_info(file, object, &d) == XXBYTE_STATUS_OK && d.kind == kind;
}

typedef struct code_slot
{
    xxbyte_python_object object;
    uint32_t index;
} code_slot;

static int code_slot_order(const void *a, const void *b)
{
    xxbyte_python_object x = ((const code_slot *)a)->object, y = ((const code_slot *)b)->object;
    return x < y ? -1 : x > y;
}

static uint32_t code_index(const code_slot *slots, size_t count, xxbyte_python_object object)
{
    size_t low = 0, high = count;
    while (low < high)
    {
        size_t mid = low + (high - low) / 2;
        if (slots[mid].object == object)
            return slots[mid].index;
        if (slots[mid].object < object)
            low = mid + 1;
        else
            high = mid;
    }
    return UINT32_MAX;
}

/* A class body stores its __qualname__ from constant slot zero; co_name is
 * the last dotted component of that string. */
static bool class_name_matches(const xxbyte_python_file *file, const xxbyte_python_code_view *v)
{
    xxbyte_python_object object;
    const uint8_t *qual, *name;
    size_t qual_size, name_size, start;
    if (xxbyte_python_object_child(file, v->members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK ||
        !member_text(file, object, &qual, &qual_size) || !member_text(file, v->members[XXBYTE_PYTHON_CODE_NAME], &name, &name_size))
        return false;
    start = qual_size;
    while (start && qual[start - 1] != '.')
        --start;
    return qual_size - start == name_size && !memcmp(qual + start, name, name_size);
}

/* The single parameter of a comprehension or generator expression is the
 * implicit iterator ".0". */
static bool implicit_iterator(const xxbyte_python_file *file, const xxbyte_python_code_view *v)
{
    xxbyte_python_object names = v->members[XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES] ? v->members[XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES]
                                                                                  : v->members[XXBYTE_PYTHON_CODE_VARNAMES];
    xxbyte_python_object first;
    const uint8_t *text;
    size_t size;
    return names && xxbyte_python_object_child(file, names, 0, &first) == XXBYTE_STATUS_OK && member_text(file, first, &text, &size) &&
           size == 2 && text[0] == '.' && text[1] == '0';
}

static bool starts_with(const uint8_t *p, size_t n, const char *text)
{
    size_t m = strlen(text);
    return n >= m && !memcmp(p, text, m);
}

/* An explicit global declaration makes every assignment to that name a
 * STORE_GLOBAL. Check the enclosing bytecode before accepting a bare name. */
static bool stores_global(loadable_state *s, const xxbyte_python_code_view *v, const uint8_t *name, size_t size)
{
    if (!size || name[0] == '<') return false;
    for (uint32_t off = 0; off < v->metadata.code_size;)
    {
        xxbyte_instruction op;
        if (!spend(s, 1) || xxbyte_decode(XXBYTE_FAMILY_PYTHON, v->mode, v->code + off, v->metadata.code_size - off, off, &op)
                != XXBYTE_STATUS_OK || !op.size || op.size > v->metadata.code_size - off)
            return false;
        off += op.size;
        if (op.id != XXBYTE_PYTHON_ID_STORE_GLOBAL || !op.operand_count) continue;
        xxbyte_python_object object;
        const uint8_t *text;
        size_t length;
        if ((uint64_t)op.operands[0].value > UINT32_MAX
            || xxbyte_python_object_child(s->file, v->members[XXBYTE_PYTHON_CODE_NAMES], (uint32_t)op.operands[0].value, &object)
                != XXBYTE_STATUS_OK
            || !member_text(s->file, object, &text, &length) || !spend(s, length)) return false;
        if (length == size && !memcmp(name, text, size)) return true;
    }
    return false;
}

/* 3.11 to 3.13: co_qualname of a child equals the enclosing prefix plus its
 * co_name. The prefix is empty at module level, "<parent qualname>." in a
 * class body or comprehension and "<parent qualname>.<locals>." in a
 * function or lambda; a 3.12+
 * generic parameter scope is transparent for its children. */
static bool qualname_follows(loadable_state *s, const xxbyte_python_code_view *views, const uint32_t *parent,
                             size_t root, size_t child)
{
    const xxbyte_python_file *file = s->file;
    const uint8_t *name, *qualname, *pname, *prefix;
    size_t name_size, qual_size, pname_size, prefix_size, up = parent[child];
    if (!member_text(file, views[child].members[XXBYTE_PYTHON_CODE_NAME], &name, &name_size) ||
        !member_text(file, views[child].members[XXBYTE_PYTHON_CODE_QUALNAME], &qualname, &qual_size) ||
        !member_text(file, views[up].members[XXBYTE_PYTHON_CODE_NAME], &pname, &pname_size))
        return false;
    if (up != root && starts_with(pname, pname_size, "<generic parameters of "))
    {
        up = parent[up];
        if (up == UINT32_MAX)
            return true;
    }
    if (qual_size == name_size && !memcmp(qualname, name, name_size))
        return up == root || stores_global(s, views + up, name, name_size);
    if (up == root) return false;
    if (!member_text(file, views[up].members[XXBYTE_PYTHON_CODE_QUALNAME], &prefix, &prefix_size))
        return false;
    /* ".<locals>" below a function or lambda, not below a class body or a
     * comprehension (CPython's compiler_set_qualname). */
    const uint8_t *upname;
    size_t upname_size;
    bool comprehension = member_text(file, views[up].members[XXBYTE_PYTHON_CODE_NAME], &upname, &upname_size) &&
                         comprehension_name(upname, upname_size);
    const char *separator = (views[up].metadata.flags & 1u) && !comprehension ? ".<locals>." : ".";
    size_t separator_size = strlen(separator);
    return qual_size == prefix_size + separator_size + name_size && !memcmp(qualname, prefix, prefix_size) &&
           !memcmp(qualname + prefix_size, separator, separator_size) &&
           !memcmp(qualname + prefix_size + separator_size, name, name_size);
}

/* Code-header facts that every CPython 3.6 to 3.13 compiler keeps (measured
 * over the installed standard libraries at optimization levels 0 and 2):
 * the module has no arguments and neither CO_OPTIMIZED nor CO_NEWLOCALS;
 * every code object has both or neither; one with neither (a class body)
 * takes no arguments, is no generator and keeps its qualified name string
 * (ending in its co_name) in constant slot zero; a comprehension or generator expression takes exactly
 * its one positional iterator argument ".0"; every code object carries the
 * module's __future__ flags (0x1fe0000); from 3.11 co_qualname follows the
 * lexical nesting. A header outside these facts cannot be the creation site
 * the printer states. */
bool xdc_python_compiler_headers(const xxbyte_python_file *file, char *reason, size_t cap)
{
    /* Python 2.7 class bodies carry NEWLOCALS without OPTIMIZED and do not
     * reserve a qualified-name constant. The release-local adapter proves
     * those headers and their future context before recovering a body. */
    if (xxbyte_python_file_mode(file) < XXBYTE_PYTHON_MODE(3, 6)) return true;
    loadable_state s;
    xxbyte_python_object root = 0;
    size_t count = xxbyte_python_parsed_code_count(file), root_index = SIZE_MAX;
    xxbyte_python_code_view *views;
    uint32_t *parent;
    code_slot *slots;
    bool ok = true;
    s.file = file;
    s.work = LOADABLE_WORK;
    s.reason = reason;
    s.cap = cap;
    if (!file || xxbyte_python_root_object(file, &root) != XXBYTE_STATUS_OK)
        return refuse(&s, "no module code object", 0);
    if (count > 1000000u)
        return refuse(&s, "validation work limit", 0);
    views = (xxbyte_python_code_view *)calloc(count ? count : 1, sizeof(*views));
    parent = (uint32_t *)malloc((count ? count : 1) * sizeof(*parent));
    slots = (code_slot *)malloc((count ? count : 1) * sizeof(*slots));
    if (!views || !parent || !slots)
    {
        free(views);
        free(parent);
        free(slots);
        return refuse(&s, "validation allocation failed", 0);
    }
    for (size_t i = 0; i < count && ok; i++)
    {
        xxbyte_python_object object;
        parent[i] = UINT32_MAX;
        if (xxbyte_python_parsed_code(file, i, &object) != XXBYTE_STATUS_OK ||
            xxbyte_python_object_code_view(file, object, &views[i]) != XXBYTE_STATUS_OK)
            ok = refuse(&s, "unreadable code object", 0);
        else
        {
            slots[i].object = object;
            slots[i].index = (uint32_t)i;
            if (object == root)
                root_index = i;
        }
    }
    if (ok && count)
        qsort(slots, count, sizeof(*slots), code_slot_order);
    /* Direct code constants name their lexical parent (the first holder). */
    for (size_t i = 0; i < count && ok; i++)
        for (uint32_t k = 0; k < views[i].metadata.const_count && ok; k++)
        {
            xxbyte_python_object child;
            uint32_t at;
            if (!spend(&s, 32))
                ok = refuse(&s, "validation work limit", 0);
            else if (xxbyte_python_object_child(file, views[i].members[XXBYTE_PYTHON_CODE_CONSTS], k, &child) == XXBYTE_STATUS_OK &&
                     (at = code_index(slots, count, child)) != UINT32_MAX && parent[at] == UINT32_MAX && at != i)
                parent[at] = (uint32_t)i;
        }
    if (ok && root_index == SIZE_MAX)
        ok = refuse(&s, "module code object is not parsed", 0);
    /* Python 3 compilers write marshal version 2 or later: binary floats and
     * complex numbers, 'i' or 'l' integers. 'f', 'x' and 'I' are older. */
    for (size_t i = 1, objects = xxbyte_python_object_count(file); ok && i <= objects; i++)
    {
        xxbyte_python_object_desc d;
        uint8_t type;
        if (!spend(&s, 1))
            ok = refuse(&s, "validation work limit", 0);
        else if (xxbyte_python_object_info(file, (xxbyte_python_object)i, &d) == XXBYTE_STATUS_OK &&
                 ((type = (uint8_t)(d.marshal_type & 0x7fu)) == 'f' || type == 'x' || type == 'I'))
        {
            snprintf(reason, cap, "input is not compiler output: marshal type '%c' at %u is never written by Python 3", type,
                     (unsigned)d.span.offset);
            ok = false;
        }
    }
    for (size_t i = 0; i < count && ok; i++)
    {
        const xxbyte_python_code_view *v = views + i;
        const uint8_t *name = NULL;
        size_t name_size = 0;
        uint32_t flags = v->metadata.flags;
        bool is_root = i == root_index, named = member_text(file, v->members[XXBYTE_PYTHON_CODE_NAME], &name, &name_size);
        /* Bits a 3.6 to 3.13 compiler sets: OPTIMIZED, NEWLOCALS, VARARGS,
         * VARKEYWORDS, NESTED, GENERATOR, NOFREE (until 3.10), COROUTINE,
         * ASYNC_GENERATOR and the __future__ range of either numbering;
         * never ITERABLE_COROUTINE (types.coroutine sets it at run time). */
        uint32_t allowed = (v->mode >= XXBYTE_PYTHON_MODE(3, 11) ? 0x2bfu : 0x2ffu) | 0x1ffe000u;
        if (v->mode <= XXBYTE_PYTHON_MODE(3, 13) && (flags & ~allowed))
            snprintf(reason, cap, "input is not compiler output: code object at %u has flags %#x that no compiler sets",
                     (unsigned)v->metadata.offset, (unsigned)(flags & ~allowed));
        else if ((flags & 3u) == 1u || (flags & 3u) == 2u)
            snprintf(reason, cap, "input is not compiler output: code object at %u has only one of CO_OPTIMIZED and CO_NEWLOCALS",
                     (unsigned)v->metadata.offset);
        else if ((is_root || !(flags & 3u)) &&
                 (v->metadata.argcount || v->metadata.posonlyargcount || v->metadata.kwonlyargcount || (flags & 0x3acu)))
            snprintf(reason, cap, "input is not compiler output: %s at %u has arguments or function flags", is_root ? "module" : "class body",
                     (unsigned)v->metadata.offset);
        else if (is_root && (flags & 3u))
            snprintf(reason, cap, "input is not compiler output: module code has function flags");
        else if (!is_root && !(flags & 3u) && (!slot_zero_is(file, v, XXBYTE_PYTHON_OBJECT_STR) || !class_name_matches(file, v)))
            snprintf(reason, cap, "input is not compiler output: class body at %u has no qualified name of its own in constant slot zero",
                     (unsigned)v->metadata.offset);
        else if ((flags & 0x1fe0000u) != (views[root_index].metadata.flags & 0x1fe0000u))
            snprintf(reason, cap, "input is not compiler output: future flags of the code object at %u differ from the module",
                     (unsigned)v->metadata.offset);
        else if (named && comprehension_name(name, name_size) &&
                 (v->metadata.argcount != 1 || v->metadata.posonlyargcount || v->metadata.kwonlyargcount || (flags & 0xfu) != 3u ||
                  !implicit_iterator(file, v)))
            snprintf(reason, cap, "input is not compiler output: comprehension at %u does not take one positional iterator",
                     (unsigned)v->metadata.offset);
        else if (!is_root && parent[i] != UINT32_MAX && v->mode >= XXBYTE_PYTHON_MODE(3, 11) && v->mode <= XXBYTE_PYTHON_MODE(3, 13) &&
                 !qualname_follows(&s, views, parent, root_index, i))
            snprintf(reason, cap, "input is not compiler output: co_qualname of the code object at %u does not follow the lexical nesting",
                     (unsigned)v->metadata.offset);
        else
            continue;
        ok = false;
    }
    free(views);
    free(parent);
    free(slots);
    return ok;
}
