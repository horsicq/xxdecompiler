# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
super = factory

with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


class Derived:
    def send(self, value):
        """Forward the value through the proven enclosing binding."""
        return super().send(value)


def safe(value):
    return value + 1
