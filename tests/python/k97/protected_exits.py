# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97 fixture: tests before a terminal try whose false edges reach implicit `return None` copies."""


def close(stream):
    if stream.raw is not None and not stream.closed:
        try:
            stream.flush()
        except OSError:
            pass


def feed(reader, data):
    if reader.transport is not None and not reader.paused and len(data) > reader.limit:
        try:
            reader.pause()
        except NotImplementedError:
            reader.transport = None


def release(lock, owner):
    if lock.held or owner.waiting:
        try:
            lock.release()
        except RuntimeError:
            pass


def shutdown(proc):
    if proc.alive and proc.code is None:
        try:
            proc.kill()
        except ProcessLookupError:
            proc.code = -1
        except OSError:
            pass
