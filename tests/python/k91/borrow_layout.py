# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K91 fixture: 3.14 borrowed local loads that depend on hidden blocks and source lines (compile only)."""


def blank(value):
    return '' if value == 'unknown' else value


def lookup(mapping, key, default=None):
    return mapping[key] if key in mapping else default


def unwrap(other):
    return other.data if isinstance(other, list) else other


def prefer(value, fallback):
    return fallback if value is None else value


def first_arm(value):
    return value if value == 'unknown' else ''


def attribute_arms(value, other):
    return other.a if value.b else value.c


def two_statements(value, other):
    if value == 'q':
        return other
    return 1


def present(store, key):
    try:
        item = store.data[key]()
    except KeyError:
        return False
    return item is not None


def attribute_after(store, key, item):
    try:
        store.data[key]()
    except KeyError:
        return False
    return item.value


def long_after(store, key):
    try:
        item = store.data[key]()
    except KeyError:
        return False
    store.touch()
    return item.value


def in_else(store, key):
    try:
        item = store.data[key]()
    except KeyError:
        return False
    else:
        return item is not None


def kernels():
    scale = pi / 4
    density = lambda t: scale * cos(t)
    total = lambda t: 1 + sin(scale * t)
    return density, total


def share(owner, fd):
    copy = os.dup(fd)
    def send(conn, pid):
        reduction.send(conn, copy, pid)
    def close():
        os.close(copy)
    owner.ident = registry.register(send, close)


def mailboxes(tokens):
    return [x for x in tokens
            if x.kind in ('mailbox', 'invalid-mailbox')]


def optional(actions):
    return [action
            for action in actions
            if action.flags]


def names(actions):
    return [action.name
            for action in actions]


def nested(groups):
    return [item.name for group in groups
            for item in group.items]


def one_line(actions, prefix):
    kept = [line for line in actions if not line.startswith(prefix)]
    return kept, prefix
