def f(fetch, handle, flag):
    try:
        fetch()
    except ValueError:
        if flag:
            handle(1)
    else:
        if flag:
            handle(2)
    handle(3)
    return None
