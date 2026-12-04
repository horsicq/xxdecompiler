# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(values):
    try:
        yield values
    except ValueError:
        yield [item + 1 for item in values]
