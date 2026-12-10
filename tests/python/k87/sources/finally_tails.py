# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87: suites that end a finally statement or a handler: nested handler
epilogues, a finally suite that cannot reach its end and an else suite inside
a finally statement. Compile only."""


def reload_cache(store, key):
    try:
        store.load(key)
    except:
        store.reset(key)
        try:
            store.rebuild(key)
        except:
            store.drop(key)


def reload_and_log(store, key, log):
    try:
        store.load(key)
    except:
        store.reset(key)
        try:
            store.rebuild(key)
        except:
            store.drop(key)
    log.append(key)


def reload_typed(store, key):
    try:
        store.load(key)
    except KeyError:
        store.reset(key)
        try:
            store.rebuild(key)
        except ValueError:
            store.drop(key)


def close_strict(handle, name):
    try:
        handle.flush(name)
        return handle.size
    finally:
        raise RuntimeError(name)


def close_checked(handle, name, items):
    try:
        for item in items:
            handle.write(item)
    finally:
        if handle.broken:
            raise RuntimeError(name)
        raise ValueError(name)


def commit(journal, entry, log):
    try:
        journal.write(entry)
    except:
        log.append(entry)
    else:
        journal.sync(entry)
    finally:
        journal.close()
    log.append(journal)


def commit_typed(journal, entry, log):
    try:
        try:
            journal.write(entry)
        except OSError as error:
            log.append(error)
        else:
            journal.sync(entry)
            log.append(entry)
    finally:
        journal.close()


def commit_all(journal, entries, log):
    for entry in entries:
        try:
            journal.write(entry)
        except:
            log.append(entry)
            continue
        else:
            journal.sync(entry)
        finally:
            journal.close()
    return log


def commit_last(journal, entry):
    try:
        journal.write(entry)
    except:
        return None
    else:
        journal.sync(entry)
    finally:
        journal.close()


def release(lock, log):
    try:
        lock.acquire()
    finally:
        try:
            lock.release()
        except:
            log.append(lock)


def release_typed(lock, log):
    try:
        lock.acquire()
        log.append(lock)
    finally:
        try:
            lock.release()
        except RuntimeError:
            log.append(lock)
        log.append(None)


def release_nested(lock, log):
    try:
        lock.acquire()
    finally:
        try:
            lock.release()
        except:
            try:
                lock.reset()
            except:
                log.append(lock)
