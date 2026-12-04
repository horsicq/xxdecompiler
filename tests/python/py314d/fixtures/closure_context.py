# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(value):
    opaque_seed = 1.5 + 2.25
    def child(other):
        return value + other
    return child
