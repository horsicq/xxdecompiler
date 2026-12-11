# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def a(f):
    try:
        return f()
    finally:
        g()

def b(f):
    try:
        x = f()
        return x
    finally:
        g()

def c(f):
    try:
        if f:
            return 1
        h()
    finally:
        g()
    return 2

def d(f):
    try:
        return f()
    finally:
        if f:
            g()

def handled(f):
    try:
        return f()
    except KeyError:
        return None
    finally:
        g()

def nested(f):
    try:
        try:
            return f()
        finally:
            g()
    finally:
        h()

def in_loop(items):
    for f in items:
        try:
            return f()
        finally:
            g()

def returns_in_final(f):
    try:
        f()
    finally:
        return g()

def in_with(cm, f):
    with cm:
        try:
            return f()
        finally:
            g()

def two(f, flag):
    try:
        if flag:
            return f()
        return None
    finally:
        g()

def gen(f):
    try:
        yield f()
        return
    finally:
        g()

def mid_return(loop):
    try:
        x = f()
        if not x:
            return
        g(x)
    finally:
        h()
