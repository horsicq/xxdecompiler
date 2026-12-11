# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def a(self, data):
    try:
        g(data)
    except ValueError as v:
        h(v)

def b(self, data):
    try:
        g(data)
    except ValueError as v:
        x = v

def c(self, data):
    try:
        g(data)
    except ValueError as v:
        return v

def d(self, data):
    try:
        g(data)
    except ValueError as v:
        h(v)
    print(1)

def e(data):
    try:
        g(data)
    except ValueError as v:
        h(v)

def n_f1(items, g):
    for x in items:
        try:
            g(x)
        except ValueError as e:
            h(e)
        except KeyError:
            pass
        else:
            k()

def n_f2(items, g):
    for x in items:
        try:
            g(x)
        except ValueError as e:
            h(e)
            continue
        k()

def n_f3(items, g):
    while items:
        try:
            g()
        except ValueError as e:
            h(e)
            break
        k()

def n_f4(g):
    try:
        return g()
    except (ValueError, KeyError) as exc:
        raise RuntimeError(exc) from exc
    finally:
        g = None

def n_f5(g):
    try:
        g()
    except ValueError as e:
        try:
            h(e)
        except KeyError as e2:
            h(e2)

def n_f6():
    global gg
    try:
        g()
    except ValueError as gg:
        pass

def n_f7():
    try:
        g()
    except ValueError as e:
        def inner():
            return e
        return inner
