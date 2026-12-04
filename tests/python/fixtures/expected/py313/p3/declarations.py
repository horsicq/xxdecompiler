global value
value = 1
def f(x):
    global value
    global value
    value += x
    del value
    y = 1
    def g():
        nonlocal y
        nonlocal y
        y += x
        del y
    return g
