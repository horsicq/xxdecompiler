def values(xs):
    for x in xs:
        (yield from x)
    return None
