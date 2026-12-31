/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_EH_H
#define XXDECOMPILER_EH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* What an exception does in one native function, in one form for every
 * compiler. This is what a printer of try/catch starts from.
 *
 * WHO FILLS IT. The program that opened the file, from the file's tables
 * (xxfclib: xx_cpp_eh.h): everything not marked [code]. Then
 * xxdecompiler_eh_complete() reads the machine code and adds what no table
 * says, the fields marked [code]. A fact that could not be proved is absent
 * (0, NULL, XXDECOMPILER_EH_NONE, a missing range), never guessed.
 *
 * HOW TO READ IT. For a call at address A of the function's ordinary code:
 *   range r with r.begin <= A < r.end  ->  state s = states[r.state]
 *   ->  handlers[order[s.first]], handlers[order[s.first + 1]], ...
 * are met in that order: clean-ups run and the search goes on; the first catch
 * whose type fits takes the exception. XXDECOMPILER_EH_NONE as r.state, and an
 * address in no range: the exception passes on to the caller. For A take the
 * call's own address, not the one it returns to.
 *
 * TRY BLOCKS. The catches of one try block share `group`. Visual C++ tables
 * also give each block's states (tries); blocks nest as their states do:
 * inner.low >= outer.low and inner.high <= outer.high. A block's code is the
 * union of the ranges whose state is in [low, high]. Itanium tables have no
 * blocks, only landing pads: catches of nested blocks that share a pad share
 * a group, inner ones first. In both the ranges follow the code as it was
 * laid out, not the source's lines: one block may have several ranges, and
 * instructions that cannot throw may stand on either side of an edge.
 *
 * WHERE HANDLERS RUN. Visual C++ (x64, ARM64, x86) has its catches and clean-ups
 * as pieces of code of their own, "funclets", that use the function's frame:
 *   x64    RDX = the establisher frame; what the function calls [frame + N]
 *          is [RDX + N] there (RBP is usually set from it first).
 *   ARM64  X1 = the frame, moved to X29 or X19 as in the function.
 *   x86    EBP is the function's own; ESP is not.
 * Values the function holds in registers are lost to them: what a handler
 * reads or writes of the function is in the frame. After a catch the function
 * goes on at `resume` with callee-saved registers as they were at the call.
 * Itanium handlers are blocks of the function itself (or of its detached
 * ".cold" part): at the landing pad RAX/X0 holds the exception, RDX/X1 the
 * `selector` of the catch that was chosen, and every callee-saved register and
 * the frame are as at the call. No jump leads there. */

#define XXDECOMPILER_EH_NONE UINT32_MAX
/* The first line of every partial result, by which any reader of the text knows it. */
#define XXDECOMPILER_EH_PARTIAL_MARK "PARTIAL: the normal path only."

typedef enum xxdecompiler_eh_kind {
    XXDECOMPILER_EH_CLEANUP = 0,
    XXDECOMPILER_EH_CATCH,
    XXDECOMPILER_EH_SPECIFICATION, /* throw(T...) of old C++ */
    XXDECOMPILER_EH_EXCEPT,
    XXDECOMPILER_EH_FINALLY,
    XXDECOMPILER_EH_TERMINATE      /* noexcept: the program ends. */
} xxdecompiler_eh_kind;

typedef struct xxdecompiler_eh_handler {
    xxdecompiler_eh_kind kind;
    uint32_t group;
    uint64_t address;      /* Its code: a funclet or a landing pad; 0 for TERMINATE without code. */
    bool funclet;          /* The code is a piece of its own, entered by the runtime and left by returning. */
    /* No code of its own: `address` is the destructor, called with
     * frame + object, or by_pointer with the pointer kept there. */
    bool plain_destructor, by_pointer;
    const char *type;      /* CATCH: the declaration's type as C++ writes it, "const Err &"; NULL: catch (...). */
    bool type_known;       /* false: a type is caught, but the file does not say its name; `type` then stands for it. */
    /* What is caught (without the reference): 'i' or 'u' an integer, 'b' bool,
     * 'f' a floating point number, 'p' a pointer, 'e' an enumeration, 'c' a
     * class; 0: not known. scalar_size: its bytes, 0 for a class. */
    char scalar;
    uint8_t scalar_size;
    uint32_t object_size;  /* 'c', Visual C++: as the program says where it throws one; 0: not known. */
    uint64_t end;     /* A funclet: one past its code, or 0. */
    const char *key;       /* 'c': "class", "struct" or "union"; NULL: not known. */
    bool by_reference;     /* Visual C++: the declaration says &. Itanium: never set, the file does not tell. */
    uint64_t type_address; /* Of its type descriptor (type_info); 0 for catch (...). */
    /* CATCH, Visual C++: the runtime writes the object (for a reference or a
     * pointer: the address or the pointer) into the frame at `object` before
     * the funclet starts. Offsets count from the establisher frame on x64 and
     * ARM64, from EBP on x86. The catch has no named parameter without it. */
    bool has_object;
    int64_t object;
    int64_t selector;      /* Itanium: what the code at the landing pad compares with. */
    uint64_t filter;       /* EXCEPT: its filter function, or 0 and filter_value. */
    int32_t filter_value;
    uint64_t body;         /* [code] CATCH: the first instruction of this catch's own code; for a funclet its address. */
    uint64_t begin_catch;  /* [code] Itanium CATCH: the call of __cxa_begin_catch; its result is the address of the object. */
    /* CATCH, EXCEPT: where the function goes on after the handler has ended
     * normally, ascending; none: it always leaves the function (or throws).
     * From the table (Visual C++ 14.2x) or [code]. resume_complete: these are all. */
    unsigned resume_count;
    uint64_t resume[4];
    bool resume_complete;
    const char *what;      /* What it does, for a reader: "Box::~Box at 0x401230". May be NULL. */
} xxdecompiler_eh_handler;

typedef struct xxdecompiler_eh_state {
    int32_t number;        /* Visual C++: as the tables and x86 code count. */
    int32_t outer;         /* Visual C++: the state when this one's clean-up has run; -1 none. */
    uint64_t landing_pad;  /* Itanium. */
    uint32_t first, count; /* Into order. */
} xxdecompiler_eh_state;

typedef struct xxdecompiler_eh_range {
    uint64_t begin, end;
    uint32_t state; /* Index into states, or XXDECOMPILER_EH_NONE. */
} xxdecompiler_eh_range;

typedef struct xxdecompiler_eh_try {
    int32_t low, high, catch_high; /* State numbers; those of the catches' own code are (high, catch_high]. */
    uint32_t first_handler, handler_count;
} xxdecompiler_eh_try;

/* What the plain C text of the function leaves out. */
typedef enum xxdecompiler_eh_class {
    XXDECOMPILER_EH_UNKNOWN = 0, /* The tables could not be read: nothing may be said. */
    XXDECOMPILER_EH_NOTHING,     /* No handler at all. */
    XXDECOMPILER_EH_PARTIAL,     /* Clean-ups and noexcept: whatever they do, the function does not go on afterwards,
                                  * so its normal path is the function of its code without them. */
    XXDECOMPILER_EH_CATCHES      /* It goes on after some exceptions: C cannot say it. */
} xxdecompiler_eh_class;

typedef struct xxdecompiler_eh_function {
    uint64_t address;
    bool itanium;          /* Landing pads; else funclets. */
    bool unlisted;         /* Nothing is known: the file does not show its exception tables. The class is PARTIAL, there are no handlers. */
    bool is_noexcept;      /* Stated by Visual C++ tables; Itanium ones have TERMINATE handlers instead. */
    xxdecompiler_eh_class what;
    xxdecompiler_eh_handler *handlers;
    size_t handler_count;
    xxdecompiler_eh_state *states;
    size_t state_count;
    uint32_t *order;       /* Indexes into handlers. */
    size_t order_count;
    /* Ascending, not overlapping. x86 of Visual C++: [code], from the numbers
     * the function writes into its frame; ranges_known says they are proved. */
    xxdecompiler_eh_range *ranges;
    size_t range_count;
    bool funclets_unknown;    /* Visual C++: which states a funclet's own calls have could not be read. */
    bool ranges_known;
    /* x86: the ranges are right, but calls that stand in none of them are
     * reached with more than one state. ranges_known is false then. */
    bool calls_unknown;
    const xxdecompiler_eh_try *tries;
    size_t try_count;
    bool asynchronous; /* Visual C++ /EHa: a hardware fault may enter a handler. */
    bool synchronous;  /* Explicit Visual C++ flag. Older tables have neither flag. */
    /* [code] x86: depth from the incoming ESP of the lowest byte reserved
     * for the registration and saved stack pointer. Zero if not proved. */
    uint32_t x86_registration_depth;
} xxdecompiler_eh_function;

/* The code the functions are in. */
typedef struct xxdecompiler_eh_code {
    const uint8_t *data, *valid; /* valid: nonzero for each byte that has a value; NULL: all. */
    size_t size;
    uint64_t address;
    unsigned mode; /* 32 or 64. */
    bool arm;      /* AArch64; else x86. */
    /* The name of a function or import slot, or NULL. */
    const char *(*name_at)(void *context, uint64_t address);
    void *context;
    uint64_t x86_stub; /* x86: the stub naming this function's validated FuncInfo, or zero. */
} xxdecompiler_eh_code;

/* Fills the fields marked [code]. For x86 of Visual C++ `ranges` must be NULL;
 * it is then allocated with malloc and belongs to the caller. False only
 * without memory. */
bool xxdecompiler_eh_complete(xxdecompiler_eh_function *eh, const xxdecompiler_eh_code *code);

/* 32-bit code of Visual C++ links a record into the list at FS:[0] and writes
 * the number of its state into the frame. Both serve exceptions only, and the
 * library decompiles no function that does it. This says how the code of a
 * function of class PARTIAL reads without them: the bytes to put into the copy
 * of the image that the library is given (xxdecompiler_source_function.code
 * and image_code). [begin, end) is what belongs to the function. `spares` are
 * places that only exceptions run (the handlers of such functions): the
 * epilogue of one compiled for size (__EH_prolog3) goes there when it has no
 * room in the function. Returns how many edits there are, 0 when the function is not
 * understood (it then stays refused), SIZE_MAX without memory or room.
 * `more`: places only the runtime leads to (handlers, and where the function
 * goes on after them) whose code is to be changed as well; *depth then is how
 * far ESP is below EBP while the body runs, and only functions of which that
 * is known are understood. Without them: NULL, 0, NULL. */
typedef struct xxdecompiler_eh_spare {
    uint64_t address;
    unsigned size;
    bool used, kept; /* Start with false. */
} xxdecompiler_eh_spare;
typedef struct xxdecompiler_eh_edit {
    uint64_t address;
    uint8_t size, bytes[16];
} xxdecompiler_eh_edit;
size_t xxdecompiler_eh_plain_x86(const xxdecompiler_eh_code *code, uint64_t begin, uint64_t end, xxdecompiler_eh_spare *spares, size_t spare_count, xxdecompiler_eh_edit *edits, size_t room, const uint64_t *more, size_t more_count, uint32_t *depth);

/* The functions a clean-up at `address` calls, in the order of its code, at
 * most `room` of them; *more: it does something else besides, or calls others. */
size_t xxdecompiler_eh_calls(const xxdecompiler_eh_code *code, uint64_t address, bool funclet, uint64_t *targets, size_t room, bool *more);

/* The class of the function by its handlers. */
xxdecompiler_eh_class xxdecompiler_eh_classify(const xxdecompiler_eh_function *eh);

#ifdef __cplusplus
}
#endif
#endif
