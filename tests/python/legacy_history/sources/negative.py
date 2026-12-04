# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def dead_store():
    raise ValueError
    hidden = 73


def folded_arithmetic():
    return 3 + 5 * 7


def signed_zero(flag, consume):
    if flag:
        consume((-0.0, 0.0))
    else:
        consume((1.0, 2.0))


def empty_cycle(trigger):
    while True:
        trigger()
        raise RuntimeError


def expanded_call(flag, factory, keywords):
    if flag:
        return factory(**keywords)
    else:
        raise ValueError


def wide_folded_table():
    # 3.6 folds these tuples only while no line starts 255 bytes after
    # the previous one in the unfolded code.
    table = {
        ('alpha', 0): [('alpha', 0)],
        ('alpha', 1): [('alpha', 1)],
        ('beta', 0): [('beta', 0)],
        ('beta', 1): [('beta', 1)],
        ('gamma', 0): [('gamma', 0)],
        ('gamma', 1): [('gamma', 1)],
        ('delta', 0): [('delta', 0)],
        ('delta', 1): [('delta', 1)],
        ('epsilon', 0): [('epsilon', 0)],
        ('epsilon', 1): [('epsilon', 1)],
        ('zeta', 0): [('zeta', 0)],
        ('zeta', 1): [('zeta', 1)],
        ('eta', 0): [('eta', 0)],
        ('eta', 1): [('eta', 1)],
        ('theta', 0): [('theta', 0)],
        ('theta', 1): [('theta', 1)],
        ('iota', 0): [('iota', 0)],
        ('iota', 1): [('iota', 1)],
        ('kappa', 0): [('kappa', 0)],
        ('kappa', 1): [('kappa', 1)],
        ('lambda_', 0): [('lambda_', 0)],
        ('lambda_', 1): [('lambda_', 1)],
        ('mu', 0): [('mu', 0)],
        ('mu', 1): [('mu', 1)],
    }
    return table
