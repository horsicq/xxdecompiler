# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K95 fixture: nested ifs that fall off the end of a function (3.10/3.11 copies)."""


def add_tag(self, tag):
    """Add a tag."""
    if isinstance(tag, str):
        if tag not in self.tags:
            self.tags.append(tag)
    else:
        raise TypeError('tag must be a string: %s' % type(tag))


def report(self, out, example):
    """Report an example."""
    if self.verbose:
        if example.want:
            out('Trying:\n' + example.source)
        else:
            out('Nothing expected\n')


def explicit_tag(self, tag):
    """Near miss: an explicit return None of its own."""
    if isinstance(tag, str):
        if tag not in self.tags:
            self.tags.append(tag)
            return None
    else:
        raise TypeError('tag must be a string: %s' % type(tag))


def one_line(self, file):
    """Near miss: a one-line early return."""
    if self.done: return
    limit = self.limit
    if limit and file.tell() > limit:
        self.roll()
