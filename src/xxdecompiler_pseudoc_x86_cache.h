/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X86_CACHE_H
#define XXDECOMPILER_PSEUDOC_X86_CACHE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <cdisasm/cdisasm_x86.h>

/* Work on x86 code that is asked for again and again while one function, or
 * one image, is decompiled. Everything kept is found by its content (the
 * bytes, their address and the mode), never by where the bytes lie, so nothing
 * goes stale: one cache may serve any number of images, and copies of one with
 * bytes changed. One thread at a time. Wherever a cache is taken, NULL works
 * and means that nothing is kept. */
typedef struct xxdecompiler_code_cache xdc_x86_cache;

/* xdc_x86_decode() with every decoder flag of the mode, or for mode 16
 * xdc_x86_decode_real() with the given segment. Only the DOS emulator
 * convention consumes the operand bytes following an INT 34h..3Dh. */
uint32_t xdc_x86_cached_decode(xdc_x86_cache *, unsigned mode, uint64_t segment, bool dos_fp_emulator, const uint8_t *code, size_t size, uint64_t address, cdisasm_instruction *);

/* A function's instructions, as the call scans read them. */
typedef struct xdc_x86_body {
    uint8_t *code, *valid; /* Copies: what was decoded; valid may be NULL. */
    uint64_t *call_returns;
    size_t size, call_return_count;
    uint64_t address, segment;
    unsigned mode;
    cdisasm_instruction *instructions; /* Indexed by byte offset; opcode_size 0 when absent. */
    unsigned char *target;             /* A branch other than fallthrough enters here. */
    bool dos_fp_emulator;
} xdc_x86_body;
void xdc_x86_body_clear(xdc_x86_body *);
/* Two places, the one used last first; NULL without a cache. */
xdc_x86_body *xdc_x86_cached_bodies(xdc_x86_cache *);
/* `address` is where a call would return to, and `next` its byte or NULL: the
 * function ends there (or behind that one NOP), so the call never returns. */
bool xdc_x86_nothing_follows(const xdc_x86_cache *, uint64_t address, const uint8_t *next, size_t size);

/* What is read besides the code while a function is worked on, for its jump
 * tables: its image's code and the read-only data. None of it is copied. */
typedef struct xdc_x86_tables {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address;
    const struct xxdecompiler_pseudoc_readonly *regions;
    size_t count;
    uint64_t round; /* Of their contents, or 0: the cache's own, stated as 0. */
} xdc_x86_tables;
/* States them and gives back those before; without a cache none are known. */
xdc_x86_tables xdc_x86_cache_tables(xdc_x86_cache *, xdc_x86_tables);
const xdc_x86_tables *xdc_x86_cached_tables(const xdc_x86_cache *);

/* What a body's scan found: `key` says for which body and under which question.
 * The code must be that of the tables stated above; like all here it is found
 * by the contents of that code and those tables. */
bool xdc_x86_kept_scan(xdc_x86_cache *, const uint8_t *code, const uint64_t key[4], void *out, size_t size);
void xdc_x86_keep_scan(xdc_x86_cache *, const uint8_t *code, const uint64_t key[4], const void *found, size_t size);
/* The same for what functions that end in virtual calls take (xxdecompiler_source_cpp.c): without it each is
 * read again for every way that leads to it. */
bool xdc_x86_kept_contract(xdc_x86_cache *, const uint8_t *code, const uint64_t key[4], void *out, size_t size);
void xdc_x86_keep_contract(xdc_x86_cache *, const uint8_t *code, const uint64_t key[4], const void *found, size_t size);
uint64_t xdc_x86_digest(uint64_t before, const void *data, size_t size);

/* Buffers of one callee scan: `states` has `span` elements of `element` bytes
 * and, like `marks`, is all zero when taken. Whoever clears what he set gives
 * them back with `clean`. */
typedef struct xdc_x86_scan_room {
    void *states;
    uint32_t *queue, *touched; /* span + 1 elements. */
    unsigned char *marks;
    size_t span;
} xdc_x86_scan_room;
bool xdc_x86_scan_take(xdc_x86_cache *, size_t span, size_t element, xdc_x86_scan_room *);
void xdc_x86_scan_give(xdc_x86_cache *, xdc_x86_scan_room *, bool clean);
#endif
