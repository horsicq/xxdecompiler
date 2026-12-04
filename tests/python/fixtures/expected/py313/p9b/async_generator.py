async def f(xs):
    async for x in xs:
        (yield x)
    return
