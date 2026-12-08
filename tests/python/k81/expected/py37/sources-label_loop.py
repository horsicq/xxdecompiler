def f(x, spawn, log):
    for i in x:
        if i:
            try:
                spawn()
            except OSError as e:
                log(e)
        else:
            log()
    return None
