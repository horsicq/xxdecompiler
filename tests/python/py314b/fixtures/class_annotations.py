# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from typing import ClassVar


class Point:
    """A point."""
    x: int
    y: int = 0
    label: 'str' = 'p'
    tags: list[str]
    extra: ClassVar[dict[str, int]] = {}

    def norm(self):
        return self.x + self.y


class Plain:
    a: int | None
    b: tuple[int, ...] = ()
