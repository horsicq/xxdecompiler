def f(x, y):
    with x:
        with y as value:
            return value()
    return None
