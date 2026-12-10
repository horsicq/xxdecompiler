# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87 fixture: statements behind a loop that never ends (compile only)."""


def serve(queue):
    while True:
        try:
            queue.pop()
        except IndexError:
            queue.clear()
    print('stopped')


def watch(lock, log):
    while True:
        with lock:
            log.append(1)
    log.clear()


def drain(items, log):
    while True:
        for item in items:
            log.append(item)
    log.append(None)
    return log


def classify(value, log):
    if value == 1:
        log.append('one')
    elif value == 2:
        log.append('two')
    else:
        log.append('other')
    return log


def first_line(lines, log):
    while True:
        line = lines.pop()
        if line:
            log.append(line)
    log.clear()
