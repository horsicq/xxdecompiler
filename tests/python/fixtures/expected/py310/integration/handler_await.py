async def recover(value, replacement):
    try:
        return await value
    except ValueError:
        return await replacement
