def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError as problem:
        raise ValueError(key, problem)
    report(value)
    return value
