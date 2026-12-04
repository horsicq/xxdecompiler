# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# A module-level try/except/else the region recovery does not close, so the
# module body falls back while the definitions below stay structured on their
# own and are printed detached. On releases that recover the module body the
# whole module is structured instead; both outcomes are recorded per release.
try:
    import _missing_optional_backend
except ImportError:
    pass
else:
    _missing_optional_backend = None


def alpha(x):
    return x + 1


def beta(x, y=3):
    return x * y


class Gamma:
    def method(self, v):
        return v - 1
