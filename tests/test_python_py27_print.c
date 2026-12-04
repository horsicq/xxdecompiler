/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_py27_print.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static py_expr name(const char *text)
{
    py_expr result = { 0 };
    result.kind = PE_NAME; result.text = text;
    return result;
}
static bool statements(py_source *s, xdc_writer *w)
{
    py_expr a = name("a"), b = name("b"), f = name("f"), g = name("g"), l = name("l"), script = name("s");
    py_expr type = name("E"), value = name("v"), tb = name("tb"), alias = name("e");
    py_expr *items[] = { &a, &b };
    if (!xdc_writer_write(w, "def printing(a, b, f):\n") || !xdc_writer_indent(w, 1)) return false;
    for (unsigned redirect = 0; redirect < 2; ++redirect)
        for (unsigned form = 0; form < 3; ++form)
            if (!py27_print_print(s, w, redirect ? &f : NULL, items, form ? 2 : 0, form != 2, 0)) return false;
    if (!xdc_writer_indent(w, -1) || !xdc_writer_write(w, "def executing(s, g, l):\n") || !xdc_writer_indent(w, 1)
        || !py27_print_exec(s, w, &script, NULL, NULL, 0) || !py27_print_exec(s, w, &script, &g, NULL, 0)
        || !py27_print_exec(s, w, &script, &g, &l, 0) || !xdc_writer_indent(w, -1)
        || !xdc_writer_write(w, "def representation(a):\n    return ") || !py27_print_backquote(s, w, &a, 0)
        || !xdc_writer_write(w, "\n")) return false;
    for (unsigned count = 0; count <= 3; ++count)
    {
        char header[64];
        snprintf(header, sizeof(header), "def raising%u(E, v, tb):\n", count);
        if (!xdc_writer_write(w, header) || !xdc_writer_indent(w, 1)
            || !py27_print_raise(s, w, count ? &type : NULL, count >= 2 ? &value : NULL, count == 3 ? &tb : NULL, 0)
            || !xdc_writer_indent(w, -1)) return false;
    }
    if (!xdc_writer_write(w, "def handling():\n    try:\n        work()\n    ")
        || !py27_print_except(s, w, &type, &alias, 0) || !xdc_writer_write(w, "\n        pass\n")) return false;
    py_expr c = name("c"), d = name("d"), inner = { 0 }, outer = { 0 };
    py_expr *inner_items[] = { &c, &d }, *outer_items[] = { &b, &inner };
    inner.kind = outer.kind = PE_TUPLE; inner.count = outer.count = 2;
    inner.items = inner_items; outer.items = outer_items;
    return xdc_writer_write(w, "def parameters(") && py27_print_parameter(s, w, &a, 0)
        && xdc_writer_write(w, ", ") && py27_print_parameter(s, w, &outer, 0)
        && xdc_writer_write(w, "):\n    return a, b, c, d\n");
}
static int unit(py_source *s)
{
    xdc_writer w;
    xdc_writer_init(&w, 65536);
    py_expr a = name("a"), tuple = { 0 };
    py_expr *items[] = { &tuple };
    tuple.kind = PE_TUPLE; tuple.count = 1; tuple.items = items;
    py_expr async_name = name("async"), true_name = name("True"), exec_name = name("exec");
    py_expr print_name = name("print"), none_read = name("None"), none_write = name("None");
    none_read.flags = 1;
    if (py27_identifier("print", 0) || !py27_identifier("print", 0x10000u)
        || py27_identifier("exec", 0) || py27_identifier("a-b", 0) || py27_identifier("", 0)
        || !py27_identifier("async", 0) || !py27_identifier("True", 0)
        || !py_print_expr(s, &w, &async_name, 0) || !py_print_expr(s, &w, &true_name, 0)
        || py_print_expr(s, &w, &exec_name, 0) || py_print_expr(s, &w, &print_name, 0)
        || py_print_expr(s, &w, &none_write, 0) || !py_print_expr(s, &w, &none_read, 0)
        || py27_print_print(s, &w, NULL, NULL, 1, true, 0)
        || py27_print_print(s, &w, NULL, NULL, 0, false, 0)
        || py27_print_exec(s, &w, &a, NULL, &a, 0)
        || py27_print_raise(s, &w, NULL, &a, NULL, 0)
        || py27_print_raise(s, &w, &a, NULL, &a, 0)
        || py27_print_except(s, &w, NULL, &a, 0)
        || py27_print_parameter(s, &w, &tuple, 0)
        || py27_print_literal(s, &w, 0, 0)
        || py27_print_future(&w, 0x40000u) || py27_print_future(&w, 0x10u)) return 1;
    s->print_work = 0;
    if (py27_print_backquote(s, &w, &a, 0)) return 1;
    s->print_work = 10000;
    if (py27_print_backquote(s, &w, &a, 65)) return 1;
    s->codes[0].view.metadata.flags = 0x10000u;
    if (!py_print_expr(s, &w, &print_name, 0) || py27_print_print(s, &w, NULL, NULL, 0, true, 0)) return 1;
    s->codes[0].view.metadata.flags = 0;
    s->codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 13);
    if (py27_print_backquote(s, &w, &a, 0)) return 1;
    s->codes[0].view.mode = XXBYTE_PYTHON_MODE(2, 7);
    xdc_writer_free(&w); xdc_writer_init(&w, 1);
    if (py27_print_exec(s, &w, &a, NULL, NULL, 0)) return 1;
    xdc_writer_free(&w);
    puts("2.7 helper refusals, keyword flags, recursion/work/output bounds passed");
    return 0;
}
int main(int argc, char **argv)
{
    py_source s = { 0 };
    py_code code = { 0 };
    s.codes = &code; s.count = 1; s.print_work = 1000000;
    code.view.mode = XXBYTE_PYTHON_MODE(2, 7);
    xdc_arena_init(&s.arena, 4 * 1024 * 1024);
    if (argc == 2 && !strcmp(argv[1], "--unit"))
    {
        int rc = unit(&s); xdc_arena_free(&s.arena); return rc;
    }
    xdc_writer w;
    xdc_writer_init(&w, 1048576);
    bool ok = false;
    xxbyte_python_file *file = NULL;
    uint8_t *bytes = NULL;
    if (argc == 2 && !strcmp(argv[1], "--statements")) ok = statements(&s, &w);
    else if (argc == 2 && !strcmp(argv[1], "--futures")) ok = py27_print_future(&w, 0x3e000u);
    else if (argc == 4 && !strcmp(argv[1], "--literal"))
    {
        FILE *input = fopen(argv[2], "rb");
        long length = -1;
        if (input && !fseek(input, 0, SEEK_END)) length = ftell(input);
        if (length >= 8 && length <= 1048576 && !fseek(input, 0, SEEK_SET))
        {
            bytes = (uint8_t *)malloc((size_t)length);
            if (bytes && fread(bytes, 1, (size_t)length, input) == (size_t)length
                && xxbyte_python_open_pyc(UINT32_MAX, bytes, (size_t)length, &file) == XXBYTE_STATUS_OK)
            {
                xxbyte_python_object root, value;
                s.file = file;
                if (xxbyte_python_parsed_code(file, 0, &root) == XXBYTE_STATUS_OK
                    && xxbyte_python_object_code_view(file, root, &code.view) == XXBYTE_STATUS_OK
                    && xxbyte_python_object_child(file, code.view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &value) == XXBYTE_STATUS_OK)
                {
                    code.view.metadata.flags = (uint32_t)strtoul(argv[3], NULL, 0);
                    xxbyte_python_object identifier;
                    xxbyte_python_object_desc names;
                    const char *module = py_text(&s, code.view.members[XXBYTE_PYTHON_CODE_NAME], false);
                    const char *spelling = NULL;
                    if (xxbyte_python_object_info(file, code.view.members[XXBYTE_PYTHON_CODE_NAMES], &names) == XXBYTE_STATUS_OK
                        && names.kind == XXBYTE_PYTHON_OBJECT_TUPLE && names.count <= 64)
                        for (uint32_t i = 0; i < names.count; ++i)
                            if (xxbyte_python_object_child(file, code.view.members[XXBYTE_PYTHON_CODE_NAMES], i, &identifier) == XXBYTE_STATUS_OK)
                            {
                                const char *candidate = py_text(&s, identifier, true);
                                if (candidate && !strcmp(candidate, "value")) spelling = candidate;
                            }
                    ok = module && !strcmp(module, "<module>") && spelling && !strcmp(spelling, "value")
                        && !py27_text(&s, code.view.members[XXBYTE_PYTHON_CODE_NAME], true)
                        && py_print_literal(&s, &w, value, 0);
                }
            }
        }
        if (input) fclose(input);
    }
    if (ok && w.text.data) fputs(w.text.data, stdout);
    xdc_writer_free(&w); xdc_arena_free(&s.arena);
    if (file) xxbyte_python_close(file);
    free(bytes);
    return ok ? 0 : 1;
}
