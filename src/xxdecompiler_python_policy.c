/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler.h>
#if XXDECOMPILER_ENABLE_PYTHON
#include <xxbyte/xxbyte_python.h>
#endif
const char *xxdecompiler_python_input_diagnostic(const uint8_t *bytes, size_t size)
{
#if XXDECOMPILER_ENABLE_PYTHON
    xxbyte_python_dialect dialect = xxbyte_python_dialect_from_header(bytes, size);
    uint16_t magic;
    uint32_t mode;
    if (dialect == XXBYTE_PYTHON_DIALECT_PYTHON1)
        return "unsupported Python 1.x dialect: structured units accept CPython 2.7 and 3.0 to 3.14";
    if (dialect == XXBYTE_PYTHON_DIALECT_PYPY)
        return "unsupported Python dialect: PyPy bytecode is outside the CPython unit policy";
    if (!bytes || size < 4 || bytes[2] != '\r' || bytes[3] != '\n') return NULL;
    magic = (uint16_t)((uint16_t)bytes[0] | (uint16_t)bytes[1] << 8);
    mode = xxbyte_python_mode_from_magic(magic);
    if (dialect == XXBYTE_PYTHON_DIALECT_UNKNOWN)
        return "unsupported Python magic/dialect. The file may be from a newer Python version. "
               "Supported versions are CPython 2.7 and 3.0 to 3.14";
    if (mode != XXBYTE_PYTHON_MODE(2, 7) && (mode < XXBYTE_PYTHON_MODE(3, 0) || mode > XXBYTE_PYTHON_MODE(3, 14)))
        return "unsupported Python release: supported unit releases are CPython 2.7 and 3.0 to 3.14";
    if ((mode == XXBYTE_PYTHON_MODE(3, 0) && magic < 3130) || (mode == XXBYTE_PYTHON_MODE(3, 1) && magic < 3150) ||
        (mode == XXBYTE_PYTHON_MODE(3, 2) && magic != 3180) || (mode == XXBYTE_PYTHON_MODE(3, 3) && magic != 3230) || (mode == XXBYTE_PYTHON_MODE(3, 4) && magic != 3310) ||
        (mode == XXBYTE_PYTHON_MODE(3, 5) && magic < 3350) || (mode == XXBYTE_PYTHON_MODE(3, 8) && magic < 3410) || (mode == XXBYTE_PYTHON_MODE(3, 11) && magic < 3495))
        return "unsupported CPython development magic: its code-object layout is outside the supported release row";
#else
    (void)bytes;
    (void)size;
#endif
    return NULL;
}
