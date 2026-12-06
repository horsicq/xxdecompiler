# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(rows):
    for row in rows:
        try:
            if skip(row):
                continue
            load(row)
        except KeyError:
            note(row)
    return done()
