def f(xs):
    try:
        use(xs)
    except* ValueError as e:
        for x in xs:
            handle(e, x)
    return xs
