def f(p):
    try:
        p(1)
    except:
        p(2)
    else:
        try:
            p(3)
        except:
            p(4)
    return None
