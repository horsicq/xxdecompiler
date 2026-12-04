# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(items, output):
    for item in items:
        try:
            output.append(item.convert())
        except OSError:
            try:
                if item.available():
                    output.append(item.name)
            except OSError:
                pass

def handler_literal(probe):
    try:
        return probe.value
    except AttributeError:
        try:
            return probe.other
        except AttributeError:
            return False
