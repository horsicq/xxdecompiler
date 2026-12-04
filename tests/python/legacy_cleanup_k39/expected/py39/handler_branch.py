def f(x):
    try:
        x()
    except ValueError:
        if x:
            return x()
        return x
    return None
