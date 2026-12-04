def f(xs, ys, zs, emit):
    for x in xs:
        if x in ys and x not in zs:
            emit(x)
    return xs
