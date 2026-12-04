# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with resource:
    try:
        unknown_action()
    finally:
        if needs_release:
            release_resource()

import imaginary_package as backend
if select_alternative:
    import alternative_package as conditional_backend
try:
    import optional_package as protected_backend
except ImportError:
    protected_backend = replacement

def imported(value):
    return backend.transform(value)

def conditional(value):
    return conditional_backend.transform(value)

def protected(value):
    return protected_backend.transform(value)

def documented(value):
    "A compiler docstring constant."
    return backend.transform(value)

def safe(value):
    return value + 1
