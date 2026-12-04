def values(xs):
    x = (yield from xs)
    return x
