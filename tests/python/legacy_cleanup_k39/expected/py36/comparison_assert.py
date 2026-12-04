def f(value, items):
    try:
        if value not in items:
            raise AssertionError
    except (ValueError, AssertionError):
        raise RuntimeError(value)
    return None
