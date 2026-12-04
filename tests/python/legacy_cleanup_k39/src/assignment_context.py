# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def keep(value):
    if value:
        return 1
    else:
        return 2

def f(operation):
    try:
        result = operation.attribute = operation()
    finally:
        operation.close()
    return result
