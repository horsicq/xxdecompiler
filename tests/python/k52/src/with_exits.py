# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Context-manager suites that end in a try or always return a value."""


def save_text(log, stream, text):
    with stream:
        try:
            stream.write(text)
        except OSError as error:
            log.error("cannot write %s", error)
    log.debug("saved")


def count_up(registry, key):
    with registry.mutex:
        try:
            registry.counts[key] += 1
        except KeyError as missing:
            registry.restore(missing)


def write_quietly(stream, text):
    with stream:
        try:
            stream.write(text)
        except OSError:
            pass


def close_all(guard, items):
    with guard:
        for item in items:
            item.close()
        try:
            guard.commit()
        except RuntimeError:
            guard.rollback()


def reraise_all(guard, waiter, made):
    with guard:
        try:
            waiter.wait()
        except (SystemExit, KeyboardInterrupt):
            raise
        except BaseException:
            made.close()
            raise
    return made


def read_or_false(path):
    with open(path) as stream:
        return stream.read()
    return False


def listing(root, quiet):
    with quiet(Exception):
        return root.names()
    with quiet(Exception):
        return root.packed_names()
    return []


def stamp(root, quiet, cache):
    with quiet(OSError):
        return root.stat().modified
    cache.clear()


def nested_managers(options, items):
    with options.source as source:
        try:
            with options.target as target:
                for item in items:
                    target.write(source.convert(item))
        except ValueError as error:
            raise SystemExit(error)
