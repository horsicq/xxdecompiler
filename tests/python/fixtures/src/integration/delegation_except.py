# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def recover(values):
    try:
        yield from values
    except ValueError as error:
        yield str(error)
