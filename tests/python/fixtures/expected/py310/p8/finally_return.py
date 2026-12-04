def f(x):
    try:
        return use(x)
    finally:
        close(x)
