def f(x):
    def keep():
        return e
    try:
        use(x)
    except* ValueError as e:
        handle(e)
    return keep
