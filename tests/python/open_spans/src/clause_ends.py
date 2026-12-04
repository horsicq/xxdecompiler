# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Tests at the end of a protected clause inside a loop."""


def collect(actions, groups, seen, slots):
    for group in groups:
        if not group.members:
            raise ValueError(group)
        if group.hidden:
            continue
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        else:
            end = start + len(group.members)
            if actions[start:end] == group.members:
                seen.update(group.members)
                slots[start, end] = group
    return slots


def collect_flat(actions, groups, seen, slots):
    for group in groups:
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        end = start + len(group.members)
        if actions[start:end] == group.members:
            seen.update(group.members)
            slots[start, end] = group
    return slots


def first_signature(order, build):
    for base in order:
        try:
            text = base.signature_text
        except AttributeError:
            pass
        else:
            if text:
                return build(text)
    return None


def note_signatures(order, build):
    for base in order:
        try:
            text = base.signature_text
        except AttributeError:
            pass
        else:
            if text:
                build(text)
    return None
