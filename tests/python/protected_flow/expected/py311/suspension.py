async def saved_suspension(resource, settle):
    try:
        return await resource()
    finally:
        await settle()
