# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer():
    captured = 1

    def directive_only():
        nonlocal captured

    def mixed(value):
        nonlocal captured
        return value + 1

    def middle():
        nonlocal captured

        def inner():
            nonlocal captured
        return inner

    return directive_only, mixed, middle
