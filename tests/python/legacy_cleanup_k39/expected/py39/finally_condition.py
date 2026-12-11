def f(x):
    try:
        x()
    finally:
        if x:
            x.close()
    return None
