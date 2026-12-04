def f(x):
    try:
        if x:
            return use(x)
        other(x)
    finally:
        close(x)
