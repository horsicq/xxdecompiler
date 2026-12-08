def f(p, q, a):
    try:
        p()
    except KeyError as n:
        try:
            q(n)
        finally:
            q(2)
        return 3
    q(1)
