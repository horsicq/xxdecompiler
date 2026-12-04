# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(values):
    result = []
    for value in values:
        result.append(value)
    return result

def stop(values):
    for value in values:
        if value:
            break
    return 3
