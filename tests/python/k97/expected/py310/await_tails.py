'K97 fixture: coroutines whose try suite awaits and whose handlers fall through to the continuation.'
async def feed_input(proc, data, debug):
    try:
        await proc.stdin.drain()
    except (BrokenPipeError, ConnectionResetError) as exc:
        if debug:
            proc.log('stdin failed', exc)
    proc.stdin.close()
    return None
async def notify(channel, message):
    try:
        await channel.send(message)
    except ConnectionError:
        channel.reset()
    channel.count += 1
    return None
async def refresh(cache, key):
    try:
        await cache.load(key)
    except KeyError:
        if cache.strict:
            cache.missing(key)
        cache.misses += 1
    cache.touch(key)
    return None
async def stream(source, sink):
    for chunk in source:
        try:
            await sink.write(chunk)
        except OSError:
            continue
        sink.done += 1
    return None
