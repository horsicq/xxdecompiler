async def run(seq):
    async for x in seq:
        consume(x)
    return None
