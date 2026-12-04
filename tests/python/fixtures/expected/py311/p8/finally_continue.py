def f(xs):
    for x in xs:
        try:
            if x:
                continue
            use(x)
        finally:
            close(x)
