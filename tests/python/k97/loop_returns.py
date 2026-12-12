# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97 fixture: `return value` from a for loop that runs inside a try statement."""


def first_match(items, wanted):
    try:
        for item in items:
            if item.name == wanted:
                return item
    except AttributeError:
        pass


def first_ready(jobs):
    try:
        for job in jobs:
            if job.ready():
                return job
    finally:
        jobs.close()


def lookup(table, keys):
    try:
        for key in keys:
            value = table.get(key)
            if value is not None:
                return value
    except TypeError:
        return None
    return table.default


def find_line(lines, prefix, log):
    log.start()
    try:
        for line in lines:
            if line.startswith(prefix):
                return line
    except UnicodeError:
        log.error()
