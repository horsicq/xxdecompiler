/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_precedence.h"
#include <xxbyte/xxbyte.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A bounded prefix tree protocol used only by the AST property test. It
 * bypasses recovery so every grouping decision is tested independently. */
typedef struct parser
{
    py_source source;
    py_code codes[2];
    xxbyte_python_object literals;
    const char *cursor;
    size_t nodes;
    bool failed;
} parser;
static py_expr *tree(parser *p, unsigned depth)
{
    char token[64];
    size_t length = 0;
    while (*p->cursor == ' ') ++p->cursor;
    while (p->cursor[length] && p->cursor[length] != ' ' && p->cursor[length] != '\n') ++length;
    if (!length || length >= sizeof(token) || depth > 80 || ++p->nodes > 2048) { p->failed = true; return NULL; }
    memcpy(token, p->cursor, length); token[length] = 0; p->cursor += length;
    py_expr *e = (py_expr *)xdc_arena_alloc(&p->source.arena, sizeof(*e));
    if (!e) { p->failed = true; return NULL; }
    memset(e, 0, sizeof(*e));
    const char *value = token + (token[1] == ':' ? 2 : 1);
    char *text = (char *)xdc_arena_alloc(&p->source.arena, strlen(value) + 1);
    if (!text) { p->failed = true; return NULL; }
    strcpy(text, value); e->text = text;
    unsigned arity = 0;
    switch (token[0])
    {
    case 'n': e->kind = PE_NAME; break;
    case 'i': e->kind = PE_SMALL_INT; e->arg = (uint32_t)strtoul(value, NULL, 10); break;
    case 'k':
        e->kind = PE_CONST;
        if (xxbyte_python_object_child(p->source.file, p->literals, (uint32_t)strtoul(value, NULL, 10), &e->object)
            != XXBYTE_STATUS_OK) p->failed = true;
        break;
    case 'a': e->kind = PE_ATTR; arity = 1; break;
    case 's': e->kind = PE_SUB; arity = 2; break;
    case 'u': e->kind = PE_UNARY; arity = 1; if (!strcmp(text, "not")) e->text = "not "; break;
    case 'b': e->kind = PE_BINARY; e->arg = (uint32_t)strtoul(value, NULL, 10); arity = 2; break;
    case 'c': e->kind = PE_COMPARE; arity = 2; break;
    case 'o': e->kind = PE_BOOL; arity = 2; break;
    case 'q': e->kind = PE_CONDITIONAL; arity = 3; break;
    case 'w': e->kind = PE_WALRUS; arity = 2; break;
    case 'r': e->kind = PE_STAR; arity = 1; break;
    case 'R': e->kind = PE_DSTAR; arity = 1; break;
    case 'y': e->kind = PE_YIELD; arity = (unsigned)strtoul(value, NULL, 10); if (arity > 1) p->failed = true; break;
    case 'Y': e->kind = PE_YIELD_FROM; arity = 1; break;
    case 'A': e->kind = PE_AWAIT; arity = 1; break;
    case 'F': e->kind = PE_FORMAT; e->arg = (uint32_t)strtoul(value, NULL, 10); arity = 1; break;
    case 'T': e->kind = PE_FORMAT; arity = 2; break;
    case 'D':
        e->kind = PE_DICT; e->count = 2;
        e->items = (py_expr **)xdc_arena_alloc(&p->source.arena, 2 * sizeof(*e->items));
        if (!e->items) { p->failed = true; return e; }
        e->items[0] = NULL; e->items[1] = tree(p, depth + 1);
        break;
    case 'L': e->kind = PE_FUNCTION; e->code = 1; p->codes[1].return_value = tree(p, depth + 1); break;
    case 'G':
    {
        e->kind = PE_GENEXPR; e->code = 1;
        e->c = tree(p, depth + 1); e->b = tree(p, depth + 1);
        py_expr *clause = (py_expr *)xdc_arena_alloc(&p->source.arena, sizeof(*clause));
        py_expr *target = (py_expr *)xdc_arena_alloc(&p->source.arena, sizeof(*target));
        e->items = (py_expr **)xdc_arena_alloc(&p->source.arena, sizeof(*e->items));
        if (!clause || !target || !e->items) { p->failed = true; return e; }
        memset(clause, 0, sizeof(*clause)); memset(target, 0, sizeof(*target));
        target->kind = PE_NAME; target->text = "x";
        clause->kind = PE_GEN_FOR; clause->a = target; clause->b = e->b;
        e->items[0] = clause; p->codes[1].gen_clauses = clause; p->codes[1].gen_value = e->c;
        break;
    }
    case 'K':
        e->kind = PE_CALL; e->count = 1; e->a = tree(p, depth + 1);
        e->items = (py_expr **)xdc_arena_alloc(&p->source.arena, sizeof(*e->items));
        if (!e->items || xxbyte_python_object_child(p->source.file, p->literals, 9, &e->object) != XXBYTE_STATUS_OK)
            { p->failed = true; return e; }
        e->items[0] = tree(p, depth + 1);
        break;
    case 'v':
        e->kind = PE_SLICE; e->arg = (uint32_t)strtoul(value, NULL, 10);
        if (e->arg & 1) e->a = tree(p, depth + 1);
        if (e->arg & 2) e->b = tree(p, depth + 1);
        if (e->arg & 4) e->c = tree(p, depth + 1);
        break;
    case 'f': case 't': case 'l': case 'd': case 'S': case 'h': case 'J':
        e->kind = token[0] == 'f' ? PE_CALL : token[0] == 't' ? PE_TUPLE : token[0] == 'l' ? PE_LIST
            : token[0] == 'd' ? PE_DICT : token[0] == 'h' ? PE_COMPARE_CHAIN : token[0] == 'J' ? PE_STRING : PE_SET;
        e->count = (size_t)strtoul(value, NULL, 10);
        if (e->count > 128 || (e->kind == PE_DICT && e->count % 2)) { p->failed = true; return e; }
        if (e->kind == PE_CALL) e->a = tree(p, depth + 1);
        e->items = (py_expr **)xdc_arena_alloc(&p->source.arena, (e->count + 1) * sizeof(*e->items));
        if (!e->items) { p->failed = true; return e; }
        for (size_t i = 0; i < e->count; i++) e->items[i] = tree(p, depth + 1);
        break;
    default: p->failed = true;
    }
    if (arity) e->a = tree(p, depth + 1);
    if (arity > 1) e->b = tree(p, depth + 1);
    if (arity > 2) e->c = tree(p, depth + 1);
    return e;
}
static bool render(parser *p, const char *input, xdc_writer *w)
{
    p->cursor = input; p->nodes = 0; p->failed = false;
    p->source.print_work = 100000;
    py_expr *e = tree(p, 0);
    while (*p->cursor == ' ' || *p->cursor == '\n' || *p->cursor == '\r') ++p->cursor;
    return !p->failed && !*p->cursor && py_print_expr(&p->source, w, e, 0);
}
static int unit(parser *p)
{
    static const struct { const char *tree, *expected; } cases[] = {
        { "b:0 n:a b:5 n:b n:c", "a + b * c" },
        { "b:5 b:0 n:a n:b n:c", "(a + b) * c" },
        { "b:10 b:0 n:a n:b n:c", "a + b - c" },
        { "b:0 n:a b:10 n:b n:c", "a + (b - c)" },
        { "b:11 n:a b:5 n:b n:c", "a / (b * c)" },
        { "b:8 b:8 n:a n:b n:c", "(a ** b) ** c" },
        { "b:8 n:a b:8 n:b n:c", "a ** b ** c" },
        { "u:- b:8 n:a n:b", "-a ** b" },
        { "b:8 u:- n:a n:b", "(-a) ** b" },
        { "b:8 k:1 n:x", "(-1) ** x" },
        { "b:8 i:2 k:1", "2 ** -1" },
        { "b:8 k:7 n:x", "(-0x10000000000000000000000000) ** x" },
        { "c:< c:< n:a n:b n:c", "(a < b) < c" },
        { "c:< n:a c:< n:b n:c", "a < (b < c)" },
        { "h:2 c:< n:a n:b c:< n:b n:c", "a < b < c" },
        { "c:< u:not n:a n:b", "(not a) < b" },
        { "u:not c:in n:a n:b", "not a in b" },
        { "o:or n:a o:and n:b n:c", "a or b and c" },
        { "o:and o:or n:a n:b n:c", "(a or b) and c" },
        { "o:and o:and n:a n:b n:c", "(a and b) and c" },
        { "b:7 n:a b:12 n:b b:1 n:c n:d", "a | b ^ c & d" },
        { "b:3 b:0 n:a n:b b:10 n:c n:d", "a + b << c - d" },
        { "b:4 n:a b:2 n:b n:c", "a @ (b // c)" },
        { "q n:b n:a q n:d n:c n:e", "a if b else c if d else e" },
        { "q n:c q n:b n:a n:d n:e", "(a if b else d) if c else e" },
        { "b:0 q n:b n:a n:c n:d", "(a if b else c) + d" },
        { "L n:a", "lambda : a" },
        { "f:1 L n:a n:b", "(lambda : a)(b)" },
        { "b:0 L n:a n:b", "(lambda : a) + b" },
        { "w n:a n:b", "(a := b)" },
        { "b:0 w n:a n:b n:c", "(a := b) + c" },
        { "y:1 n:a", "(yield a)" },
        { "b:0 y:1 n:a n:b", "(yield a) + b" },
        { "Y n:a", "(yield from a)" },
        { "b:8 A n:a n:b", "await a ** b" },
        { "A b:8 n:a n:b", "await (a ** b)" },
        { "a:real A n:a", "(await a).real" },
        { "A f:0 n:a", "await a()" },
        { "a:real i:1", "(1).real" },
        { "a:real k:1", "(-1).real" },
        { "a:real k:2", "1.25.real" },
        { "a:real k:3", "(-0.0).real" },
        { "a:upper k:4", "'text'.upper" },
        { "a:decode k:5", "b'bytes'.decode" },
        { "f:1 a:add n:_set s n:_globals n:fn", "_set.add(_globals[fn])" },
        { "s b:0 n:a n:b n:c", "(a + b)[c]" },
        { "s n:a v:7 n:b n:c n:d", "a[b:c:d]" },
        { "s n:a v:1 L n:b", "a[(lambda : b):]" },
        { "t:0", "()" }, { "t:1 n:a", "(a,)" },
        { "f:1 n:f t:2 n:a n:b", "f((a, b))" },
        { "f:1 n:f G n:x n:values", "f(x for x in values)" },
        { "f:2 n:f G n:x n:values n:a", "f((x for x in values), a)" },
        { "K n:f q n:b n:a n:c", "f(key=a if b else c)" },
        { "f:1 n:f r q n:b n:a n:c", "f(*(a if b else c))" },
        { "f:1 n:f R o:or n:a n:b", "f(**(a or b))" },
        { "l:2 r n:a n:b", "[*a, b]" },
        { "S:2 n:a n:b", "{a, b}" },
        { "d:2 n:a q n:c n:b n:d", "{a: b if c else d}" },
        { "d:2 L n:a n:b", "{(lambda : a): b}" },
        { "D o:or n:a n:b", "{**(a or b)}" },
        { "f:1 n:f R D q n:b n:a n:c", "f(**(a if b else c))" },
        { "F:2 n:a", "f'''{a!r}'''" },
        { "T n:a F n:b", "f'''{a:{b}}'''" },
        { "J:2 k:4 F n:a", "f'''text{a}'''" },
        { "F L n:a", "f'''{(lambda : a)}'''" },
        { "F w n:a n:b", "f'''{(a := b)}'''" },
        { "F d:2 n:a n:b", "f'''{({a: b})}'''" }
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++)
    {
        xdc_writer w; xdc_writer_init(&w, 65536);
        bool ok = render(p, cases[i].tree, &w);
        if (!ok || !w.text.data || strcmp(w.text.data, cases[i].expected))
        {
            fprintf(stderr, "case %zu: %s\nexpected %s\nactual %s\n", i, cases[i].tree, cases[i].expected, w.text.data ? w.text.data : "<failed>");
            xdc_writer_free(&w); return 1;
        }
        xdc_writer_free(&w); xdc_arena_free(&p->source.arena); xdc_arena_init(&p->source.arena, 4 * 1024 * 1024);
    }
    xdc_writer w; xdc_writer_init(&w, 65536);
    if (render(p, "b:99 n:a n:b", &w) || render(p, "?", &w) || render(p, "b:0 n:a", &w)
        || py_print_expr(&p->source, &w, NULL, 0)) return 1;
    p->source.print_work = 0;
    py_expr name = { 0 }; name.kind = PE_NAME; name.text = "a";
    if (py_print_expr(&p->source, &w, &name, 0) || py_print_expr(&p->source, &w, &name, 101)) return 1;
    name.kind = PE_UNPACK; name.a = &name; p->source.print_work = 1000;
    if (py_print_expr(&p->source, &w, &name, 0)) return 1;
    name.kind = PE_NAME; name.a = NULL;
    xdc_writer_free(&w);
    xdc_writer_init(&w, 1); p->source.print_work = 10; name.text = "long_name";
    if (py_print_expr(&p->source, &w, &name, 0)) return 1;
    xdc_writer_free(&w);
    printf("%zu expression cases, invalid trees, depth/work/output limits passed\n", sizeof(cases) / sizeof(*cases));
    return 0;
}
int main(int argc, char **argv)
{
    if (argc != 3 || (strcmp(argv[1], "--unit") && strcmp(argv[1], "--batch"))) return 2;
    FILE *f = fopen(argv[2], "rb");
    if (!f || fseek(f, 0, SEEK_END)) return 2;
    long size = ftell(f);
    if (size < 16 || size > 1048576 || fseek(f, 0, SEEK_SET)) return 2;
    uint8_t *bytes = (uint8_t *)malloc((size_t)size);
    if (!bytes || fread(bytes, 1, (size_t)size, f) != (size_t)size) return 2;
    fclose(f);
    xxbyte_python_file *file = NULL;
    if (xxbyte_python_open_pyc(UINT32_MAX, bytes, (size_t)size, &file) != XXBYTE_STATUS_OK) return 2;
    parser p = { 0 };
    p.source.file = file; p.source.codes = p.codes; p.source.count = 2;
    xxbyte_python_object root, name;
    if (xxbyte_python_parsed_code(file, 0, &root) != XXBYTE_STATUS_OK
        || xxbyte_python_object_code_view(file, root, &p.codes[0].view) != XXBYTE_STATUS_OK
        || xxbyte_python_object_child(file, p.codes[0].view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &p.literals) != XXBYTE_STATUS_OK
        || xxbyte_python_object_child(file, p.codes[0].view.members[XXBYTE_PYTHON_CODE_CONSTS], 1, &name) != XXBYTE_STATUS_OK) return 2;
    p.codes[1].view.mode = p.codes[0].view.mode;
    p.codes[1].view.members[XXBYTE_PYTHON_CODE_NAME] = name;
    p.codes[1].state = 2;
    xdc_arena_init(&p.source.arena, 4 * 1024 * 1024);
    int result = 0;
    if (!strcmp(argv[1], "--unit")) result = unit(&p);
    else
    {
        char line[65536];
        while (fgets(line, sizeof(line), stdin))
        {
            xdc_writer w; xdc_writer_init(&w, 65536);
            if (!render(&p, line, &w)) { fprintf(stderr, "invalid property tree: %s", line); result = 1; xdc_writer_free(&w); break; }
            puts(w.text.data ? w.text.data : ""); xdc_writer_free(&w);
            xdc_arena_free(&p.source.arena); xdc_arena_init(&p.source.arena, 4 * 1024 * 1024);
        }
        if (ferror(stdin)) result = 1;
    }
    xdc_arena_free(&p.source.arena); xxbyte_python_close(file); free(bytes);
    return result;
}
