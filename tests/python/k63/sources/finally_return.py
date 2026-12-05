# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, key, report):
    try:
        return fetch(key)
    finally:
        report(key)
