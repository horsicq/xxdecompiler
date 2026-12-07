# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79 fixture (else_latch): original examples; compiled, never executed."""


def copy_attributes(target, source, names):
    for name in names:
        try:
            value = getattr(source, name)
        except AttributeError:
            pass
        else:
            setattr(target, name, value)
    return target


def check_classes(classes, key, shadowed, missing):
    for entry in classes:
        if shadowed(entry):
            try:
                value = entry.table[key]
            except KeyError:
                pass
            else:
                entry.hits += 1
                missing.discard(value)
    return missing


def enable_all(numbers, lookup, report):
    for number in numbers:
        try:
            point = lookup(number)
        except ValueError as problem:
            report(problem)
        else:
            point.enable()


def count_hidden(group, seen, lookup):
    hidden = 0
    for action in group.actions:
        seen.add(action)
        if action.help is None:
            hidden += 1
    for name in group.names:
        try:
            value = lookup(name)
        except KeyError:
            pass
        else:
            seen.add(value)
    return hidden


def read_setting(source, names, default):
    try:
        value = source.setting
    except AttributeError:
        pass
    else:
        if value is not None:
            return value
    for name in names:
        try:
            value = source.lookup(name)
        except KeyError:
            pass
        else:
            default = value
    return default
