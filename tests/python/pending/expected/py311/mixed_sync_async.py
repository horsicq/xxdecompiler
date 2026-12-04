async def acquire(first, second, value):
    with first:
        async with second:
            return await use(value)
