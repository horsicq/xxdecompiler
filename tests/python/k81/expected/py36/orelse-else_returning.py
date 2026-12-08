def f(p, q):
    try:
        p(1)
    except KeyError:
        return 4
    except OSError:
        q(2)
    else:
        q(3)
    q(5)
    return None
