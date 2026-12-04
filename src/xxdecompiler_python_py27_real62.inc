/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Invert a finite binary double fold using the existing source operands.
 * Integer conversions are exact and bools are excluded by p27_fold_real.
 * Division of two integers is floating only in the proved future context.
 * Bit equality, the ordered pool, pre-fold stack peak and line proof all
 * remain mandatory; no source value is chosen from a rounded approximation. */
static bool p27_fold_real62(const p27_code *c, const xxbyte_python_object_desc *x,
    const xxbyte_python_object_desc *y, const xxbyte_python_object_desc *z, unsigned op)
{
    if ((z->kind != XXBYTE_PYTHON_OBJECT_FLOAT && z->kind != XXBYTE_PYTHON_OBJECT_FLOAT_TEXT)
        || (op > 2 && op != 8)) return false;
    double a, b, answer; uint64_t bits;
    if (!p27_fold_real(x, &a) || !p27_fold_real(y, &b)) return false;
    /* Classic BINARY_DIVIDE is deliberately not folded by the 2.7
     * compiler, including floating operands. Only future division is. */
    if (op == 8 && !(c->view.metadata.flags & 0x2000u)) return false;
    bool integer = p27_fold_integer(x) && p27_fold_integer(y);
    if (integer && (op != 8 || !(c->view.metadata.flags & 0x2000u))) return false;
    if (op == 0) answer = a + b;
    else if (op == 1) answer = a - b;
    else if (op == 2) answer = a * b;
    else { if (b == 0.0) return false; answer = a / b; }
    if (!isfinite(answer)) return false;
    memcpy(&bits, &answer, sizeof(bits));
    return bits == z->real_bits;
}
