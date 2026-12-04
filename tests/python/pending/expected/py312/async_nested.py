async def acquire(first, second, value):
    async with first:
        async with second:
            if value:
                return await use(value)
