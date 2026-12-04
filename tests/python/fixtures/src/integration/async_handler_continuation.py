# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def recover(value):
    try:
        return value.read()
    except ValueError:
        pass
    raise RuntimeError
