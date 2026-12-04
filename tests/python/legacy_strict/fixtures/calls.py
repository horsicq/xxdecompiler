# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def expand(target, lead, tail, keywords):
    return target(lead, *tail, **keywords)


def expand_twice(target, left, right):
    return target(*left, *right)


def keywords_only(target, keywords):
    return target(**keywords)


def merged_keywords(target, left, right):
    return target(**left, **right)


def explicit_empty(target, keywords):
    return target(*(), **keywords)


def literal_keywords(target, value):
    return target(**{'label': value})


def named_after_star(target, more, value):
    return target(*more, label=value)


def two_literal_keywords(target, left, right):
    return target(**{'label': left, 'rank': right})


def empty_literal_keywords(target):
    return target(**{})


def tuple_display(target, lead, tail, keywords):
    return target(*(*(lead,), *tail), **keywords)
