/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_source.h>
#if !XXDECOMPILER_ENABLE_X86
xxdecompiler_code_cache *xxdecompiler_code_cache_create(void)
{
    return NULL;
}
void xxdecompiler_code_cache_free(xxdecompiler_code_cache *c)
{
    (void)c;
}
void xxdecompiler_code_cache_ends(xxdecompiler_code_cache *c, const uint64_t *ends, size_t count)
{
    (void)c, (void)ends, (void)count;
}
#else
#include "xxdecompiler_x86_decode.h"
#include <xxdecompiler/xxdecompiler_dos_fp.h>
#include "xxdecompiler_pseudoc_x86_cache.h"
#include <stdlib.h>
#include <string.h>

#define DECODED_BITS 13u /* Places at first, */
#define DECODED_MOST 18u /* and at most (70 MB). */
#define ROOMS 6u
#define ROOM_SPAN 73728u /* What the largest scan asks for (xxdecompiler_pseudoc_x86_callee.c). */

typedef struct decoded {
    uint64_t address, segment;
    uint8_t code[15], size; /* size 0: free. */
    uint8_t mode;
    uint32_t length;
    cdisasm_instruction instruction;
} decoded;
#define KEPT 2048u
typedef struct kept {
    uint64_t key[4], round; /* round 0: free. */
} kept;
struct xxdecompiler_code_cache {
    decoded *instructions; /* 1 << decoded_bits places; the last one of a place stays. */
    unsigned decoded_bits;
    size_t replaced; /* Since the table has this size. */
    cdisasm_x86_decode_flags flags[3];
    bool flags_known[3];
    xdc_x86_body bodies[2];
    const uint64_t *ends; /* See xxdecompiler_code_cache_ends. */
    size_t end_count;
    xdc_x86_scan_room rooms[ROOMS]; /* Free ones, states NULL where there is none. */
    xdc_x86_tables tables;
    kept *scans; /* KEPT places, the last one of a place stays; `found` holds what each one found. */
    uint8_t *found;
    size_t found_size;
    kept *contracts; /* The same for xdc_x86_keep_contract. */
    uint8_t *agreed;
    size_t agreed_size;
};

xxdecompiler_code_cache *xxdecompiler_code_cache_create(void)
{
    return (xxdecompiler_code_cache *)calloc(1, sizeof(xxdecompiler_code_cache));
}
static void room_free(xdc_x86_scan_room *r)
{
    free(r->states);
    free(r->queue);
    free(r->touched);
    free(r->marks);
    memset(r, 0, sizeof(*r));
}
void xxdecompiler_code_cache_free(xxdecompiler_code_cache *c)
{
    if (!c) return;
    free(c->instructions);
    for (unsigned i = 0; i < 2; i++) xdc_x86_body_clear(c->bodies + i);
    for (unsigned i = 0; i < ROOMS; i++) room_free(c->rooms + i);
    free(c->scans);
    free(c->found);
    free(c->contracts);
    free(c->agreed);
    free(c);
}
void xxdecompiler_code_cache_ends(xxdecompiler_code_cache *c, const uint64_t *ends, size_t count)
{
    if (c) c->ends = ends, c->end_count = ends ? count : 0;
}
static bool listed_end(const xdc_x86_cache *c, uint64_t address)
{
    size_t low = 0, high = c->end_count;
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        if (c->ends[mid] == address) return true;
        if (c->ends[mid] < address) low = mid + 1;
        else high = mid;
    }
    return false;
}
bool xdc_x86_nothing_follows(const xdc_x86_cache *c, uint64_t address, const uint8_t *next, size_t size)
{
    if (!c || !c->end_count) return false;
    /* A second NOP fills up a call of an import that was bound to a direct one. */
    for (size_t i = 0; i < 3; i++) {
        if (listed_end(c, address + i)) return true;
        if (i >= size || next[i] != 0x90) return false;
    }
    return false;
}
static uint32_t decode(unsigned mode, uint64_t segment, const uint8_t *code, size_t size, uint64_t address, const cdisasm_x86_decode_flags *flags, cdisasm_instruction *d)
{
    return mode == 16 ? xdc_x86_decode_real(code, size, address, segment, flags, d) : xdc_x86_decode(mode, code, size, address, flags, d);
}
static decoded *place(const xdc_x86_cache *c, uint64_t address, uint64_t segment)
{
    return c->instructions + (size_t)(((address ^ segment << 7) * UINT64_C(0x9e3779b97f4a7c15)) >> (64 - c->decoded_bits));
}
/* Without memory for more the table stays as it is. */
static void grow(xdc_x86_cache *c)
{
    xdc_x86_cache larger = *c;
    c->replaced = 0;
    larger.decoded_bits = c->instructions ? c->decoded_bits + 1 : DECODED_BITS;
    if (larger.decoded_bits > DECODED_MOST) return;
    larger.instructions = (decoded *)calloc((size_t)1 << larger.decoded_bits, sizeof(*larger.instructions));
    if (!larger.instructions) return;
    for (size_t i = 0; c->instructions && i < (size_t)1 << c->decoded_bits; i++)
        if (c->instructions[i].size) *place(&larger, c->instructions[i].address, c->instructions[i].segment) = c->instructions[i];
    free(c->instructions);
    c->instructions = larger.instructions;
    c->decoded_bits = larger.decoded_bits;
}
uint32_t xdc_x86_cached_decode(xdc_x86_cache *c, unsigned mode, uint64_t segment, bool dos_fp_emulator, const uint8_t *code, size_t size, uint64_t address, cdisasm_instruction *d)
{
    cdisasm_x86_decode_flags own;
    const unsigned which = mode == 64 ? 2 : mode == 32 ? 1 : 0;
    if (mode != 16) segment = 0;
    else if (dos_fp_emulator && xxdecompiler_dos_fp_interrupt(code, size))
        return xxdecompiler_dos_decode_fp(code, size, address, d);
    if (!c) {
        if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, mode, &own) != CDISASM_STATUS_OK) return 0;
        return decode(mode, segment, code, size, address, &own, d);
    }
    if (!c->flags_known[which]) {
        if (cdisasm_x86_cpu_decode_flag_mask(CDISASM_CPU_X86, mode, c->flags + which) != CDISASM_STATUS_OK) return 0;
        c->flags_known[which] = true;
    }
    if (!c->instructions) grow(c);
    if (!c->instructions || !size || size > 15) return decode(mode, segment, code, size, address, c->flags + which, d);
    decoded *e = place(c, address, segment);
    if (e->size == size && e->address == address && e->mode == mode && e->segment == segment && !memcmp(e->code, code, size)) {
        *d = e->instruction;
        return e->length;
    }
    const uint32_t length = decode(mode, segment, code, size, address, c->flags + which, d);
    if (length && !d->last_error_id) { /* What a failure leaves in *d is not stated. */
        if (e->size && ++c->replaced > (size_t)1 << (c->decoded_bits - 2)) {
            grow(c);
            e = place(c, address, segment);
        }
        e->address = address;
        e->segment = segment;
        memcpy(e->code, code, size);
        e->size = (uint8_t)size;
        e->mode = (uint8_t)mode;
        e->length = length;
        e->instruction = *d;
    }
    return length;
}
void xdc_x86_body_clear(xdc_x86_body *b)
{
    free(b->code);
    free(b->valid);
    free(b->call_returns);
    free(b->instructions);
    free(b->target);
    memset(b, 0, sizeof(*b));
}
xdc_x86_body *xdc_x86_cached_bodies(xdc_x86_cache *c)
{
    return c ? c->bodies : NULL;
}
xdc_x86_tables xdc_x86_cache_tables(xdc_x86_cache *c, xdc_x86_tables tables)
{
    const xdc_x86_tables before = c ? c->tables : (xdc_x86_tables){0};
    if (!c) return before;
    /* The bodies kept were followed through the tables of before. The code
     * changes from copy to copy of one image, the tables in it do not. */
    bool same = before.count == tables.count && before.address == tables.address && before.size == tables.size;
    for (size_t i = 0; same && i < tables.count; i++)
        same = before.regions[i].data == tables.regions[i].data && before.regions[i].address == tables.regions[i].address && before.regions[i].size == tables.regions[i].size;
    if (!same && tables.code)
        for (unsigned i = 0; i < 2; i++) xdc_x86_body_clear(c->bodies + i);
    c->tables = tables;
    /* What the call around this one works on is still there as it was. */
    if (same && !tables.round && before.code == tables.code && before.valid == tables.valid) c->tables.round = before.round;
    return before;
}
static uint64_t digest(uint64_t h, const uint8_t *data, size_t size)
{
    h = (h ^ size) * UINT64_C(0x9e3779b97f4a7c15);
    if (!data) return h ^ 1;
    for (; size >= 8; data += 8, size -= 8) {
        uint64_t v;
        memcpy(&v, data, 8);
        h = (h ^ v) * UINT64_C(0x9e3779b97f4a7c15);
        h ^= h >> 32;
    }
    for (; size; data++, size--) h = (h ^ *data) * UINT64_C(0x100000001b3);
    return h ^ h >> 29;
}
static uint64_t contents(xdc_x86_cache *c)
{
    if (c->tables.round) return c->tables.round;
    uint64_t h = digest(c->tables.address, c->tables.code, c->tables.size);
    h = digest(h, c->tables.valid, c->tables.size);
    for (size_t i = 0; i < c->tables.count; i++) h = digest(h ^ c->tables.regions[i].address, c->tables.regions[i].data, c->tables.regions[i].size);
    return c->tables.round = h ? h : 1;
}
static size_t kept_place(const uint64_t key[4])
{
    uint64_t h = 0;
    for (unsigned i = 0; i < 4; i++) h = (h ^ key[i]) * UINT64_C(0x9e3779b97f4a7c15), h ^= h >> 29;
    return (size_t)(h % KEPT);
}
bool xdc_x86_kept_scan(xdc_x86_cache *c, const uint8_t *code, const uint64_t key[4], void *out, size_t size)
{
    if (!c || !c->scans || c->tables.code != code || c->found_size != size) return false;
    const size_t at = kept_place(key);
    if (c->scans[at].round != contents(c) || memcmp(c->scans[at].key, key, sizeof(c->scans[at].key))) return false;
    memcpy(out, c->found + at * size, size);
    return true;
}
void xdc_x86_keep_scan(xdc_x86_cache *c, const uint8_t *code, const uint64_t key[4], const void *found, size_t size)
{
    if (!c || !code || c->tables.code != code) return;
    if (!c->scans) {
        c->scans = (kept *)calloc(KEPT, sizeof(*c->scans));
        c->found = (uint8_t *)malloc(KEPT * size);
        c->found_size = size;
        if (!c->scans || !c->found) {
            free(c->scans);
            free(c->found);
            c->scans = NULL, c->found = NULL;
            return;
        }
    }
    if (c->found_size != size) return;
    const size_t at = kept_place(key);
    memcpy(c->scans[at].key, key, sizeof(c->scans[at].key));
    c->scans[at].round = contents(c);
    memcpy(c->found + at * size, found, size);
}
uint64_t xdc_x86_digest(uint64_t before, const void *data, size_t size) { return digest(before, (const uint8_t *)data, size); }
bool xdc_x86_kept_contract(xdc_x86_cache *c, const uint8_t *code, const uint64_t key[4], void *out, size_t size)
{
    if (!c || !c->contracts || c->tables.code != code || c->agreed_size != size) return false;
    const size_t at = kept_place(key);
    if (c->contracts[at].round != contents(c) || memcmp(c->contracts[at].key, key, sizeof(c->contracts[at].key))) return false;
    memcpy(out, c->agreed + at * size, size);
    return true;
}
void xdc_x86_keep_contract(xdc_x86_cache *c, const uint8_t *code, const uint64_t key[4], const void *found, size_t size)
{
    if (!c || !code || c->tables.code != code) return;
    if (!c->contracts) {
        kept *const contracts = (kept *)calloc(KEPT, sizeof(*contracts));
        uint8_t *const agreed = (uint8_t *)malloc(KEPT * size);
        if (!contracts || !agreed) {
            free(contracts);
            free(agreed);
            return;
        }
        c->contracts = contracts, c->agreed = agreed, c->agreed_size = size;
    }
    if (c->agreed_size != size) return;
    const size_t at = kept_place(key);
    memcpy(c->contracts[at].key, key, sizeof(c->contracts[at].key));
    c->contracts[at].round = contents(c);
    memcpy(c->agreed + at * size, found, size);
}
const xdc_x86_tables *xdc_x86_cached_tables(const xdc_x86_cache *c)
{
    return c && c->tables.code ? &c->tables : NULL;
}
bool xdc_x86_scan_take(xdc_x86_cache *c, size_t span, size_t element, xdc_x86_scan_room *out)
{
    for (unsigned i = 0; c && i < ROOMS; i++)
        if (c->rooms[i].states && c->rooms[i].span >= span) {
            *out = c->rooms[i];
            memset(c->rooms + i, 0, sizeof(c->rooms[i]));
            return true;
        }
    if (c && span < ROOM_SPAN) span = ROOM_SPAN; /* Serves every later one too. */
    out->span = span;
    out->states = calloc(span, element);
    out->queue = (uint32_t *)malloc((span + 1) * sizeof(*out->queue));
    out->touched = (uint32_t *)malloc((span + 1) * sizeof(*out->touched));
    out->marks = (unsigned char *)calloc(span, 1);
    if (out->states && out->queue && out->touched && out->marks) return true;
    room_free(out);
    return false;
}
void xdc_x86_scan_give(xdc_x86_cache *c, xdc_x86_scan_room *r, bool clean)
{
    for (unsigned i = 0; c && clean && i < ROOMS; i++)
        if (!c->rooms[i].states) {
            c->rooms[i] = *r;
            memset(r, 0, sizeof(*r));
            return;
        }
    room_free(r);
}
#endif
