def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError:
        raise ValueError(key)
    report(value)
    return value
