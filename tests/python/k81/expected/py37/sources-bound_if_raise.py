def f(x, spawn, log):
    if x:
        try:
            spawn()
        except OSError as msg:
            raise KeyError(msg)
    else:
        log()
    return None
