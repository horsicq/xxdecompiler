/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_H
#define XXDECOMPILER_PYTHON_H
#include "xxdecompiler.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Additive presentation options. Existing version 1 unit options are unchanged.
 * max_literal_bytes=0 keeps full literals. An omitted literal makes the whole
 * module an explicit fallback. lines adds original code/line metadata comments. */
typedef struct xxdecompiler_python_presentation {
    size_t struct_size;
    uint32_t version; /* 1 */
    size_t max_literal_bytes;
    bool lines;
} xxdecompiler_python_presentation;
xxdecompiler_status xxdecompiler_decompile_python_unit(const xxdecompiler_program *, size_t,
    const xxdecompiler_unit_options *, const xxdecompiler_python_presentation *, xxdecompiler_unit_result *);
/* Copied bare marshal input. magic is the low 16-bit CPython magic number
 * (for example 3531 for final 3.12), never a release number or a guessed opcode
 * table. No input code is executed. Strict unit validation still applies. */
xxdecompiler_program *xxdecompiler_open_python_marshal(const uint8_t *, size_t, uint32_t magic, xxdecompiler_status *);

/* Inventory a directory before invoking callbacks, sorted by relative path.
 * Only regular .pyc files are admitted. Links/reparse points are skipped.
 * Caps: 4096 files, 100000 entries examined, 64 directories deep, 16 MiB names.
 * Callbacks borrow names for the call. A traversal failure invokes none. */
typedef void (*xxdecompiler_python_directory_callback)(const char *path, const char *relative, void *context);
xxdecompiler_status xxdecompiler_python_walk_directory(const char *, size_t max_files,
    xxdecompiler_python_directory_callback, void *);

typedef struct xxdecompiler_python_archive xxdecompiler_python_archive;
typedef struct xxdecompiler_python_archive_limits {
    size_t struct_size;
    uint32_t version; /* 1; zero limit fields select defaults */
    size_t max_members; /* all records, including skipped data; default/hard cap 4096 */
    size_t max_member_bytes; /* default 16 MiB; hard cap 64 MiB */
    size_t max_total_bytes; /* declared/decoded unit bytes plus nested indexes; default/hard cap 256 MiB */
    uint32_t max_milliseconds; /* cooperative wall-clock budget from open until close, including idle time; default 30000, maximum 120000 */
    uint32_t magic; /* optional explicit magic for CArchive scripts without a nested PYZ header */
} xxdecompiler_python_archive_limits;
typedef struct xxdecompiler_python_member {
    const char *name; /* archive-relative, borrowed until archive close; never an output path */
    uint32_t magic; /* 0 for .pyc members until loaded; PYZ header magic for bare marshal */
    size_t size; /* validated declared size, or 0 when the format does not state it */
} xxdecompiler_python_member;
/* Open ZIP/egg/wheel (.pyc only), PYZ, or PyInstaller CArchive (code and
 * nested PYZ/ZIP). Input is copied, capped at 256 MiB. Entries use xxfclib readers.
 * Only indexes and compressed archive bytes are retained; individual code
 * objects are opened and freed by each decompile call. Read-only calls may run
 * concurrently. The immutable archive deadline is shared by all calls; close requires exclusivity.
 * The current xxfclib PYZ iterator also probes decoded sizes while indexing;
 * see docs/python.md and xxfclib_requests/J9-readers.md for that limitation. */
xxdecompiler_python_archive *xxdecompiler_python_archive_open_memory(const uint8_t *, size_t,
    const xxdecompiler_python_archive_limits *, xxdecompiler_status *);
xxdecompiler_python_archive *xxdecompiler_python_archive_open_file(const char *,
    const xxdecompiler_python_archive_limits *, xxdecompiler_status *);
void xxdecompiler_python_archive_close(xxdecompiler_python_archive *);
size_t xxdecompiler_python_archive_count(const xxdecompiler_python_archive *);
xxdecompiler_status xxdecompiler_python_archive_member(const xxdecompiler_python_archive *, size_t,
    xxdecompiler_python_member *);
/* Returns ordinary owned unit results, including named member decode failures.
 * No archive-derived path is ever opened. */
xxdecompiler_status xxdecompiler_python_archive_decompile(const xxdecompiler_python_archive *, size_t,
    const xxdecompiler_unit_options *, const xxdecompiler_python_presentation *, xxdecompiler_unit_result *);
#ifdef __cplusplus
}
#endif
#endif
