def f(x):
    try:
        use(x)
    except ValueError as e:
        handle(e)
    else:
        good(x)
    return x
