# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def guarded(flag, condition, step, done):
    if flag:
        while condition():
            step()
    else:
        done()
