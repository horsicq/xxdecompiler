# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
RETAINED = (1 << 64) + 1


def direct(value):
    (None or namespace.work)(value)


def local(value):
    "A retained anchor."
    ('A retained anchor.' and value.work)(value)


def computed(value):
    (None or factory(value).work)(value)
