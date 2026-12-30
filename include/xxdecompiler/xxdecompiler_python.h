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
/* Diagnose a failed .pyc read. Returns a static reason with a byte
 * offset (first missing byte for truncation), or NULL if undetermined. */
const char *xxdecompiler_python_pyc_error(const uint8_t *bytes, size_t size, size_t *offset);
/* Copied bare marshal input. magic is the low 16-bit CPython magic number
 * (for example 3531 for final 3.12), never a release number or a guessed opcode
 * table. No input code is executed. Strict unit validation still applies. */
xxdecompiler_program *xxdecompiler_open_python_marshal(const uint8_t *, size_t, uint32_t magic, xxdecompiler_status *);

/* Inventory a directory before invoking callbacks, sorted by relative path.
 * Only regular .pyc files are admitted. Links/reparse points are skipped.
 * max_files must be between 1 and 4096 inclusive. The function returns
 * XXDECOMPILER_INVALID_ARGUMENT for 0 or any value above 4096.
 * Caps: 100000 entries examined, 64 directories deep, 16 MiB names.
 * Callbacks borrow names for the call. A traversal failure invokes none. */
typedef void (*xxdecompiler_python_directory_callback)(const char *path, const char *relative, void *context);
xxdecompiler_status xxdecompiler_python_walk_directory(const char *, size_t max_files,
    xxdecompiler_python_directory_callback, void *);
/* With omitted, inventory the whole directory under the same traversal caps,
 * then visit the first max_files sorted names. Return OK and set *omitted to
 * the number beyond that prefix. Errors give no callbacks and zero omitted.
 * NULL selects the strict behavior of xxdecompiler_python_walk_directory. */
xxdecompiler_status xxdecompiler_python_walk_directory_prefix(const char *, size_t max_files,
    xxdecompiler_python_directory_callback, void *, size_t *omitted);

typedef struct xxdecompiler_python_archive xxdecompiler_python_archive;
typedef struct xxdecompiler_python_archive_limits {
    size_t struct_size;
    uint32_t version; /* 1; zero limit fields select defaults */
    size_t max_members; /* Python modules, including nested modules; default/hard cap 4096 */
    size_t max_member_bytes; /* default 16 MiB; hard cap 64 MiB */
    size_t max_total_bytes; /* declared/decoded unit bytes plus nested indexes; default/hard cap 256 MiB */
    uint32_t max_milliseconds; /* cooperative budget for indexing and separately for each member; default 30000, maximum 120000 */
    uint32_t magic; /* optional explicit magic for CArchive scripts without a nested PYZ header */
} xxdecompiler_python_archive_limits;
typedef struct xxdecompiler_python_member {
    const char *name; /* archive-relative, borrowed until archive close; never an output path */
    uint32_t magic; /* 0 for .pyc members until loaded; PYZ header magic for bare marshal */
    size_t size; /* declared or measured decoded size in bytes, or 0 if unknown */
} xxdecompiler_python_member;
/* Open ZIP/egg/wheel (.pyc only), PYZ, or PyInstaller CArchive (code and
 * nested PYZ/ZIP). Input is copied, capped at 256 MiB. Entries use xxfclib readers.
 * Only indexes and compressed archive bytes are retained; individual code
 * objects are opened and freed by each decompile call. Read-only calls may run
 * concurrently. Each member request starts its own timer. Close requires exclusivity.
 * PYZ indexes omit decoded sizes. During open, xxfclib inflates each
 * non-directory member to measure its size, even if it is never selected.
 * This temporary allocation precedes the max_member_bytes and max_total_bytes
 * checks. The reader discards the decoded bytes, so decompiling a member
 * decodes it again. */
xxdecompiler_python_archive *xxdecompiler_python_archive_open_memory(const uint8_t *, size_t,
    const xxdecompiler_python_archive_limits *, xxdecompiler_status *);
xxdecompiler_python_archive *xxdecompiler_python_archive_open_file(const char *,
    const xxdecompiler_python_archive_limits *, xxdecompiler_status *);
void xxdecompiler_python_archive_close(xxdecompiler_python_archive *);
size_t xxdecompiler_python_archive_count(const xxdecompiler_python_archive *);
xxdecompiler_status xxdecompiler_python_archive_member(const xxdecompiler_python_archive *, size_t,
    xxdecompiler_python_member *);
/* Open one Python program for code-object enumeration. The caller owns
 * the independent program and releases it with xxdecompiler_close. */
xxdecompiler_program *xxdecompiler_python_archive_open_member(const xxdecompiler_python_archive *, size_t, xxdecompiler_status *);
/* Probe a member's exact Python magic for inventory display. ZIP members
 * are decoded on demand. Zero means unavailable or invalid. */
uint32_t xxdecompiler_python_archive_member_magic(const xxdecompiler_python_archive *, size_t);
/* Returns ordinary owned unit results, including named member decode failures.
 * No archive-derived path is ever opened. */
xxdecompiler_status xxdecompiler_python_archive_decompile(const xxdecompiler_python_archive *, size_t,
    const xxdecompiler_unit_options *, const xxdecompiler_python_presentation *, xxdecompiler_unit_result *);
#ifdef __cplusplus
}
#endif
#endif
