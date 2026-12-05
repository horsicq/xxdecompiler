def f(check, key, report):
    try:
        check(key)
        raise ValueError(key)
    except LookupError:
        report(key)
    return key
