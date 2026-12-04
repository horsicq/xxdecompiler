# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(seed):
    captured = seed
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    def inner(value):
        return captured + value
    def mutator(value):
        nonlocal captured
        captured = value
        return captured
    anonymous = lambda value: captured + value + 2
    return inner, mutator, anonymous

class Container:
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    def class_cell(self):
        return __class__
    def super_cell(self):
        return super()
