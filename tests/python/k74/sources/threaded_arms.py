# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(rows, flag, x):
    for row in rows:
        try:
            if skip(row):
                continue
            if flag:
                if x:
                    a()
                else:
                    b()
            else:
                c()
        except KeyError:
            pass
