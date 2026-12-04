# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
import invented_backend as backend
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


def protected_arm(flag):
    if flag:
        try:
            action()
        except:
            backend.report()
    else:
        other_action()


def safe(value):
    return value + 1
