# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(flag, key, report):
    if flag:
        report(key)
        raise ValueError(key)
    else:
        report(flag)
    report(11)
    return key
