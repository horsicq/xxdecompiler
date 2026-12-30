/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_CPP_TEXT_H
#define XXDECOMPILER_CPP_TEXT_H
#include <xxdecompiler/xxdecompiler.h>
#ifdef __cplusplus
extern "C" {
#endif

/* C++ text of a function of a C++ program.
 *
 * It is made from the C text this library prints for the function and from
 * what the program states about its classes and names. Everything the C++ text
 * says that the C text does not follows from those statements; what is only
 * inferred is marked as such in a comment, and names nobody states are neutral
 * (field_8, slot_2, class_1). What cannot be said in C++ stays in its C form,
 * inside extern "C", with a comment that gives the reason. */

/* What a name (or the ABI) states of a function. */
typedef enum xxdecompiler_cpp_role {
    XXDECOMPILER_CPP_ROLE_UNKNOWN = 0,
    XXDECOMPILER_CPP_ROLE_FREE,   /* A C++ function outside any class. */
    XXDECOMPILER_CPP_ROLE_SCOPED, /* In a class or a namespace; whether it has a `this` is not stated. */
    XXDECOMPILER_CPP_ROLE_MEMBER, /* Has a `this`. */
    XXDECOMPILER_CPP_ROLE_STATIC,
    XXDECOMPILER_CPP_ROLE_CONSTRUCTOR,
    XXDECOMPILER_CPP_ROLE_DESTRUCTOR,
    XXDECOMPILER_CPP_ROLE_DELETING_DESTRUCTOR,
    XXDECOMPILER_CPP_ROLE_THUNK,
    XXDECOMPILER_CPP_ROLE_PURE_VIRTUAL, /* What an unfilled slot leads to. */
    XXDECOMPILER_CPP_ROLE_NEW,
    XXDECOMPILER_CPP_ROLE_DELETE,
    XXDECOMPILER_CPP_ROLE_NEW_ARRAY,
    XXDECOMPILER_CPP_ROLE_DELETE_ARRAY,
    XXDECOMPILER_CPP_ROLE_DYNAMIC_CAST, /* __RTDynamicCast, __dynamic_cast */
    XXDECOMPILER_CPP_ROLE_TYPEID,       /* __RTtypeid */
    XXDECOMPILER_CPP_ROLE_C             /* Its name is a C one. */
} xxdecompiler_cpp_role;

typedef struct xxdecompiler_cpp_parameter {
    char letter;            /* As in xxdecompiler_prototypes.h; 0: no scalar, or one of unknown size. */
    const char *class_name; /* It is a pointer or a reference to this class, or NULL. */
    bool is_reference, is_const;
    const char *brief; /* class_name without what the standard library adds by itself ("std::vector<int>"), or NULL. */
} xxdecompiler_cpp_parameter;

typedef struct xxdecompiler_cpp_known {
    xxdecompiler_cpp_role role;
    const char *text;       /* As C++ writes it: "Shape::area(int) const"; NULL: it has no name. */
    const char *class_name; /* The scope, or NULL. */
    bool scope_is_class;    /* The scope is known to be a class, not a namespace. */
    const char *member;     /* The name without its scope. */
    bool is_const;
    bool has_parameters; /* They are all there, and none is a class by value. */
    const xxdecompiler_cpp_parameter *parameters; /* As written: without `this`. */
    size_t parameter_count;
    bool result_stated, result_in_memory; /* Only Microsoft's names state the result. */
    const char *class_brief; /* class_name in short, as a parameter's `brief`. */
    bool one_meaning; /* No other name of the same address contradicts these classes. */
    bool imported;    /* It is in another file. */
} xxdecompiler_cpp_known;

typedef struct xxdecompiler_cpp_base {
    size_t type;
    int64_t offset; /* Fixed part offset, or for virtual bases the Itanium vtable entry or Microsoft member displacement. */
    bool is_virtual;
    int32_t vbptr, vbentry; /* Microsoft virtual base: byte offsets of the vbptr and vbtable entry, or zero when unknown. */
} xxdecompiler_cpp_base;
typedef struct xxdecompiler_cpp_table {
    uint64_t address;
    int64_t offset;     /* Of the part of the object that points to it. */
    const uint64_t *slots;
    size_t slot_count;
} xxdecompiler_cpp_table;
typedef struct xxdecompiler_cpp_class {
    const char *name;  /* As C++ writes it. */
    const char *key;   /* "struct" or "class" where it is stated, or NULL. */
    const char *brief; /* The name in short, or NULL. */
    uint64_t type_info; /* The address of its type_info object. */
    const xxdecompiler_cpp_base *bases; /* Direct bases. Fixed ones by offset, followed by virtual ones. */
    size_t base_count;
    const xxdecompiler_cpp_table *tables; /* By offset. */
    size_t table_count;
} xxdecompiler_cpp_class;

/* Whose layout the classes of Microsoft's standard library have. */
typedef enum xxdecompiler_cpp_microsoft { XXDECOMPILER_CPP_MICROSOFT_UNKNOWN = 0, XXDECOMPILER_CPP_MICROSOFT_RELEASE, XXDECOMPILER_CPP_MICROSOFT_DEBUG } xxdecompiler_cpp_microsoft;

/* What is thrown. */
typedef struct xxdecompiler_cpp_thrown {
    const char *type; /* As a declaration has it. */
    char scalar;      /* As in xxdecompiler_eh_handler: 'i', 'u', 'f', 'b', 'p', 'e'; 'c': a class. */
    uint32_t size;    /* For a Microsoft class: 0 unless ThrowInfo states a plain copy, without bases or a destructor. */
    const char *key; /* Pointee's class, struct, union or enum key, if known. */
} xxdecompiler_cpp_thrown;

typedef struct xxdecompiler_cpp_program {
    bool itanium;          /* Whose C++ ABI: Itanium's or Microsoft's. */
    bool windows;
    bool x86_32;           /* `this` in ECX, the callee removes the arguments. */
    bool returns_this;     /* Constructors and destructors return `this` (Apple ARM64; Microsoft: constructors always do). */
    bool partial;          /* Other classes exist that the program says nothing about. */
    unsigned pointer_size; /* 4 or 8. */
    const xxdecompiler_cpp_class *classes;
    size_t class_count;
    void *context;
    /* What is stated of the function at an address, or (address 0) of the one
     * the C text calls by this name. False: nothing. Strings live as long as
     * the program. */
    bool (*known)(void *context, uint64_t address, const char *name, xxdecompiler_cpp_known *found);
    /* The C text of the function at an address, or NULL. It lives as long as
     * the program. May be NULL itself: less is recognised then. */
    const char *(*body)(void *context, uint64_t address);
    /* For the classes of the standard library; without these fewer are named.
     * The C text of a function that may end in the library's own error, */
    const char *(*library_body)(void *context, uint64_t address);
    /* whether a function throws std::length_error (range: std::out_of_range), */
    bool (*throws)(void *context, uint64_t address, const char *name, bool range);
    const char *(*text_at)(void *context, uint64_t address); /* and a text of the program. */
    xxdecompiler_cpp_microsoft microsoft_library;
    bool result_first; /* The address of a large result is the first argument. */
    /* The C text is that of code written without its handlers (xxdecompiler_eh_flat.h); else NULL. */
    const struct xxdecompiler_eh_flat *flat;
    /* What a throw with `info` throws: Itanium's type_info, or the pointer to
     * one at that address (slot); Visual C++'s ThrowInfo, if the function at
     * `callee` is the one that throws. May be NULL. */
    bool (*thrown)(void *context, uint64_t callee, uint64_t info, bool slot, xxdecompiler_cpp_thrown *found);
    /* For class declarations: address of a function described by a C++ name,
     * zero past the last one. Optional, as is body. */
    uint64_t (*named_address)(void *context, size_t index);
    /* Optional original image for checking the register inputs of
     * unnamed x86-32 constructors and destructors. */
    const struct xxdecompiler_eh_code *x86_code;
} xxdecompiler_cpp_program;

/* The C++ text of the function at `address` whose C text is `c_text`. Not OK:
 * *text is NULL and message says why. Free *text with xxdecompiler_cpp_text_free. */
xxdecompiler_status xxdecompiler_cpp_text(const xxdecompiler_cpp_program *program, uint64_t address, const char *c_text, char **text, char *message, size_t message_size);
/* Declarations of every class of the program, bases first. */
xxdecompiler_status xxdecompiler_cpp_classes_text(const xxdecompiler_cpp_program *program, char **text, char *message, size_t message_size);
void xxdecompiler_cpp_text_free(char *text);

#ifdef __cplusplus
}
#endif
#endif
