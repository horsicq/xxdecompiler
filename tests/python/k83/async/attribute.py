# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""The loop target is an attribute and the iterable a call."""


async def f(self, source):
    async for self.row in source():
        await self.flush()
