def acquire(value):
    try:
        if value:
            return 1
        return 2
    finally:
        cleanup(value)
