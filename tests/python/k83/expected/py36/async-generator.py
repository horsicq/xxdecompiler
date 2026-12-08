'An asynchronous generator iterates asynchronously and yields.'
async def f(rows):
    async for row in rows:
        (yield row + 1)
    return
