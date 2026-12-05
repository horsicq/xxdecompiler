# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Module text kept as the module docstring."""
try:
    from fast_backend import transform
except ImportError:
    transform = None


class Holder:
    """Class text kept as the class docstring."""
    try:
        from fast_backend import level
    except ImportError:
        level = 0
