# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def f(s):
    try:
        a = g(s)
    except ValueError as err:
        return str(err)
    return a

def f2(s):
    try:
        a = g(s)
    except ValueError as err:
        show(err)
        return None
    return a

def two_returns(s, flag):
    try:
        a = g(s)
    except ValueError as err:
        if flag:
            return str(err)
        log(err)
        return None
    return a

def typed_then_named(s):
    try:
        a = g(s)
    except KeyError:
        return 1
    except ValueError as err:
        return err.args
    return a

def in_loop(items):
    for s in items:
        try:
            g(s)
        except ValueError as err:
            return err

def in_with(cm, s):
    with cm:
        try:
            g(s)
        except ValueError as err:
            return err

def in_try(s):
    try:
        try:
            g(s)
        except ValueError as err:
            return err
    except KeyError:
        pass

def in_finally_try(s):
    try:
        try:
            g(s)
        except ValueError as err:
            return err
    finally:
        done()

def global_name(s):
    global gerr
    try:
        g(s)
    except ValueError as gerr:
        return gerr

def closure_name(s):
    try:
        g(s)
    except ValueError as err:
        return lambda: err

def do_longlist(self, arg):
    try:
        lines = g(self)
    except OSError as err:
        self.error(err)
        return
    self._print_lines(lines)

def with_else(self, arg):
    try:
        lines = g(self)
    except OSError as err:
        self.error(err)
        return
    else:
        self._print_lines(lines)
