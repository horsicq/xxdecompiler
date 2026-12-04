# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def drain(queue, step, close):
    try:
        while queue:
            yield from step(queue)
    finally:
        while queue:
            action, item = queue.pop()
            if action:
                close(item)
