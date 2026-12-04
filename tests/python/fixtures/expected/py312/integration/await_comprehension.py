async def collect(values, pending):
    result = [item + 1 for item in values]
    await pending
    return result
