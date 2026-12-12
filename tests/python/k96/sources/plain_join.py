# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K96: if statements and loops whose ranges hold no protected code, in
# functions that have a try/except elsewhere.
def walk(task, limit):
    frames = []
    try:
        frame = task.first
    except AttributeError:
        frame = task.second
    if frame is not None:
        while frame is not None:
            if limit is not None:
                if limit <= 0:
                    break
                limit -= 1
            frames.append(frame)
            frame = frame.parent
    return frames

def walk_short(task, limit):
    try:
        frame = task.first
    except AttributeError:
        frame = task.second
    while frame is not None:
        if limit:
            break
        frame = frame.parent
    return frame

def pick(node, limit):
    try:
        found = node.first
    except LookupError:
        found = node.second
    if found:
        kind = 1
    elif limit:
        kind = 2
    else:
        kind = 3
    return kind

def scan(items, probe):
    for item in items:
        if item:
            kind = 1
        try:
            probe()
        except LookupError:
            pass
    return kind

def days(date, step, month):
    while True:
        yield date
        try:
            date += step
        except OverflowError:
            break
        if date.month != month:
            break
