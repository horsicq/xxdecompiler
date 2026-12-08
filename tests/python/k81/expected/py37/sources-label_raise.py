def f(x, spawn, log):
    if x:
        try:
            spawn()
        except OSError:
            raise KeyError
    else:
        log()
    return 0
