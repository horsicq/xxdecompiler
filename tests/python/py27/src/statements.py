# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def printing(a, b, stream):
    print
    print a, b
    print a, b,
    print >>stream
    print >>stream, a, b
    print >>stream, a, b,
def executing(script, globals_map, locals_map):
    exec script
    exec script in globals_map
    exec script in globals_map, locals_map
def converted(a, b):
    return `a`, a <> b, a / b
def raising0():
    raise
def raising1(E):
    raise E
def raising2(E, value):
    raise E, value
def raising3(E, value, traceback):
    raise E, value, traceback
