# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def expressions(a, i, j, k, f, va, kw):
    mapping = {key(): value()}
    result = f(a, named=1, *va, **kw)
    results = (f(a), f(a, named=1), f(a, *va), f(a, **kw), f(a, *va, **kw))
    slices = a[:], a[i:], a[:j], a[i:j], a[::k]
    a[:] = result
    a[i:] = result
    a[:j] = result
    a[i:j] = result
    del a[:]
    del a[i:]
    del a[:j]
    del a[i:j]
    a[:] += result
    a[i:] += result
    a[:j] += result
    a[i:j] += result
    a[::k] += result
    a /= result
    return mapping, results, slices
import package.part as alias
from . import sibling
from ..parent import member as renamed
