async def f(cm):
    async with cm as x:
        await use(x)
    return 7
