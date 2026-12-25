/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_rawprint.h"
#include "xxdecompiler_pseudoc_memory.h"
#include "xxdecompiler_internal.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAW_NONE UINT32_MAX
#define RAW_MAX_PIECES 8

typedef enum raw_space {
    RAW_CONST,
    RAW_REGISTER,
    RAW_RAM,
    RAW_STACK,
    RAW_UNIQUE,
    RAW_JOIN
} raw_space;

/* An SSA varnode: storage plus the operation that defined it. */
typedef struct raw_varnode {
    raw_space space;
    uint64_t offset;  /* Constant bits, register variable, or byte address. */
    unsigned size;    /* Bytes. */
    bool input;       /* Received by this function: printed "(i)". */
    bool unbound;     /* No defining operation at all: printed "(free)". */
    uint64_t address; /* Defining operation. */
    uint32_t sequence;
    unsigned char variable, shift; /* RAW_REGISTER naming. */
    unsigned pieces[RAW_MAX_PIECES];
    unsigned piece_count; /* RAW_JOIN. */
} raw_varnode;

/* A memory location: one maximal range of overlapping accesses. */
typedef struct raw_location {
    raw_space space; /* RAW_RAM or RAW_STACK. */
    uint64_t offset;
    unsigned size;
    unsigned entry;   /* Varnode received at function entry. */
    unsigned current; /* Varnode holding the value here. */
} raw_location;

typedef struct raw_printer {
    const xdc_ir_graph *g;
    const xdc_raw_print_options *o;
    xxdecompiler_result *result;
    xdc_buffer text;
    xdc_memory memory;
    raw_varnode *varnodes;
    size_t varnode_count, varnode_capacity;
    raw_location *locations;
    size_t location_count;
    unsigned *node_varnode; /* Per node. */
    unsigned *operands;     /* One printed operation's operand list. */
    size_t operand_capacity;
    unsigned char *access; /* Per node: 0 none, RAW_RAM or RAW_STACK. */
    uint64_t *access_offset;
    unsigned *access_bytes;
    unsigned *block_state; /* location_count per block: value on exit. */
    uint32_t *order;       /* Blocks in reverse postorder. */
    size_t order_count;
    struct raw_insert {
        uint64_t address;
        uint32_t next;
    } *inserts; /* Next free sequence per address. */
    size_t insert_count, insert_capacity;
    xdc_memory_address stack_address; /* Template for a frame query: the root and width. */
    bool stack_address_seen, stack_address_valid;
    const char *error;
    uint64_t error_address;
    bool out_of_memory; /* The recorded failure is an allocation, not a shape. */
} raw_printer;

static bool raw_fail(raw_printer *p, const char *error, uint64_t address)
{
    if (!p->error) {
        p->error = error;
        p->error_address = address;
    }
    return false;
}
/* An allocation failure is a resource limit, not an unsupported construct:
 * the caller is told which of the two it is. */
static bool raw_oom(raw_printer *p, const char *error)
{
    p->out_of_memory = true;
    return raw_fail(p, error, 0);
}
/* Stack offsets are modular: compare them as signed displacements so that a
 * range below the incoming stack pointer does not wrap past it. */
static int64_t raw_signed(const raw_printer *p, uint64_t offset)
{
    unsigned bits = p->o->address_bits;
    if (bits >= 64) return (int64_t)offset;
    uint64_t sign = UINT64_C(1) << (bits - 1);
    return (int64_t)((offset ^ sign) - sign);
}
static uint64_t raw_mask(const raw_printer *p)
{
    return p->o->address_bits >= 64 ? UINT64_MAX : (UINT64_C(1) << p->o->address_bits) - 1;
}
/* The largest displacement this address space has: raw_signed cuts there, so
 * a range reaching it is where the comparisons stop telling the truth. */
static int64_t raw_displacement_limit(const raw_printer *p)
{
    return p->o->address_bits >= 64 ? INT64_MAX : (int64_t)((UINT64_C(1) << (p->o->address_bits - 1)) - 1);
}
static unsigned raw_add(raw_printer *p, raw_varnode v)
{
    if (p->varnode_count == p->varnode_capacity) {
        size_t want = p->varnode_capacity ? p->varnode_capacity * 2 : 128;
        raw_varnode *grown = realloc(p->varnodes, want * sizeof(*grown));
        if (!grown) {
            raw_oom(p, "cannot allocate raw varnodes");
            return RAW_NONE;
        }
        p->varnodes = grown;
        p->varnode_capacity = want;
    }
    p->varnodes[p->varnode_count] = v;
    return (unsigned)p->varnode_count++;
}
static uint32_t raw_insert_sequence(raw_printer *p, uint64_t address);
static unsigned raw_constant(raw_printer *p, uint64_t value, unsigned bytes)
{
    raw_varnode v;
    memset(&v, 0, sizeof(v));
    v.space = RAW_CONST;
    v.offset = value;
    v.size = bytes ? bytes : 1;
    v.input = true;
    return raw_add(p, v);
}
/* The varnode a node defines, naming its register when the lifter reported one. */
static unsigned raw_node_varnode(raw_printer *p, xdc_ir_id id)
{
    const xdc_ir_node *n = p->g->nodes + id;
    raw_varnode v;
    memset(&v, 0, sizeof(v));
    v.size = n->type.bits ? (n->type.bits + 7) / 8 : 0;
    v.address = n->origin.address;
    v.sequence = n->origin.sequence;
    /* A merge is not one of the instruction's operations: the lifter labels
     * every merge in a block alike, so this dump gives each one its own
     * sequence, as it does for the merges it inserts itself. */
    if (n->op == XDC_IR_PHI) v.sequence = raw_insert_sequence(p, v.address);
    /* A value this function receives belongs to the variable whose incoming
     * value it is, whatever a later instruction copies it into. */
    bool entry = false;
    for (size_t k = 0; k < p->g->variable_count && !entry; k++)
        if (xdc_ir_resolve(p->g, p->g->initial[k]) == id) {
            entry = true;
            v.input = true;
            if (k < p->o->register_variables) {
                v.space = RAW_REGISTER;
                v.variable = (unsigned char)k;
                v.shift = 0;
                v.offset = k;
                v.size = p->g->variable_bits[k] / 8;
            } else v.space = RAW_UNIQUE, v.offset = 0x10000000u + id;
        }
    const xdc_raw_storage *s = p->o->storage && id < p->o->storage_count ? p->o->storage + id : NULL;
    if (!entry && s && s->valid && s->bits && s->bits % 8 == 0) {
        v.space = RAW_REGISTER;
        v.variable = s->variable;
        v.shift = s->shift;
        v.size = s->bits / 8;
        v.offset = s->variable;
    } else if (!entry) v.space = RAW_UNIQUE, v.offset = 0x10000000u + id;
    if (n->op == XDC_IR_PARAMETER || n->op == XDC_IR_STACK_ADDRESS) v.input = true;
    /* A value a call destroys, or one no operation here defines, is Ghidra's
     * free varnode: it has no defining operation to name, and claiming one
     * would point at an operation this dump never prints. */
    if (!entry && (n->op == XDC_IR_UNDEFINED || n->op == XDC_IR_SEGMENT_BASE || n->block == XDC_IR_NONE)) v.unbound = true;
    if (n->op == XDC_IR_STACK_ADDRESS && p->o->sp_variable < p->o->register_variables) {
        v.space = RAW_REGISTER;
        v.variable = (unsigned char)p->o->sp_variable;
        v.offset = p->o->sp_variable;
        v.shift = 0;
        v.size = p->g->variable_bits[p->o->sp_variable] / 8;
    }
    return raw_add(p, v);
}
static const char *raw_register_name(const raw_printer *p, const raw_varnode *v)
{
    if (!p->o->register_names || v->variable >= p->o->register_variables) return NULL;
    unsigned class = v->size >= 8 ? XDC_RAW_NAME_64 : v->size == 4 ? XDC_RAW_NAME_32 : v->size == 2 ? XDC_RAW_NAME_16 : v->shift ? XDC_RAW_NAME_8HIGH : XDC_RAW_NAME_8;
    return p->o->register_names[v->variable * XDC_RAW_NAME_CLASSES + class];
}
static bool raw_print_storage(raw_printer *p, unsigned id)
{
    const raw_varnode *v = p->varnodes + id;
    switch (v->space) {
        case RAW_CONST:
            /* Ghidra shows a constant's size unless it is the usual four bytes;
             * a zero constant always shows it. */
            if (!xdc_printf(&p->text, "#0x%" PRIx64, v->offset)) return false;
            return (v->size == 4 && v->offset) || xdc_printf(&p->text, ":%u", v->size);
        case RAW_REGISTER: {
            const char *name = raw_register_name(p, v);
            if (name) return xdc_append(&p->text, name);
            return xdc_printf(&p->text, "reg0x%08" PRIx64 ":%u", v->offset, v->size);
        }
        case RAW_RAM: return xdc_printf(&p->text, "r0x%08" PRIx64 ":%u", v->offset, v->size);
        case RAW_STACK: return xdc_printf(&p->text, "s0x%08" PRIx64 ":%u", v->offset, v->size);
        case RAW_UNIQUE: return xdc_printf(&p->text, "u0x%08" PRIx64 ":%u", v->offset, v->size);
        case RAW_JOIN:
            if (!xdc_append(&p->text, "j{")) return false;
            for (unsigned k = 0; k < v->piece_count; k++) {
                const raw_varnode *piece = p->varnodes + v->pieces[k];
                if (k && !xdc_append(&p->text, ",")) return false;
                /* A join names its pieces by address, so each must have one. */
                if (piece->space != RAW_RAM && piece->space != RAW_STACK) return raw_fail(p, "a join piece has no address space", 0);
                if (!xdc_printf(&p->text, "%s0x%08" PRIx64, piece->space == RAW_STACK ? "s" : "r", piece->offset)) return false;
            }
            return xdc_append(&p->text, "}");
    }
    return raw_fail(p, "unsupported raw varnode space", 0);
}
static bool raw_print_varnode(raw_printer *p, unsigned id)
{
    if (id == RAW_NONE) return raw_fail(p, "raw operand has no varnode", 0);
    const raw_varnode *v = p->varnodes + id;
    if (!raw_print_storage(p, id)) return false;
    if (v->space == RAW_CONST) return true;
    if (v->input) return xdc_append(&p->text, "(i)");
    if (v->unbound) return xdc_append(&p->text, "(free)");
    return xdc_printf(&p->text, "(0x%08" PRIx64 ":%u)", v->address, v->sequence);
}
static bool raw_begin(raw_printer *p, unsigned out)
{
    if (!xdc_append(&p->text, "  ")) return false;
    if (out == RAW_NONE) return true;
    return raw_print_varnode(p, out) && xdc_append(&p->text, " = ");
}
/* out = NAME(in, ...) */
static bool raw_named(raw_printer *p, unsigned out, const char *name, const unsigned *inputs, unsigned count)
{
    if (!raw_begin(p, out) || !xdc_printf(&p->text, "%s(", name)) return false;
    for (unsigned k = 0; k < count; k++)
        if ((k && !xdc_append(&p->text, ",")) || !raw_print_varnode(p, inputs[k])) return false;
    return xdc_append(&p->text, ")\n");
}
static bool raw_infix(raw_printer *p, unsigned out, const char *op, unsigned a, unsigned b)
{
    return raw_begin(p, out) && raw_print_varnode(p, a) && xdc_printf(&p->text, " %s ", op) && raw_print_varnode(p, b) && xdc_append(&p->text, "\n");
}
static bool raw_copy(raw_printer *p, unsigned out, unsigned in)
{
    return raw_begin(p, out) && raw_print_varnode(p, in) && xdc_append(&p->text, "\n");
}
/* Ghidra spells a truncation SUB<in><out> and a concatenation CONCAT<a><b>. */
static bool raw_subpiece(raw_printer *p, unsigned out, unsigned in, unsigned byte_offset)
{
    char name[32];
    snprintf(name, sizeof(name), "SUB%u%u", p->varnodes[in].size, p->varnodes[out].size);
    unsigned offset = raw_constant(p, byte_offset, 4);
    if (offset == RAW_NONE) return false;
    unsigned inputs[2] = {in, offset};
    return raw_named(p, out, name, inputs, 2);
}
static bool raw_piece(raw_printer *p, unsigned out, unsigned high, unsigned low)
{
    char name[32];
    snprintf(name, sizeof(name), "CONCAT%u%u", p->varnodes[high].size, p->varnodes[low].size);
    unsigned inputs[2] = {high, low};
    return raw_named(p, out, name, inputs, 2);
}
static bool raw_indirect(raw_printer *p, unsigned out, unsigned in, uint64_t address, uint32_t sequence)
{
    return raw_begin(p, out) && raw_print_varnode(p, in) && xdc_printf(&p->text, " [] i0x%08" PRIx64 ":%u\n", address, sequence);
}
/* Byte width of a memory access: the loaded type, or the stored value's. */
static unsigned raw_access_bits(const raw_printer *p, const xdc_ir_node *n)
{
    if (n->op == XDC_IR_LOAD) return n->type.bits;
    return n->input_count > 2 ? p->g->nodes[n->inputs[2]].type.bits : 0;
}
/* Classify every reachable access: a proven constant address names a ram
 * location, a proven incoming-stack-relative address a stack location. */
static bool raw_classify(raw_printer *p)
{
    const xdc_ir_graph *g = p->g;
    for (size_t i = 0; i < g->node_count; i++) {
        const xdc_ir_node *n = g->nodes + i;
        if (n->op != XDC_IR_LOAD && n->op != XDC_IR_STORE) continue;
        if (n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        if (xdc_ir_resolve(g, (xdc_ir_id)i) != i) continue;
        unsigned bits = raw_access_bits(p, n);
        if (!bits || bits % 8 || bits > 8 * RAW_MAX_PIECES) return raw_fail(p, "memory access is not a bounded byte-sized value", n->origin.address);
        xdc_memory_address address;
        if (!xdc_memory_resolve_address(&p->memory, n->inputs[1], &address))
            return raw_fail(p, p->memory.error ? p->memory.error : "memory address proof", n->origin.address);
        if (address.kind == XDC_MEMORY_ABSOLUTE) {
            p->access[i] = RAW_RAM;
            p->access_offset[i] = address.offset;
        } else if (address.kind == XDC_MEMORY_STACK_RELATIVE) {
            p->access[i] = RAW_STACK;
            p->access_offset[i] = address.offset;
            /* Keep one frame root to ask the memory proof about a slot; more
             * than one root leaves every call conservatively clobbering. */
            if (!p->stack_address_seen) p->stack_address = address, p->stack_address_seen = p->stack_address_valid = true;
            else if (p->stack_address.base != address.base) p->stack_address_valid = false;
        } else {
            /* An address held in memory still resolves once its store forwards. */
            xdc_pc_bitvector facts;
            if (!xdc_memory_value_facts(&p->memory, n->inputs[1], &facts))
                return raw_fail(p, p->memory.error ? p->memory.error : "memory address value proof", n->origin.address);
            if (!xdc_pc_bits_constant(facts)) return raw_fail(p, "memory access has no proven location", n->origin.address);
            p->access[i] = RAW_RAM;
            p->access_offset[i] = facts.value & raw_mask(p);
        }
        /* Intervals here are signed displacements with a byte count added,
         * so a range may not cross the cut where raw_signed turns negative:
         * the locations on the far side of it would be compared as if they
         * were a whole address space away, and two that overlap would look
         * independent. At 64 bits the addition itself must also stay
         * representable. Every other range is a location. */
        int64_t at = raw_signed(p, p->access_offset[i]), edge = raw_displacement_limit(p);
        bool beyond = p->o->address_bits >= 64 ? at > edge - (int64_t)(bits / 8) : at + (int64_t)(bits / 8) > edge + 1;
        if (beyond) return raw_fail(p, "memory location is not representable", n->origin.address);
        p->access_bytes[i] = bits / 8;
    }
    return true;
}
/* One location per maximal range of overlapping accesses. Stack ranges never
 * span the incoming stack pointer: below it is this frame, at and above it the
 * caller's own storage, and Ghidra keeps those apart. */
static bool raw_locations(raw_printer *p)
{
    const xdc_ir_graph *g = p->g;
    size_t count = 0;
    for (size_t i = 0; i < g->node_count; i++)
        if (p->access[i]) count++;
    if (!count) return true;
    p->locations = calloc(count * 2, sizeof(*p->locations));
    if (!p->locations) return raw_oom(p, "cannot allocate raw locations");
    uint64_t sign = p->o->address_bits >= 64 ? (UINT64_C(1) << 63) : (UINT64_C(1) << (p->o->address_bits - 1));
    for (size_t i = 0; i < g->node_count; i++) {
        if (!p->access[i]) continue;
        uint64_t start = p->access_offset[i];
        unsigned bytes = p->access_bytes[i];
        /* Split a stack range at the incoming stack pointer. */
        uint64_t pieces[2][2];
        unsigned piece_count = 1;
        pieces[0][0] = start;
        pieces[0][1] = bytes;
        if (p->access[i] == RAW_STACK && (start & sign) && bytes > ((0 - start) & raw_mask(p))) {
            uint64_t below = (0 - start) & raw_mask(p);
            pieces[0][0] = start;
            pieces[0][1] = below;
            pieces[1][0] = 0;
            pieces[1][1] = bytes - below;
            piece_count = 2;
        }
        for (unsigned k = 0; k < piece_count; k++) {
            int64_t from = raw_signed(p, pieces[k][0]), to = from + (int64_t)pieces[k][1];
            bool merged = false;
            for (size_t q = 0; q < p->location_count; q++) {
                raw_location *loc = p->locations + q;
                if (loc->space != p->access[i]) continue;
                int64_t lfrom = raw_signed(p, loc->offset), lto = lfrom + (int64_t)loc->size;
                if (to <= lfrom || from >= lto) continue;
                if ((loc->space == RAW_STACK) && ((from < 0) != (lfrom < 0))) continue;
                int64_t start2 = from < lfrom ? from : lfrom, end2 = to > lto ? to : lto;
                if (end2 - start2 > 8 * RAW_MAX_PIECES) return raw_fail(p, "overlapping accesses exceed one location", 0);
                loc->offset = (uint64_t)start2 & raw_mask(p);
                loc->size = (unsigned)(end2 - start2);
                merged = true;
                break;
            }
            if (!merged) {
                raw_location *loc = p->locations + p->location_count++;
                loc->space = p->access[i];
                loc->offset = (uint64_t)from & raw_mask(p);
                loc->size = (unsigned)pieces[k][1];
                loc->entry = loc->current = RAW_NONE;
            }
        }
    }
    /* Merging may have made two records overlap; fold them until stable. */
    for (bool again = true; again;) {
        again = false;
        for (size_t a = 0; a < p->location_count && !again; a++)
            for (size_t b = a + 1; b < p->location_count && !again; b++) {
                raw_location *x = p->locations + a, *y = p->locations + b;
                if (x->space != y->space) continue;
                int64_t xf = raw_signed(p, x->offset), xt = xf + (int64_t)x->size;
                int64_t yf = raw_signed(p, y->offset), yt = yf + (int64_t)y->size;
                if (yt <= xf || yf >= xt) continue;
                if ((x->space == RAW_STACK) && ((xf < 0) != (yf < 0))) continue;
                int64_t from = xf < yf ? xf : yf, to = xt > yt ? xt : yt;
                if (to - from > 8 * RAW_MAX_PIECES) return raw_fail(p, "overlapping accesses exceed one location", 0);
                x->offset = (uint64_t)from & raw_mask(p);
                x->size = (unsigned)(to - from);
                p->locations[b] = p->locations[--p->location_count];
                again = true;
            }
    }
    for (size_t q = 0; q < p->location_count; q++) {
        raw_location *loc = p->locations + q;
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.space = loc->space;
        v.offset = loc->offset;
        v.size = loc->size;
        v.input = true;
        loc->entry = loc->current = raw_add(p, v);
        if (loc->entry == RAW_NONE) return false;
    }
    return true;
}
/* Locations covering an access, most significant (highest address) first. */
static unsigned raw_cover(raw_printer *p, unsigned char space, uint64_t offset, unsigned bytes, size_t *found, unsigned limit, uint64_t address)
{
    unsigned count = 0;
    int64_t start = raw_signed(p, offset), end = start + (int64_t)bytes;
    for (size_t q = 0; q < p->location_count; q++) {
        const raw_location *loc = p->locations + q;
        if (loc->space != space) continue;
        int64_t lstart = raw_signed(p, loc->offset);
        if (lstart + (int64_t)loc->size <= start || lstart >= end) continue;
        /* The caller sees "no location"; say which limit was reached. */
        if (count == limit) {
            raw_fail(p, "an access covers more locations than one varnode carries", address);
            return 0;
        }
        found[count++] = q;
    }
    /* Most significant first: on a little-endian target the higher address. */
    for (unsigned a = 0; a + 1 < count; a++)
        for (unsigned b = a + 1; b < count; b++) {
            int64_t x = raw_signed(p, p->locations[found[a]].offset);
            int64_t y = raw_signed(p, p->locations[found[b]].offset);
            if (y > x) {
                size_t t = found[a];
                found[a] = found[b];
                found[b] = t;
            }
        }
    return count;
}
/* The operand list of the operation being printed. One list is live at a
 * time: operands are collected, then printed, and nothing collects another
 * operation's operands in between. */
static unsigned *raw_operands(raw_printer *p, size_t count)
{
    if (count > p->operand_capacity) {
        size_t want = p->operand_capacity ? p->operand_capacity : 32;
        while (want < count) want *= 2;
        unsigned *grown = realloc(p->operands, want * sizeof(*grown));
        if (!grown) {
            raw_oom(p, "cannot allocate raw operands");
            return NULL;
        }
        p->operands = grown;
        p->operand_capacity = want;
    }
    return p->operands;
}
/* An operation this dump must insert to state the flow faithfully sits at an
 * instruction's address without being one of that instruction's operations,
 * so it takes a sequence above all of them. Each one takes its own sequence:
 * a varnode has exactly one definition, so two of them sharing a label would
 * name two different values the same. */
static uint32_t raw_insert_sequence(raw_printer *p, uint64_t address)
{
    for (size_t k = 0; k < p->insert_count; k++)
        if (p->inserts[k].address == address) return p->inserts[k].next++;
    if (p->insert_count == p->insert_capacity) {
        size_t want = p->insert_capacity ? p->insert_capacity * 2 : 16;
        struct raw_insert *grown = realloc(p->inserts, want * sizeof(*grown));
        if (!grown) {
            raw_oom(p, "cannot allocate raw sequence numbers");
            return 0;
        }
        p->inserts = grown;
        p->insert_capacity = want;
    }
    uint32_t next = 0;
    for (size_t i = 0; i < p->g->node_count; i++)
        if (p->g->nodes[i].origin.address == address && p->g->nodes[i].origin.sequence >= next) next = p->g->nodes[i].origin.sequence + 1;
    p->inserts[p->insert_count].address = address;
    p->inserts[p->insert_count].next = next + 1;
    p->insert_count++;
    return next;
}
/* The value a read of (space, offset, bytes) observes. */
static unsigned raw_read(raw_printer *p, unsigned char space, uint64_t offset, unsigned bytes, uint64_t address)
{
    size_t found[RAW_MAX_PIECES];
    unsigned count = raw_cover(p, space, offset, bytes, found, RAW_MAX_PIECES, address);
    if (!count) {
        raw_fail(p, "read has no location", address);
        return RAW_NONE;
    }
    unsigned parts[RAW_MAX_PIECES];
    unsigned part_count = 0;
    int64_t want = raw_signed(p, offset), want_end = want + (int64_t)bytes;
    int64_t expect = want_end; /* The high end the next piece must reach. */
    for (unsigned k = 0; k < count; k++) {
        const raw_location *loc = p->locations + found[k];
        int64_t base = raw_signed(p, loc->offset), top = base + (int64_t)loc->size;
        int64_t from = base > want ? base : want, to = top < want_end ? top : want_end;
        /* The locations are ordered most significant first, so each piece
         * must end where the previous one began, and the last must reach the
         * start of the read: a gap between them is not a value. */
        if (to != expect) {
            raw_fail(p, "read crosses a gap between locations", address);
            return RAW_NONE;
        }
        expect = from;
        unsigned value = loc->current;
        if (from != base || to - from != (int64_t)loc->size) {
            /* A narrower slice of this location: Ghidra derives it where the
             * location was defined, so the piece carries that definition. */
            raw_varnode piece = p->varnodes[value];
            unsigned shift = (unsigned)(from - base), size = (unsigned)(to - from);
            if (piece.space == RAW_CONST) {
                /* Known bits: the slice of a constant is that constant. */
                uint64_t bits = shift >= 8 ? 0 : piece.offset >> (shift * 8);
                if (size < 8) bits &= (UINT64_C(1) << (size * 8)) - 1;
                value = raw_constant(p, bits, size);
                if (value == RAW_NONE) return RAW_NONE;
                parts[part_count++] = value;
                continue;
            }
            raw_varnode v;
            memset(&v, 0, sizeof(v));
            v.space = loc->space;
            v.offset = (uint64_t)from & raw_mask(p);
            v.size = size;
            /* The value sliced is either defined by an operation, or one this
             * function receives, whose definition point is the entry. An
             * operation output is never (i): that states the opposite. */
            v.address = piece.input ? p->o->address : piece.address;
            v.sequence = raw_insert_sequence(p, v.address);
            unsigned out = raw_add(p, v);
            if (out == RAW_NONE || !raw_subpiece(p, out, value, shift)) return RAW_NONE;
            value = out;
        }
        parts[part_count++] = value;
    }
    if (expect != want) {
        raw_fail(p, "read reaches past its locations", address);
        return RAW_NONE;
    }
    if (part_count == 1) return parts[0];
    /* Several locations: a join varnode assembled most significant first. The
     * assembly belongs where its pieces exist, which is the entry only when
     * every piece is a value this function receives. */
    uint64_t at = p->o->address;
    for (unsigned k = 0; k < part_count; k++)
        if (!p->varnodes[parts[k]].input) at = address;
    unsigned value = parts[part_count - 1];
    for (unsigned k = part_count - 1; k-- > 0;) {
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.size = p->varnodes[parts[k]].size + p->varnodes[value].size;
        v.address = at;
        v.sequence = raw_insert_sequence(p, at);
        if (k == 0) {
            v.space = RAW_JOIN;
            v.piece_count = part_count;
            for (unsigned q = 0; q < part_count; q++) v.pieces[q] = parts[q];
        } else v.space = RAW_UNIQUE, v.offset = 0x20000000u + p->varnode_count;
        unsigned out = raw_add(p, v);
        if (out == RAW_NONE || !raw_piece(p, out, parts[k], value)) return RAW_NONE;
        value = out;
    }
    return value;
}
/* A write of value to (space, offset, bytes), at this instruction. */
static bool raw_write(raw_printer *p, unsigned char space, uint64_t offset, unsigned bytes, unsigned value, uint64_t address)
{
    size_t found[RAW_MAX_PIECES];
    unsigned count = raw_cover(p, space, offset, bytes, found, RAW_MAX_PIECES, address);
    if (count != 1) return raw_fail(p, "write does not land in one location", address);
    raw_location *loc = p->locations + found[0];
    if (offset == loc->offset && bytes == loc->size) {
        if (p->varnodes[value].size != loc->size) return raw_fail(p, "a write does not fill its location", address);
        loc->current = value;
        return true;
    }
    /* A narrower write keeps the rest of the location: Ghidra extracts the
     * surviving pieces at this instruction and concatenates the result. */
    /* Offsets are modular: a location whose last byte is just below the
     * incoming stack pointer ends at zero, so every range here is a signed
     * displacement, masked only where a varnode records its offset. */
    unsigned parts[3];
    int64_t starts[3];
    unsigned part_count = 0;
    int64_t base = raw_signed(p, loc->offset), top = base + (int64_t)loc->size;
    int64_t from = raw_signed(p, offset), to = from + (int64_t)bytes;
    if (to < top) {
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.space = loc->space;
        v.offset = (uint64_t)to & raw_mask(p);
        v.size = (unsigned)(top - to);
        v.address = address;
        v.sequence = raw_insert_sequence(p, address);
        unsigned out = raw_add(p, v);
        if (out == RAW_NONE || !raw_subpiece(p, out, loc->current, (unsigned)(to - base))) return false;
        parts[part_count] = out;
        starts[part_count++] = to;
    }
    parts[part_count] = value;
    starts[part_count++] = from;
    if (from > base) {
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.space = loc->space;
        v.offset = loc->offset;
        v.size = (unsigned)(from - base);
        v.address = address;
        v.sequence = raw_insert_sequence(p, address);
        unsigned out = raw_add(p, v);
        if (out == RAW_NONE || !raw_subpiece(p, out, loc->current, 0)) return false;
        parts[part_count] = out;
        starts[part_count++] = base;
    }
    unsigned assembled = parts[part_count - 1];
    for (unsigned k = part_count - 1; k-- > 0;) {
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.space = loc->space;
        v.offset = (uint64_t)starts[part_count - 1] & raw_mask(p);
        v.size = p->varnodes[parts[k]].size + p->varnodes[assembled].size;
        v.address = address;
        v.sequence = raw_insert_sequence(p, address);
        unsigned out = raw_add(p, v);
        if (out == RAW_NONE || !raw_piece(p, out, parts[k], assembled)) return false;
        assembled = out;
    }
    /* The value held by a location is the whole location: a partial write
     * that did not reconstruct it would make every later read a lie. */
    if (p->varnodes[assembled].size != loc->size) return raw_fail(p, "a partial write does not reconstruct its location", address);
    loc->current = assembled;
    return true;
}
/* This IR holds whole registers, so a sub-register write widens its value and
 * the next sub-register read narrows it again. That round trip is the identity
 * on the bits being read, and Ghidra, whose varnodes overlap instead, reads the
 * sub-register directly: peel it so the same value is named at both ends. */
static xdc_ir_id raw_identity(const xdc_ir_graph *g, xdc_ir_id id, unsigned bits, unsigned depth)
{
    if (depth > 16) return XDC_IR_NONE;
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count) return XDC_IR_NONE;
    const xdc_ir_node *n = g->nodes + id;
    if (n->type.bits == bits) return id;
    if (n->type.bits < bits) return XDC_IR_NONE;
    if (n->op == XDC_IR_COPY || n->op == XDC_IR_BITCAST) return raw_identity(g, n->inputs[0], bits, depth + 1);
    if ((n->op == XDC_IR_ZEXT || n->op == XDC_IR_SEXT) && g->nodes[xdc_ir_resolve(g, n->inputs[0])].type.bits >= bits)
        return raw_identity(g, n->inputs[0], bits, depth + 1);
    if (n->op == XDC_IR_INSERT && !n->immediate && g->nodes[xdc_ir_resolve(g, n->inputs[1])].type.bits >= bits) return raw_identity(g, n->inputs[1], bits, depth + 1);
    return XDC_IR_NONE;
}
static unsigned raw_value(raw_printer *p, xdc_ir_id id)
{
    id = xdc_ir_resolve(p->g, id);
    if (id >= p->g->node_count) {
        raw_fail(p, "invalid raw operand", 0);
        return RAW_NONE;
    }
    if (p->node_varnode[id] != RAW_NONE) return p->node_varnode[id];
    const xdc_ir_node *n = p->g->nodes + id;
    if (n->op == XDC_IR_CONSTANT) return p->node_varnode[id] = raw_constant(p, n->immediate, (n->type.bits + 7) / 8);
    if (n->op == XDC_IR_UNDEFINED || n->op == XDC_IR_PARAMETER || n->op == XDC_IR_STACK_ADDRESS || n->op == XDC_IR_SEGMENT_BASE || n->block == XDC_IR_NONE)
        return p->node_varnode[id] = raw_node_varnode(p, id);
    if (n->type.kind == XDC_IR_MEMORY) raw_fail(p, "a memory version has no varnode", n->origin.address);
    else raw_fail(p, "value is used before it is defined", n->origin.address);
    return RAW_NONE;
}
static const char *raw_infix_name(xdc_ir_op op)
{
    switch (op) {
        case XDC_IR_ADD: return "+";
        case XDC_IR_SUB: return "-";
        case XDC_IR_MUL: return "*";
        case XDC_IR_AND: return "&";
        case XDC_IR_OR: return "|";
        case XDC_IR_XOR: return "^";
        case XDC_IR_SHL: return "<<";
        case XDC_IR_LSHR: return ">>";
        case XDC_IR_ASHR: return "s>>";
        case XDC_IR_EQ: return "==";
        case XDC_IR_NE: return "!=";
        case XDC_IR_ULT: return "<";
        case XDC_IR_ULE: return "<=";
        case XDC_IR_SLT: return "s<";
        case XDC_IR_SLE: return "s<=";
        case XDC_IR_SDIV: return "s/";
        case XDC_IR_UDIV: return "/";
        case XDC_IR_FP_ADD: return "f+";
        case XDC_IR_FP_SUB: return "f-";
        case XDC_IR_FP_MUL: return "f*";
        case XDC_IR_FP_DIV: return "f/";
        default: return NULL;
    }
}
static const char *raw_call_name(xdc_ir_op op)
{
    switch (op) {
        case XDC_IR_ADD_CARRY: return "carry";
        case XDC_IR_ADD_OVERFLOW: return "scarry";
        case XDC_IR_SUB_BORROW: return "borrow";
        case XDC_IR_SUB_OVERFLOW: return "sborrow";
        case XDC_IR_ZEXT: return "ZEXT";
        case XDC_IR_SEXT: return "SEXT";
        case XDC_IR_PHI: return "MULTIEQUAL";
        default: return NULL;
    }
}
/* Locations a call may change get a new definition there. */
static bool raw_call_indirects(raw_printer *p, const xdc_ir_node *call)
{
    for (size_t q = 0; q < p->location_count; q++) {
        raw_location *loc = p->locations + q;
        if (loc->space == RAW_STACK) {
            /* A call cannot reach a frame slot only where the memory proof
             * says so: no stack address escaped, the frames are known, and no
             * exposed object covers the slot. Anything less clobbers it. */
            xdc_memory_address target = p->stack_address;
            target.offset = loc->offset;
            if (p->stack_address_valid && !p->memory.stack_escaped && p->memory.frames && !xdc_memory_exposed(&p->memory, target, loc->size)) continue;
        }
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.space = loc->space;
        v.offset = loc->offset;
        v.size = loc->size;
        v.address = call->origin.address;
        v.sequence = raw_insert_sequence(p, v.address);
        unsigned out = raw_add(p, v);
        if (out == RAW_NONE) return false;
        if (!raw_indirect(p, out, loc->current, call->origin.address, call->origin.sequence)) return false;
        loc->current = out;
    }
    return true;
}
static bool raw_node(raw_printer *p, xdc_ir_id i, const unsigned *uses)
{
    const xdc_ir_graph *g = p->g;
    const xdc_ir_node *n = g->nodes + i;
    /* Room for every operand of this node, and for a call's destination. */
    unsigned *inputs = raw_operands(p, n->input_count + 2);
    if (!inputs) return false;
    switch (n->op) {
        case XDC_IR_MEMORY_ENTRY:
        case XDC_IR_MEMORY_CLOBBER:
        case XDC_IR_FP_STATE_ENTRY:
        case XDC_IR_FP_STATE_AFTER:
        case XDC_IR_FP_STATE_CLOBBER: return true; /* Memory and floating state versions are the locations. */
        case XDC_IR_PHI:
            /* The memory version merging at a join says nothing this dump does
             * not already say: every location merges in raw_merge. */
            if (n->type.kind == XDC_IR_MEMORY) return true;
            break;
        case XDC_IR_CONSTANT:
        case XDC_IR_UNDEFINED:
        case XDC_IR_PARAMETER:
        case XDC_IR_STACK_ADDRESS:
        case XDC_IR_SEGMENT_BASE: return raw_value(p, i) != RAW_NONE;
        case XDC_IR_COPY:
        case XDC_IR_BITCAST: p->node_varnode[i] = raw_value(p, n->inputs[0]); return p->node_varnode[i] != RAW_NONE;
        case XDC_IR_LOAD: {
            if (!p->access[i]) {
                unsigned address = raw_value(p, n->inputs[1]);
                unsigned out = raw_node_varnode(p, i);
                if (address == RAW_NONE || out == RAW_NONE) return false;
                p->node_varnode[i] = out;
                inputs[0] = address;
                return raw_named(p, out, "LOAD", inputs, 1);
            }
            unsigned value = raw_read(p, p->access[i], p->access_offset[i], p->access_bytes[i], n->origin.address);
            if (value == RAW_NONE) return false;
            const xdc_raw_storage *s = p->o->storage && i < p->o->storage_count ? p->o->storage + i : NULL;
            if (s && s->valid && !uses[i]) {
                /* Only parked in a register: shown as the copy that puts it there. */
                unsigned out = raw_node_varnode(p, i);
                if (out == RAW_NONE) return false;
                p->node_varnode[i] = out;
                return raw_copy(p, out, value);
            }
            p->node_varnode[i] = value; /* Consumed at its uses, as copy propagation leaves it. */
            return true;
        }
        case XDC_IR_STORE: {
            unsigned value = raw_value(p, n->inputs[2]);
            if (value == RAW_NONE) return false;
            if (p->access[i]) return raw_write(p, p->access[i], p->access_offset[i], p->access_bytes[i], value, n->origin.address);
            unsigned address = raw_value(p, n->inputs[1]);
            if (address == RAW_NONE) return false;
            inputs[0] = address;
            inputs[1] = value;
            return raw_named(p, RAW_NONE, "STORE", inputs, 2);
        }
        case XDC_IR_CALL: {
            unsigned count = 0;
            if (n->indirect_call) {
                unsigned target = raw_value(p, n->inputs[n->input_count - 1]);
                if (target == RAW_NONE) return false;
                inputs[count++] = target;
            } else {
                unsigned target = raw_constant(p, n->immediate, p->o->address_bits / 8);
                if (target == RAW_NONE) return false;
                inputs[count++] = target;
            }
            for (size_t k = 1; k < n->input_count; k++) {
                if (n->indirect_call && k + 1 == n->input_count) break;
                if (g->nodes[xdc_ir_resolve(g, n->inputs[k])].type.kind == XDC_IR_MEMORY) continue;
                unsigned argument = raw_value(p, n->inputs[k]);
                if (argument == RAW_NONE) return false;
                inputs[count++] = argument;
            }
            unsigned out = RAW_NONE;
            if (n->type.bits) {
                out = raw_node_varnode(p, i);
                if (out == RAW_NONE) return false;
                p->node_varnode[i] = out;
            }
            if (!raw_named(p, out, n->indirect_call ? "CALLIND" : "CALL", inputs, count)) return false;
            return raw_call_indirects(p, n);
        }
        case XDC_IR_EXTRACT: {
            unsigned in = raw_value(p, n->inputs[0]);
            if (in == RAW_NONE) return false;
            unsigned out = raw_node_varnode(p, i);
            if (out == RAW_NONE) return false;
            p->node_varnode[i] = out;
            if (!n->immediate && n->type.bits % 8 == 0) {
                xdc_ir_id same = raw_identity(g, n->inputs[0], n->type.bits, 0);
                if (same != XDC_IR_NONE) {
                    p->node_varnode[i] = raw_value(p, same);
                    return p->node_varnode[i] != RAW_NONE;
                }
            }
            if (n->immediate % 8 == 0 && n->type.bits % 8 == 0) return raw_subpiece(p, out, in, (unsigned)(n->immediate / 8));
            /* A slice that is not byte aligned has no SUBPIECE: p-code selects it
             * by shifting it down and masking it, exactly as this value is defined. */
            unsigned wide = p->varnodes[in].size;
            unsigned value = in;
            if (n->immediate) {
                raw_varnode v;
                memset(&v, 0, sizeof(v));
                v.space = RAW_UNIQUE;
                v.offset = 0x40000000u + p->varnode_count;
                v.size = wide;
                v.address = n->origin.address;
                v.sequence = raw_insert_sequence(p, v.address);
                unsigned shifted = raw_add(p, v);
                unsigned amount = raw_constant(p, n->immediate, 1);
                if (shifted == RAW_NONE || amount == RAW_NONE) return false;
                if (!raw_infix(p, shifted, ">>", value, amount)) return false;
                value = shifted;
            }
            uint64_t mask = n->type.bits >= 64 ? UINT64_MAX : (UINT64_C(1) << n->type.bits) - 1;
            unsigned keep = raw_constant(p, mask, wide);
            if (keep == RAW_NONE) return false;
            if (p->varnodes[out].size == wide) return raw_infix(p, out, "&", value, keep);
            raw_varnode v;
            memset(&v, 0, sizeof(v));
            v.space = RAW_UNIQUE;
            v.offset = 0x40000000u + p->varnode_count;
            v.size = wide;
            v.address = n->origin.address;
            v.sequence = raw_insert_sequence(p, v.address);
            unsigned masked = raw_add(p, v);
            if (masked == RAW_NONE || !raw_infix(p, masked, "&", value, keep)) return false;
            return raw_subpiece(p, out, masked, 0);
        }
        case XDC_IR_TRUNC: {
            xdc_ir_id same = raw_identity(g, n->inputs[0], n->type.bits, 0);
            if (same != XDC_IR_NONE) {
                p->node_varnode[i] = raw_value(p, same);
                return p->node_varnode[i] != RAW_NONE;
            }
            unsigned in = raw_value(p, n->inputs[0]);
            unsigned out = raw_node_varnode(p, i);
            if (in == RAW_NONE || out == RAW_NONE) return false;
            p->node_varnode[i] = out;
            return raw_subpiece(p, out, in, 0);
        }
        case XDC_IR_INSERT: {
            /* Replacing a slice keeps the rest: the surviving pieces concatenated. */
            const xdc_ir_node *field = g->nodes + xdc_ir_resolve(g, n->inputs[1]);
            if (n->immediate % 8 || field->type.bits % 8 || n->type.bits % 8) return raw_fail(p, "bit insertion has no byte-aligned p-code form", n->origin.address);
            unsigned base = raw_value(p, n->inputs[0]), value = raw_value(p, n->inputs[1]);
            if (base == RAW_NONE || value == RAW_NONE) return false;
            unsigned low = (unsigned)(n->immediate / 8), width = field->type.bits / 8;
            unsigned total = n->type.bits / 8, assembled = value;
            if (low + width < total) {
                raw_varnode v;
                memset(&v, 0, sizeof(v));
                v.space = RAW_UNIQUE;
                v.offset = 0x30000000u + p->varnode_count;
                v.size = total - low - width;
                v.address = n->origin.address;
                v.sequence = raw_insert_sequence(p, v.address);
                unsigned high = raw_add(p, v);
                if (high == RAW_NONE || !raw_subpiece(p, high, base, low + width)) return false;
                memset(&v, 0, sizeof(v));
                v.space = RAW_UNIQUE;
                v.offset = 0x30000000u + p->varnode_count;
                v.size = total - low;
                v.address = n->origin.address;
                v.sequence = raw_insert_sequence(p, v.address);
                unsigned joined = raw_add(p, v);
                if (joined == RAW_NONE || !raw_piece(p, joined, high, assembled)) return false;
                assembled = joined;
            }
            unsigned out = raw_node_varnode(p, i);
            if (out == RAW_NONE) return false;
            p->node_varnode[i] = out;
            if (!low) return raw_copy(p, out, assembled);
            raw_varnode v;
            memset(&v, 0, sizeof(v));
            v.space = RAW_UNIQUE;
            v.offset = 0x30000000u + p->varnode_count;
            v.size = low;
            v.address = n->origin.address;
            v.sequence = raw_insert_sequence(p, v.address);
            unsigned bottom = raw_add(p, v);
            if (bottom == RAW_NONE || !raw_subpiece(p, bottom, base, 0)) return false;
            return raw_piece(p, out, assembled, bottom);
        }
        default: break;
    }
    const char *infix = raw_infix_name(n->op), *named = raw_call_name(n->op);
    if (!infix && !named) return raw_fail(p, "operation has no raw p-code form", n->origin.address);
    unsigned count = 0;
    size_t first = xdc_ir_is_fp_operation(n->op) ? 1 : 0; /* The state token is not p-code. */
    for (size_t k = first; k < n->input_count; k++) {
        inputs[count] = raw_value(p, n->inputs[k]);
        if (inputs[count] == RAW_NONE) return false;
        count++;
    }
    unsigned out = raw_node_varnode(p, i);
    if (out == RAW_NONE) return false;
    p->node_varnode[i] = out;
    if (infix && count == 2) return raw_infix(p, out, infix, inputs[0], inputs[1]);
    if (infix) return raw_fail(p, "operation arity has no raw p-code form", n->origin.address);
    return raw_named(p, out, named, inputs, count);
}
/* Reverse postorder of the reachable blocks; a back edge is not modelled. */
static bool raw_order(raw_printer *p)
{
    const xdc_ir_graph *g = p->g;
    unsigned char *state = calloc(g->block_count, 1);
    uint32_t *stack = malloc(g->block_count * sizeof(*stack));
    unsigned *next = calloc(g->block_count, sizeof(*next));
    p->order = malloc(g->block_count * sizeof(*p->order));
    bool ok = state && stack && next && p->order;
    if (!ok) raw_oom(p, "cannot allocate raw block order");
    size_t top = 0, count = 0;
    if (ok && g->block_count) {
        stack[top++] = 0;
        state[0] = 1;
    }
    while (ok && top) {
        uint32_t b = stack[top - 1];
        if (next[b] < g->blocks[b].successor_count) {
            uint32_t s = g->blocks[b].successors[next[b]++];
            if (s >= g->block_count || !g->blocks[s].reachable) continue;
            if (state[s] == 1) {
                ok = raw_fail(p, "a loop over memory locations is not modelled", g->blocks[b].address);
                break;
            }
            if (state[s]) continue;
            state[s] = 1;
            stack[top++] = s;
        } else {
            state[b] = 2;
            p->order[count++] = b;
            top--;
        }
    }
    for (size_t a = 0; ok && a < count / 2; a++) {
        uint32_t t = p->order[a];
        p->order[a] = p->order[count - 1 - a];
        p->order[count - 1 - a] = t;
    }
    p->order_count = count;
    free(state);
    free(stack);
    free(next);
    return ok;
}
static bool raw_terminator(raw_printer *p, uint32_t b)
{
    const xdc_ir_block *block = p->g->blocks + b;
    unsigned inputs[3];
    if (block->terminator == XDC_IR_RETURN) {
        /* A location this function changed is still live for the caller. */
        for (size_t q = 0; q < p->location_count; q++) {
            raw_location *loc = p->locations + q;
            if (loc->current == loc->entry) continue;
            if (loc->space == RAW_STACK && raw_signed(p, loc->offset) < 0) continue;
            if (loc->space != RAW_RAM && loc->space != RAW_STACK) continue;
            raw_varnode v;
            memset(&v, 0, sizeof(v));
            v.space = loc->space;
            v.offset = loc->offset;
            v.size = loc->size;
            v.address = block->address;
            v.sequence = raw_insert_sequence(p, block->address);
            unsigned out = raw_add(p, v);
            if (out == RAW_NONE || !raw_copy(p, out, loc->current)) return false;
            loc->current = out;
        }
        unsigned count = 0;
        if (block->result != XDC_IR_NONE) {
            inputs[count] = raw_value(p, block->result);
            if (inputs[count] == RAW_NONE) return false;
            count++;
        }
        return raw_named(p, RAW_NONE, "RETURN", inputs, count);
    }
    if (block->terminator == XDC_IR_BRANCH) {
        inputs[0] = raw_constant(p, p->g->blocks[block->successors[0]].address, p->o->address_bits / 8);
        inputs[1] = raw_value(p, block->condition);
        if (inputs[0] == RAW_NONE || inputs[1] == RAW_NONE) return false;
        return raw_named(p, RAW_NONE, "CBRANCH", inputs, 2);
    }
    if (block->terminator == XDC_IR_JUMP) {
        inputs[0] = raw_constant(p, p->g->blocks[block->successors[0]].address, p->o->address_bits / 8);
        if (inputs[0] == RAW_NONE) return false;
        return raw_named(p, RAW_NONE, "BRANCH", inputs, 1);
    }
    if (block->terminator == XDC_IR_NORETURN) return true;
    return raw_fail(p, "block terminator has no raw p-code form", block->address);
}
/* The value each location holds on entry to this block. */
static bool raw_merge(raw_printer *p, uint32_t b, bool first)
{
    const xdc_ir_block *block = p->g->blocks + b;
    for (size_t q = 0; q < p->location_count; q++) {
        raw_location *loc = p->locations + q;
        if (first) {
            loc->current = loc->entry;
            continue;
        }
        unsigned *inputs = raw_operands(p, block->predecessor_count ? block->predecessor_count : 1);
        unsigned count = 0;
        bool same = true;
        if (!inputs) return false;
        for (size_t k = 0; k < block->predecessor_count; k++) {
            uint32_t from = block->predecessors[k];
            if (from >= p->g->block_count || !p->g->blocks[from].reachable) continue;
            unsigned value = p->block_state[(size_t)from * p->location_count + q];
            if (value == RAW_NONE) return raw_fail(p, "location has no value on this edge", block->address);
            if (count && value != inputs[0]) same = false;
            inputs[count++] = value;
        }
        if (!count) return raw_fail(p, "block has no reachable predecessor", block->address);
        if (same) {
            loc->current = inputs[0];
            continue;
        }
        raw_varnode v;
        memset(&v, 0, sizeof(v));
        v.space = loc->space;
        v.offset = loc->offset;
        v.size = loc->size;
        v.address = block->address;
        v.sequence = raw_insert_sequence(p, block->address);
        unsigned out = raw_add(p, v);
        if (out == RAW_NONE || !raw_named(p, out, "MULTIEQUAL", inputs, count)) return false;
        loc->current = out;
    }
    return true;
}
xxdecompiler_status xdc_raw_print(const xdc_ir_graph *g, const xdc_raw_print_options *options, xxdecompiler_result *result)
{
    if (!result) return XXDECOMPILER_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (!g || !options || !g->finalized || g->error || (options->address_bits != 16 && options->address_bits != 32 && options->address_bits != 64) || options->sp_variable >= g->variable_count ||
        options->memory_variable >= g->variable_count)
        return xdc_fail(result, XXDECOMPILER_INVALID_ARGUMENT, 0, "raw p-code: invalid request");
    raw_printer p;
    memset(&p, 0, sizeof(p));
    p.g = g;
    p.o = options;
    p.result = result;
    xdc_buffer_init(&p.text, options->output_limit ? options->output_limit : 16u * 1024u * 1024u);
    p.node_varnode = malloc(g->node_count * sizeof(*p.node_varnode));
    p.access = calloc(g->node_count, 1);
    p.access_offset = calloc(g->node_count, sizeof(*p.access_offset));
    p.access_bytes = calloc(g->node_count, sizeof(*p.access_bytes));
    unsigned *uses = calloc(g->node_count, sizeof(*uses));
    bool ok = p.node_varnode && p.access && p.access_offset && p.access_bytes && uses;
    if (!ok) raw_oom(&p, "cannot allocate raw p-code state");
    if (ok)
        for (size_t i = 0; i < g->node_count; i++) p.node_varnode[i] = RAW_NONE;
    if (ok && !xdc_memory_init(&p.memory, g, NULL, 0, 0)) ok = raw_fail(&p, p.memory.error ? p.memory.error : "memory analysis", 0);
    /* Uses decide whether a loaded value is shown at its use or copied. */
    if (ok)
        for (size_t i = 0; i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->block != XDC_IR_NONE && !g->blocks[n->block].reachable) continue;
            if (xdc_ir_resolve(g, (xdc_ir_id)i) != i) continue; /* A collapsed duplicate uses nothing. */
            for (size_t k = 0; k < n->input_count; k++) {
                xdc_ir_id in = xdc_ir_resolve(g, n->inputs[k]);
                if (in < g->node_count) uses[in]++;
            }
        }
    if (ok)
        for (size_t b = 0; b < g->block_count; b++)
            if (g->blocks[b].reachable) {
                if (g->blocks[b].condition != XDC_IR_NONE) uses[xdc_ir_resolve(g, g->blocks[b].condition)]++;
                if (g->blocks[b].result != XDC_IR_NONE) uses[xdc_ir_resolve(g, g->blocks[b].result)]++;
            }
    if (ok) ok = raw_classify(&p);
    if (ok) ok = raw_locations(&p);
    if (ok) ok = raw_order(&p);
    if (ok && p.location_count) {
        p.block_state = malloc((size_t)g->block_count * p.location_count * sizeof(*p.block_state));
        if (!p.block_state) ok = raw_oom(&p, "cannot allocate raw location states");
        else
            for (size_t k = 0; k < (size_t)g->block_count * p.location_count; k++) p.block_state[k] = RAW_NONE;
    }
    for (size_t step = 0; ok && step < p.order_count; step++) {
        uint32_t b = p.order[step];
        ok = xdc_printf(&p.text, "Basic Block %u 0x%08" PRIx64 "\n", b, g->blocks[b].address) && raw_merge(&p, b, step == 0);
        for (size_t i = 0; ok && i < g->node_count; i++) {
            const xdc_ir_node *n = g->nodes + i;
            if (n->block != b || xdc_ir_resolve(g, (xdc_ir_id)i) != i) continue;
            ok = raw_node(&p, (xdc_ir_id)i, uses);
        }
        if (ok) ok = raw_terminator(&p, b);
        for (size_t q = 0; ok && q < p.location_count; q++) p.block_state[(size_t)b * p.location_count + q] = p.locations[q].current;
    }
    if (p.text.status != XXDECOMPILER_OK)
        ok = raw_fail(&p, p.text.status == XXDECOMPILER_LIMIT_REACHED ? "raw p-code output exceeds the requested limit" : "cannot allocate raw p-code output", 0);
    /* A recorded failure fails the request even where the value it interrupted
     * is not a status: nothing this dump could not state is ever published. */
    if (ok && p.error) ok = false;
    xxdecompiler_status status;
    if (ok) {
        result->source = p.text.data;
        result->source_size = p.text.size;
        p.text.data = NULL;
        status = XXDECOMPILER_OK;
    } else {
        /* The output buffer reports its own kind of failure; an allocation
         * here is out of memory, and only a shape is unsupported. */
        xxdecompiler_status failure = p.text.status != XXDECOMPILER_OK ? p.text.status : p.out_of_memory ? XXDECOMPILER_OUT_OF_MEMORY : XXDECOMPILER_UNSUPPORTED;
        bool resource = failure != XXDECOMPILER_UNSUPPORTED;
        status = xdc_fail(result, failure, (uint32_t)(p.error_address >= options->address ? p.error_address - options->address : 0), "raw p-code: %s",
                          p.error ? p.error : "unsupported data flow");
        snprintf(result->detail.phase, sizeof(result->detail.phase), "raw-lowering");
        snprintf(result->detail.category, sizeof(result->detail.category), resource ? "resource-limit" : "unsupported-semantics");
        if (p.error_address) {
            result->detail.has_instruction = true;
            result->detail.instruction_address = p.error_address;
        }
    }
    xdc_memory_free(&p.memory);
    xdc_buffer_free(&p.text);
    free(p.varnodes);
    free(p.locations);
    free(p.node_varnode);
    free(p.access);
    free(p.access_offset);
    free(p.access_bytes);
    free(p.block_state);
    free(p.order);
    free(p.inserts);
    free(p.operands);
    free(uses);
    return status;
}
