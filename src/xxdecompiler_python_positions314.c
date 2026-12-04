/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Uncredited placeholders reserve every code-child ordinal in an opaque scope.
 * The comparator's position and qualified-name policy stays unchanged. */
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_proof.h"
#include <string.h>
#include "xxdecompiler_python_review314.h"
#include <stdio.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py314_position_name_safe(py_source *s, const py_code *c, const char *name)
{
    if (!name || c->parent >= s->count) return false;
    if (!(s->codes[c->parent].view.metadata.flags & 1u)) return true;
    const py_code *parent = s->codes + c->parent;
    if (parent->view.metadata.fast_count && (!parent->locals || !parent->kinds)) return false;
    for (uint32_t j = 0; j < parent->view.metadata.fast_count; j++)
    {
        if (!s->print_work) return false;
        --s->print_work;
        const char *binding = py_text(s, parent->locals[j], false);
        if (binding && !strcmp(binding, name))
        {
            if (parent->kinds[j] & (32u | 64u)) return true;
            if (parent->kinds[j] & 128u) return false;
        }
    }
    for (size_t i = 0; i < s->count; i++)
        for (size_t j = 0; j < s->codes[i].norm.count; j++)
        {
            if (!s->print_work) return false;
            --s->print_work;
            const py_op *op = s->codes[i].norm.ops + j;
            if (op->id != OP(LOAD_GLOBAL)) continue;
            xxbyte_python_object object;
            if (xxbyte_python_object_child(s->file, s->codes[i].view.members[XXBYTE_PYTHON_CODE_NAMES], op->arg, &object)
                != XXBYTE_STATUS_OK) return false;
            const char *lookup = py_text(s, object, false);
            if (lookup && !strcmp(lookup, name)) return false;
        }
    return true;
}
static bool node(py_source *, xdc_writer *, size_t, unsigned, bool);
static bool value(py_source *s, xdc_writer *w, const py_code *c, unsigned depth)
{
    if (depth > 64 || !s->print_work) return false;
    --s->print_work;
    if (c->detached_first >= s->count) return xdc_writer_write(w, "None");
    if (!xdc_writer_write(w, "(\n") || !xdc_writer_indent(w, 1)) return false;
    for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
        if (!node(s, w, i, depth + 1, true) || !xdc_writer_write(w, ",\n")) return false;
    return xdc_writer_indent(w, -1) && xdc_writer_write(w, ")");
}
static bool node(py_source *s, xdc_writer *w, size_t index, unsigned depth, bool expression)
{
    if (depth > 64 || index >= s->count || !s->print_work) return false;
    --s->print_work;
    py_code *c = s->codes + index;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    bool gen = name && !strcmp(name, "<genexpr>");
    bool lambda = name && !strcmp(name, "<lambda>");
    const char *original = name;
    bool named = name && py_identifier(name) && strcmp(name, "__debug__") && !expression;
    char placeholder[64];
    if (!expression && !lambda && !gen && (!named || !py314_position_name_safe(s, c, name)))
    {
        /* An implicit type-parameter scope has no def spelling. Reserve its
         * ordinal with an uncredited, collision-free named placeholder. */
        bool found = false;
        for (unsigned attempt = 0; attempt < 16 && !found; attempt++)
        {
            if (s->print_work < s->count + 8192u) return false;
            snprintf(placeholder, sizeof(placeholder), "_opaque_code_%zu_%u", index, attempt);
            found = true;
            for (size_t i = 0; i < s->count; i++)
            {
                --s->print_work;
                const char *other = py_text(s, s->codes[i].view.members[XXBYTE_PYTHON_CODE_NAME], false);
                if (other && !strcmp(other, placeholder)) found = false;
            }
            if (found && !py314_position_name_safe(s, c, placeholder)) found = false;
        }
        if (!found) return false;
        name = placeholder; named = true;
    }
    if (named && !py314_position_name_safe(s, c, name)) return false;
    if (!xdc_writer_comment(w, "FALLBACK code-child placeholder; body and creation site unknown")
        || (original && !xdc_writer_comment(w, original))) return false;
    if (!named || lambda || gen)
    {
        if (!xdc_writer_write(w, gen ? "(" : "(lambda: ") || !value(s, w, c, depth)
            || (gen && !xdc_writer_write(w, " for _opaque_item in ()")) || !xdc_writer_write(w, ")")) return false;
        if (!expression && !xdc_writer_write(w, "\n")) return false;
    }
    else
    {
        bool klass = !(c->view.metadata.flags & 1u);
        if (!xdc_writer_write(w, klass ? "class " : "def ") || !xdc_writer_write(w, name)
            || !xdc_writer_write(w, klass ? ":\n" : "():\n") || !xdc_writer_indent(w, 1)
            || !xdc_writer_write(w, "...\n")) return false;
        for (size_t i = c->detached_first; i < s->count; i = s->codes[i].detached_next)
            if (!node(s, w, i, depth + 1, false)) return false;
        if (!xdc_writer_indent(w, -1)) return false;
    }
    c->detached = 1; c->published = 1;
    return true;
}
bool py314_opaque_position(py_source *s, xdc_writer *w, size_t index)
{
    if (index >= s->count || s->codes[index].view.mode != XXBYTE_PYTHON_MODE(3, 14)
        || s->codes[index].parent >= s->count || s->codes[index].result->outcome == XXDECOMPILER_CODE_FAILED) return false;
    return node(s, w, index, 0, false);
}

/* A helper belongs to the emitted signature, not to the function body.
 * A fallback body still has its exact signature at a structured creation site.
 * Class/module annotation statements and detached signatures do not qualify. */
bool py314_signature_published(const py_source *s, const py_code *ann)
{
    if (ann->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !ann->release314
        || !ann->release314->function_signature || ann->state != 2 || !ann->annotation_owner
        || ann->annotation_owner > s->count) return false;
    const py_code *owner = s->codes + ann->annotation_owner - 1;
    return owner->published == 1 && !owner->detached && (owner->view.metadata.flags & 1u)
        && owner->parent < s->count && ann->parent == owner->parent
        && s->codes[owner->parent].published == 2;
}

/* A user-written function can be named __annotate__ too. Its ordinary named
 * store, rather than a deferred-attribute attachment, distinguishes it from
 * a compiler helper. The helper-only common-constant guard is never admitted
 * through this ordinary-body path. Nothing is erased or rewritten here. */
static bool helper_qualified(py_source *s, const py_code *c)
{
    if (c->parent >= s->count) return false;
    size_t lexical = c->parent;
    unsigned hidden = 0;
    while (lexical < s->count)
    {
        if (hidden++ == 64 || !s->work) return false;
        --s->work;
        const char *name = py_text(s, s->codes[lexical].view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name) return false;
        if (strncmp(name, "<generic parameters of ", 23)) break;
        lexical = s->codes[lexical].parent;
    }
    if (lexical >= s->count) return false;
    const py_code *parent = s->codes + lexical;
    const char *qualified = c->qualname;
    const char *prefix = lexical == s->root ? "" : parent->qualname;
    const char *separator = lexical == s->root ? "" : (parent->view.metadata.flags & 1u) ? ".<locals>." : ".";
    if (!qualified || !prefix) return false;
    size_t a = 0, q = 0, b = strlen(separator);
    while (prefix[a])
    {
        if (!s->work || a == 1048576u) return false;
        --s->work; ++a;
    }
    while (qualified[q])
    {
        if (!s->work || q == 1048576u) return false;
        --s->work; ++q;
    }
    if (q != a + b + sizeof("__annotate__") - 1 || strncmp(qualified, prefix, a)
        || strncmp(qualified + a, separator, b) || strcmp(qualified + a + b, "__annotate__")) return false;
    bool nested = false;
    size_t ancestor = c->parent;
    for (unsigned d = 0; ancestor < s->count && d < 64; d++)
    {
        if (!s->work) return false;
        --s->work;
        nested |= (s->codes[ancestor].view.metadata.flags & 1u) != 0;
        ancestor = s->codes[ancestor].parent;
    }
    return ancestor >= s->count && nested == ((c->view.metadata.flags & 16u) != 0);
}

/* A malformed helper interface cannot be hidden behind its fallback:
 * ancestors publish the code constant and descendants inherit its prefix.
 * Refuse this unit's claims before recovery starts. This only inspects original
 * metadata and never admits or transforms a body. */
bool py314_interfaces(py_source *s)
{
    if (!py314_review_interfaces(s)) return false;
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !(c->view.metadata.flags & 1u)) continue;
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name || strcmp(name, "__annotate__")) continue;
        if (helper_qualified(s, c)) continue;
        for (size_t j = 0; j < s->count; j++)
        {
            if (!s->work) return false;
            --s->work;
            py_code *owner = s->codes + j;
            owner->damaged_refused = true;
            py_reason(owner->result, NULL, "unit contains an unspellable 3.14 __annotate__ scope interface");
        }
        return true;
    }
    return true;
}

bool py314_explicit_annotate(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !(c->view.metadata.flags & 1u) || c->parent >= s->count
        || c->norm.count > 16384 || !py_input_proof(s, c)) return false;
    py_code *parent = s->codes + c->parent;
    const char *parent_name = py_text(s, parent->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!parent_name || !strncmp(parent_name, "<generic parameters of ", 23)) return false;
    if (parent->norm.count > 16384 || !py_input_proof(s, parent) || !helper_qualified(s, c)) return false;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        if (c->norm.ops[j].id == OP(LOAD_COMMON_CONSTANT) || c->norm.ops[j].id == OP(LOAD_FROM_DICT_OR_GLOBALS)
            || c->norm.ops[j].id == OP(LOAD_FROM_DICT_OR_DEREF) || c->norm.ops[j].id == OP(LOAD_LOCALS)) return false;
    }
    unsigned sites = 0;
    for (uint32_t j = 0; j + 2 < parent->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *op = parent->norm.ops + j;
        if (op->id != OP(LOAD_CONST)) continue;
        xxbyte_python_object object;
        if (xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &object)
            != XXBYTE_STATUS_OK) return false;
        if (object != c->view.object) continue;
        if (op[1].id != OP(MAKE_FUNCTION) || op[1].raw_arg) return false;
        uint32_t at = j + 2, attributes = 0;
        while (at < parent->norm.count && parent->norm.ops[at].id == OP(SET_FUNCTION_ATTRIBUTE))
        {
            if (!s->work) return false;
            --s->work;
            uint32_t bit = parent->norm.ops[at].arg;
            if (!bit || bit > 16 || (bit & (bit - 1)) || (attributes & bit)) return false;
            attributes |= bit;
            ++at;
        }
        if (at >= parent->norm.count) return false;
        const py_op *store = parent->norm.ops + at;
        if (store->id == OP(STORE_FAST))
        {
            if (store->arg >= parent->view.metadata.fast_count || !parent->locals) return false;
            object = parent->locals[store->arg];
        }
        else if (store->id == OP(STORE_NAME))
        {
            if (xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_NAMES], store->arg, &object)
                != XXBYTE_STATUS_OK) return false;
        }
        else return false;
        const char *name = py_text(s, object, false);
        if (!name || strcmp(name, "__annotate__")) return false;
        if (++sites != 1) return false;
    }
    return sites == 1;
}
