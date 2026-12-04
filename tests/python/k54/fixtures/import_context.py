# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import annotations
import json as codec


def factory(reader):
    class Renderer:
        retained = (1 << 64) + 1

        def emit(self, value: object) -> str:
            return codec.dumps(value, default=reader)

    return Renderer
