'The loop target is an attribute and the iterable a call.'
async def f(self, source):
    async for self.row in source():
        await self.flush()
    return None
