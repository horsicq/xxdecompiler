# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def retry(pending, acquire, consume):
    while pending:
        try:
            value = acquire()
        except LookupError:
            continue
        consume(value)
        pending = False
