# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def value(f, x, g):
 return f(await x, g())
