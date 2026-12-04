# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def unpack_after_name(provider):
    whole = left, right = provider()
    return whole, left, right


def unpack_before_name(provider):
    left, right = whole = provider()
    return whole, left, right


def nested_targets(provider):
    whole = left, (middle, right) = provider()
    return whole, left, middle, right


def starred_targets(provider):
    left, *tail = whole = provider()
    return whole, left, tail


def two_unpack_targets(provider):
    left, right = first, second = provider()
    return left, right, first, second


def effectful_target(provider, owner):
    owner().value = head, *tail = provider()
    return head, tail
