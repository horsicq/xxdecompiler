# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
super = replacement
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


class Forward:
    def explicit(self, base, *args, **kwargs):
        return super(base, self).send(*args, **kwargs)

    def implicit(self, value):
        return super().send(value)


def safe(value):
    return value + 1
