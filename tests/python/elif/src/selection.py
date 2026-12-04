# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import annotations

@decorate(factory)
@outer
def real(value: Value = seed, /, optional=7, *, key: Key = setting) -> Result:
    if value:
        return optional
    return key

@decorate(factory)
class Derived(Base, metaclass=Meta):
    value = 4
    def method(self, value: Value = seed) -> Result:
        return value + self.value

def enclosing(value):
    captured = value
    @decorate(factory)
    def nested(key: Key = setting):
        return captured + key
    return nested

