def f(xs, ys, zs, emit):
    for x in xs:
        if x in ys:
            if x not in zs:
                emit(x)
    return xs
