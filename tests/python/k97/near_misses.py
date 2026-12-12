# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97 fixture: near misses of the K97 rules that must stay refused (one fact each)."""


def break_in_handler(name, path):
    head, tail = path.split(name)
    while head and tail:
        try:
            path.remove(head)
        except OSError:
            break
        head, tail = path.split(head)


def tests_after_try(conn, sock):
    try:
        n = sock.send(conn.buffer)
    except BlockingIOError:
        pass
    else:
        if not conn.buffer:
            if conn.closing:
                conn.lost()
            elif conn.eof:
                sock.shutdown()


def return_in_with(lock, items):
    with lock:
        for item in items:
            if item:
                return item


def try_finally_after_tests(stream):
    if stream.raw is not None and not stream.closed:
        try:
            stream.flush()
        finally:
            stream.raw.close()


def return_from_inner_loop(rows):
    try:
        for row in rows:
            for cell in row:
                if cell:
                    return cell
    except IndexError:
        pass


def read_zones(source, zones):
    # The with's normal exit is the last jump the try's entry covers; it targets the try's own exit jump after the
    # with cleanup, not a loop header (K97 covered-exit rule must not refuse it).
    try:
        with source.open('r') as f:
            for zone in f:
                zone = zone.strip()
                if zone:
                    zones.add(zone)
    except (ImportError, FileNotFoundError):
        pass
    return zones
