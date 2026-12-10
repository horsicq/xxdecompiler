# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87: with statements whose suite returns a constant or raises before
statements behind the with, and a with statement inside a try statement with
a bare handler. Compile only."""


def first_size(stream, log):
    with stream:
        return 4
    log.append(stream)


def first_name(stream, log):
    with stream as handle:
        handle.check()
        return 'name'
    log.append(stream)
    return None


def refuse(stream, log):
    with stream:
        raise ValueError(stream)
    log.append(stream)


def refuse_named(stream, log):
    with stream as handle:
        handle.check()
        raise ValueError(handle)
    log.append(stream)
    return log


def guarded(stream, log):
    try:
        with stream:
            log.append(stream)
    except:
        log.append(None)
    log.append(log)


def guarded_named(stream, log):
    try:
        with stream as handle:
            handle.read()
            log.append(handle)
    except:
        log.append(None)
        return log
    return None
