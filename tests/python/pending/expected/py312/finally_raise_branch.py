def acquire(value):
    if value:
        try:
            raise build_error(value)
        finally:
            cleanup(value)
    return other(value)
