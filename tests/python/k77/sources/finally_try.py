# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A try/except statement inside a finally suite."""


def f(self, stream):
    try:
        stream.run()
    finally:
        try:
            stream.close()
        except OSError:
            pass
