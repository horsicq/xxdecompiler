def f(flag, xs, emit):
    if flag:
        while emit(xs):
            emit(flag)
        return xs
    emit(flag)
    return xs
