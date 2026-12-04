# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def acquire(value):
    if value:
        try:
            raise build_error(value)
        finally:
            cleanup(value)
    else:
        return other(value)
