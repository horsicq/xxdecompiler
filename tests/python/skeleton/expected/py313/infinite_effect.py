def f(read, emit):
    while True:
        x = read()
        if not x:
            if emit(x):
                emit(None)
                pass
                return x
            emit(x)
            pass
            return x
        emit(x)
