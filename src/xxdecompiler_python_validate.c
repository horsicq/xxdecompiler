/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_input.h"
#include <stdio.h>
#include <string.h>
xxdecompiler_status xdc_python_validate(const xxbyte_python_file *file, xxbyte_python_object object, xxdecompiler_unit_code_result *entry)
{
    xxbyte_python_validation_diagnostic d;
    xxbyte_python_validation_status s = xxbyte_python_validate_object_code(file, object, NULL, &d);
    if (s == XXBYTE_PYTHON_VALID)
        return XXDECOMPILER_OK;
    snprintf(entry->reason, sizeof(entry->reason), "validation %u, field %u: %s", (unsigned)s, (unsigned)d.field, d.message);
    entry->offset = d.offset;
    if (d.field == XXBYTE_PYTHON_CODE_BYTES)
    {
        xxbyte_python_code_view v;
        xxbyte_instruction insn;
        if (xxbyte_python_object_code_view(file, object, &v) == XXBYTE_STATUS_OK && d.offset < v.metadata.code_size &&
            xxbyte_decode(XXBYTE_FAMILY_PYTHON, v.mode, v.code + d.offset, v.metadata.code_size - d.offset, d.offset, &insn) ==
                XXBYTE_STATUS_OK)
            snprintf(entry->opcode, sizeof(entry->opcode), "%s", insn.mnemonic);
        else
            snprintf(entry->opcode, sizeof(entry->opcode), "byte 0x%02x",
                     xxbyte_python_object_code_view(file, object, &v) == XXBYTE_STATUS_OK && d.offset < v.metadata.code_size
                         ? v.code[d.offset]
                         : 0);
    }
    return s == XXBYTE_PYTHON_LIMIT       ? XXDECOMPILER_LIMIT_REACHED
           : s == XXBYTE_PYTHON_NO_MEMORY ? XXDECOMPILER_OUT_OF_MEMORY
                                          : XXDECOMPILER_INVALID_IMAGE;
}
