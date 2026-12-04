def collect(values):
    try:
        (yield values)
    except ValueError:
        (yield [item + 1 for item in values])
    return None
