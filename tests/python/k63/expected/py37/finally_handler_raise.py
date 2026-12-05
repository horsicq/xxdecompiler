def f(fetch, key, report):
    try:
        value = fetch(key)
    except LookupError as problem:
        report(problem)
        raise
    finally:
        report(key)
    return value
