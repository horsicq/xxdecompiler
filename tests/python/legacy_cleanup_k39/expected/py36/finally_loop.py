def f(x):
    for y in x:
        try:
            y()
        finally:
            y.close()
