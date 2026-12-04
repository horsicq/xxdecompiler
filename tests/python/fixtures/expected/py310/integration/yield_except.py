def recover(value):
    try:
        (yield value)
    except ValueError:
        (yield 1)
    return None
