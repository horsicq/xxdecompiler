# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(kind):
    retained = (1 << 64) + 1

    def first(value: kind) -> kind:
        return value

    def second(value: kind = None) -> kind:
        return kind(value)

    def last(value):
        return value

    return first, second, last
