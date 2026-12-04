# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with resource:
    try:
        unknown_action()
    finally:
        if needs_release:
            release_resource()

def repeated(value):
    return value + 1

def repeated(value):
    return value + 2

first = lambda value: value + 3
second = lambda value: value + 4

def partly_opaque(value):
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    return value

def partly_opaque(value):
    return value + 5
