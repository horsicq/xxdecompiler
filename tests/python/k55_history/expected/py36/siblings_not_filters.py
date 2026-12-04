def f(xs):
    a = sum(
    x for x in xs)
    b = sum(
    x for x in xs if not check(x) and other(x))
    return a, b
