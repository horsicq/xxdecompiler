/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Keep complete 128-bit values for packed integer leaf expressions. A dynamic
 * PSHUFB selector can read either half of the source for every output byte.
 * The SSSE3 intrinsic states both the low-nibble indexing and high-bit zeroing. */
#include <xxdecompiler/xxdecompiler_source.h>
#include "xxdecompiler_internal.h"
#include "xxdecompiler_pseudoc_x64.h"
#include "xxdecompiler_pseudoc_x86_callee.h"
#include <stdlib.h>

enum { VECTOR_INPUTS = 8, VECTOR_STEPS = 64 };
/* Value numbers 1..8 are incoming arguments. Memory operands produce
 * distinct load values, in instruction order. Register copies share a value. */
typedef struct vector_value {
    const char *intrinsic;
    unsigned left, right;
    bool used;
} vector_value;
typedef struct vector_body {
    vector_value value[VECTOR_INPUTS + VECTOR_STEPS * 2 + 1];
    unsigned xmm[16], last;
    unsigned pointers, vectors;
    unsigned store;
    bool windows, shuffle, aes, aligned_store;
} vector_body;
static const unsigned win64[] = {1, 2, 8, 9}, sysv[] = {7, 6, 2, 1, 8, 9};
static unsigned vector_pointer(vector_body *b, const cdisasm_opcode *p)
{
    if (p->type != CDISASM_OPERAND_MEMORY || p->size != 16 || p->index_reg || p->segment_reg || p->imm) return 0;
    const unsigned *arguments = b->windows ? win64 : sysv;
    for (unsigned i = 0; i < (b->windows ? 4u : 6u); i++) {
        if (p->base_reg != CDISASM_X86_REG_RAX + arguments[i]) continue;
        b->pointers |= 1u << i;
        return i + 1;
    }
    return 0;
}
static unsigned vector_input(vector_body *b, const cdisasm_opcode *p, bool aligned)
{
    if (p->size != 16) return 0;
    if (p->type == CDISASM_OPERAND_REGISTER && p->reg >= CDISASM_X86_REG_XMM0 && p->reg <= CDISASM_X86_REG_XMM15) {
        const unsigned reg = p->reg - CDISASM_X86_REG_XMM0;
        if (b->xmm[reg]) return b->xmm[reg];
        if (b->windows || reg >= VECTOR_INPUTS) return 0;
        b->vectors |= 1u << reg;
        return reg + 1;
    }
    unsigned pointer = vector_pointer(b, p);
    if (!pointer) return 0;
    b->value[++b->last] = (vector_value){aligned ? "_mm_load_si128" : "_mm_loadu_si128", pointer, 0, false};
    return b->last;
}
static bool vector_store(vector_body *b, const cdisasm_instruction *d)
{
    /* Only a final, complete write of the computed value. Do not move
     * an input read across a possibly aliasing output write. */
    const cdisasm_opcode *p = d->opcode;
    if (!b->aes || d->operand_count != 2 || p[1].type != CDISASM_OPERAND_REGISTER ||
        p[1].size != 16 || p[1].reg < CDISASM_X86_REG_XMM0 || p[1].reg > CDISASM_X86_REG_XMM15 ||
        b->xmm[p[1].reg - CDISASM_X86_REG_XMM0] != b->last) return false;
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVDQA: case CDISASM_X86_NAME_VMOVDQA:
        case CDISASM_X86_NAME_MOVAPS: case CDISASM_X86_NAME_VMOVAPS:
            b->aligned_store = true;
            break;
        case CDISASM_X86_NAME_MOVDQU: case CDISASM_X86_NAME_VMOVDQU:
        case CDISASM_X86_NAME_MOVUPS: case CDISASM_X86_NAME_VMOVUPS:
            break;
        default: return false;
    }
    b->store = vector_pointer(b, p);
    return b->store != 0;
}
static const char *vector_binary(unsigned op)
{
    switch (op) {
        case CDISASM_X86_NAME_AESENC: case CDISASM_X86_NAME_VAESENC: return "_mm_aesenc_si128";
        case CDISASM_X86_NAME_PSHUFB: case CDISASM_X86_NAME_VPSHUFB: return "_mm_shuffle_epi8";
        case CDISASM_X86_NAME_PADDB: case CDISASM_X86_NAME_VPADDB: return "_mm_add_epi8";
        case CDISASM_X86_NAME_PADDW: case CDISASM_X86_NAME_VPADDW: return "_mm_add_epi16";
        case CDISASM_X86_NAME_PADDD: case CDISASM_X86_NAME_VPADDD: return "_mm_add_epi32";
        case CDISASM_X86_NAME_PADDQ: case CDISASM_X86_NAME_VPADDQ: return "_mm_add_epi64";
        case CDISASM_X86_NAME_PSUBB: case CDISASM_X86_NAME_VPSUBB: return "_mm_sub_epi8";
        case CDISASM_X86_NAME_PSUBW: case CDISASM_X86_NAME_VPSUBW: return "_mm_sub_epi16";
        case CDISASM_X86_NAME_PSUBD: case CDISASM_X86_NAME_VPSUBD: return "_mm_sub_epi32";
        case CDISASM_X86_NAME_PSUBQ: case CDISASM_X86_NAME_VPSUBQ: return "_mm_sub_epi64";
        case CDISASM_X86_NAME_PAND: case CDISASM_X86_NAME_VPAND: return "_mm_and_si128";
        case CDISASM_X86_NAME_PANDN: case CDISASM_X86_NAME_VPANDN: return "_mm_andnot_si128";
        case CDISASM_X86_NAME_POR: case CDISASM_X86_NAME_VPOR: return "_mm_or_si128";
        case CDISASM_X86_NAME_PXOR: case CDISASM_X86_NAME_VPXOR: return "_mm_xor_si128";
        default: return NULL;
    }
}
static bool vector_step(vector_body *b, const cdisasm_instruction *d)
{
    const cdisasm_opcode *p = d->opcode;
    if (b->store) return false;
    if (d->operand_count == 2 && p->type == CDISASM_OPERAND_MEMORY) return vector_store(b, d);
    if (d->operand_count < 2 || p->type != CDISASM_OPERAND_REGISTER || p->reg < CDISASM_X86_REG_XMM0 || p->reg > CDISASM_X86_REG_XMM15 || p->size != 16) return false;
    const unsigned dst = p->reg - CDISASM_X86_REG_XMM0;
    if (b->windows && dst >= 6) return false; /* Nonvolatile. */
    switch (d->name_id) {
        case CDISASM_X86_NAME_MOVDQA: case CDISASM_X86_NAME_VMOVDQA:
        case CDISASM_X86_NAME_MOVAPS: case CDISASM_X86_NAME_VMOVAPS:
            return d->operand_count == 2 && (b->xmm[dst] = vector_input(b, p + 1, true)) != 0;
        case CDISASM_X86_NAME_MOVDQU: case CDISASM_X86_NAME_VMOVDQU:
        case CDISASM_X86_NAME_MOVUPS: case CDISASM_X86_NAME_VMOVUPS:
            return d->operand_count == 2 && (b->xmm[dst] = vector_input(b, p + 1, false)) != 0;
        default: break;
    }
    const char *op = vector_binary(d->name_id);
    if (!op || d->operand_count > 3) return false;
    const bool three = d->operand_count == 3;
    const cdisasm_opcode *a = p + three, *c = a + 1;
    if (a->type != CDISASM_OPERAND_REGISTER) return false;
    if ((d->name_id == CDISASM_X86_NAME_PXOR || d->name_id == CDISASM_X86_NAME_VPXOR) && c->type == CDISASM_OPERAND_REGISTER && a->reg == c->reg)
        b->value[++b->last] = (vector_value){"_mm_setzero_si128", 0, 0, false};
    else {
        const unsigned left = vector_input(b, a, false), right = vector_input(b, c, !three);
        if (!left || !right) return false;
        b->value[left].used = true;
        b->value[right].used = true;
        b->value[++b->last] = (vector_value){op, left, right, false};
    }
    b->xmm[dst] = b->last;
    if (d->name_id == CDISASM_X86_NAME_AESENC || d->name_id == CDISASM_X86_NAME_VAESENC) b->aes = true;
    if (d->name_id == CDISASM_X86_NAME_PSHUFB || d->name_id == CDISASM_X86_NAME_VPSHUFB) b->shuffle = true;
    return true;
}
static bool vector_expression(vector_body *b, const xxdecompiler_source_function *f, size_t limit)
{
    const xdc_x86_image image = {.code = f->code, .valid = f->code_valid, .size = f->code_size, .address = f->address, .mode = 64, .cache = f->code_cache};
    b->windows = f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    b->last = VECTOR_INPUTS;
    uint64_t address = f->address;
    for (size_t step = 0; step < limit && step < VECTOR_STEPS; ++step) {
        cdisasm_instruction d;
        const uint32_t length = xdc_x86_decode_at(&image, address, &d);
        if (!length || (d.opcode_flags & (CDISASM_PREFIX_EVEX | CDISASM_PREFIX_LOCK | CDISASM_PREFIX_ADDRESS_SIZE | CDISASM_PREFIX_SEGMENT))) return false;
        address += length;
        if (d.name_id == CDISASM_X86_NAME_NOP || d.name_id == CDISASM_X86_NAME_ENDBR64 || d.name_id == CDISASM_X86_NAME_VZEROUPPER) continue;
        if (d.name_id == CDISASM_X86_NAME_RET) {
            /* Mixed classes do not state an argument order. Nor may a
             * computation be silently dropped on the way to XMM0. */
            if (d.operand_count || (!b->shuffle && !b->aes) || (!b->store && b->xmm[0] != b->last) || (b->pointers && b->vectors)) return false;
            const unsigned mask = b->pointers | b->vectors;
            if (mask & (mask + 1)) return false;
            for (unsigned i = VECTOR_INPUTS + 1; i < b->last; ++i)
                if (!b->value[i].used) return false;
            return true;
        }
        if (!vector_step(b, &d)) return false;
    }
    return false;
}
static void vector_name(xdc_buffer *out, unsigned n)
{
    if (n <= VECTOR_INPUTS) xdc_printf(out, "param_%u", n);
    else xdc_printf(out, "vector_%u", n - VECTOR_INPUTS);
}
bool xdc_x64_vector_body(const xxdecompiler_source_function *f, const xxdecompiler_options *limits, xxdecompiler_result *r)
{
    if (!f->msvc_c || !f->infer_signature || f->cplusplus || f->x64_vectorcall || f->machine || f->raw_pcode || f->dialect != XXDECOMPILER_SOURCE_DISPLAY ||
        (f->abi != XXDECOMPILER_SOURCE_ABI_X64_WINDOWS && f->abi != XXDECOMPILER_SOURCE_ABI_X64_SYSV) || f->variadic || f->eh ||
        f->callee_count || f->indirect_call_count || f->dest_override_count || f->flow_override_count || f->call_argument_count ||
        f->value_binding_count || f->register_lock_count || f->union_facet_count || f->local_count || f->global_count || f->comment_count || f->label_count) return false;
    vector_body b = {0};
    const size_t limit = limits->max_instructions < limits->max_blocks ? limits->max_instructions : limits->max_blocks;
    if (!vector_expression(&b, f, limit)) return false;
    xxdecompiler_source_inferred_signature *proof = calloc(1, sizeof(*proof));
    char *name = xdc_identifier(f->name, XXDECOMPILER_C);
    if (!name || !proof) {
        free(proof);
        free(name);
        xdc_fail(r, XXDECOMPILER_OUT_OF_MEMORY, 0, "cannot allocate vector signature");
        return true;
    }
    proof->model = b.windows ? XXDECOMPILER_SOURCE_INFERENCE_WIN64_V1 : XXDECOMPILER_SOURCE_INFERENCE_SYSV_AMD64_V1;
    proof->return_type.kind = b.store ? XXDECOMPILER_TYPE_VOID : XXDECOMPILER_TYPE_M128I;
    xdc_buffer out;
    xdc_buffer_init(&out, limits->max_output_bytes);
    xdc_printf(&out, "#include <%s>\n\n%s %s(", b.aes ? "immintrin.h" : "tmmintrin.h", b.store ? "void" : "__m128i", name);
    free(name);
    for (unsigned mask = b.pointers | b.vectors; mask; mask >>= 1) {
        const unsigned i = (unsigned)proof->parameter_count++;
        xxdecompiler_source_inferred_parameter *param = proof->parameters + i;
        param->register_index = b.vectors ? XXDECOMPILER_SOURCE_X64_XMM0 + i : (b.windows ? win64 : sysv)[i];
        if (b.vectors) param->type.kind = XXDECOMPILER_TYPE_M128I;
        else param->type.is_pointer = true, param->type.pointee_kind = XXDECOMPILER_TYPE_M128I;
        xdc_printf(&out, "%s%sparam_%u", i ? ", " : "", b.vectors ? "__m128i " : b.store == i + 1 ? "__m128i *" : "const __m128i *", i + 1);
    }
    if (!proof->parameter_count) xdc_append(&out, "void");
    xdc_append(&out, ")\n{\n");
    for (unsigned i = VECTOR_INPUTS + 1; i <= b.last; ++i) {
        const vector_value *node = b.value + i;
        if (i == b.last && !b.store) xdc_append(&out, "    return ");
        else xdc_printf(&out, "    __m128i vector_%u = ", i - VECTOR_INPUTS);
        xdc_printf(&out, "%s(", node->intrinsic);
        if (node->left) vector_name(&out, node->left);
        if (node->right) {
            xdc_append(&out, ", ");
            vector_name(&out, node->right);
        }
        xdc_append(&out, ");\n");
    }
    if (b.store) xdc_printf(&out, "    %s(param_%u, vector_%u);\n",
                            b.aligned_store ? "_mm_store_si128" : "_mm_storeu_si128", b.store, b.last - VECTOR_INPUTS);
    xdc_append(&out, "}\n");
    if (out.status != XXDECOMPILER_OK) {
        xdc_fail(r, out.status, 0, "cannot emit vector source");
        free(proof);
        xdc_buffer_free(&out);
    } else {
        r->source_inferred_signature = proof;
        r->source = out.data;
        r->source_size = out.size;
    }
    return true;
}
