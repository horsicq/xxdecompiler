def f(fetch, handle):
    try:
        fetch(1)
    except ValueError:
        handle(2)
    else:
        try:
            fetch(3)
        except TypeError:
            handle(4)
    handle(5)
    return None
