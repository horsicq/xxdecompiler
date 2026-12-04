# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
import invented_primary as backend
from invented_names import *
backend = alternate
del backend
try:
    import invented_optional as optional
except ImportError:
    optional = None

with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


def imported(value):
    return backend.transform(value)


def protected(value):
    return optional.transform(value, mode=True)


class Collision:
    def backend(self):
        return None

    def global_receiver(self, value):
        return backend.transform(value)


def safe(value):
    return value + 1
