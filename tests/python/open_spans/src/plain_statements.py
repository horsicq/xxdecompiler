# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Whole unprotected statements in front of, between and behind protected ones."""


def parse_width(text, limit):
    if not (text.isascii() and text.isdigit()):
        limit.reject(text)
    try:
        width = int(text)
    except ValueError:
        limit.reject(text)
    if not (0 <= width <= limit.top):
        limit.reject(text)
    return width


def single_item(items, fallback=None, error=None):
    cursor = iter(items)
    first = next(cursor, fallback)
    try:
        second = next(cursor)
    except StopIteration:
        pass
    else:
        note = 'expected one item, got {!r} and {!r}'.format(first, second)
        raise error or ValueError(note)
    return first


def step_until(shell, argument):
    if argument:
        try:
            line = int(argument)
        except ValueError:
            shell.complain('bad argument: %r' % argument)
            return
        if line <= shell.frame.line:
            shell.complain('line is behind the current one')
            return
    else:
        line = None
    shell.run_until(shell.frame, line)
    return 1


def probe_stack(net, family, kind):
    if not net.has_six or not hasattr(net, 'PROTO_SIX') or not hasattr(net, 'ONLY_SIX'):
        return False
    try:
        sock = net.open(family, kind)
        sock.configure(net.PROTO_SIX, net.ONLY_SIX, 0)
        return True
    except net.error:
        return False


def build_value(stack, factory, arguments):
    if arguments or not isinstance(factory, type) or hasattr(factory, 'initial_arguments'):
        try:
            value = factory(*arguments)
        except TypeError as problem:
            raise TypeError('constructor %s failed: %s' % (factory.__name__, problem))
    else:
        value = factory.__new__(factory)
    stack.append(value)


def drain(codec, data, limit):
    chunks = []
    while True:
        worker = codec.worker(limit)
        try:
            chunk = worker.feed(data)
        except codec.Error:
            if chunks:
                break
            else:
                raise
        chunks.append(chunk)
        if not worker.done:
            raise codec.Error('input ended early')
        data = worker.rest
        if not data:
            break
    return b''.join(chunks)


def freeze(node, marker):
    node.frozen = True
    for name in dir(node):
        try:
            child = getattr(node, name)
        except AttributeError:
            continue
        if not isinstance(child, marker):
            continue
        if isinstance(child.children.get(name), marker.State):
            continue
        if child.parent is node:
            freeze(child, marker)


def first_address(output, heading, parse, universal):
    if output is None:
        return None
    words = output.readline().rstrip().split()
    try:
        column = words.index(heading)
    except ValueError:
        return None
    local = None
    for line in output:
        cells = line.rstrip().split()
        try:
            cell = cells[column]
        except IndexError:
            continue
        address = parse(cell)
        if address is None:
            continue
        if universal(address):
            return address
        if local is None:
            local = address
    return local


def resolve(path, load, default):
    parts = [part for part in path.split('.') if part]
    module, count = None, 0
    while count < len(parts):
        candidate = load('.'.join(parts[:count + 1]))
        if candidate:
            module, count = candidate, count + 1
        else:
            break
    if module:
        target = module
    else:
        target = default
    for part in parts[count:]:
        try:
            target = getattr(target, part)
        except AttributeError:
            return None
    return target


def fill_missing(cls, table, base):
    roots = {name for name in table if getattr(cls, name, None) is not getattr(base, name, None)}
    if not roots:
        raise ValueError('nothing to derive from')
    root = max(roots)
    for name, function in table[root]:
        if name not in roots:
            function.__name__ = name
            setattr(cls, name, function)
    return cls


def retry_tail(job, log):
    try:
        job.start()
    except OSError:
        log.failed(job)
    if not (0 <= job.count <= job.limit):
        log.first(job)
        log.second(job)
    return job
