async def f(xs):
    async for x in xs:
        await use(x)
    return None
