# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def waiting(value):
    """The compiler allocates the delegation None after its input."""
    if value is None:
        return 17
    return await value


def delegated(value, active):
    """A yield-from None slot precedes the following literal."""
    if active:
        yield from value
    yield 23
