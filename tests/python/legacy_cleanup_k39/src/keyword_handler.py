# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
    try:
        return x(key=1)
    except ValueError:
        return {"message": x, "code": 2}
