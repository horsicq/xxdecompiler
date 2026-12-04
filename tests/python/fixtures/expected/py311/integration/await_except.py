async def recover(value):
    try:
        return await value
    except ValueError as error:
        return str(error)
