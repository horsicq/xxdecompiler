/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_history62.h"
#include "xxdecompiler_python_k48.h"
#include "xxdecompiler_python_open_spans.h"
#include "xxdecompiler_python_static_attributes.h"
#include "xxdecompiler_python_values.h"
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_utf8.h"
#include "xxdecompiler_python_r9.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_syntax.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_binding.h"
#include "xxdecompiler_python_creation.h"
#include "xxdecompiler_python_binding_provenance.h"
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_review314.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_py27_print.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include <inttypes.h>
#include <errno.h>
#include <fenv.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static bool wr(xdc_writer *w, const char *s)
{
    return xdc_writer_write(w, s);
}
const char *py_attribute_spelling(py_source *s, const char *name)
{
    size_t parent = s->current_code;
    for (unsigned depth = 0; parent < s->count && depth < 65; depth++)
    {
        py_code *scope = s->codes + parent;
        if (scope->class_body)
        {
            const char *owner = py_text(s, scope->view.members[XXBYTE_PYTHON_CODE_NAME], true);
            if (!owner)
                return NULL;
            while (*owner == '_') ++owner;
            size_t length = strlen(owner);
            if (length && name[0] == '_' && !strncmp(name + 1, owner, length) && !strncmp(name + 1 + length, "__", 2)
                && strlen(name + 1 + length) > 2 && strcmp(name + strlen(name) - 2, "__"))
                return name + 1 + length;
            return name;
        }
        parent = scope->parent;
    }
    return name;
}
bool py_identifier(const char *s)
{
    static const char *const keywords[] = { "False", "None", "True", "and", "as", "assert", "async", "await", "break", "class", "continue",
        "def", "del", "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in", "is", "lambda", "nonlocal", "not",
        "or", "pass", "raise", "return", "try", "while", "with", "yield" };
    if (!s || !*s)
        return false;
    const char *end = NULL;
    for (const char *p = s; *p; )
    {
        if ((unsigned char)*p < 128)
        {
            if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_'
                    || (p != s && *p >= '0' && *p <= '9'))) return false;
            ++p;
            continue;
        }
        if (!end) end = p + strlen(p);
        uint32_t cp;
        size_t width = xdc_nonascii_scalar(p, (size_t)(end - p), false, &cp);
        if (!width || !(xdc_identifier_flags(cp) & (p == s ? XDC_XID_START : XDC_XID_CONTINUE))) return false;
        p += width;
    }
    for (size_t i = 0; i < sizeof(keywords) / sizeof(*keywords); i++)
        if (!strcmp(s, keywords[i]))
            return false;
    return true;
}
const char *py_text(py_source *s, xxbyte_python_object o, bool ident)
{
    if (py27_source_active(s))
        return py27_text(s, o, ident);
    const char **slot = s->text_cache && o && o <= s->text_count ? s->text_cache + o - 1 : NULL;
    if (slot && *slot) return !ident || py_identifier(*slot) ? *slot : NULL;
    xxbyte_python_object_desc d;
    const uint8_t *p;
    char *r;
    if (xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR || d.count > 1048576
        || xxbyte_python_string_bytes(s->file, o, 0, d.count, &p) != XXBYTE_STATUS_OK || memchr(p, 0, d.count))
        return NULL;
    r = (char *)xdc_arena_alloc(&s->arena, (size_t)d.count + 1);
    if (!r)
        return NULL;
    memcpy(r, p, d.count);
    r[d.count] = 0;
    if (slot) *slot = r;
    return !ident || py_identifier(r) ? r : NULL;
}
/* Try increasing numbers of significant digits. %e and strtod share the
 * caller's decimal separator. Only the digits and exponent go into Python. */
static size_t shortest_float(char *text, size_t cap, double value)
{
    const char *sign = signbit(value) ? "-" : "";
    double magnitude = fabs(value);
    int binary_exponent;
    bool power_of_two = frexp(magnitude, &binary_exponent) == 0.5;
    for (int places = 0; places <= 16; ++places)
    {
        char number[64], *end;
        int n = snprintf(number, sizeof(number), "%.*e", places, magnitude);
        if (n <= 0 || (size_t)n >= sizeof(number)) return 0;
        char *e = strrchr(number, 'e');
        if (!e || e - number < places + 1) return 0;
        double parsed = strtod(number, &end);
        /* At a power of two the lower neighbour can be twice as close.
         * The next decimal above can round back when the nearest one below
         * does not. A carry would end in zero and was tried at fewer digits. */
        if (power_of_two && parsed < magnitude && e[-1] < '9')
        {
            ++e[-1];
            parsed = strtod(number, &end);
        }
        if (*end || parsed != magnitude) continue;
        int exponent = atoi(e + 1);
        memmove(number + 1, e - places, (size_t)places);
        number[places + 1] = 0;
        /* Python uses fixed notation for decimal exponents -4 through 15. */
        if (exponent < -4 || exponent >= 16)
            n = snprintf(text, cap, "%s%c%s%se%+03d", sign, number[0], places ? "." : "", number + 1, exponent);
        else if (exponent < 0)
            n = snprintf(text, cap, "%s0.%.*s%s", sign, -exponent - 1, "000", number);
        else if (exponent >= places)
            n = snprintf(text, cap, "%s%s%.*s.0", sign, number, exponent - places, "000000000000000");
        else
            n = snprintf(text, cap, "%s%.*s.%s", sign, exponent + 1, number, number + exponent + 1);
        return n > 0 && (size_t)n < cap ? (size_t)n : 0;
    }
    return 0;
}
size_t py_format_float(char *text, size_t cap, double value)
{
    /* Parsing candidates near the range limits can raise floating-point
     * exceptions and set errno. Restore the embedding program's environment. */
    if (!isfinite(value))
    {
        int n = snprintf(text, cap, "%g", value);
        return n > 0 && (size_t)n < cap ? (size_t)n : 0;
    }
    int saved_errno = errno;
    fenv_t saved;
    if (fegetenv(&saved) != 0) return 0;
    size_t length = fesetenv(FE_DFL_ENV) == 0 ? shortest_float(text, cap, value) : 0;
    if (fesetenv(&saved) != 0) length = 0;
    errno = saved_errno;
    return length;
}
static bool float_text(xdc_writer *w, double x)
{
    char text[64];
    return isfinite(x) && py_format_float(text, sizeof(text), x) && wr(w, text);
}
/* An overflowing decimal literal represents infinity on all releases.
 * Only audited AST optimizers fold the arithmetic below back to the
 * exact constant, including the sign of a canonical quiet NaN. Keep every
 * expression parenthesized so operator precedence is unchanged. */
static bool float_expr(py_source *s, xdc_writer *w, double x)
{
    if (isfinite(x))
        return float_text(w, x);
    if (s->current_code >= s->count)
        return false;
    if (isinf(x))
        return wr(w, signbit(x) ? "(-1e309)" : "(1e309)");
    const uint32_t mode = s->codes[s->current_code].view.mode;
    if (mode < XXBYTE_PYTHON_MODE(3, 7) || mode > XXBYTE_PYTHON_MODE(3, 13))
        return false;
    uint64_t bits = 0;
    memcpy(&bits, &x, sizeof(bits));
    if (bits == UINT64_C(0xfff8000000000000)) return wr(w, "(1e309 * 0.0)");
    if (bits == UINT64_C(0x7ff8000000000000)) return wr(w, "(-(1e309 * 0.0))");
    return false;
}
/* Complex constants whose real or imaginary part has a negative sign or is
 * infinite need a source expression that the AST optimizer folds to the
 * exact component bits. Existing positive finite spellings are retained. */
static bool complex_expr(py_source *s, xdc_writer *w, xxbyte_python_object_desc d)
{
    if (s->current_code >= s->count)
        return false;
    const uint32_t mode = s->codes[s->current_code].view.mode;
    if (mode < XXBYTE_PYTHON_MODE(3, 7) || mode > XXBYTE_PYTHON_MODE(3, 13))
        return false;
    double real = d.real, imag = d.imag;
    if (real == 0.0 && imag == 0.0 && signbit(real) && signbit(imag))
        return wr(w, "(-0j)");
    if (real == 0.0 && isinf(imag))
    {
        if (!signbit(real) && !signbit(imag) && imag > 0) return wr(w, "(1e309j)");
        if (signbit(real) && signbit(imag) && imag < 0) return wr(w, "(-1e309j)");
        return false;
    }
    if (!isfinite(real) || !isfinite(imag))
        return false;
    /* A negative zero imaginary part has no constant-folding spelling with
     * a nonnegative real part; the both-negative-zero case is handled above. */
    if (imag == 0.0 && signbit(imag))
        return false;
    /* Negative zero real with a positive imaginary part loses its sign in
     * complex addition; the corpus spellings use negative or zero imag. */
    if (real == 0.0 && signbit(real) && imag > 0)
        return false;
    bool minus = imag < 0 || signbit(imag);
    double magnitude = fabs(imag);
    if (!wr(w, "("))
        return false;
    if (real == 0.0 && signbit(real))
    {
        if (!wr(w, "-0.0"))
            return false;
    }
    else if (!float_text(w, real))
        return false;
    if (!wr(w, minus ? " - " : " + ") || !float_text(w, magnitude) || !wr(w, "j)"))
        return false;
    return true;
}
typedef enum { ORDINARY_LITERAL, RAW_LINES, INDENTED_LINES } string_style;
static bool print_literal(py_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth, string_style style)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !s->print_work || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK)
        return false;
    if (py27_source_active(s))
    {
        if (d.kind == XXBYTE_PYTHON_OBJECT_STR || d.kind == XXBYTE_PYTHON_OBJECT_BYTES
            || d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            return py27_print_literal(s, w, object, depth);
        /* True/False are name loads in 2.7; standalone Ellipsis is invalid. */
        if (d.kind == XXBYTE_PYTHON_OBJECT_TRUE || d.kind == XXBYTE_PYTHON_OBJECT_FALSE || d.kind == XXBYTE_PYTHON_OBJECT_ELLIPSIS)
            return false;
    }
    --s->print_work;
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE:
        return wr(w, "None");
    case XXBYTE_PYTHON_OBJECT_TRUE:
        return wr(w, "True");
    case XXBYTE_PYTHON_OBJECT_FALSE:
        return wr(w, "False");
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS:
        return wr(w, "...");
    case XXBYTE_PYTHON_OBJECT_INT:
    case XXBYTE_PYTHON_OBJECT_LONG:
        if (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)
        {
            char t[32];
            snprintf(t, sizeof(t), "%" PRId64, d.int64_value);
            return wr(w, t);
        }
        else
        {
            size_t count = 0;
            int neg = 0;
            uint16_t *digits;
            char *hex;
            size_t len;
            uint64_t bits = 0;
            unsigned available = 0;
            if (d.count > 65536)
                return false;
            digits = (uint16_t *)xdc_arena_alloc(&s->arena, ((size_t)d.count + 1) * 2);
            len = ((size_t)d.count * 15 + 3) / 4;
            hex = (char *)xdc_arena_alloc(&s->arena, len + 1);
            if (!digits || !hex || xxbyte_python_long_digits(s->file, object, 0, digits, d.count, &count, &neg) != XXBYTE_STATUS_OK)
                return false;
            size_t out = 0;
            for (size_t i = 0; i < count; i++)
            {
                bits |= (uint64_t)digits[i] << available;
                available += 15;
                while (available >= 4)
                {
                    hex[out++] = "0123456789abcdef"[bits & 15];
                    bits >>= 4;
                    available -= 4;
                }
            }
            if (available)
                hex[out++] = "0123456789abcdef"[bits & 15];
            while (out > 1 && hex[out - 1] == '0')
                --out;
            if (neg && !wr(w, "-"))
                return false;
            if (!wr(w, "0x"))
                return false;
            while (out)
            {
                char t[2] = { hex[--out], 0 };
                if (!wr(w, t))
                    return false;
            }
            return true;
        }
    case XXBYTE_PYTHON_OBJECT_FLOAT:
    case XXBYTE_PYTHON_OBJECT_FLOAT_TEXT:
        return float_expr(s, w, d.real);
    case XXBYTE_PYTHON_OBJECT_COMPLEX:
    case XXBYTE_PYTHON_OBJECT_COMPLEX_TEXT:
        if (!isfinite(d.real) || !isfinite(d.imag) || signbit(d.real) || signbit(d.imag))
            return complex_expr(s, w, d);
        if (d.real == 0)
            return float_text(w, d.imag) && wr(w, "j");
        return wr(w, "(") && float_text(w, d.real) && wr(w, " + ") && float_text(w, d.imag) && wr(w, "j)");
    case XXBYTE_PYTHON_OBJECT_STR:
    case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        if (s->legacy_fexpr && s->codes[s->current_code].view.mode < XXBYTE_PYTHON_MODE(3, 12))
            return py_legacy_string(s, w, object);
        const uint8_t *bytes;
        bool binary = d.kind == XXBYTE_PYTHON_OBJECT_BYTES;
        if (xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK)
            return false;
        if (binary && !wr(w, "b"))
            return false;
        const char *quote = style == ORDINARY_LITERAL ? "'" : "\"\"\"";
        if (!wr(w, quote))
            return false;
        for (size_t i = 0; i < d.count; i++)
        {
            uint32_t c = bytes[i];
            char t[16];
            if (style != ORDINARY_LITERAL && c == '\n')
            {
                if (!wr(w, "\n")) return false;
                /* Older compilers keep all whitespace inside the string. */
                w->start = style == INDENTED_LINES && (i + 1 == d.count || bytes[i + 1] != '\n');
                continue;
            }
            if (c == (uint32_t)quote[0] || c == '\\')
                snprintf(t, sizeof(t), "\\%c", (int)c);
            else if (c < 32 || c == 127 || (binary && c >= 128))
                snprintf(t, sizeof(t), "\\x%02x", (unsigned)c);
            else if (c < 128)
            {
                t[0] = (char)c;
                t[1] = 0;
            }
            else
            {
                unsigned more = c < 224 ? 1 : c < 240 ? 2 : 3;
                c &= more == 1 ? 31 : more == 2 ? 15 : 7;
                if (more > d.count - i - 1)
                    return false;
                for (unsigned j = 0; j < more; j++)
                    c = (c << 6) | (bytes[++i] & 63);
                snprintf(t, sizeof(t), c <= 65535 ? "\\u%04x" : "\\U%08x", (unsigned)c);
            }
            if (!wr(w, t))
                return false;
        }
        return wr(w, quote);
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        if (!wr(w, "("))
            return false;
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (i && !wr(w, ", "))
                return false;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK || !py_print_literal(s, w, child, depth + 1))
                return false;
        }
        return (d.count != 1 || wr(w, ",")) && wr(w, ")");
    case XXBYTE_PYTHON_OBJECT_FROZENSET:
        if (!d.count || !wr(w, "{"))
            return false;
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (i && !wr(w, ", "))
                return false;
            if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK || !py_print_literal(s, w, child, depth + 1))
                return false;
        }
        return wr(w, "}");
    default:
        return false;
    }
}
bool py_print_literal(py_source *s, xdc_writer *w, xxbyte_python_object object, unsigned depth)
{
    return print_literal(s, w, object, depth, ORDINARY_LITERAL);
}
static bool exprs(py_source *s, xdc_writer *w, py_expr **items, size_t count, unsigned depth)
{
    for (size_t i = 0; i < count; i++)
        if ((i && !wr(w, ", ")) || !py_print_expr(s, w, items[i], depth + 1))
            return false;
    return true;
}
/* Nested f-strings cannot reuse the enclosing delimiter before PEP 701;
 * cycle through the four Python string delimiters by nesting depth. */
static const char *fstring_quote(unsigned depth)
{
    switch (depth)
    {
    case 0: return "'''";
    case 1: return "\"\"\"";
    case 2: return "\"";
    case 3: return "'";
    default: return NULL;
    }
}
static bool fbody(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if (!e || depth > 64 || !s->print_work)
        return false;
    --s->print_work;
    if (e->kind == PE_STRING)
    {
        for (size_t i = 0; i < e->count; i++)
            if (!fbody(s, w, e->items[i], depth + 1))
                return false;
        return true;
    }
    if (e->kind == PE_FORMAT)
    {
        xdc_writer expression;
        xdc_writer_init(&expression, w->text.limit);
        bool previous_fexpr = s->legacy_fexpr;
        s->legacy_fexpr = true;
        bool ok = py_print_operand(s, &expression, e->a, depth + 1, PP_CONDITIONAL);
        s->legacy_fexpr = previous_fexpr;
        const char *delimiter = s->codes[s->current_code].view.mode < XXBYTE_PYTHON_MODE(3, 10)
            ? (!(s->legacy_fdepth & 1) ? "\"\"\"" : "'''")
            : (s->fstring_depth && s->fstring_depth <= 4 ? fstring_quote(s->fstring_depth - 1) : NULL);
        if (ok && !delimiter) ok = false;
        if (ok && expression.text.data && (strstr(expression.text.data, delimiter)
                || (s->codes[s->current_code].view.mode < XXBYTE_PYTHON_MODE(3, 12)
                    && (strchr(expression.text.data, '\\') || strchr(expression.text.data, '#')))))
            ok = false;
        bool braces = ok && expression.text.data && expression.text.data[0] == '{';
        if (ok)
            ok = wr(w, braces ? "{(" : "{") && wr(w, expression.text.data ? expression.text.data : "")
                && (!braces || wr(w, ")"));
        xdc_writer_free(&expression);
        if (!ok)
            return false;
        if ((e->arg & 3) && !wr(w, (e->arg & 3) == 1 ? "!s" : (e->arg & 3) == 2 ? "!r" : "!a"))
            return false;
        if (e->b && (!wr(w, ":") || !fbody(s, w, e->b, depth + 1)))
            return false;
        return wr(w, "}");
    }
    if (e->kind == PE_CONST)
    {
        xxbyte_python_object_desc d;
        xdc_writer literal;
        bool ok;
        if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR)
            return false;
        xdc_writer_init(&literal, w->text.limit);
        bool previous_fexpr = s->legacy_fexpr;
        s->legacy_fexpr = false;
        ok = py_print_literal(s, &literal, e->object, depth + 1);
        s->legacy_fexpr = previous_fexpr;
        if (ok)
            for (size_t i = 1; i + 1 < literal.text.size; i++)
            {
                char c[2] = { literal.text.data[i], 0 };
                if ((c[0] == '{' || c[0] == '}') && !wr(w, c))
                {
                    ok = false;
                    break;
                }
                if (!wr(w, c))
                {
                    ok = false;
                    break;
                }
            }
        xdc_writer_free(&literal);
        return ok;
    }
    return false;
}
static bool print_expr_inner(py_source *, xdc_writer *, py_expr *, unsigned);
/* Print a tree once, preserving identity and work accounting, then remove
 * one known pair where the grammar permits a bare tuple or generator. */
static bool print_group_contents(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    xdc_writer grouped;
    xdc_writer_init(&grouped, w->text.limit);
    bool ok = py_print_expr(s, &grouped, e, depth) && grouped.text.size >= 2
        && grouped.text.data[0] == '(' && grouped.text.data[grouped.text.size - 1] == ')';
    if (ok)
    {
        grouped.text.data[grouped.text.size - 1] = 0;
        ok = wr(w, grouped.text.data + 1);
    }
    xdc_writer_free(&grouped);
    return ok;
}
static bool print_statement_value(py_source *s, xdc_writer *w, py_expr *e)
{
    bool tuple = e && e->kind == PE_TUPLE && e->count && !py_syntax_starred_tuple(s, e);
    if (e && e->kind == PE_CONST)
    {
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return false;
        tuple = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && d.count;
    }
    return tuple ? print_group_contents(s, w, e, 0) : py_print_expr(s, w, e, 0);
}
bool py_print_operand(py_source *s, xdc_writer *w, py_expr *e, unsigned depth, unsigned minimum)
{
    if (!e || depth > 100 || !s->print_work) return false;
    bool parentheses = e->layout_break || py_expr_precedence(s, e) < minimum;
    return (!parentheses || wr(w, e->layout_break ? "(\n" : "(")) && print_expr_inner(s, w, e, depth)
        && (!parentheses || wr(w, ")"));
}
bool py_print_expr(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    return py_print_operand(s, w, e, depth, PP_LAMBDA);
}
static bool print_expr_inner(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    static const char *const bin[] = { "+", "&", "//", "<<", "@", "*", "%", "|", "**", ">>", "-", "/", "^" };
    if (!e || depth > 100 || !s->print_work)
        return false;
    --s->print_work;
    if (!py_syntax_expression(s, e)) return false;
    if (s->detached_depth && (e->kind == PE_FUNCTION || e->kind == PE_GENEXPR
            || (e->kind == PE_COMPREHENSION && (e->flags & 1)))
        && e->code < s->count && !py_detached_context(s, s->codes + e->code))
        return false;
    /* A shared stack value is printed once through a proven idiom (chains,
     * augmented targets, unpacking). Otherwise printing a DAG as a tree
     * would duplicate evaluation and lose the original COPY operation. */
    if (!py_print_mark(s, e->identity)) return false;
    switch (e->kind)
    {
    case PE_YIELD:
    case PE_YIELD_FROM:
        return wr(w, e->kind == PE_YIELD ? "yield" : "yield from")
            && (!e->a || (wr(w, " ") && py_print_expr(s, w, e->a, depth + 1)));
    case PE_AWAIT:
        return wr(w, "await ") && py_print_operand(s, w, e->a, depth + 1, PP_PRIMARY);
    case PE_GENEXPR:
        return py_gen_print(s, w, e, depth);
    case PE_COMPREHENSION:
        return py_print_comprehension(s, w, e, depth + 1);
    case PE_UNPACK:
        return py_print_expr(s, w, e->a, depth + 1);
    case PE_CHAIN:
        for (size_t i = 0; i < e->count; i++)
            if ((i && !wr(w, " = ")) || !py_print_expr(s, w, e->items[i], depth + 1))
                return false;
        return true;
    case PE_ANNOTATION:
    {
        if (e->code >= s->count || s->codes[e->code].view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
        size_t saved = s->current_code;
        s->current_code = e->code;
        bool ok = py_print_expr(s, w, e->a, depth + 1);
        s->current_code = saved;
        return ok;
    }
    case PE_CONST:
        return py_print_literal(s, w, e->object, depth + 1);
    case PE_TEMPLATE:
        return py_release_print_template(s, w, e, depth + 1);
    case PE_FOLDED314:
        if (e->a && e->a->kind == PE_CONST)
        {
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT)
                return wr(w, "(-") && py_print_expr(s, w, e->a, depth + 1) && wr(w, ")");
            return d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX && wr(w, "(") && py_print_expr(s, w, e->a, depth + 1)
                && wr(w, d.imag < 0 ? " - " : " + ") && float_text(w, fabs(d.imag)) && wr(w, "j)");
        }
        return wr(w, "(") && py_print_expr(s, w, e->a, depth + 1) && wr(w, ")");
    case PE_SMALL_INT:
    {
        char text[16];
        snprintf(text, sizeof(text), "%u", e->arg);
        return wr(w, text);
    }
    case PE_RENDERED:
        return py27_source_active(s) && e->text && *e->text && wr(w, e->text);
    case PE_K91_LITERAL: /* K91 */
        return !py27_source_active(s) && e->text && *e->text && wr(w, e->text);
    case PE_NAME:
        if (py27_source_active(s))
            return (py27_identifier(e->text, s->codes[s->current_code].view.metadata.flags)
                || ((e->flags & 1) && !strcmp(e->text, "None"))) && wr(w, e->text);
        /* K40: "1" is the literal test of a recovered legacy `while 1:`. */
        return (py_identifier(e->text) || ((e->flags & 1) && (!strcmp(e->text, "None") || !strcmp(e->text, "True")
                    || !strcmp(e->text, "False") || !strcmp(e->text, "1")))) && wr(w, e->text);
    case PE_BOOL:
        if (e->flags & 16)
            return py_print_operand(s, w, e->a->a, depth + 1, PP_COMPARE + 1) && wr(w, " ") && wr(w, e->a->text)
                && wr(w, " ") && py_print_operand(s, w, e->a->b, depth + 1, PP_COMPARE + 1) && wr(w, " ") && wr(w, e->b->text)
                && wr(w, " ") && py_print_operand(s, w, e->b->b, depth + 1, PP_COMPARE + 1);
        if (e->flags & PY_EXPR_ASSERT_AND_LINES)
            return py_print_operand(s, w, e->a, depth + 1, py_expr_precedence(s, e) + 1) && wr(w, " ")
                && wr(w, e->text) && wr(w, " \\\n        ")
                && py_print_operand(s, w, e->b, depth + 1, py_expr_precedence(s, e) + 1);
        return py_print_operand(s, w, e->a, depth + 1, py_expr_precedence(s, e) + 1) && wr(w, " ") && wr(w, e->text)
            && wr(w, " ") && py_print_operand(s, w, e->b, depth + 1, py_expr_precedence(s, e) + 1);
    case PE_COMPARE_CHAIN:
        if (!e->count || !py_print_operand(s, w, e->items[0]->a, depth + 1, PP_COMPARE + 1))
            return false;
        for (size_t j = 0; j < e->count; j++)
            if (!wr(w, " ") || !wr(w, e->items[j]->text) || !wr(w, " ")
                || !py_print_operand(s, w, e->items[j]->b, depth + 1, PP_COMPARE + 1))
                return false;
        return true;
    case PE_CONDITIONAL:
        return py_print_operand(s, w, e->b, depth + 1, PP_OR) && wr(w, " if ")
            && py_print_operand(s, w, e->a, depth + 1, PP_OR) && wr(w, " else ")
            && py_print_operand(s, w, e->c, depth + 1, PP_CONDITIONAL);
    case PE_WALRUS:
        return py_print_expr(s, w, e->a, depth + 1) && wr(w, " := ") && py_print_expr(s, w, e->b, depth + 1);
    case PE_ATTR:
    {
        const char *name = py_attribute_spelling(s, e->text);
        bool integer = e->a->kind == PE_SMALL_INT;
        if (e->a->kind == PE_CONST)
        {
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_info(s->file, e->a->object, &d) != XXBYTE_STATUS_OK) return false;
            integer = d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG;
        }
        int binding = py_binding_attribute_base(s, w, e, depth);
        if (binding < 0) return false;
        if (binding) return name && wr(w, ".") && wr(w, name);
        return name && (!integer || wr(w, "(")) && py_print_operand(s, w, e->a, depth + 1, integer ? PP_LAMBDA : PP_PRIMARY)
            && (!integer || wr(w, ")")) && wr(w, ".") && wr(w, name);
    }
    case PE_SUB:
        if (!py_print_operand(s, w, e->a, depth + 1, PP_PRIMARY) || !wr(w, "["))
            return false;
        int slice = py314_slice(s, w, e->b, depth + 1);
        if (slice < 0) return false;
        if (slice) { /* Printed the release-specific constant in its context. */ }
        else if (e->b->kind == PE_TUPLE)
        {
            if (!e->b->count)
            {
                if (!wr(w, "()"))
                    return false;
            }
            else if (!exprs(s, w, e->b->items, e->b->count, depth + 1) || (e->b->count == 1 && !wr(w, ",")))
                return false;
        }
        else if (!py_print_expr(s, w, e->b, depth + 1))
            return false;
        return wr(w, "]");
    case PE_SLICE:
        if (e->a && !py_print_operand(s, w, e->a, depth + 1, PP_CONDITIONAL))
            return false;
        if (!wr(w, ":"))
            return false;
        if (e->b && !py_print_operand(s, w, e->b, depth + 1, PP_CONDITIONAL))
            return false;
        return e->c ? (wr(w, ":") && py_print_operand(s, w, e->c, depth + 1, PP_CONDITIONAL)) : e->arg != 3 || wr(w, ":None");
    case PE_UNARY:
        if (py27_source_active(s) && e->text && !strcmp(e->text, "`"))
            return py27_print_backquote(s, w, e->a, depth + 1);
        return wr(w, e->text) && py_print_operand(s, w, e->a, depth + 1, py_expr_precedence(s, e));
    case PE_BINARY:
    case PE_COMPARE:
        if (e->kind == PE_BINARY && e->arg == 6 && e->a->kind == PE_CONST && e->b->kind == PE_TUPLE
            && s->codes[s->current_code].view.mode >= XXBYTE_PYTHON_MODE(3, 11))
        {
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_info(s->file, e->a->object, &d) != XXBYTE_STATUS_OK) return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_STR)
            {
                /* An interpolation-free f-string preserves the constant but
                 * prevents CPython's AST percent-format rewrite. The raw
                 * BINARY_OP proves that this rewrite did not occur originally. */
                if (!py_print_mark(s, e->a->identity)) return false;
                return !(e->flags & PY_INPLACE) && wr(w, "f'''") && fbody(s, w, e->a, depth + 1)
                    && wr(w, "''' % ") && py_print_operand(s, w, e->b, depth + 1, PP_MULTIPLY + 1);
            }
        }
        if (e->kind == PE_COMPARE && (!strcmp(e->text, "in") || !strcmp(e->text, "not in")) && e->b->kind == PE_CONST)
        {
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_info(s->file, e->b->object, &d) != XXBYTE_STATUS_OK)
                return false;
            if (d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET)
            {
                if (!d.count || !py_print_operand(s, w, e->a, depth + 1, PP_COMPARE + 1) || !wr(w, " ") || !wr(w, e->text) || !wr(w, " {"))
                    return false;
                for (uint32_t i = 0; i < d.count; i++)
                {
                    xxbyte_python_object child;
                    if (py_history62_frozen_active(s, s->codes + s->current_code, e->b->object))
                        child = py_history62_frozen_item(s, s->codes + s->current_code, e->b->object, i);
                    else if (xxbyte_python_object_child(s->file, e->b->object, i, &child) != XXBYTE_STATUS_OK) return false;
                    if (!child || (i && !wr(w, ", ")) || !py_print_literal(s, w, child, depth + 1)) return false;
                }
                return wr(w, "}");
            }
        }
        {
            unsigned precedence = py_expr_precedence(s, e);
            bool power = e->kind == PE_BINARY && e->arg == 8;
            if (e->kind == PE_BINARY && e->arg >= sizeof(bin) / sizeof(*bin)) return false;
            return !(e->flags & PY_INPLACE)
                && py_print_operand(s, w, e->a, depth + 1, precedence + (power || e->kind == PE_COMPARE)) && wr(w, " ")
                && wr(w, e->kind == PE_BINARY ? bin[e->arg] : e->text) && wr(w, " ")
                && py_print_operand(s, w, e->b, depth + 1, power ? PP_UNARY : precedence + 1);
        }
    case PE_STAR:
    case PE_DSTAR:
        return wr(w, e->kind == PE_STAR ? "*" : "**") && py_print_operand(s, w, e->a, depth + 1, PP_OR_BITS);
    case PE_TUPLE:
    case PE_LIST:
    case PE_SET:
    {
        if (e->kind == PE_TUPLE && e->arg == XXBYTE_PYTHON_ID_BUILD_TUPLE_UNPACK_WITH_CALL)
        {
            py_reason(s->codes[s->current_code].result, NULL, "legacy call tuple unpack is outside an expanded-call positional slot");
            return false;
        }
        int legacy = py_legacy_proof_collection(s, w, e, depth);
        if (legacy) return legacy > 0;
        const char *left = e->kind == PE_TUPLE ? "(" : e->kind == PE_LIST ? "[" : "{";
        const char *right = e->kind == PE_TUPLE ? ")" : e->kind == PE_LIST ? "]" : "}";
        if (e->kind == PE_SET && !e->count)
            return false;
        return wr(w, left) && (e->kind == PE_TUPLE ? py_syntax_tuple_items(s, w, e, depth + 1)
            : exprs(s, w, e->items, e->count, depth + 1)) && (e->kind != PE_TUPLE || e->count != 1 || wr(w, ","))
            && wr(w, right);
    }
    case PE_DICT:
        if (!wr(w, "{"))
            return false;
        for (size_t i = 0; i < e->count; i += 2)
        {
            if (i && !wr(w, ", "))
                return false;
            if (!e->items[i])
            {
                if (!wr(w, "**") || !py_print_operand(s, w, e->items[i + 1], depth + 1, PP_OR_BITS))
                    return false;
            }
            else if (!py_print_operand(s, w, e->items[i], depth + 1, PP_CONDITIONAL) || !wr(w, ": ")
                || !py_print_expr(s, w, e->items[i + 1], depth + 1))
                return false;
        }
        return wr(w, "}");
    case PE_CALL:
    {
        if (s->current_code >= s->count || !py_r9_call(s, s->codes + s->current_code, e)) return false;
        /* Implicit first arguments are printed only by the proven decorator
         * and assertion idioms. A generic source call would insert NULL and
         * change both the protocol and the explicit argument count. */
        if(e->flags&8) return false;
        int binding = py_binding_call_target(s, w, e, depth);
        if (binding < 0 || (!binding && !py_print_operand(s, w, e->a, depth + 1, PP_PRIMARY)) || !wr(w, "("))
            return false;
        xxbyte_python_object_desc kd = { 0 };
        if (e->object && xxbyte_python_object_info(s->file, e->object, &kd) != XXBYTE_STATUS_OK)
            return false;
        if (kd.count > e->count)
            return false;
        bool comma = false;
        for (size_t i = 0; i < e->count; i++)
        {
            if (i == 0 && py_syntax_empty_arguments(s, e))
                continue;
            if (comma && !wr(w, ", "))
                return false;
            comma = true;
            py_expr *argument = e->items[i];
            if (argument->kind == PE_STAR && argument->a->kind == PE_TUPLE && (argument->a->flags & 2))
            {
                if (!argument->a->count)
                    return false;
                if (!py_syntax_tuple_items(s, w, argument->a, depth + 1))
                    return false;
                continue;
            }
            if (argument->kind == PE_DSTAR && argument->a->kind == PE_DICT)
            {
                py_expr *dict = argument->a;
                if (py_legacy_proof_keyword_literal(s, dict))
                {
                    if (!wr(w, "**") || !py_print_operand(s, w, dict, depth + 1, PP_OR_BITS)) return false;
                    continue;
                }
                for (size_t j = 0; j < dict->count; j += 2)
                {
                    if (j && !wr(w, ", "))
                        return false;
                    if (dict->items[j])
                    {
                        const char *key = dict->items[j]->kind == PE_CONST ? py_text(s, dict->items[j]->object, true) : NULL;
                        if (!key || !wr(w, key) || !wr(w, "="))
                            return false;
                    }
                    else if (!wr(w, "**"))
                        return false;
                    if (!py_print_operand(s, w, dict->items[j + 1], depth + 1, dict->items[j] ? PP_LAMBDA : PP_OR_BITS))
                        return false;
                }
                if (!dict->count && !wr(w, "**{}"))
                    return false;
                continue;
            }
            if (i >= e->count - kd.count)
            {
                xxbyte_python_object key;
                const char *name;
                if (xxbyte_python_object_child(s->file, e->object, (uint32_t)(i - e->count + kd.count), &key) != XXBYTE_STATUS_OK
                    || (name = py_text(s, key, true)) == NULL || !wr(w, name) || !wr(w, "="))
                    return false;
            }
            if (!(e->count == 1 && !kd.count && argument->kind == PE_GENEXPR
                    ? print_group_contents(s, w, argument, depth + 1) : py_print_expr(s, w, argument, depth + 1)))
                return false;
        }
        return wr(w, ")");
    }
    case PE_FUNCTION:
    {
        py_code *c = s->codes + e->code;
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!name || strcmp(name, "<lambda>"))
            return false;
        if (!wr(w, "lambda ") || !py_print_parameters(s, w, e, true, depth + 1) || !wr(w, ": "))
            return false;
        xdc_writer body;
        xdc_writer_init(&body, w->text.limit);
        size_t previous = s->current_code;
        s->current_code = e->code;
        /* A lambda can discard a partially printed expression and still
         * emit a valid fallback. Only its surviving body contributes to
         * the enclosing class's static-attribute set. */
        py_static_checkpoint attributes;
        bool ok = py_static_begin(s, c, &attributes) && c->state == 2 && c->return_value && !c->first
            && py314_review_lambda(s, c)
            && py_print_expr(s, &body, c->return_value, depth + 1);
        ok = py_static_end(s, c, &attributes, ok);
        if (ok)
            c->published = 2;
        else
        {
            xdc_writer_free(&body);
            xdc_writer_init(&body, w->text.limit);
            py_reason(c->result, NULL, "lambda body is not faithfully representable");
            ok = py_print_fallback(s, &body, e->code, true);
        }
        s->current_code = previous;
        if (ok)
            ok = wr(w, body.text.data ? body.text.data : "");
        xdc_writer_free(&body);
        return ok;
    }
    case PE_STRING:
    case PE_FORMAT:
        if (s->codes[s->current_code].view.mode < XXBYTE_PYTHON_MODE(3, 10))
        {
            const char *quote = s->legacy_fdepth & 1 ? "\"\"\"" : "'''";
            ++s->legacy_fdepth;
            bool ok = wr(w, "f") && wr(w, quote) && fbody(s, w, e, depth + 1) && wr(w, quote);
            --s->legacy_fdepth;
            return ok;
        }
        {
            const char *quote = s->fstring_depth < 4 ? fstring_quote(s->fstring_depth) : NULL;
            if (!quote) return false;
            ++s->fstring_depth;
            bool ok = wr(w, "f") && wr(w, quote) && fbody(s, w, e, depth + 1) && wr(w, quote);
            --s->fstring_depth;
            return ok;
        }
    default:
        return false;
    }
}
static bool print_statements(py_source *, xdc_writer *, py_code *, py_stmt *, unsigned, bool);
/* Only the exact lone-if suite can attach to the preceding header. PS_IF
 * emits no leading comments; fallback/detached comments belong to PS_DEF
 * inside its body. Extra statements (including pass/markers) and unknown
 * flags keep the explicit else suite. Preserve logical depth and work caps
 * even though the rendered chain has constant indentation. */
static bool print_if(py_source *s, xdc_writer *w, py_code *c, py_stmt *st, unsigned depth, bool terminal, bool elif)
{
    if (depth > 64 || !s->print_work) return false;
    --s->print_work;
    if ((st->flags & PY_STMT_INLINE_PASS) && st->body && st->body->kind == PS_PASS
        && !st->body->next && !st->body->flags && !st->orelse)
        return wr(w, elif ? "elif " : "if ") && py_print_expr(s, w, st->a, 0) && wr(w, ": pass\n");
    if (!wr(w, elif ? "elif " : "if ") || !py_print_expr(s, w, st->a, 0) || !wr(w, ":\n")
        || !xdc_writer_indent(w, 1) || !print_statements(s, w, c, st->body, depth + 1, terminal && !(st->flags & PY_VALUES_EXPLICIT_RETURN))
        || !xdc_writer_indent(w, -1)) return false;
    if (!st->orelse) return true;
    if (st->orelse->kind == PS_IF && !st->orelse->next && !st->orelse->flags)
        return print_if(s, w, c, st->orelse, depth + 1, terminal, true);
    return wr(w, "else:\n") && xdc_writer_indent(w, 1)
        && print_statements(s, w, c, st->orelse, depth + 1, terminal) && xdc_writer_indent(w, -1);
}
static bool print_recovered_body(py_source *s, xdc_writer *w, size_t index, unsigned depth);
static bool print_code_body(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    /* Implicit children consult which enclosing bodies are really printed. */
    py_code *c = s->codes + index;
    if (c->body_printing == UINT8_MAX) return false;
    py_static_checkpoint attributes;
    if (!py_static_begin(s, c, &attributes)) return false;
    ++c->body_printing;
    bool ok = print_recovered_body(s, w, index, depth);
    --c->body_printing;
    return py_static_end(s, c, &attributes, ok);
}
static bool future_import(const py_stmt *st)
{
    if (!st || st->kind != PS_IMPORT || !st->b || (st->b->kind != PE_TUPLE && st->b->kind != PE_IMPORT_FROM))
        return false;
    const py_expr *module = st->b->a;
    return module && module->kind == PE_IMPORT && !module->arg && module->text && !strcmp(module->text, "__future__");
}
/* Class prologues can leave a leading __doc__ store after their implicit
 * declarations are removed. Convert only stores with a lossless spelling. */
static bool print_doc(py_source *s, xdc_writer *w, py_code *c, xxbyte_python_object object, bool store, bool *emitted)
{
    xxbyte_python_object_desc d;
    string_style style = ORDINARY_LITERAL;
    if (xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    bool legacy = c->view.mode == XXBYTE_PYTHON_MODE(2, 7);
    if (d.kind != XXBYTE_PYTHON_OBJECT_STR && !(legacy && d.kind == XXBYTE_PYTHON_OBJECT_BYTES)) return true;
    if (!legacy && d.count)
    {
        const uint8_t *bytes;
        if (xxbyte_python_string_bytes(s->file, object, 0, d.count, &bytes) != XXBYTE_STATUS_OK) return false;
        const uint8_t *line = (const uint8_t *)memchr(bytes, '\n', d.count);
        if (line)
        {
            style = RAW_LINES;
            if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13))
            {
                /* CPython removes the common margin after the first line.
                 * The constant must already have a zero-margin text line,
                 * or contain only blank continuation lines. */
                bool text = false;
                for (const uint8_t *q = line + 1; q < bytes + d.count; ++q)
                {
                    if (*q == ' ' || *q == '\n' || *q == '\t') continue;
                    text = true;
                    if (q[-1] == '\n') style = INDENTED_LINES;
                }
                if ((text && style == RAW_LINES) || memchr(bytes, '\t', d.count))
                {
                    if (store) return true;
                    if (c == s->codes + s->root && !wr(w, "__doc__ = ")) return false;
                    style = ORDINARY_LITERAL;
                }
            }
        }
    }
    if (store && style == ORDINARY_LITERAL) return true;
    if (!print_literal(s, w, object, 0, style) || !wr(w, "\n")) return false;
    *emitted = true;
    return true;
}
static bool print_recovered_body(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    py_code *c = s->codes + index;
    bool emitted = false;
    py_stmt *first = c->first;
    if (depth > 64 || c->state != 2)
        return false;
    /* Function docstrings occupy slot zero without a LOAD_CONST. */
    if (index != s->root && !c->class_body && c->view.metadata.const_count
        && (c->view.mode < XXBYTE_PYTHON_MODE(3, 14) || (c->view.metadata.flags & 0x4000000u)))
    {
        xxbyte_python_object doc;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &doc) != XXBYTE_STATUS_OK
            || !print_doc(s, w, c, doc, false, &emitted)) return false;
    }
    if ((index == s->root || c->class_body) && first && first->kind == PS_EXPR && first->a->kind == PE_CONST)
    {
        if (!print_doc(s, w, c, first->a->object, false, &emitted)) return false;
        if (emitted) first = first->next;
    }
    else if (c->class_body && first && first->kind == PS_ASSIGN && first->a->kind == PE_NAME
             && first->a->text && !strcmp(first->a->text, "__doc__") && first->b && first->b->kind == PE_CONST)
    {
        if (!print_doc(s, w, c, first->b->object, true, &emitted)) return false;
        if (emitted) first = first->next;
    }
    /* On 3.10-3.12 a stripped module docstring leaves a NOP. An empty
     * string reproduces that NOP under -OO and is legal before a future. */
    if (index == s->root && !emitted && first && first->kind == PS_PASS
        && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 12)
        && future_import(first->next))
    {
        if (!wr(w, "''\n")) return false;
        first = first->next;
    }
    /* Only the module docstring may precede the future imports. Emit
     * those imports with the regular statement checks before declarations. */
    while (index == s->root && future_import(first))
    {
        py_stmt single = *first;
        single.next = NULL;
        if (!print_statements(s, w, c, &single, depth, false)) return false;
        first = first->next;
    }
    /* Declaration order follows first bytecode occurrence, preserving table
     * order. Locals-plus FREE is 0x80, CELL is 0x40. */
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        bool global = op->id == XXBYTE_PYTHON_ID_STORE_GLOBAL || op->id == XXBYTE_PYTHON_ID_DELETE_GLOBAL;
        if (op->id == XXBYTE_PYTHON_ID_LOAD_GLOBAL
            && !py_scope_global_shadow(s, c, op->arg, &global)) return false;
        bool nonlocal = op->id == XXBYTE_PYTHON_ID_STORE_DEREF || op->id == XXBYTE_PYTHON_ID_DELETE_DEREF;
        if (nonlocal)
        {
            const uint8_t *k;
            if (!c->kinds || op->arg >= c->view.metadata.fast_count)
                return false;
            k = c->kinds + op->arg;
            nonlocal = (*k & 128) != 0;
        }
        if (!global && !nonlocal)
            continue;
        bool seen = false;
        for (size_t j = 0; j < i; j++)
        {
            if (!s->print_work)
                return false;
            --s->print_work;
            if (c->norm.ops[j].id == op->id && c->norm.ops[j].arg == op->arg)
                seen = true;
        }
        if (seen)
            continue;
        py_expr *name = py_name(s, c, global ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, op->arg);
        if (!name || !wr(w, global ? "global " : "nonlocal ") || !py_print_expr(s, w, name, 0) || !wr(w, "\n"))
            return false;
    }
    if (!py_binding_metadata_nonlocals(s, c, w)) return false;
    if (!py_proof_descendant_globals(s, w, c)) return false;
    if (c->dead_name_holes && c->dead_names && c->dead_names->count
        && !xdc_writer_comment(w, "The compiler removed code here. Unreachable references preserve names from that code."))
        return false;
    if (emitted && c->class_body && !first) return true;
    if (index == s->root && !first && future_import(c->last)) return true;
    if (!print_statements(s, w, c, first, depth, py_print_implicit_returns(s, c))) return false;
    if (index == s->root && c->last && c->last->kind == PS_PASS && !(c->last->flags & 4u)) /* K87: 4 = K87 shared-exit pass, already listed */
        return wr(w, "pass\n");
    return true;
}
bool py_print_suite(py_source *s, xdc_writer *w, py_code *c, py_stmt *first, unsigned depth)
{
    return print_statements(s, w, c, first, depth, false);
}
static bool print_statements(py_source *s, xdc_writer *w, py_code *c, py_stmt *first, unsigned depth, bool terminal)
{
    bool emitted = false;
    if (depth > 64)
        return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!s->print_work) return false;
        --s->print_work;
        if (terminal && !st->next && py_print_none_return(s, st) && py_clone_implicit_return(s, c, st)) continue;
        if (!py_syntax_statement(s, st)) return false;
        bool terminal_branch = terminal && (!st->next || (!st->next->next && py_print_none_return(s, st->next)
            && py_clone_implicit_return(s, c, st->next)));
        emitted = true;
        switch (st->kind)
        {
        case PS_WITH:
        {
            if (!py_static_target(s, st->b, 0)) return false;
            py_stmt *item = st;
            if (!wr(w, st->flags & 1 ? "async with " : "with ") || !py_print_expr(s, w, st->a, 0)
                || (st->b && (!wr(w, " as ") || !py_print_expr(s, w, st->b, 0)))) return false;
            unsigned items = 1;
            while (item->flags & 2)
            {
                item = item->body;
                if (item && !py_static_target(s, item->b, 0)) return false;
                if (!item || item->kind != PS_WITH || item->next || ((item->flags ^ st->flags) & 1) || ++items > 64 || !wr(w, ", ")
                    || !py_print_expr(s, w, item->a, 0)
                    || (item->b && (!wr(w, " as ") || !py_print_expr(s, w, item->b, 0)))) return false;
            }
            if (!item->body) { if (!wr(w, ": pass\n")) return false; break; }
            if (!wr(w, ":\n") || !xdc_writer_indent(w, 1) || !print_statements(s, w, c, item->body, depth + 1, false)
                || !xdc_writer_indent(w, -1)) return false;
            break;
        }
        case PS_FINALLY:
            if ((st->flags & 1) && (!st->body || st->body->next || st->body->kind == PS_IF || st->body->kind == PS_FOR
                    || st->body->kind == PS_WHILE || st->body->kind == PS_TRY || st->body->kind == PS_FINALLY || st->body->kind == PS_WITH
                    || st->body->kind == PS_MATCH || st->body->kind == PS_DEF)) return false;
            if (!wr(w, st->flags & 1 ? "try: " : "try:\n") || !xdc_writer_indent(w, 1) || !print_statements(s, w, c, st->body, depth + 1, false)
                || !xdc_writer_indent(w, -1) || !wr(w, "finally:\n") || !xdc_writer_indent(w, 1)
                || !print_statements(s, w, c, st->orelse, depth + 1, false) || !xdc_writer_indent(w, -1)) return false;
            break;
        case PS_TRY:
            if ((st->flags & 1) && (!st->body || st->body->next || st->body->kind == PS_IF || st->body->kind == PS_FOR
                    || st->body->kind == PS_WHILE || st->body->kind == PS_TRY || st->body->kind == PS_DEF
                    || st->body->kind == PS_MATCH || st->body->kind == PS_WITH || st->body->kind == PS_FINALLY)) return false;
            if (!wr(w, st->flags & 1 ? "try: " : "try:\n") || !xdc_writer_indent(w, 1) || !print_statements(s, w, c, st->body, depth + 1, false)
                || !xdc_writer_indent(w, -1)) return false;
            for (py_handler *h = st->handlers; h; h = h->next)
            {
                if (!s->print_work) return false;
                --s->print_work;
                bool header = c->view.mode == XXBYTE_PYTHON_MODE(2, 7)
                    ? !(st->flags & 2) && py27_print_except(s, w, h->type, h->name, depth + 1)
                    : wr(w, st->flags & 2 ? "except*" : "except")
                        && (!h->type || (wr(w, " ") && (c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                            ? py314_except_type(s, w, h->type, h->name != NULL || (st->flags & 2), 0)
                            : py_print_expr(s, w, h->type, 0))))
                        && (!h->name || (h->type && wr(w, " as ") && py_print_expr(s, w, h->name, 0))) && wr(w, ":");
                if (!header || !wr(w, "\n") || !xdc_writer_indent(w, 1) || !print_statements(s, w, c, h->body, depth + 1, false)
                    || !xdc_writer_indent(w, -1)) return false;
            }
            if (st->orelse && (!wr(w, "else:\n") || !xdc_writer_indent(w, 1)
                    || !print_statements(s, w, c, st->orelse, depth + 1, false) || !xdc_writer_indent(w, -1))) return false;
            if (st->finalbody && (!wr(w, "finally:\n") || !xdc_writer_indent(w, 1)
                    || !print_statements(s, w, c, st->finalbody, depth + 1, false) || !xdc_writer_indent(w, -1))) return false;
            break;
        case PS_MATCH:
            if (!py_match_print(s, w, c, st, depth + 1)) return false;
            break;
        case PS_TYPE_ALIAS:
            if (!st->a || st->a->kind != PE_NAME || strcmp(st->a->text, st->b->text)
                || !py_type_alias_print(s, w, st->b, depth + 1)) return false;
            break;
        case PS_IF:
            if (!print_if(s, w, c, st, depth, terminal_branch, false)) return false;
            break;
        case PS_WHILE:
        case PS_FOR:
            if (st->kind == PS_FOR && !py_static_target(s, st->a, 0)) return false;
            if (st->kind == PS_WHILE && (st->flags & PY_STMT_INLINE_PASS) && st->body && st->body->kind == PS_PASS
                && !st->body->next && !st->body->flags && !st->orelse)
            {
                if (!wr(w, "while ") || !py_print_expr(s, w, st->a, 0) || !wr(w, ": pass\n")) return false;
                break;
            }
            if (!wr(w, st->kind == PS_IF ? "if " : st->kind == PS_WHILE ? "while " : st->flags & 1 ? "async for " : "for ")
                || !py_print_expr(s, w, st->a, 0))
                return false;
            if (st->kind == PS_FOR && (!wr(w, " in ") || !py_print_expr(s, w, st->b, 0)))
                return false;
            if (!wr(w, ":\n") || !xdc_writer_indent(w, 1) || !print_statements(s, w, c, st->body, depth + 1, st->kind == PS_IF && terminal_branch)
                )
                return false;
            if (st->kind == PS_FOR)
            {
                py_stmt *tail = st->body;
                while (tail && tail->next)
                {
                    if (!s->print_work) return false;
                    --s->print_work;
                    tail = tail->next;
                }
                if (tail && tail->kind == PS_PASS && !tail->flags && !wr(w, "pass\n")) return false;
            }
            if (!xdc_writer_indent(w, -1)) return false;
            if (st->orelse && (!wr(w, "else:\n") || !xdc_writer_indent(w, 1)
                    || !print_statements(s, w, c, st->orelse, depth + 1,
                        (st->kind == PS_IF || st->kind == PS_FOR || st->kind == PS_WHILE) && terminal_branch)
                    || !xdc_writer_indent(w, -1)))
                return false;
            break;
        case PS_BREAK:
            if (!wr(w, "break\n"))
                return false;
            break;
        case PS_CONTINUE:
            if (!wr(w, "continue\n"))
                return false;
            break;
        case PS_PASS:
            if (st == c->first && c->dead_capture_guard && !wr(w, "if False: ")) return false;
            if (!wr(w, "pass\n"))
                return false;
            break;
        case PS_DEF:
        {
            const char *name = st->a->text;
            if (c->class_body && (st->b->kind == PE_FUNCTION || st->b->kind == PE_CLASS))
            {
                const char *original = py_text(s, s->codes[st->b->code].view.members[XXBYTE_PYTHON_CODE_NAME], true);
                const char *owner = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], true);
                if (!original || !owner)
                    return false;
                while (*owner == '_')
                    ++owner;
                if (strcmp(name, original))
                {
                    size_t n = strlen(owner);
                    if (strncmp(original, "__", 2) || name[0] != '_' || strncmp(name + 1, owner, n) || strcmp(name + 1 + n, original))
                        return false;
                    name = original;
                }
            }
            if (!py_print_def(s, w, name, st->b, depth + 1))
                return false;
            break;
        }
        case PS_ASSIGN:
            if (!(st->b->kind == PE_BINARY && (st->b->flags & PY_INPLACE))
                && !py_static_target(s, st->a, 0)) return false;
            const char *ending = st->next && (st->next->flags & PY_STMT_INLINE_JOIN) ? "; " : "\n";
            if (st->b->kind == PE_BINARY && (st->b->flags & PY_INPLACE))
            {
                static const char *const bin[] = { "+", "&", "//", "<<", "@", "*", "%", "|", "**", ">>", "-", "/", "^" };
                if (!py_print_expr(s, w, st->a, 0) || !wr(w, " ") || !wr(w, bin[st->b->arg]) || !wr(w, "= ")
                    || !py_print_expr(s, w, st->b->b, 0) || !wr(w, ending))
                    return false;
            }
            else if (st->b->kind == PE_WALRUS)
            {
                if (!py_syntax_assignment(s, w, st->a, st->b) || !wr(w, ending)) return false;
            }
            else if (!print_statement_value(s, w, st->a) || !wr(w, " = ") || !print_statement_value(s, w, st->b) || !wr(w, ending))
                return false;
            break;
        case PS_ANNOTATE:
            if (st->c && !py_static_target(s, st->a, 0)) return false;
            if (!py_print_expr(s, w, st->a, 0) || !wr(w, ": "))
                return false;
            if (py_future_annotations(c))
            {
                const char *text = st->b->kind == PE_CONST ? py_text(s, st->b->object, true) : NULL;
                /* K48: or a canonical unparsed expression text. */
                if (!text && st->b->kind == PE_CONST && !py_k48_annotation_text(text = py_text(s, st->b->object, false))) text = NULL;
                if (!text || !wr(w, text))
                    return false;
            }
            else if (!py_print_expr(s, w, st->b, 0))
                return false;
            if (st->c && (!wr(w, " = ") || !py_print_expr(s, w, st->c, 0)))
                return false;
            if (!wr(w, "\n"))
                return false;
            break;
        case PS_DELETE:
            if (!wr(w, "del ") || !py_print_expr(s, w, st->a, 0) || !wr(w, "\n"))
                return false;
            break;
        case PS_RETURN:
            if (c->view.metadata.flags & 0x200u)
            {
                xxbyte_python_object_desc d;
                if (st->a->kind != PE_CONST || xxbyte_python_object_info(s->file, st->a->object, &d) != XXBYTE_STATUS_OK
                    || d.kind != XXBYTE_PYTHON_OBJECT_NONE || !wr(w, "return\n")) return false;
                break;
            }
            if (!wr(w, "return ") || !print_statement_value(s, w, st->a) || !wr(w, "\n"))
                return false;
            break;
        case PS_RAISE:
            if (c->view.mode == XXBYTE_PYTHON_MODE(2, 7))
            {
                if (!py27_print_raise(s, w, st->a, st->b, st->c, depth + 1)) return false;
                break;
            }
            if (!wr(w, "raise"))
                return false;
            if (st->a && (!wr(w, " ") || !py_print_expr(s, w, st->a, 0)))
                return false;
            if (st->b && (!wr(w, " from ") || !py_print_expr(s, w, st->b, 0)))
                return false;
            if (!wr(w, "\n"))
                return false;
            break;
        case PS_ASSERT:
            if (!wr(w, "assert ") || !py_print_expr(s, w, st->a, 0) || (st->b && (!wr(w, ", ") || !py_print_expr(s, w, st->b, 0)))
                || !wr(w, "\n"))
                return false;
            break;
        case PS_IMPORT:
        {
            py_expr *e = st->b;
            if (!py_damaged_import(s, st))
                return false;
            if (e->kind == PE_TUPLE)
            {
                py_expr *parent = e->a;
                if (!wr(w, "from "))
                    return false;
                for (uint32_t j = 0; j < parent->arg; j++)
                    if (!wr(w, "."))
                        return false;
                if (!wr(w, parent->text) || !wr(w, " import "))
                    return false;
                for (size_t i = 0; i < e->count; i++)
                {
                    if ((i && !wr(w, ", ")) || !wr(w, e->items[i]->text))
                        return false;
                    const char *alias = st->a->items[i]->text;
                    if (strcmp(alias, e->items[i]->text) && (!wr(w, " as ") || !wr(w, alias)))
                        return false;
                }
            }
            else if (e->kind == PE_IMPORT && (e->flags & 2))
            {
                if (!wr(w, "from "))
                    return false;
                for (uint32_t j = 0; j < e->arg; j++)
                    if (!wr(w, "."))
                        return false;
                if (!wr(w, e->text) || !wr(w, " import *"))
                    return false;
            }
            else if (e->kind == PE_IMPORT_FROM)
            {
                if (!wr(w, "from "))
                    return false;
                for (uint32_t j = 0; j < e->a->arg; j++)
                    if (!wr(w, "."))
                        return false;
                if (!wr(w, e->a->text) || !wr(w, " import ") || !wr(w, e->text))
                    return false;
                if (strcmp(st->a->text, e->text) && (!wr(w, " as ") || !wr(w, st->a->text)))
                    return false;
            }
            else
            {
                if (!wr(w, "import ") || !wr(w, e->text))
                    return false;
                size_t root = strcspn(e->text, ".");
                if ((e->flags & 4) || strlen(st->a->text) != root || strncmp(st->a->text, e->text, root))
                    if (!wr(w, " as ") || !wr(w, st->a->text))
                        return false;
            }
            if (!wr(w, "\n"))
                return false;
            break;
        }
        case PS_EXPR:
            if (st == c->first && c != s->codes + s->root && !c->class_body && st->a && st->a->kind == PE_CONST)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc value, doc;
                if (xxbyte_python_object_info(s->file, st->a->object, &value) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &doc) != XXBYTE_STATUS_OK) return false;
                if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && value.kind == XXBYTE_PYTHON_OBJECT_STR
                    && doc.kind == XXBYTE_PYTHON_OBJECT_NONE)
                {
                    if (!wr(w, "f'''") || !fbody(s, w, st->a, depth + 1) || !wr(w, "'''\n")) return false;
                    break;
                }
            }
            if (!py_legacy_comp65_expression(s, c, st)) return false;
            if (py_r9_retained_string(s, c, st))
            {
                /* I13: 3.6-3.11 keep this string load only for an f-string statement. */
                if (!wr(w, "f'''") || !fbody(s, w, st->a, depth + 1) || !wr(w, "'''\n")) return false;
                break;
            }
            if (!py_print_expr(s, w, st->a, 0) || !wr(w, "\n")) return false;
            break;
        default:
            if (!py_print_expr(s, w, st->a, 0) || !wr(w, "\n"))
                return false;
            break;
        }
    }
    return emitted || wr(w, "pass\n");
}
bool py_print_fallback(py_source *s, xdc_writer *w, size_t index, bool lambda)
{
    py_code *c = s->codes + index;
    const uint8_t *kinds;
    char text[128];
    c->published = 1;
    if (c->result->outcome == XXDECOMPILER_CODE_FAILED)
        return false;
    if (!lambda && c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && (c->view.metadata.flags & 0x4000000u))
    {
        xxbyte_python_object doc;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &doc) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, doc, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR
            || !py_print_literal(s, w, doc, 0) || !wr(w, "\n")) return false;
    }
    if (!lambda)
    {
        snprintf(text, sizeof(text), "FALLBACK code object %zu; creation site recovered; body unavailable", index);
        if (!xdc_writer_comment(w, text) || !xdc_writer_comment(w, c->result->reason) || !wr(w, "...\n"))
            return false;
        if (c->view.metadata.flags & (0x20u | 0x200u))
            if (!wr(w, "if False:\n") || !xdc_writer_indent(w, 1) || !wr(w, "yield None\n") || !xdc_writer_indent(w, -1))
                return false;
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && c->parent < s->count && s->codes[c->parent].class_body
            && s->codes[c->parent].static_attributes)
        {
            xxbyte_python_object object = s->codes[c->parent].static_attributes;
            xxbyte_python_object_desc attributes;
            bool free_self = false;
            if (xxbyte_python_object_info(s->file, object, &attributes) != XXBYTE_STATUS_OK)
                return false;
            for (uint32_t i = 0; i < c->view.metadata.fast_count; i++)
                if (c->kinds[i] & 128)
                {
                    const char *name = py_text(s, c->locals[i], false);
                    if (!name)
                        return false;
                    free_self |= !strcmp(name, "self");
                }
            if (attributes.count && !free_self && (!wr(w, "if False:\n") || !xdc_writer_indent(w, 1)
                    || !wr(w, "self = None\n") || !xdc_writer_indent(w, -1)))
                return false;
            for (uint32_t i = 0; i < attributes.count; i++)
            {
                xxbyte_python_object child;
                const char *name;
                if (!s->print_work)
                    return false;
                --s->print_work;
                if (xxbyte_python_object_child(s->file, object, i, &child) != XXBYTE_STATUS_OK
                    || !(name = py_text(s, child, true)) || !py_static_fallback(s, name)
                    || !wr(w, "if False:\n") || !xdc_writer_indent(w, 1)
                    || !wr(w, "self.") || !wr(w, name) || !wr(w, " = None\n") || !xdc_writer_indent(w, -1))
                    return false;
            }
        }
    }
    else
    {
        snprintf(text, sizeof(text), c->detached ? "FALLBACK lambda code object %zu; creation site unknown; body unavailable"
            : "FALLBACK lambda code object %zu; creation site recovered; body unavailable", index);
        if (!wr(w, "(\n") || !xdc_writer_comment(w, text) || !xdc_writer_comment(w, c->result->reason))
            return false;
        py_disassemble_source(w, s->file, &c->view, &s->print_work);
        if (!wr(w, (c->view.metadata.flags & 0x20u) ? "((yield None) if False else (... if True else (" : "(... if True else ("))
            return false;
    }
    /* Dead loads preserve the closure interface proven by MAKE_FUNCTION.
     * They are part of the opaque stub, never presented as recovered code. */
    kinds = c->kinds;
    if (!kinds)
        return false;
    for (uint32_t i = 0; i < c->view.metadata.fast_count; i++)
        if (kinds[i] & 128)
        {
            py_expr *name = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, i);
            if (!name)
                return false;
            if (!(c->view.mode == XXBYTE_PYTHON_MODE(2, 7)
                    ? py27_identifier(name->text, c->view.metadata.flags) : py_identifier(name->text)))
            {
                /* A generic class header regenerates this free variable.
                 * It has no spelling as an ordinary dead-load expression. */
                py_code *parent = c->parent < s->count ? s->codes + c->parent : NULL;
                if (!lambda && c->type_class && !strcmp(name->text, ".type_params") && parent && parent->type_scope
                    && parent->state == 2 && parent->return_value && parent->return_value->kind == PE_CLASS
                    && parent->return_value->code == index)
                    continue;
                return false;
            }
            if (lambda)
            {
                if (!wr(w, name->text) || !wr(w, ", "))
                    return false;
            }
            else if (!wr(w, "if False:\n") || !xdc_writer_indent(w, 1) || !wr(w, name->text)
                || !wr(w, "\n") || !xdc_writer_indent(w, -1))
                return false;
        }
    if (lambda)
        return wr(w, (c->view.metadata.flags & 0x20u) ? ")))) " : "))) ");
    if (!py_creation_prelude(s, w, index)) return false;
    py_disassemble_source(w, s->file, &c->view, &s->print_work);
    /* A child that is structured on its own is printed detached. Only DIRECT
     * children are detached here: a deeper descendant keeps its qualified name
     * only inside its own parent, so it is printed by that parent's recursion
     * when the parent is detached, and stays opaque otherwise. */
    for (size_t i = 0; i < s->count; i++)
        if (s->codes[i].parent == index)
            (void)py_print_detached_scope(s, w, i, s->detached_depth);
    /* The remaining descendants stay in that scope as annotated data so their
     * unknown creation sites are never confused with real definitions. A
     * descendant already printed inside a detached child is skipped. */
    for (size_t i = 0; i < s->count; i++)
    {
        size_t parent = s->codes[i].parent;
        bool descendant = false, inside_detached = false;
        for (unsigned d = 0; parent != SIZE_MAX && parent < s->count && d < 65; d++)
        {
            if (!s->print_work)
                return false;
            --s->print_work;
            if (s->codes[parent].detached)
            {
                inside_detached = true;
                break;
            }
            if (parent == index)
            {
                descendant = true;
                break;
            }
            parent = s->codes[parent].parent;
        }
        if (!descendant || inside_detached || s->codes[i].detached)
            continue;
        s->codes[i].published = 0;
        if (!xdc_writer_comment(w, "child definition: creation site unknown inside fallback")
            || !xdc_writer_comment(w, s->codes[i].result->qualified_name))
            return false;
        py_disassemble_source(w, s->file, &s->codes[i].view, &s->print_work);
    }
    return w->text.status == XXDECOMPILER_OK;
}
bool py_print_code(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    py_code *c = s->codes + index;
    size_t size = w->text.size;
    unsigned indent = w->indent;
    bool start = w->start;
    size_t previous_code = s->current_code;
    s->current_code = index;
    if (depth > 64)
        return false;
    size_t checkpoint = s->print_used;
    bool previous_root = s->root_printing;
    if (index == s->root) s->root_printing = true;
    if (c->state == 2 && !c->print_declined && (s->detached_depth ? py_detached_context(s, c) : py_open_span_site(s, c))
        && print_code_body(s, w, index, depth))
    {
        c->published = 2;
        s->root_printing = previous_root;
        s->current_code = previous_code;
        return true;
    }
    s->root_printing = previous_root;
    py_print_abort(s, index, checkpoint);
    py_reason(c->result, NULL, "source constant/expression/signature is not faithfully representable");
    if (index == s->root || w->text.status != XXDECOMPILER_OK)
    {
        s->current_code = previous_code;
        return false;
    }
    w->text.size = size;
    if (w->text.data)
        w->text.data[size] = 0;
    w->indent = indent;
    w->start = start;
    bool ok = py_print_fallback(s, w, index, false);
    s->current_code = previous_code;
    return ok;
}
/* Print only a recovered body. Unlike py_print_code this never emits a
 * fallback stub, so a detached definition is published only when its whole
 * body is structured. */
bool py_print_body(py_source *s, xdc_writer *w, size_t index, unsigned depth)
{
    py_code *c = s->codes + index;
    size_t previous_code = s->current_code;
    bool ok;
    if (c->state != 2 || depth > 64)
        return false;
    s->current_code = index;
    ok = print_code_body(s, w, index, depth);
    s->current_code = previous_code;
    if (ok)
        c->published = 2;
    return ok;
}
