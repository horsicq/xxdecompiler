'An asynchronous set comprehension with a filter.'
async def f(rows):
    return {row async for row in rows if row}
