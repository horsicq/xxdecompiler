# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def nested_exit(read, emit):
    while True:
        token = read()
        if token:
            while True:
                token = read()
                if token == 7:
                    emit(token)
                    break
                elif not token:
                    emit(None)
                    break
        elif not token:
            break
    return token
