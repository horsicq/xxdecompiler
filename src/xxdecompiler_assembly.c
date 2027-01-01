/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* options.assembly_fallback: an x86 function the decompiler refuses, written as
 * a naked C function holding its instructions.
 *
 * The compiler decides the form. Microsoft C has an inline assembler for
 * x86-32 only, so a function of a Microsoft x86-32 ABI is an __asm block; every
 * other function is GNU assembly in Intel syntax (GCC, Clang and clang-cl),
 * guarded so that another compiler stops instead of skipping it.
 *
 * Branches inside the function go to labels, direct calls to names, and memory
 * addressed through RIP to DAT_ names, so none depends on where the code is
 * placed. An instruction with no certain spelling is written as its bytes.
 * An unread dispatch table prevents a complete, relocatable listing. */
#include "xxdecompiler_assembly.h"
#include "xxdecompiler_internal.h"
#include "xxdecompiler_call_arguments.h"
#include "xxdecompiler_eh.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if XXDECOMPILER_ENABLE_X86
#include <cdisasm/cdisasm.h>
#include <cdisasm/cdisasm_format.h>
#include <cdisasm/cdisasm_x86.h>

#define ASM_MAX_CODE (1u << 20)
#define ASM_TEXT 512u
enum { ASM_START = 1, ASM_BODY = 2, ASM_LABEL = 4 };

typedef struct asm_text {
    char *data;
    size_t size, capacity, limit;
    bool failed;
} asm_text;

typedef struct asm_names {
    uint64_t *values;
    size_t count, capacity;
} asm_names;

typedef struct asm_function {
    const xxdecompiler_source_function *f;
    cdisasm_mode mode;
    size_t size;
    uint8_t *marks;
    uint32_t *work;
    size_t work_count, instructions, limit;
    bool failed;
} asm_function;

static void asm_put(asm_text *t, const char *format, ...)
{
    va_list args;
    int needed;
    if (t->failed) return;
    va_start(args, format);
    needed = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (needed < 0 || (size_t)needed > t->limit - t->size) {
        t->failed = true;
        return;
    }
    if (t->size + (size_t)needed + 1 > t->capacity) {
        size_t capacity = t->capacity ? t->capacity : 4096;
        char *data;
        while (capacity < t->size + (size_t)needed + 1) capacity *= 2;
        data = (char *)realloc(t->data, capacity);
        if (!data) {
            t->failed = true;
            return;
        }
        t->data = data;
        t->capacity = capacity;
    }
    va_start(args, format);
    (void)vsnprintf(t->data + t->size, t->capacity - t->size, format, args);
    va_end(args);
    t->size += (size_t)needed;
}
static bool asm_note(asm_names *names, uint64_t value)
{
    size_t i;
    for (i = 0; i < names->count; ++i)
        if (names->values[i] == value) return true;
    if (names->count == names->capacity) {
        size_t capacity = names->capacity ? names->capacity * 2 : 32;
        uint64_t *values = (uint64_t *)realloc(names->values, capacity * sizeof(*values));
        if (!values) return false;
        names->values = values;
        names->capacity = capacity;
    }
    names->values[names->count++] = value;
    return true;
}

static uint32_t asm_decode(const asm_function *a, size_t at, cdisasm_x86_instruction *out)
{
    cdisasm_x86_decode_flags flags = CDISASM_X86_DECODE_FLAGS_ALL_INITIALIZER;
    size_t available = a->size - at, i;
    uint32_t length;
    if (available > 15) available = 15;
    for (i = 0; a->f->code_valid && i < available; ++i)
        if (!a->f->code_valid[at + i]) break;
    if (a->f->code_valid) available = i;
    if (!available) return 0;
    length = cdisasm_x86_decode(CDISASM_CPU_X86, a->mode, a->f->code + at, available, a->f->address + at, &flags, out);
    return length <= available ? length : 0;
}
static void asm_push(asm_function *a, uint64_t address)
{
    uint64_t at = address - a->f->address;
    if (address < a->f->address || at >= a->size) return; /* Leaves the function. */
    if (a->marks[at] & ASM_BODY) {
        a->failed = true; /* Into the middle of an instruction. */
        return;
    }
    if (!(a->marks[at] & (ASM_START | ASM_LABEL))) a->work[a->work_count++] = (uint32_t)at;
    a->marks[at] |= ASM_LABEL;
}
/* Decodes from at while control falls through. */
static void asm_follow(asm_function *a, size_t at)
{
    while (!a->failed) {
        cdisasm_x86_instruction x;
        uint32_t length, i;
        if (at >= a->size) {
            a->failed = true; /* Runs past the code it was given. */
            return;
        }
        if (a->marks[at] & ASM_START) return;
        length = asm_decode(a, at, &x);
        if (!length || ++a->instructions > a->limit) {
            a->failed = true;
            return;
        }
        for (i = 0; i < length; ++i)
            if ((a->marks[at + i] & (ASM_START | ASM_BODY)) || (i && (a->marks[at + i] & ASM_LABEL))) {
                a->failed = true; /* Overlapping instructions. */
                return;
            }
        a->marks[at] |= ASM_START;
        for (i = 1; i < length; ++i) a->marks[at + i] |= ASM_BODY;
        if (x.opcode_groups & CDISASM_GROUP_RELATIVE_BRANCH) {
            if (x.name_id != CDISASM_X86_NAME_CALL) asm_push(a, x.branch_target);
            if (x.name_id == CDISASM_X86_NAME_JMP) return;
        } else if (x.name_id == CDISASM_X86_NAME_JMP) {
            /* A fixed memory slot can be a tail call. For indexed and
             * register dispatch we have no labels for the possible targets.
             * Even a stated byte extent cannot relocate the table entries. */
            if (!x.operand_count || x.opcode[0].type != CDISASM_OPERAND_MEMORY || x.opcode[0].index_reg != CDISASM_X86_REG_NONE)
                a->failed = true;
            return;
        }
        if (x.name_id == CDISASM_X86_NAME_RET || x.name_id == CDISASM_X86_NAME_RETF || x.name_id == CDISASM_X86_NAME_IRET || x.name_id == CDISASM_X86_NAME_IRETD || x.name_id == CDISASM_X86_NAME_IRETQ || x.name_id == CDISASM_X86_NAME_UD2 ||
            x.name_id == CDISASM_X86_NAME_HLT || x.name_id == CDISASM_X86_NAME_INT3)
            return;
        /* __fastfail does not return. */
        if (x.name_id == CDISASM_X86_NAME_INT && x.operand_count && x.opcode[0].imm == 0x29) return;
        at += length;
        /* A call that does not return may be the last instruction. */
        if (x.name_id == CDISASM_X86_NAME_CALL && at >= a->size) return;
    }
}
/* A name both assemblers read as a symbol. */
static bool asm_symbol(const char *name)
{
    static const char *const reserved[] = {"and", "or", "xor", "not", "mod", "shl", "shr", "eq", "ne", "lt", "le", "gt", "ge", "offset", "ptr", "byte", "word", "dword", "qword", "near", "far", "short", "flat", "st", "type", "size", "length", "this"};
    static const char registers[] =
        " al ah bl bh cl ch dl dh ax bx cx dx si di sp bp eax ebx ecx edx esi edi esp ebp eip rax rbx rcx rdx rsi rdi rsp rbp rip sil dil spl bpl cs ds es fs gs ss ";
    char low[32];
    size_t i, n = name ? strlen(name) : 0;
    if (!n || n > 200 || isdigit((unsigned char)name[0])) return false;
    for (i = 0; i < n; ++i)
        if (!isalnum((unsigned char)name[i]) && name[i] != '_') return false;
    if (n + 3 > sizeof(low)) return true;
    low[0] = ' ';
    for (i = 0; i < n; ++i) low[i + 1] = (char)tolower((unsigned char)name[i]);
    low[n + 1] = ' ';
    low[n + 2] = 0;
    if (strstr(registers, low)) return false;
    low[n + 1] = 0;
    for (i = 0; i < sizeof(reserved) / sizeof(reserved[0]); ++i)
        if (!strcmp(low + 1, reserved[i])) return false;
    /* r8..r15 and their parts, xmm, ymm, zmm, mm, cr, dr, k, and mnemonics,
     * which only the Microsoft assembler refuses as names. */
    if (low[1] == 'r' && isdigit((unsigned char)low[2])) return false;
    for (i = 1; isalpha((unsigned char)low[i]); ++i) {
    }
    if (isdigit((unsigned char)low[i])) {
        char digit = low[i];
        low[i] = 0;
        if (!strcmp(low + 1, "xmm") || !strcmp(low + 1, "ymm") || !strcmp(low + 1, "zmm") || !strcmp(low + 1, "mm") || !strcmp(low + 1, "cr") || !strcmp(low + 1, "dr") ||
            !strcmp(low + 1, "k") || !strcmp(low + 1, "st"))
            return false;
        low[i] = digit;
    }
    return true;
}
static void asm_name(const xxdecompiler_source_function *f, uint64_t address, char *out, size_t size)
{
    size_t i;
    if (address == f->address && asm_symbol(f->name)) {
        snprintf(out, size, "%s", f->name);
        return;
    }
    for (i = 0; i < f->callee_count; ++i)
        if (f->callees[i].address == address && asm_symbol(f->callees[i].name)) {
            snprintf(out, size, "%s", f->callees[i].name);
            return;
        }
    snprintf(out, size, "FUN_%llx", (unsigned long long)address);
}
static bool asm_string_operation(const cdisasm_x86_instruction *x, const char *text)
{
    static const char *const names[] = {"movs", "stos", "lods", "scas", "cmps", "ins", "outs"};
    const char *p = text;
    size_t i;
    if (!strncmp(p, "rep", 3)) {
        p = strchr(p, ' ');
        if (!p) return false;
        ++p;
    }
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        size_t n = strlen(names[i]);
        if (!strncmp(p, names[i], n) && p[n] && strchr("bwdq", p[n]) && (p[n + 1] == ' ' || !p[n + 1])) break;
    }
    if (i == sizeof(names) / sizeof(names[0])) return false;
    for (i = 0; i < x->operand_count; ++i) /* movsd and cmpsd are SSE instructions too. */
        if (x->opcode[i].type == CDISASM_OPERAND_REGISTER && x->opcode[i].size > 8) return false;
    return true;
}
/* The instruction as the assembler reads it. False: write the bytes. */
typedef struct asm_data {
    asm_names addresses;
    const xxdecompiler_options *options;
    const char *names[64];
    size_t sizes[64];
} asm_data;

/* Keep the spelling used by the RIP operand and its declaration identical. */
static const char *asm_data_name(const xxdecompiler_source_function *f, asm_data *data, uint64_t address)
{
    size_t i = 0;
    while (i < data->addresses.count && data->addresses.values[i] != address) ++i;
    if (i >= 64) return NULL;
    if (i < data->addresses.count) return data->names[i];
    const char *name = NULL;
    for (size_t j = 0; j < f->global_count; ++j)
        if (f->globals[j].address == address) name = f->globals[j].name;
    if (!name && data->options->global_name)
        name = data->options->global_name(data->options->variable_user, address, data->sizes + i);
    if (!asm_symbol(name) || !strncmp(name, "DAT_", 4) || !strncmp(name, "FUN_", 4) || (f->name && !strcmp(f->name, name))) return NULL;
    for (size_t j = 0; j < f->callee_count; ++j)
        if (f->callees[j].name && !strcmp(f->callees[j].name, name)) return NULL;
    for (size_t j = 0; j < f->global_count; ++j)
        if (f->globals[j].address != address && f->globals[j].name && !strcmp(f->globals[j].name, name)) return NULL;
    for (size_t j = 0; j < i; ++j)
        if (data->names[j] && !strcmp(data->names[j], name)) return NULL;
    char *safe = xdc_identifier(name, XXDECOMPILER_C);
    if (safe && !strcmp(safe, name)) data->names[i] = name;
    free(safe);
    return data->names[i];
}
static bool asm_spell(const asm_function *a, const cdisasm_x86_instruction *x, bool microsoft, char *out, size_t size, asm_names *calls, asm_data *data, asm_names *stubs)
{
    char text[ASM_TEXT], name[256];
    char *at;
    unsigned i;
    if (!cdisasm_x86_format(x, CDISASM_FORMAT_SYNTAX_INTEL, text, sizeof(text))) return false;
    if (x->opcode_groups & CDISASM_GROUP_RELATIVE_BRANCH) {
        uint64_t to = x->branch_target - a->f->address;
        at = strrchr(text, ' ');
        if (!at) return false;
        *at = 0;
        if (x->name_id != CDISASM_X86_NAME_CALL && x->branch_target >= a->f->address && to < a->size && (a->marks[to] & ASM_START))
            snprintf(out, size, microsoft ? "%s L_%llx" : "%s .L_%llx", text, (unsigned long long)x->branch_target);
        else {
            if (!asm_note(calls, x->branch_target)) return false;
            asm_name(a->f, x->branch_target, name, sizeof(name));
            if (x->name_id == CDISASM_X86_NAME_CALL || x->name_id == CDISASM_X86_NAME_JMP) snprintf(out, size, "%s %s", text, name);
            else {
                /* A conditional branch out of the function goes by way of a
                 * jump of this function's own. */
                if (!asm_note(stubs, x->branch_target)) return false;
                snprintf(out, size, microsoft ? "%s X_%llx_%llx" : "%s .LX_%llx_%llx", text, (unsigned long long)a->f->address, (unsigned long long)x->branch_target);
            }
        }
        return true;
    }
    /* A long nop is padding, and Microsoft's assembler has no spelling of it. */
    if (!strncmp(text, "nop ", 4)) return false;
    /* Saved x87 and SSE state ("m108byte ptr") has no operand size to name. */
    if (strstr(text, "byte ptr") && strstr(text, " m")) {
        const char *size_name = strstr(text, " m");
        if (size_name[2] >= '0' && size_name[2] <= '9') return false;
    }
    /* MS inline assembly only accepts the implied base ten. Other
     * bases and the undocumented SALC must retain their exact bytes. */
    if (microsoft && x->name_id == CDISASM_X86_NAME_SALC) return false;
    if (microsoft && (x->name_id == CDISASM_X86_NAME_AAM || x->name_id == CDISASM_X86_NAME_AAD)) {
        if (x->operand_count != 1 || x->opcode[0].type != CDISASM_OPERAND_IMMEDIATE || x->opcode[0].imm != 10) return false;
        snprintf(out, size, "%s", x->name_id == CDISASM_X86_NAME_AAM ? "aam" : "aad");
        return true;
    }
    if (microsoft && !strcmp(text, "int3")) {
        snprintf(out, size, "int 3");
        return true;
    }
    if (asm_string_operation(x, text)) {
        /* The operands are implied, unless a prefix changes them. */
        if (x->opcode_flags & (CDISASM_PREFIX_SEGMENT | CDISASM_PREFIX_ADDRESS_SIZE)) return false;
        at = !strncmp(text, "rep", 3) ? strchr(strchr(text, ' ') + 1, ' ') : strchr(text, ' ');
        if (at) *at = 0;
        snprintf(out, size, "%s", text);
        return true;
    }
    for (i = 0; i < x->operand_count && i < CDISASM_MAX_OPERANDS; ++i) {
        const cdisasm_opcode *o = x->opcode + i;
        char *open, *close;
        if (o->type != CDISASM_OPERAND_MEMORY) continue;
        open = strchr(text, '[');
        if (!open || !(close = strchr(open, ']'))) return false;
        if (o->base_reg == CDISASM_X86_REG_RIP) {
            char tail[ASM_TEXT];
            if (!(o->flags & CDISASM_OPERAND_FLAG_HAS_ADDRESS)) return false;
            const char *symbol = asm_data_name(a->f, data, o->address);
            if (!asm_note(&data->addresses, o->address)) return false;
            snprintf(tail, sizeof(tail), "%s", close + 1);
            *open = 0;
            const int length = symbol ? snprintf(out, size, "%s%s[rip]%s", text, symbol, tail)
                                      : snprintf(out, size, "%sDAT_%llx[rip]%s", text, (unsigned long long)o->address, tail);
            return length >= 0 && (size_t)length < size;
        }
        if (o->base_reg == CDISASM_X86_REG_NONE && o->index_reg == CDISASM_X86_REG_NONE) {
            /* Without a segment both assemblers may read a number. */
            if (open == text || open[-1] != ':') {
                char tail[ASM_TEXT];
                snprintf(tail, sizeof(tail), "%s", open);
                *open = 0;
                const int length = snprintf(out, size, "%sds:%s", text, tail);
                return length >= 0 && (size_t)length < size;
            }
        }
        break;
    }
    if (text[0] == 'f') {
        /* x87 registers are st(0)..st(7). */
        size_t used = 0;
        for (at = text; *at && used + 5 < size; ++at) {
            if (at > text && at[-1] == ' ' && at[0] == 's' && at[1] == 't' && at[2] >= '0' && at[2] <= '7' && (!at[3] || at[3] == ',')) {
                used += (size_t)snprintf(out + used, size - used, "st(%c)", at[2]);
                at += 2;
            } else out[used++] = *at;
        }
        out[used] = 0;
        return true;
    }
    snprintf(out, size, "%s", text);
    return true;
}
static void asm_comment(asm_text *t, const char *text)
{
    for (; text && *text; ++text) {
        unsigned char c = (unsigned char)*text;
        asm_put(t, "%c", c < 32 || c > 126 ? '?' : (c == '/' && text[1] == '*') || (c == '*' && text[1] == '/') ? ' ' : c);
    }
}

static bool asm_build(const xxdecompiler_source_function *f, const xxdecompiler_options *options, const xxdecompiler_result *reason, asm_text *out)
{
    const xxdecompiler_options limits = xdc_options(options);
    const bool x64 = f->mode == XXDECOMPILER_X86_64;
    const bool microsoft = !x64 && f->abi != XXDECOMPILER_SOURCE_ABI_X86_CDECL;
    asm_function a = {0};
    asm_names calls = {0}, stubs = {0};
    asm_data data = {.options = &limits};
    asm_text body = {0};
    char name[256];
    size_t at, i;
    bool ok = false;
    a.f = f;
    a.mode = x64 ? CDISASM_MODE_64 : CDISASM_MODE_32;
    a.size = f->code_size < ASM_MAX_CODE ? f->code_size : ASM_MAX_CODE;
    a.limit = limits.max_instructions;
    a.marks = (uint8_t *)calloc(a.size, 1);
    a.work = (uint32_t *)malloc(a.size * sizeof(*a.work));
    out->limit = body.limit = limits.max_output_bytes;
    if (!a.marks || !a.work) goto done;
    a.work[a.work_count++] = 0;
    while (a.work_count && !a.failed) asm_follow(&a, a.work[--a.work_count]);
    if (a.failed || !(a.marks[0] & ASM_START)) goto done;
    for (at = 0; at < a.size; ++at) {
        cdisasm_x86_instruction x;
        char text[ASM_TEXT + 300];
        uint32_t length, k;
        bool spelled;
        const unsigned long long address = (unsigned long long)(f->address + at);
        if (!(a.marks[at] & ASM_START)) continue;
        if (a.marks[at] & ASM_LABEL) asm_put(&body, microsoft ? "    L_%llx:\n" : "        \".L_%llx:\\n\"\n", address);
        length = asm_decode(&a, at, &x);
        if (!length) goto done;
        spelled = asm_spell(&a, &x, microsoft, text, sizeof(text), &calls, &data, &stubs);
        /* The bytes of a relative branch or a RIP address mean something
         * else anywhere but here. */
        if (!spelled) {
            if (x.opcode_groups & CDISASM_GROUP_RELATIVE_BRANCH) goto done;
            for (k = 0; k < x.operand_count && k < CDISASM_MAX_OPERANDS; ++k)
                if (x.opcode[k].type == CDISASM_OPERAND_MEMORY && x.opcode[k].base_reg == CDISASM_X86_REG_RIP) goto done;
        }
        if (spelled) asm_put(&body, microsoft ? "        %-48s /* %llx */\n" : "        \"    %s\\n\" /* %llx */\n", text, address);
        else if (microsoft) {
            for (k = 0; k < length; ++k) asm_put(&body, "        _emit 0x%02x%s", f->code[at + k], k + 1 < length ? "\n" : "");
            asm_put(&body, " /* %llx */\n", address);
        } else {
            asm_put(&body, "        \"    .byte ");
            for (k = 0; k < length; ++k) asm_put(&body, "%s0x%02x", k ? ", " : "", f->code[at + k]);
            asm_put(&body, "\\n\" /* %llx */\n", address);
        }
    }
    for (i = 0; i < stubs.count; ++i) {
        char callee[256];
        asm_name(f, stubs.values[i], callee, sizeof(callee));
        asm_put(&body, microsoft ? "    X_%llx_%llx:\n        jmp %s\n" : "        \".LX_%llx_%llx:\\n\"\n        \"    jmp %s\\n\"\n", (unsigned long long)f->address,
                (unsigned long long)stubs.values[i], callee);
    }
    asm_name(f, f->address, name, sizeof(name));
    asm_put(out, "/* Not decompiled: ");
    /* The assembler may need a different spelling or the raw bytes.
     * Refer to the instruction by its listing address here. The original
     * diagnostic, including the decoder's spelling, stays on the result. */
    const size_t message = strlen(reason->diagnostic), opcode = strlen(reason->detail.opcode);
    if (reason->detail.has_instruction && reason->detail.has_opcode && opcode && message > opcode && reason->diagnostic[message - opcode - 1] == ' ' &&
        !strcmp(reason->detail.category, "unsupported-semantics") && !strcmp(reason->diagnostic + message - opcode, reason->detail.opcode))
        asm_put(out, "unsupported instruction at 0x%llx", (unsigned long long)reason->detail.instruction_address);
    else asm_comment(out, reason->diagnostic[0] ? reason->diagnostic : xxdecompiler_status_string(reason->status));
    asm_put(out, ".\n * The function follows as inline assembly.");
    asm_put(out, " */\n");
    if (!microsoft) asm_put(out, "#if defined(__GNUC__) || defined(__clang__)\n");
    for (i = 0; i < calls.count; ++i) {
        char callee[256];
        if (calls.values[i] == f->address) continue;
        asm_name(f, calls.values[i], callee, sizeof(callee));
        asm_put(out, "extern void %s(void);\n", callee);
    }
    if (data.addresses.count) asm_put(out, "/* Data referenced by RIP-relative operands: */\n");
    for (i = 0; i < data.addresses.count; ++i) {
        if (i >= 64 || !data.names[i]) asm_put(out, "extern unsigned char DAT_%llx[];\n", (unsigned long long)data.addresses.values[i]);
        else if (data.sizes[i]) asm_put(out, "extern unsigned char %s[%zu];\n", data.names[i], data.sizes[i]);
        else asm_put(out, "extern unsigned char %s[];\n", data.names[i]);
    }
    if (microsoft) asm_put(out, "__declspec(naked) void %s(void)\n{\n    __asm {\n", name);
    else asm_put(out, "__attribute__((naked)) void %s(void)\n{\n    __asm__(\n        \".intel_syntax noprefix\\n\"\n", name);
    if (body.failed) goto done;
    asm_put(out, "%s", body.data ? body.data : "");
    asm_put(out, microsoft ? "    }\n}\n" : "        \".att_syntax prefix\\n\");\n}\n#else\n#error \"%s needs a compiler with GNU inline assembly (GCC, Clang or clang-cl)\"\n#endif\n", name);
    ok = !out->failed;
done:
    free(body.data);
    free(calls.values);
    free(data.addresses.values);
    free(stubs.values);
    free(a.marks);
    free(a.work);
    if (!ok) {
        free(out->data);
        memset(out, 0, sizeof(*out));
    }
    return ok;
}
#endif

/* Says in the text itself that it is not all of the function. */
static xxdecompiler_status mark_partial(const xxdecompiler_eh_function *eh, xxdecompiler_result *result)
{
    char *note = xdc_eh_note(eh), *whole;
    const size_t size = note ? strlen(note) : 0;
    whole = note ? (char *)malloc(size + result->source_size + 1) : NULL;
    if (!whole) {
        free(note);
        xxdecompiler_result_free(result);
        return result->status = XXDECOMPILER_OUT_OF_MEMORY;
    }
    memcpy(whole, note, size);
    memcpy(whole + size, result->source, result->source_size);
    whole[size + result->source_size] = 0;
    free(note);
    free(result->source);
    result->source = whole;
    result->source_size += size;
    result->source_is_partial = true;
    return result->status;
}

xxdecompiler_status xxdecompiler_decompile_source_function(const xxdecompiler_source_function *function, const xxdecompiler_options *options, xxdecompiler_result *result)
{
    xxdecompiler_status status;
    if (result && function && function->left_out) {
        memset(result, 0, sizeof(*result));
        result->status = status = XXDECOMPILER_UNSUPPORTED;
        snprintf(result->diagnostic, sizeof(result->diagnostic), "%s", function->left_out);
    } else if (result && function && function->msvc_c && function->eh && function->eh->what != XXDECOMPILER_EH_NOTHING) {
        if (function->eh->what == XXDECOMPILER_EH_PARTIAL) status = xdc_decompile_with_prototypes(function, options, result); /* Its normal path. */
        else {
            memset(result, 0, sizeof(*result));
            result->status = status = XXDECOMPILER_UNSUPPORTED;
            xdc_eh_reason(function->eh, result->diagnostic, sizeof(result->diagnostic));
        }
    } else status = xdc_decompile_with_prototypes(function, options, result);
#if XXDECOMPILER_ENABLE_X86
    if (result && function && options && options->assembly_fallback && options->syntax != XXDECOMPILER_SYNTAX_RAW_PCODE &&
        (status == XXDECOMPILER_UNSUPPORTED || status == XXDECOMPILER_LIMIT_REACHED || status == XXDECOMPILER_INVALID_IMAGE) && function->code && function->code_size &&
        function->family == XXDECOMPILER_FAMILY_X86 && (function->mode == XXDECOMPILER_X86_32 || function->mode == XXDECOMPILER_X86_64)) {
        asm_text text = {0};
        if (asm_build(function, options, result, &text)) {
            free(result->source);
            result->source = text.data;
            result->source_size = text.size;
            result->source_is_assembly = true;
            result->status = status = XXDECOMPILER_OK;
        }
    }
#endif
    if (status == XXDECOMPILER_OK && function->msvc_c && function->eh && function->eh->what == XXDECOMPILER_EH_PARTIAL && result->source && options->syntax != XXDECOMPILER_SYNTAX_RAW_PCODE) status = mark_partial(function->eh, result);
    return status;
}
