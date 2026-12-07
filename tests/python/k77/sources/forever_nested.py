# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A for loop with a try statement inside a constant-test loop."""


def f(self, queue, empty):
    while 1:
        for item in queue:
            try:
                self.put(item)
            except empty:
                self.skip(item)
        if self.done:
            break
        self.wait()
    return queue
