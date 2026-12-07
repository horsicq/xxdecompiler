# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79 fixture (forever_try): original examples; compiled, never executed."""


def accept_all(server, spawn):
    while True:
        try:
            link = server.listener.accept()
        except OSError:
            continue
        worker = spawn(link)
        worker.start()


def pop_live(table):
    while True:
        try:
            ref = table.data.pop()
        except KeyError:
            raise KeyError('pop from an empty table') from None
        item = ref()
        if item is not None:
            return item


def read_number(stream, parse):
    while True:
        try:
            text = stream.readline()
        except EOFError:
            return None
        except OSError:
            continue
        value = parse(text)
        if value:
            return value
        stream.skip()


def pump(queue, sink, limit):
    count = 0
    for batch in queue:
        while True:
            try:
                item = batch.take()
            except IndexError:
                raise RuntimeError(count)
            if item is None:
                return count
            sink.put(item)
            count += 1
            if count > limit:
                return limit


def scan_array(text, end, scan, skip):
    values = []
    while True:
        try:
            value, end = scan(text, end)
        except StopIteration as problem:
            raise ValueError(problem.value) from None
        values.append(value)
        mark = text[end:end + 1]
        end += 1
        if mark == ']':
            return values, end
        try:
            if text[end] in ' ':
                end = skip(text, end + 1)
            mark = text[end:end + 1]
        except IndexError:
            pass
        if mark == ']':
            raise ValueError(end)


def skip_blank(stream, sink):
    while True:
        try:
            line = stream.readline()
        except OSError:
            return None
        if not line:
            continue
        sink(line)


def scan_quoted(text, pos, sink):
    while True:
        try:
            char = text[pos]
        except IndexError:
            raise ValueError(pos) from None
        if char == '"':
            pos += 1
            continue
        if char == '#':
            return pos
        sink(char)
        pos += 1
