def f(guard, key, report):
    with guard:
        report(key)
        raise ValueError(key)
    return key
