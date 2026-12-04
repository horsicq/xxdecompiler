# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def first_item(items):
    for item in items:
        return item

def first_choice(items, choose):
    for item in items:
        if choose:
            return item
        return None
