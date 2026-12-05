def f(fetch, key, flag):
    try:
        value = fetch(key)
    except LookupError:
        raise ValueError(key)
    if flag:
        return value
    else:
        return key
