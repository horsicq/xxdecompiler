# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Definitions whose folded annotation tuples span several lines."""
from __future__ import annotations


def mark(function):
    return function


class Nested:
    def branch(
        self,
        key: Key,
        *,
        deep: bool = True,
    ) -> dict:
        return self, key, deep

    @mark
    def lookup(self, name: str, fallback: Other = 5
               ) -> int:
        return self, name, fallback

    @mark
    def scale(self, first: int = 1, second: str = 2, *, third: int = 3,
              fourth: int = 4) -> Result:
        return self, first, second, third, fourth


@mark
def collect(first: int = 1,
            second: str = 2,
            third: str = 3,
            *rest: int,
            limit: int = 3,
            **options: int) -> Result:
    return first, second, third, rest, limit, options


@mark
def plain(first: int,
          second: str) -> int:
    return first, second
