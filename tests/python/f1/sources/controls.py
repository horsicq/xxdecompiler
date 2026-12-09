# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# F1: loop ends without an explicit continue (controls: nothing may be added).
# Compiled and compared only, never executed.


def whichmodule(obj, name, modules, get):
    for module_name, module in modules:
        if (module_name == '__main__'
            or module_name == '__mp_main__'
            or module is None):
            continue
        try:
            if get(module, name)[0] is obj:
                return module_name
        except AttributeError:
            pass
    return '__main__'


def try_if(jobs, run, log):
    for job in jobs:
        try:
            if run(job):
                log(job)
        except AttributeError:
            pass


def try_if_else(jobs, run, log):
    for job in jobs:
        try:
            if run(job):
                log(job)
            else:
                run(log)
        except AttributeError:
            pass


def else_if(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception as error:
            raise TypeError(job) from error
        else:
            if not held:
                log(job)
    return jobs


def else_if_pass(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception:
            pass
        else:
            if not held:
                log(job)
    return jobs


def genexpr_filter(jobs, run, log):
    return run(job for job in jobs
               if job
               if log)


def listcomp_filter(jobs, run, log):
    return [job
            for job in jobs
            if job
            if log(job)]


def listcomp_in_loop(jobs, run, log):
    for job in jobs:
        held = [part
                for part in job
                if part
                if log(part)]
        run(held)


def getter_loop(self, names):
    for getter in names:
        m = self.match(getter)
        if not m or not callable(getattr(self, getter)):
            continue
        self.data[m.group('name')] = None
