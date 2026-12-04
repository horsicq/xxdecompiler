# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def terminal(flag, sink):
    """Keep the falloff literal after both arms."""
    if flag:
        sink(17)
    else:
        sink(23)


def guarded(flag, sink):
    """A terminal alternative belongs to this branch."""
    if flag:
        sink(31)
    else:
        raise ValueError(47)


def nested(first, second, sink):
    if first:
        sink(53)
        if second:
            sink(59)
        else:
            sink(61)
    else:
        sink(67)


def typed_constants(flag, sink):
    """Constant keys distinguish types and signed zero."""
    if flag:
        sink(False)
        sink(0)
        sink(0.0)
        sink(-0.0)
        sink(b'x')
        sink('x')
        sink(flag in {31, 37})
    else:
        sink((41, 43))
