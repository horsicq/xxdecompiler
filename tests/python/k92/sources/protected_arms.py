# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def fileno(self):
    if self._file:
        try:
            return self._file.fileno()
        except ValueError:
            return -1
    else:
        return -1

def raises(self):
    if self._file:
        try:
            return self._file.fileno()
        except ValueError as e:
            raise OSError(e)
    return -2

def elif_arm(self, x):
    if x:
        try:
            return f()
        except KeyError:
            return 1
    elif x is None:
        return 2
    return 3

def handler_completes(self):
    if self._file:
        try:
            return self._file.fileno()
        except ValueError:
            pass
    else:
        return -1

def in_loop(self, items):
    for x in items:
        if x:
            try:
                return f(x)
            except ValueError:
                return -1
        else:
            g()

def finally_arm(self):
    if self._file:
        try:
            return self._file.fileno()
        finally:
            done()
    else:
        return -1
