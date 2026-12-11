# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def foo(self, error, ordered_errors, vals, funct, Signals):
    for error in ordered_errors:
        try:
            funct(*vals)
        except error:
            continue
        except Signals as e:
            error = e
        else:
            error = 5

def foo2(self, error, ordered_errors, vals, funct, Signals):
    for error in ordered_errors:
        try:
            funct(*vals)
        except error:
            continue
        except Signals:
            error = 7
        else:
            error = 5

def foo3(ordered_errors, funct, Signals):
    for error in ordered_errors:
        try:
            funct()
        except Signals as e:
            error = e
        else:
            error = 5
