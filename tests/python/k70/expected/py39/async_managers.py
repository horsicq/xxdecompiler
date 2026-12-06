async def single(manager, value):
    async with manager as resource:
        resource(value)
    return value
async def nested(first, second, value):
    async with first as one:
        async with second as two:
            one(two, value)
    return value
async def body_await(manager, operation):
    async with manager:
        await operation
    return None
async def body_yield(manager, value):
    async with manager:
        (yield value)
    return
async def branch(manager, value):
    async with manager as resource:
        if value:
            resource(value)
    return None
