def choose(a, f, b):
    value = a < f() < b
    return value
