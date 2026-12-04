def f(flag, xs, emit):
    if flag:
        while emit(xs):
            emit(flag)
    else:
        emit(flag)
    return xs
