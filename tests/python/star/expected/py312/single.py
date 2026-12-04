def f(x):
    try:
        use(x)
    except* ValueError:
        handle(x)
    return x
