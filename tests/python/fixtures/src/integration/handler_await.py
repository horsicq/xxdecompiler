# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def recover(value, replacement):
    try:
        return await value
    except ValueError:
        return await replacement
