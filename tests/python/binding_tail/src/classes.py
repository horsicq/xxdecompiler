# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
import invented_backend as backend
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


class Documented:
    """The existing class qualification constant precedes its user docstring."""
    value = backend.transform('documented')


class Undocumented:
    value = backend.transform('undocumented')


class Keywords:
    value = backend.transform('keywords', option=True)


def safe(value):
    return value + 1
