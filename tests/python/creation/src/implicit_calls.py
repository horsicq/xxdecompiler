# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
import imaginary_package as service

with resource:
    try:
        unknown_action()
    finally:
        if needs_release:
            release_resource()

def opaque(captured, values):
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    return (service.path.combine(service.encode(item), captured) for item in values)
