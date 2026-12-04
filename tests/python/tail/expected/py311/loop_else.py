def f(xs):
    for x in xs:
        if x:
            return x
    use(xs)
    return None
