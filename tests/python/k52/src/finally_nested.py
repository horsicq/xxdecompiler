# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Finally suites around nested try statements, and a branching finally."""


def close_if_open(worker, stream):
    try:
        worker.run(stream)
    finally:
        if stream:
            stream.close()
    worker.done()


def guarded_step(worker, stream):
    try:
        if stream:
            try:
                worker.run(stream)
            except KeyError:
                worker.recover()
        worker.finish()
    finally:
        stream.close()


def report_and_raise(worker, stream):
    try:
        worker.run(stream)
    except KeyError as error:
        worker.report(error)
        raise
    finally:
        stream.close()
    return stream


def looped_step(worker, streams):
    for stream in streams:
        try:
            try:
                worker.run(stream)
            except KeyError:
                worker.recover()
            worker.finish()
        finally:
            stream.close()
    return worker
