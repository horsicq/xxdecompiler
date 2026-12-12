# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97 fixture: a try statement whose suite is a `while True:` loop."""


def serve(server):
    try:
        while True:
            server.handle()
    except KeyboardInterrupt:
        server.close()


def read_all(stream, out):
    try:
        while True:
            line = stream.readline()
            if not line:
                break
            out.append(line)
    except EOFError:
        pass
    return out


def follow(log):
    try:
        while True:
            entry = log.next()
            log.show(entry)
    finally:
        log.close()


def poll(device):
    device.open()
    try:
        while True:
            if device.ready():
                return device.value()
            device.wait()
    except TimeoutError:
        return None
