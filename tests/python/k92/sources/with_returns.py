# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def f(x):
    with x as y:
        return y.read()

def w_a(x):
    with x:
        return 1
def w_b(x, y):
    with x as f, y as g:
        return f.read()
def w_c(x):
    for i in x:
        with i:
            return i

def v_c(x):
    for i in x:
        with i:
            return i

def v_d(x):
    with x:
        for i in x:
            return i

def v_e(x):
    for i in x:
        with i:
            return 1

def v_f(x):
    with x:
        for i in x:
            return 2

def v_g(x, y):
    with x:
        for i in y:
            with i as k:
                for j in k:
                    return j, k

def v_h(x):
    with x:
        f(x)
        return 3

def v_k(x):
    with x:
        try:
            return f(x)
        except ValueError:
            pass

def v_m(x):
    try:
        with x:
            return f(x)
    finally:
        print()

def v_n(x):
    with x:
        return a < b < c

def v_p(x):
    for i in x:
        with i:
            return a < b < c

def v_q(x):
    while x:
        with x:
            if x:
                return 4
            break
