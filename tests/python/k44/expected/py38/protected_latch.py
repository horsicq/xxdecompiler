def f(read, first, a, b):
    try:
        if a:
            if b:
                read()
        else:
            read(a)
    except first:
        read(b)
    return None
