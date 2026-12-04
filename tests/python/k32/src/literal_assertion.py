# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def constant_failure(value):
    assert False, value


def branch_failure(flag, value):
    if flag:
        return 17
    assert False, value


def no_message():
    assert False


def retained_assertion(flag, sink):
    if flag:
        sink(19)
    else:
        assert 0, 'unreachable state'
    return 29
