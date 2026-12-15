def f(x):
    try:
        use(x)
    except* select(x) as e:
        handle(e)
    return x
