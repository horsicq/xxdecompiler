def acquire(value):
    try:
        raise build_error(value)
    finally:
        cleanup(value)
