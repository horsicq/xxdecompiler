def f(x):
    try:
        act(x)
    except:
        with manager(x):
            use(x)
    done()
