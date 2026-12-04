# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def consume(sequence, callback):
    match sequence:
        case [17, token] | [31, token]:
            callback(token)
    callback("done")

def terminal(sequence, callback):
    match sequence:
        case [17, token] | [31, token]:
            callback(token)
