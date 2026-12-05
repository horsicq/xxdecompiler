def f(items, report):
    for item in items:
        if item:
            report(item)
            raise ValueError(item)
        else:
            report(3)
    return 9
