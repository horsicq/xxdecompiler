def f(p, q):
    try:
        p()
    except KeyError as e:
        return lambda : e
    q(1)
    return None
