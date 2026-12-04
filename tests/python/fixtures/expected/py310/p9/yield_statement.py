def values(x):
    (yield x)
    (yield None)
    (yield (x, 2))
    return None
