def f(fetch, key):
    try:
        value = fetch(key)
    except:
        return 5
    return value
