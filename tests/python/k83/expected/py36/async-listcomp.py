'An asynchronous list comprehension.'
async def f(rows):
    return [row * 2 async for row in rows]
