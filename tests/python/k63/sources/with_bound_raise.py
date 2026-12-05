# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(opener, key, report):
    with opener(key) as stream:
        report(stream)
        raise ValueError(key)
    return key
