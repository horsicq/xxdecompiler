# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79 round 3 fixtures: a `with` beside the admitted loop, a loop inside a
handler, an else suite ending with an elif chain, a chain as the test of a
conditional expression. Compile only: never imported or executed."""


def with_and_none(ctx, node, loud, verbose, flag, log):
    with ctx:
        pass
    while node is not None:
        try:
            node.close()
        except OSError:
            pass
        if flag:
            node = node.next
            continue
        node = node.alt
    if loud:
        if verbose:
            log(1)
        else:
            log(2)
        log(3)


def forever_handler_for(server, ys, log):
    while True:
        try:
            server.accept()
        except OSError:
            for y in ys:
                log(y)
            continue


def none_handler_for(node, ys, log):
    while node is not None:
        try:
            node.close()
        except OSError:
            for y in ys:
                log(y)
        node = node.next


def scan_elif(text, end, scan):
    while True:
        try:
            value, end = scan(text, end)
        except StopIteration as problem:
            raise ValueError(problem.value) from None
        try:
            mark = text[end:end + 1]
        except IndexError:
            pass
        if mark == '[':
            continue
        elif mark == ']':
            raise ValueError(end)


def ternary_chain(items, a, b, c, x, y, log):
    val = x if a and b and c else y
    log(val)
    for item in items:
        try:
            value = item.read()
        except OSError:
            pass
        else:
            log(value)
