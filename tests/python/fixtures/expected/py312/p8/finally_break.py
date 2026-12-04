def f(xs):
    for x in xs:
        try:
            if x:
                return None
        finally:
            close(x)
