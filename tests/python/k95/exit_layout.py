# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K95 fixture: if/else spellings of cloned function exits on 3.10-3.13."""


def set_mode(self, mode):
    """Set the mode to 'read' or 'write'."""
    if mode == 'read' or mode == 'write':
        self._mode = mode
    else:
        raise ValueError("mode must be 'read' or 'write': %s" % mode)


def store(self, key, value):
    """Remember a value."""
    if key in self.cache:
        self.cache[key] = value
    else:
        raise KeyError('unknown key: %r' % key)


def lookup_legacy(wide, members):
    """Near miss: the jump of an inner test reaches the shared final exit."""
    if wide == 64:
        member = first_match('wide', members)
        if member:
            return member
    else:
        for name in ['narrow', 'narrow4']:
            member = first_match(name, members)
            if member:
                return member
    return None


def binding(node, name, package=None):
    """Near miss: explicit returns of None and of a value in elif chains."""
    if node.kind == 1 and not package:
        if node.value == name:
            return node
    elif node.kind == 2:
        if package and str(node.first).strip() != package:
            return None
        if node.value == name:
            return node
    return None


def control_two_values(self, key):
    """Control: two different return values keep both returns."""
    if key in self.closed:
        self.log(key)
        return 'closed'
    self.queue(key)
    return 'queued'
