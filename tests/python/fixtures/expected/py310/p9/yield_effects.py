def values(f, g):
    (yield f())
    x = (yield g())
    (yield f(x))
    return None
