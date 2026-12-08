def f(x, spawn, log):
    if x:
        try:
            spawn()
        except OSError as e:
            return e
        except KeyError:
            log(1)
        except ValueError as v:
            log(v)
    else:
        log()
    return 0
