def f(xs):
    for x in xs:
        try:
            use(x)
        finally:
            close(x)
