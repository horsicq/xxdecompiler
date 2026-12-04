def f(x):
    try:
        if x:
            return 1
        x()
    finally:
        x.close()
    return None
