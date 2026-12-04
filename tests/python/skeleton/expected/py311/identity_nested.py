def f(xs, ys, zs, emit):
    for x in xs:
        if x is ys and x is not zs:
            emit(x)
    return xs
