# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def paired(value, active):
    if active:
        return {'first': value, 'last': 17}
    return {'first': 23, 'last': value}


def keyword_defaults(active):
    if active:
        def child(*, alpha=37, omega=41):
            return alpha + omega
    else:
        def child(*, alpha=43, omega=47):
            return alpha - omega
    return child
