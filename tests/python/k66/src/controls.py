# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I6-era control shapes next to the K52 fixtures (compile-only seeds)."""


def stamp_none(root, quiet):
    with quiet(OSError):
        return root.stat().modified


def write_then(stream, text):
    with stream:
        try:
            stream.write(text)
        except OSError:
            pass
        stream.flush()


def insert_plain(editor, index, text):
    try:
        if editor.before(index, 'mark'):
            editor.bell()
    except LookupError:
        pass
    editor.insert(index, text)


def pick_plain(reader):
    try:
        value = reader.next()
        reader.check(value)
    except (ValueError, TypeError):
        return 6
    return 7


def step_plain(worker, stream):
    try:
        worker.run(stream)
        worker.finish()
    finally:
        stream.close()


def pre_branch(flag, root, quiet, cache):
    if flag:
        root.touch()
    with quiet(OSError):
        return root.stat().modified
    cache.clear()


def loop_return(items, quiet, cache):
    for item in items:
        with quiet(OSError):
            return item.stat()
        cache.clear(item)
    return cache


def early(state, link):
    try:
        if state == 1:
            link.open()
            return
        link.flush()
    except OSError:
        link.reset()
        raise


def if_try(worker, stream):
    if stream:
        try:
            worker.run(stream)
        except KeyError:
            worker.recover()
    worker.finish()


def nest(a):
    try:
        try:
            a.x()
            a.y()
        except KeyError:
            a.r()
        a.z()
    except OSError:
        a.e()
