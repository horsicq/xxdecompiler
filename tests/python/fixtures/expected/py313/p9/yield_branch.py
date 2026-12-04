def values(x):
    if x:
        (yield 1)
    else:
        (yield 2)
    (yield 3)
    return None
