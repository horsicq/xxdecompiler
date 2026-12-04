def f(read, emit):
    while True:
        x = read()
        if not x:
            if emit(x):
                emit(None)
            else:
                emit(x)
            break
        emit(x)
    return x
