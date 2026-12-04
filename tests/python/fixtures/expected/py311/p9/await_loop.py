async def value(xs, f):
    for x in xs:
        await f(x)
    return None
