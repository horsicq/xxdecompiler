/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_cpp_lift.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TEXT_LIMIT = 16 * 1024 * 1024, ARENA_LIMIT = 256 * 1024 * 1024 };
/* C++ in full; the C function with C++ in it; C that a C++ compiler takes. */
enum { WHOLE, FREE_FORM, PLAIN, FORMS };

static bool attempt(cpp_lifter *l, uint64_t address, const char *c_text, int form, const char *reason, xdc_buffer *out)
{
    cpp_function first, second;
    l->address = address;
    l->plain = form == PLAIN;
    l->free_form = form != WHOLE;
    /* The first pass only finds out what the classes look like; the second
     * writes with that settled, so that a declaration never changes behind a use. */
    if (!l->plain) {
        if (!cpp_read(&first, l->arena, c_text, l->pointer)) return cpp_give_up(l, "%s", first.problem);
        l->f = &first;
        if (!cpp_put_tries(l)) return false;
        if (!cpp_lift(l)) return false;
        cpp_settle_fields(l);
        l->frozen = true;
    }
    if (!cpp_read(&second, l->arena, c_text, l->pointer)) return cpp_give_up(l, "%s", second.problem);
    l->f = &second;
    if (!cpp_put_tries(l)) return false;
    if (!cpp_lift(l)) return false;
    if (form == PLAIN && reason && *reason) cpp_say(l, "Written as C: %s.", reason);
    if (!cpp_print(l, out)) return cpp_give_up(l, "it could not be printed");
    return true;
}
xxdecompiler_status xxdecompiler_cpp_text(const xxdecompiler_cpp_program *program, uint64_t address, const char *c_text, char **text, char *message, size_t message_size)
{
    char reason[200] = "";
    if (message && message_size) *message = 0;
    if (!text) return XXDECOMPILER_INVALID_ARGUMENT;
    *text = NULL;
    if (!program || !c_text || (program->pointer_size != 4 && program->pointer_size != 8)) return XXDECOMPILER_INVALID_ARGUMENT;
    xxdecompiler_status status = XXDECOMPILER_UNSUPPORTED;
    for (int form = WHOLE; form < FORMS; ++form) {
        xdc_arena arena;
        cpp_lifter l = {0};
        xdc_buffer out;
        xdc_arena_init(&arena, ARENA_LIMIT);
        xdc_buffer_init(&out, TEXT_LIMIT);
        l.p = program;
        l.arena = &arena;
        l.pointer = program->pointer_size;
        const bool good = attempt(&l, address, c_text, form, reason, &out) && out.data;
        if (good) *text = out.data, out.data = NULL, out.size = out.capacity = 0;
        else if (l.reason[0]) snprintf(reason, sizeof(reason), "%s", l.reason);
        xdc_buffer_free(&out);
        xdc_arena_free(&arena);
        if (good) {
            status = XXDECOMPILER_OK;
            break;
        }
    }
    if (status != XXDECOMPILER_OK && message && message_size) snprintf(message, message_size, "no C++ text: %s", reason[0] ? reason : "the C text is not understood");
    return status;
}
xxdecompiler_status xxdecompiler_cpp_classes_text(const xxdecompiler_cpp_program *program, char **text, char *message, size_t message_size)
{
    if (message && message_size) *message = 0;
    if (!text) return XXDECOMPILER_INVALID_ARGUMENT;
    *text = NULL;
    if (!program || (program->pointer_size != 4 && program->pointer_size != 8)) return XXDECOMPILER_INVALID_ARGUMENT;
    xdc_arena arena;
    cpp_lifter l = {0};
    cpp_function none = {0};
    xdc_buffer out;
    xdc_arena_init(&arena, ARENA_LIMIT);
    xdc_buffer_init(&out, TEXT_LIMIT);
    l.p = program;
    l.arena = &arena;
    l.pointer = none.pointer = program->pointer_size;
    none.arena = &arena;
    l.f = &none;
    bool good = xdc_append(&out, "#include <stdint.h>\n#include <stddef.h>\n\n");
    /* A base ends where the next part of any object starts: all of them say so first. */
    for (size_t k = 0; good && k < program->class_count; ++k) {
        cpp_class_use *use = cpp_use_class(&l, k);
        if (!use) good = false;
        else use->complete = cpp_whole(&l, use);
    }
    if (good) {
        cpp_learn_members(&l);
        cpp_measure(&l);
    }
    for (cpp_class_use *use = l.uses; use; use = use->next) use->complete = false;
    for (size_t k = 0; good && k < program->class_count; ++k) {
        cpp_class_use *use = cpp_use_class(&l, k);
        if (!use) good = false;
        else if (!cpp_whole(&l, use)) good = xdc_printf(&out, "/* %s: invalid or overly deep class hierarchy. */\n", use->stated ? use->stated : use->name);
        else {
            use->complete = true;
            cpp_class_size(&l, k);
            const size_t before = out.size;
            l.failed = false;
            if (!cpp_print_classes(&l, &out)) {
                if (!l.failed || out.status != XXDECOMPILER_OK) good = false;
                else {
                    out.size = before;
                    if (out.data) out.data[before] = 0;
                    use->complete = false;
                    good = xdc_printf(&out, "/* %s: %s. */\n", use->stated ? use->stated : use->name, l.reason);
                }
            }
        }
    }
    good = good && arena.status == XXDECOMPILER_OK;
    if (good) *text = out.data, out.data = NULL, out.size = out.capacity = 0;
    else if (message && message_size) snprintf(message, message_size, "the classes could not be written");
    xdc_buffer_free(&out);
    xdc_arena_free(&arena);
    return good ? XXDECOMPILER_OK : XXDECOMPILER_OUT_OF_MEMORY;
}
void xxdecompiler_cpp_text_free(char *text) { free(text); }
