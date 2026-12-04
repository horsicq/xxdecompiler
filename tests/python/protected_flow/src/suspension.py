# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

async def saved_suspension(resource, settle):
    try:
        return await resource()
    finally:
        await settle()
