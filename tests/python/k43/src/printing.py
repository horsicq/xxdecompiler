# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def statements(a, b, dest, source, namespace, local):
    print
    print a, b
    print a, b,
    print >>dest
    print >>dest, a, b
    print >>dest, a, b,
    exec source
    exec source in namespace
    exec source in namespace, local
    return `a`, a <> b
