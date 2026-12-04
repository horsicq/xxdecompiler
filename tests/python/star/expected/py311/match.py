def f(x):
    try:
        use(x)
    except* ValueError as e:
        if x == 1:
            handle(e)
        else:
            pass
            other(e)
    return x
