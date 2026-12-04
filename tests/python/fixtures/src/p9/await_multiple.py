# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def value(f, x):
 y = await f(x)
 return await f(y)
