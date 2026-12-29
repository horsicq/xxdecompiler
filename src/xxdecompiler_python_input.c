/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_internal.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include "xxdecompiler_python_input.h"
#include <xxbyte/xxbyte_xxfc.h>

/* The marshal format is data, never executed. All object/byte ownership is
 * confined to this adapter; reference cycles do not affect destruction. */
typedef struct py_object py_object;
typedef struct py_code py_code;
enum py_kind
{
    PY_NONE,
    PY_BOOL,
    PY_INT,
    PY_FLOAT,
    PY_TEXT,
    PY_BYTES,
    PY_TUPLE,
    PY_CODE,
    PY_OTHER
};
struct py_object
{
    enum py_kind kind;
    uint64_t bits;
    const char *text;
    size_t size;
    py_object **items;
    py_code *code;
};
struct py_code
{
    xxdecompiler_method method;
    py_object *constants, *names;
    xxbyte_python_object object;
};
typedef struct py_input
{
    uint8_t *bytes;
    size_t size, cursor, allocation_bytes, allocation_count, allocation_capacity;
    void **allocations;
    xxbyte_python_file *reader;
    py_object *objects;
    size_t object_count;
    py_code **codes;
    size_t count;
    uint32_t mode;
    uint16_t magic;
    bool unit_input;
    xxdecompiler_status status;
    const xxdecompiler_python_presentation *presentation; /* borrowed only by a stack-local request copy */
} py_input;

static void *py_allocate(py_input *input, size_t count, size_t width)
{
    void *memory;
    size_t bytes;
    if (!count)
        return NULL;
    if (width && count > SIZE_MAX / width)
    {
        input->status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    bytes = count * width;
    if (input->allocation_count >= 400000 || bytes > 128u * 1024u * 1024u - input->allocation_bytes)
    {
        input->status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    if (input->allocation_count == input->allocation_capacity)
    {
        size_t capacity = input->allocation_capacity ? input->allocation_capacity * 2 : 128;
        void **list = (void **)realloc(input->allocations, capacity * sizeof(*list));
        if (!list)
        {
            input->status = XXDECOMPILER_OUT_OF_MEMORY;
            return NULL;
        }
        input->allocations = list;
        input->allocation_capacity = capacity;
    }
    memory = calloc(count, width);
    if (!memory)
    {
        input->status = XXDECOMPILER_OUT_OF_MEMORY;
        return NULL;
    }
    input->allocations[input->allocation_count++] = memory;
    input->allocation_bytes += bytes;
    return memory;
}

static bool py_utf8(const char *text, size_t size)
{
    size_t i = 0;
    while (i < size)
    {
        unsigned char first = (unsigned char)text[i++];
        unsigned extra, j;
        uint32_t cp;
        if (first < 0x80)
            continue;
        if (first >= 0xc2 && first <= 0xdf)
        {
            extra = 1;
            cp = first & 31;
        }
        else if (first >= 0xe0 && first <= 0xef)
        {
            extra = 2;
            cp = first & 15;
        }
        else if (first >= 0xf0 && first <= 0xf4)
        {
            extra = 3;
            cp = first & 7;
        }
        else
            return false;
        if (extra > size - i)
            return false;
        for (j = 0; j < extra; ++j)
        {
            unsigned char next = (unsigned char)text[i++];
            if ((next & 0xc0) != 0x80)
                return false;
            cp = cp << 6 | (next & 63);
        }
        if ((extra == 1 && cp < 0x80) || (extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) || cp > 0x10ffff)
            return false;
        /* Surrogates are accepted: marshal Unicode uses UTF-8 surrogatepass. */
    }
    return true;
}
static bool py_text_tuple(py_object *object, bool py2)
{
    size_t i;
    if (!object || object->kind != PY_TUPLE)
        return false;
    for (i = 0; i < object->size; ++i)
        if (!object->items[i] || (object->items[i]->kind != PY_TEXT && !(py2 && object->items[i]->kind == PY_BYTES)))
            return false;
    return true;
}
static bool py_resolve(void *opaque, xxdecompiler_symbol_kind kind, uint32_t index, xxdecompiler_symbol *symbol)
{
    py_code *code = (py_code *)opaque;
    py_object *object;
    if (symbol)
        memset(symbol, 0, sizeof(*symbol));
    if (!code || !symbol)
        return false;
    if (kind == XXDECOMPILER_SYMBOL_CONSTANT)
    {
        if (!code->constants || index >= code->constants->size)
            return false;
        object = code->constants->items[index];
        switch (object->kind)
        {
        case PY_NONE:
            symbol->type.kind = XXDECOMPILER_TYPE_OBJECT;
            return true;
        case PY_BOOL:
            symbol->type.kind = XXDECOMPILER_TYPE_BOOL;
            symbol->value_bits = object->bits;
            return true;
        case PY_INT:
            symbol->type.kind = XXDECOMPILER_TYPE_I8;
            symbol->value_bits = object->bits;
            return true;
        case PY_FLOAT:
            symbol->type.kind = XXDECOMPILER_TYPE_F8;
            symbol->value_bits = object->bits;
            return true;
        case PY_TEXT:
            symbol->type.kind = XXDECOMPILER_TYPE_STRING;
            symbol->text = object->text;
            symbol->text_size = object->size;
            return true;
        default:
            return false;
        }
    }
    if (kind == XXDECOMPILER_SYMBOL_NAME || kind == XXDECOMPILER_SYMBOL_GLOBAL)
    {
        if (!code->names || index >= code->names->size)
            return false;
        object = code->names->items[index];
        symbol->name = object->text;
        symbol->text = object->text;
        symbol->text_size = object->size;
        symbol->type.kind = XXDECOMPILER_TYPE_OBJECT;
        return true;
    }
    return false;
}

static py_object *py_member(py_input *input, const xxbyte_python_code_view *view, xxbyte_python_code_field field)
{
    xxbyte_python_object h = view->members[field];
    return h && h <= input->object_count ? input->objects + h - 1 : NULL;
}
static bool py_project_code(py_input *input, py_object *object, const xxbyte_python_code_view *view)
{
    py_code *code;
    py_object *bytecode, *locals, *freevars = NULL, *cells = NULL, *kinds = NULL;
    py_object *filename, *name, *qualified = NULL, *lines, *exceptions = NULL;
    uint32_t args, posonly = 0, kwonly, local_count = 0, stack, flags, firstline;
    size_t i;
    if (input->count >= 65536)
    {
        input->status = XXDECOMPILER_LIMIT_REACHED;
        return false;
    }
    code = (py_code *)py_allocate(input, 1, sizeof(*code));
    if (!code)
        return false;
    object->kind = PY_CODE;
    object->code = code;
    code->object = view->object;
    input->codes[input->count++] = code;
    const xxbyte_python_code_view *v = view;
    args = v->metadata.argcount;
    posonly = v->metadata.posonlyargcount;
    kwonly = v->metadata.kwonlyargcount;
    stack = v->metadata.stacksize;
    flags = v->metadata.flags;
    firstline = v->metadata.first_line;
    local_count = v->metadata.nlocals;
    bytecode = py_member(input, v, XXBYTE_PYTHON_CODE_BYTES);
    code->constants = py_member(input, v, XXBYTE_PYTHON_CODE_CONSTS);
    code->names = py_member(input, v, XXBYTE_PYTHON_CODE_NAMES);
    locals = py_member(input, v, v->mode >= XXBYTE_PYTHON_MODE(3, 11) ? XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES : XXBYTE_PYTHON_CODE_VARNAMES);
    kinds = py_member(input, v, XXBYTE_PYTHON_CODE_LOCALSPLUS_KINDS);
    freevars = py_member(input, v, XXBYTE_PYTHON_CODE_FREEVARS);
    cells = py_member(input, v, XXBYTE_PYTHON_CODE_CELLVARS);
    filename = py_member(input, v, XXBYTE_PYTHON_CODE_FILENAME);
    name = py_member(input, v, XXBYTE_PYTHON_CODE_NAME);
    qualified = py_member(input, v, XXBYTE_PYTHON_CODE_QUALNAME);
    lines = py_member(input, v, XXBYTE_PYTHON_CODE_LINE_TABLE);
    exceptions = py_member(input, v, XXBYTE_PYTHON_CODE_EXCEPTION_TABLE);
    if (v->metadata.argcount < 0 || v->metadata.posonlyargcount < 0 || v->metadata.kwonlyargcount < 0 || v->metadata.stacksize < 0 ||
        v->metadata.nlocals < 0)
    {
        input->status = XXDECOMPILER_INVALID_IMAGE;
        return false;
    }
    if (args > 65535 || posonly > 65535 || kwonly > 65535 || stack > 65535 || (v->mode < XXBYTE_PYTHON_MODE(3, 11) && local_count > 65535))
    {
        input->status = XXDECOMPILER_LIMIT_REACHED;
        return false;
    }
    (void)firstline;
    if (input->status != XXDECOMPILER_OK)
        return false;
    if (!bytecode || bytecode->kind != PY_BYTES || !code->constants || code->constants->kind != PY_TUPLE || !py_text_tuple(code->names, v->mode < XXBYTE_PYTHON_MODE(3, 0)) ||
        !py_text_tuple(locals, v->mode < XXBYTE_PYTHON_MODE(3, 0)) || !filename || (filename->kind != PY_TEXT && !(v->mode < XXBYTE_PYTHON_MODE(3, 0) && filename->kind == PY_BYTES)) || !name || (name->kind != PY_TEXT && !(v->mode < XXBYTE_PYTHON_MODE(3, 0) && name->kind == PY_BYTES)) || !lines ||
        lines->kind != PY_BYTES || posonly > args || (qualified && qualified->kind != PY_TEXT) ||
        (kinds && (kinds->kind != PY_BYTES || kinds->size != locals->size)) || (exceptions && exceptions->kind != PY_BYTES) ||
        (freevars && !py_text_tuple(freevars, v->mode < XXBYTE_PYTHON_MODE(3, 0))) || (cells && !py_text_tuple(cells, v->mode < XXBYTE_PYTHON_MODE(3, 0))))
    {
        input->status = XXDECOMPILER_INVALID_IMAGE;
        return false;
    }
    if (kinds)
        local_count = (uint32_t)locals->size;
    if (local_count > locals->size || args > local_count || kwonly > local_count - args)
    {
        input->status = XXDECOMPILER_INVALID_IMAGE;
        return false;
    }
    code->method.language = XXDECOMPILER_PYTHON;
    code->method.family = XXDECOMPILER_FAMILY_PYTHON;
    code->method.mode = input->mode;
    code->method.owner = filename->text;
    code->method.name = name->text;
    code->method.selector = qualified ? qualified->text : name->text;
    code->method.return_type.kind = XXDECOMPILER_TYPE_OBJECT;
    code->method.parameter_count = args;
    code->method.local_count = local_count;
    code->method.max_stack = (uint16_t)stack;
    code->method.code = (const uint8_t *)bytecode->text;
    code->method.code_size = bytecode->size;
    code->method.flags = XXDECOMPILER_METHOD_STATIC;
    code->method.resolve = py_resolve;
    code->method.resolve_context = code;
    if (args)
    {
        xxdecompiler_parameter *parameters = (xxdecompiler_parameter *)py_allocate(input, args, sizeof(*parameters));
        if (!parameters)
            return false;
        code->method.parameters = parameters;
        for (i = 0; i < args; ++i)
        {
            parameters[i].type.kind = XXDECOMPILER_TYPE_OBJECT;
            parameters[i].name = locals->items[i]->text;
        }
    }
    if (exceptions && exceptions->size)
        code->method.flags |= XXDECOMPILER_METHOD_EXCEPTION_HANDLERS | XXDECOMPILER_METHOD_UNSUPPORTED;
    if (kwonly || posonly || (flags & (0x4u | 0x8u | 0x20u | 0x80u | 0x200u)) || (freevars && freevars->size) || (cells && cells->size) ||
        !bytecode->size || memchr(name->text, 0, name->size) || !strcmp(name->text, "<module>"))
        code->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    if (kinds)
        for (i = 0; i < kinds->size; ++i)
            if ((unsigned char)kinds->text[i] & 0xc0)
                code->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    return true;
}

static void py_destroy(void *opaque)
{
    py_input *input = (py_input *)opaque;
    size_t i;
    if (!input)
        return;
    for (i = 0; i < input->allocation_count; ++i)
        free(input->allocations[i]);
    free(input->allocations);
    xxbyte_python_close(input->reader);
    free(input->bytes);
    free(input);
}
static size_t py_method_count(const void *opaque)
{
    return ((const py_input *)opaque)->count;
}
static const xxdecompiler_method *py_method_at(const void *opaque, size_t index)
{
    const py_input *input = (const py_input *)opaque;
    return index < input->count ? &input->codes[index]->method : NULL;
}
static size_t py_find_method(const void *opaque, const char *selector)
{
    const py_input *input = (const py_input *)opaque;
    size_t i;
    if (!selector)
        return SIZE_MAX;
    if (*selector == '#')
    {
        char *end;
        unsigned long long index;
        if (selector[1] < '0' || selector[1] > '9')
            return SIZE_MAX;
        index = strtoull(selector + 1, &end, 10);
        return !*end && index < input->count ? (size_t)index : SIZE_MAX;
    }
    for (i = 0; i < input->count; ++i)
        if (!strcmp(input->codes[i]->method.selector, selector))
            return i;
    for (i = 0; i < input->count; ++i)
        if (!strcmp(input->codes[i]->method.name, selector))
            return i;
    return SIZE_MAX;
}

/* Unique objects are projected once. Sorting their opening offsets retains
 * the old parser's registration order, independently of dis's legacy walk. */
typedef struct py_order
{
    xxbyte_python_object object;
    uint32_t start, end;
} py_order;
static int py_compare(const void *a, const void *b)
{
    const py_order *x = (const py_order *)a, *y = (const py_order *)b;
    return x->start < y->start ? -1 : x->start != y->start;
}
static bool py_project_objects(py_input *input)
{
    size_t n = xxbyte_python_object_count(input->reader), i, j, count = 0, depth = 0;
    uint32_t ends[66];
    py_order *order;
    if (n > 400000)
    {
        input->status = XXDECOMPILER_LIMIT_REACHED;
        return false;
    }
    input->object_count = n;
    input->objects = (py_object *)py_allocate(input, n, sizeof(py_object));
    order = (py_order *)py_allocate(input, n, sizeof(*order));
    if (!input->objects || !order)
        return false;
    for (i = 0; i < n; ++i)
    {
        xxbyte_python_object_desc d;
        py_object *o = input->objects + i;
        const uint8_t *bytes;
        xxbyte_python_object_info(input->reader, (uint32_t)i + 1, &d);
        o->kind = PY_OTHER;
        o->size = d.count;
        if (d.span.size)
        {
            order[count].object = (uint32_t)i + 1;
            order[count].start = d.span.offset;
            order[count++].end = d.span.offset + d.span.size;
        }
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
            o->kind = PY_NONE;
        else if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE)
        {
            o->kind = PY_BOOL;
            o->bits = d.kind == XXBYTE_PYTHON_OBJECT_TRUE;
        }
        else if (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
        {
            if (d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            {
                uint16_t digits[256];
                size_t total;
                int negative;
                if (d.count > 200000)
                {
                    input->status = XXDECOMPILER_LIMIT_REACHED;
                    return false;
                }
                for (j = 0; j < d.count; j += 256)
                {
                    size_t take = d.count - j;
                    if (take > 256)
                        take = 256;
                    if (xxbyte_python_long_digits(input->reader, (uint32_t)i + 1, j, digits, take, &total, &negative) != XXBYTE_STATUS_OK ||
                        (j + take == d.count && digits[take - 1] == 0))
                    {
                        input->status = XXDECOMPILER_INVALID_IMAGE;
                        return false;
                    }
                }
            }
            /* The old adapter's five-digit magnitude cutoff excluded -2**63
             * for TYPE_LONG, although TYPE_INT64 accepted that bit pattern. */
            if ((d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && !(d.kind == XXBYTE_PYTHON_OBJECT_LONG && d.int64_value == INT64_MIN))
            {
                o->kind = PY_INT;
                o->bits = (uint64_t)d.int64_value;
            }
        }
        else if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT || d.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT)
        {
            o->kind = PY_FLOAT;
            o->bits = d.real_bits;
            if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT)
            {
                char text[256], *end;
                double v;
                if (d.payload.size > 255)
                {
                    input->status = XXDECOMPILER_INVALID_IMAGE;
                    return false;
                }
                memcpy(text, input->bytes + d.payload.offset, d.payload.size);
                text[d.payload.size] = 0;
                errno = 0;
                v = strtod(text, &end);
                if (end != text + d.payload.size || errno == ERANGE)
                {
                    input->status = XXDECOMPILER_INVALID_IMAGE;
                    return false;
                }
                memcpy(&o->bits, &v, 8);
            }
        }
        else if (d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES)
        {
            char *text;
            if (d.count > (d.kind == XXBYTE_PYTHON_OBJECT_STR && !input->unit_input ? 65535u : 16u * 1024u * 1024u))
            {
                input->status = XXDECOMPILER_LIMIT_REACHED;
                return false;
            }
            if (xxbyte_python_string_bytes(input->reader, (uint32_t)i + 1, 0, d.count, &bytes) != XXBYTE_STATUS_OK)
            {
                input->status = XXDECOMPILER_INVALID_IMAGE;
                return false;
            }
            text = (char *)py_allocate(input, (size_t)d.count + 1, 1);
            if (!text)
                return false;
            memcpy(text, bytes, d.count);
            o->text = text;
            o->kind = d.kind == XXBYTE_PYTHON_OBJECT_STR ? PY_TEXT : PY_BYTES;
            if (o->kind == PY_TEXT &&
                (!py_utf8(text, d.count) || ((d.flags & XXBYTE_PYTHON_OBJECT_LATIN1) && !(d.flags & XXBYTE_PYTHON_OBJECT_ASCII))))
            {
                input->status = XXDECOMPILER_INVALID_IMAGE;
                return false;
            }
        }
        else if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_LIST || d.kind == XXBYTE_PYTHON_OBJECT_SET ||
                 d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET || d.kind == XXBYTE_PYTHON_OBJECT_SLICE)
        {
            if (d.count > 200000)
            {
                input->status = XXDECOMPILER_LIMIT_REACHED;
                return false;
            }
            if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
                o->kind = PY_TUPLE;
            o->items = (py_object **)py_allocate(input, d.count, sizeof(*o->items));
            if (d.count && !o->items)
                return false;
            for (j = 0; j < d.count; ++j)
            {
                xxbyte_python_object h;
                if (xxbyte_python_object_child(input->reader, (uint32_t)i + 1, (uint32_t)j, &h) != XXBYTE_STATUS_OK || !h || h > n)
                {
                    input->status = XXDECOMPILER_INVALID_IMAGE;
                    return false;
                }
                o->items[j] = input->objects + h - 1;
            }
        }
        else if (d.kind == XXBYTE_PYTHON_OBJECT_DICT && d.count >= 200000)
        {
            input->status = XXDECOMPILER_LIMIT_REACHED;
            return false;
        }
    }
    qsort(order, count, sizeof(*order), py_compare);
    for (i = 0; i < count; ++i)
    {
        xxbyte_python_code_view view;
        while (depth && order[i].start >= ends[depth - 1])
            --depth;
        if (depth > 64)
        {
            input->status = XXDECOMPILER_LIMIT_REACHED;
            return false;
        }
        ends[depth++] = order[i].end;
        if (xxbyte_python_object_code_view(input->reader, order[i].object, &view) == XXBYTE_STATUS_OK &&
            !py_project_code(input, input->objects + order[i].object - 1, &view))
            return false;
    }
    return true;
}

static xxbyte_python_reader_limits py_reader_limits(bool unit_input)
{
    xxbyte_python_reader_limits limits = {400000, 16u * 1024u * 1024u, 65536, 200000, 65, 200000, 65535, 16u * 1024u * 1024u, 200000};
    if (unit_input)
        limits.max_text_bytes = 16u * 1024u * 1024u;
    return limits;
}
const char *xxdecompiler_python_pyc_error(const uint8_t *bytes, size_t size, size_t *offset)
{
    if (!offset || (!bytes && size) || size > 256u * 1024u * 1024u) return NULL;
    *offset = size;
    if (!size) return "empty .pyc file";
    xxbyte_python_pyc_header header;
    xxbyte_status status = xxbyte_python_parse_pyc_header(bytes, size, &header);
    if (status == XXBYTE_STATUS_TRUNCATED) return "truncated .pyc header ends";
    if (status != XXBYTE_STATUS_OK)
    {
        *offset = 0;
        return "invalid .pyc header";
    }
    if (size == header.header_size) return "missing marshal data after .pyc header";
    xxbyte_python_file *reader = NULL;
    xxbyte_python_reader_limits limits = py_reader_limits(true);
    status = xxbyte_python_open_pyc_bounded(XXBYTE_MODE_AUTO, bytes, size, &limits, &reader);
    if (status == XXBYTE_STATUS_TRUNCATED) return "truncated marshal data ends";
    if (status == XXBYTE_STATUS_INVALID_INSTRUCTION)
    {
        *offset = header.header_size;
        return "invalid marshal stream beginning";
    }
    if (status != XXBYTE_STATUS_OK) return NULL;
    *offset = xxbyte_python_file_end(reader);
    xxbyte_python_close(reader);
    return *offset < size ? "trailing data after marshal object" : NULL;
}
static xxdecompiler_status py_open(const uint8_t *bytes, size_t size, xdc_input_adapter *out, bool unit_input)
{
    xxbyte_python_pyc_header header;
    xxbyte_status decoded;
    py_input *input;
    xxdecompiler_status status;
    xxbyte_python_reader_limits limits = py_reader_limits(unit_input);
    if (!out)
        return XXDECOMPILER_INVALID_ARGUMENT;
    memset(out, 0, sizeof(*out));
    if (!bytes)
        return XXDECOMPILER_INVALID_ARGUMENT;
    decoded = xxbyte_python_parse_pyc_header(bytes, size, &header);
    if (decoded != XXBYTE_STATUS_OK)
        return decoded == XXBYTE_STATUS_UNSUPPORTED_MODE ? XXDECOMPILER_UNSUPPORTED : XXDECOMPILER_INVALID_IMAGE;
    if (header.mode != XXBYTE_PYTHON_MODE(2, 7) && (header.mode < XXBYTE_PYTHON_MODE(3, 6) || header.mode > XXBYTE_PYTHON_MODE(3, 14)))
        return XXDECOMPILER_UNSUPPORTED;
    if ((header.mode == XXBYTE_PYTHON_MODE(3, 8) && header.magic < 3410) ||
        (header.mode == XXBYTE_PYTHON_MODE(3, 11) && header.magic < 3495))
        return XXDECOMPILER_UNSUPPORTED;
    if (size > 256u * 1024u * 1024u)
        return XXDECOMPILER_LIMIT_REACHED;
    input = (py_input *)calloc(1, sizeof(*input));
    if (!input)
        return XXDECOMPILER_OUT_OF_MEMORY;
    input->unit_input = unit_input;
    input->bytes = (uint8_t *)malloc(size);
    if (!input->bytes)
    {
        free(input);
        return XXDECOMPILER_OUT_OF_MEMORY;
    }
    memcpy(input->bytes, bytes, size);
    input->size = size;
    input->mode = header.mode;
    input->magic = header.magic;
    decoded = xxbyte_python_open_pyc_bounded(XXBYTE_MODE_AUTO, input->bytes, size, &limits, &input->reader);
    if (decoded != XXBYTE_STATUS_OK)
    {
        py_destroy(input);
        return decoded == XXBYTE_STATUS_OUT_OF_MEMORY   ? XXDECOMPILER_OUT_OF_MEMORY
               : decoded == XXBYTE_STATUS_LIMIT_REACHED ? XXDECOMPILER_LIMIT_REACHED
                                                        : XXDECOMPILER_INVALID_IMAGE;
    }
    input->codes = (py_code **)py_allocate(input, 65536, sizeof(*input->codes));
    if (input->codes && py_project_objects(input))
    {
        if (xxbyte_python_file_end(input->reader) != size)
            input->status = XXDECOMPILER_INVALID_IMAGE;
    }
    if (input->status != XXDECOMPILER_OK)
    {
        status = input->status;
        py_destroy(input);
        return status;
    }
    out->context = input;
    out->destroy = py_destroy;
    out->method_count = py_method_count;
    out->method_at = py_method_at;
    out->find_method = py_find_method;
    out->unit_count = xdc_python_unit_count;
    out->get_unit = xdc_python_get_unit;
    out->decompile_unit = xdc_python_decompile_unit;
    out->present_unit = xdc_python_present_unit;
    out->decompile_code = xdc_python_decompile_code;
    return XXDECOMPILER_OK;
}
xxdecompiler_status xdc_open_python(const uint8_t *bytes, size_t size, xdc_input_adapter *out)
{
    return py_open(bytes, size, out, false);
}
xxdecompiler_status xdc_open_python_units(const uint8_t *bytes, size_t size, xdc_input_adapter *out)
{
    return py_open(bytes, size, out, true);
}

/* Internal immutable access for the unit backend. */
const xxbyte_python_file *xdc_python_reader(const void *context)
{
    return ((const py_input *)context)->reader;
}
xxbyte_python_object xdc_python_method_object(const void *context, size_t index)
{
    const py_input *input = (const py_input *)context;
    if (index >= input->count)
        return 0;
    return input->codes[index]->object;
}
const xxdecompiler_method *xdc_python_method(const void *context, size_t index)
{
    return py_method_at(context, index);
}


const xxdecompiler_python_presentation *xdc_python_presentation(const void *context)
{
    return ((const py_input *)context)->presentation;
}
xxdecompiler_status xdc_python_present_unit(const void *context, size_t index, const xxdecompiler_unit_options *options,
    const xxdecompiler_python_presentation *presentation, xxdecompiler_unit_result *result)
{
    /* This copy borrows all reader/view storage and is never destroyed. Only
     * per-call presentation changes; the opened program stays immutable. */
    py_input request = *(const py_input *)context;
    request.presentation = presentation;
    return xdc_python_decompile_unit(&request, index, options, result);
}
