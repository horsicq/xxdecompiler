def collect(values):
    try:
        (yield [item + 1 for item in values])
    except ValueError:
        (yield [])
        return None
