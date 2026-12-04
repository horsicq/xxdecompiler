# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def try_branch(action, ready):
    if ready:
        try:
            action('try')
        except ValueError:
            action('recover')
    else:
        action('else')

def with_branch(action, manager, ready):
    if ready:
        with manager:
            action('with')
    else:
        action('else')

def explicit_none(action, ready):
    if ready:
        try:
            action('try')
        except ValueError:
            action('recover')
        return None
    action('after')

def nested_branch(action, ready, choice):
    if ready:
        action('first')
        try:
            action('try')
        except ValueError:
            if choice:
                action('recover')
    else:
        action('else')

def cloned_else_tail(action, a, b, c, value):
    if a:
        try:
            action('first')
        except ValueError:
            return
    elif b and c:
        action('second')
    elif value is not None:
        if a:
            action('third')
        elif c:
            action('fourth')
        value.result = None
