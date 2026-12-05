def f(fetch, handle, flag):
    try:
        fetch()
    except ValueError:
        return handle(1)
    except TypeError:
        handle(2)
    else:
        if flag:
            handle(3)
    handle(4)
    return None
