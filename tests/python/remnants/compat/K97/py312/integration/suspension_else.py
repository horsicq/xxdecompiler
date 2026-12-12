async def observe(pending):
    try:
        await pending
    except ValueError:
        pass
    else:
        record(pending)
def delegate(pending):
    try:
        (yield from pending)
    except ValueError:
        pass
    else:
        record(pending)
