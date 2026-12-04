# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""OR filters with negated and None-testing terms."""


def public(names, magic):
    return [e for e in names if not e.startswith('_') or magic(e)]


def unchecked(names, check):
    return [e for e in names if e.startswith('_') or not check(e)]


def neither(names, check):
    return [e for e in names if not e.startswith('_') or not check(e)]


def several(rows, check):
    return [r for r in rows if not r.done or r.forced or not check(r)]


def grouped(rows):
    return [r for r in rows if not (r.first and r.second) or r.third]


def mixed(rows, keep):
    return [r for r in rows if r.live if not r.first or r.second in keep]


def missing(rows, keep):
    return {r: 1 for r in rows if r.first is None or r.second not in keep}


def present(rows, keep):
    return {r for r in rows if r.first is not None or not r.second or r in keep}
