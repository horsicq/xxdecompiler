# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()

@decorate(factory)
def detached(value: Value = seed):
    return value + 1

class Parent:
    def method(self, value=seed):
        return value + 2
