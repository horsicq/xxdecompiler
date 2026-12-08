# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K82: an empty first suite inside a loop keeps its forward jump to the join.


def skip_marked(items, marked, report):
    for item in items:
        if item in marked:
            pass
        else:
            report(item)
        report(None)


def drain(queue, stop):
    while queue:
        if queue[0] is stop:
            pass
        elif queue[0] is None:
            continue
        elif len(queue) > 9:
            return 1
        queue.pop()
    return 0


def nested(rows, columns, emit):
    for row in rows:
        for column in columns:
            if row == column:
                pass
            else:
                emit(row, column)
            emit(column, row)


# Folded constant tuples (a call's positional tuple, a nested literal tuple)
# are the compiler's own folding, not a BUILD_TUPLE of literals.
def pack(run, extra):
    return run(1, **{"mode": "C"}, **extra)


def nest(extra):
    return ((1, 2), extra)
