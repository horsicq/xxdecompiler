def f(x, y):
    a = x if x else y
    b = y if y else x
    return a, b
