# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K82: an if/elif/else inside a loop whose arm ends with a break.


def scan(reader, closing):
    collected = []
    while reader.more():
        if reader.escaped():
            collected.append(reader.raw())
        elif reader.peek() in closing:
            reader.skip()
            break
        else:
            collected.append(reader.peek())
        reader.advance()
    return collected


def first_bad(values, limit):
    for value in values:
        if value < limit:
            limit -= 1
        else:
            print(value)
            break
        print(limit)
    return limit


def tokens(stream):
    for token in stream:
        if token == 'end':
            yield 'stop'
        elif token.startswith('#'):
            continue
        else:
            yield token
        yield ','
