# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError as problem:
        raise ValueError(key, problem)
    report(value)
    return value
