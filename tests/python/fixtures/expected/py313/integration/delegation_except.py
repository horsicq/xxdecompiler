def recover(values):
    try:
        (yield from values)
    except ValueError as error:
        (yield str(error))
        return None
