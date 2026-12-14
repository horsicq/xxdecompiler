/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_LEGACY_HANDLERS_H
#define XDC_PYTHON_LEGACY_HANDLERS_H
#include "xxdecompiler_python_source.h"
bool py_legacy_handler_return(const xxbyte_python_code_view *, const py_norm *, uint32_t, const py_value *, size_t);
bool py_legacy_handler_dead_tail(py_source *, py_code *, const py_cfg *);
bool py_legacy_handler_terminal_try(const py_code *, uint32_t, uint32_t);
bool py_legacy_terminal_finally_try(const py_code *, uint32_t, uint32_t, uint32_t *);
bool py_legacy_handler_literal_protocol(py_source *, py_code *, uint32_t, xxbyte_python_object);
bool py_legacy_handler_tuple_stack(py_source *, py_code *, uint32_t, xxbyte_python_object);
bool py_legacy_handler_header_copy(py_source *, const py_code *, uint32_t);
bool py_legacy_handler_statements(py_source *, py_code *);
bool py_legacy_literal_handler_stacksize(const xxbyte_python_code_view *, const py_norm *, xdc_arena *);
bool py_legacy_literal_handler_modelled(const xxbyte_python_code_view *, const py_norm *);
bool py_legacy_dead_handler_epilogues(py_source *, py_code *, const py_cfg *);
bool py_legacy_finally_exit_epilogue(py_source *, const py_code *, const py_cfg *, uint32_t, uint32_t);
#endif
