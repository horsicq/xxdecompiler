# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError as problem:
        report(problem)
        raise
    finally:
        report(key)
    return value
