def f(obj, index, rhs):
    obj()[index()] += rhs()
    obj().field += rhs()
    a = b = rhs()
    x, (y, *z) = rhs()
    del a
    del b
    del obj().field
    del obj()[index()]
    return x, y, z
