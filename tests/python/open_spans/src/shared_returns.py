# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Returns shared by protected and unprotected paths."""


def code_line(checker, item, lines):
    if checker.is_function(item):
        try:
            item = item.body
        except AttributeError:
            return None
    if lines is not None:
        if item is None:
            return lines + 1
        lines.note(item)
    return None


def plain_tail(checker, item, lines):
    if checker.is_function(item):
        try:
            item = item.body
        except AttributeError:
            return None
    if lines is not None:
        lines.note(item)


def scan_lines(checker, item, lines, start, pattern):
    if checker.is_function(item):
        try:
            item = item.body
        except AttributeError:
            return None
    if start is not None:
        if lines is None:
            return start + 1
        for start in range(start, len(lines)):
            if pattern.match(lines[start]):
                return start
    return None


def unregister(loop, handle):
    if loop.closed():
        return False
    try:
        key = loop.selector.key(handle)
    except KeyError:
        return False
    else:
        mask, (reader, writer) = key.events, key.data
        mask &= ~loop.READ
        if not mask:
            loop.selector.remove(handle)
        else:
            loop.selector.change(handle, mask, (None, writer))
        if reader is not None:
            reader.cancel()
            return True
        else:
            return False


def lookup_flag(table, name):
    try:
        entry = table.find(name)
    except KeyError:
        return False
    else:
        entry.touch()
        return False


def lookup_state(table, name):
    try:
        entry = table.find(name)
    except KeyError:
        return False
    else:
        if entry.live:
            return True
        else:
            return False


def lookup_after(table, name):
    try:
        entry = table.find(name)
    except KeyError:
        return False
    if entry.live:
        return True
    return False
