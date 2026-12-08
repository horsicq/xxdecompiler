# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(value):
    try:
        value()
    except StopIteration as exc:
        return exc
    except RuntimeError as exc:
        return exc
