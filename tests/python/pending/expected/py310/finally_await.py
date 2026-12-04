async def acquire(value):
    try:
        return await use(value)
    finally:
        await cleanup(value)
