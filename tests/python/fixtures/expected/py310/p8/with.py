def f(cm):
    with cm as x:
        use(x)
    return 7
