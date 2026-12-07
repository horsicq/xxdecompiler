# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A constant-test loop around a with statement that breaks."""


def f(self, lock):
    while True:
        with lock:
            if self.done:
                break
            self.step()
