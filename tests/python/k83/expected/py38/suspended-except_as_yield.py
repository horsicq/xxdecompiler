'A generator suspends inside a handler that binds the exception (its unbinding finally block).'
def f(rows, g):
    try:
        g()
    except KeyError as e:
        (yield e)
    return None
