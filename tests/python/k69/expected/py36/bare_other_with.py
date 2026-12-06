def f(x):
    with manager(x):
        use(x)
    try:
        act(x)
    except:
        recover(x)
    done()
