/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_INPUT_H
#define XDC_PYTHON_INPUT_H
#include "xxdecompiler_internal.h"
#include <xxbyte/xxbyte_python.h>
const xxbyte_python_file *xdc_python_reader(const void *);
xxbyte_python_object xdc_python_method_object(const void *, size_t);
const xxdecompiler_method *xdc_python_method(const void *, size_t);
size_t xdc_python_unit_count(const void *);
xxdecompiler_status xdc_python_get_unit(const void *, size_t, xxdecompiler_unit_info *);
xxdecompiler_status xdc_python_decompile_unit(const void *, size_t, const xxdecompiler_unit_options *, xxdecompiler_unit_result *);
xxdecompiler_status xdc_python_decompile_code(const void *, size_t, const xxdecompiler_unit_options *, xxdecompiler_unit_result *);
xxdecompiler_status xdc_python_present_unit(const void *, size_t, const xxdecompiler_unit_options *, const xxdecompiler_python_presentation *, xxdecompiler_unit_result *);
xxdecompiler_status xdc_python_validate(const xxbyte_python_file *, xxbyte_python_object, xxdecompiler_unit_code_result *);
xxdecompiler_status xdc_python_literal_limit(const xxbyte_python_file *, size_t, bool *);
const xxdecompiler_python_presentation *xdc_python_presentation(const void *);
bool xdc_python_module_root(const void *);
struct xdc_writer;
xxdecompiler_status xdc_python_line_comments(const void *, struct xdc_writer *, size_t *);
#endif
