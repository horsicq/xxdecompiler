def f(x):
    try:
        x()
    finally:
        return x.close()
