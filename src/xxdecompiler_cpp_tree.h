/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_CPP_TREE_H
#define XXDECOMPILER_CPP_TREE_H
#include "xxdecompiler_support.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The C text of one function, read back into a tree, with the types C gives
 * its expressions. Only what the printer of this library writes is understood;
 * anything else is refused, never guessed. The C++ text is made from this. */

typedef enum cpp_type_kind { CPP_VOID, CPP_BOOL, CPP_INTEGER, CPP_REAL, CPP_POINTER, CPP_ARRAY, CPP_FUNCTION, CPP_CLASS, CPP_NAMED } cpp_type_kind;
struct cpp_class_use;
typedef struct cpp_type {
    cpp_type_kind kind;
    unsigned size; /* Bytes; 0 where it is not known. */
    bool is_signed, is_const, is_volatile, reference;
    const char *name;         /* Scalars and named types, as written. */
    const struct cpp_type *to; /* Pointee, element, result. */
    const char *convention;   /* FUNCTION: "__fastcall" or NULL. */
    const struct cpp_type **parameters;
    size_t parameter_count;
    bool variadic, unstated; /* FUNCTION: "...", "()". */
    uint64_t count;          /* ARRAY */
    struct cpp_class_use *of; /* CLASS */
} cpp_type;

typedef enum cpp_name_kind { CPP_PARAMETER, CPP_LOCAL, CPP_CALLEE } cpp_name_kind;
struct cpp_node;
typedef struct cpp_name {
    struct cpp_name *next;
    const char *text;
    cpp_name_kind kind;
    const cpp_type *type;
    size_t index;      /* Of a parameter. */
    uint64_t address;  /* Of a callee; 0: only its name is known. */
    const char *said;  /* What the C text says about a callee, or NULL. */
    bool no_return;
    unsigned writes, reads, addressed; /* By count_uses. */
    /* What a pass over the function found out. */
    struct cpp_class_use *of; /* It points at an object of this class, */
    int64_t delta;            /* this far behind its start. */
    bool is_this, is_reference;
    bool is_constant; /* A reference to const, whose object the code treats as any other. */
    bool throws;    /* A callee whose exceptions the text catches. */
    bool mentioned; /* Its declaration is needed. */
    bool claimed;   /* `of` is a class of the standard library, by a proof other than its type. */
    const struct cpp_node *set_to; /* The value of one that is set once. */
    unsigned zeros; /* How often it is set to 0. */
    bool early; /* It is set at the start of the function, where every parameter still has the caller's value. */
} cpp_name;

typedef enum cpp_node_kind {
    CPP_NUMBER, CPP_STRING, CPP_NAME, CPP_CALL, CPP_INDEX, CPP_UNARY, CPP_POSTFIX, CPP_BINARY, CPP_ASSIGN, CPP_TERNARY, CPP_CAST, CPP_LIST, CPP_VERBATIM,
    /* C++ only. */
    CPP_FIELD,       /* a (or this) -> text; of: the class to qualify it with, or NULL. */
    CPP_METHOD,      /* a -> text(arguments); of: likewise. */
    CPP_NEW,         /* new (a) of(arguments); a may be NULL. */
    CPP_DELETE,      /* delete a */
    CPP_NAMED_CAST,  /* text<type>(a) */
    CPP_TYPEID,      /* typeid(*a) */
    /* Statements. */
    CPP_DECLARE, CPP_EXPRESSION, CPP_IF, CPP_WHILE, CPP_DO, CPP_FOR, CPP_SWITCH, CPP_CASE, CPP_DEFAULT, CPP_LABEL, CPP_GOTO, CPP_BREAK, CPP_CONTINUE, CPP_RETURN, CPP_BLOCK, CPP_COMMENT,
    CPP_EMPTY,
    /* C++ only: a, then its catches (items: CATCH, text: the type or NULL, name: the variable or NULL, b). THROW a; without a: the same exception again. */
    CPP_TRY, CPP_CATCH, CPP_THROW,
    CPP_OBJECT /* of name(items); value: the constructor's address. Its scope is the rest of the block. */
} cpp_node_kind;
typedef struct cpp_node {
    cpp_node_kind kind;
    char op[4];
    const char *text;
    uint64_t value; /* NUMBER */
    const cpp_type *type; /* Of an expression; NULL: not known. DECLARE: the variable's. CAST: the target. */
    cpp_name *name;       /* NAME, DECLARE */
    struct cpp_class_use *of;
    const bool *constant; /* METHOD: whether it is a const one; NULL: any object will do. */
    struct cpp_node *a, *b, *c, *d;
    struct cpp_node **items; /* Arguments, statements. */
    size_t count;
    struct cpp_node *note; /* The comment printed before the statement. */
} cpp_node;

typedef struct cpp_function {
    xdc_arena *arena;
    unsigned pointer; /* 4 or 8. */
    cpp_name *names;  /* Every name, the last one first. */
    const char **headers; /* "#include" lines. */
    size_t header_count;
    const char **comments; /* Before the function. */
    size_t comment_count;
    const char *name;
    const cpp_type *type; /* FUNCTION */
    cpp_name **parameters;
    size_t parameter_count;
    cpp_node *body;
    char problem[200];
} cpp_function;

/* False: `problem` says what is not understood, or the arena has no more memory. */
bool cpp_read(cpp_function *f, xdc_arena *arena, const char *text, unsigned pointer);

void *cpp_new(xdc_arena *arena, size_t size); /* Zeroed. */
char *cpp_text(xdc_arena *arena, const char *format, ...);
const cpp_type *cpp_scalar(const cpp_function *f, const char *name); /* NULL: no such type. */
const cpp_type *cpp_pointer_to(const cpp_function *f, const cpp_type *to);
bool cpp_same_type(const cpp_type *a, const cpp_type *b);
bool cpp_is_pointer(const cpp_type *t); /* Also an array and a function. */
cpp_node *cpp_node_new(const cpp_function *f, cpp_node_kind kind, const cpp_type *type);
cpp_node *cpp_number(const cpp_function *f, uint64_t value);
cpp_node *cpp_cast_to(const cpp_function *f, const cpp_type *type, cpp_node *x);
cpp_node *cpp_name_node(const cpp_function *f, cpp_name *name);
/* The type C gives an expression whose parts have theirs. */
const cpp_type *cpp_type_of(const cpp_function *f, const cpp_node *x);
/* Counts reads, writes and "&" of every name in the body anew. */
void cpp_count_uses(cpp_function *f);
bool cpp_has_effect(const cpp_node *x); /* A call, a store, or C++ that is one. */
bool cpp_has_call(const cpp_node *x);
#endif
