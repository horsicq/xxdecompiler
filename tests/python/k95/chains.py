# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K95 fixture: chained comparisons and asserts before an implicit return."""


def in_range(x):
    if 1 <= x <= 3:
        notify(x)


def in_range_explicit(x):
    if 1 <= x <= 3:
        notify(x)
        return None


def in_range_shared(x):
    if 1 <= x <= 3:
        notify(x)
    return None


def in_range_then(x):
    if 1 <= x <= 3:
        notify(x)
    finish(x)


def nested_range(x, enabled):
    if enabled:
        if 0 < x < 10:
            notify(x)
        finish(x)


def range_raise(x):
    if 1 <= x <= 3:
        raise ValueError(x)


def range_value(x):
    if 1 <= x <= 3:
        notify(x)
        return 5
    return 5


def range_else(x):
    if 1 <= x <= 3:
        notify(x)
    else:
        return 5


def detach(self):
    assert self.count > 0
    self.count -= 1
    if self.count == 0 and self.items is None:
        self.wake()


def checked(self, a):
    assert self.count > 0
    if a:
        self.run()
