async def values(x):
    (yield x)
    await x
    return
