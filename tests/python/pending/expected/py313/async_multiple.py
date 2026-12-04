async def acquire(first, second, value):
    async with first, second:
        return await use(value)
