def f(x):
    try:
        use(x)
    except* ValueError as e:
        if x:
            handle(e)
    return x
