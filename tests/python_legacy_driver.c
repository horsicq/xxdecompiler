/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
static void num(uint64_t n)
{
    unsigned i;
    for (i = 0; i < 8; ++i)
        putchar((int)((n >> (i * 8)) & 255));
}
static void blob(const char *s, size_t n)
{
    num(n);
    if (n)
        fwrite(s, 1, n, stdout);
}
static void str(const char *s)
{
    blob(s, s ? strlen(s) : 0);
}
int main(void)
{
    char path[8192];
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    while (fgets(path, sizeof(path), stdin))
    {
        xxdecompiler_status status;
        xxdecompiler_program *p;
        size_t i, j, k, n;
        path[strcspn(path, "\r\n")] = 0;
        p = xxdecompiler_open_file(path, &status);
        num(status);
        n = xxdecompiler_method_count(p);
        num(n);
        for (i = 0; i < n; ++i)
        {
            const xxdecompiler_method *m = xxdecompiler_method_at(p, i);
            xxdecompiler_result r = {0};
            char selector[32];
            str(m->owner);
            str(m->name);
            str(m->selector);
            num(m->mode);
            num(m->flags);
            num(m->parameter_count);
            num(m->local_count);
            num(m->max_stack);
            blob((const char *)m->code, m->code_size);
            for (j = 0; j < m->parameter_count; ++j)
            {
                num(m->parameters[j].type.kind);
                str(m->parameters[j].name);
            }
            snprintf(selector, sizeof(selector), "#%zu", i);
            num(xxdecompiler_find_method(p, selector));
            num(xxdecompiler_find_method(p, m->name));
            num(xxdecompiler_find_method(p, m->selector));
            /* Exhaustive resolver slots through the code-size bound, plus a
             * sentinel; corpus constants/names are smaller than this bound. */
            for (k = 0; k < 3; ++k)
                for (j = 0; j <= m->code_size; ++j)
                {
                    xxdecompiler_symbol s = {0};
                    xxdecompiler_symbol_kind kind = k == 0   ? XXDECOMPILER_SYMBOL_CONSTANT
                                                    : k == 1 ? XXDECOMPILER_SYMBOL_NAME
                                                             : XXDECOMPILER_SYMBOL_GLOBAL;
                    int ok = m->resolve && m->resolve(m->resolve_context, kind, (uint32_t)j, &s);
                    if (ok)
                    {
                        num(j + 1);
                        num(s.type.kind);
                        num(s.value_bits);
                        str(s.name);
                        blob(s.text, s.text_size);
                    }
                    if (j == m->code_size)
                        num(0);
                }
            num(xxdecompiler_decompile(p, i, NULL, &r));
            num(r.byte_offset);
            str(r.diagnostic);
            blob(r.source, r.source_size);
            xxdecompiler_result_free(&r);
        }
        xxdecompiler_close(p);
        if (ferror(stdout))
            return 1;
    }
    return ferror(stdin) || fflush(stdout) ? 1 : 0;
}
