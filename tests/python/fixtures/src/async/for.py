# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def run(seq):
 async for x in seq:
  consume(x)
