/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_cpp_library.h"
#include <stdio.h>
#include <string.h>

/* What a variable that is written once holds, as long as nothing that could
 * change memory has run since. */
typedef struct cpp_known_value {
    struct cpp_known_value *next;
    cpp_name *name;
    const cpp_node *is;
} cpp_known_value;

static cpp_node *lift(cpp_lifter *l, cpp_node *x);
static cpp_node *lift_place(cpp_lifter *l, cpp_node *x);

/* ---- Small things --------------------------------------------------------- */
static cpp_node *verbatim(cpp_lifter *l, const char *text, const cpp_type *type)
{
    cpp_node *x = cpp_node_new(l->f, CPP_VERBATIM, type);
    if (x) x->text = text;
    return x;
}
static const cpp_type *class_type(cpp_lifter *l, cpp_class_use *use)
{
    cpp_type *t = cpp_new(l->arena, sizeof(*t));
    if (!t) return NULL;
    t->kind = CPP_CLASS;
    t->of = use;
    return t;
}
static const cpp_type *pointer_type(cpp_lifter *l, cpp_class_use *use) { return cpp_pointer_to(l->f, class_type(l, use)); }
/* The variable (or `this`) as the pointer to its class it is now. */
static cpp_node *object(cpp_lifter *l, cpp_name *v)
{
    cpp_node *x = v->is_this ? verbatim(l, "this", pointer_type(l, v->of)) : cpp_name_node(l->f, v);
    if (x) x->type = pointer_type(l, v->of);
    if (x && v->is_reference) {
        cpp_node *a = cpp_node_new(l->f, CPP_UNARY, x->type);
        if (a) a->op[0] = '&', a->a = x;
        x = a;
    }
    return x;
}
static const cpp_type *word_type(const cpp_lifter *l) { return cpp_scalar(l->f, l->pointer == 4 ? "uint32_t" : "uint64_t"); }
/* The same as the C text means by the variable. */
static cpp_node *raw(cpp_lifter *l, cpp_name *v)
{
    cpp_node *x = object(l, v);
    if (!x) return NULL;
    if (v->delta) {
        cpp_node *sum = cpp_node_new(l->f, CPP_BINARY, word_type(l));
        if (!sum) return NULL;
        sum->op[0] = '+';
        sum->a = cpp_cast_to(l->f, word_type(l), x);
        sum->b = cpp_number(l->f, (uint64_t)v->delta);
        x = sum;
    }
    return cpp_cast_to(l->f, v->type, x);
}
static bool classed(const cpp_node *x) { return x && x->kind == CPP_NAME && x->name->of; }
static bool steady(const cpp_node *x) /* Every variable in it keeps its value. */
{
    if (!x) return true;
    if (x->kind == CPP_NAME && x->name->kind != CPP_CALLEE && (x->name->addressed || x->name->writes > (x->name->kind == CPP_LOCAL ? 1u : 0u))) return x->type && x->type->kind == CPP_ARRAY;
    if (!steady(x->a) || !steady(x->b) || !steady(x->c)) return false;
    for (size_t i = 0; i < x->count; ++i)
        if (!steady(x->items[i])) return false;
    return true;
}
/* The variable's value where it is known, else the variable. */
static const cpp_node *value_of(const cpp_lifter *l, const cpp_node *x)
{
    for (unsigned depth = 0; depth < 8; ++depth) {
        const cpp_node *y = x;
        while (y->kind == CPP_CAST && y->type->size == l->pointer && y->a->type && y->a->type->size == l->pointer) y = y->a;
        if (y->kind != CPP_NAME) return y;
        const cpp_known_value *v = l->values;
        while (v && v->name != y->name) v = v->next;
        if (!v) return y;
        x = v->is;
    }
    return x;
}
const cpp_node *cpp_value_of(const cpp_lifter *l, const cpp_node *x) { return value_of(l, x); }
static size_t bases_below(const cpp_lifter *l, size_t type, size_t base, unsigned depth)
{
    size_t n = type == base;
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    for (size_t i = 0; depth < 32 && !n && i < k->base_count; ++i) n += bases_below(l, k->bases[i].type, base, depth + 1);
    return n;
}
static bool several_parts(const cpp_lifter *l, size_t type)
{
    for (unsigned depth = 0; depth < 32; ++depth) {
        const xxdecompiler_cpp_class *k = l->p->classes + type;
        if (k->base_count > 1) return true;
        if (!k->base_count) return false;
        type = k->bases[0].type;
    }
    return true;
}
/* The object as one of a base class, where the name alone could mean two things. */
static cpp_node *as_base(cpp_lifter *l, cpp_node *x, cpp_class_use *from, cpp_class_use *to, bool qualify)
{
    if (from == to || !x) return x;
    if (from->index == CPP_NONE || to->index == CPP_NONE || bases_below(l, from->index, to->index, 0) != 1) return NULL;
    from->complete = to->complete = true;
    if (!qualify && !several_parts(l, from->index)) return x;
    cpp_node *c = cpp_node_new(l->f, CPP_NAMED_CAST, pointer_type(l, to));
    if (c) c->text = "static_cast", c->a = x;
    return c;
}
/* x, a pointer to an object of `use`: the variable that is one, or a cast. */
static cpp_node *pointer_to_class(cpp_lifter *l, const cpp_node *x, cpp_class_use *use)
{
    int64_t offset;
    const cpp_node *base = cpp_split(l, x, &offset);
    if (classed(base)) {
        cpp_name *v = base->name;
        offset += v->delta;
        if (v->of == use && !offset) return object(l, v);
        int64_t at;
        if (v->of->index != CPP_NONE && use->index != CPP_NONE && cpp_whole(l, v->of) && cpp_base_at(l, v->of->index, use->index, &at) && at == offset && bases_below(l, v->of->index, use->index, 0) == 1) {
            v->of->complete = use->complete = true;
            cpp_node *c = cpp_node_new(l->f, CPP_NAMED_CAST, pointer_type(l, use));
            if (c) c->text = "static_cast", c->a = object(l, v);
            return c;
        }
    }
    cpp_node *inner = lift(l, (cpp_node *)x);
    return inner ? cpp_cast_to(l->f, pointer_type(l, use), inner) : NULL;
}
static cpp_node *converted(cpp_lifter *l, cpp_node *x, const cpp_type *type) { return !x || !type || cpp_same_type(x->type, type) ? x : cpp_cast_to(l->f, type, x); }

/* A virtual base is reached through a signed displacement, not a constant
 * offset from the most derived object. On Microsoft targets it is a 32-bit
 * vbtable entry relative to the vbptr. Itanium uses a word before the vtable.
 * Match both the table load and its use against the same typed object. */
static size_t virtual_part(const cpp_lifter *l, const cpp_node *x, int64_t *offset, cpp_name **receiver)
{
    const cpp_node *table, *from;
    int64_t start, entry, pointer;
    x = value_of(l, x);
    if (x->kind != CPP_BINARY || strcmp(x->op, "+") || !x->type || x->type->kind != CPP_INTEGER || x->type->size != l->pointer) return CPP_NONE;
    const cpp_node *base = cpp_split(l, x->a, &start), *by = x->b;
    if (!classed(base)) base = cpp_split(l, x->b, &start), by = x->a;
    if (!classed(base) || base->name->of->index == CPP_NONE) return CPP_NONE;
    const unsigned width = l->p->itanium ? l->pointer : 4;
    by = value_of(l, by);
    if (width < l->pointer && by->kind == CPP_CAST && by->type->kind == CPP_INTEGER && by->type->size == l->pointer) by = by->a;
    if (!by->type || by->type->kind != CPP_INTEGER || by->type->size != width || (width < l->pointer && !by->type->is_signed)) return CPP_NONE;
    by = value_of(l, by);
    if (!cpp_access(l, by, &table, &entry) || by->type->size != width || by->type->is_volatile || entry % width) return CPP_NONE;
    table = value_of(l, table);
    if (!cpp_access(l, table, &from, &pointer) || table->type->size != l->pointer || table->type->is_volatile ||
        from->kind != CPP_NAME || from->name != base->name) return CPP_NONE;
    const cpp_name *v = base->name;
    const xxdecompiler_cpp_base *match = cpp_virtual_base(l, v->of->index, (int64_t)((uint64_t)pointer + (uint64_t)v->delta), entry);
    if (!match) return CPP_NONE;
    *offset = (int64_t)((uint64_t)*offset + (uint64_t)start - (uint64_t)pointer - (l->p->itanium ? 0 : (uint64_t)match->offset));
    *receiver = base->name;
    return match->type;
}

/* ---- Fields --------------------------------------------------------------- */
static cpp_node *field(cpp_lifter *l, const cpp_node *x)
{
    const cpp_node *base;
    int64_t offset;
    cpp_class_use *owner;
    if (!cpp_access(l, x, &base, &offset)) return NULL;
    cpp_name *v = NULL;
    cpp_class_use *part;
    if (classed(base)) {
        v = base->name;
        part = v->of;
        offset += v->delta;
    } else {
        part = cpp_use_class(l, virtual_part(l, base, &offset, &v));
        if (!part) return NULL;
    }
    if (!cpp_whole(l, part)) return NULL;
    const cpp_field *f = cpp_field_at(l, part, offset, x->type, &owner);
    if (!f) return NULL;
    /* A field in the derived class can have the same neutral name. */
    cpp_node *of = as_base(l, object(l, v), v->of, owner, part != v->of);
    cpp_node *y = of ? cpp_node_new(l->f, CPP_FIELD, f->type) : NULL;
    if (y) y->text = f->name, y->a = of;
    return y;
}

/* Of a library's member only the low part is read: "(int)s.size()". */
static cpp_node *low_part(cpp_lifter *l, const cpp_node *x)
{
    const cpp_node *base;
    int64_t offset;
    if (!cpp_access(l, x, &base, &offset) || !classed(base) || !base->name->of->library) return NULL;
    const cpp_field *f = cpp_library_wider(base->name->of, offset + base->name->delta, x->type);
    cpp_node *of = f ? object(l, base->name) : NULL, *y = of ? cpp_node_new(l->f, CPP_FIELD, f->type) : NULL;
    if (y) y->text = f->name, y->a = of;
    return y;
}

/* ---- Calls ---------------------------------------------------------------- */
static bool arguments(cpp_lifter *l, cpp_node *to, cpp_node *const *from, size_t count, const cpp_type *const *types, bool exact)
{
    to->count = count;
    to->items = cpp_new(l->arena, (count + 1) * sizeof(*to->items));
    if (!to->items) return false;
    for (size_t i = 0; i < count; ++i) {
        cpp_node *a = lift(l, from[i]);
        if (!a) return false;
        /* C++ converts numbers by itself, as C did. */
        to->items[i] = types && (cpp_is_pointer(types[i]) || cpp_is_pointer(a->type) || !a->type || exact) ? converted(l, a, types[i]) : a;
    }
    return true;
}
static cpp_node *virtual_call(cpp_lifter *l, const cpp_node *x, bool describe_only)
{
    const cpp_node *callee = x->a, *slot_address, *table, *self, *base;
    int64_t slot, zero, offset;
    if (callee->kind == CPP_UNARY && !strcmp(callee->op, "*")) callee = callee->a;
    const cpp_type *t = callee->type;
    if (callee->kind != CPP_CAST || !t || t->kind != CPP_POINTER || t->to->kind != CPP_FUNCTION || !x->count) return NULL;
    t = t->to;
    if (t->variadic || t->unstated || t->parameter_count != x->count || (l->p->x86_32 && (!t->convention || strcmp(t->convention, "__fastcall")))) return NULL;
    slot_address = value_of(l, callee->a);
    if (!cpp_access(l, slot_address, &table, &slot) || slot_address->type->size != l->pointer || slot < 0 || slot % l->pointer || slot > 4096) return NULL;
    table = value_of(l, table);
    if (!cpp_access(l, table, &self, &zero) || table->type->size != l->pointer) return NULL;
    /* The object of the table is the one that is passed. */
    int64_t passed;
    const cpp_node *first = cpp_split(l, x->items[0], &passed);
    if (cpp_has_effect(first)) return NULL;
    cpp_name *receiver = NULL, *loaded = NULL;
    const size_t via = virtual_part(l, first, &passed, &receiver);
    if (via != CPP_NONE) {
        if (virtual_part(l, self, &zero, &loaded) != via || receiver != loaded || passed || zero) return NULL;
    } else if (passed != zero || !(cpp_same_node(first, self) || cpp_same_node(value_of(l, first), value_of(l, self)))) return NULL;
    const size_t skipped = l->p->x86_32 && x->count > 1 ? 2 : 1, place = (size_t)slot / l->pointer;
    if (skipped == 2 && (cpp_has_effect(x->items[1]) || x->items[1]->type == NULL)) return NULL;
    size_t count = x->count - skipped;
    base = first;
    offset = passed;
    cpp_class_use *use = NULL;
    cpp_node *of = NULL;
    if (via != CPP_NONE) {
        use = cpp_use_class(l, via);
        if (!use || !(of = as_base(l, object(l, receiver), receiver->of, use, receiver->of->slot_count != 0))) return NULL;
    } else if (classed(base)) {
        cpp_name *v = base->name;
        offset += v->delta;
        if (v->of->index != CPP_NONE && cpp_whole(l, v->of)) {
            const size_t part = cpp_part_at(l, v->of->index, offset);
            if (part != CPP_NONE && (use = cpp_use_class(l, part)) != NULL) of = as_base(l, object(l, v), v->of, use, false);
        } else if (v->of->index == CPP_NONE && v->of->slots && !offset) use = v->of, of = object(l, v);
    }
    if (!of) {
        if (describe_only) return NULL;
        /* Nobody states the class: one with only what the call shows. */
        const cpp_type *types = first->type;
        if (!types) return NULL;
        use = cpp_use_neutral(l, cpp_text(l->arena, "call %u", ++l->lifted), "a class with virtual functions; nothing states which one");
        if (!use) return NULL;
        cpp_node *inner = lift(l, x->items[0]);
        of = inner ? cpp_cast_to(l->f, pointer_type(l, use), inner) : NULL;
    }
    cpp_slot *s = cpp_slot_of(l, use, place);
    if (!of || !s) return NULL;
    use->complete = true;
    if (s->destructor || s->deleting) {
        int64_t flag = -1;
        cpp_node *y = NULL;
        if (l->p->itanium) flag = s->deleting;
        else if (count != 1 || !cpp_number_of(x->items[skipped], &flag)) return NULL;
        if (flag != 0 && flag != 1) return NULL;
        s->used = true;
        if (flag) {
            if ((y = cpp_node_new(l->f, CPP_DELETE, cpp_scalar(l->f, "void"))) != NULL) y->a = of;
        } else if ((y = cpp_node_new(l->f, CPP_METHOD, cpp_scalar(l->f, "void"))) != NULL) y->a = of, y->text = cpp_text(l->arena, "~%s", use->last);
        return y;
    }
    const cpp_type **types = cpp_new(l->arena, (count + 1) * sizeof(*types));
    if (!types) return NULL;
    memcpy((void *)types, (const void *)(t->parameters + skipped), count * sizeof(*types));
    if (s->stated_count == CPP_NONE && !l->first_parameter && l->kept_parameters < l->f->parameter_count &&
        (via != CPP_NONE || (classed(base) && base->name->of->index != CPP_NONE && cpp_has_virtual_base(l, base->name->of->index)))) {
        /* An indirect call prototype may forward untouched incoming
         * registers that the enclosing function's name rules out. */
        while (count && skipped + count <= l->f->parameter_count && skipped + count > l->kept_parameters) {
            const size_t i = skipped + count - 1;
            const cpp_node *arg = x->items[i];
            if (arg->kind != CPP_NAME || arg->name != l->f->parameters[i] || arg->name->writes || arg->name->addressed) break;
            --count;
        }
    }
    if (s->stated_count != CPP_NONE) {
        if (s->stated_count > count || (l->p->x86_32 && s->stated_count != count)) return NULL;
        for (size_t i = s->stated_count; i < count; ++i)
            if (cpp_has_effect(x->items[skipped + i])) return NULL;
        count = s->stated_count;
    }
    /* What a header declares does not follow from the call. */
    if ((use->header && !s->declared) || (!s->declared && !cpp_slot_says(l, s, t->to, types, count)) || describe_only) return NULL;
    cpp_node *y = cpp_node_new(l->f, CPP_METHOD, s->result);
    if (y) y->constant = &s->is_const;
    if (!y || !arguments(l, y, x->items + skipped, count, s->parameters, false)) return NULL;
    y->a = of;
    y->text = s->name;
    return s->declared && t->to->kind != CPP_VOID ? cpp_cast_to(l->f, t->to, y) : y;
}
cpp_class_use *cpp_class_of_function(cpp_lifter *l, const cpp_name *callee, xxdecompiler_cpp_known *k, xxdecompiler_cpp_role *role)
{
    const bool known = cpp_known_of(l, callee->address, callee->text, k);
    *role = k->role;
    if (known && k->class_name && k->role >= XXDECOMPILER_CPP_ROLE_SCOPED && k->role <= XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR) {
        cpp_class_use *use = cpp_use_named(l, k->class_name);
        return use && use->exact ? use : NULL;
    }
    if (known || !callee->address) return NULL;
    const cpp_life *life = cpp_life_of(l, callee->address);
    if (!life || life->type == CPP_NONE || (life->role != XXDECOMPILER_CPP_ROLE_CONSTRUCTOR && life->role != XXDECOMPILER_CPP_ROLE_DESTRUCTOR)) return NULL;
    *role = life->role;
    cpp_class_use *use = cpp_use_class(l, life->type);
    return use && use->exact ? use : NULL;
}
/* The function for the part of a derived object. Without a virtual base it is
 * the one for a whole object, too: the ABI gives them different work only then. */
bool cpp_part_only(const cpp_lifter *l, const char *name, const cpp_class_use *use)
{
    return strstr(name, "_base") && (!use || use->index == CPP_NONE || !l->p->classes[use->index].type_info || cpp_has_virtual_base(l, use->index));
}
/* The address of a type_info: (void *)0x18000c9d0. */
static bool constant_address(const cpp_node *x, int64_t *value)
{
    while (x->kind == CPP_CAST && x->type && x->type->kind == CPP_POINTER) x = x->a;
    return cpp_number_of(x, value);
}
/* A direct call of a function whose class is known. */
static cpp_node *known_call(cpp_lifter *l, const cpp_node *x, bool value_unused)
{
    const cpp_name *callee = x->a->name;
    const cpp_type *t = callee->type;
    xxdecompiler_cpp_known k;
    xxdecompiler_cpp_role role;
    if (t->variadic || t->parameter_count != x->count) return NULL;
    cpp_class_use *use = cpp_class_of_function(l, callee, &k, &role);
    if (k.role == XXDECOMPILER_CPP_ROLE_NEW || k.role == XXDECOMPILER_CPP_ROLE_DELETE || k.role == XXDECOMPILER_CPP_ROLE_NEW_ARRAY || k.role == XXDECOMPILER_CPP_ROLE_DELETE_ARRAY) {
        const bool makes = k.role == XXDECOMPILER_CPP_ROLE_NEW || k.role == XXDECOMPILER_CPP_ROLE_NEW_ARRAY, array = k.role == XXDECOMPILER_CPP_ROLE_NEW_ARRAY || k.role == XXDECOMPILER_CPP_ROLE_DELETE_ARRAY;
        if (x->count != 1 && (makes || x->count != 2)) return NULL;
        const cpp_type *pointer = cpp_pointer_to(l->f, cpp_scalar(l->f, "void")), *types[2] = {makes ? cpp_scalar(l->f, "size_t") : pointer, cpp_scalar(l->f, "size_t")};
        cpp_node *y = cpp_node_new(l->f, CPP_CALL, makes ? pointer : cpp_scalar(l->f, "void"));
        if (!y || !arguments(l, y, x->items, x->count, types, false)) return NULL;
        y->a = verbatim(l, makes ? array ? "::operator new[]" : "::operator new" : array ? "::operator delete[]" : "::operator delete", NULL);
        l->uses_new = true;
        cpp_mention_function(l, callee->address, makes ? array ? "operator new[]" : "operator new" : array ? "operator delete[]" : "operator delete");
        return y;
    }
    if (k.role == XXDECOMPILER_CPP_ROLE_DYNAMIC_CAST && x->count == (l->p->itanium ? 4u : 5u)) {
        int64_t from, to, zero = 0;
        const unsigned at = l->p->itanium ? 1 : 2;
        if (!constant_address(x->items[at], &from) || !constant_address(x->items[at + 1], &to)) return NULL;
        if (!l->p->itanium && (!cpp_number_of(x->items[1], &zero) || zero || !cpp_number_of(x->items[4], &zero) || zero)) return NULL;
        cpp_class_use *a = cpp_use_class(l, cpp_type_info_at(l, (uint64_t)from)), *b = cpp_use_class(l, cpp_type_info_at(l, (uint64_t)to));
        if (!a || !b || a == b || !a->exact || !b->exact || !a->slot_count || !cpp_whole(l, a) || !cpp_whole(l, b) || cpp_base_at(l, a->index, b->index, &zero)) return NULL;
        a->complete = b->complete = true;
        cpp_node *y = cpp_node_new(l->f, CPP_NAMED_CAST, pointer_type(l, b));
        if (!y) return NULL;
        y->text = "dynamic_cast";
        y->a = pointer_to_class(l, x->items[0], a);
        l->uses_typeinfo = true;
        cpp_mention_function(l, callee->address, l->p->itanium ? "__dynamic_cast" : "__RTDynamicCast");
        return y->a ? y : NULL;
    }
    if (k.role == XXDECOMPILER_CPP_ROLE_TYPEID && !l->p->itanium && x->count == 1) {
        /* Of any object with virtual functions it reads the table alone. */
        int64_t offset;
        const cpp_node *base = cpp_split(l, x->items[0], &offset);
        cpp_class_use *a = NULL;
        if (classed(base) && base->name->of->index != CPP_NONE && cpp_whole(l, base->name->of)) {
            const size_t part = cpp_part_at(l, base->name->of->index, offset + base->name->delta);
            if (part != CPP_NONE) a = cpp_use_class(l, part);
        }
        if (!a && (a = cpp_use_neutral(l, cpp_text(l->arena, "typeid %u", ++l->lifted), "a class with virtual functions; nothing states which one")) != NULL && !cpp_slot_of(l, a, 0)) return NULL;
        cpp_type *constant = cpp_new(l->arena, sizeof(*constant));
        if (!a || !constant || !a->slot_count) return NULL;
        *constant = *cpp_scalar(l->f, "void");
        constant->is_const = true;
        a->complete = true;
        cpp_node *y = cpp_node_new(l->f, CPP_TYPEID, cpp_pointer_to(l->f, constant));
        if (!y || (y->a = pointer_to_class(l, x->items[0], a)) == NULL) return NULL;
        l->uses_typeinfo = true;
        cpp_mention_function(l, callee->address, "__RTtypeid");
        return y;
    }
    if (!use || !cpp_whole(l, use) || !x->count) return NULL;
    const size_t skipped = l->p->x86_32 && x->count > 1 ? 2 : 1;
    if (l->p->x86_32 && ((x->count > 1 && !t->convention) || (skipped == 2 && cpp_has_effect(x->items[1])))) return NULL;
    const size_t count = x->count - skipped;
    const bool has_names = k.text != NULL;
    if (has_names && k.has_parameters && k.parameter_count != count) return NULL;
    if (l->p->itanium && has_names && !k.has_parameters) return NULL;
    if (role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR) {
        if (k.text && cpp_part_only(l, callee->text, use)) return NULL; /* Only a derived class's constructor calls that. */
        cpp_method *m = cpp_add_method(l, use, role, callee->address, use->last, NULL, t->parameters + skipped, count);
        cpp_node *y = m ? cpp_node_new(l->f, CPP_NEW, pointer_type(l, use)) : NULL;
        if (!y || !arguments(l, y, x->items + skipped, count, m->parameters, use->methods->next != NULL)) return NULL;
        m->said = k.text;
        cpp_node *where = lift(l, x->items[0]);
        y->of = use;
        y->a = where ? converted(l, where, cpp_pointer_to(l->f, cpp_scalar(l->f, "void"))) : NULL;
        l->uses_new = true;
        return y->a ? y : NULL;
    }
    if (role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR) {
        if (count || !value_unused || cpp_part_only(l, callee->text, use)) return NULL;
        cpp_method *m = cpp_add_method(l, use, role, callee->address, use->last, NULL, NULL, 0);
        cpp_node *y = m ? cpp_node_new(l->f, CPP_METHOD, cpp_scalar(l->f, "void")) : NULL;
        if (!y || (y->a = pointer_to_class(l, x->items[0], use)) == NULL) return NULL;
        m->said = k.text;
        y->of = use;
        y->text = cpp_text(l->arena, "~%s", use->last);
        return y;
    }
    if (role != XXDECOMPILER_CPP_ROLE_MEMBER && !(role == XXDECOMPILER_CPP_ROLE_SCOPED && l->p->x86_32 && t->convention && !strcmp(t->convention, "__fastcall") && k.scope_is_class)) return NULL;
    if (!cpp_plain_name(k.member) || !strcmp(k.member, use->last) || k.result_in_memory) return NULL;
    size_t slot = CPP_NONE;
    cpp_method *m;
    if (use->index != CPP_NONE && cpp_slot_of_named(l, callee->address, use->index, &slot)) {
        cpp_slot *s = cpp_slot_of(l, use, slot);
        if (!s || !s->stated || strcmp(s->name, k.member) || !cpp_slot_says(l, s, t->to, t->parameters + skipped, count)) return NULL;
        m = cpp_add_method(l, use, XXDECOMPILER_CPP_ROLE_MEMBER, callee->address, s->name, s->result, s->parameters, count);
        if (m) m->result = s->result, m->slot = slot, m->is_const = s->is_const;
    } else {
        m = cpp_add_method(l, use, XXDECOMPILER_CPP_ROLE_MEMBER, callee->address, cpp_text(l->arena, "%s", k.member), t->to, t->parameters + skipped, count);
        if (m) m->is_const = k.is_const;
    }
    cpp_node *y = m ? cpp_node_new(l->f, CPP_METHOD, m->result) : NULL;
    if (!y || !arguments(l, y, x->items + skipped, count, m->parameters, false) || (y->a = pointer_to_class(l, x->items[0], use)) == NULL) return NULL;
    m->said = k.text;
    y->text = m->name;
    y->constant = &m->is_const;
    if (slot != CPP_NONE) y->of = use;
    return y;
}

/* ---- Expressions ---------------------------------------------------------- */
static bool is_zero(const cpp_node *x)
{
    int64_t value;
    while (x->kind == CPP_CAST) x = x->a;
    return cpp_number_of(x, &value) && !value;
}
/* "p == 0 ? 0 : p + 16" is what a conversion to a base class compiles to. */
static cpp_node *upcast(cpp_lifter *l, const cpp_node *x)
{
    int64_t zero, offset;
    if (x->a->kind != CPP_BINARY || strcmp(x->a->op, "==") || !is_zero(x->a->b) || !is_zero(x->b)) return NULL;
    const cpp_node *tested = cpp_split(l, x->a->a, &zero), *moved = cpp_split(l, x->c, &offset);
    if (!classed(tested) || zero || moved->kind != CPP_NAME || moved->name != tested->name || tested->name->delta || tested->name->of->index == CPP_NONE || !cpp_whole(l, tested->name->of)) return NULL;
    cpp_name *v = tested->name;
    const size_t part = cpp_part_at(l, v->of->index, offset);
    if (offset <= 0 || part == CPP_NONE || bases_below(l, v->of->index, part, 0) != 1) return NULL;
    cpp_class_use *to = cpp_use_class(l, part);
    cpp_node *y = to ? cpp_node_new(l->f, CPP_NAMED_CAST, pointer_type(l, to)) : NULL;
    if (!y) return NULL;
    v->of->complete = to->complete = true;
    y->text = "static_cast";
    y->a = object(l, v);
    return y;
}
/* A copy with its parts lifted; its type stays the one C gave it. */
static cpp_node *copy(cpp_lifter *l, const cpp_node *x)
{
    cpp_node *y = cpp_new(l->arena, sizeof(*y));
    if (!y) return NULL;
    *y = *x;
    if ((x->a && (y->a = lift(l, x->a)) == NULL) || (x->b && (y->b = lift(l, x->b)) == NULL) || (x->c && (y->c = lift(l, x->c)) == NULL)) return NULL;
    if (x->count) {
        if ((y->items = cpp_new(l->arena, x->count * sizeof(*y->items))) == NULL) return NULL;
        for (size_t i = 0; i < x->count; ++i)
            if ((y->items[i] = lift(l, x->items[i])) == NULL) return NULL;
    }
    return y;
}
static cpp_node *lift_place(cpp_lifter *l, cpp_node *x)
{
    cpp_node *y;
    if (x->kind == CPP_NAME) return x;
    if ((y = field(l, x)) != NULL) return y;
    return copy(l, x);
}
static cpp_node *lift_call(cpp_lifter *l, cpp_node *x, bool value_unused)
{
    cpp_node *y = virtual_call(l, x, false);
    if (y) ++l->lifted;
    if (!y && x->a->kind == CPP_NAME && x->a->name->kind == CPP_CALLEE) y = known_call(l, x, value_unused);
    if (y && !value_unused && y->type && y->type->kind == CPP_VOID && x->type && x->type->kind != CPP_VOID) y = NULL;
    if (y) return value_unused ? y : converted(l, y, x->type);
    return copy(l, x);
}
static cpp_node *lift(cpp_lifter *l, cpp_node *x)
{
    cpp_node *y;
    switch (x->kind) {
        case CPP_NAME: return classed(x) ? raw(l, x->name) : x;
        case CPP_CALL: return lift_call(l, x, false);
        case CPP_INDEX: return (y = field(l, x)) != NULL || (y = low_part(l, x)) != NULL ? converted(l, y, x->type) : copy(l, x);
        case CPP_UNARY:
            if (!strcmp(x->op, "*") && ((y = field(l, x)) != NULL || (y = low_part(l, x)) != NULL)) return converted(l, y, x->type);
            if (!strcmp(x->op, "&") || x->op[1]) {
                if ((y = lift_place(l, x->a)) == NULL) return NULL;
                if (y == x->a) return x;
                if (x->op[1] && !cpp_same_type(y->type, x->a->type)) return copy(l, x);
                cpp_node *z = cpp_node_new(l->f, CPP_UNARY, x->type);
                if (!z) return NULL;
                memcpy(z->op, x->op, sizeof(z->op));
                z->a = y;
                if (x->op[1]) return z;
                z->type = cpp_pointer_to(l->f, y->type);
                return converted(l, z, x->type);
            }
            return copy(l, x);
        case CPP_POSTFIX:
        case CPP_ASSIGN: {
            cpp_node *place = lift_place(l, x->a), *z = cpp_node_new(l->f, x->kind, x->type);
            if (!place || !z) return NULL;
            if ((x->kind == CPP_POSTFIX || x->op[1]) && !cpp_same_type(place->type, x->a->type)) return copy(l, x);
            memcpy(z->op, x->op, sizeof(z->op));
            z->a = place;
            z->type = place->type;
            if (x->b && (z->b = lift(l, x->b)) == NULL) return NULL;
            if (place->kind == CPP_FIELD) l->writes_this = true;
            return place->kind == CPP_NAME ? z : converted(l, z, x->type);
        }
        case CPP_TERNARY: return (y = upcast(l, x)) != NULL ? converted(l, y, x->type) : copy(l, x);
        default: return copy(l, x);
    }
}

/* ---- Statements ----------------------------------------------------------- */
static void remember(cpp_lifter *l, cpp_name *v, const cpp_node *is)
{
    if (v->kind != CPP_LOCAL || v->writes != 1 || v->addressed || !is->type || !v->type || cpp_has_effect(is) || !steady(is)) return;
    if (v->type->size != l->pointer) {
        /* A vbtable displacement is still 32 bits on Windows x64. */
        const cpp_node *table;
        int64_t entry;
        if (l->p->itanium || v->type->size != 4 || !v->type->is_signed || !cpp_same_type(v->type, is->type) ||
            !cpp_access(l, is, &table, &entry) || entry <= 0 || entry % 4) return;
    }
    cpp_known_value *k = cpp_new(l->arena, sizeof(*k));
    if (!k) return;
    k->name = v;
    k->is = is;
    k->next = l->values;
    l->values = k;
}
/* A variable that is set once, to a pointer to an object of a known class. */
static void learn(cpp_lifter *l, cpp_name *v, const cpp_node *is)
{
    int64_t offset;
    if (v->of || v->kind != CPP_LOCAL || v->writes != 1 || v->addressed || !v->type || v->type->size != l->pointer || (v->type->kind != CPP_INTEGER && v->type->kind != CPP_POINTER)) return;
    const cpp_node *base = cpp_split(l, is, &offset);
    if (classed(base) && base->name->of->library) {
        if (!offset) v->of = base->name->of;
    } else if (classed(base) && base->name->of->index != CPP_NONE && cpp_whole(l, base->name->of)) {
        const cpp_class_use *from = base->name->of;
        offset += base->name->delta;
        if (!offset) v->of = base->name->of;
        else {
            const size_t part = offset > 0 ? cpp_part_at(l, from->index, offset) : CPP_NONE;
            if (part != CPP_NONE) v->of = cpp_use_class(l, part);
        }
    } else if (!offset && base->kind == CPP_CALL && base->a->kind == CPP_NAME && base->a->name->kind == CPP_CALLEE && base->count) {
        /* A constructor of Microsoft's gives the object back. */
        xxdecompiler_cpp_known k;
        xxdecompiler_cpp_role role;
        cpp_class_use *use = cpp_class_of_function(l, base->a->name, &k, &role);
        if (k.role == XXDECOMPILER_CPP_ROLE_DYNAMIC_CAST && base->count == (l->p->itanium ? 4u : 5u)) {
            int64_t to;
            if (constant_address(base->items[l->p->itanium ? 2 : 3], &to) && (use = cpp_use_class(l, cpp_type_info_at(l, (uint64_t)to))) != NULL && use->exact && cpp_whole(l, use)) v->of = use;
        } else if (use && role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR && l->p->returns_this && cpp_whole(l, use)) v->of = use;
    }
}
/* The variable that a statement sets, and what to. */
static cpp_name *set_by(cpp_node *s, cpp_node ***to)
{
    if (s->kind == CPP_DECLARE && s->a) return *to = &s->a, s->name;
    if (s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && !s->a->op[1] && s->a->a->kind == CPP_NAME) return *to = &s->a->b, s->a->a->name;
    return NULL;
}
static bool mentions(const cpp_node *x, const cpp_name *v);
/* "v = operator new(size of K); K's constructor(v, a);" is "v = new K(a);".
 * Before the statements are lifted the variable learns its class (made NULL),
 * after it the two become one. */
static void join_new(cpp_lifter *l, cpp_node **items, size_t count, bool lifted)
{
    for (size_t i = 0; i < count; ++i) {
        cpp_node **to;
        cpp_name *v = set_by(items[i], &to);
        const cpp_node *made = v ? *to : NULL;
        size_t j = i + 1;
        int64_t size, offset;
        while (made && made->kind == CPP_CAST) made = made->a;
        if (!made || made->kind != CPP_CALL || made->count != 1 || !cpp_number_of(made->items[0], &size) || v->writes != 1 || v->addressed || !v->type || v->type->size != l->pointer) continue;
        while (j < count && (items[j]->kind == CPP_EMPTY || (items[j]->kind == CPP_DECLARE && !items[j]->a))) ++j;
        if (j == count || items[j]->kind != CPP_EXPRESSION) continue;
        cpp_node *x = items[j]->a;
        if (!lifted) {
            xxdecompiler_cpp_known k;
            xxdecompiler_cpp_role role;
            if (made->a->kind != CPP_NAME || made->a->name->kind != CPP_CALLEE || !cpp_known_of(l, made->a->name->address, made->a->name->text, &k) || k.role != XXDECOMPILER_CPP_ROLE_NEW) continue;
            if (x->kind != CPP_CALL || x->a->kind != CPP_NAME || x->a->name->kind != CPP_CALLEE || !x->count || v->of) continue;
            const cpp_node *at = cpp_split(l, x->items[0], &offset);
            cpp_class_use *use = cpp_class_of_function(l, x->a->name, &k, &role);
            if (use && role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR && at->kind == CPP_NAME && at->name == v && !offset && cpp_whole(l, use) && !cpp_part_only(l, x->a->name->text, use)) v->of = use;
            continue;
        }
        if (made->a->kind != CPP_VERBATIM || strcmp(made->a->text, "::operator new")) continue;
        while (x->kind == CPP_CAST) x = x->a;
        if (x->kind != CPP_NEW || !x->a || x->of->index == CPP_NONE || size <= 0 || cpp_class_size(l, x->of->index) != (uint64_t)size) continue;
        const cpp_node *at = x->a;
        while (at->kind == CPP_CAST) at = at->a;
        if (at->kind != CPP_NAME || at->name != v) continue;
        bool apart = true;
        for (size_t n = 0; n < x->count; ++n) apart = apart && !mentions(x->items[n], v);
        if (!apart) continue;
        x->a = NULL;
        *to = converted(l, x, v->type);
        items[j] = cpp_node_new(l->f, CPP_EMPTY, NULL);
        if (!*to || !items[j]) {
            l->failed = true;
            return;
        }
    }
}
static cpp_node *lift_statement(cpp_lifter *l, cpp_node *s);
static cpp_node *lift_effect(cpp_lifter *l, cpp_node *x)
{
    cpp_node *y;
    while (x->kind == CPP_CAST && x->type->kind == CPP_VOID) x = x->a;
    if (x->kind == CPP_CALL) return lift_call(l, x, true);
    y = lift(l, x);
    while (y && x->kind == CPP_ASSIGN && y->kind == CPP_CAST) y = y->a;
    return y;
}
/* A catch by value already destroys its variable on exit. Remove the
 * compiler's matching final destructor, looking past copies of a saved
 * return value. Preserve calls on other objects and explicit earlier calls. */
static void catch_cleanup(cpp_node *handler)
{
    cpp_node *body = handler->b;
    if (!handler->of || !handler->name || !body || body->kind != CPP_BLOCK) return;
    for (size_t i = body->count; i; i--) {
        cpp_node *s = body->items[i - 1];
        const cpp_node *x = s->a;
        if (s->kind == CPP_COMMENT || s->kind == CPP_EMPTY) continue;
        if (s->kind == CPP_RETURN && !mentions(x, handler->name) && !cpp_has_effect(x)) continue;
        if (s->kind != CPP_EXPRESSION || !x) break;
        if (x->kind == CPP_ASSIGN && !x->op[1] && x->a->kind == CPP_NAME && x->a->name->kind == CPP_LOCAL &&
            !mentions(x, handler->name) && !cpp_has_effect(x->b)) continue;
        if (x->kind == CPP_METHOD && x->of == handler->of && x->text && x->text[0] == '~' && !x->count &&
            x->a && x->a->kind == CPP_UNARY && x->a->op[0] == '&' && x->a->a->kind == CPP_NAME && x->a->a->name == handler->name)
            *s = (cpp_node){.kind = CPP_EMPTY};
        break;
    }
}
static cpp_node *lift_statement(cpp_lifter *l, cpp_node *s)
{
    if (!s) return NULL;
    cpp_node *y = cpp_new(l->arena, sizeof(*y));
    if (!y) return cpp_give_up(l, "no memory"), NULL;
    *y = *s;
    const char *remark = l->plain ? NULL : cpp_library_remark(l, s);
    if (remark && (y->note = cpp_node_new(l->f, CPP_COMMENT, NULL)) != NULL) y->note->text = remark;
#define PART(p, how) \
    if (s->p && (y->p = how(l, s->p)) == NULL) return cpp_give_up(l, "a part could not be written"), NULL
    switch (s->kind) {
        case CPP_BLOCK:
            if ((y->items = cpp_new(l->arena, (s->count + 1) * sizeof(*y->items))) == NULL) return NULL;
            join_new(l, s->items, s->count, false);
            for (size_t i = 0; i < s->count; ++i)
                if ((y->items[i] = lift_statement(l, s->items[i])) == NULL) return NULL;
            join_new(l, y->items, s->count, true);
            return y;
        case CPP_DECLARE:
            if (s->a) learn(l, s->name, s->a);
            PART(a, lift);
            if (s->a && cpp_has_effect(s->a)) l->values = NULL;
            if (s->a) remember(l, s->name, s->a);
            return y;
        case CPP_EXPRESSION: {
            const cpp_node *x = s->a;
            const bool sets = x->kind == CPP_ASSIGN && !x->op[1] && x->a->kind == CPP_NAME;
            if (sets) learn(l, x->a->name, x->b);
            PART(a, lift_effect);
            /* A write to a variable changes nothing a steady value is made of. */
            if (sets ? cpp_has_effect(x->b) || x->a->name->addressed : cpp_has_effect(x)) l->values = NULL;
            if (sets) remember(l, x->a->name, x->b);
            return y;
        }
        case CPP_IF: {
            PART(a, lift);
            if (cpp_has_effect(s->a)) l->values = NULL;
            cpp_known_value *before = l->values;
            PART(b, lift_statement);
            const bool kept = l->values == before || !cpp_has_effect(s->b);
            l->values = before;
            PART(c, lift_statement);
            l->values = kept && !cpp_has_effect(s->b) && !cpp_has_effect(s->c) ? before : NULL;
            return y;
        }
        case CPP_LABEL:
        case CPP_CASE:
        case CPP_DEFAULT: l->values = NULL; return y;
        case CPP_WHILE:
        case CPP_DO:
        case CPP_SWITCH:
            l->values = NULL;
            PART(a, lift);
            PART(b, lift_statement);
            l->values = NULL;
            return y;
        case CPP_FOR:
            l->values = NULL;
            PART(a, lift_effect);
            PART(b, lift);
            PART(d, lift_statement);
            l->values = NULL;
            PART(c, lift_effect);
            return y;
        case CPP_RETURN:
        case CPP_THROW: PART(a, lift); return y;
        case CPP_OBJECT: {
            const cpp_method *m = s->of->methods;
            while (m && !(m->role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR && m->address == s->value && m->parameter_count == s->count)) m = m->next;
            if (!m || !arguments(l, y, s->items, s->count, m->parameters, s->of->methods->next != NULL)) return cpp_give_up(l, "a local object could not be written"), NULL;
            l->values = NULL;
            return y;
        }
        case CPP_TRY:
        case CPP_CATCH:
            l->values = NULL;
            PART(a, lift_statement);
            l->values = NULL;
            PART(b, lift_statement);
            if (s->kind == CPP_CATCH) catch_cleanup(y);
            if (s->count && (y->items = cpp_new(l->arena, s->count * sizeof(*y->items))) == NULL) return NULL;
            for (size_t i = 0; i < s->count; ++i)
                if ((y->items[i] = lift_statement(l, s->items[i])) == NULL) return NULL;
            l->values = NULL;
            return y;
        default: return y;
    }
#undef PART
}

/* What was only read to find a virtual function is not needed any more. */
static cpp_node *nothing(cpp_lifter *l) { return cpp_node_new(l->f, CPP_EMPTY, NULL); }
static bool unused(const cpp_name *v) { return v->kind == CPP_LOCAL && !v->reads && !v->addressed && v->writes <= 1; }
static bool sweep(cpp_lifter *l, cpp_node *s)
{
    bool changed = false;
    if (!s) return false;
    if (s->kind == CPP_BLOCK)
        for (size_t i = 0; i < s->count; ++i) {
            cpp_node *x = s->items[i];
            if ((x->kind == CPP_DECLARE && unused(x->name) && (!x->a || !cpp_has_effect(x->a)) && (x->a || !x->name->writes)) ||
                (x->kind == CPP_EXPRESSION && x->a->kind == CPP_ASSIGN && !x->a->op[1] && x->a->a->kind == CPP_NAME && unused(x->a->a->name) && !cpp_has_effect(x->a->b))) {
                if ((s->items[i] = nothing(l)) == NULL) return false;
                changed = true;
            } else if (sweep(l, x)) changed = true;
        }
    else if (s->kind == CPP_IF || s->kind == CPP_WHILE || s->kind == CPP_DO || s->kind == CPP_SWITCH) {
        if (sweep(l, s->b)) changed = true;
        if (sweep(l, s->c)) changed = true;
    } else if (s->kind == CPP_TRY || s->kind == CPP_CATCH) {
        if (sweep(l, s->a)) changed = true;
        if (sweep(l, s->b)) changed = true;
        for (size_t i = 0; i < s->count; ++i)
            if (sweep(l, s->items[i])) changed = true;
    } else if (s->kind == CPP_FOR && sweep(l, s->d)) changed = true;
    return changed;
}
static bool nameless_comment(const char *text) { return strstr(text, "virtual call: its prototype") || strstr(text, "prototype assumed"); }
/* The remark on a call's prototype goes where the call is C++ now. */
static void drop_remarks(cpp_lifter *l, cpp_node *s)
{
    if (!s || l->failed) return;
    if (s->kind == CPP_BLOCK)
        for (size_t i = 0; i < s->count; ++i) {
            if (s->items[i]->kind == CPP_COMMENT && strstr(s->items[i]->text, "a virtual call: its prototype is that of the program's own classes")) s->items[i] = nothing(l);
            else if (s->items[i]->kind == CPP_COMMENT && nameless_comment(s->items[i]->text)) continue;
            else drop_remarks(l, s->items[i]);
            if (!s->items[i]) return;
        }
    else if (s->kind == CPP_TRY || s->kind == CPP_CATCH) {
        drop_remarks(l, s->a);
        drop_remarks(l, s->b);
        for (size_t i = 0; i < s->count; ++i) drop_remarks(l, s->items[i]);
    } else if (s->kind >= CPP_IF && s->kind <= CPP_SWITCH) {
        drop_remarks(l, s->b);
        drop_remarks(l, s->c);
        drop_remarks(l, s->d);
    }
}

/* ---- Constructors and destructors ----------------------------------------- */
static bool quiet(const cpp_node *s) { return s->kind == CPP_DECLARE || s->kind == CPP_COMMENT || s->kind == CPP_EMPTY; }
/* "*(uint64_t *)(this + offset) = the address of a table" */
static size_t table_store(cpp_lifter *l, const cpp_node *s, const cpp_name *self, int64_t *offset, int64_t *part)
{
    const cpp_node *base;
    int64_t value;
    if (s->kind != CPP_EXPRESSION || s->a->kind != CPP_ASSIGN || s->a->op[1] || !cpp_access(l, s->a->a, &base, offset) || base->kind != CPP_NAME || base->name != self || !cpp_number_of(s->a->b, &value)) return CPP_NONE;
    return cpp_table_at(l, l->pointer == 4 ? (uint32_t)value : (uint64_t)value, part);
}
static const cpp_node *plain_call(const cpp_node *s)
{
    const cpp_node *x = s->kind == CPP_EXPRESSION || s->kind == CPP_RETURN ? s->a : NULL;
    if (x && x->kind == CPP_ASSIGN && !x->op[1] && x->a->kind == CPP_NAME) x = x->b;
    while (x && x->kind == CPP_CAST) x = x->a;
    return x && x->kind == CPP_CALL && x->a->kind == CPP_NAME && x->a->name->kind == CPP_CALLEE ? x : NULL;
}
static bool gives(const cpp_lifter *l, const cpp_node *x, const cpp_name *self)
{
    int64_t offset;
    const cpp_node *base = cpp_split(l, x, &offset);
    return base->kind == CPP_NAME && base->name == self && !offset;
}
/* Every return gives `this` back or, where nothing is given back, something nobody reads. */
static bool strip_returns(cpp_lifter *l, cpp_node *s, const cpp_name *self, bool must)
{
    if (!s) return true;
    if (s->kind == CPP_RETURN) {
        if (s->a && ((must && !gives(l, s->a, self)) || (!must && cpp_has_effect(s->a)))) return false;
        if (must && !s->a) return false;
        s->a = NULL;
        return true;
    }
    if (s->kind == CPP_BLOCK) {
        for (size_t i = 0; i < s->count; ++i)
            if (!strip_returns(l, s->items[i], self, must)) return false;
        return true;
    }
    if (s->kind == CPP_TRY || s->kind == CPP_CATCH) {
        for (size_t i = 0; i < s->count; ++i)
            if (!strip_returns(l, s->items[i], self, must)) return false;
        return strip_returns(l, s->a, self, must) && strip_returns(l, s->b, self, must);
    }
    return s->kind < CPP_IF || s->kind > CPP_SWITCH || (strip_returns(l, s->b, self, must) && strip_returns(l, s->c, self, must) && strip_returns(l, s->d, self, must));
}
static bool mentions(const cpp_node *x, const cpp_name *v)
{
    if (!x) return false;
    if (x->kind == CPP_NAME && x->name == v) return true;
    if (mentions(x->a, v) || mentions(x->b, v) || mentions(x->c, v) || mentions(x->d, v)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (mentions(x->items[i], v)) return true;
    return false;
}
static bool only_parameters(const cpp_node *x)
{
    if (!x) return true;
    if (x->kind == CPP_NAME) return x->name->kind == CPP_PARAMETER && !x->name->writes;
    if (x->kind == CPP_INDEX || (x->kind == CPP_UNARY && x->op[0] == '*')) return false;
    if (!only_parameters(x->a) || !only_parameters(x->b) || !only_parameters(x->c)) return false;
    for (size_t i = 0; i < x->count; ++i)
        if (!only_parameters(x->items[i])) return false;
    return true;
}
static bool needs_destruction(cpp_lifter *l, size_t type)
{
    cpp_class_use *use = cpp_use_class(l, type);
    for (const cpp_method *m = use ? use->methods : NULL; m; m = m->next)
        if (m->role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR) return true;
    for (size_t i = 0; use && i < use->slot_count; ++i) {
        const cpp_slot *s = cpp_slot_of(l, use, i);
        if (s && s->destructor) return true;
    }
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    for (size_t i = 0; i < k->base_count; ++i)
        if (needs_destruction(l, k->bases[i].type)) return true;
    return false;
}
/* Whether the text can leave a base's construction to the compiler: the table
 * it would set is there. (Of a class nothing is made of, it may be missing.) */
static bool makes_itself(const cpp_lifter *l, size_t type, unsigned depth)
{
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    if (depth > 32 || (cpp_slot_count(l, type) && !cpp_table_of(l, type, 0))) return false;
    for (size_t i = 0; i < k->base_count; ++i)
        if (!makes_itself(l, k->bases[i].type, depth + 1)) return false;
    return true;
}
static size_t direct_base_at(const cpp_lifter *l, size_t type, int64_t offset, size_t base)
{
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    for (size_t i = 0; i < k->base_count; ++i)
        if (k->bases[i].type == base && k->bases[i].offset == offset && !k->bases[i].is_virtual) return i;
    return CPP_NONE;
}
static bool reads_table(const cpp_lifter *l, const cpp_node *x, const cpp_name *self, const xxdecompiler_cpp_class *k)
{
    const cpp_node *base;
    int64_t offset;
    if (!x) return false;
    if (cpp_access(l, x, &base, &offset) && base->kind == CPP_NAME && base->name == self)
        for (size_t t = 0; t < k->table_count; ++t)
            if (offset < k->tables[t].offset + (int64_t)l->pointer && offset + (int64_t)x->type->size > k->tables[t].offset) return true;
    if (reads_table(l, x->a, self, k) || reads_table(l, x->b, self, k) || reads_table(l, x->c, self, k)) return true;
    for (size_t i = 0; i < x->count; ++i)
        if (reads_table(l, x->items[i], self, k)) return true;
    return false;
}
/* Takes the part away that the compiler of a constructor or a destructor adds
 * by itself. False: it is not all there in the known form; nothing is changed. */
static bool take_life_apart(cpp_lifter *l, bool makes)
{
    const cpp_name *self = l->f->parameters[0];
    const size_t type = l->owner->index;
    if (type == CPP_NONE) return true; /* Without tables there is nothing to see: its body is what it is. */
    const xxdecompiler_cpp_class *k = l->p->classes + type;
    cpp_node *body = l->f->body;
    bool *gone = cpp_new(l->arena, (body->count + 1) * sizeof(*gone));
    bool *made = cpp_new(l->arena, (k->base_count + 1) * sizeof(*made));
    size_t found = 0, last = 0, stores = 0;
    if (!gone || !made || !k->table_count) return false;
    for (size_t t = 0; t < k->table_count; ++t) {
        /* The last store of each table decides; the ones before are a base's. */
        size_t at = CPP_NONE;
        for (size_t i = 0; i < body->count; ++i) {
            int64_t offset, part;
            const size_t of = table_store(l, body->items[i], self, &offset, &part);
            if (of == type && offset == k->tables[t].offset && part == offset) {
                if (at != CPP_NONE) return false;
                at = i;
            }
        }
        if (at == CPP_NONE) return false;
        gone[at] = true;
        ++found;
        if (at > last) last = at;
    }
    if (makes) {
        bool begun = false;
        for (size_t i = 0; i <= last; ++i) {
            const cpp_node *s = body->items[i], *call = plain_call(s), *base;
            int64_t offset, part;
            if (gone[i]) {
                ++stores;
                begun = true;
                continue;
            }
            if (quiet(s) && !(s->a && cpp_has_call(s->a))) continue;
            if (table_store(l, s, self, &offset, &part) != CPP_NONE) {
                gone[i] = true; /* A base's, before the class's own. */
                continue;
            }
            if (call) {
                xxdecompiler_cpp_known b;
                xxdecompiler_cpp_role role;
                cpp_class_use *of = cpp_class_of_function(l, call->a->name, &b, &role);
                const size_t skipped = l->p->x86_32 && call->count > 1 ? 2 : 1;
                if (begun || stores || !of || role != XXDECOMPILER_CPP_ROLE_CONSTRUCTOR || of->index == CPP_NONE || !call->count || call->count != call->a->name->type->parameter_count) return false;
                base = cpp_split(l, call->items[0], &offset);
                const size_t which = base->kind == CPP_NAME && base->name == self ? direct_base_at(l, type, offset, of->index) : CPP_NONE;
                if (which == CPP_NONE || made[which] || l->initializer_count == CPP_INITIALIZERS) return false;
                if (s->a->kind == CPP_ASSIGN && s->a->a->name->reads) return false;
                for (size_t b2 = which; b2 < k->base_count; ++b2)
                    if (made[b2]) return false;
                for (size_t a = skipped - 1; a < call->count; ++a)
                    if (a && (!only_parameters(call->items[a]) || mentions(call->items[a], self))) return false;
                cpp_method *m = cpp_add_method(l, of, role, call->a->name->address, of->last, NULL, call->a->name->type->parameters + skipped, call->count - skipped);
                cpp_node *c = m ? cpp_node_new(l->f, CPP_CALL, NULL) : NULL;
                if (!c) return false;
                m->said = b.text;
                c->count = call->count - skipped;
                c->items = call->items + skipped;
                l->initializers[l->initializer_count].of = of;
                l->initializers[l->initializer_count++].call = c;
                made[which] = gone[i] = true;
                continue;
            }
            /* Its own fields may be set before the table is. */
            if (s->kind != CPP_EXPRESSION || s->a->kind != CPP_ASSIGN || cpp_has_call(s->a)) return false;
            if (s->a->a->kind != CPP_NAME && (!cpp_access(l, s->a->a, &base, &offset) || base->kind != CPP_NAME || base->name != self)) return false;
            begun = true;
        }
        for (size_t b = 0; b < k->base_count; ++b)
            if (!made[b]) {
                cpp_class_use *of = cpp_use_class(l, k->bases[b].type);
                if (!of || !makes_itself(l, k->bases[b].type, 0)) return false;
                of->needs_default = true;
                for (const cpp_method *m = of->methods; m; m = m->next)
                    if (m->role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR) return false;
                for (size_t i = last + 1; i < body->count; ++i) { /* Its table must not come again. */
                    int64_t offset, part;
                    if (table_store(l, body->items[i], self, &offset, &part) != CPP_NONE) return false;
                }
            }
    } else {
        /* A value may be read before the table is set, as long as it is not the table. */
        for (size_t i = 0; i <= last; ++i) {
            const cpp_node *s = body->items[i];
            if (gone[i]) continue;
            if (s->kind == CPP_EXPRESSION && s->a->kind == CPP_ASSIGN && s->a->a->kind == CPP_NAME && !cpp_has_effect(s->a->b) && !reads_table(l, s->a->b, self, k)) continue;
            if (!quiet(s) || (s->a && (cpp_has_effect(s->a) || reads_table(l, s->a, self, k)))) return false;
        }
        size_t end = body->count;
        while (end && (quiet(body->items[end - 1]) || (body->items[end - 1]->kind == CPP_RETURN && !plain_call(body->items[end - 1])))) --end;
        for (size_t b = 0; b < k->base_count; ++b) {
            /* The bases go in the order they came, the last call last. */
            if (!needs_destruction(l, k->bases[b].type)) continue;
            while (end && quiet(body->items[end - 1])) --end;
            const cpp_node *call = end ? plain_call(body->items[end - 1]) : NULL;
            xxdecompiler_cpp_known n = {0};
            xxdecompiler_cpp_role role = XXDECOMPILER_CPP_ROLE_UNKNOWN;
            int64_t offset;
            cpp_class_use *of = call ? cpp_class_of_function(l, call->a->name, &n, &role) : NULL;
            if (!of || role != XXDECOMPILER_CPP_ROLE_DESTRUCTOR || of->index != k->bases[b].type || call->count != 1) return false;
            const cpp_node *base = cpp_split(l, call->items[0], &offset);
            if (base->kind != CPP_NAME || base->name != self || offset != k->bases[b].offset) return false;
            cpp_method *m = cpp_add_method(l, of, role, call->a->name->address, of->last, NULL, NULL, 0);
            if (!m) return false;
            m->said = n.text;
            if (body->items[end - 1]->kind == CPP_EXPRESSION && body->items[end - 1]->a->kind == CPP_ASSIGN) {
                /* What a destructor gives back is nothing; only a return may name it. */
                const cpp_name *v = body->items[end - 1]->a->a->name;
                for (size_t i = 0; i < end - 1; ++i)
                    if (mentions(body->items[i], v) && body->items[i]->kind != CPP_DECLARE) return false;
            }
            gone[--end] = true;
        }
        for (size_t i = last + 1; i < body->count; ++i) {
            int64_t offset, part;
            if (!gone[i] && table_store(l, body->items[i], self, &offset, &part) != CPP_NONE) return false;
        }
        /* A return in the middle would skip the calls in the C text, not in C++. */
        if (end < body->count)
            for (size_t i = 0; i < end; ++i) {
                const cpp_node *s = body->items[i];
                cpp_node *probe = s->kind == CPP_BLOCK || (s->kind >= CPP_IF && s->kind <= CPP_SWITCH) ? (cpp_node *)s : NULL;
                if (s->kind == CPP_RETURN || s->kind == CPP_GOTO || s->kind == CPP_LABEL) return false;
                if (probe && !strip_returns(l, probe, NULL, true)) return false;
            }
    }
    for (size_t i = 0; i < body->count; ++i)
        if (gone[i] && (body->items[i] = nothing(l)) == NULL) return false;
    return found != 0;
}

/* ---- The definition ------------------------------------------------------- */
static bool pointer_sized(const cpp_lifter *l, const cpp_type *t) { return t && t->size == l->pointer && (t->kind == CPP_INTEGER || t->kind == CPP_POINTER); }
static bool untouched(const cpp_name *v) { return !v->writes && !v->addressed; }
static void find_returns(const cpp_lifter *l, const cpp_node *s, const cpp_name *first, unsigned *same, unsigned *other)
{
    int64_t offset = 0;
    if (!s) return;
    if (s->kind == CPP_RETURN) {
        const cpp_node *base = s->a ? cpp_split(l, s->a, &offset) : NULL;
        for (unsigned i = 0; base && !offset && i < 8 && base->kind == CPP_NAME && base->name != first && base->name->kind == CPP_LOCAL && base->name->set_to; ++i) base = cpp_split(l, base->name->set_to, &offset);
        /* "return memcpy(result, ...)" gives it back, too: what such a call gives is not known. */
        if (base && base->kind == CPP_CALL && base->count) {
            int64_t more;
            const cpp_node *to = cpp_split(l, base->items[0], &more);
            if (to->kind == CPP_NAME && to->name == first && !more) base = to, offset = 0;
        }
        ++*(base && base->kind == CPP_NAME && base->name == first && !offset ? same : other);
        return;
    }
    find_returns(l, s->b, first, same, other);
    find_returns(l, s->c, first, same, other);
    find_returns(l, s->d, first, same, other);
    for (size_t i = 0; s->kind == CPP_BLOCK && i < s->count; ++i) find_returns(l, s->items[i], first, same, other);
}
/* Whether the first parameter may be the address of a large result, which the
 * name does not state: such a function gives it back. */
static bool gives_first(const cpp_lifter *l, const xxdecompiler_cpp_known *k)
{
    unsigned same = 0, other = 0;
    if (!l->p->result_first || k->result_stated || l->first_parameter || !l->f->parameter_count) return false;
    find_returns(l, l->f->body, l->f->parameters[0], &same, &other);
    return same && !other;
}
/* The library's classes, where the C text has other parameters behind those of
 * the name: what a register held by chance; or has less: what is not used. */
static void type_library_parameters(cpp_lifter *l, const xxdecompiler_cpp_known *k)
{
    const size_t count = l->f->parameter_count - l->first_parameter;
    if (!k->has_parameters || k->result_in_memory || k->parameter_count == count || (count > k->parameter_count && !l->p->itanium && !k->result_stated) || gives_first(l, k)) return;
    for (size_t i = 0; i < k->parameter_count; ++i)
        if (l->p->itanium && (k->parameters[i].letter == 'f' || k->parameters[i].letter == 'd')) return;
    for (size_t i = 0; i < k->parameter_count && i < count; ++i) {
        cpp_name *v = l->f->parameters[l->first_parameter + i];
        const char *own = cpp_text(l->arena, "param_%u", (unsigned)(l->first_parameter + i + 1));
        if (!own || strcmp(own, v->text) || v->of || !untouched(v) || !pointer_sized(l, v->type)) continue;
        if ((v->of = cpp_library_named(l, k->parameters[i].class_name, k->parameters[i].brief)) != NULL) v->is_reference = k->parameters[i].is_reference;
    }
}
static void type_parameters(cpp_lifter *l, const xxdecompiler_cpp_known *k)
{
    /* Where a `this` may stand first, or stands there without being written as one, the names' order says nothing. */
    const bool in_order = l->first_parameter || k->role == XXDECOMPILER_CPP_ROLE_FREE || k->role == XXDECOMPILER_CPP_ROLE_STATIC;
    if (in_order) type_library_parameters(l, k);
    if (!k->has_parameters || k->result_in_memory) return;
    const size_t count = l->f->parameter_count - l->first_parameter;
    const bool extra = k->parameter_count < count && !l->first_parameter && in_order && l->pointer == 8 && k->one_meaning && !l->f->type->variadic &&
                       (l->p->itanium ? count <= 8 && !gives_first(l, k) : count <= 4 && l->p->windows && k->result_stated);
    if (!extra && k->parameter_count != count) return;
    for (size_t i = 0; extra && l->p->itanium && i < k->parameter_count; ++i)
        if (k->parameters[i].letter == 'f' || k->parameters[i].letter == 'd') return;
    for (size_t i = 0; i < k->parameter_count; ++i) {
        cpp_name *v = l->f->parameters[l->first_parameter + i];
        if (!k->parameters[i].class_name || v->of || !untouched(v) || !pointer_sized(l, v->type)) continue;
        cpp_class_use *use = !in_order || gives_first(l, k) ? NULL : cpp_library_named(l, k->parameters[i].class_name, k->parameters[i].brief);
        if (!use && ((use = cpp_use_named(l, k->parameters[i].class_name)) == NULL || !use->exact)) continue;
        if (extra) {
            if (use->index == CPP_NONE || !cpp_has_virtual_base(l, use->index)) continue;
            l->kept_parameters = k->parameter_count;
        }
        v->of = use;
        v->is_reference = k->parameters[i].is_reference;
    }
}
/* The class list has no function of its own to supply fields. Look for
 * accesses through parameters whose C++ names state a virtual hierarchy.
 * Only carry a displacement across straight-line, side-effect-free stores. */
static void member_accesses(cpp_lifter *l, cpp_node *x)
{
    if (!x) return;
    if (x->kind == CPP_CALL) virtual_call(l, x, true);
    if (x->kind == CPP_INDEX || x->kind == CPP_UNARY) field(l, x);
    member_accesses(l, x->a);
    member_accesses(l, x->b);
    member_accesses(l, x->c);
    member_accesses(l, x->d);
    for (size_t i = 0; i < x->count; ++i) member_accesses(l, x->items[i]);
}
void cpp_learn_members(cpp_lifter *l)
{
    if (!l->p->named_address || !l->p->known || !l->p->body) return;
    cpp_class_use *first = l->uses;
    while (first && (!first->complete || !cpp_has_virtual_base(l, first->index))) first = first->next;
    if (!first) return;
    size_t read = 0, bytes = 0;
    for (size_t i = 0; i < 4096 && read < 64 && bytes < 512 * 1024; ++i) {
        const uint64_t address = l->p->named_address(l->p->context, i);
        if (!address) break;
        xxdecompiler_cpp_known k;
        if (!cpp_known_of(l, address, NULL, &k) || !k.one_meaning || !k.has_parameters || k.result_in_memory ||
            (k.role != XXDECOMPILER_CPP_ROLE_FREE && k.role != XXDECOMPILER_CPP_ROLE_STATIC)) continue;
        bool relevant = false;
        for (size_t j = 0; !relevant && j < k.parameter_count; ++j)
            for (const cpp_class_use *u = first; k.parameters[j].class_name && u; u = u->next)
                if (u->complete && u->exact && u->index != CPP_NONE && !strcmp(u->name, k.parameters[j].class_name) && cpp_has_virtual_base(l, u->index)) relevant = true;
        if (!relevant) continue;
        ++read;
        const char *text = l->p->body(l->p->context, address);
        cpp_function f;
        if (!text || strlen(text) >= 65536) continue;
        bytes += strlen(text);
        if (!cpp_read(&f, l->arena, text, l->pointer)) continue;
        cpp_lifter scan = *l;
        scan.f = &f;
        scan.kept_parameters = f.parameter_count;
        cpp_count_uses(&f);
        type_parameters(&scan, &k);
        for (size_t j = 0; j < f.parameter_count; ++j) {
            cpp_class_use *u = f.parameters[j]->of;
            if (u && (u->index == CPP_NONE || !cpp_has_virtual_base(l, u->index))) f.parameters[j]->of = NULL;
        }
        for (size_t j = 0; j < f.body->count; ++j) {
            cpp_node *statement = f.body->items[j], **rhs;
            if (statement->kind == CPP_COMMENT || statement->kind == CPP_EMPTY || (statement->kind == CPP_DECLARE && !statement->a)) continue;
            cpp_name *set = set_by(statement, &rhs);
            if (!set && statement->kind != CPP_RETURN) scan.values = NULL;
            member_accesses(&scan, statement);
            if (set && !cpp_has_effect(*rhs) && !set->addressed) remember(&scan, set, *rhs);
            else scan.values = NULL;
        }
        l->lives = scan.lives;
        l->bodies = scan.bodies;
    }
    cpp_settle_fields(l);
}
static bool define_member(cpp_lifter *l, cpp_class_use *use, xxdecompiler_cpp_role role, const xxdecompiler_cpp_known *k, size_t slot, int64_t delta)
{
    cpp_function *f = l->f;
    /* The slot identifies the class even when the declaration needs a
     * neutral identifier, for example for a template specialization. */
    if (!use || (!use->exact && slot == CPP_NONE) || !cpp_whole(l, use) || !f->parameter_count || k->result_in_memory) return false;
    cpp_name *self = f->parameters[0];
    /* A virtual slot establishes the receiver even when no instruction
     * reads its register and the C text guessed a narrow integer for it. */
    if (!untouched(self) || (!pointer_sized(l, self->type) && (slot == CPP_NONE || self->reads || self->type->kind != CPP_INTEGER))) return false;
    size_t skipped = 1;
    if (l->p->x86_32) {
        if (!f->type->convention || strcmp(f->type->convention, "__fastcall")) return false;
        if (f->parameter_count > 1) {
            const cpp_name *edx = f->parameters[1];
            if (edx->reads || edx->writes || edx->addressed || !pointer_sized(l, edx->type)) return false;
            skipped = 2;
        }
    }
    const size_t count = f->parameter_count - skipped;
    if (k->text && (!k->has_parameters || k->parameter_count != count)) return false;
    bool real = false, whole = false;
    for (size_t i = skipped; i < f->parameter_count; ++i) *(f->parameters[i]->type->kind == CPP_REAL ? &real : &whole) = true;
    if (real && whole && k->text && l->p->itanium && l->pointer == 8)
        for (size_t i = 0; i < count; ++i) /* The registers do not tell the order; the name does. */
            if ((f->parameters[skipped + i]->type->kind == CPP_REAL) != (k->parameters[i].letter == 'f' || k->parameters[i].letter == 'd')) return false;
    l->owner = use;
    l->first_parameter = skipped;
    l->kept_parameters = count;
    if (role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR || role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR) {
        const bool makes = role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR;
        if (!makes && count) return false;
        const bool must = l->p->returns_this && f->type->to->kind != CPP_VOID && (makes || l->p->itanium);
        /* Taking apart construction requires fixed base offsets and an
         * identifiable table. A virtual base needs a separate protocol. */
        if (use->index != CPP_NONE && (!cpp_slot_count(l, use->index) || cpp_has_virtual_base(l, use->index))) return false;
        cpp_node *kept = f->body;
        if (!take_life_apart(l, makes)) return false;
        if (!strip_returns(l, kept, self, must)) return false;
        l->drop_result = true;
    }
    type_parameters(l, k);
    self->of = use;
    self->is_this = true;
    self->delta = delta;
    const cpp_type **types = cpp_new(l->arena, (count + 1) * sizeof(*types));
    if (!types) return false;
    for (size_t i = 0; i < count; ++i) {
        const cpp_name *v = f->parameters[skipped + i];
        types[i] = v->of ? pointer_type(l, v->of) : v->type;
        if (v->is_reference) {
            cpp_type *t = cpp_new(l->arena, sizeof(*t));
            if (!t) return false;
            *t = *types[i];
            t->reference = true;
            types[i] = t;
        }
    }
    const char *name = role == XXDECOMPILER_CPP_ROLE_MEMBER ? k->text && cpp_plain_name(k->member) ? k->member : NULL : use->last;
    const cpp_type *result = f->type->to;
    bool is_const = k->is_const;
    if (role == XXDECOMPILER_CPP_ROLE_MEMBER && slot != CPP_NONE) {
        const size_t part = cpp_part_at(l, use->index, delta);
        cpp_class_use *of = part == CPP_NONE ? NULL : cpp_use_class(l, part);
        cpp_slot *s = of ? cpp_slot_of(l, of, slot) : NULL;
        if (!s || s->destructor || s->deleting || (name && strcmp(name, s->name))) return false;
        /* The definition decides the declaration; a use that disagrees stays C. */
        for (size_t i = 0; i < count; ++i)
            if (f->parameters[skipped + i]->of) types[i] = f->parameters[skipped + i]->type, f->parameters[skipped + i]->of = NULL, f->parameters[skipped + i]->is_reference = false;
        if (l->frozen) {
            if (!s->used || !cpp_same_type(s->result, result) || s->parameter_count != count) return false;
            for (size_t i = 0; i < count; ++i)
                if (!cpp_same_type(s->parameters[i], types[i])) return false;
        } else {
            if (s->stated_count != CPP_NONE && s->stated_count != count) return false;
            if (!cpp_slot_says(l, s, result, types, count)) return false;
        }
        name = s->name;
        is_const = s->is_const;
        of->complete = true;
    }
    if (!name || (role == XXDECOMPILER_CPP_ROLE_MEMBER && !strcmp(name, use->last))) return false;
    l->method = cpp_add_method(l, use, role, l->address, cpp_text(l->arena, "%s", name), role == XXDECOMPILER_CPP_ROLE_MEMBER ? result : NULL, types, count);
    if (!l->method) return false;
    l->method->said = k->text;
    l->method->slot = slot;
    l->method->is_const = is_const;
    l->method->defined = true;
    l->defines = role == XXDECOMPILER_CPP_ROLE_MEMBER ? CPP_DEFINES_METHOD : role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR ? CPP_DEFINES_CONSTRUCTOR : CPP_DEFINES_DESTRUCTOR;
    use->complete = true;
    return true;
}
/* A parameter whose table of functions is called through. */
static void find_objects(cpp_lifter *l, const cpp_node *x)
{
    if (!x) return;
    if (x->kind == CPP_CALL && x->count) {
        const cpp_node *callee = x->a, *table, *self;
        int64_t slot, zero, offset;
        if (callee->kind == CPP_UNARY && !strcmp(callee->op, "*")) callee = callee->a;
        const cpp_node *first = cpp_split(l, x->items[0], &offset);
        if (callee->kind == CPP_CAST && callee->type->kind == CPP_POINTER && callee->type->to->kind == CPP_FUNCTION && first->kind == CPP_NAME && !offset && !first->name->of && first->name->kind == CPP_PARAMETER &&
            untouched(first->name) && pointer_sized(l, first->name->type) && cpp_access(l, callee->a, &table, &slot) && cpp_access(l, table, &self, &zero) && !zero && self->kind == CPP_NAME && self->name == first->name)
            first->name->of = cpp_use_neutral(l, first->name->text, "a class with virtual functions; nothing states which one");
    }
    find_objects(l, x->a);
    find_objects(l, x->b);
    find_objects(l, x->c);
    find_objects(l, x->d);
    for (size_t i = 0; i < x->count; ++i) find_objects(l, x->items[i]);
}
static bool define(cpp_lifter *l)
{
    xxdecompiler_cpp_known k;
    const bool known = cpp_known_of(l, l->address, NULL, &k);
    size_t type, slot;
    int64_t delta;
    l->defined_name = l->f->name;
    l->c_linkage = true;
    l->first_parameter = 0;
    l->kept_parameters = l->f->parameter_count;
    if (l->plain) return true;
    const char *why = NULL;
    size_t whose = CPP_NONE; /* The class of its first parameter. */
    if (known && k.role != XXDECOMPILER_CPP_ROLE_C && k.role != XXDECOMPILER_CPP_ROLE_UNKNOWN) {
        const bool this_proven = k.role == XXDECOMPILER_CPP_ROLE_MEMBER || k.role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR || k.role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR;
        size_t of_slot = CPP_NONE;
        for (size_t c = 0; k.class_name && c < l->p->class_count; ++c)
            if (!strcmp(l->p->classes[c].name, k.class_name)) whose = c;
        if (whose != CPP_NONE && k.role != XXDECOMPILER_CPP_ROLE_THUNK && cpp_slot_of_named(l, l->address, whose, &slot)) of_slot = slot;
        /* Itanium names omit this. For a scoped name with a complete
         * parameter list, an extra leading pointer is evidence for it.
         * Exclude clones and a hidden result pointer returned to the caller. */
        const bool inferred = of_slot == CPP_NONE && l->p->itanium && k.role == XXDECOMPILER_CPP_ROLE_SCOPED && k.one_meaning &&
                              k.has_parameters && l->f->parameter_count && k.parameter_count == l->f->parameter_count - 1 &&
                              l->f->parameters[0]->type->kind == CPP_POINTER && !gives_first(l, &k);
        if (!this_proven && of_slot == CPP_NONE && k.role != XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR) whose = CPP_NONE;
        if ((this_proven || inferred || of_slot != CPP_NONE) && k.class_name && k.role <= XXDECOMPILER_CPP_ROLE_DESTRUCTOR) {
            const xxdecompiler_cpp_role role = this_proven ? k.role : XXDECOMPILER_CPP_ROLE_MEMBER;
            if (role != XXDECOMPILER_CPP_ROLE_MEMBER) of_slot = CPP_NONE;
            if (cpp_part_only(l, l->f->name, cpp_use_named(l, k.class_name))) why = "it makes or destroys only the part of a derived object";
            else if (!l->free_form && define_member(l, cpp_use_named(l, k.class_name), role, &k, of_slot, 0)) {
                if (inferred) cpp_say(l, "The extra first pointer parameter is inferred to be this.");
                return true;
            } else if (role != XXDECOMPILER_CPP_ROLE_MEMBER) why = "what the compiler adds to a constructor or destructor is not all there in the known form";
            else why = "its parameters do not match its name one by one";
        } else if (k.role == XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR || k.role == XXDECOMPILER_CPP_ROLE_THUNK) why = "the compiler makes this function by itself; C++ has no text for it";
        else if (k.role == XXDECOMPILER_CPP_ROLE_SCOPED) why = "its name does not state whether it has a `this`";
        else l->c_linkage = k.role != XXDECOMPILER_CPP_ROLE_FREE;
    } else if (!known) {
        const cpp_life *life = cpp_life_of(l, l->address);
        if (life && life->type != CPP_NONE) whose = life->type;
        if (life && life->type != CPP_NONE && (life->role == XXDECOMPILER_CPP_ROLE_CONSTRUCTOR || life->role == XXDECOMPILER_CPP_ROLE_DESTRUCTOR)) {
            if (!l->free_form && define_member(l, cpp_use_class(l, life->type), life->role, &k, CPP_NONE, 0)) return true;
            why = "what the compiler adds to a constructor or destructor is not all there in the known form";
        } else if (life && life->role == XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR) why = "the compiler makes this function by itself (it destroys an object and frees it); C++ has no text for it";
        else if (cpp_slot_owner(l, l->address, &type, &slot, &delta)) {
            if (!l->free_form && define_member(l, cpp_use_class(l, type), XXDECOMPILER_CPP_ROLE_MEMBER, &k, slot, delta)) return true;
            if (!delta) whose = type;
            why = "it is in a table of virtual functions, but its form does not fit the place";
        }
    }
    if (why && !l->free_form) return cpp_give_up(l, "%s", why);
    if (why) cpp_say(l, "Written as a C function: %s.", why);
    if (l->f->parameter_count && whose != CPP_NONE && untouched(l->f->parameters[0]) && pointer_sized(l, l->f->parameters[0]->type) && !cpp_has_virtual_base(l, whose)) {
        cpp_class_use *use = cpp_use_class(l, whose);
        if (use && use->exact) l->f->parameters[0]->of = use;
    }
    if (known) type_parameters(l, &k);
    find_objects(l, l->f->body);
    return true;
}
static void note_tables(cpp_lifter *l, const cpp_node *x)
{
    int64_t value, part;
    if (!x) return;
    if (cpp_number_of(x, &value)) {
        const uint64_t address = l->pointer == 4 ? (uint32_t)value : (uint64_t)value;
        size_t type = cpp_table_at(l, address, &part);
        if (type != CPP_NONE) cpp_say(l, "0x%llx is a table of virtual functions of %s.", (unsigned long long)address, l->p->classes[type].name);
        else if ((type = cpp_type_info_at(l, address)) != CPP_NONE) cpp_say(l, "0x%llx is the type_info of %s.", (unsigned long long)address, l->p->classes[type].name);
        return;
    }
    note_tables(l, x->a);
    note_tables(l, x->b);
    note_tables(l, x->c);
    note_tables(l, x->d);
    for (size_t i = 0; i < x->count; ++i) note_tables(l, x->items[i]);
}
/* The first unnamed x86 word may be read directly, without advancing
 * the list. Only an unconditional scalar read can move before va_end. */
static cpp_node *first_word(cpp_node *x, const cpp_name *area)
{
    if (!x) return NULL;
    if (x->kind == CPP_CAST) return first_word(x->a, area);
    if (x->kind == CPP_BINARY && strcmp(x->op, "&&") && strcmp(x->op, "||")) {
        cpp_node *left = first_word(x->a, area);
        return left ? left : first_word(x->b, area);
    }
    if (x->kind != CPP_UNARY || strcmp(x->op, "*") || !x->type || x->type->kind != CPP_INTEGER ||
        x->type->size != 4 || x->type->is_volatile || x->a->kind != CPP_CAST) return NULL;
    return x->a->a->kind == CPP_NAME && x->a->a->name == area ? x : NULL;
}
static void lift_first_word(cpp_lifter *l)
{
    cpp_function *f = l->f;
    if (!l->p->x86_32 || l->p->itanium || !f->type->variadic || f->body->kind != CPP_BLOCK) return;
    for (const cpp_name *n = f->names; n; n = n->next)
        if (!strcmp(n->text, "va_word")) return;
    cpp_node *area = NULL;
    for (size_t i = 0; i < f->body->count; i++) {
        cpp_node *s = f->body->items[i];
        if (s->kind == CPP_EMPTY || s->kind == CPP_COMMENT || (s->kind == CPP_DECLARE && !s->a)) continue;
        if (s->kind == CPP_EXPRESSION && s->a->kind == CPP_CALL && s->a->a->kind == CPP_VERBATIM &&
            !strcmp(s->a->a->text, area ? "va_end" : "va_start")) continue;
        if (!area && s->kind == CPP_DECLARE && !strcmp(s->name->text, "va_area") && s->name->writes == 1 &&
            s->name->reads == 1 && s->a->kind == CPP_CAST && s->a->a->kind == CPP_NAME && !strcmp(s->a->a->name->text, "va_args")) {
            area = s;
            continue;
        }
        if (!area || s->kind != CPP_RETURN || cpp_has_effect(s->a)) return;
        cpp_node *read = first_word(s->a, area->name);
        if (!read) return;
        cpp_node *argument = verbatim(l, "va_arg(va_args, int)", cpp_scalar(f, "int"));
        if (!argument) return;
        area->a = argument;
        area->name->text = "va_word";
        area->type = area->name->type = read->type;
        cpp_node *word = cpp_name_node(f, area->name);
        if (word) *read = *word;
        return;
    }
}
bool cpp_lift(cpp_lifter *l)
{
    cpp_count_uses(l->f);
    l->values = NULL;
    l->lifted = 0;
    l->initializer_count = 0;
    l->mentions = NULL;
    l->method = NULL;
    l->owner = NULL;
    l->writes_this = l->drop_result = l->uses_new = l->uses_typeinfo = false;
    l->defines = CPP_DEFINES_FREE;
    if (!l->plain) cpp_library_start(l);
    if (!define(l)) return cpp_give_up(l, "its definition does not fit");
    if (!l->plain) cpp_library_prove(l);
    if (!l->plain) {
        for (size_t i = 0; i < l->initializer_count; ++i) {
            cpp_node *c = l->initializers[i].call;
            cpp_node **items = cpp_new(l->arena, (c->count + 1) * sizeof(*items));
            if (!items) return false;
            for (size_t j = 0; j < c->count; ++j)
                if ((items[j] = lift(l, c->items[j])) == NULL) return cpp_give_up(l, "an argument could not be written");
            c->items = items;
        }
        cpp_node *body = lift_statement(l, l->f->body);
        if (!body || l->arena->status != XXDECOMPILER_OK) return cpp_give_up(l, "its body could not be written");
        l->f->body = body;
        do cpp_count_uses(l->f);
        while (sweep(l, l->f->body));
        while (!l->first_parameter && l->f->parameter_count > l->kept_parameters) {
            const cpp_name *last = l->f->parameters[l->f->parameter_count - 1];
            if (last->reads || !untouched(last)) break;
            --l->f->parameter_count;
        }
        lift_first_word(l);
        drop_remarks(l, l->f->body);
        if (l->method && l->writes_this && l->method->is_const) {
            l->method->is_const = false;
            for (cpp_class_use *use = l->uses; use; use = use->next)
                for (size_t i = 0; use->slots && i < use->slot_count; ++i)
                    if (use->slots[i].name && !strcmp(use->slots[i].name, l->method->name)) use->slots[i].is_const = false;
        }
    }
    note_tables(l, l->f->body);
    return l->arena->status == XXDECOMPILER_OK && !l->failed;
}
