/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_CPP_LIFT_H
#define XXDECOMPILER_CPP_LIFT_H
#include "xxdecompiler_cpp_tree.h"
#include <xxdecompiler/xxdecompiler_cpp_text.h>

#define CPP_NONE SIZE_MAX

/* A place in the table of virtual functions, as every class that has it calls it. */
typedef struct cpp_slot {
    const char *name;
    bool stated;      /* The name is the program's, not ours. */
    bool destructor;  /* Itanium: the first of its two places. */
    bool deleting;    /* Itanium: the second. */
    bool is_const;
    bool conflict;    /* Used in ways one declaration cannot hold. */
    bool used;        /* result and parameters come from a use. */
    bool declared;    /* A header of the standard library declares it so. */
    const cpp_type *result;
    const cpp_type **parameters;
    size_t parameter_count;
    size_t stated_count; /* Parameters its name states, or CPP_NONE. */
} cpp_slot;

typedef struct cpp_field {
    struct cpp_field *next;
    int64_t offset;
    const cpp_type *type;
    unsigned count; /* Accesses. */
    bool chosen;
    const char *name;
} cpp_field;

typedef struct cpp_method {
    struct cpp_method *next;
    xxdecompiler_cpp_role role; /* MEMBER, CONSTRUCTOR or DESTRUCTOR. */
    uint64_t address;
    const char *name; /* As it is called: "get". */
    const char *said; /* The program's own words, or NULL. */
    size_t slot;      /* Of a virtual one, or CPP_NONE. */
    const cpp_type *result;
    const cpp_type **parameters;
    size_t parameter_count;
    bool is_const, defined, unwinds_never;
} cpp_method;

struct cpp_library_class;
/* A class the text speaks of. */
typedef struct cpp_class_use {
    struct cpp_class_use *next;
    size_t index;      /* Of program->classes, or CPP_NONE. */
    const char *name;  /* As the text writes it, with its scope: "depot::Thing". */
    const char *last;  /* The end of that: "Thing". */
    const char *scope; /* "depot", "" for an unnamed namespace, or NULL. A class around it is written as a namespace, which has the same names. */
    const char *stated; /* The program's name for it where the text's differs, or NULL. */
    const char *key;
    bool exact;        /* The name is the program's own: tables and types bear it. */
    const char *header; /* An exception class of the standard library is declared there, or NULL. */
    bool complete;     /* It is declared with its contents. */
    bool printed;
    bool base_unsure;  /* A field may belong to the last base. */
    cpp_field *fields;
    cpp_method *methods;
    cpp_slot *slots;   /* Those it introduces; by the place in the table. */
    size_t slot_count; /* Of the whole table. */
    uint64_t size;     /* 0: not known. */
    const char *why;   /* Where the size is from. */
    const char *note;
    bool needs_default; /* A constructor without parameters is called implicitly. */
    bool sizing;
    /* The layout, by the printer. */
    const struct cpp_library_class *library; /* One of the standard library: only its layout is said, and it is settled. */
    bool laid, laying, unfit;
    bool packed; /* Nothing in it is aligned to 8. */
    uint64_t end, align, room; /* Where its data ends; what the next base leaves it. */
    uint64_t limit; /* A derived class has data from here on. */
    const char *text;
} cpp_class_use;

/* What the body of a function without a name says of it. */
typedef struct cpp_life {
    struct cpp_life *next;
    uint64_t address;
    xxdecompiler_cpp_role role; /* UNKNOWN, CONSTRUCTOR, DESTRUCTOR or DELETING_DESTRUCTOR. */
    size_t type;       /* CPP_NONE: not known. */
    uint64_t size;     /* DELETING: what it frees; 0: not stated. */
    uint64_t destructor, release; /* DELETING: the two functions it calls; 0: none found. */
} cpp_life;

typedef struct cpp_mention {
    struct cpp_mention *next;
    uint64_t address;
    const char *text;
} cpp_mention;

typedef enum cpp_definition { CPP_DEFINES_FREE, CPP_DEFINES_METHOD, CPP_DEFINES_CONSTRUCTOR, CPP_DEFINES_DESTRUCTOR } cpp_definition;
typedef struct cpp_initializer {
    cpp_class_use *of;
    cpp_node *call; /* Its arguments. */
} cpp_initializer;
enum { CPP_INITIALIZERS = 32, CPP_NOTES = 16 };

typedef struct cpp_lifter {
    const xxdecompiler_cpp_program *p;
    xdc_arena *arena;
    unsigned pointer;
    uint64_t address;
    cpp_function *f;
    cpp_class_use *uses;
    cpp_life *lives;
    unsigned bodies; /* Read for this function. */
    bool plain;      /* Only C that a C++ compiler takes. */
    bool free_form;  /* The function itself stays a C one; what it uses may be C++. */
    bool frozen;     /* The classes are settled: nothing is added. */
    bool failed;
    char reason[200];
    cpp_mention *mentions;
    bool uses_new, uses_typeinfo, uses_intrinsics, uses_exception, uses_runtime; /* <exception>, <cxxabi.h> */
    bool is_noexcept; /* No exception leaves the function. */
    bool throws_out;  /* Exceptions are known to leave it. */
    const char *enums; /* Declarations of enumerations. */
    unsigned helpers; /* Bits of the printer's table. */
    unsigned neutral;
    /* The definition. */
    cpp_definition defines;
    cpp_class_use *owner;
    cpp_method *method;
    const char *defined_name; /* DEFINES_FREE */
    bool c_linkage;
    bool drop_result;         /* It has none in C++. */
    cpp_class_use *result_class; /* Every return gives an object of it. */
    bool result_other;
    size_t first_parameter, kept_parameters, parameters_at_start;
    cpp_initializer initializers[CPP_INITIALIZERS];
    size_t initializer_count;
    const char *notes[CPP_NOTES]; /* Comments before the definition. */
    size_t note_count;
    bool writes_this;
    /* While statements are walked. */
    struct cpp_known_value *values;
    struct seen_body *library_bodies; /* What was found in functions the program calls. */
    unsigned lifted, left; /* Virtual calls turned into C++, and those left as C. */
} cpp_lifter;

/* ---- Classes ---- */
size_t cpp_table_at(const cpp_lifter *l, uint64_t address, int64_t *offset); /* The class whose table it is. */
const xxdecompiler_cpp_table *cpp_table_of(const cpp_lifter *l, size_t type, int64_t offset);
size_t cpp_type_info_at(const cpp_lifter *l, uint64_t address);
bool cpp_has_virtual_base(const cpp_lifter *l, size_t type);
const xxdecompiler_cpp_table *cpp_virtual_table(const cpp_lifter *l, size_t type, size_t base);
const xxdecompiler_cpp_base *cpp_virtual_base(const cpp_lifter *l, size_t type, int64_t pointer, int64_t entry);
size_t cpp_slot_count(const cpp_lifter *l, size_t type);   /* Of its first table; 0: it has none. */
size_t cpp_primary_base(const cpp_lifter *l, size_t type); /* Whose table its own one starts with. */
bool cpp_base_at(const cpp_lifter *l, size_t type, size_t base, int64_t *offset); /* The class itself is at 0. */
size_t cpp_part_at(const cpp_lifter *l, size_t type, int64_t offset); /* The class with virtual functions whose part starts there. */
cpp_class_use *cpp_use_class(cpp_lifter *l, size_t type);
cpp_class_use *cpp_use_named(cpp_lifter *l, const char *name); /* Of the program where it describes one so called. */
cpp_class_use *cpp_use_neutral(cpp_lifter *l, const char *key, const char *note);
bool cpp_use_standard(cpp_lifter *l, cpp_class_use *use, bool part);
cpp_slot *cpp_slot_of(cpp_lifter *l, cpp_class_use *use, size_t slot); /* NULL: no such place. */
bool cpp_slot_says(cpp_lifter *l, cpp_slot *s, const cpp_type *result, const cpp_type **parameters, size_t count);
const cpp_life *cpp_life_of(cpp_lifter *l, uint64_t address);
/* The class that defines a function of the tables, and where in its table. */
bool cpp_slot_owner(cpp_lifter *l, uint64_t address, size_t *type, size_t *slot, int64_t *delta);
bool cpp_slot_of_named(const cpp_lifter *l, uint64_t address, size_t type, size_t *slot);
uint64_t cpp_class_size(cpp_lifter *l, size_t type);
bool cpp_plain_name(const char *name);
cpp_method *cpp_add_method(cpp_lifter *l, cpp_class_use *use, xxdecompiler_cpp_role role, uint64_t address, const char *name, const cpp_type *result, const cpp_type **parameters, size_t count);
cpp_field *cpp_field_at(cpp_lifter *l, cpp_class_use *use, int64_t offset, const cpp_type *type, cpp_class_use **owner);
void cpp_settle_fields(cpp_lifter *l);
bool cpp_known_of(cpp_lifter *l, uint64_t address, const char *name, xxdecompiler_cpp_known *k);
const cpp_type *cpp_letter_type(const cpp_function *f, char letter);
bool cpp_whole(const cpp_lifter *l, const cpp_class_use *use); /* Its contents can be declared. */
void cpp_learn_members(cpp_lifter *l); /* From named users of classes with virtual bases. */
void cpp_say(cpp_lifter *l, const char *format, ...); /* A note before the definition. */
bool cpp_give_up(cpp_lifter *l, const char *format, ...); /* Always false. */
void cpp_mention_function(cpp_lifter *l, uint64_t address, const char *text);

/* ---- Expressions of the C text ---- */
bool cpp_number_of(const cpp_node *x, int64_t *value);
/* x is base + offset; casts that change no bit are looked through. */
const cpp_node *cpp_split(const cpp_lifter *l, const cpp_node *x, int64_t *offset);
/* x reads or names memory: the address. */
bool cpp_access(const cpp_lifter *l, const cpp_node *x, const cpp_node **base, int64_t *offset);
bool cpp_same_node(const cpp_node *a, const cpp_node *b);
/* What a variable is known to hold at this place, else x itself. */
const cpp_node *cpp_value_of(const cpp_lifter *l, const cpp_node *x);

/* The tests of code written without its handlers become try and catch. */
bool cpp_put_tries(cpp_lifter *l);
cpp_class_use *cpp_class_of_function(cpp_lifter *l, const cpp_name *callee, xxdecompiler_cpp_known *k, xxdecompiler_cpp_role *role);
bool cpp_part_only(const cpp_lifter *l, const char *name, const cpp_class_use *use);
/* Rewrites l->f into C++. False: l->reason, or no memory. */
bool cpp_lift(cpp_lifter *l);
/* The class declarations, bases first. */
void cpp_measure(cpp_lifter *l); /* What the classes marked complete leave to their bases. */
bool cpp_print_classes(cpp_lifter *l, xdc_buffer *out);
bool cpp_print(cpp_lifter *l, xdc_buffer *out);
#endif
