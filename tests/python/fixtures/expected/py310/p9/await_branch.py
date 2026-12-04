async def value(x, y):
    if x:
        return await y
    return await x
