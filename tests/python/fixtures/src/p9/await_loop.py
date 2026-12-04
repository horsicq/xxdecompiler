# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def value(xs, f):
 for x in xs:
  await f(x)
