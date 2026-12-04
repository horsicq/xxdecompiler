async def recover(value):
    try:
        return value.read()
    except ValueError:
        pass
    raise RuntimeError
