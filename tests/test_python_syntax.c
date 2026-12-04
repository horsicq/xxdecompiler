/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_syntax.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(void)
{
    size_t checks = 0;
    py_code codes[2] = {0};
    xxdecompiler_unit_code_result result = {0};
    py_source s = {0};
    s.codes = codes; s.count = 2; codes[0].result = &result;
    py_expr name = {0}, attr = {0}, call = {0}, tuple = {0}, star = {0}, value = {0};
    name.kind = PE_NAME; name.text = "target";
    attr.kind = PE_ATTR; attr.a = &name; attr.text = "member";
    call.kind = PE_CALL; call.a = &attr;
    value.kind = PE_SMALL_INT; value.arg = 7;
    star.kind = PE_STAR; star.a = &name;
    py_expr *items[] = {&star}; tuple.kind = PE_TUPLE; tuple.items = items; tuple.count = 1;
    for (unsigned minor = 4; minor <= 14; minor++)
    {
        codes[0].view.mode = XXBYTE_PYTHON_MODE(3, minor);
        const struct { py_expr_kind kind; unsigned minimum; } expressions[] = {
            {PE_WALRUS,8}, {PE_FORMAT,6}, {PE_STRING,6}, {PE_TEMPLATE,14},
            {PE_AWAIT,5}, {PE_STAR,5}, {PE_DSTAR,5}, {PE_TYPE_ALIAS,12}, {PE_TYPE_PARAM,12}
        };
        for (size_t i = 0; i < sizeof(expressions)/sizeof(*expressions); i++)
        {
            py_expr e = {0}; e.kind = expressions[i].kind; result.reason[0] = 0;
            CHECK(py_syntax_expression(&s, &e) == (minor >= expressions[i].minimum));
            CHECK((result.reason[0] != 0) == (minor < expressions[i].minimum));
        }
        py_expr *dict_items[] = {NULL, &name};
        py_expr dict = {0}; dict.kind = PE_DICT; dict.items = dict_items; dict.count = 2;
        s.print_work = 10;
        CHECK(py_syntax_expression(&s, &dict) == (minor >= 5));
        py_stmt st = {0}; st.kind = PS_FOR; st.flags = 1;
        CHECK(py_syntax_statement(&s, &st) == (minor >= 5));
        st.kind = PS_WITH;
        CHECK(py_syntax_statement(&s, &st) == (minor >= 5));
        st.kind = PS_MATCH;
        CHECK(py_syntax_statement(&s, &st) == (minor >= 10));
        st.kind = PS_TRY; st.flags = 2;
        CHECK(py_syntax_statement(&s, &st) == (minor >= 11));
        st.kind = PS_TYPE_ALIAS;
        CHECK(py_syntax_statement(&s, &st) == (minor >= 12));
        codes[0].view.metadata.posonlyargcount = 1;
        CHECK(py_syntax_parameters(&s, codes) == (minor >= 8));
        codes[0].view.metadata.posonlyargcount = 0;
        CHECK(py_syntax_parameters(&s, codes));
        CHECK(py_syntax_decorator(&s, &call));
        CHECK(py_syntax_decorator(&s, &name));
        CHECK(py_syntax_decorator(&s, &value) == (minor >= 9));
        CHECK(py_syntax_starred_tuple(&s, &tuple) == (minor < 8));
        codes[1].view.metadata.flags = 0;
        CHECK(py_syntax_async_comprehension(&s, 1) == (minor >= 7));
        codes[1].view.metadata.flags = 0x80;
        CHECK(py_syntax_async_comprehension(&s, 1) == (minor >= 6));
        py_expr empty_args = {0}, empty_constant = {0}, positional = {0}, keywords = {0}, expanded = {0};
        empty_args.kind = PE_TUPLE; empty_constant.kind = PE_CONST;
        positional.kind = PE_STAR; positional.a = &empty_args; keywords.kind = PE_DSTAR;
        py_expr *arguments[] = {&positional, &keywords};
        expanded.kind = PE_CALL; expanded.items = arguments; expanded.count = 2; expanded.flags = 4;
        CHECK(py_syntax_empty_arguments(&s, &expanded));
        positional.a = &empty_constant;
        CHECK(py_syntax_empty_arguments(&s, &expanded) == (minor < 7 || minor >= 10));
        positional.a = &empty_args; expanded.flags = 0;
        CHECK(py_syntax_empty_arguments(&s, &expanded) == (minor >= 7 && minor <= 9));
        py_expr call_tuple = {0}; call_tuple.kind = PE_TUPLE; call_tuple.flags = 2;
        CHECK(py_syntax_expression(&s, &call_tuple) == (minor >= 9));
    }
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 6);
    py_expr a = {0}, b = {0}, w1 = {0}, w2 = {0};
    a.kind = b.kind = PE_NAME; a.text = "a"; b.text = "b";
    w1.kind = w2.kind = PE_WALRUS; w1.a = &a; w1.b = &value; w2.a = &b; w2.b = &w1;
    xdc_writer w; xdc_writer_init(&w, 4096); s.print_work = 1000;
    CHECK(py_syntax_assignment(&s, &w, &name, &w2));
    CHECK(!strcmp(w.text.data, "a = b = target = 7"));
    xdc_writer_free(&w);
    /* Exercise the actual printer dispatch, including refusals before it can
     * dereference an unsupported statement's payload. */
    result.reason[0] = 0; s.print_work = 1000;
    xdc_writer_init(&w, 4096);
    CHECK(!py_print_expr(&s, &w, &w1, 0));
    CHECK(strstr(result.reason, "assignment expression") != NULL);
    xdc_writer_free(&w);
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 8); result.reason[0] = 0;
    xdc_writer_init(&w, 4096);
    CHECK(py_print_expr(&s, &w, &w1, 0));
    CHECK(!strcmp(w.text.data, "(a := 7)"));
    xdc_writer_free(&w);
    py_stmt unsupported = {0}; unsupported.kind = PS_MATCH;
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 9); result.reason[0] = 0;
    xdc_writer_init(&w, 4096);
    CHECK(!py_print_suite(&s, &w, codes, &unsupported, 0));
    CHECK(strstr(result.reason, "match") != NULL);
    xdc_writer_free(&w);
    unsupported.kind = PS_TRY; unsupported.flags = 2;
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 10); result.reason[0] = 0;
    xdc_writer_init(&w, 4096);
    CHECK(!py_print_suite(&s, &w, codes, &unsupported, 0));
    CHECK(strstr(result.reason, "except*") != NULL);
    xdc_writer_free(&w);
    unsupported.kind = PS_TYPE_ALIAS;
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 11); result.reason[0] = 0;
    xdc_writer_init(&w, 4096);
    CHECK(!py_print_suite(&s, &w, codes, &unsupported, 0));
    CHECK(strstr(result.reason, "type statement") != NULL);
    xdc_writer_free(&w);
    py_expr definition = {0}; definition.kind = PE_FUNCTION; definition.code = 1;
    py_expr *decorators[] = {&value}; definition.items = decorators; definition.count = 1;
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 8); result.reason[0] = 0;
    xdc_writer_init(&w, 4096);
    CHECK(!py_print_def(&s, &w, "probe", &definition, 0));
    CHECK(strstr(result.reason, "decorator") != NULL);
    xdc_writer_free(&w);
    definition.type_params = &name;
    codes[0].view.mode = XXBYTE_PYTHON_MODE(3, 11); result.reason[0] = 0;
    xdc_writer_init(&w, 4096);
    CHECK(!py_type_parameters_print(&s, &w, &definition, 0));
    CHECK(strstr(result.reason, "generic parameters") != NULL);
    xdc_writer_free(&w);
    w1.b = &w1; xdc_writer_init(&w, 4096); s.print_work = 1000;
    CHECK(!py_syntax_assignment(&s, &w, &name, &w1));
    xdc_writer_free(&w);
    s.print_work = 0; xdc_writer_init(&w, 4096);
    CHECK(!py_syntax_assignment(&s, &w, &name, &w2));
    xdc_writer_free(&w);
    printf("%zu release boundary, ordering and bounded-failure checks passed\n", checks);
    return 0;
}


