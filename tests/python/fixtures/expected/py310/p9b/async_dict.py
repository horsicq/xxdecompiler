async def f(xs):
    return {x: x + 1 async for x in xs}
