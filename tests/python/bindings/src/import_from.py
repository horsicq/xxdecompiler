# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from invented_package import implementation as backend

with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


def imported(value):
    return backend.transform(value)


def safe(value):
    return value + 1
