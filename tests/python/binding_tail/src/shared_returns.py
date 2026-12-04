# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
import invented_backend as backend
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


def shared_arm(flag, item, value):
    backend.report()
    if flag:
        if item:
            if value:
                item = 1
            elif value is None:
                item = 2
            else:
                raise Failure
            flag = 2
    else:
        flag = 3


def safe(value):
    return value + 1
