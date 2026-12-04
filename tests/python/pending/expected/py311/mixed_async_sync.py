async def acquire(first, second, value):
    async with first:
        with second:
            return await use(value)
