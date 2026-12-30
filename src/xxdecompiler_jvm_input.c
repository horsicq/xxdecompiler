/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * Bounded class-file metadata reader; JVMS 4. */
#include "xxdecompiler_internal.h"
#include "xxdecompiler_jvm_dynamic.h"
#include <xxfclib/io/xx_io.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct jvi_cp {
    uint8_t tag, kind;
    uint16_t a, b;
    uint16_t enclosing, boundary;
    uint64_t bits, hash;
    char *text, *class_name;
    size_t text_size;
    xxdecompiler_symbol symbol;
    bool symbol_ready;
    const xxdecompiler_method *synthetic;
} jvi_cp;
typedef struct jvi_bootstrap {
    uint16_t handle, count, *arguments;
} jvi_bootstrap;
typedef struct jvi_member {
    uint16_t flags, name, descriptor;
} jvi_member;
typedef struct jvi_method {
    xxdecompiler_method view;
    const char *descriptor;
    uint16_t flags, name_index, descriptor_index;
} jvi_method;
typedef struct jvi_definition {
    uint16_t name, descriptor, flags;
    bool method;
    uint16_t method_index;
} jvi_definition;
typedef struct jvi_program {
    uint8_t *bytes;
    size_t size, budget;
    jvi_cp *pool;
    uint16_t pool_count, major, bootstrap_count;
    jvi_bootstrap *bootstraps;
    jvi_member *fields;
    size_t field_count;
    jvi_method *methods;
    size_t method_count;
    char *owner, *superclass;
    uint16_t class_flags, self_class;
    jvi_definition *definitions;
    size_t definition_capacity, comparison_bytes;
    xxdecompiler_status status;
} jvi_program;
typedef struct jvi_cursor {
    jvi_program *program;
    size_t offset, end;
} jvi_cursor;
static bool jvi_fail(jvi_program *p, xxdecompiler_status status)
{
    if (!p->status) p->status = status;
    return false;
}
static void *jvi_alloc(jvi_program *p, size_t size)
{
    void *value;
    if (size > 64u * 1024u * 1024u - p->budget) {
        jvi_fail(p, XXDECOMPILER_LIMIT_REACHED);
        return NULL;
    }
    value = calloc(size ? size : 1, 1);
    if (!value) {
        jvi_fail(p, XXDECOMPILER_OUT_OF_MEMORY);
        return NULL;
    }
    p->budget += size;
    return value;
}
static const uint8_t *jvi_take(jvi_cursor *c, size_t size)
{
    const uint8_t *value;
    if (c->offset > c->end || size > c->end - c->offset) {
        jvi_fail(c->program, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    value = c->program->bytes + c->offset;
    c->offset += size;
    return value;
}
static bool jvi_u2(jvi_cursor *c, uint16_t *value)
{
    const uint8_t *data = jvi_take(c, 2);
    if (!data) return false;
    *value = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
    return true;
}
static bool jvi_u4(jvi_cursor *c, uint32_t *value)
{
    const uint8_t *data = jvi_take(c, 4);
    if (!data) return false;
    *value = ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) | ((uint32_t)data[2] << 8) | data[3];
    return true;
}
static bool jvi_tag(jvi_program *p, uint16_t index, uint8_t tag)
{
    return index && index < p->pool_count && p->pool[index].tag == tag;
}
static bool jvi_equal(jvi_program *p, uint16_t a, uint16_t b)
{
    jvi_cp *left, *right;
    if (a == b) return true;
    left = &p->pool[a];
    right = &p->pool[b];
    if (left->hash != right->hash || left->text_size != right->text_size) return false;
    if (left->text_size > 128u * 1024u * 1024u - p->comparison_bytes) {
        jvi_fail(p, XXDECOMPILER_LIMIT_REACHED);
        return false;
    }
    p->comparison_bytes += left->text_size;
    return !memcmp(left->text, right->text, left->text_size);
}
static size_t jvi_key(jvi_program *p, uint16_t name, uint16_t descriptor, bool method)
{
    return (size_t)(p->pool[name].hash ^ (p->pool[descriptor].hash * UINT64_C(0x9e3779b185ebca87)) ^ (method ? UINT64_C(0x517cc1b727220a95) : 0));
}
static jvi_definition *jvi_definition_at(jvi_program *p, uint16_t name, uint16_t descriptor, bool method)
{
    size_t index = jvi_key(p, name, descriptor, method) & (p->definition_capacity - 1), steps = 0;
    while (p->definitions[index].name) {
        jvi_definition *entry = &p->definitions[index];
        if (entry->method == method && jvi_equal(p, entry->name, name) && jvi_equal(p, entry->descriptor, descriptor)) return entry;
        if (p->status || ++steps > 65536) {
            jvi_fail(p, XXDECOMPILER_LIMIT_REACHED);
            return NULL;
        }
        index = (index + 1) & (p->definition_capacity - 1);
    }
    return &p->definitions[index];
}
static const char *jvi_text(jvi_program *p, uint16_t index)
{
    if (!jvi_tag(p, index, 1)) {
        jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    return p->pool[index].text;
}
/* Keep modified UTF-8 encoded NUL and UTF-16 surrogate code units: the shared
 * Java string emitter preserves both without interpreting class-file bytes
 * as ordinary UTF-8. Literal zero and overlong nonzero encodings are invalid. */
static bool jvi_mutf8(const uint8_t *data, size_t size)
{
    size_t i = 0;
    while (i < size) {
        unsigned a = data[i++], b, d;
        if (!a) return false;
        if (a < 0x80) continue;
        if ((a & 0xe0) == 0xc0) {
            if (i >= size || ((b = data[i++]) & 0xc0) != 0x80) return false;
            d = ((a & 31) << 6) | (b & 63);
            if (d < 0x80 && d != 0) return false;
        } else if ((a & 0xf0) == 0xe0) {
            if (size - i < 2 || ((b = data[i++]) & 0xc0) != 0x80 || (data[i] & 0xc0) != 0x80) return false;
            d = ((a & 15) << 12) | ((b & 63) << 6) | (data[i++] & 63);
            if (d < 0x800) return false;
        } else return false;
    }
    return true;
}
static bool jvi_name(const char *text, bool allow_special)
{
    size_t i;
    if (!text || !*text) return false;
    if (allow_special && (!strcmp(text, "<init>") || !strcmp(text, "<clinit>"))) return true;
    for (i = 0; text[i]; ++i)
        if (text[i] == '.' || text[i] == ';' || text[i] == '[' || text[i] == '/' || text[i] == '<' || text[i] == '>' || (unsigned char)text[i] < 0x20 ||
            ((unsigned char)text[i] == 0xc0 && (unsigned char)text[i + 1] == 0x80))
            return false;
    return true;
}
static char *jvi_class_name(jvi_program *p, const char *name, size_t size)
{
    size_t i;
    char *value;
    if (!size || size > 65535 || name[0] == '/' || name[size - 1] == '/') {
        jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    value = (char *)jvi_alloc(p, size + 1);
    if (!value) return NULL;
    for (i = 0; i < size; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (ch == '.' || ch == ';' || ch == '[' || ch < 0x20 || (ch == '/' && i && name[i - 1] == '/') ||
            (ch == 0xc0 && i + 1 < size && (unsigned char)name[i + 1] == 0x80)) {
            free(value);
            jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            return NULL;
        }
        value[i] = ch == '/' ? '.' : (char)ch;
    }
    return value;
}
static bool jvi_type(jvi_program *p, const char **cursor, bool allow_void, xxdecompiler_type *type)
{
    const char *start = *cursor, *at = start;
    size_t dimensions = 0;
    xxdecompiler_type element;
    const char *primitive = NULL;
    memset(type, 0, sizeof(*type));
    while (*at == '[') {
        if (++dimensions > 255) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        ++at;
    }
    memset(&element, 0, sizeof(element));
    switch (*at++) {
        case 'V':
            if (!allow_void || dimensions) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            element.kind = XXDECOMPILER_TYPE_VOID;
            primitive = "void";
            break;
        case 'Z':
            element.kind = XXDECOMPILER_TYPE_BOOL;
            primitive = "boolean";
            break;
        case 'B':
            element.kind = XXDECOMPILER_TYPE_I1;
            primitive = "byte";
            break;
        case 'C':
            element.kind = XXDECOMPILER_TYPE_U2;
            primitive = "char";
            break;
        case 'S':
            element.kind = XXDECOMPILER_TYPE_I2;
            primitive = "short";
            break;
        case 'I':
            element.kind = XXDECOMPILER_TYPE_I4;
            primitive = "int";
            break;
        case 'J':
            element.kind = XXDECOMPILER_TYPE_I8;
            primitive = "long";
            break;
        case 'F':
            element.kind = XXDECOMPILER_TYPE_F4;
            primitive = "float";
            break;
        case 'D':
            element.kind = XXDECOMPILER_TYPE_F8;
            primitive = "double";
            break;
        case 'L': {
            const char *end = strchr(at, ';');
            if (!end) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            element.kind = XXDECOMPILER_TYPE_OBJECT;
            element.name = jvi_class_name(p, at, (size_t)(end - at));
            if (!element.name) return false;
            if (!strcmp(element.name, "java.lang.String")) element.kind = XXDECOMPILER_TYPE_STRING;
            at = end + 1;
            break;
        }
        default: return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
    }
    if (!dimensions) *type = element;
    else {
        const char *name = element.name ? element.name : primitive;
        size_t length = strlen(name);
        char *array;
        array = (char *)jvi_alloc(p, length + dimensions * 2 + 1);
        if (!array) {
            free((void *)element.name);
            return false;
        }
        memcpy(array, name, length);
        while (dimensions--) {
            array[length++] = '[';
            array[length++] = ']';
        }
        free((void *)element.name);
        type->kind = XXDECOMPILER_TYPE_ARRAY;
        type->name = array;
    }
    *cursor = at;
    return true;
}
static void jvi_type_free(xxdecompiler_type *type)
{
    free((void *)type->name);
    type->name = NULL;
}
static void jvi_symbol_free(xxdecompiler_symbol *symbol)
{
    size_t i;
    jvi_type_free(&symbol->type);
    for (i = 0; i < symbol->parameter_count; ++i) free((void *)symbol->parameters[i].name);
    free((void *)symbol->parameters);
    symbol->parameters = NULL;
    symbol->parameter_count = 0;
}
static bool jvi_signature(jvi_program *p, const char *descriptor, bool method, xxdecompiler_symbol *symbol)
{
    const char *at = descriptor;
    size_t count = 0, words = 0, i;
    xxdecompiler_type values[255];
    memset(values, 0, sizeof(values));
    if (method) {
        if (*at++ != '(') return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        while (*at && *at != ')') {
            if (count == 255 || !jvi_type(p, &at, false, &values[count])) goto fail;
            words += values[count].kind == XXDECOMPILER_TYPE_I8 || values[count].kind == XXDECOMPILER_TYPE_F8 ? 2u : 1u;
            ++count;
            if (words > 255) {
                jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                goto fail;
            }
        }
        if (*at++ != ')' || !jvi_type(p, &at, true, &symbol->type) || *at) {
            jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            goto fail;
        }
        if (count) {
            xxdecompiler_type *parameters = (xxdecompiler_type *)jvi_alloc(p, count * sizeof(*parameters));
            if (!parameters) goto fail;
            memcpy(parameters, values, count * sizeof(*parameters));
            symbol->parameters = parameters;
            symbol->parameter_count = count;
        }
        return true;
    }
    if (!jvi_type(p, &at, false, &symbol->type) || *at) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
    return true;
fail:
    for (i = 0; i < count; ++i) jvi_type_free(&values[i]);
    jvi_type_free(&symbol->type);
    return false;
}
static bool jvi_pool(jvi_cursor *c)
{
    jvi_program *p = c->program;
    uint16_t i;
    if (!jvi_u2(c, &p->pool_count) || p->pool_count < 2) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
    p->pool = (jvi_cp *)jvi_alloc(p, (size_t)p->pool_count * sizeof(*p->pool));
    if (!p->pool) return false;
    for (i = 1; i < p->pool_count; ++i) {
        const uint8_t *data = jvi_take(c, 1);
        jvi_cp *entry = &p->pool[i];
        size_t width = 0, j;
        if (!data) return false;
        entry->tag = data[0];
        switch (entry->tag) {
            case 1: {
                uint16_t size;
                if (!jvi_u2(c, &size) || !(data = jvi_take(c, size)) || !jvi_mutf8(data, size)) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                entry->text = (char *)jvi_alloc(p, (size_t)size + 1);
                if (!entry->text) return false;
                memcpy(entry->text, data, size);
                entry->text_size = size;
                entry->hash = UINT64_C(14695981039346656037);
                for (j = 0; j < size; ++j) entry->hash = (entry->hash ^ data[j]) * UINT64_C(1099511628211);
                continue;
            }
            case 3:
            case 4: width = 4; break;
            case 5:
            case 6: width = 8; break;
            case 7:
            case 8: width = 2; break;
            case 9:
            case 10:
            case 11:
            case 12: width = 4; break;
            case 15:
                if (p->major < 51) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                width = 3;
                break;
            case 16:
                if (p->major < 51) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                width = 2;
                break;
            case 17:
                if (p->major < 55) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                width = 4;
                break;
            case 18:
                if (p->major < 51) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                width = 4;
                break;
            case 19:
            case 20:
                if (p->major < 53) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                width = 2;
                break;
            default: return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        }
        data = jvi_take(c, width);
        if (!data) return false;
        if (entry->tag >= 3 && entry->tag <= 6) {
            for (j = 0; j < width; ++j) entry->bits = (entry->bits << 8) | data[j];
            if (width == 8) {
                if (i + 1 >= p->pool_count) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                ++i;
            }
        } else if (entry->tag == 15) {
            entry->kind = data[0];
            entry->a = (uint16_t)(((uint16_t)data[1] << 8) | data[2]);
        } else {
            entry->a = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
            if (width == 4) entry->b = (uint16_t)(((uint16_t)data[2] << 8) | data[3]);
        }
    }
    for (i = 1; i < p->pool_count; ++i) {
        jvi_cp *entry = &p->pool[i];
        bool valid = true;
        switch (entry->tag) {
            case 7:
            case 8:
            case 16:
            case 19:
            case 20: valid = jvi_tag(p, entry->a, 1); break;
            case 9:
            case 10:
            case 11: valid = jvi_tag(p, entry->a, 7) && jvi_tag(p, entry->b, 12); break;
            case 12: valid = jvi_tag(p, entry->a, 1) && jvi_tag(p, entry->b, 1); break;
            case 17:
            case 18: valid = jvi_tag(p, entry->b, 12); break;
            case 15:
                valid = entry->kind >= 1 && entry->kind <= 9 && entry->a && entry->a < p->pool_count;
                if (valid) {
                    uint8_t tag = p->pool[entry->a].tag;
                    valid = entry->kind <= 4                         ? tag == 9
                            : entry->kind == 9                       ? tag == 11
                            : (entry->kind == 5 || entry->kind == 8) ? tag == 10
                                                                     : (tag == 10 || (p->major >= 52 && tag == 11));
                }
                break;
            default: break;
        }
        if (!valid) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        if (entry->tag == 7) {
            const char *name = jvi_text(p, entry->a);
            if (*name == '[') {
                const char *at = name;
                xxdecompiler_type type;
                if (!jvi_type(p, &at, false, &type) || *at || type.kind != XXDECOMPILER_TYPE_ARRAY) {
                    jvi_type_free(&type);
                    return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                }
                entry->class_name = (char *)type.name;
            } else if (!(entry->class_name = jvi_class_name(p, name, strlen(name)))) return false;
        }
    }
    return true;
}
static bool jvi_inner_classes(jvi_cursor *c)
{
    jvi_program *p = c->program;
    uint16_t count, i;
    if (!jvi_u2(c, &count) || c->end - c->offset != (size_t)count * 8) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
    for (i = 0; i < count; ++i) {
        uint16_t inner, outer, simple, flags;
        const char *binary, *parent, *suffix;
        size_t length;
        if (!jvi_u2(c, &inner) || !jvi_u2(c, &outer) || !jvi_u2(c, &simple) || !jvi_u2(c, &flags) ||
            !jvi_tag(p, inner, 7) || (outer && !jvi_tag(p, outer, 7)) || (simple && !jvi_tag(p, simple, 1)))
            return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        if (!outer || !simple) continue; /* local or anonymous */
        binary = p->pool[inner].class_name;
        parent = p->pool[outer].class_name;
        suffix = jvi_text(p, simple);
        if (strchr(binary, '[') || strchr(parent, '[')) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        length = strlen(parent);
        /* Only the separator of the recorded member is structural. Both
           enclosing and simple names may themselves contain dollar signs. */
        if (length <= UINT16_MAX && jvi_name(suffix, false) && !strncmp(binary, parent, length) &&
            binary[length] == '$' && !strcmp(binary + length + 1, suffix)) {
            p->pool[inner].enclosing = outer;
            p->pool[inner].boundary = (uint16_t)length;
        }
    }
    return true;
}
static bool jvi_bootstraps(jvi_cursor *c)
{
    jvi_program *p = c->program;
    if (p->bootstraps || !jvi_u2(c, &p->bootstrap_count)) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
    p->bootstraps = jvi_alloc(p, p->bootstrap_count * sizeof(*p->bootstraps));
    if (!p->bootstraps) return false;
    for (size_t i = 0; i < p->bootstrap_count; ++i) {
        jvi_bootstrap *b = p->bootstraps + i;
        if (!jvi_u2(c, &b->handle) || !jvi_tag(p, b->handle, 15) || !jvi_u2(c, &b->count)) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        if (!b->count) continue;
        b->arguments = jvi_alloc(p, b->count * sizeof(*b->arguments));
        if (!b->arguments) return false;
        for (size_t j = 0; j < b->count; ++j) {
            uint16_t id;
            if (!jvi_u2(c, &id) || !id || id >= p->pool_count) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            unsigned tag = p->pool[id].tag;
            if (!((tag >= 3 && tag <= 8) || (tag >= 15 && tag <= 17))) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            b->arguments[j] = id;
        }
    }
    return c->offset == c->end || jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
}
static bool jvi_attributes(jvi_cursor *c, jvi_method *method, bool class_scope)
{
    jvi_program *p = c->program;
    uint16_t count, i;
    bool has_code = false, has_exceptions = false;
    if (!jvi_u2(c, &count)) return false;
    for (i = 0; i < count; ++i) {
        uint16_t index;
        uint32_t size;
        const char *name;
        const uint8_t *data;
        if (!jvi_u2(c, &index) || !jvi_u4(c, &size) || !(name = jvi_text(p, index)) || !(data = jvi_take(c, size))) return false;
        if (class_scope && !strcmp(name, "BootstrapMethods")) {
            jvi_cursor list = {p, c->offset - size, c->offset};
            if (!jvi_bootstraps(&list)) return false;
        }
        if (class_scope && !strcmp(name, "InnerClasses")) {
            jvi_cursor classes = {p, c->offset - size, c->offset};
            if (!jvi_inner_classes(&classes)) return false;
        }
        if (method && !strcmp(name, "Code")) {
            xxbyte_java_code_attribute code;
            jvi_cursor nested;
            uint16_t j;
            if (has_code || (method->flags & (0x0100u | 0x0400u)) || xxbyte_java_parse_code_attribute(data, size, &code) != XXBYTE_STATUS_OK)
                return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            has_code = true;
            method->view.code = data + code.code_offset;
            method->view.address = (uint64_t)(method->view.code - p->bytes);
            method->view.code_size = code.code_length;
            method->view.max_stack = code.max_stack;
            method->view.local_count = code.max_locals;
            xxdecompiler_exception_handler *handlers = NULL;
            if (code.exception_table_length) {
                handlers = jvi_alloc(p, (size_t)code.exception_table_length * sizeof(*handlers));
                if (!handlers) return false;
                method->view.flags |= XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
                method->view.exception_handlers = handlers;
                method->view.exception_handler_count = code.exception_table_length;
            }
            for (j = 0; j < code.exception_table_length; ++j) {
                const uint8_t *handler = data + code.exception_table_offset + (size_t)j * 8;
                unsigned start = ((unsigned)handler[0] << 8) | handler[1], end = ((unsigned)handler[2] << 8) | handler[3];
                unsigned target = ((unsigned)handler[4] << 8) | handler[5];
                uint16_t type = (uint16_t)(((unsigned)handler[6] << 8) | handler[7]);
                if (start >= end || end > code.code_length || target >= code.code_length || (type && !jvi_tag(p, type, 7)))
                    return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                handlers[j] = (xxdecompiler_exception_handler){0, start, end - start, target, 0, type ? type : UINT32_MAX};
            }
            nested.program = p;
            nested.offset = (size_t)(data - p->bytes) + code.attributes_offset - 2;
            nested.end = (size_t)(data - p->bytes) + size;
            if (!jvi_attributes(&nested, NULL, false) || nested.offset != nested.end) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        } else if (method && !strcmp(name, "Exceptions")) {
            jvi_cursor list = {p, c->offset - size, c->offset};
            uint16_t n, j;
            const char **names;
            if (has_exceptions || !jvi_u2(&list, &n) || size != 2u + 2u * n) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            has_exceptions = true;
            if (!n) continue;
            names = (const char **)jvi_alloc(p, n * sizeof(*names));
            if (!names) return false;
            method->view.declared_exceptions = names;
            method->view.declared_exception_count = n;
            for (j = 0; j < n; ++j) {
                uint16_t klass;
                if (!jvi_u2(&list, &klass) || !jvi_tag(p, klass, 7) || strchr(p->pool[klass].class_name, '['))
                    return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
                names[j] = p->pool[klass].class_name;
            }
        }
    }
    if (method && !has_code && !(method->flags & (0x0100u | 0x0400u))) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
    return true;
}
static bool jvi_resolve(void *context, xxdecompiler_symbol_kind kind, uint32_t index, xxdecompiler_symbol *symbol)
{
    jvi_program *p = (jvi_program *)context;
    jvi_cp *entry;
    memset(symbol, 0, sizeof(*symbol));
    if (!index || index >= p->pool_count) return false;
    entry = &p->pool[index];
    if (kind == XXDECOMPILER_SYMBOL_CONSTANT && entry->tag != 7) {
        if (entry->tag == 3) symbol->type.kind = XXDECOMPILER_TYPE_I4;
        else if (entry->tag == 4) symbol->type.kind = XXDECOMPILER_TYPE_F4;
        else if (entry->tag == 5) symbol->type.kind = XXDECOMPILER_TYPE_I8;
        else if (entry->tag == 6) symbol->type.kind = XXDECOMPILER_TYPE_F8;
        else if (entry->tag == 8) {
            symbol->type.kind = XXDECOMPILER_TYPE_STRING;
            symbol->text = p->pool[entry->a].text;
            symbol->text_size = p->pool[entry->a].text_size;
            return true;
        } else return false;
        symbol->value_bits = entry->bits;
        return true;
    }
    if (kind == XXDECOMPILER_SYMBOL_STRING && entry->tag == 8) {
        symbol->type.kind = XXDECOMPILER_TYPE_STRING;
        symbol->text = p->pool[entry->a].text;
        symbol->text_size = p->pool[entry->a].text_size;
        return true;
    }
    if ((kind == XXDECOMPILER_SYMBOL_TYPE || kind == XXDECOMPILER_SYMBOL_CONSTANT) && entry->tag == 7) {
        symbol->type.kind = p->pool[entry->a].text[0] == '[' ? XXDECOMPILER_TYPE_ARRAY : XXDECOMPILER_TYPE_OBJECT;
        symbol->type.name = entry->class_name;
        return true;
    }
    if (((kind == XXDECOMPILER_SYMBOL_METHOD && (entry->tag == 10 || entry->tag == 11)) || (kind == XXDECOMPILER_SYMBOL_FIELD && entry->tag == 9)) &&
        entry->symbol_ready) {
        *symbol = entry->symbol;
        return true;
    }
    return false;
}
static bool jvi_members(jvi_cursor *c, bool methods)
{
    jvi_program *p = c->program;
    uint16_t count, i;
    if (!jvi_u2(c, &count)) return false;
    if (methods) {
        p->method_count = count;
        p->methods = (jvi_method *)jvi_alloc(p, (size_t)count * sizeof(*p->methods));
        if (!p->methods) return false;
    } else {
        p->field_count = count;
        p->fields = (jvi_member *)jvi_alloc(p, (size_t)count * sizeof(*p->fields));
        if (!p->fields) return false;
    }
    for (i = 0; i < count; ++i) {
        uint16_t flags, name_index, descriptor_index;
        const char *name, *descriptor;
        xxdecompiler_symbol signature = {0};
        size_t j;
        if (!jvi_u2(c, &flags) || !jvi_u2(c, &name_index) || !jvi_u2(c, &descriptor_index) || !(name = jvi_text(p, name_index)) ||
            !(descriptor = jvi_text(p, descriptor_index)) || !jvi_name(name, methods) || !jvi_signature(p, descriptor, methods, &signature)) {
            jvi_symbol_free(&signature);
            return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        }
        if (!methods) {
            p->fields[i].flags = flags;
            p->fields[i].name = name_index;
            p->fields[i].descriptor = descriptor_index;
            jvi_symbol_free(&signature);
            if (!jvi_attributes(c, NULL, false)) return false;
        } else {
            jvi_method *method = &p->methods[i];
            xxdecompiler_parameter *parameters = NULL;
            char *selector;
            size_t length;
            method->flags = flags;
            method->descriptor = descriptor;
            method->name_index = name_index;
            method->descriptor_index = descriptor_index;
            method->view.language = XXDECOMPILER_JAVA;
            method->view.family = XXDECOMPILER_FAMILY_JAVA;
            method->view.owner = p->owner;
            method->view.name = name;
            method->view.return_type = signature.type;
            signature.type.name = NULL;
            if (flags & 8) method->view.flags |= XXDECOMPILER_METHOD_STATIC;
            if (flags & 0x20u) method->view.flags |= XXDECOMPILER_METHOD_SYNCHRONIZED;
            if (flags & (0x100u | 0x400u)) method->view.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
            if (name[0] == '<') {
                unsigned access = flags & 1 ? 6 : flags & 2 ? 1 : flags & 4 ? 4 : 3;
                method->view.flags |= XXDECOMPILER_METHOD_CONSTRUCTOR | (access << XXDECOMPILER_METHOD_ACCESS_SHIFT);
                method->view.java_superclass = p->superclass;
            }
            if (signature.parameter_count) {
                parameters = (xxdecompiler_parameter *)jvi_alloc(p, signature.parameter_count * sizeof(*parameters));
                if (!parameters) {
                    jvi_symbol_free(&signature);
                    return false;
                }
                for (j = 0; j < signature.parameter_count; ++j) {
                    parameters[j].type = signature.parameters[j];
                }
            }
            method->view.parameters = parameters;
            method->view.parameter_count = signature.parameter_count;
            free((void *)signature.parameters);
            signature.parameters = NULL;
            signature.parameter_count = 0;
            length = strlen(p->owner) + strlen(name) + strlen(descriptor) + 3;
            selector = (char *)jvi_alloc(p, length);
            if (!selector) return false;
            (void)snprintf(selector, length, "%s::%s%s", p->owner, name, descriptor);
            method->view.selector = selector;
            method->view.resolve = jvi_resolve;
            method->view.resolve_context = p;
            if (!jvi_attributes(c, method, false)) return false;
            if (method->view.code) {
                size_t slots = (flags & 8) ? 0u : 1u;
                for (j = 0; j < method->view.parameter_count; ++j)
                    slots += method->view.parameters[j].type.kind == XXDECOMPILER_TYPE_I8 || method->view.parameters[j].type.kind == XXDECOMPILER_TYPE_F8 ? 2u : 1u;
                if (slots > 255 || slots > method->view.local_count) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            }
        }
    }
    return true;
}
static bool jvi_symbols(jvi_program *p)
{
    uint16_t i;
    size_t capacity = 1, j;
    while (capacity < 2 * (p->field_count + p->method_count + 1)) capacity *= 2;
    p->definitions = (jvi_definition *)jvi_alloc(p, capacity * sizeof(*p->definitions));
    if (!p->definitions) return false;
    p->definition_capacity = capacity;
    for (j = 0; j < p->field_count; ++j) {
        jvi_member *member = &p->fields[j];
        jvi_definition *entry = jvi_definition_at(p, member->name, member->descriptor, false);
        if (!entry) return false;
        if (entry->name) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        entry->name = member->name;
        entry->descriptor = member->descriptor;
        entry->flags = member->flags;
    }
    for (j = 0; j < p->method_count; ++j) {
        jvi_method *member = &p->methods[j];
        jvi_definition *entry;
        uint16_t name_index = member->name_index, descriptor_index = member->descriptor_index;
        entry = jvi_definition_at(p, name_index, descriptor_index, true);
        if (!entry) return false;
        if (entry->name) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
        entry->name = name_index;
        entry->descriptor = descriptor_index;
        entry->flags = member->flags;
        entry->method = true;
        entry->method_index = (uint16_t)j;
    }
    for (i = 1; i < p->pool_count; ++i) {
        jvi_cp *entry = &p->pool[i];
        jvi_cp *pair;
        bool method;
        if (entry->tag == 16 || entry->tag == 18) {
            if (entry->tag == 18 && entry->a >= p->bootstrap_count) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            if (entry->tag == 18) {
                entry->symbol.name = jvi_text(p, p->pool[entry->b].a);
                if (!jvi_name(entry->symbol.name, false)) return jvi_fail(p, XXDECOMPILER_INVALID_IMAGE);
            }
            uint16_t descriptor = entry->tag == 16 ? entry->a : p->pool[entry->b].b;
            if (!jvi_signature(p, jvi_text(p, descriptor), true, &entry->symbol)) return false;
            entry->symbol_ready = true;
            continue;
        }
        if (entry->tag != 9 && entry->tag != 10 && entry->tag != 11) continue;
        pair = &p->pool[entry->b];
        method = entry->tag != 9;
        entry->symbol.owner = p->pool[entry->a].class_name;
        entry->symbol.name = jvi_text(p, pair->a);
        if (!jvi_name(entry->symbol.name, method) || !jvi_signature(p, jvi_text(p, pair->b), method, &entry->symbol)) return false;
        entry->symbol_ready = true;
        if (method && entry->symbol.name[0] == '<') entry->symbol.flags |= XXDECOMPILER_METHOD_CONSTRUCTOR;
        if (jvi_equal(p, p->pool[entry->a].a, p->pool[p->self_class].a)) {
            jvi_definition *definition = jvi_definition_at(p, pair->a, pair->b, method);
            if (!definition) return false;
            if (definition->name) {
                entry->symbol.flags |= XXDECOMPILER_SYMBOL_DISPATCH_KNOWN;
                if (definition->flags & 8) entry->symbol.flags |= XXDECOMPILER_METHOD_STATIC;
                if (method && !(definition->flags & (8u | 2u))) entry->symbol.flags |= XXDECOMPILER_SYMBOL_VIRTUAL;
                if (method && (definition->flags & 0x10)) entry->symbol.flags |= XXDECOMPILER_SYMBOL_FINAL;
                if (method && (definition->flags & 0x1000)) entry->synthetic = &p->methods[definition->method_index].view;
            }
        }
        if (p->status) return false;
    }
    return true;
}
bool xdc_jvm_dynamic_site(const xxdecompiler_method *m, uint32_t index, xdc_jvm_site *site)
{
    memset(site, 0, sizeof(*site));
    if (m->resolve != jvi_resolve || !m->resolve_context) return false;
    const jvi_program *p = m->resolve_context;
    if (!index || index >= p->pool_count) return false;
    const jvi_cp *entry = p->pool + index;
    if (entry->tag != 18 || !entry->symbol_ready || entry->a >= p->bootstrap_count) return false;
    const jvi_bootstrap *b = p->bootstraps + entry->a;
    const jvi_cp *handle = p->pool + b->handle;
    site->bootstrap_kind = handle->kind;
    site->bootstrap = &p->pool[handle->a].symbol;
    site->call = &entry->symbol;
    site->arguments = b->arguments;
    site->count = b->count;
    if (b->count == 3 && p->pool[b->arguments[0]].tag == 16 && p->pool[b->arguments[1]].tag == 15 && p->pool[b->arguments[2]].tag == 16) {
        const jvi_cp *target = p->pool + b->arguments[1];
        site->sam = &p->pool[b->arguments[0]].symbol;
        site->implementation = &p->pool[target->a].symbol;
        site->implementation_kind = target->kind;
        site->instantiated = &p->pool[b->arguments[2]].symbol;
        site->synthetic = p->pool[target->a].synthetic;
    }
    return site->bootstrap->name && site->bootstrap->owner;
}
static int jvi_compare_class(const void *a, const void *b)
{
    return strcmp((*(jvi_cp *const *)a)->class_name, (*(jvi_cp *const *)b)->class_name);
}
static void jvi_qualify(jvi_program *p, char *name, const jvi_cp *entry)
{
    /* Every step strictly shortens the validated binary name. */
    while (entry->enclosing) {
        name[entry->boundary] = '.';
        entry = &p->pool[entry->enclosing];
    }
}
static void jvi_qualify_type(jvi_program *p, jvi_cp **classes, size_t count, const char *name)
{
    jvi_cp key = {0}, *ptr = &key, **match;
    char *bracket;
    if (!name || !strchr(name, '$')) return;
    key.class_name = (char *)name;
    bracket = strchr(key.class_name, '[');
    if (bracket) *bracket = 0;
    match = (jvi_cp **)bsearch(&ptr, classes, count, sizeof(*classes), jvi_compare_class);
    if (bracket) *bracket = '[';
    if (match) jvi_qualify(p, key.class_name, *match);
}
static bool jvi_source_names(jvi_program *p)
{
    jvi_cp **classes;
    size_t i, j, count = 0;
    for (i = 1; i < p->pool_count; ++i) count += p->pool[i].enclosing != 0;
    if (!count) return true;
    classes = (jvi_cp **)jvi_alloc(p, count * sizeof(*classes));
    if (!classes) return false;
    count = 0;
    for (i = 1; i < p->pool_count; ++i)
        if (p->pool[i].enclosing) classes[count++] = &p->pool[i];
    qsort(classes, count, sizeof(*classes), jvi_compare_class);
    /* Signatures own their type names. Keep the lookup keys and binary
       selectors intact until every signature and array type has been mapped. */
    for (i = 0; i < p->method_count; ++i) {
        xxdecompiler_method *m = &p->methods[i].view;
        jvi_qualify_type(p, classes, count, m->return_type.name);
        for (j = 0; j < m->parameter_count; ++j) jvi_qualify_type(p, classes, count, m->parameters[j].type.name);
    }
    for (i = 1; i < p->pool_count; ++i) {
        jvi_cp *entry = &p->pool[i];
        if (entry->class_name && strchr(entry->class_name, '[')) jvi_qualify_type(p, classes, count, entry->class_name);
        jvi_qualify_type(p, classes, count, entry->symbol.type.name);
        for (j = 0; j < entry->symbol.parameter_count; ++j) jvi_qualify_type(p, classes, count, entry->symbol.parameters[j].name);
    }
    for (i = 0; i < count; ++i) jvi_qualify(p, classes[i]->class_name, classes[i]);
    free(classes);
    return true;
}
static void jvi_destroy(void *context)
{
    jvi_program *p = (jvi_program *)context;
    size_t i, j;
    if (!p) return;
    if (p->pool)
        for (i = 1; i < p->pool_count; ++i) {
            free(p->pool[i].text);
            free(p->pool[i].class_name);
            jvi_symbol_free(&p->pool[i].symbol);
        }
    if (p->methods)
        for (i = 0; i < p->method_count; ++i) {
            xxdecompiler_method *m = &p->methods[i].view;
            free((void *)m->return_type.name);
            for (j = 0; j < m->parameter_count; ++j) free((void *)m->parameters[j].type.name);
            free((void *)m->parameters);
            free((void *)m->selector);
            free((void *)m->declared_exceptions);
            free((void *)m->exception_handlers);
        }
    if (p->bootstraps)
        for (i = 0; i < p->bootstrap_count; ++i) free(p->bootstraps[i].arguments);
    free(p->bootstraps);
    free(p->pool);
    free(p->methods);
    free(p->fields);
    free(p->definitions);
    free(p->bytes);
    free(p);
}
static size_t jvi_count(const void *context)
{
    return ((const jvi_program *)context)->method_count;
}
static const xxdecompiler_method *jvi_at(const void *context, size_t index)
{
    const jvi_program *p = (const jvi_program *)context;
    return index < p->method_count ? &p->methods[index].view : NULL;
}
static size_t jvi_find(const void *context, const char *selector)
{
    const jvi_program *p = (const jvi_program *)context;
    size_t i, found = SIZE_MAX;
    if (!selector) return SIZE_MAX;
    if (*selector == '#') {
        char *end;
        unsigned long long index;
        if (selector[1] < '0' || selector[1] > '9') return SIZE_MAX;
        index = strtoull(selector + 1, &end, 10);
        return !*end && index < p->method_count ? (size_t)index : SIZE_MAX;
    }
    for (i = 0; i < p->method_count; ++i) {
        if (!strcmp(p->methods[i].view.selector, selector)) return i;
        if (!strcmp(p->methods[i].view.name, selector)) {
            if (found != SIZE_MAX) return SIZE_MAX;
            found = i;
        }
    }
    return found;
}
xxdecompiler_status xdc_open_jvm(const uint8_t *bytes, size_t size, xdc_input_adapter *out)
{
    jvi_program *p;
    jvi_cursor c;
    uint32_t magic;
    uint16_t minor, self, super, count, i;
    xxdecompiler_status status;
    if (!out) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(out, 0, sizeof(*out));
    if (!bytes || size < 10) return XXDECOMPILER_INVALID_IMAGE;
    if (size > 64u * 1024u * 1024u) return XXDECOMPILER_LIMIT_REACHED;
    p = (jvi_program *)calloc(1, sizeof(*p));
    if (!p) return XXDECOMPILER_OUT_OF_MEMORY;
    p->bytes = (uint8_t *)jvi_alloc(p, size);
    if (!p->bytes) {
        status = p->status;
        jvi_destroy(p);
        return status;
    }
    /* The reusable container adapter uses xxfclib's memory device, including
     * its bounded read contract, without depending on the full format registry. */
    {
        xx_io_device *device = xx_io_mem_open_ro(bytes, size);
        bool copied;
        if (!device) {
            jvi_destroy(p);
            return XXDECOMPILER_OUT_OF_MEMORY;
        }
        copied = xx_io_read(device, p->bytes, size) == (ssize_t)size;
        xx_io_close(device);
        if (!copied) {
            jvi_destroy(p);
            return XXDECOMPILER_IO_ERROR;
        }
    }
    p->size = size;
    c.program = p;
    c.offset = 0;
    c.end = size;
    if (!jvi_u4(&c, &magic) || magic != UINT32_C(0xcafebabe) || !jvi_u2(&c, &minor) || !jvi_u2(&c, &p->major) || p->major < 45 || p->major > 70 ||
        (p->major == 45 ? minor > 3 : (minor && !(p->major >= 56 && minor == 65535))) || !jvi_pool(&c) || !jvi_u2(&c, &p->class_flags) || !jvi_u2(&c, &self) ||
        !jvi_u2(&c, &super) || !jvi_tag(p, self, 7) || (super && !jvi_tag(p, super, 7)) || !jvi_u2(&c, &count))
        goto invalid;
    p->self_class = self;
    p->owner = p->pool[self].class_name;
    if (super) p->superclass = p->pool[super].class_name;
    if (!p->owner || p->pool[p->pool[self].a].text[0] == '[') goto invalid;
    for (i = 0; i < count; ++i) {
        uint16_t index;
        if (!jvi_u2(&c, &index) || !jvi_tag(p, index, 7)) goto invalid;
    }
    if (!jvi_members(&c, false) || !jvi_members(&c, true) || !jvi_attributes(&c, NULL, true) ||
        c.offset != c.end || !jvi_symbols(p) || !jvi_source_names(p)) goto invalid;
    out->context = p;
    out->destroy = jvi_destroy;
    out->method_count = jvi_count;
    out->method_at = jvi_at;
    out->find_method = jvi_find;
    return XXDECOMPILER_OK;
invalid:
    status = p->status ? p->status : XXDECOMPILER_INVALID_IMAGE;
    jvi_destroy(p);
    return status;
}
