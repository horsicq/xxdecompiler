def f(x):
    try:
        return x()
    except ValueError:
        return x
