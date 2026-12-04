/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_input.h"
#include "xxdecompiler_support.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

xxdecompiler_program *xxdecompiler_open_python_marshal(const uint8_t *data, size_t size, uint32_t magic, xxdecompiler_status *status)
{
    uint8_t *pyc;
    xxbyte_python_pyc_header header;
    xxdecompiler_program *program;
    xxdecompiler_open_options options = {sizeof(options), 1, true};
    uint8_t probe[16] = {0};
    if (status) *status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!data || !size || magic > UINT16_MAX) return NULL;
    probe[0] = (uint8_t)magic;
    probe[1] = (uint8_t)(magic >> 8);
    probe[2] = '\r'; probe[3] = '\n';
    if (xxbyte_python_parse_pyc_header(probe, sizeof(probe), &header) != XXBYTE_STATUS_OK) {
        if (status) *status = XXDECOMPILER_UNSUPPORTED;
        return NULL;
    }
    if (size > 256u * 1024u * 1024u - header.header_size) {
        if (status) *status = XXDECOMPILER_LIMIT_REACHED;
        return NULL;
    }
    pyc = (uint8_t *)malloc(size + header.header_size);
    if (!pyc) { if (status) *status = XXDECOMPILER_OUT_OF_MEMORY; return NULL; }
    memcpy(pyc, probe, header.header_size);
    memcpy(pyc + header.header_size, data, size);
    program = xxdecompiler_open_memory(pyc, size + header.header_size, &options, status);
    free(pyc);
    return program;
}

/* An iterative literal graph walk, charging each handle once. Code objects
 * are separate roots, so code bytes/names/position tables are never literals. */
xxdecompiler_status xdc_python_literal_limit(const xxbyte_python_file *file, size_t limit, bool *omitted)
{
    size_t count = xxbyte_python_object_count(file), head = 0, tail = 0, ncode = xxbyte_python_parsed_code_count(file);
    uint8_t *seen = (uint8_t *)calloc(count + 1, 1);
    xxbyte_python_object *queue = (xxbyte_python_object *)calloc(count ? count : 1, sizeof(*queue));
    bool exceeded = false;
    if (!seen || !queue) { free(seen); free(queue); return XXDECOMPILER_OUT_OF_MEMORY; }
    for (size_t i = 0; i < ncode; ++i) {
        xxbyte_python_object code;
        xxbyte_python_code_view v;
        if (xxbyte_python_parsed_code(file, i, &code) != XXBYTE_STATUS_OK ||
            xxbyte_python_object_code_view(file, code, &v) != XXBYTE_STATUS_OK) { exceeded = true; break; }
        code = v.members[XXBYTE_PYTHON_CODE_CONSTS];
        if (!code || code > count) { exceeded = true; break; }
        if (!seen[code]) { seen[code] = 1; queue[tail++] = code; }
    }
    while (!exceeded && head < tail) {
        xxbyte_python_object h = queue[head++];
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(file, h, &d) != XXBYTE_STATUS_OK) { exceeded = true; break; }
        if ((d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES ||
             d.kind == XXBYTE_PYTHON_OBJECT_LONG) && d.payload.size > limit) { exceeded = true; break; }
        if (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET ||
            d.kind == XXBYTE_PYTHON_OBJECT_LIST || d.kind == XXBYTE_PYTHON_OBJECT_SET || d.kind == XXBYTE_PYTHON_OBJECT_SLICE) {
            for (uint32_t j = 0; j < d.count; ++j) {
                xxbyte_python_object child;
                if (xxbyte_python_object_child(file, h, j, &child) != XXBYTE_STATUS_OK || !child || child > count) { exceeded = true; break; }
                if (!seen[child]) { seen[child] = 1; queue[tail++] = child; }
            }
        }
    }
    free(seen); free(queue);
    *omitted = exceeded;
    return XXDECOMPILER_OK;
}


xxdecompiler_status xdc_python_line_comments(const void *context, xdc_writer *writer, size_t *work)
{
    const xxbyte_python_file *file = xdc_python_reader(context);
    size_t codes = xxbyte_python_parsed_code_count(file);
    xdc_writer_comment(writer, "Original source line metadata (byte ranges refer to original code)");
    for (size_t i = 0; i < codes; ++i) {
        xxbyte_python_code_view view;
        xxbyte_python_position *positions;
        size_t count = 0;
        char line[128];
        if (xxbyte_python_object_code_view(file, xdc_python_method_object(context, i), &view) != XXBYTE_STATUS_OK ||
            xxbyte_python_view_positions(&view, NULL, 0, &count) != XXBYTE_STATUS_OK) return XXDECOMPILER_INVALID_IMAGE;
        if (count > 1024u*1024u || count > *work) return XXDECOMPILER_LIMIT_REACHED;
        *work -= count;
        positions = (xxbyte_python_position *)calloc(count ? count : 1, sizeof(*positions));
        if (!positions) return XXDECOMPILER_OUT_OF_MEMORY;
        if (xxbyte_python_view_positions(&view, positions, count, &count) != XXBYTE_STATUS_OK) {
            free(positions); return XXDECOMPILER_INVALID_IMAGE;
        }
        snprintf(line, sizeof(line), "code #%zu: original first line %d", i, view.metadata.first_line);
        xdc_writer_comment(writer, line);
        for (size_t j = 0; j < count; ++j) {
            uint32_t start = positions[j].start, end = positions[j].end;
            int32_t original_line = positions[j].line;
            while (j + 1 < count && positions[j + 1].start == end && positions[j + 1].line == original_line)
                end = positions[++j].end;
            if (original_line < 0) continue;
            snprintf(line, sizeof(line), "code #%zu bytes %u..%u: original line %d", i, start, end, original_line);
            if (!xdc_writer_comment(writer, line)) { free(positions); return writer->text.status; }
        }
        free(positions);
    }
    return writer->text.status;
}


static bool module_root_name(const xxbyte_python_file *file, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    const uint8_t *bytes;
    return object && xxbyte_python_object_info(file, object, &d) == XXBYTE_STATUS_OK &&
        (d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES) && d.count == 8 &&
        xxbyte_python_string_bytes(file, object, 0, 8, &bytes) == XXBYTE_STATUS_OK && !memcmp(bytes, "<module>", 8);
}
bool xdc_python_module_root(const void *context)
{
    const xxbyte_python_file *file = xdc_python_reader(context);
    xxbyte_python_object root;
    xxbyte_python_code_view view;
    if (xxbyte_python_root_object(file, &root) != XXBYTE_STATUS_OK ||
        root != xdc_python_method_object(context, 0) ||
        xxbyte_python_object_code_view(file, root, &view) != XXBYTE_STATUS_OK) return false;
    /* Module-level inlined comprehensions can use fast-local slots. Do not
     * reject nlocals here. Function argument/scope flags and root identity
     * cannot be reproduced by ordinary module source. */
    if ((view.metadata.flags & ((view.mode == XXBYTE_PYTHON_MODE(2, 7) ? 0x2fu : 0x3fu) | 0x100u | 0x200u)) || view.metadata.argcount ||
        view.metadata.posonlyargcount || view.metadata.kwonlyargcount) return false;
    return module_root_name(file, view.members[XXBYTE_PYTHON_CODE_NAME]) &&
        (!view.members[XXBYTE_PYTHON_CODE_QUALNAME] || module_root_name(file, view.members[XXBYTE_PYTHON_CODE_QUALNAME]));
}
