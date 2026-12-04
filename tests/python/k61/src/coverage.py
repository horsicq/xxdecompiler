# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original exception-coverage fixtures. Compile only."""


def return_edges(flag, service):
    try:
        if flag:
            service.open()
            return
        service.flush()
    except OSError:
        service.reset()
        raise


def manager_exit(service):
    with service:
        return service.read()


def nested_handlers(service):
    try:
        try:
            service.read()
        except KeyError:
            service.reset()
        service.flush()
    except OSError:
        service.close()


def finally_exit(service):
    try:
        service.read()
    finally:
        service.close()


def literal_return(reader):
    try:
        value = reader.next()
        reader.check(value)
    except OSError:
        return 5
    return 7


def inline_values(items):
    return [item + 1 for item in items if item]


def delegation(items):
    yield from items
