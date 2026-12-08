'A conditional break leaves an asynchronous for loop.'
async def f(rows, g):
    async for row in rows:
        if row:
            break
        g(row)
    return None
