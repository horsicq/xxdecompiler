# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(queue):
    while queue:
        try:
            item = queue.pop()
            if item is None:
                continue
            if stop(item):
                break
            return use(item)
        except IndexError:
            break
    return None
