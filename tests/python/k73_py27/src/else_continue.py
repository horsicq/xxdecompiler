# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def filter_for(items):
    for item in items:
        if item:
            process(item)
        else:
            continue
        finish(item)

def filter_while(items):
    while items:
        if not ready(items):
            process(items)
        else:
            continue
        finish(items)
