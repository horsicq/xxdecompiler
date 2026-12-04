# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def fetch(mapping, key):
    try:
        value = mapping[key]
    except KeyError:
        return None
    else:
        return value.convert()
