# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79 fixture (none_while): original examples; compiled, never executed."""


def clear_frames(tb):
    while tb is not None:
        try:
            tb.tb_frame.clear()
        except RuntimeError:
            pass
        tb = tb.tb_next


def last_live(node, limit):
    found = None
    while node is not None:
        try:
            value = node.load()
        except KeyError:
            node = node.parent
            continue
        if value > limit:
            break
        found = value
        node = node.parent
    return found


def drain(queue, sink):
    item = queue.pop()
    while item is None:
        try:
            item = queue.refill()
        except EOFError:
            return False
        sink.note(item)
    sink.close()
    return True
