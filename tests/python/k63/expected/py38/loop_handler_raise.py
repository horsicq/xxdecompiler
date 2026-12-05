def f(items, fetch, report):
    for item in items:
        try:
            value = fetch(item)
        except LookupError:
            raise ValueError(item)
        report(value)
    return 7
