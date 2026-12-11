# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K94 fixture: 3.14 borrowed loads after try suites (compile only)."""


class Node:
    def describe(self, label):
        try:
            name = self.name
        except AttributeError:
            return '<%s>' % label
        else:
            return '<%s name=%r>' % (label, name)

    def width(self, size):
        try:
            text = self.text
        except AttributeError:
            return None
        else:
            return f'{text!r:>10} {size!s}'

    def check(self, *, strict=True):
        if strict:
            return self.verify(self)
        try:
            return self.probe(self.stat(strict=strict).mode)
        except (OSError, ValueError):
            return False

    def tail(self, items, count):
        try:
            items = items[count:]
        except TypeError:
            raise ValueError(count)
        return items

    def walk(self, parts, sep):
        try:
            for part in parts:
                sep = part.strip(sep)
        except AttributeError:
            raise
        return sep

    def lookup(self, key):
        try:
            return super().lookup(key)
        except KeyError:
            return None


def exists(path, fd):
    if fd is None:
        return path.exists()
    try:
        path.stat(fd=fd)
    except OSError:
        return False
    else:
        return True


def spawn(command, runner, env):
    try:
        found = runner.which(command)
        if found is None:
            return None
        proc = runner.start(found, stdout=runner.PIPE, env=env)
        return proc.wait()
    except OSError:
        return None


def spawn_lines(command, runner, env):
    try:
        found = runner.which(command)
        if found is None:
            return None
        proc = runner.start(found,
                            stdout=runner.PIPE, env=env)
        return proc.wait()
    except OSError:
        return None
