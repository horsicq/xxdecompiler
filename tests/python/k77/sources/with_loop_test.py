# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A test threaded to the loop header, in a loop inside a with body of a generator."""


def f(self, make):
    with make(self):
        for ref in self.data:
            item = ref()
            if item is not None:
                yield item
