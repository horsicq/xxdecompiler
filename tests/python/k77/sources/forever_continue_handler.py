# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A constant-test loop whose handler continues."""


def f(self, queue, empty):
    while True:
        try:
            item = queue.get()
        except empty:
            continue
        self.put(item)
