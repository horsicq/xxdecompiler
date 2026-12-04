def acquire(first, second, value):
    with first:
        with second:
            return value
