def f(x):
    with x:
        if x:
            return 1
        x()
    return None
