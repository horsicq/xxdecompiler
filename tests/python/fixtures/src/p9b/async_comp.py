# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def f(xs):
 return [x+1 async for x in xs if x]
