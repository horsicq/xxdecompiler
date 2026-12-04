def f(manager, read, a, b):
    with manager:
        if a:
            if b:
                read()
        else:
            read(a)
    return None
