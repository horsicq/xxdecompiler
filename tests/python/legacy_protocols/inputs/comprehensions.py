# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def listing(values):
    return [item + 1 for item in values if item]


def setting(values):
    return {item + 1 for item in values if item}


def identity_mapping(values):
    return {item: item for item in values if item}


def nested(values):
    return [item for group in values for item in group if item]
