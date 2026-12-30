/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * Compiler-produced eBPF ELF64 relocatable objects. Section-relative
 * STT_FUNC extents delimit the methods. Optional BTF supplies prototypes. */
typedef struct xdi_bpf_section {
    const uint8_t *data;
    size_t size;
    uint32_t type, link, info;
    uint64_t stride;
    bool executable;
    uint8_t *relocated;
} xdi_bpf_section;

typedef struct xdi_btf_function {
    const char *name;
    uint32_t prototype;
} xdi_btf_function;

typedef struct xdi_btf {
    const uint8_t **types;
    size_t count;
    xdi_bpf_section strings;
    xdi_btf_function *functions;
    size_t function_count;
    bool big;
} xdi_btf;

static uint64_t xdi_bpf_uint(const uint8_t *p, unsigned n, bool big)
{
    uint64_t value = 0;
    for (unsigned i = 0; i < n; ++i) value = (value << 8) | p[big ? i : n - 1 - i];
    return value;
}

static uint32_t xdi_bpf_u32(const uint8_t *p, bool big)
{
    return (uint32_t)xdi_bpf_uint(p, 4, big);
}

static const char *xdi_bpf_string(const xdi_bpf_section *s, uint32_t offset)
{
    if (!s->data || offset >= s->size) return NULL;
    const char *p = (const char *)s->data + offset;
    size_t n = s->size - offset;
    const char *end = memchr(p, 0, n > 4097 ? 4097 : n);
    return end && xdi_module_name(p, (size_t)(end - p)) ? p : NULL;
}

static int xdi_btf_compare(const void *a, const void *b)
{
    return strcmp(((const xdi_btf_function *)a)->name, ((const xdi_btf_function *)b)->name);
}

static bool xdi_btf_read(xxdecompiler_program *p, xdi_btf *btf, const xdi_bpf_section *s)
{
    const uint8_t *h = s->data;
    bool big = btf->big;
    if (s->size < 24 || xdi_bpf_uint(h, 2, big) != 0xeb9f || h[2] != 1) return false;
    size_t header_size = xdi_bpf_u32(h + 4, big);
    size_t offset = xdi_bpf_u32(h + 8, big), size = xdi_bpf_u32(h + 12, big);
    size_t strings = xdi_bpf_u32(h + 16, big), length = xdi_bpf_u32(h + 20, big);
    if (header_size < 24 || header_size > s->size || offset > s->size - header_size || size > s->size - header_size - offset ||
        strings > s->size - header_size || length > s->size - header_size - strings) return false;
    btf->strings.data = h + header_size + strings;
    btf->strings.size = length;
    btf->types = xdi_allocate(p, 1 + size / 12, sizeof(*btf->types));
    btf->functions = xdi_allocate(p, size / 12, sizeof(*btf->functions));
    if (p->status != XXDECOMPILER_OK) return false;
    const uint8_t *t = h + header_size + offset;
    while (size) {
        if (size < 12) return false;
        uint32_t info = xdi_bpf_u32(t + 4, big), count = info & 65535;
        size_t bytes = 12;
        switch ((info >> 24) & 31) {
            case 1: case 14: case 17: bytes += 4; break; /* int, var, decl_tag */
            case 3: bytes += 12; break;                   /* array */
            case 4: case 5: case 15: case 19: bytes += count * 12; break;
            case 6: case 13: bytes += count * 8; break; /* enum, func_proto */
            case 12: {
                const char *name = xdi_bpf_string(&btf->strings, xdi_bpf_u32(t, big));
                if (!name) return false;
                btf->functions[btf->function_count++] = (xdi_btf_function){name, xdi_bpf_u32(t + 8, big)};
                break;
            }
            case 2: case 7: case 8: case 9: case 10: case 11: case 16: case 18: break;
            default: return false;
        }
        if (bytes > size) return false;
        btf->types[++btf->count] = t;
        t += bytes;
        size -= bytes;
    }
    if (btf->function_count) qsort(btf->functions, btf->function_count, sizeof(*btf->functions), xdi_btf_compare);
    return true;
}

static xxdecompiler_type xdi_btf_type(const xdi_btf *btf, uint32_t index, unsigned *flags)
{
    for (unsigned depth = 0; depth < 64; ++depth) {
        if (!index) return (xxdecompiler_type){XXDECOMPILER_TYPE_VOID, "void"};
        if (index > btf->count) break;
        const uint8_t *t = btf->types[index];
        uint32_t info = xdi_bpf_u32(t + 4, btf->big), kind = (info >> 24) & 31;
        uint32_t size = xdi_bpf_u32(t + 8, btf->big);
        if (kind == 2) return (xxdecompiler_type){XXDECOMPILER_TYPE_U8, "ptr64"};
        if (kind == 1 || kind == 6 || kind == 19) {
            bool sign = kind == 1 ? (xdi_bpf_u32(t + 12, btf->big) & 0x01000000u) != 0 : (info >> 31) != 0;
            if (size == 4) return (xxdecompiler_type){sign ? XXDECOMPILER_TYPE_I4 : XXDECOMPILER_TYPE_U4, sign ? "i32" : "u32"};
            if (size == 8) return (xxdecompiler_type){sign ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_U8, sign ? "i64" : "u64"};
        }
        if (kind != 8 && kind != 9 && kind != 10 && kind != 11 && kind != 18) break;
        index = size; /* typedef, volatile, const, restrict, type_tag */
    }
    *flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    return (xxdecompiler_type){XXDECOMPILER_TYPE_UNSUPPORTED, "?"};
}

static bool xdi_bpf_signature(xxdecompiler_program *p, const xdi_btf *btf, xxdecompiler_method *m, bool *inferred)
{
    const xdi_btf_function key = {m->name, 0};
    const xdi_btf_function *entry = NULL;
    if (btf->function_count) entry = bsearch(&key, btf->functions, btf->function_count, sizeof(*entry), xdi_btf_compare);
    const uint8_t *proto = NULL;
    if (entry) {
        if (!entry->prototype || entry->prototype > btf->count) return false;
        proto = btf->types[entry->prototype];
        uint32_t info = xdi_bpf_u32(proto + 4, btf->big);
        if (((info >> 24) & 31) != 13) return false;
        m->parameter_count = info & 65535;
        m->return_type = xdi_btf_type(btf, xdi_bpf_u32(proto + 8, btf->big), &m->flags);
        if (m->parameter_count > 5) m->flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    } else {
        *inferred = true;
        m->return_type = (xxdecompiler_type){XXDECOMPILER_TYPE_U8, "u64"};
        if (!xdc_ebpf_input_count(m, &m->parameter_count)) m->flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    }
    xxdecompiler_parameter *params = xdi_allocate(p, m->parameter_count, sizeof(*params));
    if (m->parameter_count && !params) return false;
    m->parameters = params;
    for (size_t i = 0; i < m->parameter_count; ++i) {
        if (proto) {
            const uint8_t *arg = proto + 12 + i * 8;
            params[i].name = xdi_bpf_string(&btf->strings, xdi_bpf_u32(arg, btf->big));
            params[i].type = xdi_btf_type(btf, xdi_bpf_u32(arg + 4, btf->big), &m->flags);
            if (params[i].type.kind == XXDECOMPILER_TYPE_VOID) m->flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        } else params[i].type = m->return_type;
        if (!params[i].name) params[i].name = xdi_argument_name(p, i);
    }
    return true;
}

static bool xdi_read_ebpf(xxdecompiler_program *p, const uint8_t *base, size_t size)
{
    uint32_t mode;
    bool big = base[5] == 2;
    if (size < 64 || base[4] != 2 || xdi_bpf_uint(base + 16, 2, big) != 1 ||
        xxbyte_ebpf_elf_mode(base, size, &mode) != XXBYTE_STATUS_OK || (mode & ~XXBYTE_EBPF_MODE_BIG_ENDIAN)) return false;
    uint64_t start = xdi_bpf_uint(base + 40, 8, big);
    size_t stride = (size_t)xdi_bpf_uint(base + 58, 2, big), count = (size_t)xdi_bpf_uint(base + 60, 2, big);
    size_t strings = (size_t)xdi_bpf_uint(base + 62, 2, big);
    if (start > size || stride < 64 || count > (size - (size_t)start) / stride || strings >= count) return false;
    xdi_bpf_section *sections = xdi_allocate(p, count, sizeof(*sections));
    if (!sections) return false;
    const xdi_bpf_section *symbols = NULL;
    xdi_btf btf = {0};
    btf.big = big;
    for (size_t i = 1; i < count; ++i) {
        const uint8_t *sh = base + start + i * stride;
        xdi_bpf_section *s = &sections[i];
        s->type = xdi_bpf_u32(sh + 4, big);
        if (s->type == 8) continue; /* SHT_NOBITS */
        uint64_t off = xdi_bpf_uint(sh + 24, 8, big), length = xdi_bpf_uint(sh + 32, 8, big);
        if (off > size || length > size - off) return false;
        s->data = base + off;
        s->size = (size_t)length;
        s->link = xdi_bpf_u32(sh + 40, big);
        s->info = xdi_bpf_u32(sh + 44, big);
        s->stride = xdi_bpf_uint(sh + 56, 8, big);
        s->executable = s->type == 1 && (xdi_bpf_uint(sh + 8, 8, big) & 4);
        if (s->type == 2) symbols = s;
    }
    if (!symbols || symbols->stride != 24 || symbols->size % 24 || symbols->link >= count || sections[symbols->link].type != 3) return false;
    for (size_t i = 1; i < count; ++i) {
        const xdi_bpf_section *s = sections + i;
        const char *name = xdi_bpf_string(sections + strings, xdi_bpf_u32(base + start + i * stride, big));
        if (name && !strcmp(name, ".BTF") && !xdi_btf_read(p, &btf, s)) return false;
        if (s->type != 4 && s->type != 9) continue; /* SHT_RELA and SHT_REL */
        if (s->info >= count || s->stride != (s->type == 4 ? 24u : 16u) || s->size % s->stride) return false;
        xdi_bpf_section *target = sections + s->info;
        if (!target->executable) continue;
        if (!target->relocated) target->relocated = xdi_allocate(p, 1 + target->size / 8, 1);
        if (!target->relocated) return false;
        for (size_t off = 0; off < s->size; off += (size_t)s->stride) {
            uint64_t where = xdi_bpf_uint(s->data + off, 8, big);
            if (where >= target->size) return false;
            target->relocated[where / 8] = 1;
        }
    }
    size_t n = 0;
    for (size_t off = 0; off < symbols->size; off += 24) {
        const uint8_t *sym = symbols->data + off;
        if ((sym[4] & 15) == 2 && xdi_bpf_uint(sym + 6, 2, big)) ++n;
    }
    if (!n || !xdi_module_views(p, n)) return false;
    size_t index = 0, total = 0;
    for (size_t off = 0; off < symbols->size; off += 24) {
        const uint8_t *sym = symbols->data + off;
        size_t section = (size_t)xdi_bpf_uint(sym + 6, 2, big);
        if ((sym[4] & 15) != 2 || !section) continue;
        if (section >= count || !sections[section].executable) return false;
        const xdi_bpf_section *text = sections + section;
        uint64_t pos = xdi_bpf_uint(sym + 8, 8, big), length = xdi_bpf_uint(sym + 16, 8, big);
        if (!length || pos % 8 || length % 8 || pos > text->size || length > text->size - pos) return false;
        total += (size_t)length;
        if (total > 2 * size) return false; /* bound work on overlapping aliases */
        xxdecompiler_method m = {0};
        m.name = xdi_bpf_string(sections + symbols->link, xdi_bpf_u32(sym, big));
        if (!m.name) m.name = xdi_function_name(p, index);
        if (!m.name) return false;
        m.family = XXDECOMPILER_FAMILY_EBPF;
        m.mode = mode;
        m.code = text->data + pos;
        m.code_size = (size_t)length;
        if (text->relocated && memchr(text->relocated + pos / 8, 1, m.code_size / 8)) m.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        bool inferred = false;
        if (!xdi_bpf_signature(p, &btf, &m, &inferred)) return false;
        if (!xdi_module_method(p, index++, base, &m, false, inferred)) return false;
    }
    return true;
}
