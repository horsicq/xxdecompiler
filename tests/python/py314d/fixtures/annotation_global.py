# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer():
    opaque_seed = 1.5 + 2.25
    def uses_global():
        return __annotate__
    def later(value: int):
        return value
    return later
