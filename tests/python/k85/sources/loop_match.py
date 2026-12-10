# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K85: match statements inside loops (3.10-3.14 syntax). Compiled and compared only, never executed.


def dispatch(codes, one, two):
    for code in codes:
        match code:
            case 1:
                one(code)
            case 2:
                two(code)
        continue


def dispatch_open(codes, one, two):
    for code in codes:
        match code:
            case 1:
                one(code)
            case 2:
                two(code)


def dispatch_skip(codes, one, two):
    for code in codes:
        match code:
            case 1:
                one(code)
                continue
            case 2:
                two(code)
        one(None)


def dispatch_guard(codes, one, two):
    for code in codes:
        if code:
            match code:
                case 1:
                    one(code)
                case 2:
                    two(code)
            continue
        two(code)
