# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Decorated definitions whose folded default tuples span several lines."""
import functools


def mark(function):
    return function


@mark
def create(owner, incoming, outgoing, server=False,
           host=None, session=None, context=None):
    return owner, incoming, outgoing, server, host, session, context


@mark
@functools.wraps(create)
def spread(first=1,
           second=2,
           third=3,
           *rest,
           flag=False):
    return first, second, third, rest, flag


class Service:
    @classmethod
    def build(cls, registry, address, key, serializer, writer,
              initializer=None, arguments=()):
        return cls, registry, address, key, serializer, writer, initializer, arguments

    @staticmethod
    def tune(
        level=1, verbose=False,
        prefix='',
        suffix='',
    ):
        return level, verbose, prefix, suffix
