def f(fetch, handle, flag):
    try:
        fetch()
    except ValueError:
        handle(1)
    except TypeError:
        handle(2)
    else:
        if flag:
            handle(3)
        else:
            handle(4)
    handle(5)
    return None
