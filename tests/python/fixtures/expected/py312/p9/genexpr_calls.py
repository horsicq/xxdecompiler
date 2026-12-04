def values(xs, f, g):
    return f(g(x) for x in xs)
