# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def classify_handler(action, value):
    try:
        action(value)
    except ValueError:
        if value == 1:
            action('one')
        elif value == 2:
            action('two')
        else:
            action('other')
        action('done')
    return value

def compound_handler(action, a, b, c):
    try:
        action()
    except ValueError:
        if not a or not b or not c:
            action('yes')
        else:
            action('no')
        action('done')
    return a

def handler_for(action, values):
    try:
        action()
    except ValueError:
        for value in values:
            if value:
                action(value)
            else:
                action(None)
        action('done')
    return values

def handler_named(action, value):
    try:
        action()
    except ValueError as problem:
        if value:
            action(problem)
        elif action('retry'):
            action('retrying')
        else:
            action('skip')
        action('done')
    return value

def handler_continue(action, values):
    for value in values:
        try:
            action(value)
        except ValueError:
            if value:
                action('again')
                continue
            action('done')
    return values

def handler_two(action, a, b, c):
    try:
        action()
    except ValueError:
        if a and b or c:
            action('first')
        action('end')
    except TypeError:
        if a or b and c:
            action('second')
        action('end')
    return a

def compound_named(action, a, b, c):
    try:
        action()
    except ValueError as problem:
        if not a or not b or not c:
            action(problem)
        else:
            action(None)
        action('done')
    return a
