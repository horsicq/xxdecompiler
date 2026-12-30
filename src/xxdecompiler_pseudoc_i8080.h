/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_I8080_H
#define XXDECOMPILER_PSEUDOC_I8080_H
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"

/* Intel 8080 code of a CP/M C compiler for the source pipeline.
 *
 * As with the 68000 (xxdecompiler_pseudoc_m68k.h), the lifter builds the
 * graph the x86-32 lifter builds. The registers stand in the x86 variables as
 *
 *   variable  0  1  2  3
 *   register HL  A DE BC
 *
 * each as its 16 (A: 8) bits extended with zeros, and the flags CY, Z and S in
 * CF, ZF and SF. Parity and the auxiliary carry have no variable: what reads
 * them (JPE, JPO, DAA, PUSH PSW) is refused.
 *
 * Memory. A CP/M program has 64 KB and its pointers are 16-bit numbers. The
 * source addresses that memory where the program is held: the byte at the
 * program's address a is the byte at XDC_I80_MEMORY + a, with a taken modulo
 * 65536. Functions have the addresses XDC_I80_MEMORY + their own.
 *
 * The stack. The stack pointer and every address made from it (LXI H,n;
 * DAD SP) are followed through the instructions, so each access of the
 * function's frame is known as a cell at a fixed distance from the incoming
 * stack pointer. A local is a cell of the x86 frame at the same distance; an
 * argument, a 16-bit cell at 2 + 2k, is the x86 argument cell at 4 + 4k. An
 * address of an argument is never a number of the program in this model, so a
 * function that uses one as a value (stores it, passes it, indexes it with a
 * value that is not constant) is refused. One of the function's own part of the
 * stack may be: that part is then one array of bytes in the source (graph flag
 * window16), whose address has the 16 bits the program uses. A function whose
 * every return leaves a frame address in HL has no result. The carry DAD SP leaves is that of
 * the stack pointer's number and is undefined here.
 *
 * Calls. A callee is followed through its instructions, and so is every
 * function it calls (to a depth, else it is refused). It is refused when it
 * reads a register or a flag before writing it (an argument in a register:
 * the library's routines written in assembly), when a function it calls
 * takes cells this one did not push (bdos, whose .asave reads its caller's
 * arguments), or when it cannot be followed. BC comes back as it went in
 * from a callee that never writes it or that goes through csave and cret;
 * from any other the caller holds BC as destroyed.
 *
 * Aztec C (Manx, CP/M-80, 8080 code). A function begins LXI D,-locals;
 * CALL csave, which saves BC, makes room for the locals and pushes the address
 * of cret, where the function's RET goes: it restores the stack pointer and
 * BC, and sets Z from the result in HL. The cells csave fills (BC under the
 * return address; under the locals the stack pointer to return to and the
 * address of cret) are not the function's: one that reads or writes them is
 * refused. Arithmetic the 8080 has no
 * instruction for is a call of a support routine with its operands in DE
 * (left) and HL (right) and its result in HL, Z set when that is 0. csave,
 * cret and the routines are recognised by their bytes as C.LIB 1.06D holds
 * them, never by name. Multiplication, subtraction, the logical operations,
 * comparisons and shifts become operations; division and remainder, whose
 * results for a divisor of 0 are the routine's own, stay calls of the
 * routine. CALL .swt with its table is the switch it performs. A CALL to
 * PCHL uses the address in HL and the pushed arguments discarded at the
 * return site. Each such call site has its own signature.
 *
 * A long is worked on in two accumulators the library holds in its memory,
 * the primary (the left operand and the result) and the secondary: its
 * routines load them from the address in HL or from the four bytes after the
 * call, store the primary, push it as an argument and work on the two.
 * They are recognised by their bytes like the others, the addresses of the
 * accumulators being wherever the program has them, and the accumulators
 * are two more registers of the lifted code. A function that returns a long
 * leaves it in the primary, which is what its RET is given when no path
 * leaves a value in HL; a long argument is two cells and one argument.
 * Shifts take the count modulo 64 and leave nothing (or the sign) from 32
 * on. The four division routines stay calls, of the two accumulators.
 * Refused: an accumulator read before it is written (the result of a call
 * through a pointer), an argument read both as a long and as an int,
 * functions that call each other and return a long, and the unsigned shift
 * right (.lur, which fills with the carry it is entered with) where that
 * carry is not known to be clear. */
enum { XDC_I80_ABI_AZTEC = 1 };
#define XDC_I80_MEMORY UINT32_C(0x21000000)
#define XDC_I80_INDIRECT UINT32_C(0x21010000) /* plus the 16-bit CALL address */
/* xdc_x64_callee.runtime_helper of an 8080 callee: its two arguments are DE
 * and HL (a support routine left as a call); it returns through cret. */
#define XDC_I80_CALLEE_REGISTERS 0x200u
#define XDC_I80_CALLEE_CRET 0x400u
#define XDC_I80_CALLEE_LONG 0x800u /* Its result is a long, in the primary accumulator. */
typedef struct xdc_i80_image {
    const uint8_t *code, *valid;
    size_t size;
    uint64_t address; /* XDC_I80_MEMORY + the program's address of code[0]. */
    unsigned abi;
} xdc_i80_image;
typedef struct xdc_i80_input {
    xdc_x64_input base; /* x86_32 must be set. Stack parameters only. */
    unsigned abi;
    xdc_i80_image image; /* The whole program, for the library's routines; code may be NULL. */
    bool frame_memory;   /* The function's own part of the stack is memory, even if no address of it is a number. */
} xdc_i80_input;
bool xdc_i80_lift(const xdc_i80_input *, const xxdecompiler_options *, xdc_ir_graph *, xxdecompiler_result *);
uint32_t xdc_i80_volatile(void);
uint32_t xdc_i80_preserved(void);
extern const char *const xdc_i80_register_names[16];
/* What the body at target takes and leaves. *how has XDC_I80_CALLEE_REGISTERS
 * for a division routine of the library (with XDC_I80_CALLEE_LONG: its
 * arguments are the two accumulators), XDC_I80_CALLEE_CRET for a function
 * that returns through cret and XDC_I80_CALLEE_LONG for one that returns a
 * long. stack_bits is 32 for an argument that is a long: one x86 argument
 * for its two cells. False only on allocation failure. */
/* callee: it is followed as a function another calls, its own calls with it;
 * what a prototype of stack cells cannot state (an argument in a register, a
 * cell of its caller's taken by what it calls) leaves the contract incomplete,
 * and BC is in gpr_written when it does not come back as it went in. *why is
 * what stopped an incomplete one, or NULL. */
bool xdc_i80_callee_scan(const xdc_i80_image *program, const xdc_i80_image *body, uint64_t target, bool callee, xdc_x86_callee_contract *, unsigned *how, const char **why);
/* Every target of a CALL the function leaves as a call. */
typedef struct xdc_i80_call {
    uint64_t address;
    unsigned slots; /* For PCHL, the pushed argument count, excluding HL. */
} xdc_i80_call;
bool xdc_i80_call_targets(const xdc_i80_image *program, const xdc_i80_image *function, xdc_i80_call *targets, size_t capacity, size_t *count, const char **problem);
#endif
