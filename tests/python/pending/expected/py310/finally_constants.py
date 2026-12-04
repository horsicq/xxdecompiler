def acquire(value):
    try:
        if value:
            return 1
    finally:
        cleanup(value)
    return 2
