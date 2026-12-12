# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K96: for loops over try/except whose handler continues and whose normal
# path returns, and returns inside for loops of code with exception entries.
def first_open(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        return handle
    raise OSError('nothing to open')

def first_open_none(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        return handle

def first_value(items, convert):
    for item in items:
        try:
            value = convert(item)
        except ValueError:
            value = None
        if value:
            return value
    return None

def early_exit(items, probe):
    for item in items:
        if item:
            return item
        try:
            probe(item)
        except KeyError:
            pass

def two_handlers(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        except ValueError:
            continue
        return handle

def bare_handler(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except:
            continue
        return handle

def tested_return(names, opener, use):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        if handle:
            return handle
        use(handle)

def plain_return(items, probe):
    for item in items:
        return item + 1
    try:
        probe()
    except KeyError:
        pass

# Near misses: an else suite, a break handler, a named handler, a finally
# suite, a with block before the return, a handler return.
def with_else(names, opener, use):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        else:
            use(handle)
        return handle

def break_handler(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            break
        return handle
    return None

def named_handler(names, opener, log):
    for name in names:
        try:
            handle = opener(name)
        except OSError as exc:
            log(exc)
            continue
        return handle

def with_finally(names, opener, done):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        finally:
            done()
        return handle

def with_block(items):
    for item in items:
        with item:
            pass
        if item:
            return item

def handler_return(items, probe):
    for item in items:
        try:
            probe(item)
        except KeyError:
            return item
