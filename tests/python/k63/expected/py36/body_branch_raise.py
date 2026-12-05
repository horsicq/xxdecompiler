def f(check, key, report):
    try:
        if check(key):
            raise ValueError(key)
        else:
            report(key)
    except LookupError:
        report(5)
    return key
