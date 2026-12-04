# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def collect(values, pending):
    try:
        result = [item + 1 for item in values]
        await pending
        return result
    except ValueError:
        return []
