# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K86 fixtures (compiled, decompiled and compared only, never executed): try/finally bodies whose last
statement is a join of several entries, a try/except fused with its finally, literal returns in loops,
constants in match patterns and a filtered comprehension in a loop."""


def drain(queue, handle, log):
    try:
        while queue:
            item = queue.pop()
            if item is None:
                break
            handle(item)
    finally:
        log('drained')


def two_exits(first, second, log):
    try:
        if first:
            log('first')
        elif second:
            log('second')
    finally:
        log('done')


def guarded_quit(conn, closed):
    try:
        code, text = conn.command('QUIT')
        if code != 221:
            raise closed(code, text)
    except closed:
        pass
    finally:
        conn.close()


def settle(value, cleanup):
    try:
        if value:
            return 1
        return 2
    finally:
        cleanup(value)


def first_match(items, wanted):
    for item in items:
        if item == wanted:
            return True
    return False


def pick(items):
    for item in items:
        if item:
            if item > 3:
                return 1
            break
    else:
        return 2
    return 3


def classify(command):
    match command:
        case ['go', 0]:
            return 'stay'
        case ['go', 1]:
            return 'step'
        case _:
            return 'unknown'


def run_ready(jobs, run):
    for job in jobs:
        if [part for part in job if part]:
            run(job)


def count_small(values):
    total = 0
    for value in values:
        if value < 16:
            total += 1
    return total
