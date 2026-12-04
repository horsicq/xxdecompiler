def f(x):
    try:
        x()
    except ValueError:
        raise
    return None
