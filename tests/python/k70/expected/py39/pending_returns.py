async def returns_none(manager, operation):
    async with manager:
        operation()
        return None
async def returns_value(manager, value):
    async with manager:
        return value
