# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def launch(child, payload, mode, action, stop, wait):
    if child:
        try:
            if payload is None:
                action()
            else:
                action(payload)
        except:
            stop(71)
    else:
        if mode:
            return payload
        while True:
            result = wait()
            if result.pending:
                continue
            return result.value
