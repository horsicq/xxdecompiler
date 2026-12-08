# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K82: try statements that end a loop body; their clause exits are threaded
# to the loop header.


def attempt(jobs, run):
    for job in jobs:
        try:
            pass
        except KeyError:
            run(job)
        except:
            raise


def keep_going(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except ValueError as error:
            log(error)
        else:
            log(job)


def settle(jobs, run, log):
    for job in jobs:
        if job:
            if not log:
                try:
                    run(job)
                except AttributeError:
                    pass
                else:
                    log(job)
                continue


def classify(jobs, ready):
    for job in jobs:
        if not ready(job):
            continue
        try:
            value = job()
            if value:
                if job.count:
                    job.count -= 1
                else:
                    return (job, True)
        except:
            return (job, False)
    return (None, None)


def worker(queue, put):
    while True:
        item = queue.get()
        if item is None:
            return
        try:
            result = item()
        except BaseException as error:
            put(error)
        else:
            put(result)


def drain(jobs, ready):
    for job in jobs:
        if not job.mode:
            if job.count:
                job.count -= 1
                continue
            else:
                return (job, True)
        else:
            try:
                if ready(job):
                    job.count += 1
            except:
                return (job, False)
    return (None, None)
