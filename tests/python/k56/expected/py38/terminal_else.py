def f(fetch, value):
    try:
        result = fetch(value)
    except LookupError:
        return 11
    else:
        return result
