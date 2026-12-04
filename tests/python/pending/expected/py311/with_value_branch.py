def acquire(manager, value):
    with manager:
        if value:
            return value
