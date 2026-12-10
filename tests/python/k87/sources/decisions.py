# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K87: and/or decisions of three or more terms in 3.6-3.9 code objects that
# also hold a try statement (the decision itself is not protected).


def refresh(entry, probe, stamp, size):
    try:
        info = probe(entry)
    except LookupError:
        info = None
    if not info or info[0] != stamp or info[1] != size:
        if entry is not None:
            entry.reload()


def any_flag(first, second, third, sink):
    try:
        sink.open()
    except OSError:
        sink = None
    if first or second or third:
        sink.write(first)


def nested_flag(first, second, third, fourth, sink):
    try:
        sink.open()
    except OSError:
        pass
    if first or second or third:
        if fourth:
            sink.write(fourth)


def all_terms(items, lower, upper, report):
    for item in items:
        try:
            value = int(item)
        except ValueError:
            report(item)
            continue
        if value and lower <= value and not value > upper:
            report(value)
