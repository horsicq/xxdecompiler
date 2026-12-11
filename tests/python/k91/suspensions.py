# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K91 fixture: the None of await / yield from and loops inside generators and coroutines (compile only)."""


async def next_line(stream):
    line = await stream.readline()
    if line == b'':
        raise StopAsyncIteration
    return line


async def open_pipe(loop, factory, address):
    waiter = loop.proactor.connect(address)
    pipe = await waiter
    protocol = factory()
    transport = loop.make_transport(pipe, protocol, extra={'addr': address})
    return transport, protocol


async def close_quietly(agen):
    try:
        await agen.athrow(GeneratorExit)
    except (GeneratorExit, StopAsyncIteration):
        pass
    else:
        raise RuntimeError("generator ignored the exit")


async def wait_done(process):
    """Wait for the process."""
    return await process.transport.wait()


async def send_to(loop, sock, data, address):
    return await loop.proactor.sendto(sock, data, 0, address)


def expand(names):
    yield from names
    for name in names:
        if 'i' in name:
            yield name.replace('i', 'j')


def relay(source, state, args):
    yield from source()
    while True:
        yield state[0].readline(*args)


def delegate(inner):
    """Return the result of the inner generator."""
    result = yield from inner
    return result


def frames(frame):
    while frame is not None:
        yield frame, frame.f_lineno
        frame = frame.f_back


def lines(reader):
    while line := reader.readline():
        yield line


def drain(pending):
    while pending:
        extra, pending = pending.split()
        yield extra
    return 5


def plain_loop(frame, visit):
    while frame is not None:
        visit(frame)
        frame = frame.f_back
