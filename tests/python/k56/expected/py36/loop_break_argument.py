def f(items, step, left, right):
    for value in items:
        try:
            step(left if value else right)
        except LookupError:
            step(11)
        if value:
            break
    return 17
