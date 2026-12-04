async def value(f, x):
    y = await f(x)
    return await f(y)
