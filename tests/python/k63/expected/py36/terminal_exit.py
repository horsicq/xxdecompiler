def f(fetch, key):
    try:
        return fetch(key)
    except LookupError:
        raise ValueError(key)
