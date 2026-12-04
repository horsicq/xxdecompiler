# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def slices(a, i, j, step, value, key, item):
    a[:] = value
    a[i:] = value
    a[:j] = value
    a[i:j] = value
    del a[:]
    del a[i:]
    del a[:j]
    del a[i:j]
    a[i:j] += value
    a[::step] += value
    return a[:], a[i:], a[:j], a[i:j], a[i:j:step], {key(): item()}, {i, j}
