# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K53 fixture: a conditional value inside call arguments of an expression
# statement at the end of a scope (the call, pop and implicit return are
# copied into both arms).


def restore(self, state):
    object.__setattr__(self, 'mode', Mode(state['mode']) if 'mode' in state else Mode.unknown)


def report(log, value):
    log.write(value, str(value) if value else 'empty')


class Mode:
    unknown = 0

    def __init__(self, value):
        self.value = value
