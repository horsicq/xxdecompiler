# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K85: jumps aimed at a loop header or a loop latch (for, while, try, with, finally;
# 3.6-3.14 syntax). Compiled and compared only, never executed.


def keep_marked(items, marked, emit):
    for item in items:
        if marked(item):
            emit(item)


def keep_marked_continue(items, marked, emit):
    for item in items:
        if not marked(item):
            continue
        emit(item)


def keep_both(items, first, second):
    for item in items:
        if first and second:
            first(item)
        continue


def keep_nested(items, first, second):
    for item in items:
        if first:
            if second:
                first(item)
            continue
        second(item)


def keep_two_continues(items, first, second):
    for item in items:
        if item:
            if second:
                first(item)
            continue
        if first:
            second(item)
        continue


def defer_each(items, register):
    for item in items:
        if item:
            register(lambda: item)
        continue


def lookup_each(self, names):
    for name in names:
        found = self.find(name)
        if not found or not callable(getattr(self, name)):
            continue
        self.table[found.group('key')] = None


def drain(queue, handle):
    while queue:
        try:
            handle(queue)
        except LookupError:
            pass


def drain_skip(queue, handle, note):
    while queue and handle:
        if note:
            note(queue)
        continue


def drain_else(queue, handle, note):
    while queue:
        if handle:
            note(queue)
        else:
            handle(queue)
        continue


def guarded(first, second, close):
    try:
        if first and second:
            return 1
    finally:
        close(first)


def guarded_pass(first, second, close):
    try:
        if first and second:
            return 1
        pass
    finally:
        close(first)


def guarded_nested(first, second, close):
    try:
        if first:
            if second:
                return 1
            pass
    finally:
        close(first)


def nested_report(task, stream):
    try:
        try:
            task.run(stream)
        except KeyError as error:
            task.report(error)
        else:
            task.done()
        pass
    finally:
        stream.close()
    return stream


def nested_quiet(load, note):
    try:
        try:
            load()
        except Exception:
            note('missing')
        pass
    finally:
        note(0)


def try_skip(items, run, note):
    for item in items:
        if item:
            try:
                run(item)
            except AttributeError:
                pass
            continue
        note(item)


def try_skip_else(items, run, note):
    for item in items:
        if item:
            try:
                run(item)
            except AttributeError:
                pass
            continue
        else:
            note(item)


def try_nested_skip(items, run, note):
    for item in items:
        try:
            try:
                run(item)
            except KeyError:
                pass
        except ValueError:
            pass
        continue


def try_quiet(items, run, note):
    for item in items:
        if item:
            if not note:
                try:
                    run(item)
                except AttributeError:
                    pass
                else:
                    note(item)


def with_each(items, lock, run):
    for item in items:
        with lock:
            if item:
                run(item)
            continue


def with_branch(items, lock, run):
    for item in items:
        if item:
            with lock:
                run(item)
            continue
        run(item)


def inner_while(items, run):
    for item in items:
        while item:
            run(item)
        continue
