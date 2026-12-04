# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# A class whose body falls back on every release (a try/except/else the class
# body recovery does not close) while its methods stay structured on their own.
# The module is structured, the class body is a fallback, and the methods are
# printed detached inside it.
class Handler:
    try:
        import _missing_optional_backend
    except ImportError:
        pass
    else:
        pass

    def good(self, x):
        return x * 2

    def other(self):
        return 7
