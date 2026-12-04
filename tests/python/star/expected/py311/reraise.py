def f(x):
    try:
        use(x)
    except* ValueError:
        raise
    return x
