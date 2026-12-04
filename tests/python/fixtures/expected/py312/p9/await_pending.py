async def value(f, x, g):
    return f(await x, g())
