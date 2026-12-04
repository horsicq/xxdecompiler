# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def finish(pending, acquire, consume):
    while pending:
        try:
            value = acquire()
        except LookupError:
            return None
        pending = consume(value)
    return pending
