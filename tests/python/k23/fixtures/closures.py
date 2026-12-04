# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def parameter_cell(seed):
    def read():
        return seed
    return read

def assigned_cell(seed):
    value = seed + 3
    def update(delta):
        nonlocal value
        value = value + delta
        return value
    return update

class Parent:
    def method(self):
        return 7

class Child(Parent):
    def method(self):
        return super().method()

def nested_class(value):
    class Holder:
        item = value
        def read(self):
            return value
    return Holder
