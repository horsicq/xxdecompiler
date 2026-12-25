/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_X86_WIN16_H
#define XXDECOMPILER_PSEUDOC_X86_WIN16_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* The frame of a far function compiled for Windows 3.x (and, by the same
 * compilers, for OS/2 1.x):
 *
 *     [PUSH DS / POP AX / NOP   or   MOV AX, DS / NOP]     AX = DS
 *     [INC BP]                  marks the frame as a far one for the stack
 *     PUSH BP / MOV BP, SP      walker of real-mode Windows
 *     [PUSH DS / MOV DS, AX]    with the first line: the data segment of the
 *                               instance, which the loader's thunk put in AX
 *     ...
 *     [POP DS] / POP BP / [DEC BP] / RETF
 *
 * A function that needs no frame has the first line, PUSH DS / MOV DS, AX and,
 * before its RETF, POP DS alone.
 *
 * For C none of it does anything: BP comes back as it was, and DS, which the
 * near-data models never state, is DS again (AX held it; where the loader
 * rewrote the first line, AX holds the same instance's data segment). The
 * lifter reads INC BP, the DEC BP after POP BP and MOV DS, AX of such a frame
 * as nothing, each only where this shape proves what it holds. The DS that
 * PUSH DS saves and POP DS loads is a preserved register of the function
 * (XDC_X86_REAL_DS): its value at every return is proved the caller's as
 * that of BP, SI and DI is.
 *
 * Offsets are from the function's first byte. */
/* Real mode has no R8: the variable of that register holds DS. Nothing but
 * the frame described here reads or writes it. */
#define XDC_X86_REAL_DS 8u

typedef struct xdc_x86_win16_frame {
    bool counted;          /* INC BP stands before PUSH BP. */
    bool data;             /* PUSH DS / MOV DS, AX follow MOV BP, SP, or the first line where there is no frame. */
    bool framed;           /* PUSH BP / MOV BP, SP are there. */
    unsigned char inc_bp;  /* Offset of INC BP. */
    unsigned char push_ds; /* Offset of the PUSH DS that saves DS at [BP - 2]. */
    unsigned char load_ds; /* Offset of MOV DS, AX. */
    unsigned char length;  /* Bytes of the whole prologue. */
} xdc_x86_win16_frame;

/* False for a function that does not begin so. Every byte of the prologue
 * must be one the file holds unchanged (valid, when given, says 1). */
static inline bool xdc_x86_win16_prologue(const uint8_t *code, const uint8_t *valid, size_t size, xdc_x86_win16_frame *frame)
{
    size_t at = 0;
    bool ax_is_ds = false;
    memset(frame, 0, sizeof(*frame));
    if (!code) return false;
    if (size >= 3 && code[2] == 0x90 && ((code[0] == 0x8c && code[1] == 0xd8) || (code[0] == 0x1e && code[1] == 0x58))) ax_is_ds = true, at = 3;
    if (at < size && code[at] == 0x45) frame->counted = true, frame->inc_bp = (unsigned char)at++;
    if (at + 3 <= size && code[at] == 0x55 && ((code[at + 1] == 0x8b && code[at + 2] == 0xec) || (code[at + 1] == 0x89 && code[at + 2] == 0xe5))) frame->framed = true, at += 3;
    else if (frame->counted || !ax_is_ds) return false;
    if (ax_is_ds && at + 3 <= size && code[at] == 0x1e && code[at + 1] == 0x8e && code[at + 2] == 0xd8) {
        frame->data = true;
        frame->push_ds = (unsigned char)at;
        frame->load_ds = (unsigned char)(at + 1);
        at += 3;
    }
    if (!frame->counted && !frame->data) return false;
    for (size_t i = 0; valid && i < at; i++)
        if (valid[i] != 1) return false;
    frame->length = (unsigned char)at;
    return true;
}
#endif
