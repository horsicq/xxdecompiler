async def f(cm, value):
    async with cm:
        (yield value)
