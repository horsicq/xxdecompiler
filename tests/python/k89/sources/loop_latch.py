# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K89: an if/else that ends a loop body; a nested arm's exit reaches the loop
latch one hop early (3.6-3.9 peephole threading)."""


def scan(items, check, log, deep, flat):
    for item in items:
        if check(item):
            log(1)
            if deep or flat:
                log(2)
            else:
                log(3)
        else:
            log(4)
            try:
                log(item)
            except OSError:
                log(5)


def scan_plain(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            log(4)


def scan_nested_loop(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            for part in item:
                log(part)


def poll(queue, check, log, deep):
    while queue:
        if check(queue):
            if deep:
                log(2)
        else:
            while deep:
                log(deep)


def scan_handler(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            try:
                log(item)
            except (OSError, ValueError):
                log(5)


def scan_any(items, check, log, deep, flat):
    for item in items:
        if check(item):
            if deep or flat:
                log(2)
        else:
            try:
                log(item)
            except OSError:
                log(5)
