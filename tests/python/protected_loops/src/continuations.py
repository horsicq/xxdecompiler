# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute this module.
def until_empty(fetch):
    while True:
        try:
            item = fetch()
        except KeyError:
            return
        item.visit()


def until_failure(fetch, emit):
    while True:
        try:
            value = fetch()
        except LookupError:
            return 7
        emit(value)


def until_break(fetch):
    while True:
        try:
            item = fetch()
        except KeyError:
            break
        item.visit()
