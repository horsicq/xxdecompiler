# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
class Bare:
    "Original old-style class fixture."
    value = 2

@decorate
class Sub(Base):
    def method(self, a=1):
        return a

def closed(a):
    class C(object):
        x = a
        def method(self):
            return a
    return C
