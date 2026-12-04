# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def consume(values):
    try:
        for value in values:
            use(value)
    finally:
        cleanup(values)
