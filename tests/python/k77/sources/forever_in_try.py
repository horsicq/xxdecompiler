# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A constant-test loop is the body of a try statement."""


def f(self):
    try:
        while True:
            self.popitem()
    except KeyError:
        pass
