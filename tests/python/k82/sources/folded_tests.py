# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K82 round 2: while tests that are real compiler output on 3.6-3.9. The
# compiler drops a literal test (3.7-3.9 also any constant the AST optimizer
# folds), but an expression whose folding raises or exceeds a limit stays
# code, and 3.6 keeps a LOAD_CONST test that only the peephole pass folded.


def div(f):
    while 1 / 0:
        f()


def neg(f):
    while -'a':
        f()


def big(f):
    while 'a' * 5000:
        f()


def neg_one(f):
    while -1:
        f()


def not_zero(f):
    while not 0:
        f()


def diff(f):
    while 2 - 1:
        f()


def pair(f):
    while (1, 2):
        f()


def empty(f):
    while ():
        f()
