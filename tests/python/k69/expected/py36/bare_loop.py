def f(xs):
    for x in xs:
        try:
            act(x)
        except:
            use(x)
    done()
    return None
