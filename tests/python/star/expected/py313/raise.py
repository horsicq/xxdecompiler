def f(x):
    try:
        use(x)
    except* ValueError as e:
        raise NewError(e) from e
    return x
