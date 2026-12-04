def f(a):
    return lambda b=1, *, c=2: a + b + c
