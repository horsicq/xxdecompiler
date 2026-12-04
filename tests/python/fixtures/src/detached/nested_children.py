# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# A fallen-back module body whose detached child itself contains a nested
# definition. The nested grandchild is handled as an ordinary child of the
# structured detached parent, so both are printed and verified.
try:
    import _missing_optional_backend
except ImportError:
    pass
else:
    pass


def outer(a):
    def inner(b):
        return b + a

    return inner
