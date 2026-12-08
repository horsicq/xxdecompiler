def f(p, q, a):
    try:
        p()
    except KeyError as n:
        with p:
            q(n)
        raise ValueError
    q(1)
