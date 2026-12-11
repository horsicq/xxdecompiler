# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K93: if tests at the end of a loop body behind a try/except, threaded to the loop header.
def f1(entries, d):
    for e in entries:
        try:
            c = d[e]
        except KeyError:
            continue
        g(c)

def f2(entries, d):
    for e in entries:
        if e:
            for s in e:
                try:
                    c = d[s]
                except KeyError:
                    continue
                g(c)

def f3(xs):
    for x in xs:
        try:
            g(x)
        except ValueError:
            pass

def f4(xs):
    for x in xs:
        try:
            g(x)
        except ValueError:
            break

def f5(entries, d):
    for e in entries:
        if e:
            try:
                c = d[e]
            except KeyError:
                continue
            g(c)

def f6(entries, d):
    for e in entries:
        if e:
            for s in e:
                g(s)

def f7(entries, d):
    if entries:
        for s in entries:
            try:
                c = d[s]
            except KeyError:
                continue
            g(c)

def f8(entries, d):
    for e in entries:
        if e:
            try:
                c = d[e]
            except KeyError:
                pass

def tail_test(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            g(v)

def tail_test_while(n, d):
    while n:
        n -= 1
        try:
            v = d[n]
        except KeyError:
            continue
        if v:
            g(v)

def tail_test_else(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            g(v)
        else:
            h(x)

def tail_test_in_try(xs, d):
    for x in xs:
        try:
            v = d[x]
            if v:
                g(v)
        except KeyError:
            pass

def tail_test_finally(xs, d):
    for x in xs:
        try:
            v = d[x]
        finally:
            h(x)
        if v:
            g(v)

def tail_with(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            with G(v):
                g(v)

def tail_finally_arm(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            try:
                g(v)
            finally:
                h(v)
