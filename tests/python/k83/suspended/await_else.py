# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A coroutine awaits inside try with a handler and an else suite."""


async def f(self):
    try:
        await self.athrow()
    except GeneratorExit:
        pass
    else:
        raise RuntimeError
