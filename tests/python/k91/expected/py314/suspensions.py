'K91 fixture: the None of await / yield from and loops inside generators and coroutines (compile only).'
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
    except GeneratorExit, StopAsyncIteration:
        return None
    else:
        raise RuntimeError('generator ignored the exit')
async def wait_done(process):
    'Wait for the process.'
    return await process.transport.wait()
async def send_to(loop, sock, data, address):
    return await loop.proactor.sendto(sock, data, 0, address)
def expand(names):
    (yield from names)
    for name in names:
        if 'i' in name:
            (yield name.replace('i', 'j'))
    return None
def relay(source, state, args):
    (yield from source())
    while True:
        (yield state[0].readline(*args))
        continue
def delegate(inner):
    'Return the result of the inner generator.'
    result = (yield from inner)
    return result
def frames(frame):
    while frame is not None:
        (yield (frame, frame.f_lineno))
        frame = frame.f_back
    return None
def lines(reader):
    while (line := reader.readline()):
        (yield line)
    return None
def drain(pending):
    while pending:
        extra, pending = pending.split()
        (yield extra)
    return 5
def plain_loop(frame, visit):
    while frame is not None:
        visit(frame)
        frame = frame.f_back
    return None
