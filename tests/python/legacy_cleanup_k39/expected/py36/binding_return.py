def f(x):
    try:
        return x()
    except ValueError as e:
        return e
    return None
