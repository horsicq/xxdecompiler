# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def recover(value):
    try:
        return await value
    except ValueError as error:
        return str(error)
