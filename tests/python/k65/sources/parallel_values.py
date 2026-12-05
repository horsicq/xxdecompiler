# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
class Record:

    def __init__(self, name, size, kind):
        self.name, self.size, self.kind = name, size, kind

    def swap(self, left, right, middle):
        left, middle, right = right, left, middle
        return left, middle, right

    def store(self, table, key, value):
        table[key], self.size, last = value, key + 1, -value
        return last


def rotate(first, second, third):
    first, second, third = second, third, first
    return first * second - third
