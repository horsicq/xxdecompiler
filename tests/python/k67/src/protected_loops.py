# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def compound_while(state, gate, emit):
    while state and gate():
        try:
            emit(state)
        except ValueError:
            emit(None)
        state = emit(state)
    return state

