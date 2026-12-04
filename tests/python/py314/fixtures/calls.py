# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def calls(fn, args, keywords):
    fn(1, key=2)
    fn(*args)
    return fn(*args, **keywords)
