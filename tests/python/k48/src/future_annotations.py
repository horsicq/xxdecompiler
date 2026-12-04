# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K48: annotations stored as text by the annotations future import."""
from __future__ import annotations

import typing


class Command:
    finish: bool = False
    names: list[str] | None = None

    def __init__(self, reader: Reader, event: list[str]) -> None:
        self.reader = reader
        self.event = event

    def run(self, table: dict[str, typing.Any], *rest: int, limit: tuple[int, ...] = ()) -> typing.Callable[[int], str]:
        return table

    mode: typing.Literal[1, -2, 'a'] = 1


def convert(value: int | None) -> None:
    return value
