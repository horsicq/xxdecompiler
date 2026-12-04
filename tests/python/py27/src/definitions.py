# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
class Bare:
    """old style docstring"""
    value = 1
@decorate
class Derived(Base):
    """new style docstring"""
    def method(self, value=1):
        return value
def factory(seed):
    class Captured(object):
        def method(self):
            return seed
    def inner(a=1, *args, **kwargs):
        return seed, a, args, kwargs
    callback = lambda a=2: (seed, a)
    return Captured, inner, callback
def tuple_parameters(a, (b, (c, d)), default=1, *args, **kwargs):
    return a, b, c, d, default, args, kwargs
def generator(values):
    try:
        for value in values:
            yield value
    except E, error:
        yield error
    finally:
        cleanup()
    return
expression = (value + 1 for value in values if value)
def nested_expression(values):
    return (value * 2 for value in values)
