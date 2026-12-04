def f(a, b, c):
    return [1, *a, 2, *b], (1, *a, 2), {*a, 2, *b}, {'x': c, **a, **{'y': b}, **c}
