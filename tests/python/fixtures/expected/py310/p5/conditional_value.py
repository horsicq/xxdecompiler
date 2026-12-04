def choose(flag, a, b):
    value = a() if flag else b()
    return value + 1
