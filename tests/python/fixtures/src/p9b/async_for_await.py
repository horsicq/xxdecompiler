# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def f(xs):
 async for x in xs:
  await use(x)
