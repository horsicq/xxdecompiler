# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87: module code that ends with a loop and a trailing pass (the shared
module exit keeps its own line). Compile only."""
pending = []
while pending:
    try:
        if pending[0]:
            state = pending.pop()
    except:
        state = None
pass
