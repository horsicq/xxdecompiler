# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87 fixture: a try statement whose final suite is `pass` inside another
try statement (compile only)."""


def run_guarded(task, log):
    try:
        try:
            task.run()
        except:
            log.append(1)
        finally:
            pass
    finally:
        log.append(3)


def run_logged(task, log):
    try:
        try:
            task.run()
        except ValueError:
            log.append(1)
        finally:
            pass
    finally:
        try:
            log.pop()
        except:
            pass
