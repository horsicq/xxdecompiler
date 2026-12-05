def f(fetch, key, report):
    try:
        value = fetch(key)
    except:
        report(key)
        raise
    return value
