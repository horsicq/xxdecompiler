def f(x):
    try:
        x()
    except ValueError as e:
        x(e)
    return None
