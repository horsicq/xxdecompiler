# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def reused_key(value, active):
    if active:
        result = {'alpha': value, 'omega': 29}
    else:
        result = {'alpha': 31, 'omega': value}
    return result, 'alpha'

