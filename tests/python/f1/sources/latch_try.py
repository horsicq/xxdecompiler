# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# F1: a trailing continue that another exit of the loop body targets (try, with, if, match, nested loops).
# Compiled and compared only, never executed.


def try_else(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        else:
            log(job)
        continue


def try_plain(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        continue


def try_named(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError as error:
            log(error)
        continue


def try_two(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        except KeyError:
            log(job)
        continue


def try_bare(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except:
            pass
        continue


def try_in_if(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue


def try_in_if_else(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
        else:
            log(job)


def try_then_more(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
        log(job)


def try_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        finally:
            log(job)
        continue


def try_except_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass
        finally:
            log(job)
        continue


def with_plain(jobs, run, log):
    for job in jobs:
        with job:
            run(job)
        continue


def with_named(jobs, run, log):
    for job in jobs:
        with job as held:
            run(held)
        continue


def if_plain(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        continue


def if_else(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        else:
            log(job)
        continue


def if_nested(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue


def if_nested_else(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            else:
                log(job)
            continue


def if_elif(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        elif log:
            log(job)
        continue


def if_arms_jump(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                continue
            else:
                break
        continue


def if_arms_return(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                return 1
            else:
                return 2
        continue


def if_and(jobs, run, log):
    for job in jobs:
        if job and run:
            log(job)
        continue


def if_or(jobs, run, log):
    for job in jobs:
        if job or run:
            log(job)
        continue


def while_try(jobs, run, log):
    while jobs:
        try:
            run(jobs)
        except AttributeError:
            pass
        continue


def while_if(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
        continue


def while_true_try(jobs, run, log):
    while True:
        try:
            run(jobs)
        except AttributeError:
            pass
        continue


def while_true_if(jobs, run, log):
    while True:
        if run:
            log(jobs)
        continue


def nested_inner(jobs, run, log):
    for job in jobs:
        for part in job:
            if part:
                run(part)
            continue
        log(job)


def nested_outer(jobs, run, log):
    for job in jobs:
        for part in job:
            run(part)
        continue


def nested_outer_if(jobs, run, log):
    for job in jobs:
        if job:
            for part in job:
                run(part)
        continue


def nested_while(jobs, run, log):
    for job in jobs:
        while job:
            run(job)
        continue


def nested_both(jobs, run, log):
    for job in jobs:
        for part in job:
            try:
                run(part)
            except KeyError:
                pass
            continue
        continue


def for_else(jobs, run, log):
    for job in jobs:
        for part in job:
            run(part)
        else:
            log(job)
        continue


def loop_break(jobs, run, log):
    for job in jobs:
        for part in job:
            if part:
                break
        continue


def match_plain(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
            case 2:
                log(job)
        continue


def match_default(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
            case _:
                log(job)
        continue


def match_in_if(jobs, run, log):
    for job in jobs:
        if run:
            match job:
                case 1:
                    run(job)
                case 2:
                    log(job)
            continue


def control_no_continue(jobs, run, log):
    for job in jobs:
        if job:
            if not log:
                try:
                    run(job)
                except AttributeError:
                    pass
                else:
                    log(job)


def control_if(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)


def mid_continue(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue
        log(job)


def except_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            continue
        continue


def except_body_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            continue
        except KeyError:
            pass
        continue


def in_try(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            continue
        except KeyError:
            pass


def in_with(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)
            continue


def in_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            if job:
                log(job)
            continue


def in_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        finally:
            if job:
                log(job)
            continue


def two_continues(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue
        if run:
            log(job)
        continue


def async_for(jobs, run, log):
    async def inner():
        async for job in jobs:
            if job:
                run(job)
            continue
    return inner


def comp_if(jobs, run, log):
    for job in jobs:
        if [x for x in job if x]:
            run(job)
        continue


def ternary(jobs, run, log):
    for job in jobs:
        log(run if job else log)
        continue


def boolop(jobs, run, log):
    for job in jobs:
        log(job and run)
        continue


def assert_last(jobs, run, log):
    for job in jobs:
        assert job
        continue
