/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_EH_FLAT_H
#define XXDECOMPILER_EH_FLAT_H
#include <xxdecompiler/xxdecompiler_eh.h>
#ifdef __cplusplus
extern "C" {
#endif

/* A function with handlers, written anew as code that has no exceptions: where
 * a call may throw, a test follows that leads to what the tables say happens
 * then. The library decompiles that code like any other, so what a handler
 * reads of the function is followed as in every other place, and the C++ text
 * makes try and catch of the tests again.
 *
 *     call f                         call f
 *                       becomes      cmp  dword [marker], 0 ; "site"
 *                                    jne  what
 *     ...                            ...
 *                              what: cmp  dword [marker + CLAUSE], 1
 *                                    je   the first catch with the clean-ups before it
 *                                    ...
 *
 * Nothing is at the marker addresses; they only say which test it is. Every
 * test has its own copy of the handlers. */
enum {
    XXDECOMPILER_EH_SITE = 128,         /* Bytes from one marker to the next. */
    XXDECOMPILER_EH_SITE_CLAUSE = 8,    /* int32: which clause it is, from 1. */
    XXDECOMPILER_EH_SITE_EXCEPTION = 16, /* Itanium: the pointer the landing pad gets. */
    XXDECOMPILER_EH_SITE_OBJECT = 24,   /* Visual C++: what is caught: its value, or its address for a reference. */
    XXDECOMPILER_EH_SITE_COPY = 64      /* Visual C++, a class by value: one address a clause (copy). */
};
typedef struct xxdecompiler_eh_clause {
    xxdecompiler_eh_kind kind; /* CATCH; CLEANUP: the exception leaves the function; TERMINATE. */
    uint32_t handler;          /* CATCH: of eh->handlers. */
    uint64_t copy;             /* Visual C++, a class by value: the function that makes the copy at the address it gets; else 0. */
    bool cleans;               /* Clean-ups come first (Visual C++) or may (Itanium). */
} xxdecompiler_eh_clause;
typedef struct xxdecompiler_eh_site {
    uint64_t call;       /* In the function's own code. */
    uint64_t target;     /* What it calls; 0: a pointer. */
    uint32_t first_clause, clause_count;
    bool before;         /* The test stands before a call that never returns. */
    bool in_handler;     /* The call is one of a handler's own. */
} xxdecompiler_eh_site;
typedef struct xxdecompiler_eh_flat {
    const xxdecompiler_eh_function *eh;
    uint64_t address;    /* Of the code written; `size` bytes. */
    size_t size;
    uint64_t markers;    /* The first; site i has markers + i * SITE. */
    uint64_t leave;      /* A function that never returns: the exception goes on to the caller. */
    uint64_t terminate;  /* The same: std::terminate. */
    /* Itanium: what stands for the functions of the runtime (__cxa_begin_catch,
     * __cxa_get_exception_ptr, __cxa_end_catch, __cxa_rethrow,
     * __cxa_allocate_exception, __cxa_free_exception, __cxa_throw). */
    uint64_t begin_catch, caught_object, end_catch, rethrow, allocate, release, throws;
    xxdecompiler_eh_site *sites;
    size_t site_count;
    xxdecompiler_eh_clause *clauses;
    size_t clause_count;
    size_t ending_calls; /* Calls whose exceptions only end the program. */
    bool ends_program;   /* So does every one that would leave the function: it is noexcept. */
    bool x64_catch_epilogue; /* A Visual C++ catch resumes directly at a return without setting RAX. */
    size_t idle_handlers; /* Handlers and clean-ups that only calls have which provably throw nothing: they are not in the code. */
    size_t plain_calls;  /* Calls of the function an exception passes without anything being done. */
    struct xxdecompiler_eh_place *places;
    size_t place_count;
    /* Private jump tables in out, separate from the body and markers.
     * Offer these as one additional read-only region of the new image. */
    size_t table_offset, table_size;
} xxdecompiler_eh_flat;

typedef struct xxdecompiler_eh_flatten_input {
    const xxdecompiler_eh_function *eh;
    const xxdecompiler_eh_code *code;
    uint64_t end;             /* One past the function's own code, or 0. */
    uint64_t address;         /* Where the new code will stand, near the old. */
    uint8_t *out;             /* `room` bytes, the last quarter for the markers. */
    size_t room;
    /* The establisher frame of Visual C++ on x64: RSP while the body runs, or register - offset. */
    int frame_register;       /* 0..15, or -1. */
    uint32_t frame_offset;
    uint32_t stack;           /* x86, Visual C++: how far ESP is below EBP, the frame, while the body runs. */
    bool windows;             /* Its calls keep RSI and RDI. */
    /* Whether another function starts there: a jump to it is a call. */
    bool (*function_at)(void *context, uint64_t address);
    /* Whether a call of it never returns. */
    bool (*never_returns)(void *context, uint64_t address);
    /* Whether the tables or the name of a function say that no exception leaves
     * it; may be NULL. Of the others the code is read: one that calls only such
     * functions, or nothing, needs no test. */
    bool (*cannot_throw)(void *context, uint64_t address);
    /* Whether the code there only stands for a function of another module. */
    bool (*imported)(void *context, uint64_t address);
    /* x86, MinGW: a word of an instruction that its start-up code replaces by
     * what stands at the address returned; 0: it is none. May be NULL. */
    uint64_t (*replaced)(void *context, uint64_t address);
    bool test_ending;         /* A call of which only the program's end can follow gets its test, too. */
    void *context;
    /* An indexed jump can be copied only from immutable image bytes. */
    bool (*immutable)(void *context, uint64_t address, size_t size);
} xxdecompiler_eh_flatten_input;
/* False with the reason in message; free the result in either case. */
bool xxdecompiler_eh_flatten(const xxdecompiler_eh_flatten_input *input, xxdecompiler_eh_flat *flat, char *message, size_t message_size);
/* Maps a verbatim instruction back to its image address for diagnostics.
 * Generated tests and rewritten instructions have no such mapping. */
bool xxdecompiler_eh_original(const xxdecompiler_eh_flat *flat, uint64_t address, uint64_t *original);
void xxdecompiler_eh_flat_free(xxdecompiler_eh_flat *flat);

#ifdef __cplusplus
}
#endif
#endif
