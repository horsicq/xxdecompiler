class f:
    try:
        p()
    except KeyError as n:
        raise ValueError(n)
    q = 1
