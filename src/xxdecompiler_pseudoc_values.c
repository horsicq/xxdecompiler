/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_pseudoc_values.h"

#include <stdlib.h>
#include <string.h>

/* Independent implementation of the DynamicHash wire algorithm documented in
 * NSA Ghidra's dynamic.cc / dynamic.hh and generic.hash.SimpleCRC32. It does not
 * run a decompiler or infer a graph from the requested hash. The compatibility
 * contract and source provenance are recorded in private_tests/value_identity.md.
 */
#define VALUE_WORK_LIMIT ((size_t)1048576)

typedef struct value_edge {
    xdc_value_id operation;
    int slot;
} value_edge;

typedef struct value_work {
    const xdc_value_graph *graph;
    xdc_value_id *definitions;
    size_t *use_offsets;
    xdc_value_id *uses; /* One entry per operand occurrence, including repeats. */
    value_edge *edges;
    size_t edge_count, edge_capacity;
    bool *seen_values, *seen_operations;
    xdc_value_id *new_values;
    size_t new_value_count;
    size_t budget;
    xdc_value_status traversal_error;
} value_work;

static void clear_result(xdc_value_identity *r)
{
    if (!r) return;
    memset(r, 0, sizeof(*r));
    r->value = r->operation = XDC_VALUE_NONE;
    r->input_slot = -1;
}

static unsigned translated(unsigned opcode)
{
    switch (opcode) {
        case 12: return 11;
        case 14: return 13;
        case 16: return 15;
        case 20:
        case 65:
        case 66: return 19;
        case 29: return 32;
        case 42: return 41;
        case 44: return 43;
        case 50: return 47;
        case 64: return 0;
        default: return opcode;
    }
}

static uint32_t crc_byte(uint32_t crc, unsigned byte)
{
    crc ^= byte & 255u;
    for (unsigned bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0);
    return crc;
}

static void work_free(value_work *w)
{
    free(w->definitions);
    free(w->use_offsets);
    free(w->uses);
    free(w->edges);
    free(w->seen_values);
    free(w->seen_operations);
    free(w->new_values);
    memset(w, 0, sizeof(*w));
}

static bool spend(value_work *w)
{
    if (!w->budget) return false;
    --w->budget;
    return true;
}

static bool spend_many(value_work *w, size_t amount)
{
    if (amount > w->budget) return false;
    w->budget -= amount;
    return true;
}

static xdc_value_status work_init(value_work *w, const xdc_value_graph *g)
{
    memset(w, 0, sizeof(*w));
    if (!g) return XDC_VALUE_INVALID_GRAPH;
    if (!g->complete) return XDC_VALUE_INCOMPLETE_GRAPH;
    if ((!g->values && g->value_count) || (!g->operations && g->operation_count) || !g->address_bytes || g->address_bytes > 8) return XDC_VALUE_INVALID_GRAPH;
    if (g->value_count > VALUE_WORK_LIMIT || g->operation_count > VALUE_WORK_LIMIT) return XDC_VALUE_RESOURCE_LIMIT;
    w->graph = g;
    w->budget = VALUE_WORK_LIMIT;
    w->traversal_error = XDC_VALUE_RESOURCE_LIMIT;
    size_t n = g->value_count ? g->value_count : 1;
    w->definitions = malloc(n * sizeof(*w->definitions));
    w->use_offsets = calloc(n + 1, sizeof(*w->use_offsets));
    w->seen_values = calloc(n, sizeof(*w->seen_values));
    w->seen_operations = calloc(g->operation_count ? g->operation_count : 1, sizeof(*w->seen_operations));
    w->new_values = malloc(n * sizeof(*w->new_values));
    if (!w->definitions || !w->use_offsets || !w->seen_values || !w->seen_operations || !w->new_values) return XDC_VALUE_RESOURCE_LIMIT;
    for (size_t i = 0; i < g->value_count; ++i) {
        const xdc_value *v = &g->values[i];
        w->definitions[i] = XDC_VALUE_NONE;
        if (!v->size_bytes || v->size_bytes > 255 || (v->is_constant && (v->size_bytes > 8 || (v->size_bytes < 8 && (v->constant >> (v->size_bytes * 8))))))
            return XDC_VALUE_INVALID_GRAPH;
    }
    size_t uses = 0;
    for (size_t i = 0; i < g->operation_count; ++i) {
        const xdc_value_operation *op = &g->operations[i];
        if (!op->opcode || op->opcode == 45 || op->opcode > 74 || (op->input_count && !op->inputs) || op->input_count > 31 ||
            (g->address_bytes < 8 && (op->address >> (g->address_bytes * 8))))
            return XDC_VALUE_INVALID_GRAPH;
        if (op->opcode == XDC_VALUE_CAST && (op->input_count != 1 || op->output == XDC_VALUE_NONE)) return XDC_VALUE_INVALID_GRAPH;
        if (uses > VALUE_WORK_LIMIT - op->input_count) return XDC_VALUE_RESOURCE_LIMIT;
        uses += op->input_count;
        if (op->output != XDC_VALUE_NONE) {
            if (op->output >= g->value_count || g->values[op->output].is_constant || w->definitions[op->output] != XDC_VALUE_NONE) return XDC_VALUE_INVALID_GRAPH;
            w->definitions[op->output] = (xdc_value_id)i;
        }
        for (size_t j = 0; j < op->input_count; ++j) {
            if (op->inputs[j] >= g->value_count) return XDC_VALUE_INVALID_GRAPH;
            ++w->use_offsets[op->inputs[j] + 1];
        }
    }
    for (size_t i = 0; i < g->value_count; ++i)
        if (g->values[i].is_constant && w->use_offsets[i + 1] > 1) return XDC_VALUE_INVALID_GRAPH; /* Scalar constants are occurrences. */
    for (size_t i = 1; i <= g->value_count; ++i) w->use_offsets[i] += w->use_offsets[i - 1];
    w->uses = malloc((uses ? uses : 1) * sizeof(*w->uses));
    size_t *cursor = malloc(n * sizeof(*cursor));
    if (!w->uses || !cursor) {
        free(cursor);
        return XDC_VALUE_RESOURCE_LIMIT;
    }
    memcpy(cursor, w->use_offsets, g->value_count * sizeof(*cursor));
    for (size_t i = 0; i < g->operation_count; ++i) {
        const xdc_value_operation *op = &g->operations[i];
        for (size_t j = 0; j < op->input_count; ++j) w->uses[cursor[op->inputs[j]]++] = (xdc_value_id)i;
    }
    free(cursor);
    return XDC_VALUE_OK;
}

static xdc_value_id lone_use(const value_work *w, xdc_value_id v)
{
    size_t first = w->use_offsets[v];
    return w->use_offsets[v + 1] == first + 1 ? w->uses[first] : XDC_VALUE_NONE;
}

static bool append_edge(value_work *w, xdc_value_id op, int slot)
{
    if (!spend(w)) return false;
    if (w->edge_count == w->edge_capacity) {
        size_t cap = w->edge_capacity ? w->edge_capacity * 2 : 16;
        if (cap > VALUE_WORK_LIMIT) return false;
        value_edge *edges = realloc(w->edges, cap * sizeof(*edges));
        if (!edges) return false;
        w->edges = edges;
        w->edge_capacity = cap;
    }
    w->edges[w->edge_count++] = (value_edge){op, slot};
    return true;
}

static int first_slot(const xdc_value_operation *op, xdc_value_id value)
{
    for (size_t i = 0; i < op->input_count; ++i)
        if (op->inputs[i] == value) return (int)i;
    return -1;
}

static bool edge_before(const value_work *w, value_edge a, value_edge b)
{
    const xdc_value_operation *x = &w->graph->operations[a.operation];
    const xdc_value_operation *y = &w->graph->operations[b.operation];
    if (x->address != y->address) return x->address < y->address;
    if (x->order != y->order) return x->order < y->order;
    return a.slot < b.slot;
}

static bool up(value_work *w, xdc_value_id v)
{
    for (size_t steps = 0; steps <= w->graph->operation_count; ++steps) {
        if (w->graph->values[v].incomplete_neighborhood) {
            w->traversal_error = XDC_VALUE_INCOMPLETE_GRAPH;
            return false;
        }
        if (!spend(w)) return false;
        xdc_value_id id = w->definitions[v];
        if (id == XDC_VALUE_NONE) return true;
        const xdc_value_operation *op = &w->graph->operations[id];
        if (translated(op->opcode)) return append_edge(w, id, -1);
        v = op->inputs[0];
    }
    return false; /* Cyclic CAST chain cannot yield a finite neighborhood. */
}

static bool down(value_work *w, xdc_value_id v)
{
    if (w->graph->values[v].incomplete_neighborhood) {
        w->traversal_error = XDC_VALUE_INCOMPLETE_GRAPH;
        return false;
    }
    size_t start = w->edge_count;
    for (size_t i = w->use_offsets[v]; i < w->use_offsets[v + 1]; ++i) {
        xdc_value_id carried = v, id = w->uses[i];
        size_t steps = 0;
        while (!translated(w->graph->operations[id].opcode)) {
            if (!spend(w) || ++steps > w->graph->operation_count) return false;
            carried = w->graph->operations[id].output;
            if (w->graph->values[carried].incomplete_neighborhood) {
                w->traversal_error = XDC_VALUE_INCOMPLETE_GRAPH;
                return false;
            }
            id = lone_use(w, carried);
            if (id == XDC_VALUE_NONE) break;
        }
        if (id != XDC_VALUE_NONE && !append_edge(w, id, first_slot(&w->graph->operations[id], carried))) return false;
    }
    /* Stable insertion sort permits a context comparator without global state.
     * The work budget makes adversarial quadratic ordering a bounded failure. */
    for (size_t i = start + 1; i < w->edge_count; ++i) {
        value_edge edge = w->edges[i];
        size_t j = i;
        while (j > start && edge_before(w, edge, w->edges[j - 1])) {
            if (!spend(w)) return false;
            w->edges[j] = w->edges[j - 1];
            --j;
        }
        w->edges[j] = edge;
    }
    return true;
}

static void add_value(value_work *w, xdc_value_id v)
{
    if (v == XDC_VALUE_NONE || w->seen_values[v]) return;
    w->seen_values[v] = true;
    w->new_values[w->new_value_count++] = v;
}

static xdc_value_status calculate(value_work *w, xdc_value_id root, unsigned method, xdc_value_identity *result)
{
    const xdc_value_graph *g = w->graph;
    clear_result(result);
    /* Charge array initialization too: many same-address candidates must not
     * turn a bounded graph into quadratic unaccounted work. */
    if (!spend_many(w, g->value_count + g->operation_count)) return XDC_VALUE_RESOURCE_LIMIT;
    w->edge_count = w->new_value_count = 0;
    memset(w->seen_values, 0, g->value_count * sizeof(*w->seen_values));
    memset(w->seen_operations, 0, g->operation_count * sizeof(*w->seen_operations));
    w->seen_values[root] = true;
    if (!up(w, root) || !down(w, root)) return w->traversal_error;
    if (method) {
        size_t first_edges = w->edge_count;
        for (size_t i = 0; i < first_edges; ++i) {
            xdc_value_id id = w->edges[i].operation;
            if (w->seen_operations[id]) continue;
            w->seen_operations[id] = true;
            const xdc_value_operation *op = &g->operations[id];
            if (method == 2) add_value(w, op->output);
            else
                for (size_t j = 0; j < op->input_count; ++j) add_value(w, op->inputs[j]);
        }
        for (size_t i = 0; i < w->new_value_count; ++i)
            if (!(method == 1 ? up(w, w->new_values[i]) : down(w, w->new_values[i]))) return w->traversal_error;
    }
    if (!w->edge_count) return XDC_VALUE_NOT_FOUND;
    const xdc_value *v = &g->values[root];
    uint32_t crc = crc_byte(UINT32_C(0x3ba0fe06), v->size_bytes);
    uint64_t bits = v->constant;
    if (v->is_constant)
        for (unsigned i = 0; i < v->size_bytes; ++i) {
            crc = crc_byte(crc, (unsigned)bits);
            bits >>= 8;
        }
    size_t attachment = SIZE_MAX;
    for (size_t i = 0; i < w->edge_count; ++i) {
        value_edge edge = w->edges[i];
        const xdc_value_operation *op = &g->operations[edge.operation];
        crc = crc_byte(crc, (unsigned)edge.slot);
        crc = crc_byte(crc, translated(op->opcode));
        uint64_t address = op->address;
        for (unsigned j = 0; j < g->address_bytes; ++j) {
            crc = crc_byte(crc, (unsigned)address);
            address >>= 8;
        }
        if (attachment == SIZE_MAX && (edge.slot < 0 ? op->output == root : op->inputs[edge.slot] == root)) attachment = i;
    }
    bool detached = attachment == SIZE_MAX;
    value_edge edge = w->edges[detached ? 0 : attachment];
    const xdc_value_operation *op = &g->operations[edge.operation];
    result->value = root;
    result->operation = edge.operation;
    result->input_slot = edge.slot;
    result->address = op->address;
    result->hash = ((uint64_t)detached << 48) | ((uint64_t)method << 44) | ((uint64_t)translated(op->opcode) << 37) | ((uint64_t)(edge.slot & 31) << 32) | crc;
    return XDC_VALUE_OK;
}

xdc_value_status xdc_value_hash(const xdc_value_graph *g, xdc_value_id root, unsigned method, xdc_value_identity *result)
{
    clear_result(result);
    if (!result || !g || root >= g->value_count) return XDC_VALUE_INVALID_GRAPH;
    if (method > 3) return XDC_VALUE_UNSUPPORTED_HASH;
    value_work w;
    xdc_value_status status = work_init(&w, g);
    if (status == XDC_VALUE_OK) status = calculate(&w, root, method, result);
    work_free(&w);
    return status;
}

typedef struct value_candidate {
    xdc_value_id value, operation;
    uint32_t sequence;
} value_candidate;

static int candidate_compare(const void *aa, const void *bb)
{
    const value_candidate *a = aa, *b = bb;
    return a->sequence < b->sequence ? -1 : a->sequence > b->sequence;
}

xdc_value_status xdc_value_resolve(const xdc_value_graph *g, uint64_t address, uint64_t hash, xdc_value_identity *result)
{
    clear_result(result);
    if (!result) return XDC_VALUE_INVALID_GRAPH;
    unsigned method = (unsigned)((hash >> 44) & 15);
    unsigned opcode = (unsigned)((hash >> 37) & 127);
    unsigned total = (unsigned)((hash >> 52) & 7) + 1;
    unsigned position = (unsigned)((hash >> 49) & 7);
    int slot = (int)((hash >> 32) & 31);
    if (slot == 31) slot = -1;
    bool detached = !!((hash >> 48) & 1);
    if (method > 3 || (hash >> 55) || !opcode || opcode > 74 || opcode == 45 || !translated(opcode) || position >= total) return XDC_VALUE_UNSUPPORTED_HASH;
    value_work w;
    xdc_value_status status = work_init(&w, g);
    value_candidate *candidates = NULL;
    bool *seen = NULL;
    if (status != XDC_VALUE_OK) goto done;
    candidates = malloc((g->operation_count ? g->operation_count : 1) * sizeof(*candidates));
    seen = calloc(g->value_count ? g->value_count : 1, sizeof(*seen));
    if (!candidates || !seen) {
        status = XDC_VALUE_RESOURCE_LIMIT;
        goto done;
    }
    size_t count = 0;
    for (size_t i = 0; i < g->operation_count; ++i) {
        const xdc_value_operation *op = &g->operations[i];
        if (op->address != address || translated(op->opcode) != opcode) continue;
        xdc_value_id v;
        if (slot < 0) {
            v = op->output;
            if (v == XDC_VALUE_NONE) continue;
            if (detached) {
                if (g->values[v].incomplete_neighborhood) {
                    status = XDC_VALUE_INCOMPLETE_GRAPH;
                    goto done;
                }
                xdc_value_id next = lone_use(&w, v);
                if (next != XDC_VALUE_NONE && !translated(g->operations[next].opcode)) v = g->operations[next].output;
            }
        } else {
            if ((size_t)slot >= op->input_count) continue;
            v = op->inputs[slot];
            if (detached) {
                if (g->values[v].incomplete_neighborhood) {
                    status = XDC_VALUE_INCOMPLETE_GRAPH;
                    goto done;
                }
                xdc_value_id def = w.definitions[v];
                if (def != XDC_VALUE_NONE && !translated(g->operations[def].opcode)) v = g->operations[def].inputs[0];
            }
        }
        candidates[count++] = (value_candidate){v, (xdc_value_id)i, op->sequence};
    }
    qsort(candidates, count, sizeof(*candidates), candidate_compare);
    /* Sequence time must distinguish operations at the requested address. */
    for (size_t i = 1; i < count; ++i)
        if (candidates[i].sequence == candidates[i - 1].sequence) {
            status = XDC_VALUE_INVALID_GRAPH;
            goto done;
        }
    size_t matches = 0;
    xdc_value_identity selected;
    clear_result(&selected);
    for (size_t i = 0; i < count; ++i) {
        xdc_value_id value = candidates[i].value;
        if (seen[value]) continue;
        seen[value] = true;
        xdc_value_identity identity;
        status = calculate(&w, value, method, &identity);
        if (status == XDC_VALUE_NOT_FOUND) continue;
        if (status != XDC_VALUE_OK) goto done;
        /* Ghidra compares the CRC here; opcode, slot and address have already
         * filtered the candidate universe. Collision fields are independently
         * checked after evaluating every distinct candidate. */
        if ((uint32_t)identity.hash != (uint32_t)hash) continue;
        if (matches++ == position) {
            selected = identity;
            selected.operation = candidates[i].operation;
            selected.input_slot = slot;
            selected.address = address;
        }
    }
    if (matches == total && selected.value != XDC_VALUE_NONE) {
        *result = selected;
        status = XDC_VALUE_OK;
    } else status = XDC_VALUE_NOT_FOUND;
done:
    free(candidates);
    free(seen);
    work_free(&w);
    return status;
}
