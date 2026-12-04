def f(xs):
    try:
        use(xs)
    except E:
        for x in xs:
            use(x)
    return xs
