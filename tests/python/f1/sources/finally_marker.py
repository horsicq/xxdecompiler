# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# F1: a pass or continue that ends a try/finally body (its line marker precedes the finally copy).
# Compiled and compared only, never executed.


def try_in_finally_body(jobs, run, log):
    for job in jobs:
        try:
            try:
                run(job)
            except KeyError:
                pass
            continue
        finally:
            log(job)


def call_continue_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            continue
        finally:
            log(job)


def call_pass_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            pass
        finally:
            log(job)


def if_pass_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            pass
        finally:
            log(job)


def if_continue_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            continue
        finally:
            log(job)


def if_continue_finally_more(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            continue
        finally:
            log(job)
        run(log)


def if_break_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            break
        finally:
            log(job)


def plain_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        finally:
            log(job)


def pass_in_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        finally:
            pass
            log(job)


def no_loop_pass_finally(job, run, log):
    try:
        if job:
            run(job)
        pass
    finally:
        log(job)


def nested_raise(load, note):
    global flag
    flag = True
    try:
        from zlib import decompress
    except Exception:
        note('unavailable')
        raise ValueError('no')
    finally:
        flag = False
    note('ok')
    return decompress


def nested_pass(load, note):
    try:
        load()
    except Exception:
        note('unavailable')
    finally:
        note(0)


def nested_pass_after(load, note):
    try:
        try:
            load()
        except Exception:
            note('unavailable')
        pass
    finally:
        note(0)
