def f(xs):
    for x in xs:
        if not x:
            continue
        return produce(x)
    return None
