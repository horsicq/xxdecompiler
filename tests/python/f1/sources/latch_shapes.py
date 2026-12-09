# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# F1: with, while, match and nested shapes around a loop latch, with and without a trailing continue.
# Compiled and compared only, never executed.


def with_x(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)
            continue


def with_y(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)
            pass
        continue


def with_z(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)


def with_only_continue(jobs, run, log):
    for job in jobs:
        with log:
            continue


def with_call_continue(jobs, run, log):
    for job in jobs:
        with log:
            run(job)
            continue


def with_call_after(jobs, run, log):
    for job in jobs:
        with log:
            run(job)
        continue


def with_as_after(jobs, run, log):
    for job in jobs:
        with log as held:
            run(held)
        continue


def with_two_after(jobs, run, log):
    for job in jobs:
        with log, run:
            run(job)
        continue


def with_in_if_after(jobs, run, log):
    for job in jobs:
        if job:
            with log:
                run(job)
            continue


def with_try_after(jobs, run, log):
    for job in jobs:
        with log:
            try:
                run(job)
            except KeyError:
                pass
        continue


def try_with_after(jobs, run, log):
    for job in jobs:
        try:
            with log:
                run(job)
        except KeyError:
            pass
        continue


def with_mid(jobs, run, log):
    for job in jobs:
        if job:
            with log:
                run(job)
            continue
        log(job)


def while_plain(jobs, run, log):
    while jobs:
        run(jobs)
        continue


def while_if_c(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
        continue


def while_if_n(jobs, run, log):
    while jobs:
        if run:
            log(jobs)


def while_else_c(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
        else:
            run(jobs)
        continue


def while_try_c(jobs, run, log):
    while jobs:
        try:
            run(jobs)
        except KeyError:
            pass
        continue


def while_try_n(jobs, run, log):
    while jobs:
        try:
            run(jobs)
        except KeyError:
            pass


def while_nested_c(jobs, run, log):
    for job in jobs:
        while job:
            if run:
                log(job)
            continue


def while_and_c(jobs, run, log):
    while jobs and run:
        if log:
            log(jobs)
        continue


def while_not_c(jobs, run, log):
    while not jobs:
        if log:
            log(jobs)
        continue


def while_cmp_c(jobs, run, log):
    while jobs < run:
        if log:
            log(jobs)
        continue


def while_true_break(jobs, run, log):
    while True:
        if run:
            break
        continue


def while_true_try_else(jobs, run, log):
    while True:
        try:
            run(jobs)
        except KeyError:
            pass
        else:
            log(jobs)
        continue


def while_true_nested(jobs, run, log):
    for job in jobs:
        while True:
            if job:
                run(job)
            continue


def while_one_if(jobs, run, log):
    while 1:
        if run:
            log(jobs)
        continue


def for_in_while(jobs, run, log):
    while jobs:
        for job in jobs:
            if job:
                run(job)
            continue
        continue


def match_case_c(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
            case 2:
                log(job)
            case _:
                pass
        continue


def match_seq_c(jobs, run, log):
    for job in jobs:
        match job:
            case [a, b]:
                run(a)
            case _:
                log(job)
        continue


def try_else_only(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            log(job)
        else:
            continue
        continue


def try_handler_c(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            log(job)
            continue
        log(run)
        continue


def try_nested_c(jobs, run, log):
    for job in jobs:
        try:
            try:
                run(job)
            except KeyError:
                pass
        except ValueError:
            pass
        continue


def try_nested_inner_c(jobs, run, log):
    for job in jobs:
        try:
            try:
                run(job)
            except KeyError:
                pass
            continue
        except ValueError:
            pass


def try_in_handler_c(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            try:
                log(job)
            except ValueError:
                pass
            continue


def try_in_else_c(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass
        else:
            try:
                log(job)
            except ValueError:
                pass
            continue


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


def try_return_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            return job
        continue


def try_raise_body(jobs, run, log):
    for job in jobs:
        try:
            raise job
        except KeyError:
            pass
        continue


def try_break_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            break
        continue


def try_loop_else(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass
        continue
    else:
        log(jobs)


def if_not(jobs, run, log):
    for job in jobs:
        if not job:
            run(job)
        continue


def if_is_none(jobs, run, log):
    for job in jobs:
        if job is None:
            run(job)
        continue


def if_chain(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        if log:
            log(job)
        continue


def if_deep(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                if log:
                    log(job)
        continue


def if_deep_inner(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                if log:
                    log(job)
                continue


def if_else_inner_c(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        else:
            if log:
                log(job)
            continue


def if_else_first_c(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                log(job)
            continue
        else:
            run(job)


def if_walrus(jobs, run, log):
    for job in jobs:
        if (held := run(job)):
            log(held)
        continue


def assign_cond(jobs, run, log):
    for job in jobs:
        held = run if job else log
        continue


def for_tuple(jobs, run, log):
    for a, b in jobs:
        if a:
            run(b)
        continue


def for_enumerate(jobs, run, log):
    for index, job in enumerate(jobs):
        if index:
            run(job)
        continue


def gen_loop(jobs, run, log):
    for job in jobs:
        if job:
            yield job
        continue


async def async_loop(jobs, run, log):
    async for job in jobs:
        if job:
            await run(job)
        continue


async def async_with_after(jobs, run, log):
    for job in jobs:
        async with log:
            run(job)
        continue


async def async_try(jobs, run, log):
    async for job in jobs:
        try:
            await run(job)
        except KeyError:
            pass
        continue


def lambda_body(jobs, run, log):
    for job in jobs:
        if job:
            run(lambda: job)
        continue


def del_last(jobs, run, log):
    for job in jobs:
        if job:
            del job
        continue


def return_arm(jobs, run, log):
    for job in jobs:
        if job:
            return job
        continue


def raise_arm(jobs, run, log):
    for job in jobs:
        if job:
            raise job
        continue


def break_arm(jobs, run, log):
    for job in jobs:
        if job:
            break
        continue


def continue_arm(jobs, run, log):
    for job in jobs:
        if job:
            continue
        continue


def only_continue(jobs, run, log):
    for job in jobs:
        continue


def call_continue(jobs, run, log):
    for job in jobs:
        run(job)
        continue


def module_like(jobs, run, log):
    for job in jobs:
        if job:
            import os
        continue


class Holder:
    for job in ():
        if job:
            job()
        continue


def try_in_if_after(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except KeyError:
                pass
        continue


def try_in_else_after(jobs, run, log):
    for job in jobs:
        if job:
            log(job)
        else:
            try:
                run(job)
            except KeyError:
                pass
        continue


def try_in_with_after(jobs, run, log):
    for job in jobs:
        with log:
            try:
                run(job)
            except KeyError:
                pass
        continue


def try_in_loop_after(jobs, run, log):
    for job in jobs:
        for part in job:
            try:
                run(part)
            except KeyError:
                pass
        continue


def break_in_try_after(jobs, run, log):
    for job in jobs:
        for part in job:
            if part:
                break
        try:
            run(job)
        except KeyError:
            pass
        continue


def with_no_continue_try(jobs, run, log):
    for job in jobs:
        with log:
            run(job)


def loop_break_no_continue(jobs, run, log):
    for job in jobs:
        for part in job:
            if part:
                break


def match_no_continue(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
            case 2:
                log(job)


def try_no_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass


def elif_no_continue(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        elif log:
            log(job)
        else:
            run(log)
