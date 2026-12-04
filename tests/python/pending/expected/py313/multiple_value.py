def acquire(first, second, value):
    with first, second:
        return value
