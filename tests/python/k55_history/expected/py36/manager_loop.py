def f(cm, xs):
    with cm:
        for x in xs:
            use(x)
    return xs
