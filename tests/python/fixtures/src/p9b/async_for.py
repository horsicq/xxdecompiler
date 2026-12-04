# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def f(xs):
 async for x in xs:
  use(x)
 else:
  done()
 return 7
