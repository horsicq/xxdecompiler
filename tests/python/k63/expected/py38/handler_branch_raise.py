def f(fetch, key, strict):
    try:
        value = fetch(key)
    except LookupError:
        if strict:
            raise ValueError(key)
        else:
            raise TypeError(key)
    return value
