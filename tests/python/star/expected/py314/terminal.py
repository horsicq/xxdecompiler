def f(x):
    try:
        return use(x)
    except* ValueError:
        handle(x)
