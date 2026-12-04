# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def check(value, other):
    assert not value
    assert value is None
    assert other is not None, other
    assert not other.ready(), 'ready'
    assert value != other
    return other
