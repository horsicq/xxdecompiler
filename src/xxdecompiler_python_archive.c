/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_python.h>
#include <xxbyte/xxbyte_python.h>
#include <xxfclib/formats/archive/zip/xx_zip.h>
#include <xxfclib/formats/executable/pyz/xx_pyz.h>
#include <xxfclib/formats/executable/pyinstaller_one_executable/xx_pyinstaller_one_executable.h>
#include <xxfclib/algo/deflate/xx_deflate.h>
#include <xxfclib/io/xx_io.h>
#include <xxfclib/memory/xx_memory.h>
#include <xxfclib/strings/xx_string.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define ARC_BYTES (256u * 1024u * 1024u)
#define ARC_MEMBER (64u * 1024u * 1024u)
#define ARC_MEMBERS 4096u
#define ARC_BLOBS 16u

typedef struct arc_blob { uint8_t *data; size_t size; } arc_blob;
typedef struct arc_entry {
    char *name;
    size_t blob, offset, packed, size, zip_index;
    uint32_t magic;
    uint16_t zip_method;
    unsigned encoding; /* 0 stored, 1 zlib, 2 ZIP */
    bool bare;
} arc_entry;
struct xxdecompiler_python_archive {
    xxdecompiler_python_archive_limits limits;
    arc_blob blobs[ARC_BLOBS];
    size_t blob_count, count, total;
    arc_entry *entries;
};
typedef struct arc_work { uint64_t started; uint32_t milliseconds; bool stopped; } arc_work;
static uint64_t arc_now(void)
{
#ifdef _WIN32
    return GetTickCount64();
#else
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
#endif
}
static bool arc_stop(const xx_pd_struct *pd, void *opaque)
{
    arc_work *w = (arc_work *)opaque;
    (void)pd;
    if (arc_now() - w->started >= w->milliseconds) w->stopped = true;
    return w->stopped;
}
static bool arc_span(const arc_blob *b, int64_t offset, int64_t size)
{
    return offset >= 0 && size >= 0 && (uint64_t)offset <= b->size && (uint64_t)size <= b->size - (size_t)offset;
}
static bool arc_suffix(const char *name, const char *suffix)
{
    size_t n = strlen(name), m = strlen(suffix);
    return n >= m && !strcmp(name + n - m, suffix);
}
static uint32_t arc_magic(const uint8_t *p)
{
    return p[2] == '\r' && p[3] == '\n' ? (uint32_t)p[0] | ((uint32_t)p[1] << 8) : 0;
}
static bool arc_charge(xxdecompiler_python_archive *a, size_t size)
{
    if (size > a->limits.max_total_bytes - a->total) return false;
    a->total += size;
    return true;
}
static xxdecompiler_status arc_add(xxdecompiler_python_archive *a, const char *prefix, const char *name,
    size_t blob, const xx_archive_record *record, unsigned encoding, uint32_t magic, bool bare, size_t zip_index)
{
    arc_entry *e;
    size_t p = strlen(prefix), n = name ? strlen(name) : 0;
    uint64_t size = xx_archive_record_get_meta_u64(record, XX_META_ID_UNCOMPRESSED_SIZE, 0);
    if (!n || p > 4096 || n > 4096 - p || a->count == a->limits.max_members) return XXDECOMPILER_LIMIT_REACHED;
    if (size > a->limits.max_member_bytes || !arc_charge(a, (size_t)size)) return XXDECOMPILER_LIMIT_REACHED;
    if (encoding != 2 && !arc_span(&a->blobs[blob], record->data_offset, record->compressed_size)) return XXDECOMPILER_INVALID_IMAGE;
    e = &a->entries[a->count];
    e->name = (char *)malloc(p + n + 1);
    if (!e->name) return XXDECOMPILER_OUT_OF_MEMORY;
    memcpy(e->name, prefix, p); memcpy(e->name + p, name, n + 1);
    e->blob = blob; e->offset = record->data_offset >= 0 ? (size_t)record->data_offset : 0;
    e->packed = record->compressed_size >= 0 ? (size_t)record->compressed_size : 0;
    e->size = (size_t)size; e->magic = magic; e->encoding = encoding; e->bare = bare; e->zip_index = zip_index;
    if (encoding == 2) e->zip_method = (uint16_t)xx_archive_record_get_meta_u64(record, XX_META_ID_COMPRESSION_METHOD, UINT16_MAX);
    ++a->count;
    return XXDECOMPILER_OK;
}
/* xxfclib currently has no PYZ/CArchive decode-to-device entry point.
 * Decode only a reader-validated payload span using its public zlib codec.
 * No archive paths are passed to an extraction routine. */
static xxdecompiler_status arc_plain(const xxdecompiler_python_archive *a, const arc_entry *e, uint8_t **out, size_t *size, arc_work *work)
{
    const arc_blob *b = &a->blobs[e->blob];
    size_t cap = e->size ? e->size : 4096, written = 0;
    const uint8_t *packed;
    uint8_t *plain;
    *out = NULL; *size = 0;
    if (!arc_span(b, (int64_t)e->offset, (int64_t)e->packed)) return XXDECOMPILER_INVALID_IMAGE;
    if (e->packed > a->limits.max_member_bytes || e->size > a->limits.max_member_bytes) return XXDECOMPILER_LIMIT_REACHED;
    packed = b->data + e->offset;
    if (e->encoding == 0) {
        if (e->packed != e->size) return XXDECOMPILER_INVALID_IMAGE;
        plain = (uint8_t *)malloc(e->size ? e->size : 1);
        if (!plain) return XXDECOMPILER_OUT_OF_MEMORY;
        memcpy(plain, packed, e->size); *out = plain; *size = e->size;
        return XXDECOMPILER_OK;
    }
    if (!xx_zlib_stream_header_is_valid(packed, e->packed)) return XXDECOMPILER_INVALID_IMAGE;
    if (cap > a->limits.max_member_bytes) cap = a->limits.max_member_bytes;
    for (;;) {
        if (arc_stop(NULL, work)) return XXDECOMPILER_LIMIT_REACHED;
        plain = (uint8_t *)malloc(cap ? cap : 1);
        if (!plain) return XXDECOMPILER_OUT_OF_MEMORY;
        if (xx_zlib_stream_decode_memory(packed, e->packed, plain, cap, &written)) {
            if (written > cap || (e->size && written != e->size) ||
                !xx_zlib_stream_trailer_matches(packed, e->packed, plain, written)) {
                free(plain); return XXDECOMPILER_INVALID_IMAGE;
            }
            if (arc_stop(NULL, work)) { free(plain); return XXDECOMPILER_LIMIT_REACHED; }
            *out = plain; *size = written; return XXDECOMPILER_OK;
        }
        free(plain);
        if (e->size || cap == a->limits.max_member_bytes) return XXDECOMPILER_LIMIT_REACHED;
        cap = cap > a->limits.max_member_bytes / 2 ? a->limits.max_member_bytes : cap * 2;
    }
}
typedef struct arc_sink { xx_io_device device; uint8_t *data; size_t size, cap; arc_work *work; } arc_sink;
static ssize_t arc_write(xx_io_device *device, const void *data, size_t size)
{
    arc_sink *s = (arc_sink *)device->priv;
    if (arc_stop(NULL, s->work) || size > s->cap - s->size) return -1;
    memcpy(s->data + s->size, data, size); s->size += size;
    return (ssize_t)size;
}
/* A zipapp may get its interpreter line either before or after the ZIP
 * writer runs. Let the ZIP reader validate the directory and its offsets. */
static bool arc_zipapp(const arc_blob *b)
{
    if (b->size < 7 || memcmp(b->data, "#!", 2)) return false;
    const uint8_t *end = (const uint8_t *)memchr(b->data, '\n', b->size - 4);
    return end && !memcmp(end + 1, "PK\003\004", 4);
}

static xxdecompiler_status arc_zip_plain(const xxdecompiler_python_archive *a, const arc_entry *e, uint8_t **out, size_t *size, arc_work *work)
{
    const arc_blob *b = &a->blobs[e->blob];
    xx_io_device *device = xx_io_mem_open_ro(b->data, b->size);
    xx_zip zip;
    xx_archive_record_state *state = NULL;
    xx_pd_struct pd = xx_pd_init();
    arc_sink sink;
    xxdecompiler_status status = XXDECOMPILER_INVALID_IMAGE;
    xx_pd_observer previous = xx_pd_set_observer(&pd, arc_stop, work);
    memset(&sink, 0, sizeof(sink));
    *out = NULL; *size = 0;
    if (!device) { xx_pd_set_observer(previous.progress, previous.callback, previous.user_data); return XXDECOMPILER_OUT_OF_MEMORY; }
    xx_zip_init(&zip, device, 0);
    zip.allow_leading_data = arc_zipapp(b);
    state = xx_zip_create_archive_records_reading(&zip.format, NULL, &pd);
    for (size_t i = 0; state && state->has_record && i < e->zip_index; ++i)
        if (!xx_zip_archive_record_move_to_next(&zip.format, state, &pd)) break;
    if (!state || !state->has_record || state->current_index < 0 || (size_t)state->current_index != e->zip_index) goto done;
    sink.cap = e->size; sink.work = work;
    sink.data = (uint8_t *)malloc(sink.cap ? sink.cap : 1);
    if (!sink.data) { status = XXDECOMPILER_OUT_OF_MEMORY; goto done; }
    sink.device.priv = &sink; sink.device.write = arc_write;
    if (!xx_zip_unpack_current_archive_record_to_device(&zip.format, state, &sink.device, &pd) || sink.size != e->size) goto done;
    *out = sink.data; *size = sink.size; sink.data = NULL; status = XXDECOMPILER_OK;
 done:
    free(sink.data);
    if (state) xx_zip_free_archive_records_reading(&zip.format, state);
    xx_zip_destroy(&zip); xx_io_close(device);
    xx_pd_set_observer(previous.progress, previous.callback, previous.user_data);
    return work->stopped ? XXDECOMPILER_LIMIT_REACHED : status;
}
static xxdecompiler_status arc_index(xxdecompiler_python_archive *a, size_t blob, const char *prefix, arc_work *work)
{
    arc_blob *b = &a->blobs[blob];
    xx_io_device *device = xx_io_mem_open_ro(b->data, b->size);
    xx_zip zip = {0}; xx_pyz pyz = {0}; xx_pyinstaller_one_executable pyi = {0};
    Abstractformat *format = NULL;
    xx_archive_record_state *state = NULL;
    xx_pd_struct pd = xx_pd_init();
    xx_pd_observer previous = xx_pd_set_observer(&pd, arc_stop, work);
    unsigned kind = 0;
    uint32_t magic = 0;
    size_t first = a->count;
    xxdecompiler_status status = XXDECOMPILER_INVALID_IMAGE;
    if (!device) { status = XXDECOMPILER_OUT_OF_MEMORY; goto done; }
    if (b->size >= 12 && !memcmp(b->data, "PYZ\0", 4)) {
        kind = 1; magic = arc_magic(b->data + 4);
        if (!magic) goto done;
        xx_pyz_init(&pyz, device, 0); format = &pyz.format;
    } else if ((b->size >= 4 && !memcmp(b->data, "PK", 2)) || arc_zipapp(b)) {
        kind = 2; xx_zip_init(&zip, device, 0); format = &zip.format;
        zip.allow_leading_data = arc_zipapp(b);
    } else {
        kind = 3; magic = a->limits.magic; xx_pyinstaller_one_executable_init(&pyi, device, 0); format = &pyi.format;
    }
    if (!format->check_is_valid(format, &pd)) { status = XXDECOMPILER_UNSUPPORTED; goto done; }
    if (!(format->handle_base_info)(format, &pd)) goto done;
    state = (format->create_archive_records_reading)(format, NULL, &pd);
    if (!state) goto done;
    /* The directory may have many more resources than Python modules.
     * arc_add accounts for each selected module, including nested archives.
     * All records remain subject to the input size and time budgets. */
    if (state->total_records < 0) { status = XXDECOMPILER_LIMIT_REACHED; goto done; }
    status = XXDECOMPILER_OK;
    while (state->has_record) {
        const xx_archive_record *r = format->get_current_archive_record(format, state);
        const char *name;
        char *owned_name = NULL;
        bool folder;
        unsigned encoding = kind == 2 ? 2 : 1;
        if (!r || arc_stop(NULL, work)) { status = XXDECOMPILER_LIMIT_REACHED; break; }
        name = xx_archive_record_get_original_name(r);
        if (!name) {
            const wchar_t *wide = xx_archive_record_get_original_name_w(r);
            if (wide) { owned_name = xx_str_unicode_to_utf8(wide); name = owned_name; }
        }
        folder = xx_archive_record_get_meta_bool(r, XX_META_ID_IS_FOLDER, false);
        if (!name || strlen(name) > 4096) { xx_str_free(owned_name); status = XXDECOMPILER_LIMIT_REACHED; break; }
        if (kind == 1 && !folder) status = arc_add(a, prefix, name, blob, r, encoding, magic, true, 0);
        if (kind == 2 && !folder && arc_suffix(name, ".pyc"))
            status = arc_add(a, prefix, name, blob, r, encoding, 0, false, (size_t)state->current_index);
        if (kind == 3) {
            char type;
            if (r->header_size < 18 || !arc_span(b, r->header_offset, r->header_size)) { status = XXDECOMPILER_INVALID_IMAGE; break; }
            /* The reader exposes the validated TOC header span but omits its
             * one-byte type metadata. Read only that declared header field. */
            type = (char)b->data[(size_t)r->header_offset + 17];
            encoding = xx_archive_record_get_meta_u64(r, XX_META_ID_COMPRESSION_METHOD, 0) == 0 ? 0 : 1;
            if (type == 'm' || type == 'M' || type == 's')
                status = arc_add(a, prefix, name, blob, r, encoding, a->limits.magic, true, 0);
            else if (type == 'z' || type == 'Z') {
                arc_entry nested;
                uint8_t *data = NULL; size_t size = 0;
                char nested_prefix[8194];
                memset(&nested, 0, sizeof(nested));
                nested.blob = blob; nested.offset = r->data_offset >= 0 ? (size_t)r->data_offset : 0;
                nested.packed = r->compressed_size >= 0 ? (size_t)r->compressed_size : 0;
                nested.size = (size_t)xx_archive_record_get_meta_u64(r, XX_META_ID_UNCOMPRESSED_SIZE, 0);
                nested.encoding = encoding;
                if (a->blob_count == ARC_BLOBS || strlen(prefix) + strlen(name) + 2 >= sizeof(nested_prefix)) { status = XXDECOMPILER_LIMIT_REACHED; break; }
                status = arc_plain(a, &nested, &data, &size, work);
                if (status != XXDECOMPILER_OK) break;
                bool nested_pyz = size >= 12 && !memcmp(data, "PYZ\0", 4);
                bool nested_zip = size >= 4 && !memcmp(data, "PK", 2);
                if (!nested_pyz && !nested_zip) { free(data); status = XXDECOMPILER_UNSUPPORTED; break; }
                if (!arc_charge(a, size)) { free(data); status = XXDECOMPILER_LIMIT_REACHED; break; }
                if (nested_pyz) {
                    uint32_t nested_magic = arc_magic(data + 4);
                    if (magic && nested_magic != magic) { free(data); status = XXDECOMPILER_INVALID_IMAGE; break; }
                    magic = nested_magic;
                    if (!magic || (a->limits.magic && magic != a->limits.magic)) { free(data); status = XXDECOMPILER_INVALID_IMAGE; break; }
                }
                if (strlen(prefix) + strlen(name) > 4094) { free(data); status = XXDECOMPILER_LIMIT_REACHED; break; }
                snprintf(nested_prefix, sizeof(nested_prefix), "%s%s/", prefix, name);
                a->blobs[a->blob_count].data = data; a->blobs[a->blob_count].size = size;
                status = arc_index(a, a->blob_count++, nested_prefix, work);
            }
        }
        xx_str_free(owned_name);
        if (status != XXDECOMPILER_OK) break;
        if (!format->archive_record_move_to_next(format, state, &pd)) {
            if (state->has_record) status = XXDECOMPILER_INVALID_IMAGE;
            break;
        }
    }
    if (kind == 2 && zip.directory_damaged) status = XXDECOMPILER_INVALID_IMAGE;
    if (kind == 3 && magic && status == XXDECOMPILER_OK) {
        uint8_t probe[16] = {0};
        xxbyte_python_pyc_header header;
        uint32_t version = pyi.python_version;
        uint32_t mode = version >= 100 ? (version / 100u) * 256u + version % 100u : (version / 10u) * 256u + version % 10u;
        probe[0] = (uint8_t)magic; probe[1] = (uint8_t)(magic >> 8); probe[2] = '\r'; probe[3] = '\n';
        if (xxbyte_python_parse_pyc_header(probe, sizeof(probe), &header) != XXBYTE_STATUS_OK || header.mode != mode)
            status = XXDECOMPILER_INVALID_IMAGE;
        for (size_t i = first; i < a->count; ++i)
            if (a->entries[i].blob == blob && a->entries[i].bare) a->entries[i].magic = magic;
    }
 done:
    if (state) format->free_archive_records_reading(format, state);
    if (format) {
        if (kind == 1) xx_pyz_destroy(&pyz);
        else if (kind == 2) xx_zip_destroy(&zip);
        else xx_pyinstaller_one_executable_destroy(&pyi);
    }
    if (device) xx_io_close(device);
    xx_pd_set_observer(previous.progress, previous.callback, previous.user_data);
    return work->stopped ? XXDECOMPILER_LIMIT_REACHED : status;
}
void xxdecompiler_python_archive_close(xxdecompiler_python_archive *a)
{
    if (!a) return;
    for (size_t i = 0; i < a->count; ++i) free(a->entries[i].name);
    for (size_t i = 0; i < a->blob_count; ++i) free(a->blobs[i].data);
    free(a->entries); free(a);
}
static bool arc_valid_limits(const xxdecompiler_python_archive_limits *limits)
{
    return !limits || (limits->struct_size == sizeof(*limits) && limits->version == 1 &&
        limits->max_members <= ARC_MEMBERS && limits->max_member_bytes <= ARC_MEMBER &&
        limits->max_total_bytes <= ARC_BYTES && limits->max_milliseconds <= 120000 && limits->magic <= UINT16_MAX);
}
xxdecompiler_python_archive *xxdecompiler_python_archive_open_memory(const uint8_t *data, size_t size,
    const xxdecompiler_python_archive_limits *limits, xxdecompiler_status *status)
{
    xxdecompiler_python_archive *a;
    xxdecompiler_status s;
    arc_work work;
    if (status) *status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!data || !arc_valid_limits(limits)) return NULL;
    if (size < 4) { if (status) *status = XXDECOMPILER_INVALID_IMAGE; return NULL; }
    if (size > ARC_BYTES) { if (status) *status = XXDECOMPILER_LIMIT_REACHED; return NULL; }
    a = (xxdecompiler_python_archive *)calloc(1, sizeof(*a));
    if (!a) { if (status) *status = XXDECOMPILER_OUT_OF_MEMORY; return NULL; }
    if (limits) a->limits = *limits;
    if (!a->limits.max_members) a->limits.max_members = ARC_MEMBERS;
    if (!a->limits.max_member_bytes) a->limits.max_member_bytes = 16u * 1024u * 1024u;
    if (!a->limits.max_total_bytes) a->limits.max_total_bytes = ARC_BYTES;
    if (!a->limits.max_milliseconds) a->limits.max_milliseconds = 30000;
    a->entries = (arc_entry *)calloc(a->limits.max_members, sizeof(*a->entries));
    a->blobs[0].data = (uint8_t *)malloc(size);
    a->blobs[0].size = size; a->blob_count = 1;
    if (!a->entries || !a->blobs[0].data) { s = XXDECOMPILER_OUT_OF_MEMORY; goto failed; }
    work.started = arc_now(); work.milliseconds = a->limits.max_milliseconds; work.stopped = false;
    memcpy(a->blobs[0].data, data, size);
    s = arc_index(a, 0, "", &work);
    if (s != XXDECOMPILER_OK) goto failed;
    if (status) *status = XXDECOMPILER_OK;
    return a;
 failed:
    xxdecompiler_python_archive_close(a); if (status) *status = s; return NULL;
}
xxdecompiler_python_archive *xxdecompiler_python_archive_open_file(const char *path,
    const xxdecompiler_python_archive_limits *limits, xxdecompiler_status *status)
{
    xx_io_device *device;
    int64_t size;
    uint8_t *data;
    xxdecompiler_python_archive *a;
    if (status) *status = XXDECOMPILER_INVALID_ARGUMENT;
    if (!path || !arc_valid_limits(limits)) return NULL;
    device = xx_io_file_open(path, "rb");
    if (!device) { if (status) *status = XXDECOMPILER_IO_ERROR; return NULL; }
    size = xx_io_total_size(device);
    if (size < 4 || (uint64_t)size > ARC_BYTES) { xx_io_close(device); if (status) *status = size < 4 ? XXDECOMPILER_INVALID_IMAGE : XXDECOMPILER_LIMIT_REACHED; return NULL; }
    data = (uint8_t *)malloc((size_t)size);
    if (!data) { xx_io_close(device); if (status) *status = XXDECOMPILER_OUT_OF_MEMORY; return NULL; }
    if (!xx_io_read_at(device, 0, data, (size_t)size)) { free(data); xx_io_close(device); if (status) *status = XXDECOMPILER_IO_ERROR; return NULL; }
    xx_io_close(device);
    a = xxdecompiler_python_archive_open_memory(data, (size_t)size, limits, status);
    free(data); return a;
}
size_t xxdecompiler_python_archive_count(const xxdecompiler_python_archive *a) { return a ? a->count : 0; }
xxdecompiler_status xxdecompiler_python_archive_member(const xxdecompiler_python_archive *a, size_t index, xxdecompiler_python_member *member)
{
    if (member) memset(member, 0, sizeof(*member));
    if (!a || index >= a->count || !member) return XXDECOMPILER_INVALID_ARGUMENT;
    member->name = a->entries[index].name; member->magic = a->entries[index].magic; member->size = a->entries[index].size;
    return XXDECOMPILER_OK;
}
uint32_t xxdecompiler_python_archive_member_magic(const xxdecompiler_python_archive *a, size_t index)
{
    if (!a || index >= a->count) return 0;
    const arc_entry *e = &a->entries[index];
    if (e->bare || e->encoding != 2) return e->magic;
    xx_io_memory_only_scope scope = {0};
    if (!xx_io_memory_only_begin(&scope, a->limits.max_member_bytes)) return 0;
    arc_work work = {arc_now(), a->limits.max_milliseconds, false};
    uint8_t *bytes = NULL;
    size_t size = 0;
    uint32_t magic = 0;
    if (arc_zip_plain(a, e, &bytes, &size, &work) == XXDECOMPILER_OK && size >= 4)
        magic = arc_magic(bytes);
    free(bytes);
    return xx_io_memory_only_end(&scope) ? magic : 0;
}
static xxdecompiler_status arc_read_member(const xxdecompiler_python_archive *a, size_t index, xxdecompiler_program **opened,
    const xxdecompiler_unit_options *options, const xxdecompiler_python_presentation *presentation, xxdecompiler_unit_result *result)
{
    arc_work work = {0};
    xxdecompiler_status s;
    uint8_t *data = NULL; size_t size = 0;
    xxdecompiler_program *program = NULL;
    xxdecompiler_open_options open = {sizeof(open), 1, true};
    xx_io_memory_only_scope scope = {0};
    const arc_entry *e = NULL;
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result)); result->struct_size = sizeof(*result); result->version = 1;
    s = XXDECOMPILER_INVALID_ARGUMENT;
    if (!a || index >= a->count || (options && (options->struct_size != sizeof(*options) || options->version != 1)) ||
        (presentation && (presentation->struct_size != sizeof(*presentation) || presentation->version != 1))) goto done;
    if (!xx_io_memory_only_begin(&scope, a->limits.max_member_bytes)) { s = XXDECOMPILER_OUT_OF_MEMORY; goto done; }
    e = &a->entries[index];
    /* Each request gets its own deadline. A slow earlier module or idle
     * time after indexing must not consume this member's budget. */
    work.started = arc_now(); work.milliseconds = a->limits.max_milliseconds;
    s = e->encoding == 2 ? arc_zip_plain(a, e, &data, &size, &work) : arc_plain(a, e, &data, &size, &work);
    if (s == XXDECOMPILER_INVALID_IMAGE && e->encoding == 2 && e->zip_method != 92 && e->zip_method != 99 &&
        !xx_zip_method_is_supported(e->zip_method)) {
        const char *name = e->zip_method == 12 ? " (BZip2)" : e->zip_method == 14 ? " (LZMA)" : "";
        snprintf(result->diagnostic, sizeof(result->diagnostic), "unsupported ZIP compression method %u%s", (unsigned)e->zip_method, name);
        s = XXDECOMPILER_UNSUPPORTED;
    }
    if (s != XXDECOMPILER_OK) goto done;
    if (e->bare && !e->magic) { s = XXDECOMPILER_UNSUPPORTED; goto done; }
    program = e->bare ? xxdecompiler_open_python_marshal(data, size, e->magic, &s) : xxdecompiler_open_memory(data, size, &open, &s);
    if (program && opened && !xxdecompiler_unit_count(program)) s = XXDECOMPILER_INVALID_IMAGE;
    if (program && !opened) s = xxdecompiler_decompile_python_unit(program, 0, options, presentation, result);
    if (arc_stop(NULL, &work)) { xxdecompiler_unit_result_free(result); s = XXDECOMPILER_LIMIT_REACHED; }
 done:
    free(data);
    if (scope.internal && !xx_io_memory_only_end(&scope)) { xxdecompiler_unit_result_free(result); s = XXDECOMPILER_LIMIT_REACHED; }
    result->struct_size = sizeof(*result); result->version = 1;
    result->status = s;
    if (work.stopped) {
        s = result->status = XXDECOMPILER_LIMIT_REACHED;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "archive member timed out after %u ms", (unsigned)work.milliseconds);
    } else if (s != XXDECOMPILER_OK && !result->diagnostic[0]) {
        if (e && e->bare && !e->magic)
            snprintf(result->diagnostic, sizeof(result->diagnostic), "archive member has no exact Python magic; provide an explicit override");
        else snprintf(result->diagnostic, sizeof(result->diagnostic), "archive member: %s", xxdecompiler_status_string(s));
    }
    if (opened && s == XXDECOMPILER_OK) *opened = program;
    else xxdecompiler_close(program);
    return s;
}
xxdecompiler_program *xxdecompiler_python_archive_open_member(const xxdecompiler_python_archive *a, size_t index, xxdecompiler_status *status)
{
    xxdecompiler_unit_result result = {0};
    xxdecompiler_program *program = NULL;
    const xxdecompiler_status s = arc_read_member(a, index, &program, NULL, NULL, &result);
    if (status) *status = s;
    return program;
}
xxdecompiler_status xxdecompiler_python_archive_decompile(const xxdecompiler_python_archive *a, size_t index,
    const xxdecompiler_unit_options *options, const xxdecompiler_python_presentation *presentation, xxdecompiler_unit_result *result)
{
    return arc_read_member(a, index, NULL, options, presentation, result);
}
