def f(xs):
    for x in xs:
        if not x:
            continue
        return x
    use(xs)
    return None
