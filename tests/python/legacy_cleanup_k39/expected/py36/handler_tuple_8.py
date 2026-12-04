def f(x):
    try:
        x()
    except ValueError:
        return 0, 1, 2, 3, 4, 5, 6, 7
    return None
