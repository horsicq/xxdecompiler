async def observe(pending):
    try:
        await pending
    except ValueError:
        return None
    else:
        record(pending)
        return None
def delegate(pending):
    try:
        (yield from pending)
    except ValueError:
        return None
    else:
        record(pending)
        return None
