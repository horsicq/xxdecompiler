/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * File inventories for the standalone bytecode backends. All retained spans
 * point into a single owned copy or a program allocation. */
/* C strings used in selectors and --list must fit on a single line. */
static bool xdi_module_name(const char *text, size_t n)
{
    if (!text || !n || n > 4096) return false;
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)text[i] < 32 || text[i] == 127) return false;
    return true;
}

static const char *xdi_function_name(xxdecompiler_program *p, size_t index)
{
    char text[48];
    snprintf(text, sizeof(text), "function_%zu", index);
    return xdi_copy(p, text, strlen(text));
}

static bool xdi_module_views(xxdecompiler_program *p, size_t n)
{
    p->views = xdi_allocate(p, n, sizeof(*p->views));
    if (n && !p->views) return false;
    p->count = n;
    return true;
}

static bool xdi_module_method(xxdecompiler_program *p, size_t index, const uint8_t *base, xxdecompiler_method *m, bool varargs, bool inferred)
{
    bool lua = m->family == XXDECOMPILER_FAMILY_LUA;
    size_t n = 64;
    if (!m->name) m->name = xdi_function_name(p, index);
    if (!m->name || !m->code_size || !m->code) return false;
    n += strlen(m->name);
    for (size_t i = 0; i < m->parameter_count; ++i) {
        const xxdecompiler_parameter *arg = m->parameters + i;
        if (!arg->name || !arg->type.name) return false;
        n += 2 + strlen(lua ? arg->name : arg->type.name);
    }
    char *s = xdi_allocate(p, n, 1);
    if (!s) return false;
    size_t used = (size_t)snprintf(s, n, "%s(", m->name);
    for (size_t i = 0; i < m->parameter_count; ++i) {
        const xxdecompiler_parameter *arg = m->parameters + i;
        used += (size_t)snprintf(s + used, n - used, "%s%s", i ? ", " : "", lua ? arg->name : arg->type.name);
    }
    if (varargs) used += (size_t)snprintf(s + used, n - used, "%s...", m->parameter_count ? ", " : "");
    snprintf(s + used, n - used, ")%s%s%s", lua ? "" : " -> ", lua ? "" : m->return_type.name, inferred ? " [inferred registers]" : "");
    m->selector = s;
    m->language = lua ? XXDECOMPILER_LUA : XXDECOMPILER_C;
    m->flags |= XXDECOMPILER_METHOD_STATIC;
    m->address = (uint64_t)(m->code - base);
    p->views[index].program = p;
    p->views[index].method = *m;
    return p->status == XXDECOMPILER_OK;
}

#if XXDECOMPILER_ENABLE_MACHINES
#include "xxdecompiler_wasm_input.inc"
#include "xxdecompiler_ebpf_input.inc"
#endif
#if XXDECOMPILER_ENABLE_SCRIPTS
#include "xxdecompiler_lua_input.inc"
#endif

static void xdi_open_module(xxdecompiler_program *p, const uint8_t *bytes, size_t size,
                            bool (*read_module)(xxdecompiler_program *, const uint8_t *, size_t))
{
    p->status = XXDECOMPILER_OK;
    uint8_t *copy = xdi_allocate(p, size, 1);
    if (!copy) return;
    memcpy(copy, bytes, size);
    if (!read_module(p, copy, size) && p->status == XXDECOMPILER_OK) p->status = XXDECOMPILER_INVALID_IMAGE;
}
