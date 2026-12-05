# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError:
        raise ValueError(key)
    except ArithmeticError:
        report(key)
        value = 3
    else:
        report(value)
    return value
