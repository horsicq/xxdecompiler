# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def mapping(records):
    return {name: score for name, score in records}


def effectful_mapping(records):
    return {label(record): measure(record) for record in records if record}
