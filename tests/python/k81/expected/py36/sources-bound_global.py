def f(p, q):
    global n
    global n
    try:
        p()
    except KeyError as n:
        return q(n)
    q(1)
    return None
