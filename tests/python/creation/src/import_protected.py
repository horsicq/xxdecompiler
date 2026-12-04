# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
try:
    import optional_package as backend
except ImportError:
    backend = replacement

with resource:
    try:
        unknown_action()
    finally:
        if needs_release:
            release_resource()

def imported(value):
    return backend.transform(value)
