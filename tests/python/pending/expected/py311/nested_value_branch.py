def acquire(first, second, value):
    with first:
        with second:
            if value:
                return value
