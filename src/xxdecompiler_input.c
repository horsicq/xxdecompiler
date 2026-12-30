/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * Structural metadata adapters adapted from the MIT xxemul loaders;
 * this module depends only on the public xxfclib readers. */
#include "xxdecompiler_input_internal.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <math.h>
#include <locale.h>
#if XXDECOMPILER_ENABLE_DEX
#define DEX_MAX_SIZE ((size_t)256 * 1024 * 1024)
#define DEX_METADATA_LIMIT ((size_t)256 * 1024 * 1024)

static int dex_range(const xdi_dex_file *dex, size_t off, size_t size)
{
    return off <= dex->size && size <= dex->size - off;
}

static size_t dex_data_end(const xdi_dex_file *dex)
{
    return (size_t)dex->header.data_off + dex->header.data_size;
}

static int dex_data_range(const xdi_dex_file *dex, size_t off, size_t size)
{
    size_t end = dex_data_end(dex);
    return off >= dex->header.data_off && off <= end && size <= end - off;
}

static int dex_map_valid(const xdi_dex_file *dex)
{
    uint32_t off = dex->header.map_off, count, i, previous = 0;
    unsigned char *seen;
    int valid = 1;
    if (!off) return 1;
    if ((off & 3U) || !dex_data_range(dex, off, 4)) return 0;
    count = xdi_dex_u32(dex->data + off);
    if (!count || count > 65536 || count > (dex_data_end(dex) - off - 4) / 12) return 0;
    seen = (unsigned char *)calloc(8192, 1);
    if (!seen) return 0;
    for (i = 0; i < count; ++i) {
        const uint8_t *item = dex->data + off + 4 + (size_t)i * 12;
        uint16_t type = xdi_dex_u16(item);
        uint32_t n = xdi_dex_u32(item + 4), at = xdi_dex_u32(item + 8);
        size_t width = 1;
        if (!n || (seen[type / 8] & (1U << (type % 8))) || (i && at <= previous) || at >= dex->size) {
            valid = 0;
            break;
        }
        seen[type / 8] |= (unsigned char)(1U << (type % 8));
        previous = at;
        switch (type) {
            case 0:
                width = XX_DEX_HEADER_SIZE;
                if (n != 1 || at != 0) valid = 0;
                break;
            case 1:
            case 2:
            case 7: width = 4; break;
            case 3: width = 12; break;
            case 4:
            case 5:
            case 8: width = 8; break;
            case 6: width = 32; break;
            case 0x1000:
                if (n != 1 || at != off) valid = 0;
                width = 4;
                break;
            default:
                if (at < dex->header.data_off) valid = 0;
                break;
        }
        if (!valid || n > SIZE_MAX / width || !dex_range(dex, at, n * width)) {
            valid = 0;
            break;
        }
    }
    free(seen);
    return valid;
}

static int dex_uleb(const xdi_dex_file *dex, size_t *cursor, uint32_t *out)
{
    uint32_t value = 0;
    unsigned i;
    for (i = 0; i != 5; ++i) {
        uint8_t byte;
        if (!dex_data_range(dex, *cursor, 1)) return 0;
        byte = dex->data[(*cursor)++];
        if (i == 4 && (byte & 0xf0U)) return 0;
        value |= (uint32_t)(byte & 0x7fU) << (i * 7);
        if (!(byte & 0x80U)) {
            *out = value;
            return 1;
        }
    }
    return 0;
}

static int dex_sleb(const xdi_dex_file *dex, size_t *cursor, int32_t *out)
{
    uint32_t value = 0;
    unsigned i;
    for (i = 0; i != 5; ++i) {
        uint8_t byte;
        unsigned bits;
        if (!dex_data_range(dex, *cursor, 1)) return 0;
        byte = dex->data[(*cursor)++];
        if (i == 4 && ((byte & 0xf0U) != 0 && (byte & 0xf0U) != 0x70U)) return 0;
        value |= (uint32_t)(byte & 0x7fU) << (i * 7);
        if (byte & 0x80U) continue;
        bits = (i + 1) * 7;
        if (bits < 32 && (byte & 0x40U)) value |= UINT32_MAX << bits;
        memcpy(out, &value, sizeof(value));
        return 1;
    }
    return 0;
}

static char *dex_copy_string(const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = (char *)malloc(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

static xxdecompiler_status dex_strings(xdi_dex_file *dex, const xx_dex *reader, xdi_dex_program *program)
{
    uint32_t i;
    size_t budget = 0;
    dex->strings = (char **)calloc(dex->header.string_ids_size, sizeof(char *));
    if (dex->header.string_ids_size && !dex->strings) return XXDECOMPILER_OUT_OF_MEMORY;
    for (i = 0; i < dex->header.string_ids_size; ++i) {
        xx_dex_string_info info;
        size_t bytes;
        if (!xx_dex_read_string_info(reader, i, 65536, &info, NULL)) return XXDECOMPILER_INVALID_IMAGE;
        bytes = info.byte_size + 1;
        if (bytes > DEX_METADATA_LIMIT - budget || bytes > (size_t)128 * 1024 * 1024 - program->metadata_bytes) return XXDECOMPILER_LIMIT_REACHED;
        budget += bytes;
        program->metadata_bytes += bytes;
        dex->strings[i] = (char *)malloc(bytes);
        if (!dex->strings[i]) return XXDECOMPILER_OUT_OF_MEMORY;
        memcpy(dex->strings[i], dex->data + info.data_off, bytes);
    }
    return XXDECOMPILER_OK;
}

static int dex_descriptor(const char *text, int allow_void)
{
    const char *p = text;
    size_t arrays = 0;
    while (*p == '[') {
        ++p;
        if (++arrays > 255) return 0;
    }
    if (*p == 'L') {
        const char *start = ++p;
        while (*p && *p != ';') ++p;
        return p != start && *p == ';' && p[1] == 0;
    }
    if (strchr("ZBSCIJFD", *p) && *p && p[1] == 0) return 1;
    return allow_void && !arrays && *p == 'V' && p[1] == 0;
}

static xxdecompiler_status dex_types_and_prototypes(xdi_dex_file *dex, const xx_dex *reader, xdi_dex_program *program)
{
    uint32_t i;
    size_t budget = 0;
    dex->types = (char **)calloc(dex->header.type_ids_size, sizeof(char *));
    dex->prototypes = (char **)calloc(dex->header.proto_ids_size, sizeof(char *));
    if ((dex->header.type_ids_size && !dex->types) || (dex->header.proto_ids_size && !dex->prototypes)) return XXDECOMPILER_OUT_OF_MEMORY;
    for (i = 0; i < dex->header.type_ids_size; ++i) {
        xx_dex_type_id item;
        uint32_t id;
        if (!xx_dex_read_type_id(reader, i, &item)) return XXDECOMPILER_INVALID_IMAGE;
        id = item.descriptor_idx;
        if (!dex_descriptor(dex->strings[id], 1)) return XXDECOMPILER_INVALID_IMAGE;
        dex->types[i] = dex->strings[id];
    }
    for (i = 0; i < dex->header.proto_ids_size; ++i) {
        xx_dex_proto_id item;
        uint32_t ret, off, count, j;
        size_t length, cursor;
        char *prototype;
        if (!xx_dex_read_proto_id(reader, i, &item)) return XXDECOMPILER_INVALID_IMAGE;
        ret = item.return_type_idx;
        off = item.parameters_off;
        if (!xx_dex_read_type_list_count(reader, off, &count) || count > 1024) return XXDECOMPILER_INVALID_IMAGE;
        length = strlen(dex->types[ret]) + 3;
        for (j = 0; j < count; ++j) {
            uint16_t type;
            size_t n;
            if (!xx_dex_read_type_list_item(reader, off, j, &type) || dex->types[type][0] == 'V') return XXDECOMPILER_INVALID_IMAGE;
            n = strlen(dex->types[type]);
            if (n > DEX_METADATA_LIMIT - length) return XXDECOMPILER_INVALID_IMAGE;
            length += n;
        }
        if (length > 65536 || length > DEX_METADATA_LIMIT - budget) return XXDECOMPILER_INVALID_IMAGE;
        if (length > (size_t)128 * 1024 * 1024 - program->metadata_bytes) return XXDECOMPILER_LIMIT_REACHED;
        program->metadata_bytes += length;
        budget += length;
        prototype = (char *)malloc(length);
        if (!prototype) return XXDECOMPILER_OUT_OF_MEMORY;
        dex->prototypes[i] = prototype;
        prototype[0] = '(';
        cursor = 1;
        for (j = 0; j < count; ++j) {
            uint16_t type;
            size_t n;
            if (!xx_dex_read_type_list_item(reader, off, j, &type)) return XXDECOMPILER_INVALID_IMAGE;
            n = strlen(dex->types[type]);
            memcpy(prototype + cursor, dex->types[type], n);
            cursor += n;
        }
        prototype[cursor++] = ')';
        memcpy(prototype + cursor, dex->types[ret], strlen(dex->types[ret]) + 1);
    }
    return XXDECOMPILER_OK;
}

static xxdecompiler_status dex_methods(xdi_dex_program *program, size_t dex_index, const xx_dex *reader)
{
    xdi_dex_file *dex = &program->dex_files[dex_index];
    xdi_dex_method *methods;
    size_t first = program->method_count, total, budget = 0;
    uint32_t i;
    if (dex->header.method_ids_size > SIZE_MAX - first) return XXDECOMPILER_OUT_OF_MEMORY;
    total = first + dex->header.method_ids_size;
    if (total > 200000) return XXDECOMPILER_LIMIT_REACHED;
    if (total > SIZE_MAX / sizeof(*methods)) return XXDECOMPILER_OUT_OF_MEMORY;
    methods = (xdi_dex_method *)realloc(program->methods, total * sizeof(*methods));
    if (total && !methods) return XXDECOMPILER_OUT_OF_MEMORY;
    program->methods = methods;
    if (total > first) memset(methods + first, 0, (total - first) * sizeof(*methods));
    program->method_count = total;
    dex->method_map = (size_t *)calloc(dex->header.method_ids_size, sizeof(size_t));
    if (dex->header.method_ids_size && !dex->method_map) return XXDECOMPILER_OUT_OF_MEMORY;
    for (i = 0; i < dex->header.method_ids_size; ++i) {
        xx_dex_method_id item;
        uint16_t klass, proto;
        uint32_t name;
        xdi_dex_method_info *info = &methods[first + i].info;
        size_t length;
        char *selector;
        if (!xx_dex_read_method_id(reader, i, &item)) return XXDECOMPILER_INVALID_IMAGE;
        klass = item.class_idx;
        proto = item.proto_idx;
        name = item.name_idx;
        /* Array classes can own method references such as int[].clone().
         * Class definitions themselves remain restricted to L descriptors. */
        if ((dex->types[klass][0] != 'L' && dex->types[klass][0] != '[') || !dex->strings[name][0]) return XXDECOMPILER_INVALID_IMAGE;
        info->dex_index = dex_index;
        info->method_id = i;
        info->class_descriptor = dex->types[klass];
        info->name = dex->strings[name];
        info->prototype = dex->prototypes[proto];
        length = strlen(info->class_descriptor) + strlen(info->name) + strlen(info->prototype) + 3;
        if (length > DEX_METADATA_LIMIT - budget) return XXDECOMPILER_INVALID_IMAGE;
        if (length > 65536 || length > (size_t)128 * 1024 * 1024 - program->metadata_bytes) return XXDECOMPILER_LIMIT_REACHED;
        program->metadata_bytes += length;
        budget += length;
        selector = (char *)malloc(length);
        if (!selector) return XXDECOMPILER_OUT_OF_MEMORY;
        (void)snprintf(selector, length, "%s->%s%s", info->class_descriptor, info->name, info->prototype);
        info->selector = selector;
        dex->method_map[i] = first + i;
    }
    return XXDECOMPILER_OK;
}

static xxdecompiler_status dex_code(xdi_dex_file *dex, xdi_dex_method *method, uint32_t off, const xx_dex *reader)
{
    xx_dex_code_item code;
    uint32_t units;
    uint16_t tries;
    size_t cursor, tries_off;
    if (!off) {
        return (method->info.access_flags & (0x100U | 0x400U)) ? XXDECOMPILER_OK : XXDECOMPILER_INVALID_IMAGE;
    }
    if (!xx_dex_read_code_item(reader, off, &code) || (method->info.access_flags & (0x100U | 0x400U))) return XXDECOMPILER_INVALID_IMAGE;
    method->info.registers_size = code.registers_size;
    method->info.ins_size = code.ins_size;
    method->info.outs_size = code.outs_size;
    tries = code.tries_size;
    units = code.insns_size;
    method->info.has_exception_handlers = tries != 0;
    if (!units) return XXDECOMPILER_INVALID_IMAGE;
    method->info.code_units = units;
    method->code_offset = off;
    method->code = dex->data + code.insns_off;
    cursor = (size_t)code.insns_off + (size_t)units * 2;
    if (tries) {
        uint32_t handlers, h;
        size_t handler_base;
        uint32_t *starts;
        uint16_t t;
        if (units & 1U) cursor += 2;
        tries_off = cursor;
        if (!dex_data_range(dex, cursor, (size_t)tries * 8)) return XXDECOMPILER_INVALID_IMAGE;
        cursor += (size_t)tries * 8;
        handler_base = cursor;
        if (!dex_uleb(dex, &cursor, &handlers) || !handlers || handlers > dex->size - cursor) return XXDECOMPILER_INVALID_IMAGE;
        starts = (uint32_t *)calloc(handlers, sizeof(uint32_t));
        if (!starts) return XXDECOMPILER_OUT_OF_MEMORY;
        for (h = 0; h < handlers; ++h) {
            int32_t count;
            uint32_t n, j, value, address;
            starts[h] = (uint32_t)(cursor - handler_base);
            if (!dex_sleb(dex, &cursor, &count) || count == INT32_MIN) {
                free(starts);
                return XXDECOMPILER_INVALID_IMAGE;
            }
            n = count < 0 ? (uint32_t)-count : (uint32_t)count;
            if (n > (dex->size - cursor) / 2) {
                free(starts);
                return XXDECOMPILER_INVALID_IMAGE;
            }
            for (j = 0; j < n; ++j) {
                if (!dex_uleb(dex, &cursor, &value) || value >= dex->header.type_ids_size || !dex_uleb(dex, &cursor, &address) || address >= units) {
                    free(starts);
                    return XXDECOMPILER_INVALID_IMAGE;
                }
            }
            if (count <= 0 && (!dex_uleb(dex, &cursor, &address) || address >= units)) {
                free(starts);
                return XXDECOMPILER_INVALID_IMAGE;
            }
        }
        for (t = 0; t < tries; ++t) {
            const uint8_t *item = dex->data + tries_off + (size_t)t * 8;
            uint32_t start = xdi_dex_u32(item);
            uint16_t count = xdi_dex_u16(item + 4), handler = xdi_dex_u16(item + 6);
            size_t lo = 0, hi = handlers;
            while (lo < hi) {
                size_t mid = lo + (hi - lo) / 2;
                if (starts[mid] < handler) lo = mid + 1;
                else hi = mid;
            }
            if (!count || start >= units || count > units - start || lo == handlers || starts[lo] != handler) {
                free(starts);
                return XXDECOMPILER_INVALID_IMAGE;
            }
        }
        free(starts);
    }
    return XXDECOMPILER_OK;
}

static xxdecompiler_status dex_classes(xdi_dex_program *program, size_t dex_index, const xx_dex *reader)
{
    xdi_dex_file *dex = &program->dex_files[dex_index];
    uint32_t c;
    uint8_t *seen = (uint8_t *)calloc(dex->header.type_ids_size, 1);
    if (dex->header.type_ids_size && !seen) return XXDECOMPILER_OUT_OF_MEMORY;
    for (c = 0; c < dex->header.class_defs_size; ++c) {
        xx_dex_class_def def;
        uint32_t klass, super, interfaces, source, data_off;
        uint32_t counts[4], group;
        size_t cursor;
        if (!xx_dex_read_class_def(reader, c, &def)) goto invalid;
        klass = def.class_idx;
        super = def.superclass_idx;
        interfaces = def.interfaces_off;
        source = def.source_file_idx;
        data_off = def.class_data_off;
        cursor = data_off;
        if (klass >= dex->header.type_ids_size || seen[klass] || dex->types[klass][0] != 'L' ||
            (super != UINT32_MAX && (super >= dex->header.type_ids_size || dex->types[super][0] != 'L')) ||
            (source != UINT32_MAX && source >= dex->header.string_ids_size))
            goto invalid;
        seen[klass] = 1;
        if (interfaces) {
            uint32_t n, j;
            if (!xx_dex_read_type_list_count(reader, interfaces, &n)) goto invalid;
            for (j = 0; j < n; ++j) {
                uint16_t type;
                if (!xx_dex_read_type_list_item(reader, interfaces, j, &type) || dex->types[type][0] != 'L') goto invalid;
            }
        }
        if (!data_off) continue;
        if (data_off < dex->header.data_off) goto invalid;
        for (group = 0; group < 4; ++group)
            if (!dex_uleb(dex, &cursor, &counts[group])) goto invalid;
        for (group = 0; group < 4; ++group) {
            uint32_t member = 0, j;
            if (counts[group] > (dex->size - cursor) / (group < 2 ? 2 : 3)) goto invalid;
            for (j = 0; j < counts[group]; ++j) {
                uint32_t diff, access, off;
                if (!dex_uleb(dex, &cursor, &diff) || (j && !diff) || diff > UINT32_MAX - member || !dex_uleb(dex, &cursor, &access)) goto invalid;
                member += diff;
                if (group < 2) {
                    xx_dex_field_id field;
                    if (!xx_dex_read_field_id(reader, member, &field) || field.class_idx != klass) goto invalid;
                    dex->field_flags[member] = (access & 8) ? XXDECOMPILER_METHOD_STATIC : 0;
                } else {
                    xdi_dex_method *method;
                    xxdecompiler_status result;
                    if (member >= dex->header.method_ids_size || !dex_uleb(dex, &cursor, &off)) goto invalid;
                    method = &program->methods[dex->method_map[member]];
                    if (method->info.is_defined || strcmp(method->info.class_descriptor, dex->types[klass])) goto invalid;
                    method->info.is_defined = 1;
                    method->info.access_flags = access;
                    result = dex_code(dex, method, off, reader);
                    if (result != XXDECOMPILER_OK) {
                        free(seen);
                        return result;
                    }
                }
            }
        }
    }
    free(seen);
    return XXDECOMPILER_OK;
invalid:
    free(seen);
    return XXDECOMPILER_INVALID_IMAGE;
}

static xxdecompiler_status xdi_dex_append(xdi_dex_program *program, const void *data, size_t size, const char *name)
{
    xdi_dex_file *dex, *files;
    xx_io_device *device;
    xx_dex reader;
    xxdecompiler_status result;
    uint32_t i;
    size_t index;
    if (!program || !data || !name || size < XX_DEX_HEADER_SIZE || size > DEX_MAX_SIZE) return XXDECOMPILER_INVALID_IMAGE;
    if (memcmp(data, "dex\n", 4)) return XXDECOMPILER_UNSUPPORTED;
    if (memcmp((const uint8_t *)data + 4, "041", 3) == 0 || xdi_dex_u32((const uint8_t *)data + 40) == XX_DEX_REVERSE_ENDIAN_CONSTANT) return XXDECOMPILER_UNSUPPORTED;
    device = xx_io_mem_open_ro(data, size);
    if (!device) return XXDECOMPILER_OUT_OF_MEMORY;
    xx_dex_init(&reader, device, 0);
    if (!xx_dex_handle_base_info(&reader.format, NULL)) {
        xx_dex_destroy(&reader);
        xx_io_close(device);
        return XXDECOMPILER_INVALID_IMAGE;
    }
    if (program->dex_count >= 128 || program->dex_count == SIZE_MAX / sizeof(*files)) {
        xx_dex_destroy(&reader);
        xx_io_close(device);
        return XXDECOMPILER_INVALID_IMAGE;
    }
    {
        uint64_t strings = reader.header.string_ids_size, types = reader.header.type_ids_size;
        uint64_t protos = reader.header.proto_ids_size, fields = reader.header.field_ids_size;
        size_t n;
        for (n = 0; n < program->dex_count; ++n) {
            strings += program->dex_files[n].header.string_ids_size;
            types += program->dex_files[n].header.type_ids_size;
            protos += program->dex_files[n].header.proto_ids_size;
            fields += program->dex_files[n].header.field_ids_size;
        }
        if (strings > 200000 || types > 200000 || protos > 200000 || fields > 200000) {
            xx_dex_destroy(&reader);
            xx_io_close(device);
            return XXDECOMPILER_LIMIT_REACHED;
        }
    }
    index = program->dex_count;
    files = (xdi_dex_file *)realloc(program->dex_files, (index + 1) * sizeof(*files));
    if (!files) {
        xx_dex_destroy(&reader);
        xx_io_close(device);
        return XXDECOMPILER_OUT_OF_MEMORY;
    }
    program->dex_files = files;
    dex = &files[index];
    memset(dex, 0, sizeof(*dex));
    ++program->dex_count;
    dex->header = reader.header;
    dex->version = reader.version_number;
    dex->size = reader.header.file_size;
    xx_dex_destroy(&reader);
    xx_io_close(device);
    dex->data = (uint8_t *)malloc(dex->size);
    dex->name = dex_copy_string(name);
    if (!dex->data || !dex->name) return XXDECOMPILER_OUT_OF_MEMORY;
    memcpy(dex->data, data, dex->size);
    dex->info.name = dex->name;
    dex->info.version = dex->version;
    dex->info.file_size = dex->size;
    dex->info.class_count = dex->header.class_defs_size;
    dex->info.string_count = dex->header.string_ids_size;
    dex->info.type_count = dex->header.type_ids_size;
    dex->info.method_count = dex->header.method_ids_size;
    device = xx_io_mem_open_ro(dex->data, dex->size);
    if (!device) return XXDECOMPILER_OUT_OF_MEMORY;
    xx_dex_init(&reader, device, 0);
    result = XXDECOMPILER_INVALID_IMAGE;
    if (!xx_dex_handle_base_info(&reader.format, NULL) || dex->header.type_ids_size > 65536 || dex->header.proto_ids_size > 65536 || dex->header.field_ids_size > 65536 ||
        dex->header.method_ids_size > 65536 || dex->header.class_defs_size > dex->header.type_ids_size || !xx_dex_validate_tables(&reader) || !dex_map_valid(dex))
        goto reader_done;
    result = dex_strings(dex, &reader, program);
    if (result != XXDECOMPILER_OK) goto reader_done;
    result = dex_types_and_prototypes(dex, &reader, program);
    if (result != XXDECOMPILER_OK) goto reader_done;
    if (dex->header.field_ids_size) {
        dex->field_flags = (uint32_t *)calloc(dex->header.field_ids_size, sizeof(*dex->field_flags));
        if (!dex->field_flags) {
            result = XXDECOMPILER_OUT_OF_MEMORY;
            goto reader_done;
        }
    }
    for (i = 0; i < dex->header.field_ids_size; ++i) {
        xx_dex_field_id field;
        /* Class data will replace this marker even for an instance field
         * with zero access flags. An external reference has no class data. */
        dex->field_flags[i] = XXDECOMPILER_METHOD_REFERENCE;
        if (!xx_dex_read_field_id(&reader, i, &field) || dex->types[field.class_idx][0] != 'L' || dex->types[field.type_idx][0] == 'V' ||
            !dex->strings[field.name_idx][0]) {
            result = XXDECOMPILER_INVALID_IMAGE;
            goto reader_done;
        }
    }
    result = dex_methods(program, index, &reader);
    if (result != XXDECOMPILER_OK) goto reader_done;
    result = dex_classes(program, index, &reader);
reader_done:
    xx_dex_destroy(&reader);
    xx_io_close(device);
    return result;
}

static void xdi_dex_destroy(xdi_dex_program *program)
{
    size_t i;
    if (!program) return;
    for (i = 0; i < program->method_count; ++i) free((void *)program->methods[i].info.selector);
    free(program->methods);
    for (i = 0; i < program->dex_count; ++i) {
        xdi_dex_file *dex = &program->dex_files[i];
        uint32_t j;
        if (dex->strings)
            for (j = 0; j < dex->header.string_ids_size; ++j) free(dex->strings[j]);
        if (dex->prototypes)
            for (j = 0; j < dex->header.proto_ids_size; ++j) free(dex->prototypes[j]);
        free(dex->strings);
        free(dex->types);
        free(dex->prototypes);
        free(dex->method_map);
        free(dex->data);
        free(dex->name);
        free(dex->field_flags);
    }
    free(program->dex_files);
    free(program->manifest);
    free(program->package_name);
    free(program->launcher_activity);
    free(program);
}

#endif

/* Public views and resolver results borrow program-owned storage. Resolver
 * calls never allocate and never retain a temporary reader or stack pointer. */
typedef struct xdi_view {
    const xxdecompiler_program *program;
    xxdecompiler_method method;
    xxdecompiler_symbol symbol;
} xdi_view;
#if XXDECOMPILER_ENABLE_DEX
typedef struct xdi_dex_symbols {
    struct xxdecompiler_program *program;
    size_t dex_index;
    xxdecompiler_symbol *types, *fields, *strings;
} xdi_dex_symbols;
#endif
struct xxdecompiler_program {
    xxdecompiler_status status;
    xdi_view *views;
    size_t count, allocation_count, allocation_capacity, allocation_bytes;
    void **allocations;
    xdc_input_adapter external;
#if XXDECOMPILER_ENABLE_DEX
    xdi_dex_program *dex;
    xdi_dex_symbols *dex_symbols;
#endif
#if XXDECOMPILER_ENABLE_DOTNET
    xdi_net_program *net;
    xxdecompiler_symbol *net_types, *net_fields, *net_member_fields;
#endif
};

static void *xdi_allocate(xxdecompiler_program *program, size_t count, size_t width)
{
    void *memory;
    size_t bytes;
    if (!count) return NULL;
    if (width && count > SIZE_MAX / width) {
        program->status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    bytes = count * width;
    if (bytes > (size_t)128 * 1024 * 1024 - program->allocation_bytes || program->allocation_count >= 1000000) {
        program->status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    if (program->allocation_count == program->allocation_capacity) {
        size_t capacity = program->allocation_capacity ? program->allocation_capacity * 2 : 64;
        void **list = (void **)realloc(program->allocations, capacity * sizeof(*list));
        if (!list) {
            program->status = XXDECOMPILER_OUT_OF_MEMORY;
            return NULL;
        }
        program->allocations = list;
        program->allocation_capacity = capacity;
    }
    memory = calloc(1, bytes);
    if (!memory) {
        program->status = XXDECOMPILER_OUT_OF_MEMORY;
        return NULL;
    }
    program->allocations[program->allocation_count++] = memory;
    program->allocation_bytes += bytes;
    return memory;
}

static char *xdi_copy(xxdecompiler_program *program, const char *text, size_t size)
{
    char *copy;
    if (size >= 65536) {
        program->status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    copy = (char *)xdi_allocate(program, size + 1, 1);
    if (copy) memcpy(copy, text, size);
    return copy;
}

static const char *xdi_argument_name(xxdecompiler_program *program, size_t index)
{
    char name[32];
    (void)snprintf(name, sizeof(name), "arg%zu", index);
    return xdi_copy(program, name, strlen(name));
}

#if XXDECOMPILER_ENABLE_SCRIPTS || XXDECOMPILER_ENABLE_MACHINES
#include "xxdecompiler_module_input.inc"
#endif

#if XXDECOMPILER_ENABLE_DEX
static xxdecompiler_type xdi_java_type(xxdecompiler_program *program, const char *descriptor)
{
    xxdecompiler_type result = {XXDECOMPILER_TYPE_UNSUPPORTED, NULL};
    const char *p = descriptor;
    size_t arrays = 0, length, i, name_size;
    char *name;
    while (*p == '[') {
        ++arrays;
        ++p;
    }
    switch (*p) {
        case 'V':
            result.kind = XXDECOMPILER_TYPE_VOID;
            result.name = "void";
            break;
        case 'Z':
            result.kind = XXDECOMPILER_TYPE_BOOL;
            result.name = "boolean";
            break;
        case 'B':
            result.kind = XXDECOMPILER_TYPE_I1;
            result.name = "byte";
            break;
        case 'S':
            result.kind = XXDECOMPILER_TYPE_I2;
            result.name = "short";
            break;
        case 'C':
            result.kind = XXDECOMPILER_TYPE_U2;
            result.name = "char";
            break;
        case 'I':
            result.kind = XXDECOMPILER_TYPE_I4;
            result.name = "int";
            break;
        case 'J':
            result.kind = XXDECOMPILER_TYPE_I8;
            result.name = "long";
            break;
        case 'F':
            result.kind = XXDECOMPILER_TYPE_F4;
            result.name = "float";
            break;
        case 'D':
            result.kind = XXDECOMPILER_TYPE_F8;
            result.name = "double";
            break;
        case 'L':
            length = strlen(p);
            if (length < 3 || p[length - 1] != ';') {
                program->status = XXDECOMPILER_INVALID_IMAGE;
                return result;
            }
            name = xdi_copy(program, p + 1, length - 2);
            if (!name) return result;
            /* A dollar is also a legal identifier character. Keep dollar runs
             * (including D8's $$ExternalSyntheticLambda) and component edges. */
            for (i = 0; i < length - 2; ++i) {
                if (name[i] == '/' || (name[i] == '$' && i && name[i - 1] != '.' && name[i - 1] != '$' &&
                                       name[i + 1] && name[i + 1] != '$' && name[i + 1] != '/' &&
                                       (name[i + 1] < '0' || name[i + 1] > '9'))) name[i] = '.';
            }
            result.name = name;
            result.kind = !strcmp(p, "Ljava/lang/String;") ? XXDECOMPILER_TYPE_STRING : XXDECOMPILER_TYPE_OBJECT;
            break;
        default: program->status = XXDECOMPILER_INVALID_IMAGE; return result;
    }
    if (arrays) {
        name_size = strlen(result.name);
        name = (char *)xdi_allocate(program, name_size + arrays * 2 + 1, 1);
        if (!name) return result;
        memcpy(name, result.name, name_size);
        for (i = 0; i < arrays; ++i) {
            name[name_size++] = '[';
            name[name_size++] = ']';
        }
        result.kind = XXDECOMPILER_TYPE_ARRAY;
        result.name = name;
    }
    return result;
}

static size_t xdi_emit_point(char *output, size_t used, uint32_t point)
{
    if (point < 0x80) output[used++] = (char)point;
    else if (point < 0x800) {
        output[used++] = (char)(0xc0 | (point >> 6));
        output[used++] = (char)(0x80 | (point & 63));
    } else if (point < 0x10000) {
        output[used++] = (char)(0xe0 | (point >> 12));
        output[used++] = (char)(0x80 | ((point >> 6) & 63));
        output[used++] = (char)(0x80 | (point & 63));
    } else {
        output[used++] = (char)(0xf0 | (point >> 18));
        output[used++] = (char)(0x80 | ((point >> 12) & 63));
        output[used++] = (char)(0x80 | ((point >> 6) & 63));
        output[used++] = (char)(0x80 | (point & 63));
    }
    return used;
}

static uint32_t xdi_mutf8_unit(const unsigned char *text, size_t *cursor)
{
    uint32_t first = text[(*cursor)++];
    if (first < 0x80) return first;
    if (first < 0xe0) {
        uint32_t low = text[(*cursor)++];
        return ((first & 31) << 6) | (low & 63);
    }
    {
        uint32_t second = text[(*cursor)++], third = text[(*cursor)++];
        return ((first & 15) << 12) | ((second & 63) << 6) | (third & 63);
    }
}

static const char *xdi_decode_mutf8(xxdecompiler_program *program, const char *text, size_t *size)
{
    size_t length = strlen(text), cursor = 0, used = 0;
    char *output = (char *)xdi_allocate(program, length + 1, 1);
    if (!output) return NULL;
    while (cursor < length) {
        uint32_t point = xdi_mutf8_unit((const unsigned char *)text, &cursor);
        if (point >= 0xd800 && point <= 0xdbff && cursor < length) {
            size_t peek = cursor;
            uint32_t low = xdi_mutf8_unit((const unsigned char *)text, &peek);
            if (low >= 0xdc00 && low <= 0xdfff) {
                point = 0x10000 + ((point - 0xd800) << 10) + low - 0xdc00;
                cursor = peek;
            }
        }
        used = xdi_emit_point(output, used, point);
    }
    output[used] = 0;
    *size = used;
    return output;
}

static bool xdi_resolve_dex(void *opaque, xxdecompiler_symbol_kind kind, uint32_t index, xxdecompiler_symbol *symbol)
{
    const xdi_dex_symbols *context = (const xdi_dex_symbols *)opaque;
    const xxdecompiler_program *program = context ? context->program : NULL;
    const xdi_dex_file *file;
    if (symbol) memset(symbol, 0, sizeof(*symbol));
    if (!symbol || !program || context->dex_index >= program->dex->dex_count) return false;
    file = program->dex->dex_files + context->dex_index;
    switch (kind) {
        case XXDECOMPILER_SYMBOL_TYPE:
            if (index >= file->header.type_ids_size) return false;
            *symbol = context->types[index];
            return true;
        case XXDECOMPILER_SYMBOL_STRING:
            if (index >= file->header.string_ids_size) return false;
            *symbol = context->strings[index];
            return true;
        case XXDECOMPILER_SYMBOL_FIELD:
            if (index >= file->header.field_ids_size) return false;
            *symbol = context->fields[index];
            return true;
        case XXDECOMPILER_SYMBOL_METHOD:
            if (index >= file->header.method_ids_size) return false;
            *symbol = program->views[file->method_map[index]].symbol;
            return true;
        default: return false;
    }
}

/* Only the system Throws annotation contributes to a Java declaration.
 * It has one element named value, an encoded array of type indices. */
static bool xdi_dex_throws(const xdi_dex_file *file, xdi_dex_symbols *symbols, xxdecompiler_method *method, size_t set)
{
    uint32_t count, i;
    size_t end = dex_data_end(file);
    if (!dex_data_range(file, set, 4)) return false;
    count = xdi_dex_u32(file->data + set);
    set += 4;
    if (count > file->header.type_ids_size || count > (end - set) / 4) return false;
    for (i = 0; i < count; ++i) {
        size_t at = xdi_dex_u32(file->data + set + 4 * i);
        uint32_t type, fields, name, n, j;
        const char **names;
        if (!dex_data_range(file, at, 1)) return false;
        if (file->data[at++] != 2) continue;
        if (!dex_uleb(file, &at, &type) || type >= file->header.type_ids_size) return false;
        if (strcmp(file->types[type], "Ldalvik/annotation/Throws;")) continue;
        if (method->declared_exceptions || !dex_uleb(file, &at, &fields) || fields != 1 ||
            !dex_uleb(file, &at, &name) || name >= file->header.string_ids_size || strcmp(file->strings[name], "value") ||
            !dex_data_range(file, at, 1) || file->data[at++] != 0x1c || !dex_uleb(file, &at, &n) ||
            n > UINT16_MAX || n > (end - at) / 2) return false;
        if (!n) continue;
        names = (const char **)xdi_allocate(symbols->program, n, sizeof(*names));
        if (!names) return false;
        method->declared_exceptions = names;
        method->declared_exception_count = n;
        for (j = 0; j < n; ++j) {
            uint8_t tag;
            unsigned width, k;
            if (!dex_data_range(file, at, 1)) return false;
            tag = file->data[at++];
            width = 1u + (tag >> 5);
            if ((tag & 31u) != 0x18 || width > 4 || !dex_data_range(file, at, width)) return false;
            type = 0;
            for (k = 0; k < width; ++k) type |= (uint32_t)file->data[at++] << (8 * k);
            if (type >= file->header.type_ids_size || file->types[type][0] != 'L') return false;
            names[j] = symbols->types[type].type.name;
        }
    }
    return true;
}
static bool xdi_dex_method_annotations(const xdi_dex_file *file, xdi_dex_symbols *symbols, const xx_dex_class_def *def)
{
    size_t at = def->annotations_off;
    uint32_t fields, methods, i;
    if (!at) return true;
    if (!dex_data_range(file, at, 16)) return false;
    fields = xdi_dex_u32(file->data + at + 4);
    methods = xdi_dex_u32(file->data + at + 8);
    at += 16;
    if (fields > file->header.field_ids_size || methods > file->header.method_ids_size ||
        fields + methods > (dex_data_end(file) - at) / 8) return false;
    at += 8 * fields;
    for (i = 0; i < methods; ++i, at += 8) {
        uint32_t id = xdi_dex_u32(file->data + at);
        uint32_t set = xdi_dex_u32(file->data + at + 4);
        xxdecompiler_method *method;
        if (id >= file->header.method_ids_size) return false;
        method = &symbols->program->views[file->method_map[id]].method;
        if (method->owner != symbols->types[def->class_idx].type.name || !xdi_dex_throws(file, symbols, method, set)) return false;
    }
    return true;
}
/* dex_code has already checked every try extent and handler-list offset.
 * Flatten shared, ordered lists into the same byte-addressed representation
 * as a class file. A DEX type index of zero is a valid typed catch. */
static bool xdi_dex_handlers(xxdecompiler_program *program, const xdi_dex_file *file, const xdi_dex_method *native, xxdecompiler_method *m)
{
    size_t tries = xdi_dex_u16(file->data + native->code_offset + 6);
    size_t offset = (size_t)(m->code - file->data) + m->code_size + (m->code_size & 2);
    size_t base = offset + tries * 8, total = 0;
    xxdecompiler_exception_handler *handlers = NULL;
    for (unsigned pass = 0; pass < 2; ++pass) {
        size_t used = 0;
        for (size_t i = 0; i < tries; ++i) {
            const uint8_t *item = file->data + offset + i * 8;
            size_t cursor = base + xdi_dex_u16(item + 6);
            int32_t count;
            if (!dex_sleb(file, &cursor, &count) || count == INT32_MIN) return false;
            uint32_t typed = (uint32_t)(count < 0 ? -count : count);
            size_t n = typed + (count <= 0);
            if (n > UINT16_MAX - used) {
                program->status = XXDECOMPILER_LIMIT_REACHED;
                return false;
            }
            if (!pass) {
                used += n;
                continue;
            }
            for (size_t j = 0; j < n; ++j) {
                uint32_t type = UINT32_MAX, address;
                if ((j < typed && !dex_uleb(file, &cursor, &type)) || !dex_uleb(file, &cursor, &address)) return false;
                handlers[used++] = (xxdecompiler_exception_handler){0, xdi_dex_u32(item) * 2, xdi_dex_u16(item + 4) * 2u, address * 2, 0, type};
            }
        }
        if (!pass) {
            total = used;
            handlers = xdi_allocate(program, total, sizeof(*handlers));
            if (!handlers) return false;
        }
    }
    m->flags |= XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
    m->exception_handlers = handlers;
    m->exception_handler_count = total;
    return true;
}

static bool xdi_build_dex_views(xxdecompiler_program *program, bool standalone)
{
    size_t file_index;
    program->count = program->dex->method_count;
    program->views = (xdi_view *)xdi_allocate(program, program->count, sizeof(*program->views));
    program->dex_symbols = (xdi_dex_symbols *)xdi_allocate(program, program->dex->dex_count, sizeof(*program->dex_symbols));
    if ((program->count && !program->views) || !program->dex_symbols) return false;
    for (file_index = 0; file_index < program->dex->dex_count; ++file_index) {
        xdi_dex_file *file = program->dex->dex_files + file_index;
        xdi_dex_symbols *symbols = program->dex_symbols + file_index;
        xx_io_device *device = xx_io_mem_open_ro(file->data, file->size);
        xx_dex reader;
        uint32_t i;
        if (!device) {
            program->status = XXDECOMPILER_OUT_OF_MEMORY;
            return false;
        }
        xx_dex_init(&reader, device, 0);
        if (!xx_dex_handle_base_info(&reader.format, NULL)) {
            xx_dex_destroy(&reader);
            xx_io_close(device);
            program->status = XXDECOMPILER_INVALID_IMAGE;
            return false;
        }
        symbols->program = program;
        symbols->dex_index = file_index;
        symbols->types = (xxdecompiler_symbol *)xdi_allocate(program, file->header.type_ids_size, sizeof(*symbols->types));
        symbols->fields = (xxdecompiler_symbol *)xdi_allocate(program, file->header.field_ids_size, sizeof(*symbols->fields));
        symbols->strings = (xxdecompiler_symbol *)xdi_allocate(program, file->header.string_ids_size, sizeof(*symbols->strings));
        for (i = 0; i < file->header.type_ids_size && program->status == XXDECOMPILER_OK; ++i) {
            symbols->types[i].type = xdi_java_type(program, file->types[i]);
            symbols->types[i].name = symbols->types[i].type.name;
        }
        /* Remember the direct parent while the class table is available.
         * Method references alone do not prove a valid super(...) target. */
        for (i = 0; i < file->header.class_defs_size && program->status == XXDECOMPILER_OK; ++i) {
            xx_dex_class_def def;
            if (!xx_dex_read_class_def(&reader, i, &def) || def.class_idx >= file->header.type_ids_size ||
                (def.superclass_idx != UINT32_MAX && def.superclass_idx >= file->header.type_ids_size)) {
                program->status = XXDECOMPILER_INVALID_IMAGE;
                break;
            }
            if (def.superclass_idx != UINT32_MAX) symbols->types[def.class_idx].owner = symbols->types[def.superclass_idx].type.name;
        }
        for (i = 0; i < file->header.string_ids_size && program->status == XXDECOMPILER_OK; ++i) {
            symbols->strings[i].text = xdi_decode_mutf8(program, file->strings[i], &symbols->strings[i].text_size);
            symbols->strings[i].type.kind = XXDECOMPILER_TYPE_STRING;
            symbols->strings[i].type.name = "java.lang.String";
        }
        for (i = 0; i < file->header.field_ids_size && program->status == XXDECOMPILER_OK; ++i) {
            xx_dex_field_id field;
            if (!xx_dex_read_field_id(&reader, i, &field)) {
                program->status = XXDECOMPILER_INVALID_IMAGE;
                break;
            }
            symbols->fields[i].owner = symbols->types[field.class_idx].type.name;
            symbols->fields[i].name = file->strings[field.name_idx];
            symbols->fields[i].type = symbols->types[field.type_idx].type;
            symbols->fields[i].flags = file->field_flags[i];
        }
        for (i = 0; i < file->header.method_ids_size && program->status == XXDECOMPILER_OK; ++i) {
            xdi_dex_method *native = program->dex->methods + file->method_map[i];
            xdi_view *view = program->views + file->method_map[i];
            xx_dex_method_id id;
            xx_dex_proto_id proto;
            uint32_t count, j, words;
            xxdecompiler_parameter *parameters;
            xxdecompiler_type *types;
            if (!xx_dex_read_method_id(&reader, i, &id) || !xx_dex_read_proto_id(&reader, id.proto_idx, &proto) ||
                !xx_dex_read_type_list_count(&reader, proto.parameters_off, &count) || count > 1024) {
                program->status = XXDECOMPILER_INVALID_IMAGE;
                break;
            }
            view->method.language = XXDECOMPILER_JAVA;
            view->method.owner = symbols->types[id.class_idx].type.name;
            view->method.name = native->info.name;
            view->method.selector = native->info.selector;
            view->method.return_type = symbols->types[proto.return_type_idx].type;
            view->method.parameter_count = count;
            parameters = (xxdecompiler_parameter *)xdi_allocate(program, count, sizeof(*parameters));
            types = (xxdecompiler_type *)xdi_allocate(program, count, sizeof(*types));
            if (count && (!parameters || !types)) break;
            view->method.parameters = parameters;
            words = (native->info.access_flags & 8) ? 0u : 1u;
            for (j = 0; j < count; ++j) {
                uint16_t type;
                if (!xx_dex_read_type_list_item(&reader, proto.parameters_off, j, &type)) {
                    program->status = XXDECOMPILER_INVALID_IMAGE;
                    break;
                }
                parameters[j].type = types[j] = symbols->types[type].type;
                parameters[j].name = xdi_argument_name(program, j);
                words += types[j].kind == XXDECOMPILER_TYPE_I8 || types[j].kind == XXDECOMPILER_TYPE_F8 ? 2u : 1u;
            }
            view->method.code = native->code;
            if (standalone && native->code) view->method.address = (uint64_t)(native->code - file->data);
            view->method.code_size = (size_t)native->info.code_units * 2;
            view->method.registers_size = native->info.registers_size;
            view->method.ins_size = native->info.ins_size;
            if (!native->info.is_defined) view->method.flags |= XXDECOMPILER_METHOD_REFERENCE;
            if (native->info.access_flags & 0x400) view->method.flags |= XXDECOMPILER_METHOD_ABSTRACT;
            if (native->info.access_flags & 0x100) view->method.flags |= XXDECOMPILER_METHOD_NATIVE;
            if (native->info.access_flags & 8) view->method.flags |= XXDECOMPILER_METHOD_STATIC;
            if (!strcmp(native->info.name, "<init>") || !strcmp(native->info.name, "<clinit>")) {
                unsigned flags = native->info.access_flags;
                unsigned access = flags & 1 ? 6 : flags & 2 ? 1 : flags & 4 ? 4 : 3;
                view->method.flags |= XXDECOMPILER_METHOD_CONSTRUCTOR | (access << XXDECOMPILER_METHOD_ACCESS_SHIFT);
            } else if (native->info.access_flags & 2) view->method.flags |= 1u << XXDECOMPILER_METHOD_ACCESS_SHIFT;
            view->method.java_superclass = symbols->types[id.class_idx].owner;
            if (native->info.access_flags & (0x20u | 0x20000u)) view->method.flags |= XXDECOMPILER_METHOD_SYNCHRONIZED;
            if (native->info.has_exception_handlers && !xdi_dex_handlers(program, file, native, &view->method)) {
                if (program->status == XXDECOMPILER_OK) program->status = XXDECOMPILER_INVALID_IMAGE;
                break;
            }
            if (!native->code) view->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
            if (native->code && native->info.ins_size != words) {
                program->status = XXDECOMPILER_INVALID_IMAGE;
                break;
            }
            view->method.resolve = xdi_resolve_dex;
            view->method.resolve_context = symbols;
            view->symbol.owner = view->method.owner;
            view->symbol.name = view->method.name;
            view->symbol.type = view->method.return_type;
            view->symbol.parameters = types;
            view->symbol.parameter_count = count;
            /* For external DEX references, invoke-* supplies static/instance
             * semantics; class_data flags are available only for definitions. */
            view->symbol.flags = view->method.flags & (XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_CONSTRUCTOR);
        }
        for (i = 0; i < file->header.class_defs_size && program->status == XXDECOMPILER_OK; ++i) {
            xx_dex_class_def def;
            if (!xx_dex_read_class_def(&reader, i, &def) || def.class_idx >= file->header.type_ids_size ||
                !xdi_dex_method_annotations(file, symbols, &def)) {
                if (program->status == XXDECOMPILER_OK) program->status = XXDECOMPILER_INVALID_IMAGE;
                break;
            }
        }
        xx_dex_destroy(&reader);
        xx_io_close(device);
        if (program->status != XXDECOMPILER_OK) return false;
    }
    return true;
}
#endif
#if XXDECOMPILER_ENABLE_DOTNET
#define DN_IMAGE_LIMIT ((size_t)256 * 1024 * 1024)
#define DN_METADATA_LIMIT ((size_t)32 * 1024 * 1024)
#define DN_STRING_LIMIT ((size_t)65536)
#define DN_COUNT_LIMIT ((size_t)200000)
#define DN_SIGNATURE_LIMIT ((size_t)65536)
#define DN_ARGUMENT_LIMIT ((size_t)1024)
#define DN_DEPTH_LIMIT 32
#define DN_WORK_LIMIT ((size_t)128 * 1024 * 1024)
#define DN_TOKEN(table, rid) (((uint32_t)(table) << 24) | (uint32_t)(rid))

typedef struct dn_loader {
    xdi_net_program *program;
    xx_dotnet_inspection inspection;
    const xx_dotnet_inspect_cli *cli;
    size_t work;
    xxdecompiler_status status;
    uint8_t *type_visiting;
    uint32_t *field_owners, *method_owners;
    xdi_net_method **parameter_owners;
    uint16_t *parameter_sequences;
} dn_loader;

typedef struct dn_signature_reader {
    dn_loader *loader;
    const uint8_t *data;
    size_t size, position, budget;
} dn_signature_reader;

static int dn_fail(dn_loader *loader, xxdecompiler_status status)
{
    if (loader->status == XXDECOMPILER_OK) loader->status = status;
    return 0;
}
static int dn_work(dn_loader *loader, size_t amount)
{
    if (amount > loader->work) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    loader->work -= amount;
    return 1;
}
static int dn_range(size_t size, size_t offset, size_t amount)
{
    return offset <= size && amount <= size - offset;
}
static char *dn_copy(dn_loader *loader, const char *value, size_t size)
{
    char *copy;
    if (!dn_work(loader, size) || size == SIZE_MAX) return NULL;
    copy = (char *)malloc(size + 1);
    if (!copy) {
        dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
        return NULL;
    }
    memcpy(copy, value, size);
    copy[size] = 0;
    return copy;
}
static char *dn_join(dn_loader *loader, const char *a, const char *separator, const char *b)
{
    size_t x = strlen(a), y = strlen(separator), z = strlen(b);
    char *result;
    if (x > DN_SIGNATURE_LIMIT || y > DN_SIGNATURE_LIMIT - x || z > DN_SIGNATURE_LIMIT - x - y) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    if (!dn_work(loader, x + y + z)) return NULL;
    result = (char *)malloc(x + y + z + 1);
    if (!result) {
        dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
        return NULL;
    }
    memcpy(result, a, x);
    memcpy(result + x, separator, y);
    memcpy(result + x + y, b, z + 1);
    return result;
}

static int dn_compressed(const uint8_t *data, size_t size, size_t *position, uint32_t *value)
{
    uint8_t first;
    uint32_t result;
    size_t pos = *position;
    if (pos >= size) return 0;
    first = data[pos++];
    if (!(first & 0x80)) result = first;
    else if ((first & 0xc0) == 0x80) {
        if (pos >= size) return 0;
        result = ((uint32_t)(first & 0x3f) << 8) | data[pos++];
        if (result < 0x80) return 0;
    } else if ((first & 0xe0) == 0xc0) {
        if (!dn_range(size, pos, 3)) return 0;
        result = ((uint32_t)(first & 0x1f) << 24) | ((uint32_t)data[pos] << 16) | ((uint32_t)data[pos + 1] << 8) | data[pos + 2];
        pos += 3;
        if (result < 0x4000) return 0;
    } else return 0;
    *position = pos;
    *value = result;
    return 1;
}

static uint32_t dn_index(const uint8_t **row, int width)
{
    uint32_t value = width == 4 ? xdi_net_u32(*row) : xdi_net_u16(*row);
    *row += width;
    return value;
}
static const uint8_t *dn_row(dn_loader *loader, unsigned table, uint32_t rid)
{
    int64_t offset;
    uint32_t width;
    if (!xx_dotnet_inspect_table_row(&loader->inspection, table, rid, &offset, &width)) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    if (offset < 0 || (uint64_t)offset > SIZE_MAX || !dn_range(loader->program->size, (size_t)offset, width) || !dn_work(loader, width)) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    return loader->program->data + (size_t)offset;
}
static char *dn_heap_string(dn_loader *loader, uint32_t index)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    const uint8_t *data;
    const void *end;
    size_t available;
    if (cli->nStringsOffset < 0 || index >= (uint64_t)cli->nStringsSize) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    data = loader->program->data + (size_t)cli->nStringsOffset + index;
    available = (size_t)cli->nStringsSize - index;
    if (available > DN_STRING_LIMIT) available = DN_STRING_LIMIT;
    end = memchr(data, 0, available);
    if (!end) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    return dn_copy(loader, (const char *)data, (size_t)((const uint8_t *)end - data));
}
static int dn_blob(dn_loader *loader, uint32_t index, const uint8_t **data, size_t *size)
{
    int64_t offset;
    uint32_t length;
    if (!xx_dotnet_inspect_blob(&loader->inspection, index, &offset, &length) || offset < 0 || (uint64_t)offset > SIZE_MAX ||
        !dn_range(loader->program->size, (size_t)offset, length))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    *data = loader->program->data + (size_t)offset;
    *size = length;
    return dn_work(loader, 1);
}

static int dn_rva(dn_loader *loader, uint32_t rva, size_t amount, size_t *offset, size_t *available)
{
    const xx_pe_inspection *pe = &loader->inspection.pe;
    size_t i;
    if (rva < pe->nSizeOfHeaders && dn_range(pe->nSizeOfHeaders, rva, amount) && dn_range(loader->program->size, rva, amount)) {
        *offset = rva;
        if (available) *available = pe->nSizeOfHeaders - rva;
        return 1;
    }
    for (i = 0; i < (size_t)pe->nSectionCount; ++i) {
        const xx_pe_inspect_section *section = pe->pSections + i;
        uint64_t delta;
        if (rva < section->nVirtualAddress) continue;
        delta = (uint64_t)rva - section->nVirtualAddress;
        if (delta < section->nSizeOfRawData && amount <= (uint64_t)section->nSizeOfRawData - delta) {
            uint64_t raw = (uint64_t)section->nPointerToRawData + delta;
            if (raw > SIZE_MAX || !dn_range(loader->program->size, (size_t)raw, amount)) break;
            *offset = (size_t)raw;
            if (available) *available = section->nSizeOfRawData - (size_t)delta;
            return 1;
        }
    }
    return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
}

/* Supplement the inspection's metadata view with complete raw-backed PE and
 * stream extents. Virtual zero-fill must never become metadata or IL bytes. */
static int dn_validate_image(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_pe_inspection *pe = &loader->inspection.pe;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    const uint8_t *data = program->data;
    size_t i, j, cor, meta, position, metadata_size;
    uint32_t version_size;
    uint16_t count;
    struct {
        uint32_t offset, size;
        char name[33];
    } streams[32];
    if (!pe->bValid || !cli->bValid || !loader->inspection.bIsNet || pe->nSectionCount < 1 || pe->nSectionCount > 96 || pe->nSizeOfHeaders > program->size ||
        (pe->nMagic != 0x10b && pe->nMagic != 0x20b))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    program->pointer_size = pe->bIs64 ? 8 : 4;
    for (i = 0; i < (size_t)pe->nSectionCount; ++i) {
        const xx_pe_inspect_section *a = pe->pSections + i;
        if (!dn_range(program->size, a->nPointerToRawData, a->nSizeOfRawData)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        for (j = 0; j < i; ++j) {
            const xx_pe_inspect_section *b = pe->pSections + j;
            if (a->nSizeOfRawData && b->nSizeOfRawData && (uint64_t)a->nPointerToRawData < (uint64_t)b->nPointerToRawData + b->nSizeOfRawData &&
                (uint64_t)b->nPointerToRawData < (uint64_t)a->nPointerToRawData + a->nSizeOfRawData)
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            if (a->nSizeOfRawData && b->nSizeOfRawData && (uint64_t)a->nVirtualAddress < (uint64_t)b->nVirtualAddress + b->nSizeOfRawData &&
                (uint64_t)b->nVirtualAddress < (uint64_t)a->nVirtualAddress + a->nSizeOfRawData)
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        }
    }
    if (pe->pDirSize[14] < 72 || !dn_rva(loader, pe->pDirRVA[14], pe->pDirSize[14], &cor, NULL) || cor != (uint64_t)cli->nCliOffset || xdi_net_u32(data + cor) < 72 ||
        xdi_net_u32(data + cor) > pe->pDirSize[14])
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    if (cli->nFlags & 0x10) return dn_fail(loader, XXDECOMPILER_UNSUPPORTED);
    metadata_size = xdi_net_u32(data + cor + 12);
    if (metadata_size < 20 || metadata_size > DN_METADATA_LIMIT || !dn_rva(loader, xdi_net_u32(data + cor + 8), metadata_size, &meta, NULL) ||
        meta != (uint64_t)cli->nMetaOffset || metadata_size != (uint64_t)cli->nMetaSize || xdi_net_u32(data + meta) != UINT32_C(0x424a5342))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    version_size = xdi_net_u32(data + meta + 12);
    if (version_size > 4096 || !dn_range(metadata_size, 16, (size_t)version_size + 4)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    position = 16 + ((version_size + 3u) & ~3u);
    if (!dn_range(metadata_size, position, 4)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    count = xdi_net_u16(data + meta + position + 2);
    position += 4;
    if (!count || count > 32) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    memset(streams, 0, sizeof(streams));
    for (i = 0; i < count; ++i) {
        size_t length;
        if (!dn_range(metadata_size, position, 9)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        streams[i].offset = xdi_net_u32(data + meta + position);
        streams[i].size = xdi_net_u32(data + meta + position + 4);
        position += 8;
        for (length = 0; length < 32 && position + length < metadata_size && data[meta + position + length]; ++length) {
        }
        if (!length || length == 32 || position + length >= metadata_size) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        memcpy(streams[i].name, data + meta + position, length);
        position += (length + 4) & ~(size_t)3;
        if (position > metadata_size || !dn_range(metadata_size, streams[i].offset, streams[i].size)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        for (j = 0; j < i; ++j) {
            if (!strcmp(streams[i].name, streams[j].name) ||
                ((!strcmp(streams[i].name, "#~") || !strcmp(streams[i].name, "#-")) && (!strcmp(streams[j].name, "#~") || !strcmp(streams[j].name, "#-"))))
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            if (streams[i].size && streams[j].size && (uint64_t)streams[i].offset < (uint64_t)streams[j].offset + streams[j].size &&
                (uint64_t)streams[j].offset < (uint64_t)streams[i].offset + streams[i].size)
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        }
    }
    for (i = 0; i < count; ++i)
        if (streams[i].size && streams[i].offset < position) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    if (cli->nTablesOffset < (int64_t)meta || !dn_range(meta + metadata_size, (size_t)cli->nTablesOffset, (size_t)cli->nTablesSize) || cli->nStringsOffset <= 0 ||
        cli->nStringsSize < 1 || cli->nBlobOffset <= 0 || cli->nBlobSize < 1 || data[(size_t)cli->nStringsOffset] || data[(size_t)cli->nBlobOffset] ||
        (cli->nUSSize && data[(size_t)cli->nUSOffset]) || (cli->nGuidSize % 16))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    program->entry_point_token = cli->nEntryPointToken;
    if (program->entry_point_token &&
        ((program->entry_point_token >> 24) != 6 || !(program->entry_point_token & 0xffffff) || (program->entry_point_token & 0xffffff) > cli->pRows[6]))
        return dn_fail(loader, XXDECOMPILER_UNSUPPORTED);
    return 1;
}

/* Coded-index layouts used by signature resolution. Table-wide validation
 * uses the shared xxfclib metadata reader below. */
static const uint8_t dn_coded_bits[13] = {2, 2, 3, 2, 5, 3, 1, 2, 1, 1, 1, 2, 1};
static const int8_t dn_coded_tables[13][32] = {{0, 26, 35, 1, -1, -1, -1, -1},
                                               {2, 1, 27, -1},
                                               {2, 1, 26, 6, 27, -1, -1, -1},
                                               {4, 8, 23, -1},
                                               {6, 4, 1, 2, 8, 9, 10, 0, 14, 23, 20, 17, 26, 27, 32, 35, 38, 39, 40, 42, 44, 43, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
                                               {-1, -1, 6, 10, -1, -1, -1, -1},
                                               {4, 8},
                                               {2, 6, 32, -1},
                                               {20, 23},
                                               {6, 10},
                                               {4, 6},
                                               {38, 35, 39, -1},
                                               {2, 6}};
static unsigned dn_coded_width(const xx_dotnet_inspect_cli *cli, unsigned kind)
{
    unsigned i, tags = 1u << dn_coded_bits[kind];
    for (i = 0; i < tags; ++i) {
        int table = dn_coded_tables[kind][i];
        if (table >= 0 && cli->pRows[table] >= (1u << (16 - dn_coded_bits[kind]))) return 4;
    }
    return 2;
}
static int dn_coded_token(dn_loader *loader, unsigned kind, uint32_t value, uint32_t *token)
{
    unsigned bits = dn_coded_bits[kind], tag = value & ((1u << bits) - 1);
    uint32_t rid = value >> bits;
    int table = dn_coded_tables[kind][tag];
    *token = 0;
    if (!value) return 1;
    if (table < 0 || !rid || rid > loader->cli->pRows[table]) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    *token = DN_TOKEN(table, rid);
    return 1;
}
static int dn_validate_tables(dn_loader *loader)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    size_t total = 0;
    unsigned table;
    for (table = 0; table < 64; ++table) {
        uint32_t rid;
        if (!cli->pRows[table]) continue;
        if (!xx_dotnet_metadata_table_name(table) || cli->pRows[table] > DN_COUNT_LIMIT - total) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        total += cli->pRows[table];
        for (rid = 1; rid <= cli->pRows[table]; ++rid) {
            xx_dotnet_metadata_row row;
            unsigned column;
            if (!dn_work(loader, (size_t)cli->pElementSize[table]) || !xx_dotnet_inspect_decode_row(&loader->inspection, table, rid, &row))
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            /* A signature's display decoder may reject a producer extension,
             * an unused malformed signature, or hit its text/depth limit.
             * Keep structural heap/reference validation here; signatures used
             * by the selected method are parsed fully by the adapter below. */
            for (column = 0; column < row.count; ++column) {
                const xx_dotnet_metadata_column *value = row.columns + column;
                if (value->valid) continue;
                if (value->kind == XX_DOTNET_METADATA_BLOB) {
                    const uint8_t *blob;
                    size_t size;
                    if (!dn_blob(loader, value->raw, &blob, &size)) return 0;
                } else if (value->kind == XX_DOTNET_METADATA_STRING) {
                    char *text = dn_heap_string(loader, value->raw);
                    if (!text) return 0;
                    free(text);
                } else return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            }
        }
    }
    return 1;
}

static void dn_type_free(xdi_net_type *type)
{
    free(type->name);
    memset(type, 0, sizeof(*type));
}
static void dn_signature_free(xdi_net_signature *signature)
{
    size_t i;
    dn_type_free(&signature->return_type);
    if (signature->parameters)
        for (i = 0; i < signature->parameter_count; ++i) dn_type_free(signature->parameters + i);
    free(signature->parameters);
    memset(signature, 0, sizeof(*signature));
}
static int dn_sig_byte(dn_signature_reader *reader, uint8_t *value)
{
    if (!reader->budget || reader->position >= reader->size) return dn_fail(reader->loader, XXDECOMPILER_INVALID_IMAGE);
    --reader->budget;
    *value = reader->data[reader->position++];
    return 1;
}
static int dn_sig_uint(dn_signature_reader *reader, uint32_t *value)
{
    if (!reader->budget || !dn_compressed(reader->data, reader->size, &reader->position, value)) return dn_fail(reader->loader, XXDECOMPILER_INVALID_IMAGE);
    --reader->budget;
    return 1;
}
static int dn_sig_signed(dn_signature_reader *reader)
{
    uint8_t first;
    uint32_t encoded, bits;
    int32_t value;
    if (!dn_sig_byte(reader, &first)) return 0;
    if (!(first & 0x80)) {
        encoded = first;
        bits = 7;
    } else if ((first & 0xc0) == 0x80) {
        uint8_t last;
        if (!dn_sig_byte(reader, &last)) return 0;
        encoded = ((uint32_t)(first & 0x3f) << 8) | last;
        bits = 14;
    } else if ((first & 0xe0) == 0xc0) {
        uint8_t a, b, c;
        if (!dn_sig_byte(reader, &a) || !dn_sig_byte(reader, &b) || !dn_sig_byte(reader, &c)) return 0;
        encoded = ((uint32_t)(first & 31) << 24) | ((uint32_t)a << 16) | ((uint32_t)b << 8) | c;
        bits = 29;
    } else return dn_fail(reader->loader, XXDECOMPILER_INVALID_IMAGE);
    value = (int32_t)(encoded >> 1);
    if (encoded & 1) value -= (int32_t)(UINT32_C(1) << (bits - 1));
    if ((bits == 14 && value >= -64 && value <= 63) || (bits == 29 && value >= -8192 && value <= 8191)) return dn_fail(reader->loader, XXDECOMPILER_INVALID_IMAGE);
    return 1;
}
static const char *dn_resolve_type_name(dn_loader *loader, uint32_t token, unsigned depth);
static int dn_parse_type(dn_signature_reader *reader, xdi_net_type *type, unsigned depth, int allow_void);
static int dn_parse_signature(dn_signature_reader *reader, xdi_net_signature *signature, unsigned depth);

static const char *dn_primitive_name(uint8_t kind)
{
    switch (kind) {
        case 0x01: return "System.Void";
        case 0x02: return "System.Boolean";
        case 0x03: return "System.Char";
        case 0x04: return "System.SByte";
        case 0x05: return "System.Byte";
        case 0x06: return "System.Int16";
        case 0x07: return "System.UInt16";
        case 0x08: return "System.Int32";
        case 0x09: return "System.UInt32";
        case 0x0a: return "System.Int64";
        case 0x0b: return "System.UInt64";
        case 0x0c: return "System.Single";
        case 0x0d: return "System.Double";
        case 0x0e: return "System.String";
        case 0x16: return "System.TypedReference";
        case 0x18: return "System.IntPtr";
        case 0x19: return "System.UIntPtr";
        case 0x1c: return "System.Object";
        default: return NULL;
    }
}

static int dn_parse_type(dn_signature_reader *reader, xdi_net_type *type, unsigned depth, int allow_void)
{
    dn_loader *loader = reader->loader;
    uint8_t kind;
    uint32_t value, token;
    const char *primitive;
    xdi_net_type child;
    memset(type, 0, sizeof(*type));
    memset(&child, 0, sizeof(child));
    if (depth > DN_DEPTH_LIMIT || !dn_sig_byte(reader, &kind)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    type->element_type = type->unmodified_element_type = kind;
    type->supported = 1;
    primitive = dn_primitive_name(kind);
    if (primitive) {
        if (kind == 1 && !allow_void) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        if (kind == 0x16) type->supported = 0;
        type->name = dn_copy(loader, primitive, strlen(primitive));
    } else if (kind == 0x11 || kind == 0x12) {
        const char *name;
        if (!dn_sig_uint(reader, &value) || !dn_coded_token(loader, 1, value, &token) || !token) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        name = dn_resolve_type_name(loader, token, depth + 1);
        if (!name) return 0;
        type->token = token;
        /* Class and value type references share a TypeDefOrRef operand. */
        type->name = dn_copy(loader, name, strlen(name));
    } else if (kind == 0x0f || kind == 0x10 || kind == 0x1d || kind == 0x45 || kind == 0x1f || kind == 0x20) {
        const char *suffix = kind == 0x0f ? "*" : kind == 0x10 ? "&" : kind == 0x1d ? "[]" : "";
        if (kind == 0x1f || kind == 0x20) {
            if (!dn_sig_uint(reader, &value) || !dn_coded_token(loader, 1, value, &token) || !token) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        }
        if (!dn_parse_type(reader, &child, depth + 1, kind == 0x0f ? 1 : kind == 0x1d || kind == 0x10 || kind == 0x45 ? 0 : allow_void)) return 0;
        type->token = child.token;
        type->array_element_type = child.element_type;
        /* Setter returns can carry modreq(IsExternalInit) or other nested
         * modifiers. Keep the original kind for source support checks. */
        if (kind == 0x1f || kind == 0x20) type->unmodified_element_type = child.unmodified_element_type;
        if (kind == 0x1f && child.element_type == 1) type->required_modifier = token;
        type->supported = (kind == 0x1d || kind == 0x10) && child.supported && child.element_type != 1 && child.element_type != 0x10;
        type->name = dn_join(loader, child.name, suffix, "");
        dn_type_free(&child);
    } else if (kind == 0x13 || kind == 0x1e) {
        char name[32];
        if (!dn_sig_uint(reader, &value)) return 0;
        snprintf(name, sizeof(name), kind == 0x13 ? "!%u" : "!!%u", value);
        type->name = dn_copy(loader, name, strlen(name));
    } else if (kind == 0x14) {
        uint32_t rank, count, i;
        char shape[35];
        if (!dn_parse_type(reader, &child, depth + 1, 0) || !dn_sig_uint(reader, &rank) || !rank || rank > 32 || !dn_sig_uint(reader, &count) || count > rank)
            goto invalid_child;
        for (i = 0; i < count; ++i)
            if (!dn_sig_uint(reader, &value)) goto invalid_child;
        if (!dn_sig_uint(reader, &count) || count > rank) goto invalid_child;
        for (i = 0; i < count; ++i)
            if (!dn_sig_signed(reader)) goto invalid_child;
        shape[0] = '[';
        if (rank == 1) {
            shape[1] = '*';
            shape[2] = ']';
            shape[3] = 0;
        } else {
            for (i = 1; i < rank; ++i) shape[i] = ',';
            shape[rank] = ']';
            shape[rank + 1] = 0;
        }
        type->name = dn_join(loader, child.name, shape, "");
        type->supported = 0;
        dn_type_free(&child);
    } else if (kind == 0x15) {
        uint8_t base_kind;
        uint32_t count, i;
        const char *name;
        char *rendered;
        if (!dn_sig_byte(reader, &base_kind) || (base_kind != 0x11 && base_kind != 0x12) || !dn_sig_uint(reader, &value) || !dn_coded_token(loader, 1, value, &token) ||
            !token || !dn_sig_uint(reader, &count) || !count || count > DN_ARGUMENT_LIMIT)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        name = dn_resolve_type_name(loader, token, depth + 1);
        if (!name) return 0;
        rendered = dn_join(loader, name, "<", "");
        if (!rendered) return 0;
        for (i = 0; i < count; ++i) {
            char *next;
            if (!dn_parse_type(reader, &child, depth + 1, 0)) {
                free(rendered);
                return 0;
            }
            if (!child.supported || child.element_type == 0x10) type->supported = 0;
            next = dn_join(loader, rendered, i ? "," : "", child.name);
            free(rendered);
            dn_type_free(&child);
            rendered = next;
            if (!rendered) return 0;
        }
        type->name = dn_join(loader, rendered, ">", "");
        free(rendered);
        type->token = token;
    } else if (kind == 0x1b) {
        xdi_net_signature signature;
        memset(&signature, 0, sizeof(signature));
        if (!dn_parse_signature(reader, &signature, depth + 1)) {
            dn_signature_free(&signature);
            return 0;
        }
        dn_signature_free(&signature);
        type->name = dn_copy(loader, "methodptr", 9);
        type->supported = 0;
    } else return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    return type->name != NULL;
invalid_child:
    dn_type_free(&child);
    return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
}

static int dn_parse_signature(dn_signature_reader *reader, xdi_net_signature *signature, unsigned depth)
{
    dn_loader *loader = reader->loader;
    uint8_t flags;
    uint32_t count = 0, generic_count = 0;
    size_t i;
    if (depth > DN_DEPTH_LIMIT || !dn_sig_byte(reader, &flags)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    if ((flags & 0x80) || ((flags & 0x0f) > 5 && (flags & 0x0f) != 9 && (flags & 0x0f) != 11) || ((flags & 0x40) && !(flags & 0x20)))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    signature->has_this = (flags & 0x20) != 0;
    signature->explicit_this = (flags & 0x40) != 0;
    signature->generic = (flags & 0x10) != 0;
    signature->vararg = (flags & 0x0f) == 5;
    signature->supported = !(flags & 0x4f);
    if (signature->generic && (!dn_sig_uint(reader, &generic_count) || !generic_count || generic_count > DN_ARGUMENT_LIMIT))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    if (!dn_sig_uint(reader, &count) || count > DN_ARGUMENT_LIMIT) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    signature->generic_count = generic_count;
    signature->parameter_count = count;
    if (count) {
        signature->parameters = (xdi_net_type *)calloc(count, sizeof(*signature->parameters));
        if (!signature->parameters) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    }
    if (!dn_parse_type(reader, &signature->return_type, depth + 1, 1)) return 0;
    if (!signature->return_type.supported) signature->supported = 0;
    for (i = 0; i < count; ++i) {
        if (reader->position < reader->size && reader->data[reader->position] == 0x41) {
            if (!signature->vararg) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            ++reader->position;
            signature->supported = 0;
        }
        if (!dn_parse_type(reader, signature->parameters + i, depth + 1, 0)) return 0;
        if (!signature->parameters[i].supported) signature->supported = 0;
    }
    return 1;
}

static size_t dn_type_index(const xdi_net_program *program, uint32_t token)
{
    uint32_t rid = token & 0xffffff;
    if (!rid) return SIZE_MAX;
    switch (token >> 24) {
        case 2: return rid <= program->type_def_count ? rid - 1 : SIZE_MAX;
        case 1: return rid <= program->type_ref_count ? program->type_def_count + rid - 1 : SIZE_MAX;
        case 27: return rid <= program->type_spec_count ? program->type_def_count + program->type_ref_count + rid - 1 : SIZE_MAX;
        default: return SIZE_MAX;
    }
}

static const char *dn_resolve_type_name(dn_loader *loader, uint32_t token, unsigned depth)
{
    xdi_net_program *program = loader->program;
    size_t index = dn_type_index(program, token);
    xdi_net_class *type;
    if (index == SIZE_MAX || depth > DN_DEPTH_LIMIT) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    type = program->types + index;
    if (type->name) return type->name;
    if (loader->type_visiting[index]) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    loader->type_visiting[index] = 1;
    if ((token >> 24) == 27) {
        const uint8_t *row = dn_row(loader, 27, token & 0xffffff), *blob;
        size_t size;
        uint32_t blob_index;
        dn_signature_reader reader;
        xdi_net_type signature_type;
        memset(&signature_type, 0, sizeof(signature_type));
        if (!row) return NULL;
        blob_index = dn_index(&row, loader->cli->nBlobIndexSize);
        if (!dn_blob(loader, blob_index, &blob, &size) || !size || size > DN_SIGNATURE_LIMIT) return NULL;
        reader.loader = loader;
        reader.data = blob;
        reader.size = size;
        reader.position = 0;
        reader.budget = DN_SIGNATURE_LIMIT;
        if (!dn_parse_type(&reader, &signature_type, depth + 1, 0) || reader.position != size) {
            dn_type_free(&signature_type);
            dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            return NULL;
        }
        if (signature_type.element_type == 0x15) type->generic_definition = signature_type.token;
        type->name = signature_type.name;
        signature_type.name = NULL;
        dn_type_free(&signature_type);
    } else {
        unsigned table = token >> 24;
        const uint8_t *row = dn_row(loader, table, token & 0xffffff);
        uint32_t name_index, namespace_index;
        char *name, *ns;
        if (!row) return NULL;
        row += table == 2 ? 4 : loader->cli->nResolutionScopeSize;
        name_index = dn_index(&row, loader->cli->nStringIndexSize);
        namespace_index = dn_index(&row, loader->cli->nStringIndexSize);
        name = dn_heap_string(loader, name_index);
        ns = dn_heap_string(loader, namespace_index);
        if (!name || !ns || !*name) {
            free(name);
            free(ns);
            dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            return NULL;
        }
        if (type->resolution_scope && (type->resolution_scope >> 24) == 1) {
            const char *outer = dn_resolve_type_name(loader, type->resolution_scope, depth + 1);
            if (outer) type->name = dn_join(loader, outer, "+", name);
        } else if (table == 2 && type->resolution_scope) {
            const char *outer = dn_resolve_type_name(loader, type->resolution_scope, depth + 1);
            if (outer) type->name = dn_join(loader, outer, "+", name);
        } else type->name = dn_join(loader, ns, *ns ? "." : "", name);
        free(name);
        free(ns);
    }
    loader->type_visiting[index] = 0;
    return type->name;
}

static int dn_load_types(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    uint32_t rid;
    size_t i;
    program->type_def_count = cli->pRows[2];
    program->type_ref_count = cli->pRows[1];
    program->type_spec_count = cli->pRows[27];
    program->type_count = program->type_def_count + program->type_ref_count + program->type_spec_count;
    if (!program->type_def_count || program->type_count > DN_COUNT_LIMIT) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    program->types = (xdi_net_class *)calloc(program->type_count, sizeof(*program->types));
    loader->type_visiting = (uint8_t *)calloc(program->type_count, 1);
    if (!program->types || !loader->type_visiting) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    for (rid = 1; rid <= program->type_def_count; ++rid) {
        xdi_net_class *type = program->types + rid - 1;
        const uint8_t *row = dn_row(loader, 2, rid);
        uint32_t extends;
        if (!row) return 0;
        type->token = DN_TOKEN(2, rid);
        type->flags = xdi_net_u32(row);
        row += 4 + 2 * cli->nStringIndexSize;
        extends = dn_index(&row, cli->nTypeDefOrRefSize);
        if (!dn_coded_token(loader, 1, extends, &type->extends_token)) return 0;
        type->field_begin = dn_index(&row, cli->nFieldListSize);
        type->method_begin = dn_index(&row, cli->nMethodListSize);
        if (rid > 1) {
            xdi_net_class *previous = type - 1;
            if (type->field_begin < previous->field_begin || type->method_begin < previous->method_begin) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            previous->field_end = type->field_begin;
            previous->method_end = type->method_begin;
        } else if (type->field_begin != 1 || type->method_begin != 1) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    }
    program->types[program->type_def_count - 1].field_end = cli->pRows[cli->pRows[3] ? 3 : 4] + 1;
    program->types[program->type_def_count - 1].method_end = cli->pRows[cli->pRows[5] ? 5 : 6] + 1;
    for (rid = 1; rid <= program->type_ref_count; ++rid) {
        xdi_net_class *type = program->types + program->type_def_count + rid - 1;
        const uint8_t *row = dn_row(loader, 1, rid);
        if (!row) return 0;
        type->token = DN_TOKEN(1, rid);
        if (!dn_coded_token(loader, 0, dn_index(&row, cli->nResolutionScopeSize), &type->resolution_scope)) return 0;
        if ((type->resolution_scope >> 24) == 35) {
            const uint8_t *assembly = dn_row(loader, 35, type->resolution_scope & 0xffffff), *identity;
            uint32_t key_index, culture_index;
            char *name;
            if (!assembly) return 0;
            identity = assembly + 12;
            key_index = dn_index(&identity, cli->nBlobIndexSize);
            name = dn_heap_string(loader, dn_index(&identity, cli->nStringIndexSize));
            culture_index = dn_index(&identity, cli->nStringIndexSize);
            if (!name) return 0;
            type->is_framework_reference =
                !strcmp(name, "System.Runtime") || !strcmp(name, "mscorlib") || !strcmp(name, "System.Private.CoreLib") || !strcmp(name, "netstandard");
            bool xml = !strcmp(name, "System.Xml") || !strcmp(name, "System.Xml.ReaderWriter");
            if (xml || type->is_framework_reference || !strcmp(name, "System.Collections")) {
                static const uint8_t legacy_key[] = {0xb7, 0x7a, 0x5c, 0x56, 0x19, 0x34, 0xe0, 0x89};
                static const uint8_t modern_key[] = {0xb0, 0x3f, 0x5f, 0x7f, 0x11, 0xd5, 0x0a, 0x3a};
                const uint8_t *key;
                size_t key_size;
                char *culture = dn_heap_string(loader, culture_index);
                if (!culture || !dn_blob(loader, key_index, &key, &key_size)) {
                    free(culture);
                    free(name);
                    return 0;
                }
                /* External MemberRefs have no Property/MethodSemantics rows.
                 * Match the neutral framework AssemblyRef and the exact
                 * owner, accessor signature and generic arity below. */
                static const uint8_t standard_key[] = {0xcc, 0x7b, 0x13, 0xff, 0xcd, 0x2d, 0xdd, 0x51};
                static const uint8_t core_key[] = {0x7c, 0xec, 0x85, 0xd7, 0xbe, 0xa7, 0x79, 0x8e};
                const uint8_t *expected = !strcmp(name, "System.Xml") || !strcmp(name, "mscorlib") ? legacy_key :
                                          !strcmp(name, "netstandard") ? standard_key :
                                          !strcmp(name, "System.Private.CoreLib") ? core_key : modern_key;
                bool known = !xdi_net_u32(assembly + 8) && !*culture && key_size == 8 && !memcmp(key, expected, 8);
                type->has_xml_reader_contract = xml && known;
                type->is_collections_reference = !xml && known;
                free(culture);
            }
            free(name);
        }
    }
    for (rid = 1; rid <= program->type_spec_count; ++rid) program->types[program->type_def_count + program->type_ref_count + rid - 1].token = DN_TOKEN(27, rid);
    for (rid = 1; rid <= cli->pRows[41]; ++rid) {
        const uint8_t *row = dn_row(loader, 41, rid);
        uint32_t nested, outer;
        if (!row) return 0;
        nested = dn_index(&row, cli->pIndexSize[2]);
        outer = dn_index(&row, cli->pIndexSize[2]);
        if (!nested || !outer || nested == outer || program->types[nested - 1].resolution_scope) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        program->types[nested - 1].resolution_scope = DN_TOKEN(2, outer);
    }
    for (rid = 1; rid <= cli->pRows[25]; ++rid) {
        const uint8_t *row = dn_row(loader, 25, rid);
        uint32_t owner, body, declaration;
        if (!row) return 0;
        owner = dn_index(&row, cli->pIndexSize[2]);
        if (!owner || !dn_coded_token(loader, 9, dn_index(&row, cli->nMethodDefOrRefSize), &body) || !body ||
            !dn_coded_token(loader, 9, dn_index(&row, cli->nMethodDefOrRefSize), &declaration) || !declaration)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        program->types[owner - 1].has_method_impl = 1;
    }
    for (i = 0; i < program->type_count; ++i)
        if (!dn_resolve_type_name(loader, program->types[i].token, 0)) return 0;
    /* A local inheritance cycle is invalid even when no method uses it.
     * Three colors make the walk linear for long shared base chains. */
    memset(loader->type_visiting, 0, program->type_count);
    for (i = 0; i < program->type_def_count; ++i) {
        size_t current = i;
        while (current != SIZE_MAX && !loader->type_visiting[current]) {
            uint32_t parent = program->types[current].extends_token;
            loader->type_visiting[current] = 1;
            current = (parent >> 24) == 2 ? (parent & 0xffffff) - 1 : SIZE_MAX;
        }
        if (current != SIZE_MAX && loader->type_visiting[current] == 1) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        current = i;
        while (current != SIZE_MAX && loader->type_visiting[current] == 1) {
            uint32_t parent = program->types[current].extends_token;
            loader->type_visiting[current] = 2;
            current = (parent >> 24) == 2 ? (parent & 0xffffff) - 1 : SIZE_MAX;
        }
    }
    return 1;
}

/* Build each ownership map in one pass through the list positions. In a #-
 * stream a position can name a permuted definition through FieldPtr/MethodPtr;
 * definition RIDs and metadata tokens themselves do not change. */
static int dn_member_owners(dn_loader *loader, unsigned target, unsigned pointer, uint32_t **result)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    xdi_net_program *program = loader->program;
    uint32_t definitions = cli->pRows[target], positions = cli->pRows[cli->pRows[pointer] ? pointer : target];
    size_t owner;
    uint32_t *owners;
    *result = NULL;
    if (positions != definitions) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    if (!definitions) return 1;
    owners = (uint32_t *)calloc(definitions, sizeof(*owners));
    if (!owners) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    *result = owners;
    for (owner = 0; owner < program->type_def_count; ++owner) {
        const xdi_net_class *type = program->types + owner;
        uint32_t position, begin = target == 4 ? type->field_begin : type->method_begin;
        uint32_t end = target == 4 ? type->field_end : type->method_end;
        if (!begin || end < begin || end > positions + 1) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        for (position = begin; position < end; ++position) {
            uint32_t rid = position;
            if (cli->pRows[pointer]) {
                const uint8_t *row = dn_row(loader, pointer, position);
                if (!row) return 0;
                rid = dn_index(&row, cli->pIndexSize[target]);
            }
            if (!rid || rid > definitions || owners[rid - 1]) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            owners[rid - 1] = type->token;
        }
    }
    return 1;
}

static int dn_load_fields(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    uint32_t rid;
    program->field_count = cli->pRows[4];
    if (!program->field_count) return 1;
    program->fields = (xdi_net_field *)calloc(program->field_count, sizeof(*program->fields));
    if (!program->fields) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    for (rid = 1; rid <= program->field_count; ++rid) {
        xdi_net_field *field = program->fields + rid - 1;
        const uint8_t *row = dn_row(loader, 4, rid), *blob;
        uint32_t name_index, blob_index;
        size_t size;
        dn_signature_reader reader;
        if (!row) return 0;
        field->token = DN_TOKEN(4, rid);
        field->owner_token = loader->field_owners[rid - 1];
        field->flags = xdi_net_u16(row);
        row += 2;
        name_index = dn_index(&row, cli->nStringIndexSize);
        blob_index = dn_index(&row, cli->nBlobIndexSize);
        field->name = dn_heap_string(loader, name_index);
        if (!field->name || !dn_blob(loader, blob_index, &blob, &size) || size < 2 || size > DN_SIGNATURE_LIMIT || blob[0] != 6)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        reader.loader = loader;
        reader.data = blob;
        reader.size = size;
        reader.position = 1;
        reader.budget = DN_SIGNATURE_LIMIT;
        if (!dn_parse_type(&reader, &field->type, 0, 0) || reader.position != size) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    }
    return 1;
}

static int dn_render_method(dn_loader *loader, xdi_net_method *method)
{
    char *rendered = dn_copy(loader, "(", 1), *next, *selector;
    size_t i;
    if (!rendered) return 0;
    for (i = 0; i < method->signature.parameter_count; ++i) {
        next = dn_join(loader, rendered, i ? "," : "", method->signature.parameters[i].name);
        free(rendered);
        rendered = next;
        if (!rendered) return 0;
    }
    next = dn_join(loader, rendered, ")", method->signature.return_type.name);
    free(rendered);
    if (!next) return 0;
    method->info.signature = next;
    selector = dn_join(loader, method->info.type_name, "::", method->info.name);
    if (!selector) return 0;
    next = dn_join(loader, selector, "", method->info.signature);
    free(selector);
    method->info.selector = next;
    return next != NULL;
}

static int dn_load_local_signature(dn_loader *loader, xdi_net_method *method, uint32_t token)
{
    const uint8_t *row, *blob;
    uint32_t count, index;
    size_t size, i;
    dn_signature_reader reader;
    if (!token) return 1;
    if ((token >> 24) != 17 || !(token & 0xffffff)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    row = dn_row(loader, 17, token & 0xffffff);
    if (!row) return 0;
    index = dn_index(&row, loader->cli->nBlobIndexSize);
    if (!dn_blob(loader, index, &blob, &size) || size < 2 || size > DN_SIGNATURE_LIMIT || blob[0] != 7) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    reader.loader = loader;
    reader.data = blob;
    reader.size = size;
    reader.position = 1;
    reader.budget = DN_SIGNATURE_LIMIT;
    if (!dn_sig_uint(&reader, &count) || count > DN_ARGUMENT_LIMIT) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    method->local_count = count;
    if (count) {
        method->locals = (xdi_net_type *)calloc(count, sizeof(*method->locals));
        if (!method->locals) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    }
    for (i = 0; i < count; ++i) {
        if (!dn_parse_type(&reader, method->locals + i, 0, 0)) return 0;
        if (!method->locals[i].supported) method->info.is_executable = 0;
    }
    if (reader.position != size) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    return 1;
}

static int dn_load_exception_handlers(dn_loader *loader, xdi_net_method *method, const xx_dotnet_method_body *body)
{
    size_t cursor, end;
    bool more = true;
    if (!body->has_exception_handlers) return 1;
    if (body->header_offset < 0 || (uint64_t)body->header_offset > SIZE_MAX || body->code_offset < 0 || (uint64_t)body->code_offset > SIZE_MAX ||
        !dn_range(loader->program->size, (size_t)body->header_offset, body->total_size))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    end = (size_t)body->header_offset + body->total_size;
    cursor = (size_t)body->code_offset + body->code_size;
    if (cursor > SIZE_MAX - 3) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    cursor = (cursor + 3) & ~(size_t)3;
    while (more) {
        const uint8_t *section;
        size_t size, width, count, i, old = method->exception_handler_count;
        bool fat;
        xxdecompiler_exception_handler *handlers;
        if (!dn_range(end, cursor, 4)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        section = loader->program->data + cursor;
        fat = (section[0] & 0x40) != 0;
        more = (section[0] & 0x80) != 0;
        size = fat ? ((size_t)section[1] | ((size_t)section[2] << 8) | ((size_t)section[3] << 16)) : section[1];
        width = fat ? 24 : 12;
        if ((section[0] & 0x3f) != 1 || size < 4 || (size - 4) % width || !dn_range(end, cursor, size)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        count = (size - 4) / width;
        if (!count || count > 4096 - old) return dn_fail(loader, XXDECOMPILER_LIMIT_REACHED);
        handlers = (xxdecompiler_exception_handler *)realloc(method->exception_handlers, (old + count) * sizeof(*handlers));
        if (!handlers) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
        method->exception_handlers = handlers;
        method->exception_handler_count += count;
        for (i = 0; i < count; ++i) {
            const uint8_t *clause = section + 4 + i * width;
            xxdecompiler_exception_handler *handler = handlers + old + i;
            handler->flags = fat ? xdi_net_u32(clause) : xdi_net_u16(clause);
            handler->try_offset = fat ? xdi_net_u32(clause + 4) : xdi_net_u16(clause + 2);
            handler->try_length = fat ? xdi_net_u32(clause + 8) : clause[4];
            handler->handler_offset = fat ? xdi_net_u32(clause + 12) : xdi_net_u16(clause + 5);
            handler->handler_length = fat ? xdi_net_u32(clause + 16) : clause[7];
            handler->class_token_or_filter_offset = xdi_net_u32(clause + (fat ? 20 : 8));
        }
        cursor += size;
        if (more) {
            if (cursor > SIZE_MAX - 3) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            cursor = (cursor + 3) & ~(size_t)3;
        }
    }
    return 1;
}

static int dn_load_body(dn_loader *loader, xdi_net_method *method)
{
    xx_dotnet_method_body body;
    if (!method->info.rva) return 1;
    /* Native/runtime-provided bodies are retained as inventory, never IL. */
    if ((method->info.impl_flags & 3) != 0 || (method->info.impl_flags & 4)) return 1;
    if (!xx_dotnet_inspect_method_body(&loader->inspection, method->info.rva, &body) || body.code_size > 16u * 1024u * 1024u || body.code_offset < 0 ||
        (uint64_t)body.code_offset > SIZE_MAX || !dn_range(loader->program->size, (size_t)body.code_offset, body.code_size))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    method->code = loader->program->data + (size_t)body.code_offset;
    method->info.code_size = body.code_size;
    method->info.max_stack = body.max_stack;
    method->info.init_locals = body.init_locals;
    method->info.has_exception_handlers = body.has_exception_handlers;
    method->info.is_executable = method->signature.supported && !(method->info.flags & (0x400u | 0x2000u));
    if (!dn_load_local_signature(loader, method, body.local_signature_token) || !dn_load_exception_handlers(loader, method, &body)) return 0;
    return 1;
}

static int dn_load_methods(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    size_t count;
    uint32_t rid, previous_param = 1;
    program->method_def_count = cli->pRows[6];
    program->memberref_count = cli->pRows[10];
    count = program->method_def_count + program->memberref_count;
    if (count > DN_COUNT_LIMIT) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    program->method_count = count;
    if (count) {
        program->methods = (xdi_net_method *)calloc(count, sizeof(*program->methods));
        if (!program->methods) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    }
    if (program->memberref_count) {
        program->memberref_map = (size_t *)malloc(program->memberref_count * sizeof(*program->memberref_map));
        program->member_fields = (xdi_net_field *)calloc(program->memberref_count, sizeof(*program->member_fields));
        if (!program->memberref_map || !program->member_fields) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
        for (count = 0; count < program->memberref_count; ++count) program->memberref_map[count] = SIZE_MAX;
    }
    count = 0;
    for (rid = 1; rid <= program->method_def_count + program->memberref_count; ++rid) {
        int defined = rid <= program->method_def_count;
        uint32_t table_rid = defined ? rid : rid - (uint32_t)program->method_def_count;
        unsigned table = defined ? 6 : 10;
        const uint8_t *row = dn_row(loader, table, table_rid), *blob;
        uint32_t name_index, blob_index, parent = 0;
        size_t size;
        dn_signature_reader reader;
        xdi_net_method *method = program->methods + count;
        if (!row) return 0;
        method->info.token = DN_TOKEN(table, table_rid);
        method->info.is_defined = defined;
        if (defined) {
            uint32_t param;
            method->owner_token = loader->method_owners[table_rid - 1];
            method->info.type_name = program->types[(method->owner_token & 0xffffff) - 1].name;
            method->info.rva = xdi_net_u32(row);
            method->info.impl_flags = xdi_net_u16(row + 4);
            method->info.flags = xdi_net_u16(row + 6);
            row += 8;
            name_index = dn_index(&row, cli->nStringIndexSize);
            blob_index = dn_index(&row, cli->nBlobIndexSize);
            param = dn_index(&row, cli->pIndexSize[8] > cli->pIndexSize[7] ? cli->pIndexSize[8] : cli->pIndexSize[7]);
            if (param < previous_param || param > cli->pRows[cli->pRows[7] ? 7 : 8] + 1) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            previous_param = param;
            method->parameter_begin = param;
        } else {
            if (!dn_coded_token(loader, 2, dn_index(&row, cli->nMemberRefParentSize), &parent) || !parent) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            name_index = dn_index(&row, cli->nStringIndexSize);
            blob_index = dn_index(&row, cli->nBlobIndexSize);
            if ((parent >> 24) == 6) {
                method->owner_token = program->methods[(parent & 0xffffff) - 1].owner_token;
                method->info.type_name = program->methods[(parent & 0xffffff) - 1].info.type_name;
            } else if ((parent >> 24) == 26) method->info.type_name = "<external-module>";
            else {
                size_t type_index = dn_type_index(program, parent);
                if (type_index == SIZE_MAX) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                method->owner_token = parent;
                method->info.type_name = program->types[type_index].name;
                method->local_reference = (parent >> 24) == 2 || ((parent >> 24) == 1 && (program->types[type_index].resolution_scope >> 24) == 0);
            }
        }
        if (!dn_blob(loader, blob_index, &blob, &size) || !size || size > DN_SIGNATURE_LIMIT) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        /* MemberRef also represents fields; those are not callable methods. */
        if (!defined && blob[0] == 6) {
            xdi_net_type field_type;
            memset(&field_type, 0, sizeof(field_type));
            reader.loader = loader;
            reader.data = blob;
            reader.size = size;
            reader.position = 1;
            reader.budget = DN_SIGNATURE_LIMIT;
            if (!dn_parse_type(&reader, &field_type, 0, 0) || reader.position != size) {
                dn_type_free(&field_type);
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            }
            program->member_fields[table_rid - 1].type = field_type;
            program->member_fields[table_rid - 1].owner_token = parent;
            program->member_fields[table_rid - 1].token = DN_TOKEN(10, table_rid);
            program->member_fields[table_rid - 1].name = dn_heap_string(loader, name_index);
            if (!program->member_fields[table_rid - 1].name) return 0;
            memset(method, 0, sizeof(*method));
            continue;
        }
        method->info.name = dn_heap_string(loader, name_index);
        if (!method->info.name || !*method->info.name) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        reader.loader = loader;
        reader.data = blob;
        reader.size = size;
        reader.position = 0;
        reader.budget = DN_SIGNATURE_LIMIT;
        if (!dn_parse_signature(&reader, &method->signature, 0) || reader.position != size) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        method->info.has_this = method->signature.has_this;
        if (defined && ((method->info.flags & 0x10) != 0) == method->signature.has_this) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        if (!dn_render_method(loader, method)) return 0;
        if (defined && !dn_load_body(loader, method)) return 0;
        if (!defined) program->memberref_map[table_rid - 1] = count;
        ++count;
    }
    program->method_count = count;
    return 1;
}

/* GenericParam rows are sorted by TypeOrMethodDef and then Number. Keep
 * the selector in CLI notation and resolve !n and !!n in the source view. */
static int dn_load_generics(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    if (!cli->pRows[42]) return 1;
    program->generic_names = (char **)calloc(cli->pRows[42], sizeof(char *));
    if (!program->generic_names) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    for (uint32_t rid = 1; rid <= cli->pRows[42]; ++rid) {
        const uint8_t *row = dn_row(loader, 42, rid);
        uint32_t owner, number;
        if (!row) return 0;
        number = xdi_net_u16(row);
        row += 4;
        if (!dn_coded_token(loader, 12, dn_index(&row, (int)dn_coded_width(cli, 12)), &owner) || !owner)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        xdi_net_generics *g = (owner >> 24) == 2 ? &program->types[(owner & 0xffffff) - 1].generics
                                                : &program->methods[(owner & 0xffffff) - 1].generics;
        if (!g->count) g->names = program->generic_names + rid - 1;
        if (g->count != number || number >= DN_ARGUMENT_LIMIT || g->names + number != program->generic_names + rid - 1)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        g->names[number] = dn_heap_string(loader, dn_index(&row, cli->nStringIndexSize));
        if (!g->names[number]) return 0;
        ++g->count;
        ++program->generic_count;
    }
    return 1;
}

/* ParamList addresses ParamPtr positions for an unoptimized #-, while the
 * Param sequence is the signature ordinal and may omit the return row or any
 * unnamed parameter. Never infer an ordinal from the row position. */
static int dn_load_parameter_names(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    uint32_t positions = cli->pRows[cli->pRows[7] ? 7 : 8];
    uint8_t *seen = (uint8_t *)calloc(cli->pRows[8] ? cli->pRows[8] : 1, 1);
    size_t i;
    int ok = 1;
    if (!seen) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    loader->parameter_owners = (xdi_net_method **)calloc(cli->pRows[8] ? cli->pRows[8] : 1, sizeof(*loader->parameter_owners));
    loader->parameter_sequences = (uint16_t *)calloc(cli->pRows[8] ? cli->pRows[8] : 1, sizeof(*loader->parameter_sequences));
    if (!loader->parameter_owners || !loader->parameter_sequences) {
        free(seen);
        return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    }
    if ((cli->pRows[7] && cli->pRows[7] != cli->pRows[8]) || (!program->method_def_count && positions)) {
        free(seen);
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    }
    for (i = 0; i < program->method_def_count && ok; ++i) {
        xdi_net_method *method = program->methods + i;
        uint32_t begin = method->parameter_begin;
        uint32_t end = i + 1 < program->method_def_count ? program->methods[i + 1].parameter_begin : positions + 1;
        uint32_t position;
        int return_seen = 0;
        if ((!i && begin != 1) || !begin || end < begin || end > positions + 1) {
            ok = dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            break;
        }
        if (method->signature.parameter_count) {
            method->parameter_names = (char **)calloc(method->signature.parameter_count, sizeof(*method->parameter_names));
            method->parameter_attributes = (uint16_t *)calloc(method->signature.parameter_count, sizeof(*method->parameter_attributes));
            method->parameter_defaults = (char **)calloc(method->signature.parameter_count, sizeof(*method->parameter_defaults));
            if (!method->parameter_names || !method->parameter_attributes || !method->parameter_defaults) {
                ok = dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
                break;
            }
        }
        for (position = begin; position < end; ++position) {
            uint32_t rid = position, name, sequence, attributes;
            const uint8_t *row;
            char *text;
            if (cli->pRows[7]) {
                row = dn_row(loader, 7, position);
                if (!row) {
                    ok = 0;
                    break;
                }
                rid = dn_index(&row, cli->pIndexSize[8]);
            }
            if (!rid || rid > cli->pRows[8] || seen[rid - 1]) {
                ok = dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                break;
            }
            seen[rid - 1] = 1;
            row = dn_row(loader, 8, rid);
            if (!row) {
                ok = 0;
                break;
            }
            attributes = xdi_net_u16(row);
            sequence = xdi_net_u16(row + 2);
            row += 4;
            name = dn_index(&row, cli->nStringIndexSize);
            text = dn_heap_string(loader, name);
            if (!text) {
                ok = 0;
                break;
            }
            if (!sequence) {
                free(text);
                if (return_seen++) {
                    ok = dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                    break;
                }
            } else if (sequence > method->signature.parameter_count || method->parameter_names[sequence - 1]) {
                free(text);
                ok = dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                break;
            } else {
                method->parameter_names[sequence - 1] = text;
                method->parameter_attributes[sequence - 1] = (uint16_t)attributes;
                loader->parameter_owners[rid - 1] = method;
                loader->parameter_sequences[rid - 1] = (uint16_t)sequence;
            }
        }
    }
    free(seen);
    return ok;
}

static void dn_float_constant(xdc_buffer *text, double value, bool single)
{
    char literal[128];
    struct lconv *numeric = localeconv();
    const char *decimal = numeric ? numeric->decimal_point : ".";
    char *point;
    size_t width;
    int length = snprintf(literal, sizeof(literal), single ? "%.9g" : "%.17g", value);
    if (length < 0 || (size_t)length >= sizeof(literal)) {
        text->status = XXDECOMPILER_UNSUPPORTED;
        return;
    }
    /* printf follows LC_NUMERIC; C# source always requires a decimal point. */
    if (decimal && *decimal && strcmp(decimal, ".") && (point = strstr(literal, decimal)) != NULL) {
        width = strlen(decimal);
        memmove(point + 1, point + width, strlen(point + width) + 1);
        *point = '.';
    }
    xdc_printf(text, "%s%c", literal, single ? 'F' : 'D');
}

static char *dn_constant_literal(dn_loader *loader, uint8_t type, const uint8_t *data, size_t size)
{
    static const uint8_t widths[19] = {0, 0, 1, 2, 1, 1, 2, 2, 4, 4, 8, 8, 4, 8, 0, 0, 0, 0, 4};
    uint64_t bits = 0;
    size_t i;
    xdc_buffer text;
    if (type >= sizeof(widths) || (type != 14 && (!widths[type] || size != widths[type])) || (type == 14 && (size & 1u))) {
        dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        return NULL;
    }
    for (i = 0; i < size && i < 8; ++i) bits |= (uint64_t)data[i] << (8 * i);
    xdc_buffer_init(&text, DN_STRING_LIMIT * 8);
    switch (type) {
        case 2:
            if (bits > 1) {
                dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                return NULL;
            }
            xdc_append(&text, bits ? "true" : "false");
            break;
        case 3: xdc_printf(&text, "((char)%u)", (unsigned)bits); break;
        case 4: xdc_printf(&text, "((sbyte)%d)", (int)(int8_t)bits); break;
        case 5: xdc_printf(&text, "((byte)%u)", (unsigned)bits); break;
        case 6: xdc_printf(&text, "((short)%d)", (int)(int16_t)bits); break;
        case 7: xdc_printf(&text, "((ushort)%u)", (unsigned)bits); break;
        case 8: xdc_printf(&text, "%" PRId32, (int32_t)bits); break;
        case 9: xdc_printf(&text, "%" PRIu32 "U", (uint32_t)bits); break;
        case 10: xdc_printf(&text, "%" PRId64 "L", (int64_t)bits); break;
        case 11: xdc_printf(&text, "%" PRIu64 "UL", bits); break;
        case 12: {
            uint32_t raw = (uint32_t)bits;
            float value;
            memcpy(&value, &raw, sizeof(value));
            if (isnan(value)) xdc_append(&text, "float.NaN");
            else if (isinf(value)) xdc_append(&text, signbit(value) ? "float.NegativeInfinity" : "float.PositiveInfinity");
            else dn_float_constant(&text, (double)value, true);
            break;
        }
        case 13: {
            double value;
            memcpy(&value, &bits, sizeof(value));
            if (isnan(value)) xdc_append(&text, "double.NaN");
            else if (isinf(value)) xdc_append(&text, signbit(value) ? "double.NegativeInfinity" : "double.PositiveInfinity");
            else dn_float_constant(&text, value, false);
            break;
        }
        case 14:
            xdc_append(&text, "\"");
            for (i = 0; i < size; i += 2) xdc_printf(&text, "\\u%04x", (unsigned)xdi_net_u16(data + i));
            xdc_append(&text, "\"");
            break;
        case 18:
            if (bits) {
                dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                return NULL;
            }
            xdc_append(&text, "null");
            break;
        default: dn_fail(loader, XXDECOMPILER_INVALID_IMAGE); return NULL;
    }
    if (text.status) {
        dn_fail(loader, text.status);
        xdc_buffer_free(&text);
        return NULL;
    }
    if (!dn_work(loader, text.size)) {
        xdc_buffer_free(&text);
        return NULL;
    }
    return text.data;
}

static int dn_load_parameter_constants(dn_loader *loader)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    uint32_t rid;
    size_t i, j;
    for (rid = 1; rid <= cli->pRows[11]; ++rid) {
        const uint8_t *row = dn_row(loader, 11, rid), *blob;
        uint32_t parent, index;
        uint8_t type;
        size_t size;
        xdi_net_method *method;
        if (!row) return 0;
        type = row[0];
        row += 2;
        if (!dn_coded_token(loader, 3, dn_index(&row, dn_coded_width(cli, 3)), &parent) || !parent) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        index = dn_index(&row, cli->nBlobIndexSize);
        if ((parent >> 24) != 8) continue;
        method = loader->parameter_owners[(parent & 0xffffff) - 1];
        if (!method) continue; /* Return parameter metadata is not a C# parameter. */
        i = loader->parameter_sequences[(parent & 0xffffff) - 1] - 1;
        if (!(method->parameter_attributes[i] & 0x1000) || method->parameter_defaults[i] || !dn_blob(loader, index, &blob, &size))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        method->parameter_defaults[i] = dn_constant_literal(loader, type, blob, size);
        if (!method->parameter_defaults[i]) return 0;
    }
    for (i = 0; i < loader->program->method_def_count; ++i) {
        xdi_net_method *method = loader->program->methods + i;
        for (j = 0; j < method->signature.parameter_count; ++j)
            if ((method->parameter_attributes[j] & 0x1000) && !method->parameter_defaults[j]) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    }
    return 1;
}

static int dn_same_type(const xdi_net_type *a, const xdi_net_type *b)
{
    return a->element_type == b->element_type && a->array_element_type == b->array_element_type && a->token == b->token && a->name && b->name &&
           !strcmp(a->name, b->name);
}

static int dn_load_default_members(dn_loader *loader)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    xdi_net_program *program = loader->program;
    uint32_t rid;
    for (rid = 1; rid <= cli->pRows[12]; ++rid) {
        const uint8_t *row = dn_row(loader, 12, rid), *blob;
        uint32_t parent, constructor, blob_index, length;
        size_t method_index, size, position;
        const xdi_net_method *method;
        xdi_net_class *owner;
        if (!row || !dn_coded_token(loader, 4, dn_index(&row, dn_coded_width(cli, 4)), &parent) ||
            !dn_coded_token(loader, 5, dn_index(&row, dn_coded_width(cli, 5)), &constructor))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        blob_index = dn_index(&row, cli->nBlobIndexSize);
        if ((parent >> 24) != 2) continue;
        method_index = xdi_net_resolve_token(program, constructor);
        if (method_index == SIZE_MAX || method_index >= program->method_count) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        method = program->methods + method_index;
        if (strcmp(method->info.type_name, "System.Reflection.DefaultMemberAttribute") || strcmp(method->info.name, ".ctor")) continue;
        if (!method->signature.has_this || method->signature.parameter_count != 1 || method->signature.parameters[0].element_type != 14 ||
            method->signature.return_type.element_type != 1 || !dn_blob(loader, blob_index, &blob, &size) || size < 5 || xdi_net_u16(blob) != 1)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        position = 2;
        if (!dn_compressed(blob, size, &position, &length) || length > DN_STRING_LIMIT || !dn_range(size, position, (size_t)length + 2) ||
            position + length + 2 != size || xdi_net_u16(blob + position + length) != 0 || memchr(blob + position, 0, length))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        owner = program->types + (parent & 0xffffff) - 1;
        if (owner->default_member) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        owner->default_member = dn_copy(loader, (const char *)blob + position, length);
        if (!owner->default_member) return 0;
    }
    return 1;
}

static bool dn_property_is_indexer(const xdi_net_program *program, const xdi_net_property *property)
{
    uint32_t owner = property->owner_token;
    size_t depth = 0;
    if (!property->signature.parameter_count || !property->signature.has_this) return false;
    while ((owner >> 24) == 2 && (owner & 0xffffff) && (owner & 0xffffff) <= program->type_def_count && depth++ < DN_DEPTH_LIMIT) {
        const xdi_net_class *type = program->types + (owner & 0xffffff) - 1;
        if (type->default_member) return !strcmp(type->default_member, property->name);
        owner = type->extends_token;
    }
    return false;
}

/* PropertyMap lists address PropertyPtr positions in an unoptimized stream,
 * while MethodSemantics always addresses actual Property definition RIDs. */
static int dn_property_owners(dn_loader *loader)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    xdi_net_program *program = loader->program;
    uint32_t count = cli->pRows[23], maps = cli->pRows[21];
    uint32_t positions = cli->pRows[cli->pRows[22] ? 22 : 23];
    uint32_t map, previous_owner = 0, previous_begin = 1;
    if (positions != count || (!maps && count)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    for (map = 1; map <= maps + 1; ++map) {
        uint32_t owner = 0, begin = count + 1, position;
        if (map <= maps) {
            const uint8_t *row = dn_row(loader, 21, map);
            if (!row) return 0;
            owner = dn_index(&row, cli->pIndexSize[2]);
            begin = dn_index(&row, cli->pIndexSize[22] > cli->pIndexSize[23] ? cli->pIndexSize[22] : cli->pIndexSize[23]);
            if (!owner || owner > program->type_def_count || owner <= previous_owner || !begin || begin > count + 1 || begin < previous_begin || (map == 1 && begin != 1))
                return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        }
        if (map > 1) {
            for (position = previous_begin; position < begin; ++position) {
                uint32_t rid = position;
                if (cli->pRows[22]) {
                    const uint8_t *row = dn_row(loader, 22, position);
                    if (!row) return 0;
                    rid = dn_index(&row, cli->pIndexSize[23]);
                }
                if (!rid || rid > count || program->properties[rid - 1].owner_token) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
                program->properties[rid - 1].owner_token = DN_TOKEN(2, previous_owner);
            }
        }
        previous_owner = owner;
        previous_begin = begin;
    }
    return 1;
}

static int dn_property_accessor(dn_loader *loader, xdi_net_property *property, xdi_net_method *method, uint16_t semantics)
{
    const xdi_net_signature *p = &property->signature, *m = &method->signature;
    size_t i;
    if (method->owner_token != property->owner_token || method->property_token || m->generic || m->vararg || m->explicit_this || m->has_this != p->has_this ||
        !strcmp(method->info.name, ".ctor") || !strcmp(method->info.name, ".cctor"))
        return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    if (semantics == 2) {
        if (property->getter != SIZE_MAX || m->parameter_count != p->parameter_count || !dn_same_type(&m->return_type, &p->return_type))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        property->getter = (size_t)(method - loader->program->methods);
    } else {
        if (property->setter != SIZE_MAX || m->parameter_count != p->parameter_count + 1 || m->return_type.unmodified_element_type != 1 ||
            !dn_same_type(m->parameters + p->parameter_count, &p->return_type))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        property->setter = (size_t)(method - loader->program->methods);
    }
    for (i = 0; i < p->parameter_count; ++i)
        if (!dn_same_type(m->parameters + i, p->parameters + i)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    method->property_token = property->token;
    method->property_semantics = semantics;
    return 1;
}

static int dn_load_properties(dn_loader *loader)
{
    const xx_dotnet_inspect_cli *cli = loader->cli;
    xdi_net_program *program = loader->program;
    uint32_t rid;
    program->property_count = cli->pRows[23];
    if (program->property_count) {
        program->properties = (xdi_net_property *)calloc(program->property_count, sizeof(*program->properties));
        if (!program->properties) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    }
    if (!dn_property_owners(loader)) return 0;
    for (rid = 1; rid <= program->property_count; ++rid) {
        xdi_net_property *property = program->properties + rid - 1;
        const uint8_t *row = dn_row(loader, 23, rid), *blob;
        uint32_t name, signature, count;
        uint8_t flags;
        size_t size, i;
        dn_signature_reader reader;
        if (!row || !property->owner_token) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        property->token = DN_TOKEN(23, rid);
        property->getter = property->setter = SIZE_MAX;
        property->flags = xdi_net_u16(row);
        row += 2;
        name = dn_index(&row, cli->nStringIndexSize);
        signature = dn_index(&row, cli->nBlobIndexSize);
        property->name = dn_heap_string(loader, name);
        if (!property->name || !*property->name || !dn_blob(loader, signature, &blob, &size) || !size || size > DN_SIGNATURE_LIMIT)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        reader.loader = loader;
        reader.data = blob;
        reader.size = size;
        reader.position = 0;
        reader.budget = DN_SIGNATURE_LIMIT;
        if (!dn_sig_byte(&reader, &flags) || (flags & ~0x20u) != 8 || !dn_sig_uint(&reader, &count) || count > DN_ARGUMENT_LIMIT)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        property->signature.has_this = (flags & 0x20) != 0;
        property->signature.supported = 1;
        property->signature.parameter_count = count;
        if (count) {
            property->signature.parameters = (xdi_net_type *)calloc(count, sizeof(*property->signature.parameters));
            if (!property->signature.parameters) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
        }
        if (!dn_parse_type(&reader, &property->signature.return_type, 0, 0)) return 0;
        if (!property->signature.return_type.supported) property->signature.supported = 0;
        for (i = 0; i < count; ++i) {
            if (!dn_parse_type(&reader, property->signature.parameters + i, 0, 0)) return 0;
            if (!property->signature.parameters[i].supported) property->signature.supported = 0;
        }
        if (reader.position != size) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    }
    for (rid = 1; rid <= cli->pRows[24]; ++rid) {
        const uint8_t *row = dn_row(loader, 24, rid);
        uint32_t method, association;
        uint16_t semantics;
        xdi_net_property *property;
        if (!row) return 0;
        semantics = xdi_net_u16(row);
        row += 2;
        method = dn_index(&row, cli->pIndexSize[6]);
        if (!dn_coded_token(loader, 8, dn_index(&row, dn_coded_width(cli, 8)), &association) || !association || !method || method > program->method_def_count)
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        if ((association >> 24) != 23) continue; /* Event accessors remain methods. */
        property = program->properties + (association & 0xffffff) - 1;
        if (semantics == 4) {
            if (program->methods[method - 1].owner_token != property->owner_token) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
            continue; /* Other methods do not become get/set accessors. */
        }
        if ((semantics != 1 && semantics != 2) || !dn_property_accessor(loader, property, program->methods + method - 1, semantics))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    }
    return 1;
}

static int dn_load_user_strings(dn_loader *loader)
{
    xdi_net_program *program = loader->program;
    const xx_dotnet_inspect_cli *cli = loader->cli;
    const uint8_t *heap;
    size_t position = 1, count = 0, total = 0;
    if (!cli->nUSSize) return 1;
    if (cli->nUSSize < 0 || (uint64_t)cli->nUSSize > DN_METADATA_LIMIT || cli->nUSOffset < 0) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
    heap = program->data + (size_t)cli->nUSOffset;
    while (position < (size_t)cli->nUSSize) {
        uint32_t length;
        if (!dn_compressed(heap, (size_t)cli->nUSSize, &position, &length) || !dn_range((size_t)cli->nUSSize, position, length))
            return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        if (length && (!(length & 1u) || length > 0x10000 || heap[position + length - 1] > 1)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        if (length && ++count > 100000) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        position += length;
    }
    if (!count) return 1;
    program->user_strings = (xdi_net_string *)calloc(count, sizeof(*program->user_strings));
    if (!program->user_strings) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
    position = 1;
    while (position < (size_t)cli->nUSSize) {
        uint32_t length, index = (uint32_t)position;
        size_t units, i, used = 0;
        xdi_net_string *string;
        if (!dn_compressed(heap, (size_t)cli->nUSSize, &position, &length)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        if (!length) continue;
        units = (length - 1) / 2;
        string = program->user_strings + program->user_string_count++;
        string->offset = index;
        string->text = (char *)malloc(units * 3 + 1);
        if (!string->text) return dn_fail(loader, XXDECOMPILER_OUT_OF_MEMORY);
        for (i = 0; i < units; ++i) {
            uint32_t point = xdi_net_u16(heap + position + i * 2);
            if (point >= 0xd800 && point <= 0xdbff && i + 1 < units) {
                uint32_t low = xdi_net_u16(heap + position + (i + 1) * 2);
                if (low >= 0xdc00 && low <= 0xdfff) {
                    point = 0x10000 + ((point - 0xd800) << 10) + low - 0xdc00;
                    ++i;
                }
            }
            /* Unpaired UTF-16 units are preserved in the UTF-8 surrogate
             * extension, avoiding collisions between distinct CLR strings. */
            if (point < 0x80) string->text[used++] = (char)point;
            else if (point < 0x800) {
                string->text[used++] = (char)(0xc0 | (point >> 6));
                string->text[used++] = (char)(0x80 | (point & 63));
            } else if (point < 0x10000) {
                string->text[used++] = (char)(0xe0 | (point >> 12));
                string->text[used++] = (char)(0x80 | ((point >> 6) & 63));
                string->text[used++] = (char)(0x80 | (point & 63));
            } else {
                string->text[used++] = (char)(0xf0 | (point >> 18));
                string->text[used++] = (char)(0x80 | ((point >> 12) & 63));
                string->text[used++] = (char)(0x80 | ((point >> 6) & 63));
                string->text[used++] = (char)(0x80 | (point & 63));
            }
        }
        string->text[used] = 0;
        string->size = used;
        if (used >= 65536) return dn_fail(loader, XXDECOMPILER_LIMIT_REACHED);
        if (used > DN_METADATA_LIMIT - total || !dn_work(loader, used)) return dn_fail(loader, XXDECOMPILER_INVALID_IMAGE);
        total += used;
        position += length;
    }
    return 1;
}

static void xdi_net_destroy(xdi_net_program *program)
{
    size_t i, j;
    if (!program) return;
    if (program->methods)
        for (i = 0; i < program->method_count; ++i) {
            xdi_net_method *method = program->methods + i;
            free((char *)method->info.name);
            free((char *)method->info.signature);
            free((char *)method->info.selector);
            if (method->locals)
                for (j = 0; j < method->local_count; ++j) dn_type_free(method->locals + j);
            free(method->locals);
            free(method->exception_handlers);
            if (method->parameter_names)
                for (j = 0; j < method->signature.parameter_count; ++j) free(method->parameter_names[j]);
            if (method->parameter_defaults)
                for (j = 0; j < method->signature.parameter_count; ++j) free(method->parameter_defaults[j]);
            free(method->parameter_names);
            free(method->parameter_attributes);
            free(method->parameter_defaults);
            dn_signature_free(&method->signature);
        }
    if (program->types)
        for (i = 0; i < program->type_count; ++i) {
            free(program->types[i].name);
            free(program->types[i].default_member);
        }
    if (program->fields)
        for (i = 0; i < program->field_count; ++i) {
            free(program->fields[i].name);
            dn_type_free(&program->fields[i].type);
        }
    if (program->member_fields)
        for (i = 0; i < program->memberref_count; ++i) {
            free(program->member_fields[i].name);
            dn_type_free(&program->member_fields[i].type);
        }
    if (program->user_strings)
        for (i = 0; i < program->user_string_count; ++i) free(program->user_strings[i].text);
    if (program->properties)
        for (i = 0; i < program->property_count; ++i) {
            free(program->properties[i].name);
            dn_signature_free(&program->properties[i].signature);
        }
    free(program->methods);
    for (i = 0; i < program->generic_count; ++i) free(program->generic_names[i]);
    free(program->generic_names);
    free(program->memberref_map);
    free(program->types);
    free(program->fields);
    free(program->member_fields);
    free(program->user_strings);
    free(program->properties);
    free(program->assembly_name);
    free(program->data);
    free(program);
}

static xdi_net_program *xdi_net_create(const void *data, size_t size, xxdecompiler_status *status)
{
    dn_loader loader;
    xdi_net_program *program = NULL;
    xx_io_device *device = NULL;
    char *assembly_name = NULL;
    if (status) *status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!data || !size) return NULL;
    memset(&loader, 0, sizeof(loader));
    loader.status = XXDECOMPILER_OK;
    loader.work = DN_WORK_LIMIT;
    if (size > DN_IMAGE_LIMIT || size < 64) {
        loader.status = XXDECOMPILER_INVALID_IMAGE;
        goto done;
    }
    program = (xdi_net_program *)calloc(1, sizeof(*program));
    if (!program) {
        loader.status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    loader.program = program;
    loader.cli = &loader.inspection.cli;
    program->size = size;
    program->data = (uint8_t *)malloc(size);
    if (!program->data) {
        loader.status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    memcpy(program->data, data, size);
    device = xx_io_mem_open_ro(program->data, size);
    if (!device) {
        loader.status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    if (!xx_dotnet_inspect_analyze_from_device(&loader.inspection, device, 0, NULL)) {
        loader.status = XXDECOMPILER_INVALID_IMAGE;
        goto done;
    }
    if (!dn_validate_image(&loader) || !dn_validate_tables(&loader) || !dn_load_types(&loader) || !dn_member_owners(&loader, 4, 3, &loader.field_owners) ||
        !dn_member_owners(&loader, 6, 5, &loader.method_owners) || !dn_load_fields(&loader) || !dn_load_methods(&loader) || !dn_load_generics(&loader) || !dn_load_parameter_names(&loader) ||
        !dn_load_parameter_constants(&loader) || !dn_load_default_members(&loader) || !dn_load_properties(&loader) || !dn_load_user_strings(&loader)) {
        if (loader.status == XXDECOMPILER_OK) loader.status = XXDECOMPILER_INVALID_IMAGE;
        goto done;
    }
    assembly_name = xx_dotnet_inspect_net_assembly_name(&loader.inspection);
    if (!assembly_name) {
        loader.status = XXDECOMPILER_OUT_OF_MEMORY;
        goto done;
    }
    program->assembly_name = dn_copy(&loader, assembly_name, strlen(assembly_name));
    if (!program->assembly_name) goto done;
done:
    xx_mem_free(assembly_name);
    free(loader.type_visiting);
    free(loader.field_owners);
    free(loader.method_owners);
    free(loader.parameter_owners);
    free(loader.parameter_sequences);
    xx_dotnet_inspect_free(&loader.inspection);
    if (device) xx_io_close(device);
    if (loader.status != XXDECOMPILER_OK) {
        xdi_net_destroy(program);
        program = NULL;
    }
    if (status) *status = loader.status;
    return program;
}

static size_t xdi_net_find_method(const xdi_net_program *program, const char *selector)
{
    size_t i, fallback = SIZE_MAX;
    if (!program || !selector) return SIZE_MAX;
    for (i = 0; i < program->method_count; ++i)
        if (!strcmp(program->methods[i].info.selector, selector)) {
            if (program->methods[i].info.is_defined) return i;
            if (fallback == SIZE_MAX) fallback = i;
        }
    return fallback;
}
static size_t xdi_net_resolve_token(const xdi_net_program *program, uint32_t token)
{
    uint32_t rid = token & 0xffffff;
    size_t index;
    if (!program || !rid) return SIZE_MAX;
    if ((token >> 24) == 6) return rid <= program->method_def_count ? rid - 1 : SIZE_MAX;
    if ((token >> 24) != 10 || rid > program->memberref_count) return SIZE_MAX;
    index = program->memberref_map[rid - 1];
    if (index != SIZE_MAX && program->methods[index].local_reference) {
        size_t local = xdi_net_find_method(program, program->methods[index].info.selector);
        if (local != SIZE_MAX && program->methods[local].info.is_defined) return local;
    }
    return index;
}
static const char *xdi_net_type_name(const xdi_net_program *program, uint32_t token)
{
    size_t index;
    if (!program) return NULL;
    index = dn_type_index(program, token);
    return index != SIZE_MAX ? program->types[index].name : NULL;
}
static const char *xdi_net_user_string(const xdi_net_program *program, uint32_t token, size_t *size)
{
    size_t low = 0, high;
    uint32_t offset = token & 0xffffff;
    if (size) *size = 0;
    if (!program || (token >> 24) != 0x70 || !offset) return NULL;
    high = program->user_string_count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (program->user_strings[middle].offset < offset) low = middle + 1;
        else high = middle;
    }
    if (low >= program->user_string_count || program->user_strings[low].offset != offset) return NULL;
    if (size) *size = program->user_strings[low].size;
    return program->user_strings[low].text;
}

#endif

#if XXDECOMPILER_ENABLE_DOTNET
static xxdecompiler_type xdi_csharp_named(xxdecompiler_program *program, const char *canonical, bool generic)
{
    static const struct {
        const char *canonical, *source;
        xxdecompiler_type_kind kind;
    } primitives[] = {
        {"System.Void", "void", XXDECOMPILER_TYPE_VOID},   {"System.Boolean", "bool", XXDECOMPILER_TYPE_BOOL},    {"System.SByte", "sbyte", XXDECOMPILER_TYPE_I1},
        {"System.Byte", "byte", XXDECOMPILER_TYPE_U1},     {"System.Int16", "short", XXDECOMPILER_TYPE_I2},       {"System.UInt16", "ushort", XXDECOMPILER_TYPE_U2},
        {"System.Char", "char", XXDECOMPILER_TYPE_U2},     {"System.Int32", "int", XXDECOMPILER_TYPE_I4},         {"System.UInt32", "uint", XXDECOMPILER_TYPE_U4},
        {"System.Int64", "long", XXDECOMPILER_TYPE_I8},    {"System.UInt64", "ulong", XXDECOMPILER_TYPE_U8},      {"System.Single", "float", XXDECOMPILER_TYPE_F4},
        {"System.Double", "double", XXDECOMPILER_TYPE_F8}, {"System.String", "string", XXDECOMPILER_TYPE_STRING}, {"System.Object", "object", XXDECOMPILER_TYPE_OBJECT}};
    xxdecompiler_type result = {XXDECOMPILER_TYPE_OBJECT, NULL};
    size_t i, length;
    char *name;
    if (!canonical) {
        program->status = XXDECOMPILER_INVALID_IMAGE;
        result.kind = XXDECOMPILER_TYPE_UNSUPPORTED;
        return result;
    }
    for (i = 0; i < sizeof(primitives) / sizeof(primitives[0]); ++i)
        if (!strcmp(canonical, primitives[i].canonical)) {
            result.kind = primitives[i].kind;
            result.name = primitives[i].source;
            return result;
        }
    length = strlen(canonical);
    if (length >= 2 && canonical[length - 2] == '[' && canonical[length - 1] == ']') {
        char *element_name = xdi_copy(program, canonical, length - 2);
        xxdecompiler_type element;
        if (!element_name) return result;
        element = xdi_csharp_named(program, element_name, generic);
        if (!element.name) return result;
        name = (char *)xdi_allocate(program, strlen(element.name) + 3, 1);
        if (!name) return result;
        (void)snprintf(name, strlen(element.name) + 3, "%s[]", element.name);
        result.name = name;
        result.kind = element.kind == XXDECOMPILER_TYPE_UNSUPPORTED ? XXDECOMPILER_TYPE_UNSUPPORTED : XXDECOMPILER_TYPE_ARRAY;
        return result;
    }
    name = xdi_copy(program, canonical, length);
    if (!name) return result;
    for (i = 0; i < length; ++i)
        if (name[i] == '+') name[i] = '.';
    result.name = name;
    if (strpbrk(canonical, generic ? "`!&*" : "`!&*<[") || !strcmp(canonical, "methodptr") || !strcmp(canonical, "System.TypedReference") || !strcmp(canonical, "System.IntPtr") ||
        !strcmp(canonical, "System.UIntPtr"))
        result.kind = XXDECOMPILER_TYPE_UNSUPPORTED;
    return result;
}

static bool xdi_generic_number(const char **at, unsigned *n)
{
    const char *p = *at;
    *n = 0;
    while (*p >= '0' && *p <= '9') {
        *n = 10 * *n + (unsigned)(*p++ - '0');
        if (*n > DN_ARGUMENT_LIMIT) return false;
    }
    if (p == *at) return false;
    *at = p;
    return true;
}

/* CLI metadata stores arity in the type name and arguments in the
 * signature. Preserve nested argument boundaries while replacing only
 * placeholders in this declaration's lexical scope. */
static xxdecompiler_type xdi_csharp_render(xxdecompiler_program *program, const char *name, const xdi_net_class *owner,
                                          const xdi_net_method *method)
{
    xxdecompiler_type result = {XXDECOMPILER_TYPE_UNSUPPORTED, name};
    const char *p = name;
    unsigned depth = 0, remaining[DN_DEPTH_LIMIT];
    xdc_buffer out;
    if (!name || !strpbrk(name, "!`")) return xdi_csharp_named(program, name, false);
    xdc_buffer_init(&out, DN_SIGNATURE_LIMIT);
    while (*p && !out.status) {
        char ch = *p++;
        unsigned number;
        if (ch == '!') {
            const bool local = *p == '!';
            if (local) ++p;
            const xdi_net_generics *g = local ? (method ? &method->generics : NULL) : (owner ? &owner->generics : NULL);
            if (!g || !xdi_generic_number(&p, &number) || number >= g->count || !*g->names[number]) goto done;
            xdc_append(&out, g->names[number]);
        } else if (ch == '`') {
            if (!xdi_generic_number(&p, &number) || !number || depth >= DN_DEPTH_LIMIT) goto done;
            xdc_append(&out, "<");
            if (*p == '<') {
                remaining[depth++] = number;
                ++p;
            } else {
                if (*p || !owner || number != owner->generics.count) goto done;
                for (unsigned j = 0; j < number; ++j) xdc_printf(&out, "%s%s", j ? "," : "", owner->generics.names[j]);
                xdc_append(&out, ">");
            }
        } else {
            if (ch == '<') goto done;
            if (ch == ',' && (!depth || remaining[depth - 1]-- <= 1)) goto done;
            if (ch == '>' && (!depth || remaining[--depth] != 1)) goto done;
            xdc_append_n(&out, &ch, 1);
        }
    }
    if (!depth && !out.status && out.data) result = xdi_csharp_named(program, out.data, true);
done:
    xdc_buffer_free(&out);
    return result;
}

static xxdecompiler_type xdi_csharp_type(xxdecompiler_program *program, const xdi_net_type *native, uint32_t owner_token,
                                        const xdi_net_method *method, bool parameter)
{
    size_t index = dn_type_index(program->net, native->token), scope = dn_type_index(program->net, owner_token);
    const xdi_net_class *owner = scope == SIZE_MAX ? NULL : program->net->types + scope;
    const char *name = native->name;
    bool indirect = native->element_type == 0x10;
    if (indirect && parameter && name && *name) name = xdi_copy(program, name, strlen(name) - 1);
    xxdecompiler_type type = xdi_csharp_render(program, name, owner, method);
    if (!native->supported || (indirect && !parameter)) type.kind = XXDECOMPILER_TYPE_UNSUPPORTED;
    if (index != SIZE_MAX && type.kind != XXDECOMPILER_TYPE_UNSUPPORTED) {
        xxdecompiler_type_kind kind = program->net_types[index].type.kind;
        uint8_t element = indirect ? native->array_element_type : native->element_type;
        if (element == 0x11 && (kind == XXDECOMPILER_TYPE_ENUM_I4 || kind == XXDECOMPILER_TYPE_ENUM_I8)) type.kind = kind;
        else if (element != 0x15 && element != 0x1d && kind == XXDECOMPILER_TYPE_UNSUPPORTED) type.kind = kind;
    }
    return type;
}

static bool xdi_net_base_member(const xdi_net_program *net, const xdi_net_method *caller, const xdi_net_method *target)
{
    size_t owner = dn_type_index(net, caller->owner_token), depth = 0;
    if (!caller->signature.has_this || !target->signature.has_this || !target->owner_token ||
        (target->info.is_defined && ((target->info.flags & 7) == 1 || (target->info.flags & 0x400)))) return false;
    while (owner < net->type_def_count && depth++ < DN_DEPTH_LIMIT) {
        uint32_t parent = net->types[owner].extends_token, position;
        const xdi_net_class *intermediate;
        if (parent == target->owner_token) return true;
        owner = dn_type_index(net, parent);
        if (owner >= net->type_def_count) break;
        intermediate = &net->types[owner];
        /* base.M must not bind to a different member on the way to an
           ancestor. Decline uncertain dispatch or reordered MethodPtr rows. */
        if (intermediate->has_method_impl) return false;
        for (position = intermediate->method_begin; position < intermediate->method_end; ++position) {
            const xdi_net_method *method = &net->methods[position - 1];
            if (method->owner_token != parent || !strcmp(method->info.name, target->info.name)) return false;
        }
    }
    return false;
}
static bool xdi_resolve_net(void *opaque, xxdecompiler_symbol_kind kind, uint32_t token, xxdecompiler_symbol *symbol)
{
    const xdi_view *caller = (const xdi_view *)opaque;
    const xxdecompiler_program *program = caller ? caller->program : NULL;
    uint32_t rid = token & 0xffffff;
    size_t index;
    if (symbol) memset(symbol, 0, sizeof(*symbol));
    if (!symbol || !program || !program->net || !rid) return false;
    switch (kind) {
        case XXDECOMPILER_SYMBOL_TYPE:
            index = dn_type_index(program->net, token);
            if (index == SIZE_MAX) return false;
            *symbol = program->net_types[index];
            return true;
        case XXDECOMPILER_SYMBOL_METHOD:
            index = xdi_net_resolve_token(program->net, token);
            if (index == SIZE_MAX || index >= program->count) return false;
            *symbol = program->views[index].symbol;
            if (xdi_net_base_member(program->net, &program->net->methods[caller - program->views], &program->net->methods[index]))
                symbol->flags |= XXDECOMPILER_SYMBOL_BASE_MEMBER;
            return true;
        case XXDECOMPILER_SYMBOL_FIELD:
            if ((token >> 24) == 4 && rid <= program->net->field_count) {
                *symbol = program->net_fields[rid - 1];
                return true;
            }
            if ((token >> 24) == 10 && rid <= program->net->memberref_count && program->net->member_fields[rid - 1].name) {
                *symbol = program->net_member_fields[rid - 1];
                return true;
            }
            return false;
        case XXDECOMPILER_SYMBOL_STRING:
            symbol->text = xdi_net_user_string(program->net, token, &symbol->text_size);
            symbol->type.kind = XXDECOMPILER_TYPE_STRING;
            symbol->type.name = "string";
            return symbol->text != NULL;
        default: return false;
    }
}

static const char *xdi_net_owner(xxdecompiler_program *program, uint32_t token)
{
    size_t index = dn_type_index(program->net, token);
    return index != SIZE_MAX ? program->net_types[index].type.name : "<external-module>";
}

/* NewSlot alone does not mean C# new. Only name a hidden member when
 * an accessible declaration with the same signature is visible locally.
 * Bound this optional lookup across the entire image. */
static bool xdi_net_hides_method(const xdi_net_program *net, size_t owner, const xdi_net_method *method, size_t *work)
{
    size_t cost = strlen(method->info.selector) + 1;
    for (unsigned depth = 0; owner < net->type_def_count && depth < DN_DEPTH_LIMIT; ++depth) {
        uint32_t parent = net->types[owner].extends_token;
        owner = dn_type_index(net, parent);
        if (owner >= net->type_def_count) break;
        const xdi_net_class *base = net->types + owner;
        for (uint32_t pos = base->method_begin; pos < base->method_end; ++pos) {
            if (*work < cost || !pos || pos > net->method_def_count) return false;
            *work -= cost;
            const xdi_net_method *other = net->methods + pos - 1;
            if (other->owner_token == parent && (other->info.flags & 7) > 1 && other->signature.supported
                && !strcmp(other->info.name, method->info.name) && !strcmp(other->info.signature, method->info.signature))
                return true;
        }
    }
    return false;
}

/* A MemberRef on a TypeSpec uses the owner's actual arguments, even
 * when its own signature still says !0. Split at the outer level only. */
static bool xdi_csharp_arguments(xxdecompiler_program *program, xdi_net_generics *g, const char *name)
{
    const char *first = strchr(name, '<');
    if (!first) return true;
    ++first;
    size_t count = 1;
    unsigned depth = 0;
    for (const char *p = first; *p; ++p) {
        if (*p == '<') ++depth;
        else if (*p == '>' && !depth) break;
        else if (*p == '>') --depth;
        else if (*p == ',' && !depth) ++count;
    }
    if (count > DN_ARGUMENT_LIMIT) return true;
    g->names = (char **)xdi_allocate(program, count, sizeof(char *));
    if (!g->names) return false;
    depth = 0;
    for (const char *p = first; *p; ++p) {
        if ((*p == ',' || *p == '>') && !depth) {
            g->names[g->count] = xdi_copy(program, first, (size_t)(p - first));
            if (!g->names[g->count++]) return false;
            if (*p == '>') break;
            first = p + 1;
        } else if (*p == '<') ++depth;
        else if (*p == '>') --depth;
    }
    return true;
}

static bool xdi_build_net_views(xxdecompiler_program *program)
{
    xdi_net_program *native = program->net;
    size_t hiding_work = DN_WORK_LIMIT;
    size_t i, j;
    program->count = native->method_count;
    program->views = (xdi_view *)xdi_allocate(program, program->count, sizeof(*program->views));
    program->net_types = (xxdecompiler_symbol *)xdi_allocate(program, native->type_count, sizeof(*program->net_types));
    program->net_fields = (xxdecompiler_symbol *)xdi_allocate(program, native->field_count, sizeof(*program->net_fields));
    program->net_member_fields = (xxdecompiler_symbol *)xdi_allocate(program, native->memberref_count, sizeof(*program->net_member_fields));
    if (program->status != XXDECOMPILER_OK) return false;
    for (i = 0; i < native->type_count; ++i) {
        const char *parent = xdi_net_type_name(native, native->types[i].extends_token);
        xdi_net_class *owner = native->types + i;
        size_t base = dn_type_index(native, owner->generic_definition);
        program->net_types[i].type = xdi_csharp_render(program, owner->name, base == SIZE_MAX ? owner : native->types + base, NULL);
        if (program->status != XXDECOMPILER_OK) return false;
        if (base != SIZE_MAX && program->net_types[i].type.kind == XXDECOMPILER_TYPE_OBJECT &&
            !xdi_csharp_arguments(program, &owner->generics, program->net_types[i].type.name)) return false;
        if (parent && !strcmp(parent, "System.Enum")) {
            /* The enum storage field determines the evaluation stack width. */
            program->net_types[i].type.kind = XXDECOMPILER_TYPE_UNSUPPORTED;
            for (uint32_t pos = owner->field_begin; pos < owner->field_end && pos && pos <= native->field_count; ++pos) {
                const xdi_net_field *field = native->fields + pos - 1;
                if (field->owner_token != owner->token || (field->flags & 0x10) || strcmp(field->name, "value__")) continue;
                if (field->type.element_type >= 4 && field->type.element_type <= 0x0b)
                    program->net_types[i].type.kind = field->type.element_type < 0x0a ? XXDECOMPILER_TYPE_ENUM_I4 : XXDECOMPILER_TYPE_ENUM_I8;
                break;
            }
        }
        program->net_types[i].name = program->net_types[i].type.name;
    }
    for (i = 0; i < native->field_count + native->memberref_count && program->status == XXDECOMPILER_OK; ++i) {
        bool defined = i < native->field_count;
        xdi_net_field *field = defined ? native->fields + i : native->member_fields + (i - native->field_count);
        xxdecompiler_symbol *symbol = defined ? program->net_fields + i : program->net_member_fields + (i - native->field_count);
        if (!field->name) continue;
        symbol->owner = xdi_net_owner(program, field->owner_token);
        symbol->name = field->name;
        symbol->type = xdi_csharp_type(program, &field->type, field->owner_token, NULL, false);
        symbol->flags = (field->flags & 0x10) ? XXDECOMPILER_METHOD_STATIC : 0;
        if (symbol->type.kind == XXDECOMPILER_TYPE_UNSUPPORTED) symbol->flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
    }
    for (i = 0; i < native->method_count && program->status == XXDECOMPILER_OK; ++i) {
        xdi_net_method *method = native->methods + i;
        xdi_view *view = program->views + i;
        size_t owner_index = dn_type_index(native, method->owner_token);
        xxdecompiler_parameter *parameters;
        xxdecompiler_parameter_metadata *metadata;
        xxdecompiler_type *types, *locals;
        view->method.language = XXDECOMPILER_CSHARP;
        view->method.owner = xdi_net_owner(program, method->owner_token);
        view->method.name = method->info.name;
        view->method.selector = method->info.selector;
        view->method.generic_parameter_count = method->generics.count;
        view->method.generic_parameters = (const char *const *)method->generics.names;
        view->method.return_type = xdi_csharp_type(program, &method->signature.return_type, method->owner_token, method, false);
        view->method.parameter_count = method->signature.parameter_count;
        view->method.local_count = method->local_count;
        parameters = (xxdecompiler_parameter *)xdi_allocate(program, method->signature.parameter_count, sizeof(*parameters));
        metadata = (xxdecompiler_parameter_metadata *)xdi_allocate(program, method->signature.parameter_count, sizeof(*metadata));
        types = (xxdecompiler_type *)xdi_allocate(program, method->signature.parameter_count, sizeof(*types));
        locals = (xxdecompiler_type *)xdi_allocate(program, method->local_count, sizeof(*locals));
        if (program->status != XXDECOMPILER_OK) break;
        view->method.parameters = parameters;
        view->method.parameter_metadata = metadata;
        view->method.locals = locals;
        for (j = 0; j < method->signature.parameter_count; ++j) {
            parameters[j].type = types[j] = xdi_csharp_type(program, method->signature.parameters + j, method->owner_token, method, true);
            parameters[j].name =
                method->parameter_names && method->parameter_names[j] && *method->parameter_names[j] ? method->parameter_names[j] : xdi_argument_name(program, j);
            if (method->parameter_attributes) {
                metadata[j].attributes = method->parameter_attributes[j];
                metadata[j].default_literal = method->parameter_defaults[j];
            }
            if (method->signature.parameters[j].element_type == 0x10) metadata[j].attributes |= XXDECOMPILER_PARAMETER_BYREF;
        }
        /* Long or duplicate metadata names must not truncate CIL expression
         * slots, collide with generated locals, or change parameter binding. */
        for (j = 0; j < method->signature.parameter_count; ++j) {
            char *identifier = xdc_identifier(parameters[j].name, XXDECOMPILER_CSHARP);
            size_t k;
            bool valid = identifier && strlen(identifier) < 64;
            for (k = 0; valid && k < j; ++k) {
                char *previous = xdc_identifier(parameters[k].name, XXDECOMPILER_CSHARP);
                if (!previous || !strcmp(identifier, previous)) valid = false;
                free(previous);
            }
            free(identifier);
            if (!valid) {
                for (k = 0; k < method->signature.parameter_count; ++k) parameters[k].name = xdi_argument_name(program, k);
                break;
            }
        }
        for (j = 0; j < method->local_count; ++j) locals[j] = xdi_csharp_type(program, method->locals + j, method->owner_token, method, false);
        view->method.code = method->code;
        if (method->code) view->method.address = (uint64_t)(method->code - native->data);
        view->method.code_size = method->info.code_size;
        view->method.max_stack = method->info.max_stack;
        view->method.exception_handlers = method->exception_handlers;
        view->method.exception_handler_count = method->exception_handler_count;
        view->method.flags |= XXDECOMPILER_METHOD_NAMED_PARAMETERS;
        if (method->info.is_defined) {
            view->method.flags |= (method->info.flags & 7u) << XXDECOMPILER_METHOD_ACCESS_SHIFT;
            if (method->signature.has_this && (method->info.flags & 0x40)) {
                view->method.flags |= XXDECOMPILER_METHOD_VIRTUAL;
                if (method->info.flags & 0x100) view->method.flags |= XXDECOMPILER_METHOD_NEW_SLOT;
                if (method->info.flags & 0x20) view->method.flags |= XXDECOMPILER_METHOD_FINAL;
            }
            if (method->signature.has_this && method->signature.supported && method->info.name[0] != '.'
                && (!(method->info.flags & 0x40) || (method->info.flags & 0x100))
                && xdi_net_hides_method(native, owner_index, method, &hiding_work))
                view->method.flags |= XXDECOMPILER_METHOD_HIDES_BASE;
            if (method->info.flags & 0x400) view->method.flags |= XXDECOMPILER_METHOD_ABSTRACT;
            /* PInvokeImpl or a native MethodImpl code type. */
            if ((method->info.flags & 0x2000) || (method->info.impl_flags & 3) == 1) view->method.flags |= XXDECOMPILER_METHOD_NATIVE;
        } else view->method.flags |= XXDECOMPILER_METHOD_REFERENCE;
        if (!method->signature.has_this) view->method.flags |= XXDECOMPILER_METHOD_STATIC;
        if (method->info.init_locals) view->method.flags |= XXDECOMPILER_METHOD_INIT_LOCALS;
        if (method->info.has_exception_handlers) view->method.flags |= XXDECOMPILER_METHOD_EXCEPTION_HANDLERS;
        if (!strcmp(method->info.name, ".ctor") || !strcmp(method->info.name, ".cctor")) view->method.flags |= XXDECOMPILER_METHOD_CONSTRUCTOR;
        if (!method->info.is_executable || view->method.return_type.kind == XXDECOMPILER_TYPE_UNSUPPORTED) view->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        for (j = 0; j < method->signature.parameter_count; ++j)
            if (types[j].kind == XXDECOMPILER_TYPE_UNSUPPORTED) view->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        for (j = 0; j < method->local_count; ++j)
            if (locals[j].kind == XXDECOMPILER_TYPE_UNSUPPORTED) view->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        view->method.resolve = xdi_resolve_net;
        view->program = program;
        view->method.resolve_context = view;
        view->symbol.owner = view->method.owner;
        view->symbol.name = view->method.name;
        view->symbol.type = view->method.return_type;
        view->symbol.parameters = types;
        view->symbol.parameter_metadata = metadata;
        view->symbol.parameter_count = method->signature.parameter_count;
        view->symbol.flags = view->method.flags & (XXDECOMPILER_METHOD_STATIC | XXDECOMPILER_METHOD_CONSTRUCTOR);
        if (method->signature.generic_count != method->generics.count || !method->signature.supported ||
            owner_index == SIZE_MAX || program->net_types[owner_index].type.kind == XXDECOMPILER_TYPE_UNSUPPORTED)
            view->symbol.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        if (view->symbol.flags & XXDECOMPILER_METHOD_UNSUPPORTED) view->method.flags |= XXDECOMPILER_METHOD_UNSUPPORTED;
        if (method->info.is_defined) {
            view->symbol.flags |= XXDECOMPILER_SYMBOL_DISPATCH_KNOWN;
            if (method->info.flags & 0x40) view->symbol.flags |= XXDECOMPILER_SYMBOL_VIRTUAL;
            if (method->info.flags & 0x20) view->symbol.flags |= XXDECOMPILER_SYMBOL_FINAL;
            if (method->property_token) {
                const xdi_net_property *property = native->properties + (method->property_token & 0xffffff) - 1;
                if (property->signature.supported && !strchr(property->name, '.') && (!property->signature.parameter_count || dn_property_is_indexer(native, property))) {
                    view->symbol.property_name = property->name;
                    view->symbol.flags |= method->property_semantics == 2 ? XXDECOMPILER_SYMBOL_PROPERTY_GET : XXDECOMPILER_SYMBOL_PROPERTY_SET;
                    if (property->signature.parameter_count) view->symbol.flags |= XXDECOMPILER_SYMBOL_INDEXER;
                }
            }
        } else if (owner_index != SIZE_MAX && native->types[owner_index].generic_definition && method->signature.has_this &&
                   !method->signature.parameter_count && method->signature.return_type.element_type == 8 && !strcmp(method->info.name, "get_Count")) {
            size_t base = dn_type_index(native, native->types[owner_index].generic_definition);
            if (base != SIZE_MAX && native->types[base].is_collections_reference) {
                const char *collection = native->types[base].name;
                if (!strcmp(collection, "System.Collections.Generic.List`1") || !strcmp(collection, "System.Collections.Generic.Dictionary`2") ||
                    !strcmp(collection, "System.Collections.Generic.ICollection`1") || !strcmp(collection, "System.Collections.Generic.IReadOnlyCollection`1")) {
                    view->symbol.property_name = "Count";
                    view->symbol.flags |= XXDECOMPILER_SYMBOL_PROPERTY_GET | XXDECOMPILER_SYMBOL_FRAMEWORK_PROPERTY;
                }
            }
        } else if (owner_index != SIZE_MAX && native->types[owner_index].is_framework_reference && !strcmp(method->info.type_name, "System.Exception") &&
                   !strcmp(method->info.name, "get_Message") && method->signature.has_this && !method->signature.parameter_count &&
                   method->signature.return_type.element_type == 0x0e) {
            /* Known framework API, not a name-based convention for arbitrary
             * get_* members: external MemberRefs have no Property table. */
            view->symbol.property_name = "Message";
            view->symbol.flags |= XXDECOMPILER_SYMBOL_PROPERTY_GET;
        } else if (owner_index != SIZE_MAX && native->types[owner_index].has_xml_reader_contract && !strcmp(method->info.type_name, "System.Xml.XmlReader") &&
                   !strcmp(method->info.name, "get_IsEmptyElement") && method->signature.supported && method->signature.has_this && !method->signature.explicit_this &&
                   !method->signature.generic && !method->signature.vararg && !method->signature.parameter_count && method->signature.return_type.element_type == 0x02) {
            /* XmlReader.IsEmptyElement is an abstract virtual bool getter.
             * Marking it virtual retains rejection of nonvirtual CIL calls;
             * ordinary DEFAULT syntax still renders its accessor method. */
            view->symbol.property_name = "IsEmptyElement";
            view->symbol.flags |= XXDECOMPILER_SYMBOL_PROPERTY_GET | XXDECOMPILER_SYMBOL_DISPATCH_KNOWN | XXDECOMPILER_SYMBOL_VIRTUAL;
        }
    }
    return program->status == XXDECOMPILER_OK;
}
#endif

void xxdecompiler_close(xxdecompiler_program *program)
{
    size_t i;
    if (!program) return;
    if (program->external.context) program->external.destroy(program->external.context);
    for (i = 0; i < program->allocation_count; ++i) free(program->allocations[i]);
    free(program->allocations);
#if XXDECOMPILER_ENABLE_DEX
    xdi_dex_destroy(program->dex);
#endif
#if XXDECOMPILER_ENABLE_DOTNET
    xdi_net_destroy(program->net);
#endif
    free(program);
}

xxdecompiler_program *xxdecompiler_open_file(const char *path, xxdecompiler_status *status)
{
    xx_io_device *file;
    int64_t length;
    uint8_t *bytes = NULL;
    xxdecompiler_program *program;
    if (status) *status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!path) return NULL;
    file = xx_io_file_open(path, "rb");
    if (!file) {
        if (status) *status = XXDECOMPILER_IO_ERROR;
        return NULL;
    }
    length = xx_io_total_size(file);
    if (length < 4 || (uint64_t)length > (uint64_t)256 * 1024 * 1024) {
        xx_io_close(file);
        if (status) *status = length < 4 ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    bytes = (uint8_t *)malloc((size_t)length);
    if (!bytes) {
        xx_io_close(file);
        if (status) *status = XXDECOMPILER_OUT_OF_MEMORY;
        return NULL;
    }
    if (!xx_io_read_at(file, 0, bytes, (size_t)length)) {
        free(bytes);
        xx_io_close(file);
        if (status) *status = XXDECOMPILER_IO_ERROR;
        return NULL;
    }
    xx_io_close(file);
    program = xxdecompiler_open_memory(bytes,(size_t)length,NULL,status);
    free(bytes);
    return program;
}

xxdecompiler_program *xxdecompiler_open_memory(const uint8_t *bytes, size_t size, const xxdecompiler_open_options *options,
                                               xxdecompiler_status *status)
{
    if (status)
        *status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!bytes || (options && (options->struct_size != sizeof(*options) || options->version != 1)))
        return NULL;
    if (size < 4 || size > 256u * 1024u * 1024u)
    {
        if (status)
            *status = size < 4 ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    xxdecompiler_program *program = (xxdecompiler_program *)calloc(1, sizeof(*program));
    if (!program)
    {
        if (status)
            *status = XXDECOMPILER_OUT_OF_MEMORY;
        return NULL;
    }
    program->status = XXDECOMPILER_UNSUPPORTED;
#if XXDECOMPILER_ENABLE_DEX
    if (!memcmp(bytes, "dex\n", 4) || !memcmp(bytes, "PK\003\004", 4)) {
        program->dex = (xdi_dex_program *)calloc(1, sizeof(*program->dex));
        program->status = program->dex ? XXDECOMPILER_OK : XXDECOMPILER_OUT_OF_MEMORY;
        if (program->dex && !memcmp(bytes, "dex\n", 4)) program->status = xdi_dex_append(program->dex, bytes, size, "classes.dex");
        else if (program->dex) {
            xx_io_device *device = xx_io_mem_open_ro(bytes, size);
            xx_apk apk;
            size_t i, count, total = 0;
            if (!device) program->status = XXDECOMPILER_OUT_OF_MEMORY;
            else {
                xx_apk_init(&apk, device, 0);
                if (!xx_apk_analyze_dex(&apk, NULL) || !(count = xx_apk_get_dex_count(&apk)) || count > 128 || strcmp(xx_apk_get_dex_name(&apk, 0), "classes.dex"))
                    program->status = XXDECOMPILER_INVALID_IMAGE;
                else
                    for (i = 0; i < count && program->status == XXDECOMPILER_OK; ++i) {
                        uint8_t *dex_bytes = NULL;
                        size_t dex_size = 0;
                        if (!xx_apk_read_dex(&apk, i, (size_t)256 * 1024 * 1024 - total, &dex_bytes, &dex_size, NULL)) program->status = XXDECOMPILER_INVALID_IMAGE;
                        else {
                            total += dex_size;
                            program->status = xdi_dex_append(program->dex, dex_bytes, dex_size, xx_apk_get_dex_name(&apk, i));
                        }
                        xx_mem_free(dex_bytes);
                    }
                xx_apk_destroy(&apk);
                xx_io_close(device);
            }
        }
        if (program->status == XXDECOMPILER_OK && !xdi_build_dex_views(program, bytes[0] == 'd') && program->status == XXDECOMPILER_OK) program->status = XXDECOMPILER_INVALID_IMAGE;
    }
#endif
#if XXDECOMPILER_ENABLE_DOTNET
    if (bytes[0] == 'M' && bytes[1] == 'Z') {
        program->net = xdi_net_create(bytes, size, &program->status);
        if (program->net && !xdi_build_net_views(program) && program->status == XXDECOMPILER_OK) program->status = XXDECOMPILER_INVALID_IMAGE;
    }
#endif
#if XXDECOMPILER_ENABLE_JAVA
    if (!memcmp(bytes, "\xca\xfe\xba\xbe", 4)) program->status = xdc_open_jvm(bytes, size, &program->external);
#endif
#if XXDECOMPILER_ENABLE_SCRIPTS
    if (!memcmp(bytes, "\033Lua", 4)) xdi_open_module(program, bytes, size, xdi_read_lua);
#endif
#if XXDECOMPILER_ENABLE_MACHINES
    if (!memcmp(bytes, "\0asm", 4)) xdi_open_module(program, bytes, size, xdi_read_wasm);
    if (size >= 20 && !memcmp(bytes, "\177ELF", 4) &&
        ((bytes[5] == 1 && bytes[18] == 247 && !bytes[19]) || (bytes[5] == 2 && !bytes[18] && bytes[19] == 247)))
        xdi_open_module(program, bytes, size, xdi_read_ebpf);
#endif
#if XXDECOMPILER_ENABLE_PYTHON
    if (bytes[2] == '\r' && bytes[3] == '\n' && memcmp(bytes, "MZ", 2) && memcmp(bytes, "dex\n", 4) && memcmp(bytes, "PK\003\004", 4) &&
        memcmp(bytes, "\xca\xfe\xba\xbe", 4))
        program->status = options && options->python_unit_input ? xdc_open_python_units(bytes, size, &program->external) : xdc_open_python(bytes, size, &program->external);
#endif
    if (status) *status = program->status;
    if (program->status != XXDECOMPILER_OK) {
        xxdecompiler_close(program);
        return NULL;
    }
    return program;
}

size_t xxdecompiler_method_count(const xxdecompiler_program *program)
{
    return !program ? 0 : program->external.context ? program->external.method_count(program->external.context) : program->count;
}
const xxdecompiler_method *xxdecompiler_method_at(const xxdecompiler_program *program, size_t index)
{
    if (program && program->external.context) return program->external.method_at(program->external.context, index);
    return program && index < program->count ? &program->views[index].method : NULL;
}
size_t xxdecompiler_find_method(const xxdecompiler_program *program, const char *selector)
{
    size_t i, fallback = SIZE_MAX;
    if (!program || !selector) return SIZE_MAX;
    if (program->external.context) return program->external.find_method(program->external.context, selector);
    if (selector[0] == '#') {
        char *end;
        unsigned long long index;
        if (selector[1] < '0' || selector[1] > '9') return SIZE_MAX;
        index = strtoull(selector + 1, &end, 10);
        return !*end && index < program->count ? (size_t)index : SIZE_MAX;
    }
#if XXDECOMPILER_ENABLE_DOTNET
    if (program->net) {
        if (!strcmp(selector, "entry")) return xdi_net_resolve_token(program->net, program->net->entry_point_token);
        if (selector[0] == '0' && (selector[1] == 'x' || selector[1] == 'X')) {
            char *end;
            unsigned long long token = strtoull(selector + 2, &end, 16);
            if (selector[2] && !*end && token <= UINT32_MAX) return xdi_net_resolve_token(program->net, (uint32_t)token);
            return SIZE_MAX;
        }
    }
#endif
    for (i = 0; i < program->count; ++i)
        if (!strcmp(program->views[i].method.selector, selector)) {
            if (program->views[i].method.code) return i;
            if (fallback == SIZE_MAX) fallback = i;
        }
    return fallback;
}

#if XXDECOMPILER_ENABLE_DOTNET
static const char *xdi_net_access_name(unsigned access)
{
    static const char *const names[] = {NULL, "private", "private protected", "internal", "protected", "protected internal", "public"};
    return access < sizeof(names) / sizeof(names[0]) ? names[access] : NULL;
}
static unsigned xdi_net_access_set(unsigned access)
{
    static const unsigned sets[] = {0, 1, 3, 7, 11, 15, 31};
    return access < sizeof(sets) / sizeof(sets[0]) ? sets[access] : 0;
}

/* Match only the complete compiler-generated load/store sequence. */
static uint32_t xdi_net_auto_field(const xdi_net_method *method, bool instance, bool store)
{
    const uint8_t *code = method->code;
    if (!code || method->info.has_exception_handlers || method->info.code_size != 6u + instance + store) return 0;
    if (instance && *code++ != 0x02) return 0; /* ldarg.0 (this) */
    if (store && *code++ != (instance ? 0x03 : 0x02)) return 0;
    if (*code++ != (instance ? (store ? 0x7d : 0x7b) : (store ? 0x80 : 0x7e)) || code[4] != 0x2a) return 0;
    return xdi_net_u32(code);
}
static bool xdi_net_auto_property(const xdi_net_program *program, const xdi_net_property *property, const xdi_net_method *getter,
                                  const xdi_net_method *setter, unsigned access, const xxdecompiler_options *limits, xdc_buffer *output)
{
    const xdi_net_field *field;
    const char *keyword = "set";
    bool instance = property->signature.has_this != 0;
    uint32_t token, rid;
    size_t length;
    unsigned get_access, set_access;
    if (!getter || property->signature.parameter_count || limits->max_instructions < 2u + instance + (setter != NULL)) return false;
    token = xdi_net_auto_field(getter, instance, false);
    rid = token & 0xffffff;
    if ((token >> 24) != 4 || !rid || rid > program->field_count || (setter && token != xdi_net_auto_field(setter, instance, true))) return false;
    field = program->fields + rid - 1;
    length = strlen(property->name);
    if (field->owner_token != property->owner_token || (field->flags & 7) != 1 || !!(field->flags & 0x10) == instance ||
        !dn_same_type(&field->type, &property->signature.return_type) || !field->name || field->name[0] != '<' ||
        strncmp(field->name + 1, property->name, length) || strcmp(field->name + length + 1, ">k__BackingField")) return false;
    if (setter && setter->signature.return_type.element_type != 1) {
        size_t modifier = dn_type_index(program, setter->signature.return_type.required_modifier);
        if (modifier == SIZE_MAX || !program->types[modifier].name ||
            strcmp(program->types[modifier].name, "System.Runtime.CompilerServices.IsExternalInit")) return false;
        keyword = "init";
    }
    get_access = getter->info.flags & 7;
    xdc_append(output, " { ");
    if (get_access != access) xdc_printf(output, "%s ", xdi_net_access_name(get_access));
    xdc_append(output, "get; ");
    if (setter) {
        set_access = setter->info.flags & 7;
        if (set_access != access) xdc_printf(output, "%s ", xdi_net_access_name(set_access));
        xdc_printf(output, "%s; ", keyword);
    }
    xdc_append(output, "}\n");
    return true;
}

static xxdecompiler_status xdi_net_append_accessor(const xxdecompiler_program *program, size_t index, const char *keyword, unsigned property_access,
                                                   const xxdecompiler_options *options, xdc_buffer *output, xxdecompiler_result *result)
{
    xxdecompiler_result body = {0};
    xxdecompiler_method accessor = program->views[index].method;
    const xxdecompiler_method *method = &accessor;
    const xdi_net_property *property = program->net->properties + (program->net->methods[index].property_token & 0xffffff) - 1;
    const xxdecompiler_method *declaration = &program->views[property->getter != SIZE_MAX ? property->getter : property->setter].method;
    xxdecompiler_parameter *parameters = NULL;
    unsigned access = program->net->methods[index].info.flags & 7;
    const char *begin, *end, *line;
    xxdecompiler_status status;
    if (!method->code || !method->code_size) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "property %s accessor has no bytecode body", keyword);
    if (options && options->syntax == XXDECOMPILER_SYNTAX_ILSPY && method->parameter_count) {
        size_t i;
        parameters = (xxdecompiler_parameter *)malloc(method->parameter_count * sizeof(*parameters));
        if (!parameters) return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "allocating property parameter bindings");
        memcpy(parameters, method->parameters, method->parameter_count * sizeof(*parameters));
        for (i = 0; i < property->signature.parameter_count; ++i) parameters[i].name = declaration->parameters[i].name;
        if (!strcmp(keyword, "set")) parameters[method->parameter_count - 1].name = "value";
        accessor.parameters = parameters;
        accessor.flags |= XXDECOMPILER_METHOD_NAMED_PARAMETERS;
    }
    status = xxdecompiler_decompile_method(method, options, &body);
    free(parameters);
    if (status != XXDECOMPILER_OK) {
        char diagnostic[sizeof(body.diagnostic)];
        memcpy(diagnostic, body.diagnostic, sizeof(diagnostic));
        *result = body;
        (void)snprintf(result->diagnostic, sizeof(result->diagnostic), "property %s accessor: %.210s", keyword, diagnostic);
        return status;
    }
    begin = strstr(body.source, "\n{\n");
    end = body.source + body.source_size;
    if (!begin || body.source_size < 2 || end[-1] != '\n' || end[-2] != '}') {
        xxdecompiler_result_free(&body);
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "property accessor backend did not return a method body");
    }
    begin += 3;
    end -= 2;
    xdc_printf(output, "    %s%s%s\n    {\n", access != property_access ? xdi_net_access_name(access) : "", access != property_access ? " " : "", keyword);
    if ((!options || options->syntax == XXDECOMPILER_SYNTAX_DEFAULT) && !strcmp(keyword, "set")) {
        size_t value_index = method->parameter_count - 1;
        char *value_type = xdc_type_name(method->parameters[value_index].type, XXDECOMPILER_CSHARP);
        if (!value_type) output->status = XXDECOMPILER_OUT_OF_MEMORY;
        else {
            xdc_printf(output, "        %s arg%zu = value;\n", value_type, value_index);
            free(value_type);
        }
    }
    for (line = begin; line < end;) {
        const char *newline = memchr(line, '\n', (size_t)(end - line));
        size_t length = newline ? (size_t)(newline - line) + 1 : (size_t)(end - line);
        xdc_append(output, "    ");
        xdc_append_n(output, line, length);
        line += length;
    }
    xdc_append(output, "    }\n");
    xxdecompiler_result_free(&body);
    return output->status;
}

/* A C# initializer is evaluated before the constructor body. Only literal and
 * argument expressions are lifted here, so their evaluation cannot be moved
 * across a side effect. The complete CIL backend still validates the body.
 * Arbitrary instructions before a nontrivial base call remain unsupported. */
typedef struct xdi_net_initializer_value {
    char *text;
    xxdecompiler_type_kind kind;
    bool is_this, is_boolean;
} xdi_net_initializer_value;

static xxdecompiler_type_kind xdi_net_initializer_kind(xxdecompiler_type_kind kind)
{
    switch (kind) {
        case XXDECOMPILER_TYPE_BOOL:
        case XXDECOMPILER_TYPE_I1:
        case XXDECOMPILER_TYPE_U1:
        case XXDECOMPILER_TYPE_I2:
        case XXDECOMPILER_TYPE_U2:
        case XXDECOMPILER_TYPE_U4: return XXDECOMPILER_TYPE_I4;
        case XXDECOMPILER_TYPE_U8: return XXDECOMPILER_TYPE_I8;
        case XXDECOMPILER_TYPE_STRING:
        case XXDECOMPILER_TYPE_ARRAY: return XXDECOMPILER_TYPE_OBJECT;
        default: return kind;
    }
}

static char *xdi_net_initializer_copy(const char *text)
{
    size_t length = strlen(text);
    char *copy = (char *)malloc(length + 1);
    if (copy) memcpy(copy, text, length + 1);
    return copy;
}

static bool xdi_net_initializer(const xxdecompiler_program *program, size_t index, const xxdecompiler_options *limits, size_t *consumed, xdc_buffer *initializer)
{
    const xdi_net_program *native = program->net;
    const xdi_net_method *method = native->methods + index;
    const xxdecompiler_method *view = &program->views[index].method;
    const xdi_net_class *owner = native->types + (method->owner_token & 0xffffff) - 1;
    xdi_net_initializer_value *stack;
    size_t depth = 0, position = 0, count = 0, i;
    bool success = false;
    stack = (xdi_net_initializer_value *)calloc(view->max_stack ? view->max_stack : 1, sizeof(*stack));
    if (!stack) {
        initializer->status = XXDECOMPILER_OUT_OF_MEMORY;
        return false;
    }
    while (position < view->code_size && count < limits->max_instructions) {
        xxbyte_instruction instruction;
        uint32_t op;
        xdi_net_initializer_value value = {0};
        char literal[80];
        if (xxbyte_decode_ex(XXBYTE_FAMILY_DOTNET, view->mode ? view->mode : xxbyte_default_mode(XXBYTE_FAMILY_DOTNET), view->decode_context, view->code + position,
                             view->code_size - position, position, &instruction) != XXBYTE_STATUS_OK ||
            !instruction.size)
            break;
        ++count;
        op = instruction.opcode;
        if (op == 0) {
            position += instruction.size;
            continue;
        }
        if (op == 0x28) {
            size_t target = xdi_net_resolve_token(native, (uint32_t)instruction.operands[0].value);
            if (target != SIZE_MAX && target < native->method_count) {
                const xdi_net_method *base = native->methods + target;
                if (!strcmp(base->info.name, ".ctor")) {
                    bool same = base->owner_token == method->owner_token;
                    size_t base_owner = dn_type_index(native, base->owner_token);
                    bool object_base = base_owner != SIZE_MAX && native->types[base_owner].is_framework_reference && !strcmp(base->info.type_name, "System.Object") &&
                                       !base->signature.parameter_count;
                    if (!base->signature.supported || !base->signature.has_this || base->signature.return_type.element_type != 1 || target == index ||
                        (!same && base->owner_token != owner->extends_token))
                        break;
                    {
                        if (depth != base->signature.parameter_count + 1 || !stack[0].is_this) break;
                        for (i = 0; i < base->signature.parameter_count; ++i) {
                            xxdecompiler_type type = program->views[target].symbol.parameters[i];
                            char *type_name;
                            if (xdi_net_initializer_kind(type.kind) != stack[i + 1].kind || stack[i + 1].is_this ||
                                (type.kind == XXDECOMPILER_TYPE_BOOL && !stack[i + 1].is_boolean))
                                break;
                            if (!i) xdc_printf(initializer, " : %s(", same ? "this" : "base");
                            else xdc_append(initializer, ", ");
                            type_name = xdc_type_name(type, XXDECOMPILER_CSHARP);
                            if (!type_name) {
                                initializer->status = XXDECOMPILER_OUT_OF_MEMORY;
                                break;
                            }
                            if (type.kind == XXDECOMPILER_TYPE_BOOL) xdc_printf(initializer, "(%s != 0)", stack[i + 1].text);
                            else xdc_printf(initializer, "unchecked((%s)(%s))", type_name, stack[i + 1].text);
                            free(type_name);
                        }
                        if (i != base->signature.parameter_count) break;
                        if (base->signature.parameter_count) xdc_append(initializer, ")");
                        else if (same) xdc_append(initializer, " : this()");
                        else if (!object_base) xdc_append(initializer, " : base()");
                        *consumed = position + instruction.size;
                        success = initializer->status == XXDECOMPILER_OK;
                    }
                    break;
                }
            }
            break;
        } else if ((op >= 0x02 && op <= 0x05) || op == 0x0e || op == 0xfe09) {
            size_t slot = op <= 0x05 ? op - 0x02 : (size_t)instruction.operands[0].value;
            if (!slot) {
                value.text = xdi_net_initializer_copy("this");
                value.kind = XXDECOMPILER_TYPE_OBJECT;
                value.is_this = true;
            } else if (slot - 1 < view->parameter_count) {
                value.text = xdc_parameter_name(view, slot - 1);
                value.kind = xdi_net_initializer_kind(view->parameters[slot - 1].type.kind);
                value.is_boolean = view->parameters[slot - 1].type.kind == XXDECOMPILER_TYPE_BOOL;
                if (value.text && value.is_boolean) {
                    xdc_buffer converted;
                    xdc_buffer_init(&converted, limits->max_output_bytes);
                    xdc_printf(&converted, "(%s ? 1 : 0)", value.text);
                    free(value.text);
                    value.text = converted.data;
                    if (converted.status) {
                        initializer->status = converted.status;
                        xdc_buffer_free(&converted);
                        break;
                    }
                }
            } else break;
        } else if (op >= 0x15 && op <= 0x20) {
            uint32_t bits = (uint32_t)(op <= 0x1e ? (int64_t)op - 0x16 : instruction.operands[0].value);
            (void)snprintf(literal, sizeof(literal), "unchecked((int)0x%08" PRIx32 "u)", bits);
            value.text = xdi_net_initializer_copy(literal);
            value.kind = XXDECOMPILER_TYPE_I4;
            value.is_boolean = bits == 0 || bits == 1;
        } else if (op == 0x21) {
            (void)snprintf(literal, sizeof(literal), "unchecked((long)0x%016" PRIx64 "UL)", (uint64_t)instruction.operands[0].value);
            value.text = xdi_net_initializer_copy(literal);
            value.kind = XXDECOMPILER_TYPE_I8;
        } else if (op == 0x14) {
            value.text = xdi_net_initializer_copy("null");
            value.kind = XXDECOMPILER_TYPE_OBJECT;
        } else if (op == 0x72) {
            xxdecompiler_symbol symbol;
            if (!xdi_resolve_net(&program->views[index], XXDECOMPILER_SYMBOL_STRING, (uint32_t)instruction.operands[0].value, &symbol)) break;
            value.text = xdc_string_literal(symbol.text, symbol.text_size, XXDECOMPILER_CSHARP);
            value.kind = XXDECOMPILER_TYPE_OBJECT;
        } else break;
        if (!value.text) {
            initializer->status = XXDECOMPILER_OUT_OF_MEMORY;
            break;
        }
        if (depth >= view->max_stack) {
            free(value.text);
            break;
        }
        stack[depth++] = value;
        position += instruction.size;
    }
    for (i = 0; i < depth; ++i) free(stack[i].text);
    free(stack);
    return success;
}

static xxdecompiler_status xdi_net_constructor(const xxdecompiler_program *program, size_t index, const xxdecompiler_options *options, xxdecompiler_result *result,
                                               bool *handled)
{
    const xdi_net_method *native = program->net->methods + index;
    const xdi_net_class *owner;
    xxdecompiler_method method = program->views[index].method;
    xxdecompiler_options limits = xdc_options(options);
    xxdecompiler_result body = {0};
    xdc_buffer output, initializer;
    size_t consumed = 0, offset = 0, instructions = 0;
    const char *short_name, *access, *parameters, *opening;
    char *name;
    bool is_static = !strcmp(native->info.name, ".cctor");
    xxdecompiler_status status;
    *handled = true;
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!native->info.is_executable || !native->code || !native->info.code_size || native->signature.return_type.element_type != 1 || (native->owner_token >> 24) != 2 ||
        native->info.has_exception_handlers || (is_static ? (native->signature.has_this || native->signature.parameter_count) : !native->signature.has_this))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "constructor metadata is outside the supported C# subset");
    if (limits.max_instructions > 1000000 || limits.max_blocks > 65536 || limits.max_output_bytes > 256u * 1024u * 1024u)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "requested limits exceed library bounds");
    if (limits.syntax != XXDECOMPILER_SYNTAX_ILSPY) return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "constructor reconstruction requires ILSpy syntax");
    /* Count the original IL rather than just the body after lifting its
     * initializer, and reject malformed prefixes before generating source. */
    while (offset < method.code_size) {
        xxbyte_instruction instruction;
        if (instructions == limits.max_instructions) return xdc_fail(result, XXDECOMPILER_LIMIT_REACHED, (uint32_t)offset, "constructor instruction limit reached");
        if (xxbyte_decode_ex(XXBYTE_FAMILY_DOTNET, method.mode ? method.mode : xxbyte_default_mode(XXBYTE_FAMILY_DOTNET), method.decode_context, method.code + offset,
                             method.code_size - offset, offset, &instruction) != XXBYTE_STATUS_OK ||
            !instruction.size)
            return xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, (uint32_t)offset, "malformed or truncated constructor instruction");
        ++instructions;
        offset += instruction.size;
    }
    owner = program->net->types + (native->owner_token & 0xffffff) - 1;
    access = xdi_net_access_name(native->info.flags & 7u);
    if (!access || (is_static && (native->info.flags & 7u) != 1u))
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "constructor accessibility cannot be represented in C#");
    xdc_buffer_init(&initializer, limits.max_output_bytes);
    if (!is_static && !xdi_net_initializer(program, index, &limits, &consumed, &initializer)) {
        status = initializer.status ? initializer.status : XXDECOMPILER_UNSUPPORTED;
        xdc_buffer_free(&initializer);
        return xdc_fail(result, status, 0, "constructor initializer requires unsupported evaluation or control flow");
    }
    method.flags &= ~XXDECOMPILER_METHOD_CONSTRUCTOR;
    method.name = "__xdc_constructor_body";
    method.code += consumed;
    method.code_size -= consumed;
    status = xxdecompiler_decompile_method(&method, &limits, &body);
    if (status != XXDECOMPILER_OK) {
        xdc_buffer_free(&initializer);
        *result = body;
        result->byte_offset += (uint32_t)consumed;
        return status;
    }
    parameters = strchr(body.source, '(');
    opening = strstr(body.source, "\n{\n");
    if (!parameters || !opening || parameters >= opening) {
        xdc_buffer_free(&initializer);
        xxdecompiler_result_free(&body);
        return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "constructor backend did not return a method body");
    }
    short_name = strrchr(owner->name, '+');
    if (!short_name) short_name = strrchr(owner->name, '.');
    name = xdc_identifier(short_name ? short_name + 1 : owner->name, XXDECOMPILER_CSHARP);
    if (!name) {
        xdc_buffer_free(&initializer);
        xxdecompiler_result_free(&body);
        return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "allocating constructor declaration");
    }
    xdc_buffer_init(&output, limits.max_output_bytes);
    xdc_printf(&output, "%s %s", is_static ? "static" : access, name);
    xdc_append_n(&output, parameters, (size_t)(opening - parameters));
    xdc_append_n(&output, initializer.data, initializer.size);
    xdc_append(&output, opening);
    free(name);
    xdc_buffer_free(&initializer);
    xxdecompiler_result_free(&body);
    if (output.status != XXDECOMPILER_OK) {
        status = output.status;
        xdc_buffer_free(&output);
        return xdc_fail(result, status, 0, "constructor source output limit or allocation failed");
    }
    result->source = output.data;
    result->source_size = output.size;
    result->status = XXDECOMPILER_OK;
    return XXDECOMPILER_OK;
}
#endif

#if XXDECOMPILER_ENABLE_DOTNET
#include "xxdecompiler_cil_generated.inc"
#endif

/* Both accessors emit the complete property. Keep both method records
 * in the IL, but render that declaration only once in a whole-file view. */
bool xdc_input_repeated_property(const xxdecompiler_program *program, size_t index, const xxdecompiler_options *options)
{
#if XXDECOMPILER_ENABLE_DOTNET
    if (program->net && index < program->net->method_def_count && program->net->methods[index].property_token) {
        const xdi_net_property *property = program->net->properties + (program->net->methods[index].property_token & 0xffffff) - 1;
        size_t other = index == property->getter ? property->setter : property->getter;
        if (other >= index || !program->views[other].method.code || !program->views[other].method.code_size) return false;
        /* ILSpy keeps unsupported parameterized properties as separate methods. */
        if (options && options->syntax == XXDECOMPILER_SYNTAX_ILSPY && property->signature.parameter_count && !dn_property_is_indexer(program->net, property))
            return false;
        return true;
    }
#else
    (void)program;
    (void)index;
    (void)options;
#endif
    return false;
}

xxdecompiler_status xdc_input_decompile_property(const xxdecompiler_program *program, size_t index, const xxdecompiler_options *options, xxdecompiler_result *result,
                                                 bool *handled)
{
    *handled = false;
#if XXDECOMPILER_ENABLE_DOTNET
    xxdecompiler_options selected = xdc_options(options);
    if (program && program->net && selected.syntax != XXDECOMPILER_SYNTAX_DEFAULT && selected.syntax != XXDECOMPILER_SYNTAX_ILSPY) {
        *handled = true;
        if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
        memset(result, 0, sizeof(*result));
        return xdc_fail(result, selected.syntax > XXDECOMPILER_SYNTAX_ILSPY ? XXDECOMPILER_INVALID_ARGUMENT : XXDECOMPILER_UNSUPPORTED, 0,
                        "selected output syntax is unavailable for .NET bytecode");
    }
    if (program && program->net && index < program->net->method_def_count) {
        xxdecompiler_status status = xdi_generated_factory(program, index, &selected, result, handled);
        if (*handled) return status;
    }
    if (program && program->net && selected.syntax == XXDECOMPILER_SYNTAX_ILSPY && index < program->net->method_def_count &&
        (!strcmp(program->net->methods[index].info.name, ".ctor") || !strcmp(program->net->methods[index].info.name, ".cctor"))) {
        xxdecompiler_status status = xdi_net_constructor(program, index, options, result, handled);
        if (*handled) return status;
    }
    if (program && program->net && index < program->net->method_def_count && program->net->methods[index].property_token) {
        const xdi_net_property *property = program->net->properties + (program->net->methods[index].property_token & 0xffffff) - 1;
        const xdi_net_method *getter = property->getter != SIZE_MAX ? program->net->methods + property->getter : NULL;
        const xdi_net_method *setter = property->setter != SIZE_MAX ? program->net->methods + property->setter : NULL;
        const xdi_net_method *first = getter ? getter : setter;
        const xxdecompiler_method *view;
        xxdecompiler_options limits = xdc_options(options);
        unsigned access, dispatch;
        xdc_buffer output;
        char *name = NULL, *type = NULL;
        size_t i;
        xxdecompiler_status status;
        /* CLR parameterized properties that are not the supported indexer
         * shape have no C# property syntax. Keep their callable accessors. */
        if (selected.syntax == XXDECOMPILER_SYNTAX_ILSPY && property->signature.parameter_count && !dn_property_is_indexer(program->net, property))
            return XXDECOMPILER_OK;
        *handled = true;
        if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
        memset(result, 0, sizeof(*result));
        if (!first) return xdc_fail(result, XXDECOMPILER_INVALID_IMAGE, 0, "property accessor association is missing");
        view = &program->views[getter ? property->getter : property->setter].method;
        access = first->info.flags & 7;
        dispatch = first->info.flags & 0x160;
        if (!property->signature.supported || !xdi_net_access_name(access) || strchr(property->name, '.') ||
            (property->signature.parameter_count && !dn_property_is_indexer(program->net, property)) ||
            ((dispatch & 0x40) && (!property->signature.has_this || (access == 1 && !(dispatch & 0x20)))))
            return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "property metadata cannot be represented by the supported C# declaration");
        if (getter && setter) {
            unsigned other = setter->info.flags & 7;
            unsigned a = xdi_net_access_set(access), b = xdi_net_access_set(other);
            if (!a || !b || ((a | b) != a && (a | b) != b) || (setter->info.flags & 0x160) != dispatch)
                return xdc_fail(result, XXDECOMPILER_UNSUPPORTED, 0, "property accessors have incompatible accessibility or virtual dispatch");
            if ((a | b) == b) access = other;
        }
        name = xdc_identifier(property->name, XXDECOMPILER_CSHARP);
        type =
            xdc_type_name(getter ? view->return_type : program->views[property->setter].method.parameters[property->signature.parameter_count].type, XXDECOMPILER_CSHARP);
        if (!name || !type) {
            free(name);
            free(type);
            return xdc_fail(result, XXDECOMPILER_OUT_OF_MEMORY, 0, "allocating property declaration");
        }
        xdc_buffer_init(&output, limits.max_output_bytes);
        xdc_printf(&output, "%s %s", xdi_net_access_name(access), property->signature.has_this ? "" : "static ");
        if (dispatch & 0x40) {
            if (dispatch & 0x100) {
                if (!(dispatch & 0x20)) xdc_append(&output, "virtual ");
            } else xdc_append(&output, dispatch & 0x20 ? "sealed override " : "override ");
        }
        xdc_printf(&output, "%s %s", type, property->signature.parameter_count ? "this[" : name);
        free(name);
        free(type);
        for (i = 0; i < property->signature.parameter_count; ++i) {
            xxdecompiler_method declaration = *view;
            char *parameter_name;
            if (limits.syntax == XXDECOMPILER_SYNTAX_DEFAULT) declaration.flags &= ~XXDECOMPILER_METHOD_NAMED_PARAMETERS;
            type = xdc_type_name(view->parameters[i].type, XXDECOMPILER_CSHARP);
            if (!type) {
                output.status = XXDECOMPILER_OUT_OF_MEMORY;
                break;
            }
            parameter_name = xdc_parameter_name(&declaration, i);
            if (!parameter_name) {
                free(type);
                output.status = XXDECOMPILER_OUT_OF_MEMORY;
                break;
            }
            xdc_printf(&output, "%s%s %s", i ? ", " : "", type, parameter_name);
            free(parameter_name);
            free(type);
        }
        if (xdi_net_auto_property(program->net, property, getter, setter, access, &limits, &output)) status = output.status;
        else {
            xdc_append(&output, property->signature.parameter_count ? "]\n{\n" : "\n{\n");
            status = output.status;
            if (status == XXDECOMPILER_OK && getter) status = xdi_net_append_accessor(program, property->getter, "get", access, &limits, &output, result);
            if (status == XXDECOMPILER_OK && setter) status = xdi_net_append_accessor(program, property->setter, "set", access, &limits, &output, result);
            if (status == XXDECOMPILER_OK) {
                xdc_append(&output, "}\n");
                status = output.status;
            }
        }
        if (status != XXDECOMPILER_OK) {
            xdc_buffer_free(&output);
            if (result->status != XXDECOMPILER_OK) return result->status;
            return xdc_fail(result, status, 0, "property source output limit or allocation failed");
        }
        result->status = XXDECOMPILER_OK;
        result->source = output.data;
        result->source_size = output.size;
        return XXDECOMPILER_OK;
    }
#else
    (void)program;
    (void)index;
    (void)options;
    (void)result;
#endif
    return XXDECOMPILER_OK;
}

size_t xxdecompiler_unit_count(const xxdecompiler_program *program)
{
    return program && program->external.unit_count ? program->external.unit_count(program->external.context) : 0;
}
xxdecompiler_status xxdecompiler_get_unit(const xxdecompiler_program *program, size_t index, xxdecompiler_unit_info *info)
{
    if (info)
        memset(info, 0, sizeof(*info));
    if (!program || !info || !program->external.get_unit)
        return XXDECOMPILER_INVALID_ARGUMENT;
    return program->external.get_unit(program->external.context, index, info);
}
xxdecompiler_status xxdecompiler_decompile_unit(const xxdecompiler_program *program, size_t index, const xxdecompiler_unit_options *options,
                                                xxdecompiler_unit_result *result)
{
    if (!result)
        return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    result->struct_size = sizeof(*result);
    result->version = 1;
    result->status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!program || !program->external.decompile_unit || (options && (options->struct_size != sizeof(*options) || options->version != 1)))
    {
        snprintf(result->diagnostic, sizeof(result->diagnostic), "invalid unit, options size or version");
        return result->status;
    }
    return program->external.decompile_unit(program->external.context, index, options, result);
}
void xxdecompiler_unit_result_free(xxdecompiler_unit_result *result)
{
    size_t i;
    if (!result)
        return;
    for (i = 0; i < result->code_object_count; ++i)
        free(result->code_objects[i].qualified_name);
    free(result->code_objects);
    free(result->source);
    memset(result, 0, sizeof(*result));
}

xxdecompiler_status xxdecompiler_decompile_python_unit(const xxdecompiler_program *program, size_t index,
    const xxdecompiler_unit_options *options, const xxdecompiler_python_presentation *presentation, xxdecompiler_unit_result *result)
{
    if (!presentation)
        return xxdecompiler_decompile_unit(program, index, options, result);
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    result->struct_size = sizeof(*result);
    result->version = 1;
    result->status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!program || !program->external.present_unit || presentation->struct_size != sizeof(*presentation) || presentation->version != 1 ||
        (options && (options->struct_size != sizeof(*options) || options->version != 1))) {
        snprintf(result->diagnostic, sizeof(result->diagnostic), "invalid Python unit or presentation options");
        return result->status;
    }
    return program->external.present_unit(program->external.context, index, options, presentation, result);
}
xxdecompiler_status xxdecompiler_decompile_python_code(const xxdecompiler_program *program, size_t code_index,
    const xxdecompiler_unit_options *options, xxdecompiler_unit_result *result)
{
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    result->struct_size = sizeof(*result);
    result->version = 1;
    result->status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!program || !program->external.decompile_code ||
        (options && (options->struct_size != sizeof(*options) || options->version != 1
            || (code_index != 0 && options->syntax != XXDECOMPILER_UNIT_SOURCE)))) {
        snprintf(result->diagnostic, sizeof(result->diagnostic), "invalid Python unit, options size or version");
        return result->status;
    }
    return program->external.decompile_code(program->external.context, code_index, options, result);
}
