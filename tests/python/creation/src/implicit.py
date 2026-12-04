# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(seed):
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    first = (value + seed for value in source if value)
    second = (value * seed for value in source)
    collected = [value + seed for value in source]
    mapped = {value: value + seed for value in source}
    unique = {value + seed for value in source}
    return first, second, collected, mapped, unique

with resource:
    try:
        unknown_action()
    finally:
        if needs_release:
            release_resource()
detached_generator = (item + 1 for item in values)
