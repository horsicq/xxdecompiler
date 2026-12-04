# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

async def acquire(value):
 try:
  await use(value)
 finally:
  await cleanup(value)
 finish(value)
