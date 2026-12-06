def f(xs):
    for x in xs:
        try:
            act(x)
        except Error as e:
            use(e)
    done()
    return None
