def f(flag, step, value):
    try:
        step(value)
    except LookupError:
        if flag:
            raise ValueError
        else:
            raise TypeError
    return 17
