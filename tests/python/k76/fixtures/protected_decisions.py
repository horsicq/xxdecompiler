# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Plain decisions, joins and loop exits in code that also owns a try statement.

Preservation controls. Several of these bodies stay refused: the plain decision
reducers remain closed for code with exception entries (see docs/PYTHON_K76.md).
The per-release snapshots pin which bodies are recovered; every recovered body
must compare equal. Compile-only fixture: nothing here is executed by the tests.
"""


def arm_before_protected_arm(first, second, effect):
    if first:
        effect(1)
        if second:
            raise ValueError
    elif second:
        effect(2)
    else:
        try:
            effect(3)
        except ValueError:
            effect(5)
    effect(4)


def decision_after_try(first, second, effect):
    try:
        effect(0)
    except ValueError:
        effect(1)
    if first and not second:
        effect(2)
    elif not (first or second):
        effect(3)
    return 4


def assertion_after_try(first, second, effect):
    try:
        effect(0)
    except ValueError:
        effect(1)
    assert first and (second or effect), 'm'
    return 4


def guarded_value_tests(first, second, effect):
    try:
        value = effect(0)
    except ValueError:
        value = None
    if value is None or not (first and second):
        return 1
    if first:
        if second:
            return 2
        return 3
    return 4


def loop_arms_after_try(items, flag, effect):
    for item in items:
        try:
            effect(item)
        except ValueError:
            pass
        if item:
            if flag:
                continue
            effect(2)
        else:
            return item
    return 4


def values_after_try(first, second, effect):
    try:
        effect(0)
    except ValueError:
        effect(1)
    chosen = 1 if first else 2
    other = first and second or effect
    if 1 < first < 3 and second:
        return chosen
    return other


def return_in_protected_loop(items, effect, other):
    try:
        for item in items:
            if item:
                return item
            effect(item)
    except ValueError:
        other(1)
    return 9


def else_test_after_try(text, effect):
    try:
        text = text.encode("ascii")
    except ValueError:
        pass
    else:
        if 0 < len(text) < 64:
            return text
        raise ValueError("label")
    return effect(text)


def chain_then_protected(first, second, effect):
    token = effect(first)
    while token == '!':
        token = effect(second)
    if token == '(':
        token = effect(1)
        if token != ')':
            raise ValueError('unbalanced')
    elif token == 'n':
        token = effect(2)
    else:
        try:
            value = int(token, 10)
        except ValueError:
            raise KeyError(token) from None
        token = effect(value)
    return token


def read_until_blocked(sock, sink):
    while True:
        try:
            data = sock.recv(4096)
            if not data:
                break
            sink(data)
        except InterruptedError:
            continue
        except BlockingIOError:
            break


def copy_blocks(source, sink, size):
    with memoryview(bytearray(size)) as view:
        while True:
            count = source(view)
            if not count:
                break
            elif count < size:
                with view[:count] as part:
                    sink(part)
            else:
                sink(view)


def run_queue(lock, queue, clock, delay, blocking):
    while True:
        with lock:
            if not queue:
                break
            when, action = queue[0]
            now = clock()
            if when > now:
                wait = True
            else:
                wait = False
                queue.pop()
        if wait:
            if not blocking:
                return when - now
            delay(when - now)
        else:
            action()
            delay(0)


def module_details(name, error, find, package):
    if name.startswith("."):
        raise error("relative")
    pkg, _, _ = name.rpartition(".")
    if pkg:
        try:
            __import__(pkg)
        except ImportError as e:
            if e.name is None or (e.name != pkg and not pkg.startswith(e.name + ".")):
                raise
        existing = package.get(name)
        if existing is not None and not hasattr(existing, "__path__"):
            find(existing)
    try:
        spec = find(name)
    except (ImportError, AttributeError, TypeError, ValueError) as ex:
        msg = "Error while finding module specification for {!r} ({}: {})"
        if name.endswith(".py"):
            msg += " again"
        raise error(msg.format(name, type(ex).__name__, ex)) from ex
    if spec is None:
        raise error("No module named %s" % name)
    return spec
