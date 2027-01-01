/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_call_arguments.h"
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#if XXDECOMPILER_ENABLE_X86
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <cdisasm/cdisasm_x86.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* An address as a base value and a displacement. */
static xdc_ir_id address_base(const xdc_ir_graph *g, xdc_ir_id id, uint64_t *offset)
{
    *offset = 0;
    for (unsigned steps = 0; steps < 256; ++steps) {
        const xdc_ir_node *n;
        xdc_ir_id a, b;
        id = xdc_ir_resolve(g, id);
        if (id >= g->node_count) return XDC_IR_NONE;
        n = g->nodes + id;
        if (n->op == XDC_IR_COPY) {
            id = n->inputs[0];
            continue;
        }
        if ((n->op != XDC_IR_ADD && n->op != XDC_IR_SUB) || n->input_count != 2) return id;
        a = xdc_ir_resolve(g, n->inputs[0]), b = xdc_ir_resolve(g, n->inputs[1]);
        if (b < g->node_count && g->nodes[b].op == XDC_IR_CONSTANT) {
            *offset += n->op == XDC_IR_ADD ? g->nodes[b].immediate : 0 - g->nodes[b].immediate;
            id = a;
        } else if (n->op == XDC_IR_ADD && a < g->node_count && g->nodes[a].op == XDC_IR_CONSTANT) {
            *offset += g->nodes[a].immediate;
            id = b;
        } else return id;
    }
    return XDC_IR_NONE;
}
static bool constant_address(const xdc_ir_graph *g, xdc_ir_id id, uint64_t *value)
{
    const xdc_ir_node *n;
    id = xdc_ir_resolve(g, id);
    if (id >= g->node_count) return false;
    n = g->nodes + id;
    if (n->op == XDC_IR_CONSTANT) *value = n->immediate;
    else if (n->facts_reached && xdc_pc_bits_constant(n->facts)) *value = n->facts.value;
    else {
        /* Sums nobody has folded yet. */
        const unsigned bits = n->type.bits;
        id = address_base(g, id, value);
        if (id == XDC_IR_NONE || g->nodes[id].op != XDC_IR_CONSTANT || !bits || bits > 64) return false;
        *value = (*value + g->nodes[id].immediate) & (UINT64_MAX >> (64 - bits));
    }
    return true;
}
/* The value a load from the frame gives, when the stores before it in a
 * straight line show it: each at a constant distance from the same base. */
static xdc_ir_id loaded(const xdc_ir_graph *g, xdc_ir_id load)
{
    const xdc_ir_node *const n = g->nodes + load;
    const uint64_t mask = g->nodes[n->inputs[1]].type.bits >= 64 ? UINT64_MAX : (UINT64_C(1) << g->nodes[n->inputs[1]].type.bits) - 1;
    uint64_t offset, other;
    const xdc_ir_id base = address_base(g, n->inputs[1], &offset);
    xdc_ir_id memory = n->inputs[0];
    if (base == XDC_IR_NONE) return XDC_IR_NONE;
    for (unsigned steps = 0; steps < 512; ++steps) {
        const xdc_ir_node *s;
        uint64_t apart;
        memory = xdc_ir_resolve(g, memory);
        if (memory >= g->node_count) return XDC_IR_NONE;
        s = g->nodes + memory;
        if (s->op != XDC_IR_STORE || s->input_count != 3 || address_base(g, s->inputs[1], &other) != base) return XDC_IR_NONE;
        apart = (offset - other) & mask;
        if (!apart && g->nodes[s->inputs[2]].type.bits == n->type.bits) return xdc_ir_resolve(g, s->inputs[2]);
        /* Clear of it on both sides. */
        if (apart < g->nodes[s->inputs[2]].type.bits / 8 || ((other - offset) & mask) < n->type.bits / 8) return XDC_IR_NONE;
        memory = s->inputs[0];
    }
    return XDC_IR_NONE;
}
/* Every constant the value may be; 0: it may be another. */
static size_t constants(const xdc_ir_graph *g, xdc_ir_id id, uint64_t values[16])
{
    xdc_ir_id pending[64];
    size_t head = 0, tail = 0, count = 0;
    pending[tail++] = xdc_ir_resolve(g, id);
    while (head < tail) {
        const xdc_ir_id at = pending[head++];
        const xdc_ir_node *n;
        size_t first = 0;
        if (at >= g->node_count) return 0;
        n = g->nodes + at;
        uint64_t known_value;
        if (constant_address(g, at, &known_value)) {
            if (count == 16) return 0;
            values[count++] = known_value;
            continue;
        }
        if (n->op == XDC_IR_LOAD && n->input_count == 2) {
            const xdc_ir_id value = loaded(g, at);
            if (value == XDC_IR_NONE || tail == 64) return 0;
            pending[tail++] = value;
            continue;
        }
        if (n->op == XDC_IR_SELECT) first = 1;
        else if (n->op != XDC_IR_PHI && n->op != XDC_IR_COPY) return 0;
        for (size_t i = first; i < n->input_count; ++i) {
            const xdc_ir_id value = xdc_ir_resolve(g, n->inputs[i]);
            bool known = false;
            for (size_t k = 0; k < tail; ++k) known = known || pending[k] == value;
            if (known) continue;
            if (tail == 64) return 0;
            pending[tail++] = value;
        }
    }
    return count;
}
/* The same places, whatever the signs: the first text's types are printed. */
static bool same_letters(const char *a, const char *b)
{
    for (; *a && *b; ++a, ++b) {
        const char x = *a == 'u' ? 'i' : *a == 'L' ? 'l' : *a == 'Q' ? 'q' : *a, y = *b == 'u' ? 'i' : *b == 'L' ? 'l' : *b == 'Q' ? 'q' : *b;
        if (x != y) return false;
    }
    return *a == *b;
}
/* What follows the fixed arguments, or NULL with the reason. */
static const char *letters_of(const xxdecompiler_source_function *f, const xxdecompiler_source_callee *c, uint64_t value, char letters[XXDECOMPILER_PROTOTYPE_ARGUMENTS + 1])
{
    const bool windows = f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS;
    letters[0] = 0;
    if (c->format == XXDECOMPILER_FORMAT_OPEN) {
        /* O_CREAT, and with it a mode; O_TMPFILE of Linux takes one too. */
        const uint64_t creates = windows ? 0x100 : f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN ? 0x200 : f->family == XXDECOMPILER_FAMILY_MIPS ? 0x100 : 0x40;
        if (value & (creates | (windows || f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN ? 0 : 0x400000))) letters[0] = 'i', letters[1] = 0;
        return NULL;
    }
    for (size_t i = 0; i < f->readonly_count; ++i) {
        const xxdecompiler_pseudoc_readonly *const r = f->readonly_regions + i;
        if (value < r->address || value - r->address >= r->size) continue;
        return xxdecompiler_format_arguments((xxdecompiler_format_kind)c->format, windows, r->data + (size_t)(value - r->address), r->size - (size_t)(value - r->address),
                                             !c->format_wide ? 1 : windows ? 2 : 4, letters)
                   ? NULL
                   : "a call of a variadic function whose format is not understood";
    }
    return "a call of a variadic function whose format is not in read-only memory";
}
/* Only private stack saves may precede the slot read. An unknown store,
 * earlier call, or ambiguous memory version leaves the load dynamic. */
static bool initial_slot(const xdc_ir_graph *g, xdc_ir_id memory)
{
    for (unsigned step = 0; step < 128; ++step) {
        memory = xdc_ir_resolve(g, memory);
        if (memory == XDC_IR_NONE) return false;
        const xdc_ir_node *n = g->nodes + memory;
        if (n->op == XDC_IR_MEMORY_ENTRY) return true;
        if (n->op != XDC_IR_STORE || n->input_count != 3) return false;
        uint64_t offset;
        const xdc_ir_id base = address_base(g, n->inputs[1], &offset);
        if (base == XDC_IR_NONE || g->nodes[base].op != XDC_IR_STACK_ADDRESS) return false;
        memory = n->inputs[0];
    }
    return false;
}
bool xdc_bind_static_formats(xdc_ir_graph *g, const xxdecompiler_source_function *f)
{
    if (f->family != XXDECOMPILER_FAMILY_MIPS && !(f->family == XXDECOMPILER_FAMILY_PPC && f->mode == XXDECOMPILER_PPC_32_BIG)) return true;
    if (f->static_got_size < 4 || !f->image_code || f->image_size < 4) return true;
    bool changed = false;
    for (size_t i = 0; i < g->node_count; ++i) {
        const xdc_ir_node *call = g->nodes + i;
        if (call->op != XDC_IR_CALL || call->indirect_call || call->block == XDC_IR_NONE || !g->blocks[call->block].reachable) continue;
        const xxdecompiler_source_callee *c = NULL;
        for (size_t k = 0; k < f->callee_count; ++k)
            if (f->callees[k].address == call->immediate && f->callees[k].variadic) c = f->callees + k;
        if (!c || !c->format || c->format == XXDECOMPILER_FORMAT_OPEN || !c->format_parameter || c->format_parameter >= call->input_count) continue;
        uint64_t offset, slot;
        const xdc_ir_id id = address_base(g, call->inputs[c->format_parameter], &offset);
        if (id == XDC_IR_NONE) continue;
        xdc_ir_node *load = g->nodes + id;
        if (load->op != XDC_IR_LOAD || load->type.bits != 32 || (load->effects & XDC_IR_EFFECT_VOLATILE) ||
            !constant_address(g, load->inputs[1], &slot) || (slot & 3) || slot - f->static_got_address > f->static_got_size - 4 ||
            slot - f->image_address > f->image_size - 4 || !initial_slot(g, load->inputs[0])) continue;
        const size_t at = (size_t)(slot - f->image_address);
        if (f->image_valid && memchr(f->image_valid + at, 0, 4)) continue;
        uint32_t word = 0;
        for (unsigned j = 0; j < 4; ++j) word = (word << 8) | f->image_code[at + (g->big_endian ? j : 3 - j)];
        /* o32 can load a page base then add a signed low displacement.
         * Require the final address to name an immutable, valid format. */
        char letters[XXDECOMPILER_PROTOTYPE_ARGUMENTS + 1];
        if (letters_of(f, c, word + (uint32_t)offset, letters)) continue;
        free(load->inputs);
        load->inputs = NULL;
        load->input_count = 0;
        load->op = XDC_IR_CONSTANT;
        load->immediate = word;
        load->effects = 0;
        load->replacement = XDC_IR_NONE;
        changed = true;
    }
    return !changed || xdc_ir_refresh(g);
}
bool xdc_call_arguments_find(const xdc_ir_graph *g, const xxdecompiler_source_function *f, bool last, xdc_call_arguments *found, const char **problem,
                             uint64_t *address)
{
    const xxdecompiler_prototype_target target = {f->family, f->mode, f->abi, f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS, f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN, true};
    found->count = 0;
    for (; found->count < f->call_argument_count && found->count < 64; ++found->count) found->sites[found->count] = f->call_arguments[found->count];
    for (size_t i = 0; i < g->node_count; ++i) {
        const xdc_ir_node *const n = g->nodes + i;
        const xxdecompiler_source_callee *c = NULL;
        xxdecompiler_prototype whole;
        char letters[XXDECOMPILER_PROTOTYPE_ARGUMENTS + 1] = "", next[XXDECOMPILER_PROTOTYPE_ARGUMENTS + 1];
        uint64_t values[16];
        size_t count, total = 0;
        bool stated = false;
        if (n->op != XDC_IR_CALL || n->indirect_call || n->block == XDC_IR_NONE || !g->blocks[n->block].reachable) continue;
        for (size_t k = 0; k < f->callee_count; ++k)
            if (f->callees[k].address == n->immediate && f->callees[k].variadic) c = f->callees + k;
        for (size_t k = 0; k < found->count; ++k) stated = stated || found->sites[k].address == n->origin.address;
        if (!c || stated) continue;
        *address = n->origin.address;
        *problem = !c->format || !c->format_parameter || c->format_parameter > c->parameter_count || c->format_parameter >= n->input_count ? "a call of a variadic function whose arguments nothing states"
                   : f->system == XXDECOMPILER_SOURCE_SYSTEM_UNKNOWN ? "a call of a variadic function on a system that is not stated" : found->count == 64 ? "too many calls of variadic functions"
                                                                                    : NULL;
        if (*problem) return false;
        count = constants(g, n->inputs[c->format_parameter], values);
        if (!count) {
            if (!last) continue;
            *problem = c->format == XXDECOMPILER_FORMAT_OPEN ? "a call of open() whose flags are not a constant" : "a call of a variadic function whose format is not a constant text";
            return false;
        }
        for (size_t k = 0; k < count; ++k) {
            if ((*problem = letters_of(f, c, values[k], next)) != NULL) return false;
            /* Several texts: they must ask for the same. */
            if (k && !same_letters(letters, next)) {
                *problem = "a call of a variadic function whose format is one of several";
                return false;
            }
            if (!k) memcpy(letters, next, sizeof(letters));
        }
        /* The fixed parameters keep their places; the placement goes on from there. */
        memset(&whole, 0, sizeof(whole));
        whole.variadic = true;
        if (c->parameter_count > XXDECOMPILER_PROTOTYPE_PARAMETERS) return *problem = "a variadic function with too many fixed parameters", false;
        for (size_t k = 0; k < c->parameter_count; ++k) {
            const xxdecompiler_source_type t = c->parameters[k].type;
            const bool eight = !t.is_pointer && (t.kind == XXDECOMPILER_TYPE_I8 || t.kind == XXDECOMPILER_TYPE_U8);
            whole.parameters[k] = t.is_pointer ? 'p' : t.kind == XXDECOMPILER_TYPE_F8 ? 'd' : t.kind == XXDECOMPILER_TYPE_F4 ? 'f' : eight ? 'Q' : 'u';
        }
        if (!xxdecompiler_prototype_place(&whole, letters, &target, found->parameters[found->count], XDC_CALL_ARGUMENTS, &total)) {
            *problem = "a call of a variadic function that passes an argument in a place not supported here";
            return false;
        }
        for (size_t k = 0; k < c->parameter_count; ++k)
            if (found->parameters[found->count][k].register_index != c->parameters[k].register_index) return *problem = "a variadic function whose fixed parameters are out of place", false;
            else found->parameters[found->count][k] = c->parameters[k];
        found->sites[found->count] = (xxdecompiler_source_call_arguments){n->origin.address, n->immediate, found->parameters[found->count], total};
        ++found->count;
    }
    *problem = NULL;
    return true;
}
static uint64_t import_target(const xxdecompiler_source_import_slot *slots, size_t count, uint64_t slot)
{
    size_t low = 0, high = count;
    if (!slots) return 0;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (slots[middle].slot < slot) low = middle + 1;
        else high = middle;
    }
    return low < count && slots[low].slot == slot ? slots[low].target : 0;
}
uint64_t xdc_import_called(const xdc_ir_graph *g, xdc_ir_id pointer, const xxdecompiler_source_import_slot *slots, size_t count)
{
    xdc_ir_id pending[64];
    size_t head = 0, tail = 0;
    uint64_t target = 0;
    pending[tail++] = xdc_ir_resolve(g, pointer);
    while (head < tail) {
        const xdc_ir_node *n;
        if (pending[head] >= g->node_count) return 0;
        n = g->nodes + pending[head];
        if (n->op == XDC_IR_CONSTANT && !n->immediate && tail > 1) {
            /* A call through a null pointer is none. */
            ++head;
            continue;
        }
        if (n->op == XDC_IR_LOAD && n->input_count == 2) {
            uint64_t slot;
            if (!constant_address(g, n->inputs[1], &slot)) {
                const xdc_ir_id value = loaded(g, pending[head]);
                if (value == XDC_IR_NONE || tail == 64) return 0;
                pending[tail++] = value;
                ++head;
                continue;
            }
            const uint64_t found = import_target(slots, count, slot);
            if (!found || n->type.bits != g->nodes[n->inputs[1]].type.bits || (target && target != found)) return 0;
            target = found;
        } else if (n->op == XDC_IR_PHI || n->op == XDC_IR_COPY || n->op == XDC_IR_SELECT) {
            for (size_t i = n->op == XDC_IR_SELECT; i < n->input_count; ++i) {
                const xdc_ir_id value = xdc_ir_resolve(g, n->inputs[i]);
                bool known = false;
                for (size_t k = 0; k < tail; ++k) known = known || pending[k] == value;
                if (known) continue;
                if (tail == 64) return 0;
                pending[tail++] = value;
            }
        } else return 0;
        ++head;
    }
    return target;
}

/* ---- Prototypes by hand -------------------------------------------------- */

typedef struct hand {
    xxdecompiler_source_indirect_call sites[64];
    xxdecompiler_source_parameter site_parameters[64][XXDECOMPILER_PROTOTYPE_PARAMETERS];
    xxdecompiler_source_callee callees[64];
    xxdecompiler_source_parameter callee_parameters[64][XXDECOMPILER_PROTOTYPE_PARAMETERS];
    char callee_names[64][128];
    xxdecompiler_source_flow_override flows[64];
    xxdecompiler_source_parameter own[XXDECOMPILER_PROTOTYPE_PARAMETERS];
    char own_names[XXDECOMPILER_PROTOTYPE_PARAMETERS][12];
    xxdecompiler_prototype parsed;
} hand;
static xxdecompiler_status hand_fail(xxdecompiler_result *r, const char *name, const char *problem)
{
    memset(r, 0, sizeof(*r));
    return xdc_fail(r, XXDECOMPILER_INVALID_ARGUMENT, 0, "Prototype%s%.64s: %s", *name ? " of " : "", name, problem);
}
xxdecompiler_status xdc_decompile_with_prototypes(const xxdecompiler_source_function *f, const xxdecompiler_options *options, xxdecompiler_result *r)
{
    const char *text = options ? options->prototypes : NULL, *problem = NULL;
    xxdecompiler_source_function stated;
    xxdecompiler_prototype_target target;
    xxdecompiler_status status = XXDECOMPILER_OK;
    size_t sites, callees, flows = f ? f->flow_override_count : 0;
    hand *h;
    if (!f || !r || f->dialect != XXDECOMPILER_SOURCE_DISPLAY || !f->infer_signature || f->indirect_call_count > 64 || f->callee_count > 64 || f->flow_override_count > 64)
        return xdc_decompile_source_function(f, options, r);
    bool matched_body = false;
    const bool explicit_list = f->unit_prototypes || (text && *text);
    const xxdecompiler_prototype *own = NULL;
    if (!explicit_list) {
        if (options && options->function_prototype)
            own = options->function_prototype(options->function_prototype_user, f->address, false, NULL, NULL);
        if (!own) return xdc_decompile_source_function(f, options, r);
    }
    h = calloc(1, sizeof(*h));
    if (!h) return hand_fail(r, "", "out of memory");
    stated = *f;
    xxdecompiler_prototype_target_of(f, &target);
    sites = f->indirect_call_count;
    callees = f->callee_count;

    if (flows) memcpy(h->flows, f->flow_overrides, flows * sizeof(*h->flows));
    if (sites) memcpy(h->sites, f->indirect_calls, sites * sizeof(*h->sites));
    if (callees) memcpy(h->callees, f->callees, callees * sizeof(*h->callees));
    const bool ne = f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_16 && f->import_slot_count;
    for (size_t declaration = 0;; ++declaration) {
        bool available = false;
        if (explicit_list && f->unit_prototypes) {
            if (declaration < f->unit_prototype_count) {
                h->parsed = f->unit_prototypes[declaration];
                available = true;
            }
        } else if (explicit_list) {
            available = (ne ? xxdecompiler_prototype_next_ne : xxdecompiler_prototype_next)(&text, &h->parsed, &problem);
        }
        if (!available) {
            /* Apply the provider only if no explicit declaration matched this body. */
            if (problem || matched_body || !options || !options->function_prototype) break;
            if (explicit_list) own = options->function_prototype(options->function_prototype_user, f->address, false, NULL, NULL);
            if (!own || own->pointer || own->variadic) break;
            h->parsed = *own;
            h->parsed.has_address = true;
            h->parsed.address = f->address;
        }
        const xxdecompiler_prototype *const p = &h->parsed;
        size_t count = 0;
        if (p->pointer) {
            if (p->address < f->address || p->address - f->address >= f->code_size) continue; /* Another function's call. */
            if (p->variadic) problem = "a call through a pointer states each argument it passes, not ...";
            else if (sites == 64) problem = "more than sixty-four calls through pointers";
            else if (!xxdecompiler_prototype_place(p, NULL, &target, h->site_parameters[sites], XXDECOMPILER_PROTOTYPE_PARAMETERS, &count)) problem = "a parameter in a place that is not supported";
            if (problem) break;
            h->sites[sites] = (xxdecompiler_source_indirect_call){p->address, count ? h->site_parameters[sites] : NULL, count, xxdecompiler_prototype_type(p->result, &target), 0};
            if (f->family == XXDECOMPILER_FAMILY_X86 && f->mode == XXDECOMPILER_X86_32 && p->convention == 's')
                for (size_t i = 0; i < count; i++) {
                    const xxdecompiler_type_kind kind = h->site_parameters[sites][i].type.kind;
                    h->sites[sites].stack_pop += kind == XXDECOMPILER_TYPE_F8 || kind == XXDECOMPILER_TYPE_I8 || kind == XXDECOMPILER_TYPE_U8 ? 8 : 4;
                }
            sites++;
            stated.indirect_calls_partial = true;
#if XXDECOMPILER_ENABLE_X86
            /* A jump there is a call whose result this function returns. */
            if (f->family == XXDECOMPILER_FAMILY_X86 && flows < 64) {
                const xdc_x86_image image = {f->code, f->code_valid, f->code_size, f->address, f->mode == XXDECOMPILER_X86_32 ? 32u : f->mode == XXDECOMPILER_X86_16 ? 16u : 64u};
                cdisasm_instruction d;
                bool known = !xdc_x86_decode_at(&image, p->address, &d) || d.name_id != CDISASM_X86_NAME_JMP;
                for (size_t i = 0; i < flows; i++) known = known || h->flows[i].address == p->address;
                if (!known) h->flows[flows++] = (xxdecompiler_source_flow_override){p->address, XXDECOMPILER_SOURCE_CALL_RETURN};
            }
#endif
        } else if (p->has_address ? p->address == f->address : f->name && !strcmp(p->name, f->name)) {
            matched_body = true;
            if (p->variadic) continue; /* What the body does with ... is read from it. */
            if (!xxdecompiler_prototype_place(p, NULL, &target, h->own, XXDECOMPILER_PROTOTYPE_PARAMETERS, &count)) {
                problem = "a parameter in a place that is not supported";
                break;
            }
            for (size_t i = 0; i < count; i++) {
                snprintf(h->own_names[i], sizeof(h->own_names[i]), "param_%u", (unsigned)i + 1);
                h->own[i].name = h->own_names[i];
            }
            stated.parameters = count ? h->own : NULL;
            stated.parameter_count = count;
            stated.return_type = xxdecompiler_prototype_type(p->result, &target);
            stated.infer_signature = stated.infer_return_type = false;
            if (!available) break;
        } else if (p->has_address) {
            size_t at = 0;
            /* An import slot names its target. The image may already
             * have applied the declaration there, with the convention
             * supplied by the file's decoration. */
            const uint64_t imported = import_target(f->import_slots, f->import_slot_count, p->address);
            /* The NE frontend already applied the 16-bit far Pascal
             * declaration at every reachable import. Unrelated slots
             * belong to other functions of the same image. */
            if (imported && ne) continue;
            const uint64_t address = imported ? imported : p->address;
            while (at < callees && h->callees[at].address != address) at++;
            if (at == 64 || (imported && at < callees && h->callees[at].imported)) continue;
            const bool external = imported || (at < callees && h->callees[at].imported);
            snprintf(h->callee_names[at], sizeof(h->callee_names[at]), "%s", p->name);
            if (!xxdecompiler_prototype_describe(p, &target, address, h->callee_parameters[at], XXDECOMPILER_PROTOTYPE_PARAMETERS, h->callees + at)) {
                problem = "a parameter in a place that is not supported";
                break;
            }
            h->callees[at].name = h->callee_names[at];
            if (!external) xxdecompiler_prototype_local_effects(f, h->callees + at);
            if (at == callees) callees++;
        }
    }
    if (problem) status = hand_fail(r, h->parsed.name, problem);
    else {
        stated.indirect_calls = sites ? h->sites : NULL;
        stated.indirect_call_count = sites;
        stated.callees = callees ? h->callees : NULL;
        stated.callee_count = callees;
        if (flows) stated.flow_overrides = h->flows, stated.flow_override_count = flows;
        status = xdc_decompile_source_function(&stated, options, r);
    }
    free(h);
    return status;
}
