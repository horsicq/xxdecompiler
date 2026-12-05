def f(fetch, key, report):
    try:
        return fetch(key)
    finally:
        report(key)
