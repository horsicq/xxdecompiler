def f(read, first, flag):
    try:
        read()
    except first:
        if flag:
            read()
        raise
    return None
