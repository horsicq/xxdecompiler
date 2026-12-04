/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "elif check failed: %d\n", __LINE__); return 1; } } while (0)
static bool render(py_stmt *first, const char *expected, size_t work, size_t limit, unsigned depth)
{
    py_source s = {0}; py_code c = {0}; xdc_writer w;
    s.print_work = work;
    xdc_writer_init(&w, limit);
    bool ok = py_print_suite(&s, &w, &c, first, depth);
    bool match = expected ? ok && w.text.data && !strcmp(w.text.data, expected) : !ok;
    if (!match) fprintf(stderr, "printed: %s\n", w.text.data ? w.text.data : "<none>");
    xdc_writer_free(&w);
    return match;
}
int main(void)
{
    py_expr x = {0}; x.kind = PE_NAME; x.text = "x";
    py_stmt pass = {0}; pass.kind = PS_PASS;
    py_stmt third = {0}; third.kind = PS_IF; third.a = &x; third.body = &pass; third.orelse = &pass;
    py_stmt second = third; second.orelse = &third;
    py_stmt first = third; first.orelse = &second;
    const char *chain = "if x:\n    pass\nelif x:\n    pass\nelif x:\n    pass\nelse:\n    pass\n";
    CHECK(render(&first, chain, 1000, 4096, 0));
    py_source s = {0}; py_code c = {0}; xdc_writer w;
    s.codes = &c; s.count = 1; s.print_work = 1000;
    c.first = &first; c.state = 2; c.class_body = true;
    xdc_writer_init(&w, 4096);
    CHECK(py_print_body(&s, &w, 0, 0) && !strcmp(w.text.data, chain));
    xdc_writer_free(&w);
    py_stmt extra = pass; second.next = &extra;
    CHECK(render(&first, "if x:\n    pass\nelse:\n    if x:\n        pass\n    elif x:\n        pass\n    else:\n        pass\n    pass\n", 1000, 4096, 0));
    second.next = NULL; second.flags = 1;
    CHECK(render(&first, "if x:\n    pass\nelse:\n    if x:\n        pass\n    elif x:\n        pass\n    else:\n        pass\n", 1000, 4096, 0));
    second.flags = 0;
    py_stmt prefix = pass; prefix.next = &second; first.orelse = &prefix;
    CHECK(render(&first, "if x:\n    pass\nelse:\n    pass\n    if x:\n        pass\n    elif x:\n        pass\n    else:\n        pass\n", 1000, 4096, 0));
    first.orelse = &second;
    py_stmt loop = {0}; loop.kind = PS_WHILE; loop.a = &x; loop.body = &pass; loop.orelse = &first;
    CHECK(render(&loop, "while x:\n    pass\nelse:\n    if x:\n        pass\n    elif x:\n        pass\n    elif x:\n        pass\n    else:\n        pass\n", 1000, 4096, 0));
    py_handler handler = {0}; handler.type = &x; handler.body = &first;
    py_stmt protect = {0}; protect.kind = PS_TRY; protect.body = &first; protect.handlers = &handler;
    CHECK(render(&protect, "try:\n    if x:\n        pass\n    elif x:\n        pass\n    elif x:\n        pass\n    else:\n        pass\nexcept x:\n    if x:\n        pass\n    elif x:\n        pass\n    elif x:\n        pass\n    else:\n        pass\n", 1000, 4096, 0));
    CHECK(render(&first, NULL, 0, 4096, 0));
    CHECK(render(&first, NULL, 1000, 8, 0));
    CHECK(render(&first, NULL, 1000, 4096, 65));
    second.orelse = &first;
    CHECK(render(&first, NULL, 10000, 1048576, 0));
    second.orelse = &third; pass.next = &pass;
    CHECK(render(&pass, NULL, 20, 4096, 0));
    puts("12 elif printer cases: chains, class/suite ownership, contexts, cycles and limits passed");
    return 0;
}
