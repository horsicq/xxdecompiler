# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def folded():
    return 17 if True else 23


def conditional(flag):
    return 29 if flag else 31


def with_doc(flag):
    """Keep the docstring slot before folded returns."""
    return 'yes' if flag else 'no'


def comparison(flag):
    return flag is None if flag else False


def nested(flag, other):
    if flag:
        return 37 if other else 41
    return 43


folded_lambda = lambda: 47 if True else 53
