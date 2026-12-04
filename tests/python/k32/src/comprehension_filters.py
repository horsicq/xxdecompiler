# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def truth_filter(values):
    return [value
            for value in values
            if value]


def none_filter(values):
    return [value
            for value in values
            if value is not None]


def combined_filter(values, excluded):
    return [value
            for value in values
            if value and value is not excluded]


def unpack_filter(pairs):
    return {key: value
            for key, value in pairs
            if value is not None}


def chained_filters(values):
    return [value for value in values if value is not None if value]
