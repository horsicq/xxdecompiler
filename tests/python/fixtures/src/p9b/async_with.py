# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def f(cm):
 async with cm as x:
  await use(x)
 return 7
