# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def loop_join(items, accept, emit):
    for item in items:
        if accept(item):
            if item is None:
                continue
            emit(item)
        else:
            emit(None)
        emit(17)

def callback(self, skip):
    if skip:
        return
    (self.left if self.choice else self.right)()
