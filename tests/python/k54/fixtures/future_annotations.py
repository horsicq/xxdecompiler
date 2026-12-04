# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import annotations


def convert(value: list[int], /, *, default: dict[str, int] | None = None) -> str:
    return str(value)


def forward(value: 'Record') -> tuple[int, ...]:
    return value.items


def after(value):
    return value
