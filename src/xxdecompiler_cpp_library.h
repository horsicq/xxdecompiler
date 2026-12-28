/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_CPP_LIBRARY_H
#define XXDECOMPILER_CPP_LIBRARY_H
#include "xxdecompiler_cpp_lift.h"

/* Classes of the C++ standard library. One is named only where the program
 * proves it: by a mangled name, by run-time type information, or by the
 * library's own error behind the library's own condition. What merely looks
 * like one is never named. */

/* The class a parameter's or a member function's name states; NULL: none this
 * library knows the layout of. */
cpp_class_use *cpp_library_named(cpp_lifter *l, const char *full, const char *brief);
/* Before anything else: what each variable of the text is set to. */
void cpp_library_start(cpp_lifter *l);
/* Gives variables that provably point to such an object their class. */
void cpp_library_prove(cpp_lifter *l);
/* The field at an offset, for an access of this type; NULL: none that fits. */
cpp_field *cpp_library_field(const cpp_class_use *use, int64_t offset, const cpp_type *type);
/* The field an integer read of its low part may name instead. */
cpp_field *cpp_library_wider(const cpp_class_use *use, int64_t offset, const cpp_type *type);
/* The operation of the library a statement of the C text carries out, as a comment, or NULL. */
const char *cpp_library_remark(cpp_lifter *l, const cpp_node *statement);
#endif
