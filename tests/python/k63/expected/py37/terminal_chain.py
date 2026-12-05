def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError:
        raise ValueError(key)
    except ArithmeticError:
        report(key)
        raise
    return value
