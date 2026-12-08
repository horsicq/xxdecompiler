'A conditional continue returns to the iteration step.'
async def f(rows, g):
    async for row in rows:
        if row:
            continue
        g(row)
    return None
