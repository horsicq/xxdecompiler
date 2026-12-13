# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K101 fixture: negated identity/membership decisions ("if not (a in b)") in code with protected regions,
closures and generator expressions."""


class Registry:
    def add(self, item, lock):
        with lock:
            if not (item in self.items):
                self.items.append(item)

    def drop(self, item):
        if not item in self.items:
            return False
        try:
            self.items.remove(item)
        except ValueError:
            return False
        return True

    def shared(self, other):
        return [value for value in other if value in self.items]

    def common(self, other):
        return (value for value in other if value in self.items)

    def distinct(self, other):
        return {value for value in other if value is not self.marker}

    def lookup(self, key, default):
        if not (key is self.marker):
            try:
                return self.table[key]
            except KeyError:
                pass
        return default
