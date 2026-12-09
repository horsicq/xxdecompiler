# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# F1: 3.10 calls whose only argument is a closure lambda, and lambda controls.
# Compiled and compared only, never executed.


def closure_arg(job, run):
    run(lambda: job)


def closure_arg_loop(jobs, run):
    for job in jobs:
        run(lambda: job)


def closure_arg_loop_value(jobs, run):
    for job in jobs:
        held = run(lambda: job)
    return held


def closure_arg_loop_global(jobs):
    for job in jobs:
        print(lambda: job)


def closure_arg_loop_method(jobs, run):
    for job in jobs:
        run.add(lambda: job)


def closure_arg_loop_two(jobs, run):
    for job in jobs:
        run(job, lambda: job)


def closure_def_loop(jobs, run):
    for job in jobs:
        def inner():
            return job
        run(inner)


def lambda_no_continue(jobs, run, log):
    for job in jobs:
        if job:
            run(lambda: job)


def lambda_continue(jobs, run, log):
    for job in jobs:
        if job:
            run(lambda: job)
        continue


def lambda_plain(jobs, run, log):
    for job in jobs:
        run(lambda: job)
