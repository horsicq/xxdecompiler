# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Nested try statements around a suspension."""


def f(self, g):
    if not self.db:
        return
    try:
        try:
            yield self.kv
        except:
            pass
    except:
        g()
        raise
