# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def emit(items, ready, emit_all):
    for item in items:
        if emit_all or not ready(item):
            yield item

def iterate(pending, step):
    while pending:
        yield from step(pending)
        pending = step.next()
