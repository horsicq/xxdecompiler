def f(x):
    try:
        x()
    except ValueError:
        return 1, 2, 3
    return None
