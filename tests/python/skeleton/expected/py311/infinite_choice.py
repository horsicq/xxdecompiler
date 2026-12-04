def f(read, emit):
    while True:
        x = read()
        if not x:
            if emit(x):
                return x
            raise ValueError(x)
        emit(x)
