async def run(manager):
    async with manager as x:
        return x
