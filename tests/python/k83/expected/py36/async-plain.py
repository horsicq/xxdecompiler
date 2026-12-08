'An asynchronous for loop with a call in its body.'
async def f(rows, g):
    async for row in rows:
        g(row)
    return None
