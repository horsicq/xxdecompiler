def f(x):
    try:
        return 7
    finally:
        x.close()
