'The body ends with break: the compiler latch is inaccessible.'
async def f(rows, g):
    async for row in rows:
        g(row)
        break
    return None
