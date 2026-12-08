async def consume(source):
    result = []
    async for value in source:
        result.append(value)
    return result
def following(value):
    return value - 31
