async def acquire(value):
    try:
        await use(value)
    finally:
        await cleanup(value)
    finish(value)
