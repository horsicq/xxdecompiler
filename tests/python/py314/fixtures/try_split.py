# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outside(source, sink):
    try:
        method = source.read
    except AttributeError:
        raise TypeError(source)
    data = method()
    total = sink + data
    sink.write(total)
    return sink.flush()


def inside(source, sink):
    try:
        method = source.read
    except AttributeError:
        raise TypeError(source)
    else:
        data = method()
    total = sink + data
    sink.write(total)
    return sink.flush()


def returning(source):
    try:
        method = source.read
    except AttributeError:
        return None
    return method()
