# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
opaque_seed = 1.5 + 2.25
if enabled:
    def sibling(value):
        return value + 1
else:
    def sibling(value):
        return value * 2
