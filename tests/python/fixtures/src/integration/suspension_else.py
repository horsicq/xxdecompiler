# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def observe(pending):
    try:
        await pending
    except ValueError:
        pass
    else:
        record(pending)


def delegate(pending):
    try:
        yield from pending
    except ValueError:
        pass
    else:
        record(pending)
