async def f(cm):
    async with cm as x:
        return await use(x)
